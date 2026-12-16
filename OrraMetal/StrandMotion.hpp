#pragma once
#include "SimulationTime.hpp"
#include "Jobs.hpp"
#include "FibrePose.hpp"
#include "FibreSweep.hpp"
#include "Resources/Generated/FibreProperty.hpp"
#include "StrandDigest.hpp"
#include "StrandStudy.hpp"
#include <bit>
#include <memory>
#include <span>

namespace orra {
// One guide solve per simulation quantum. History in this object belongs to
// the simulation. Render history is a separate pair of sampled frame arrays.
class StrandMotion {
public:
	struct Mount {
		M4 head; // bind to actor, excluding heading and world origin
		std::span<const M4> bones;
		V3 origin;
		float yaw;
		const fibre::Touch* touch = nullptr;
	};
	struct Air {
		V3 windMps;
		float wetFraction;
		float airKgM3 = physics::referenceAirKgM3;
	};
	using Property = resources::FibreProperty::Data;
	void attach( std::shared_ptr<const StrandStudy> binding, const Mount& pose,
				 const Resource<Property>* response = &resources::FibreProperty::Combed ) {
		if ( !binding )
			throw std::invalid_argument( "Missing live strand attachment" );
		binding->validate();
		// Stage a complete replacement before touching the live instance.
		// A failed hot rebind cannot pair old velocities with new topology.
		StrandMotion next;
		next.data = std::move( binding );
		next.validateMount( pose );
		next.film = { response };
		const auto& traits = response->data;
		auto ordinary = []( float v ) { return v >= 0.f && v < 1.e4f; };
		if ( !( ordinary( traits.wetMassGain ) && ordinary( traits.crossDragPerCm ) &&
				ordinary( traits.axialDragHz ) && ordinary( traits.crossDragHz ) &&
				ordinary( traits.contactFriction ) && ordinary( traits.wetFriction ) &&
				ordinary( traits.dryDampingHz ) && ordinary( traits.wetDampingHz ) && traits.clumpRangeCm > 0 &&
				ordinary( traits.wetRangeCm ) && traits.ruptureCm >= traits.clumpRangeCm + traits.wetRangeCm &&
				ordinary( traits.ruptureCm ) && traits.bridgeSeconds > 0 && ordinary( traits.bridgeSeconds ) &&
				ordinary( traits.bridgeStiffnessHz2 ) && traits.bridgeStiffnessHz2 * dt * dt < .2f &&
				traits.contactLayerCm >= 0 && traits.contactLayerCm <= 1.2f ) )
			throw std::invalid_argument( "Invalid fibre response resource" );
		const auto n = next.data->samples.size();
		next.nodes.resize( n );
		next.frames.resize( n );
		next.hulls.resize( next.data->contacts.size() );
		auto fit = std::make_shared<Fit>();
		fit->material.resize( n );
		const auto& curves = next.data->curves;
		// A block owns private temporary rows. It never sees another
		// block's updated positions before the join.
		for ( unsigned first = 0; first < curves.size(); ) {
			auto& block = next.blocks.emplace_back();
			block.first = first;
			unsigned points = 0, longest = 0;
			do {
				const auto& c = curves[first++];
				longest = std::max( longest, c.count );
				points += c.count;
				next.fit( c, fit->material );
			} while ( first < curves.size() && points < 1024 );
			block.last = first;
			block.rows.resize( longest );
			block.candidates.resize( next.hulls.size() );
		}
		next.bindWet( *fit );
		next.fitting = std::move( fit );
		next.reset( pose );
		*this = std::move( next );
	}
	bool attached() const { return bool( data ); }
	bool sleeping() const { return restState.sleeping(); }
	const Resource<Property>* property() const { return film.base; }
	std::span<const StrandFrame> sample() const { return frames; }
	V3 station( unsigned i ) const { return nodes.at( i ).point; }
	void reset( const Mount& pose ) {
		validateMount( pose );
		prepareContacts( pose, true );
		ready = true;
		origin = pose.origin;
		last = world( pose );
		speed = {};
		restState = {};
		keyed = false;
		lastAir = {};
		// A cut discards the previous station's history. The supplied
		// hand is already on the new station and starts the next sweep.
		previousTouch = pose.touch ? *pose.touch : fibre::Touch{};
		for ( auto& v : controls )
			v = {};
		std::fill( film.state.begin(), film.state.end(), 0.f );
		for ( unsigned i = 0; i < nodes.size(); ++i ) {
			nodes[i] = { data->samples[i].calm, {} };
			frames[i] = StrandFrame::identity();
		}
	}
	// A field without an explicit dependency key is always sampled in order.
	template <class Field> void step( const Mount& pose, Air air, const Field& bulk ) {
		advance( pose, air, nullptr, bulk );
	}
	// The six controls identify the complete external field. A changed
	// control, attachment, moving hull or weather sample wakes the solve.
	// The keyed field must be pure and safe for parallel reads.
	template <class Field>
	void stepActive( const Mount& pose, Air air, const V4 ( &key )[6], const Field& bulk ) {
		advance( pose, air, key, bulk );
	}

