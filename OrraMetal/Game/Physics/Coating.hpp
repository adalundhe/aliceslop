#pragma once
#include "Game/Physics/District.hpp"
#include "Game/Physics/Members.hpp"
#include "Game/Physics/Rigid.hpp"
#include "Game/Physics/Surface.hpp"
#include "Game/Physics/SurfaceService.hpp"
#include "Game/Physics/Grip.hpp"
#include "Game/Physics/StreetFilm.hpp"

// The solver owns integration arrays. The registry owns delivery addresses.
// Contact paint stays in the material chart as the recipient moves, a
// fastening releases or the district origin changes.
namespace orra::physics {
struct Coating {
	surface::Ledger ledger;
	surface::Service service;
	surface::Grip traction;
	Entity deposits{};
	uint64_t overflow = 0;
	double heldKg = 0, removedKg = 0, workJ = 0;
	double depositedHeatJ = 0, carriedHeatJ = 0, cooledJ = 0, detachmentJ = 0, liftJ = 0;
	uint64_t declinedLifts = 0;
	void clear( Registry& registry ) {
		if ( deposits && !registry.destroy( deposits ) )
			throw std::logic_error( "Missing surface field" );
	}
	// Lookup only on collision or for a receiver with an active patch.
	// A static parcel address can cover many tiles but it has one key.
	template <class Accept>
	static bool locate( uint64_t id, const District& d, const RigidWorld& world, Accept accept ) {
		if ( !id )
			return false;
		if ( id >> 60 != 1 ) {
			if ( const auto* b = world.find( id ) ) {
				accept( *b );
				return true;
			}
		}
		const auto fixed = id >> 60 == 1 ? d.staticBounds() : d.scene().subspan( d.fixed, d.still - d.fixed );
		const auto it = std::lower_bound( fixed.begin(), fixed.end(), id,
										  []( const auto& a, uint64_t b ) { return a.id < b; } );
		if ( it == fixed.end() || it->id != id )
			return false;
		accept( *it );
		return true;
	}

	template <class Probe = surface::NoFilm>
	unsigned wakeGrip( RigidWorld& world, float wetness, float snow, uint64_t revision = 0,
					   const Probe& probe = {} ) {
		return traction.wake( world, ledger, wetness, snow, revision, probe );
	}
	template <class D = District, class Probe = surface::NoFilm>
	void rememberGrip( const D& district, const RigidWorld& world, float wetness, float snow,
					   uint64_t revision = 0, const Probe& probe = {} ) {
		traction.remember(
			world, ledger, wetness, snow,
			[&]( uint64_t id, auto&& visit ) { locate( id, district, world, visit ); },
			[&]( V3 point ) { return district.shelter.blocked( point ); }, revision, probe,
			[&]( uint64_t id ) {
				if constexpr ( std::is_same_v<Probe, surface::NoFilm> )
					return false;
				else
					return district.street( id );
			} );
	}
	// The sheet belongs to exact city receiver identities. An adjacent
	// prop, the side of a kerb and an upper storey can share its XY.
	static const StreetFilm* paving( const District& district, const auto& b, const StreetFilm* film ) {
		return film && b.id >> 60 == 1 && b.shape.kind == Geometry::Box && district.street( b.id ) ? film
																								   : nullptr;
	}
	static surface::Climate environment( const District& district, const auto& b, V3 p, uint64_t step,
										 float wetness, float airC, const StreetFilm* sheet,
										 const surface::Site& site ) {
		if ( sheet && street_film::upperFace( site.normal ) ) {
			const auto water = sheet->sample( p );
			if ( water.valid )
				return { step, water.wetness, airC };
		}
		float coverage = wetness > 0.f && !district.shelter.blocked( p ) ? wetness : 0.f;
		if constexpr ( requires { b.wetness; } )
			coverage = std::max( coverage, b.wetness );
		return { step, coverage, airC };
	}
	struct Commit {
		Coating& field;
		const District& district;
		const RigidWorld& world;
		const Members& members;
		Registry& registry;
		uint64_t step{};
		float wetness{}, airC = 18;
		surface::Project project{};
		const StreetFilm* film = nullptr;