	uint64_t digest() const {
		if ( !ready )
			return 0;
		// Four parallel lanes over named values, never the SIMD padding.
		simd_uint4 h = { 0x811c9dc5u, 0x9e3779b9u, 0x85ebca6bu, 0xc2b2ae35u };
		auto add = [&]( V4 v ) { strandDigestStep( h, v ); };
		auto xyz = [&]( V3 v ) { add( simd_make_float4( v, 0 ) ); };
		xyz( origin );
		add( V4{ float( previousTouch.mask() & 65535u ), float( ( previousTouch.mask() >> 16 ) & 65535u ),
				 float( previousTouch.mask() >> 32 ), 0 } );
		previousTouch.each( [&]( unsigned i, const auto& part ) {
			add( simd_make_float4( part.a, float( i ) ) );
			add( simd_make_float4( part.b, part.radius ) );
		} );
		for ( const auto b : film.base->uuid.bytes )
			add( V4{ float( b ), 0, 0, 0 } );
		add( V4{ float( restState.quiet ), float( keyed ), lastAir.wetFraction, lastAir.airKgM3 } );
		xyz( lastAir.windMps );
		if ( keyed )
			for ( auto control : controls )
				add( control );
		if ( lastAir.wetFraction > 0.f )
			for ( const auto v : film.state )
				add( V4{ v, 0, 0, 0 } );
		for ( int j = 0; j < 4; ++j ) {
			add( last.columns[j] );
			add( speed.columns[j] );
		}
		for ( const auto& form : hulls ) {
			xyz( form.centre );
			for ( int j = 0; j < 3; ++j )
				xyz( form.axes.columns[j] );
		}
		for ( const auto& point : nodes ) {
			xyz( point.point );
			xyz( point.velocity );
		}
		return ( uint64_t( h.x ^ std::rotl( unsigned( h.z ), 13 ) ) << 32 ) |
			   ( h.y ^ std::rotl( unsigned( h.w ), 17 ) );
	}

private:
	using Curve = StrandStudy::Curve;
	static constexpr float dt = SimulationTick;
	struct Node {
		V3 point, velocity;
	};
	struct Fibre {
		V3 tangent;
		float reach, invMass, spring, flow, freedom, blend, clearance, limit, radius;
	};
	struct Work {
		V3 before, wanted, edge;
		float inverse, rhs;
		V3 slip{}, normal{}, priorVelocity{};
		float pressure = 0.f;
	};
	struct Hull {
		V3 centre, prior, radii, bindCentre;
		simd_float3x3 axes, last, bindAxes;
		V3 low, high;
	};
	struct Loads {
		M4 accel, wind;
		V3 gravity;
		float mass, loss, wet, transverse;
	};
	struct Block {
		unsigned first, last;
		std::vector<Work> rows;
		std::vector<unsigned> candidates;
		float peak2;
	};
	struct Family {
		unsigned members[8], count, begin, end;
	};
	struct PairLink {
		uint32_t a, b;
		float fraction;
	};
	struct Fit {
		std::vector<Fibre> material;
		std::vector<Family> families;
		std::vector<PairLink> links;
	};
	std::shared_ptr<const StrandStudy> data;
	std::shared_ptr<const Fit> fitting;
	std::vector<Node> nodes;
	std::vector<StrandFrame> frames;
	std::vector<Hull> hulls;
	std::vector<Block> blocks;
	Instance<Property, std::vector<float>> film{ &resources::FibreProperty::Combed };
	std::vector<V3> wetForce;
	std::vector<uint8_t> movingFilms;
	FibreRest restState{};
	Air lastAir{};
	fibre::Touch previousTouch{};
	V3 sleepLow{}, sleepHigh{};
	V4 controls[6]{};
	bool keyed = false;
	V3 origin{};
	M4 last{}, speed{};
	bool ready = false;

	static V3 limit( V3 v, float amount ) {
		const auto d = simd_length_squared( v );
		return d > amount * amount ? v * ( amount / std::sqrt( d ) ) : v;
	}
	static V3 turn( M4 frame, V3 v ) { return simd_mul( frame, simd_make_float4( v, 0 ) ).xyz; }
	static V3 point( M4 frame, V3 p ) { return simd_mul( frame, simd_make_float4( p, 1 ) ).xyz; }
	static M4 world( const Mount& m ) {
		const auto c = std::cos( m.yaw ), s = std::sin( m.yaw );
		const auto heading =
			simd_matrix( V4{ c, s, 0, 0 }, V4{ -s, c, 0, 0 }, V4{ 0, 0, 1, 0 }, V4{ 0, 0, 0, 1 } );
		return simd_mul( heading, m.head );
	}
	void validateMount( const Mount& pose ) const {
		if ( !data || !hairAttachment( pose.head ) || !std::isfinite( pose.yaw ) ||
			 !std::isfinite( simd_length_squared( pose.origin ) ) )
			throw std::invalid_argument( "Invalid strand mount" );
		for ( const auto& item : data->contacts )
			if ( item.bone >= pose.bones.size() || !hairAttachment( pose.bones[item.bone] ) )
				throw std::invalid_argument( "Missing strand contact bone" );
	}
	bool prepareContacts( const Mount& pose, bool reset ) {
		bool moved = false;
		const auto local = simd_transpose( pose.head );
		for ( unsigned j = 0; j < hulls.size(); ++j ) {
			const auto& shell = data->contacts[j];
			const auto frame = shell.pose( pose.bones[shell.bone] );
			auto& h = hulls[j];
			if ( !reset ) {
				h.prior = h.centre;
				h.last = h.axes;
			}
			h.centre = turn( local, frame.columns[3].xyz - pose.head.columns[3].xyz );
			h.radii = shell.radii;
			for ( unsigned k = 0; k < 3; ++k )
				h.axes.columns[k] = turn( local, frame.columns[k].xyz );
			if ( reset ) {
				const auto rest = shell.pose( matrix_identity_float4x4 );
				h.bindCentre = rest.columns[3].xyz;
				for ( unsigned k = 0; k < 3; ++k )
					h.bindAxes.columns[k] = rest.columns[k].xyz;
				h.prior = h.centre;
				h.last = h.axes;
			}
			const V3 outer = h.radii + 1.2f;
			auto axisExtent = [&]( const simd_float3x3& axes ) {
				return simd_abs( axes.columns[0] ) * outer.x + simd_abs( axes.columns[1] ) * outer.y +
					   simd_abs( axes.columns[2] ) * outer.z;
			};
			const auto current = axisExtent( h.axes );
			const auto prior = axisExtent( h.last );
			h.low = simd_min( h.centre - current, h.prior - prior );
			h.high = simd_max( h.centre + current, h.prior + prior );
			moved |= simd_any( h.centre != h.prior );
			for ( unsigned k = 0; k < 3; ++k )
				moved |= simd_any( h.axes.columns[k] != h.last.columns[k] );
		}
		return moved;
	}
	template <class Field> void advance( const Mount& pose, Air air, const V4* key, const Field& bulk ) {
		validateMount( pose );
		if ( !ready || !hairEnvironment( air.windMps, air.wetFraction, air.airKgM3 ) )
			throw std::invalid_argument( "Invalid strand environment" );
		const auto skull = world( pose );
		bool unchanged = key && keyed && simd_all( origin == pose.origin ) &&
						 simd_all( lastAir.windMps == air.windMps ) && lastAir.wetFraction == air.wetFraction &&
						 lastAir.airKgM3 == air.airKgM3;
		if ( key )
			for ( unsigned k = 0; k < 6; ++k ) {
				if ( !std::isfinite( simd_length_squared( key[k] ) ) )
					throw std::invalid_argument( "Invalid strand field" );
				unchanged &= simd_all( controls[k] == key[k] );
			}
		if ( unchanged )
			for ( unsigned k = 0; k < 4; ++k )
				unchanged &= simd_all( skull.columns[k] == last.columns[k] );
		const fibre::Touch empty{};
		const auto& touch = pose.touch ? *pose.touch : empty;
		const fibre::Sweep pads( touch, previousTouch );
		// A stationary tool does not veto rest. While the guide bundle
		// sleeps, only an entering sweep, a removed support in reach or
		// a changed external field can wake it. Keep the swept endpoints
		// even for misses, so a later fast return cannot tunnel.
		bool moved = prepareContacts( pose, false );
		if ( !moved && unchanged && !touch.same( previousTouch ) ) {
			if ( !sleeping() )
				moved = true;
			else {
				for ( unsigned j = 0; j < pads.count && !moved; ++j )
					moved = pads.links[j].overlaps( sleepLow, sleepHigh );
				if ( previousTouch.mask() & ~touch.mask() ) {
					previousTouch.each( [&]( unsigned id, const auto& p ) {
						if ( !touch.contains( id ) )
							moved |= !simd_any( ( simd_max( p.a, p.b ) + p.radius < sleepLow ) |
												( simd_min( p.a, p.b ) - p.radius > sleepHigh ) );
					} );
				}
			}
		}
		if ( moved || !unchanged )
			restState = {};
		else if ( sleeping() ) {
			previousTouch = touch;
			return;
		}
		const auto& response = film.base->data;
		M4 delta = simd_sub( skull, last );
		delta.columns[3].xyz += pose.origin - origin;
		auto dv = simd_linear_combination( .38f * SimulationHz, delta, -.38f, speed );
		speed = simd_add( speed, dv );
		const auto inverse = simd_transpose( skull );
		Loads load{};
		load.accel = simd_mul( inverse, dv );
		load.wind = simd_mul( inverse, speed );
		for ( auto& col : load.wind.columns )
			col = -col;
		load.wind.columns[3].xyz += turn( inverse, ( data->windMps + air.windMps ) * 100.f );
		load.mass = data->material.wetMass * ( 1.f + response.wetMassGain * air.wetFraction );
		load.gravity = turn( inverse, data->gravity ) - data->gravity / load.mass;
		load.loss = data->material.drag / load.mass;
		load.wet = air.wetFraction;
		// Keep linear damping separate from the quadratic pressure term.
		load.transverse = response.crossDragPerCm * ( air.airKgM3 / physics::referenceAirKgM3 );

		const bool parallel = key && blocks.size() >= 4;
		auto run = [&]( size_t count, size_t grain, const auto& operation ) {
			if ( parallel )
				jobs::parallelFor( count, grain, operation );
			else
				for ( size_t i = 0; i < count; ++i )
					operation( i );
		};
		const auto& families = fitting->families;
		if ( air.wetFraction > 0.f && !families.empty() ) {
			const float fade = 1.f - std::exp( -dt / response.bridgeSeconds );
			run( families.size(), 8,
				 [&]( size_t i ) { movingFilms[i] = couple( families[i], air.wetFraction, fade ); } );
		} else if ( lastAir.wetFraction > 0.f )
			std::fill( film.state.begin(), film.state.end(), 0.f );
		run( blocks.size(), 1, [&]( size_t k ) {
			auto& block = blocks[k];
			block.peak2 = 0;
			for ( unsigned j = block.first; j < block.last; ++j )
				integrate( data->curves[j], load, bulk, block, pads );
		} );
		if ( key ) {
			bool idle = unchanged && !moved;
			for ( const auto& col : speed.columns )
				idle &= simd_length_squared( col ) < FibreRest::drive2;
			for ( const auto& b : blocks )
				idle &= b.peak2 < FibreRest::speed2;
			if ( idle && load.wet > 0.f )
				for ( auto move : movingFilms )
					idle &= !move;
			restState.record( idle );
			if ( sleeping() ) {
				sleepLow = sleepHigh = nodes.front().point;
				for ( unsigned i = 0; i < nodes.size(); ++i ) {
					const float r = fitting->material[i].radius;
					sleepLow = simd_min( sleepLow, nodes[i].point - r );
					sleepHigh = simd_max( sleepHigh, nodes[i].point + r );
				}
			}
			std::copy_n( key, 6, controls );
		}
		keyed = bool( key );
		lastAir = air;
		previousTouch = touch;
		last = skull;
		origin = pose.origin;
	}