		template <class Use>
		void target( uint64_t id, V3 localCm, Use&& use, const Collision* witness = nullptr,
					 V3 normal = {} ) const {
			locate( id, district, world, [&]( const auto& b ) {
				if ( !surface::finish( b.material ) )
					return;
				// A static city frame is axis-aligned. A moving receiver
				// requires its own impact frame, never a guessed end pose.
				const V3 outward = id >> 60 == 1 ? normal : V3{};
				const auto site = surface::localSite( id, b.material, b.shape, localCm, outward );
				if ( !site.receiver )
					throw std::logic_error( "Invalid surface chart" );
				Entity e;
				if ( id >> 60 == 1 ) {
					if ( !field.deposits ) {
						field.deposits = registry.create();
						if ( !registry.attach( field.deposits, surface::Layer{} ) )
							throw std::logic_error( "Surface field attachment" );
					}
					e = field.deposits;
				} else
					e = members.find( id );
				// Use the same pose for shelter and for every offer in this
				// patch. The solved body may already be across the street.
				const V4 pose = witness
									? ( id == witness->a ? witness->firstRotationA : witness->firstRotationB )
									: b.rotation;
				auto frame = surface::orientedFrame( b.positionCm, b.shape, pose );
				if ( witness )
					frame.centre = witness->pointCm - simd_mul( frame.axes, localCm );
				const V3 point = frame.centre + simd_mul( frame.axes, site.pointCm );
				const auto* sheet = paving( district, b, film );
				use( e, site, frame, environment( district, b, point, step, wetness, airC, sheet, site ) );
			} );
		}
		[[nodiscard]] surface::Receipt deposit( uint64_t id, V3 localCm, const surface::Parcel& packet,
												V3 normal = {} ) const {
			using namespace surface;
			auto& service = field.service;
			if ( !settled::valid( packet ) ) {
				++service.invalid;
				return decline( Status::Invalid, packet );
			}
			const auto before = field.ledger.size();
			Material material = Material::None;
			auto result = decline( Status::Unsupported, packet );
			if ( !settled::profile( packet.kind ) )
				++service.noFamily;
			else {
				target(
					id, localCm,
					[&]( Entity e, const auto& site, const auto&, const auto& climate ) {
						material = site.material;
						result = settle( registry, e, field.ledger, site, packet, climate, project );
						if ( result.retainedKg > 0. )
							field.traction.changed( site );
					},
					nullptr, normal );
				switch ( result.status ) {
					case Status::Applied:
						break;
					case Status::Partial:
						++service.partial;
						break;
					case Status::Unchanged:
						++service.nonsticking;
						break;
					case Status::Full:
						++service.saturated;
						break;
					case Status::Capacity:
						++field.overflow;
						++service.storage;
						service.blockedKg += result.rejectedKg;
						service.blockedJ += result.rejectedHeatJ;
						break;
					case Status::Unsupported:
						++service.noTarget;
						break;
					default:
						++service.invalid;
						break;
				}
			}
			if ( result.retainedKg > 0. ) {
				service.merged += before == field.ledger.size();
				if ( id >> 60 == 1 )
					++service.town;
				else if ( world.find( id ) )
					++service.released;
				else
					++service.linked;
			}
			const auto count = [&]( Service::Count& value ) {
				++value.hits;
				value.captured += result.retainedKg > 0.;
				value.offeredKg += packet.kg;
				value.offeredJ += packet.heatJ;
				value.takenKg += result.retainedKg;
				value.takenJ += result.retainedHeatJ;
			};
			count( service.all );
			if ( packet.kind < FieldKind::Count )
				count( service.phases[unsigned( packet.kind )] );
			if ( material > Material::None && material < Material::Count )
				count( service.finishes[unsigned( material )] );
			field.heldKg += result.retainedKg;
			field.depositedHeatJ += result.retainedHeatJ;
			field.cooledJ += result.cooledJ;
			return result;
		}
		float operator()( uint64_t id, V3 localCm, float powderKg, V3 normal = {},
						  surface::Incidence speed = {} ) const {
			if ( !( powderKg > 0. ) )
				return 0.f;
			const auto d = FieldKind::Dust;
			return float( deposit( id, localCm,
								   { d, powderKg, 0., surface::settled::referenceM( d ), speed.closingMps,
									 speed.slipMps },
								   normal )
							  .retainedKg );
		}
		template <class Emit> void pair( const Collision& c, float fractureJ, Emit&& emit ) const {
			if ( !( c.dissipatedJ > 0.f ) || !( fractureJ >= 0.f ) || !std::isfinite( c.dissipatedJ ) ||
				 !std::isfinite( c.slidingJ ) )
				return;
			// First split once across the two receivers. Only a reserved packet
			// can claim kinetic work. No charge for unhandled surfaces.
			const float half = .5f * std::max( 0.f, c.dissipatedJ - fractureJ );
			if ( !half )
				return;
			const float slide = half * std::clamp( c.slidingJ / c.dissipatedJ, 0.f, 1.f );
			const auto write = [&]( Entity e, const auto& site, const auto& frame, const auto& climate ) {
				const surface::Contact contact{ site, half - slide, slide, 0, climate, {}, true };
				const auto reply = surface::apply(
					registry, e, field.ledger, contact,
					[&]( surface::Lift offered ) {
						offered.pointCm = frame.centre + simd_mul( frame.axes, offered.localCm );
						offered.normal = simd_mul( frame.axes, offered.normal );
						offered.birthFraction = c.workAtContact ? c.fraction : 1.f;
						return emit( offered );
					},
					project );
				switch ( reply.status ) {
					case surface::Status::Full:
						++field.overflow;
						++field.service.workStorage;
						return;
					case surface::Status::Applied:
					case surface::Status::Partial:
					case surface::Status::Unchanged:
						break;
					default:
						throw std::logic_error( "Failed delivery to a coated receiver" );
				}
				if ( reply.changed )
					field.traction.changed( site );
				field.heldKg -= reply.scouredKg;
				field.removedKg += reply.scouredKg;
				field.declinedLifts += reply.refused;
				field.carriedHeatJ += reply.carriedHeatJ;
				field.cooledJ += reply.cooledJ;
				field.detachmentJ += reply.detachmentJ;
				field.liftJ += reply.liftJ;
				field.workJ += std::max( 0., double( half ) - reply.detachmentJ - reply.liftJ );
			};
			const auto* witness = c.workAtContact ? &c : nullptr;
			target( c.a, c.localPointACm, write, witness, -c.normal );
			target( c.b, c.localPointBCm, write, witness, c.normal );
		}
		void pair( const Collision& c, float fractureJ ) const {
			pair( c, fractureJ, []( const surface::Lift& ) { return false; } );
		}
	};
	SurfacePage pack( const District& district, const RigidWorld& world, V3 focus, V3 toRender,
					  std::array<uint64_t, 32>* owners = nullptr, uint64_t step = 0, float wetness = 0,
					  float airC = 18, const surface::Lens* lens = nullptr,
					  chart_grid::Packing* expanded = nullptr, const StreetFilm* film = nullptr ) const {
		if ( !ledger.size() )
			return {};
		surface::Writer writer( focus + toRender, lens, expanded );
		const auto submit = [&]( const auto& b ) {
			const auto frame = surface::orientedFrame( b.positionCm + toRender, b.shape, b.rotation );
			const auto* sheet = paving( district, b, film );
			ledger.visit(
				b.id, frame,
				[&]( const SurfaceStamp& stamp, surface::Climate climate ) {
					writer.addVisible( b.id, stamp, b.material, climate.wetness );
				},
				[&]( const surface::Site& site ) {
					// Never invert a camera offset or a projected render shell
					// to recover the original hydraulic cell.
					const V3 p = b.positionCm + simd_mul( frame.axes, site.pointCm );
					return environment( district, b, p, step, wetness, airC, sheet, site );
				},
				[&]( V3 p, float r, V3 n, float d ) { return writer.visible( p, r, n, d ); } );
		};
		// The smaller side drives the join. Archived district addresses
		// never increase a large submission's receiver query count.
		const auto bodies = world.bodies();
		if ( ledger.size() <= district.still + bodies.size() )
			ledger.receivers( [&]( uint64_t id ) { locate( id, district, world, submit ); } );
		else {
			const auto fixed = district.staticBounds();
			const auto linked = district.scene().subspan( district.fixed, district.still - district.fixed );
			std::array<const Body*, maxBodies> live;
			unsigned count = 0;
			for ( const auto& body : bodies )
				if ( body.id >> 60 != 1 )
					live[count++] = &body;
			std::sort( live.begin(), live.begin() + count,
					   []( const Body* a, const Body* b ) { return a->id < b->id; } );
			unsigned i = 0, j = 0, k = 0;
			while ( i < fixed.size() || j < linked.size() || k < count ) {
				const auto wall = i < fixed.size() ? fixed[i].id : UINT64_MAX;
				const auto prop = j < linked.size() ? linked[j].id : UINT64_MAX;
				const auto free = k < count ? live[k]->id : UINT64_MAX;
				if ( k < count && free <= wall && free <= prop ) {
					submit( *live[k++] );
					if ( j < linked.size() && prop == free )
						++j;
				} else if ( i < fixed.size() && wall <= prop )
					submit( fixed[i++] );
				else
					submit( linked[j++] );
			}
		}
		return writer.finish( owners );
	}
};
} // namespace orra::physics