	// Build links in material arclength once. A shorter fibre does not
	// pull on a neighbour's root, or on a point beyond its own tip.
	void bindWet( Fit& fit ) {
		std::vector<unsigned> order;
		const auto& curves = data->curves;
		for ( unsigned i = 0; i < curves.size(); ++i )
			if ( curves[i].wetFamily )
				order.push_back( i );
		if ( order.empty() )
			return;
		std::sort( order.begin(), order.end(), [&]( unsigned i, unsigned j ) {
			const auto& a = curves[i];
			const auto& b = curves[j];
			return a.wetFamily == b.wetFamily ? a.wetSlot < b.wetSlot : a.wetFamily < b.wetFamily;
		} );
		std::vector<float> arc( data->samples.size() );
		for ( unsigned i : order ) {
			const auto& c = curves[i];
			for ( unsigned k = c.first + 1; k < c.first + c.count; ++k )
				arc[k] = arc[k - 1] + fit.material[k].reach;
		}
		for ( unsigned first = 0; first < order.size(); ) {
			Family group{};
			group.count = curves[order[first]].wetCount;
			group.begin = unsigned( fit.links.size() );
			for ( unsigned j = 0; j < group.count; ++j ) {
				group.members[j] = order[first + j];
				for ( unsigned k = 0; k < j; ++k ) {
					const Curve* a = &curves[group.members[k]];
					const Curve* b = &curves[group.members[j]];
					if ( arc[a->first + a->count - 1] > arc[b->first + b->count - 1] )
						std::swap( a, b );
					unsigned start = b->first;
					for ( unsigned m = a->first + a->pin; m < a->first + a->count - a->tip; ++m ) {
						while ( start + 2 < b->first + b->count && arc[start + 1] < arc[m] )
							++start;
						if ( start < b->first + b->pin - 1 || start + 1 >= b->first + b->count - b->tip )
							continue;
						float u =
							std::clamp( ( arc[m] - arc[start] ) / fit.material[start + 1].reach, 0.f, 1.f );
						fit.links.push_back( { m, start, u } );
					}
				}
			}
			group.end = unsigned( fit.links.size() );
			fit.families.push_back( group );
			first += group.count;
		}
		film.state.resize( fit.links.size() );
		wetForce.resize( data->samples.size() );
		movingFilms.resize( fit.families.size() );
	}
	// Read unchanged centreline positions. All reactions for a family
	// belong to one worker. Each pair uses equal and opposite impulses,
	// with any pinned share carried by the scalp.
	bool couple( const Family& group, float wet, float fade ) {
		float peak = 0.f;
		for ( unsigned j = 0; j < group.count; ++j ) {
			const auto& c = data->curves[group.members[j]];
			std::fill_n( wetForce.data() + c.first, c.count, V3{} );
		}
		const auto& response = film.base->data;
		const float reach = response.clumpRangeCm + wet * response.wetRangeCm;
		const float end = response.ruptureCm;
		const float strength = wet * response.bridgeStiffnessHz2;
		const auto* f = fitting->material.data();
		for ( unsigned j = group.begin; j < group.end; ++j ) {
			const auto [a, b, t] = fitting->links[j];
			const float s = 1.f - t;
			const auto tangent = nodes[b + 1].point - nodes[b].point;
			const auto d = nodes[b].point + t * tangent - nodes[a].point;
			const auto span = simd_length_squared( tangent );
			const auto lateral = d - tangent * ( simd_dot( d, tangent ) / std::max( 1.e-9f, span ) );
			const auto d2 = simd_length_squared( lateral );
			auto& bridge = film.state[j];
			if ( d2 >= end * end ) {
				peak = std::max( peak, bridge );
				bridge = 0;
				continue;
			}
			const float target = std::exp( -d2 / ( reach * reach ) );
			const auto delta = fade * ( target - bridge );
			peak = std::max( peak, std::abs( delta ) );
			bridge += delta;
			if ( d2 < 1.e-12f || bridge <= 1.e-6f )
				continue;
			const float r = std::sqrt( d2 );
			const float clear = f[a].radius + s * f[b].radius + t * f[b + 1].radius;
			const float pull = std::max( -3.f, 1.f - clear / r ) * bridge * ( 1.f - r / end );
			const float inverse = f[a].invMass + s * s * f[b].invMass + t * t * f[b + 1].invMass;
			const V3 change = lateral * ( pull * strength / inverse );
			wetForce[a] += f[a].invMass * change;
			wetForce[b] -= ( s * f[b].invMass ) * change;
			wetForce[b + 1] -= ( t * f[b + 1].invMass ) * change;
		}
		return peak > 1.e-5f;
	}

	// Derive inertia, aerodynamic loading and bend response once from the
	// settled path. A bundle's measured radius affects contact and shelter,
	// never the fourth power stiffness of an imaginary solid rope.
	void fit( const Curve& c, std::vector<Fibre>& material ) {
		auto* mat = material.data() + c.first;
		const auto* p = data->samples.data() + c.first;
		const unsigned end = c.count - c.tip;
		float span = 0;
		for ( unsigned k = 0; k < c.count; ++k )
			mat[k].radius = std::min( .05f, p[k].radius );
		for ( unsigned j = 1; j < c.count; ++j ) {
			mat[j].reach = simd_distance( p[j].calm, p[j - 1].calm );
			if ( j >= c.pin && j < end )
				span += mat[j].reach;
			mat[j].invMass = 0;
		}
		const auto& style = data->material;
		const float stiffness = std::clamp( 65000.f / ( ( span + 4.5f ) * ( span + 4.5f ) ), 26.f, 750.f );
		float arc = 0.f;
		for ( unsigned j = c.pin; j < end; ++j ) {
			auto& f = mat[j];
			arc += f.reach;
			const float radius = p[j].radius;
			const bool bundled = radius > .055f;
			const float single = bundled ? .0045f + .0012f * std::min( 1.f, radius / 1.2f )
										 : std::clamp( radius, .0018f, .0082f );
			const float gauge = single * style.gauge / .0045f;
			const float area = gauge * gauge;
			f.tangent = simd_normalize( p[std::min( j + 1, c.count - 1 )].calm - p[j - 1].calm );
			f.invMass = 1.f / ( std::max( .01f, f.reach ) * area );
			f.flow = ( bundled ? 1.05f : 1.65f ) / std::max( .48f, gauge );
			const float taper = 1.f - arc / span;
			f.spring = std::min( 5600.f, style.curl * c.memory * stiffness *
											 ( .62f + .38f * std::clamp( area, .36f, 1.85f ) ) *
											 ( .5f + 1.8f * taper * taper ) );
			float root = std::min( arc, c.tip ? span - arc + mat[end].reach : arc );
			root = std::min( 1.f, root / std::min( 8.5f, .52f * span ) );
			f.freedom = root * root * ( 3.f - 2.f * root );
			f.blend = j + 1 < c.count ? f.reach / ( f.reach + mat[j + 1].reach ) : 0.f;
			f.clearance = std::min( 1.2f, radius * .64f + film.base->data.contactLayerCm );
			f.limit = c.tip ? std::min( .72f, .19f * std::min( arc, span - arc + mat[end].reach ) )
							: std::min( .44f * arc, 14.f );
		}
	}

	// The closest point in normalized ellipsoid coordinates is obtained
	// by a clamped projection. Both endpoints matter, including a fixed
	// pin at either end of a guide.
	static float closest( V3 a, V3 b ) {
		const V3 d = b - a;
		return std::clamp( -simd_dot( a, d ) / std::max( 1.e-14f, simd_length_squared( d ) ), 0.f, 1.f );
	}
	// The nearest point supplies a separating plane on the unit ball.
	// Advancing by its gap divided by the fastest approaching endpoint
	// cannot skip a hit on the interpolated local chord.
	static bool crossing( V3 a, V3 b, V3 nextA, V3 nextB, float& along, V3& outward ) {
		const V3 da = nextA - a, db = nextB - b;
		float t = 0;
		for ( int pass = 0; pass < 10; ++pass ) {
			V3 p = a + da * t, q = b + db * t;
			const float f = closest( p, q );
			V3 site = p + ( q - p ) * f;
			float distance = simd_length( site );
			if ( distance < 1.e-5f || ( pass == 0 && distance < .995f ) )
				return false;
			V3 normal = site / distance;
			const float closing = std::max( -simd_dot( normal, da ), -simd_dot( normal, db ) );
			if ( closing <= 0.f )
				return false;
			if ( distance <= 1.00001f ) {
				if ( simd_dot( normal, nextA + ( nextB - nextA ) * f ) >= 1.f )
					return false;
				along = f;
				outward = normal;
				return true;
			}
			t += ( distance - 1.f ) / closing;
			if ( t >= 1.f )
				return false;
		}
		return false;
	}
	unsigned overlapping( V3 low, V3 high, unsigned* candidates ) const {
		unsigned count = 0;
		for ( unsigned i = 0; i < hulls.size(); ++i ) {
			const auto& h = hulls[i];
			if ( !simd_any( ( h.low > high ) | ( h.high < low ) ) )
				candidates[count++] = i;
		}
		return count;
	}
	// Repose the whole moving link, then resolve tangential motion
	// relative to the contacted material point in the velocity pass.
	bool contacts( const Curve& c, Block& block, unsigned count, bool refine = false ) const {
		if ( !count )
			return false;
		Work* s = block.rows.data();
		const auto* rest = data->samples.data() + c.first;
		const auto* mat = fitting->material.data() + c.first;
		const unsigned end = c.count - c.tip;
		bool swept = false, corrected = false;
		for ( unsigned j = c.pin; j < end + unsigned( c.tip != 0 ); ++j ) {
			auto& a = s[j - 1];
			auto& b = s[j];
			const float padding = j == end ? mat[j - 1].clearance : mat[j].clearance;
			for ( unsigned k = 0; k < count; ++k ) {
				const unsigned index = block.candidates[k];
				const auto& h = hulls[index];
				const auto low = simd_min( simd_min( a.wanted, b.wanted ), simd_min( a.before, b.before ) );
				const auto high = simd_max( simd_max( a.wanted, b.wanted ), simd_max( a.before, b.before ) );
				if ( simd_any( ( h.low > high ) | ( h.high < low ) ) )
					continue;
				const V3 radius = h.radii + padding, inverse = 1.f / radius;
				const V3 q0 = simd_mul( a.wanted - h.centre, h.axes ) * inverse;
				const V3 q1 = simd_mul( b.wanted - h.centre, h.axes ) * inverse;
				float u = closest( q0, q1 );
				V3 site = q0 + u * ( q1 - q0 );
				const float d2 = simd_length_squared( site );
				// Apply the continuous test only when movement can reach
				// this surface, or escape through its opposite wall.
				const V3 start0 = simd_mul( a.before - h.prior, h.last ) * inverse;
				const V3 start1 = simd_mul( b.before - h.prior, h.last ) * inverse;
				const V3 prior = start0 + u * ( start1 - start0 );
				bool crossed = false;
				V3 unit{};
				if ( refine ) {
					if ( d2 >= 1.f )
						continue;
				} else if ( d2 >= 1.f || simd_dot( site, prior ) <= 0.f ) {
					const auto speed2 =
						std::max( simd_length_squared( q0 - start0 ), simd_length_squared( q1 - start1 ) );
					if ( d2 >= 1.f && d2 > 1.f + speed2 + 2.f * std::sqrt( speed2 ) )
						continue;
					crossed = crossing( start0, start1, q0, q1, u, unit );
					if ( !crossed && d2 >= 1.f )
						continue;
					site = q0 + u * ( q1 - q0 );
				}
				// Compare like material points in the same normalized axes.
				// A registered collision shape can already overlap the groom
				// at equilibrium. Only an increase in penetration should push.
				const auto localRest = [&]( unsigned point ) {
					return simd_mul( rest[point].calm - h.bindCentre, h.bindAxes ) * inverse;
				};
				const auto r0 = localRest( j - 1 ), r1 = localRest( j );
				const auto fitted = r0 + u * ( r1 - r0 );
				const float level = std::min( 1.f, simd_length_squared( fitted ) );
				if ( !crossed ) {
					if ( d2 >= level - 1.e-6f )
						continue;
					if ( d2 > 1.e-12f )
						unit = site / std::sqrt( d2 );
					else if ( simd_length_squared( prior ) > 1.e-12f )
						unit = simd_normalize( prior );
					else if ( level > 0.f )
						unit = simd_normalize( fitted );
					else
						continue;
				}
				const float pressure = std::sqrt( level ) - simd_dot( site, unit );
				if ( pressure <= 1.e-6f )
					continue;
				const V3 gradient = simd_mul( h.axes, unit * inverse );
				const auto n = simd_normalize( gradient );
				const float depth = std::min( crossed ? 2.25f : .62f, pressure / simd_length( gradient ) );
				const V3 patch = radius * unit;
				const V3 slip = h.centre - h.prior + simd_mul( h.axes, patch ) - simd_mul( h.last, patch );
				const float va = mat[j - 1].invMass * ( 1.f - u ), vb = mat[j].invMass * u;
				const float den = va * ( 1.f - u ) + vb * u;
				if ( den < 1.e-10f )
					continue;
				corrected = true;
				auto push = [&]( Work& w, float scale ) {
					const float shift = std::min( depth * scale, 2.25f );
					w.wanted += n * shift;
					if ( shift > w.pressure ) {
						w.pressure = shift;
						w.normal = n;
						w.slip = slip;
					}
				};
				// A fast driver can cross an entire hair in one step.
				// Carry the remaining free span and share the displacement
				// up to the actual pin so a single short edge cannot flip.
				if ( crossed && !c.tip && depth > .085f * mat[j].reach ) {
					const float steps = std::max( 1.f, float( j - c.pin ) + u );
					for ( unsigned m = c.pin; m < end; ++m ) {
						const float weight = std::min( 1.f, float( m + 1 - c.pin ) / steps );
						if ( m == j - 1 || m == j )
							push( s[m], weight );
						else
							s[m].wanted += depth * weight * n;
					}
					swept = true;
				} else {
					push( a, va / den );
					push( b, vb / den );
				}
			}
		}
		return refine ? corrected : swept;
	}
	// A span attached at both ends cannot follow just one end. Solve the
	// linearized segment length constraints as a tridiagonal system. The
	// two endpoint inverse masses are zero, so neither pivot can creep.
	// A mobile object exchanges motion with each strand link where it
	// actually touches. The material fraction determines both endpoint
	// loads. A pinned end has zero inverse mass and cannot be dragged.
	bool comb( const Curve& c, Work* s, const fibre::Sweep& sweep, V3 low, V3 high, float friction ) const {
		constexpr float maxRadius = .05f;
		if ( !sweep.overlaps( low - maxRadius, high + maxRadius ) )
			return false;
		const auto* mat = fitting->material.data() + c.first;
		const unsigned end = c.count - c.tip;
		bool loaded = false;
		for ( unsigned k = 0; k < sweep.count; ++k ) {
			const auto& tool = sweep.links[k];
			if ( !tool.overlaps( low - maxRadius, high + maxRadius ) )
				continue;
			for ( unsigned j = c.pin; j < end + unsigned( c.tip != 0 ); ++j ) {
				auto& a = s[j - 1];
				auto& b = s[j];
				const float radius = std::max( mat[j].radius, mat[j - 1].radius );
				const auto lo =
					simd_min( simd_min( a.before, b.before ), simd_min( a.wanted, b.wanted ) ) - radius;
				const auto hi =
					simd_max( simd_max( a.before, b.before ), simd_max( a.wanted, b.wanted ) ) + radius;
				if ( !tool.overlaps( lo, hi ) )
					continue;
				fibre::Sweep::Contact hit;
				if ( !tool.contact( a.before, b.before, a.wanted, b.wanted, radius, hit ) )
					continue;
				const auto u = hit.fraction;
				const float va = ( 1.f - u ) * mat[j - 1].invMass, vb = u * mat[j].invMass;
				const float mass = ( 1.f - u ) * va + u * vb;
				if ( mass < 1.e-10f )
					continue;
				const auto slip =
					hit.travel - ( 1.f - u ) * ( a.wanted - a.before ) - u * ( b.wanted - b.before );
				const auto tangent = slip - hit.normal * simd_dot( slip, hit.normal );
				const auto step = hit.normal * hit.depth + limit( tangent, friction * hit.depth );
				const auto move = [&]( Work& w, float weight ) {
					const auto d = limit( ( weight / mass ) * step, .38f );
					w.wanted += d;
					// Tangential work has already been applied at this point.
					// Other surfaces keep independent friction in the velocity solve.
				};
				if ( va > 0.f )
					move( a, va );
				if ( vb > 0.f )
					move( b, vb );
				loaded = true;
			}
		}
		return loaded;
	}
	void anchored( const Curve& c, Work* s ) const {
		const auto* mat = fitting->material.data() + c.first;
		const auto end = c.count - c.tip;
		for ( int pass = 0; pass < 8; ++pass )
			fibreTension(
				c.pin, end, s, [&]( unsigned j ) -> V3& { return s[j].wanted; },
				[&]( unsigned j ) { return mat[j].invMass; }, [&]( unsigned j ) { return mat[j].reach; },
				[&]( unsigned j ) -> V3 {
					const auto* p = data->samples.data() + c.first;
					return ( p[j].calm - p[j - 1].calm ) / mat[j].reach;
				} );
	}
	template <class Field>
	void integrate( const Curve& c, const Loads& load, const Field& bulk, Block& block,
					const fibre::Sweep& pads ) {
		const auto& response = film.base->data;
		const auto end = c.count - c.tip;
		const auto* p = data->samples.data() + c.first;
		const auto* mat = fitting->material.data() + c.first;
		auto* node = nodes.data() + c.first;
		auto* s = block.rows.data();
		const float bend = std::min( 4950.f, 3200.f * data->material.curl / load.mass );
		V3 lo = p[c.pin - 1].calm, hi = lo;
		s[c.pin - 1] = { lo, lo, {}, 0, 0 };
		if ( c.tip )
			s[end] = { p[end].calm, p[end].calm, {}, 0, 0 };

		for ( unsigned j = c.pin; j < end; ++j ) {
			const auto& m = mat[j];
			auto& a = s[j];
			a.before = node[j].point;
			a.priorVelocity = node[j].velocity;
			a.pressure = 0.f;
			const auto d = a.before - p[j].calm;
			const auto parent = node[j - 1].point - p[j - 1].calm;
			const auto relative = point( load.wind, a.before ) - node[j].velocity;
			const auto axis =
				fibreAxis( node[std::min( j + 1, c.count - 1 )].point - node[j - 1].point, m.tangent );
			const auto axial = axis * simd_dot( relative, axis );
			const auto across = relative - axial;
			const float resistance = m.flow * load.loss * ( 1.f - .56f * c.shelter );
			const auto drag =
				resistance * ( response.axialDragHz * axial +
							   ( response.crossDragHz + load.transverse * simd_length( across ) ) * across );
			const auto target = bulk( p[j].calm );
			const auto pull = m.spring / load.mass;
			const float entrain = c.shelter * ( 95.f + 115.f * load.wet );
			V3 force = ( entrain + pull ) * ( target - d );
			if ( load.wet > 0.f && c.wetFamily )
				force += wetForce[c.first + j];
			// Penalize changes of curvature relative to the authored
			// bend, not the absolute curvature of a curl.
			if ( j + 1 < c.count ) {
				const auto next = node[j + 1].point - p[j + 1].calm;
				force += bend * ( parent + m.blend * ( next - parent ) - d );
			}
			const auto impulse = point( load.accel, a.before );
			const float free = m.freedom * ( 1.f - .52f * c.shelter );
			const auto change = dt * ( force + free * ( load.gravity + drag ) ) - free * impulse;
			const float damping = 1.f + dt * ( response.dryDampingHz + 7.f * c.shelter +
											   5.f * ( 1.f - m.freedom ) + response.wetDampingHz * load.wet );
			auto velocity = limit( ( node[j].velocity + change ) / damping, 270.f );
			a.wanted = p[j].calm + limit( d + dt * velocity, m.limit );
			lo = simd_min( lo, simd_min( a.wanted, a.before ) );
			hi = simd_max( hi, simd_max( a.wanted, a.before ) );
		}
		if ( c.tip ) {
			lo = simd_min( lo, s[end].wanted );
			hi = simd_max( hi, s[end].wanted );
		}
		const auto count = overlapping( lo, hi, block.candidates.data() );
		const bool swept = contacts( c, block, count );
		const bool touched =
			pads.count &&
			comb( c, s, pads, lo, hi, std::lerp( response.contactFriction, response.wetFriction, load.wet ) );
		if ( c.tip ) {
			// Limit a doubly attached predictor by the shortest adjacent
			// span before the inextensibility linearization.
			for ( unsigned j = c.pin; j < end; ++j )
				s[j].wanted = s[j].before + limit( s[j].wanted - s[j].before,
												   .095f * std::min( mat[j].reach, mat[j + 1].reach ) );
			anchored( c, s );
		}
		// A very short edge can flip through its parent in a single step.
		// Bound the relative rotation while allowing common travel.
		auto swingAxis = [&]( unsigned j, V3 target, V3 parent ) {
			const auto rest = p[j].calm - p[j - 1].calm;
			const auto before = s[j].before - s[j - 1].before;
			const float reach = mat[j].reach;
			const auto aimed = rest + limit( target - parent - rest, fibreBendRatio * reach );
			const auto edge = before + limit( aimed - before, ( swept	  ? .82f
																: touched ? .155f
																		  : .085f ) *
																  reach );
			return simd_normalize( edge );
		};
		// Inextensibility can move the original contact to a new part
		// of a link. Rebuild only endpoint constraints for a fast hit.
		if ( swept ) {
			for ( int pass = 0; pass < 3; ++pass ) {
				for ( unsigned j = c.pin; j < end; ++j ) {
					const auto parent = s[j - 1].wanted;
					s[j].wanted = parent + mat[j].reach * swingAxis( j, s[j].wanted, parent );
				}
				if ( !contacts( c, block, count, true ) )
					break;
			}
		}
		// Feed a fraction of a child's rejected travel back to the
		// upstream velocity, so tip load reaches the parent next tick.
		for ( unsigned j = c.pin; j < end; ++j ) {
			auto& a = s[j];
			V3 target = a.wanted;
			if ( !c.tip ) {
				const auto parent = node[j - 1].point;
				const auto axis = swingAxis( j, target, parent );
				target = parent + mat[j].reach * axis;
				if ( j > c.pin )
					node[j - 1].velocity +=
						.18f *
						limit( axis * simd_dot( axis, a.wanted - target ) * float( SimulationHz ), 80.f );
			}
			auto step = target - a.before;
			if ( a.pressure > 0.f ) {
				const auto relative = step - a.slip;
				const auto tangent = relative - a.normal * simd_dot( a.normal, relative );
				const float friction = std::lerp( response.contactFriction, response.wetFriction, load.wet );
				step -= limit( tangent, friction * a.pressure );
			}
			node[j] = { target, limit( step * float( SimulationHz ), 270.f ) };
		}
		// Form the local frame from the swings of the two *edges*.
		// A centered chord of a hairpin can be nearly zero and reverse
		// direction when both component edges rotate by only a few degrees.
		auto swing = [&]( unsigned j ) {
			const auto rest = p[j].calm - p[j - 1].calm;
			const auto live = node[j].point - node[j - 1].point;
			const float length = mat[j].reach * simd_length( live );
			const float w = length + simd_dot( rest, live );
			if ( w <= 1.e-6f * length )
				return V4{ 0, 0, 0, 1 };
			return simd_normalize( simd_make_float4( simd_cross( rest, live ), w ) );
		};
		V4 a = swing( c.pin );
		for ( unsigned j = c.pin; j < end; ++j ) {
			const V4 b = j + 1 < c.count ? swing( j + 1 ) : a;
			const V4 q = simd_normalize( a + mat[j].blend * ( b - a ) );
			a = b;
			// A loaded but motionless span carries a constant feedback
			// impulse from its child. Test actual travel and change in
			// memory so static tension alone cannot prevent sleep.
			if ( block.peak2 < FibreRest::speed2 ) {
				const auto physical = ( node[j].point - s[j].before ) * float( SimulationHz );
				const auto change = node[j].velocity - s[j].priorVelocity;
				block.peak2 = std::max(
					block.peak2, std::max( simd_length_squared( physical ), simd_length_squared( change ) ) );
			}
			const auto shift = node[j].point - rotateGuide( q, p[j].calm );
			frames[c.first + j] = { q, simd_make_float4( shift, 0 ) };
		}
	}
};
} // namespace orra
