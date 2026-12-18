#pragma once
#include "Engine/Core/Config.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Engine/Graph/Spring.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Game/Characters/Garments/FibrePose.hpp"
#include "Game/Characters/Garments/FibreSweep.hpp"
#include "Resources/Generated/FibreProperty.hpp"
#include "Game/Characters/Nell/StrandDigest.hpp"
#include "Game/Characters/Nell/StrandStudy.hpp"
#include <bit>
#include <memory>
#include <span>
#include <string_view>
#include <type_traits>
#if defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace game::orra::characters::nell {

struct StrandMotionConfig {
	uint32_t blockTargetPoints = 1024u;
	float velocityBlendGain = 0.38f;
	float hullOuterPaddingCm = 1.2f;
	float maxFibreRadiusCm = 0.05f;
	float bundledRadiusThresholdCm = 0.055f;
	float stiffnessNumerator = 65000.f;
	float stiffnessSpanOffsetCm = 4.5f;
	float stiffnessMin = 26.f;
	float stiffnessMax = 750.f;
	float maxSpringHz2 = 5600.f;
	float maxClearanceCm = 1.2f;
	float maxFreeLimitCm = 14.f;
	float anchoredTipLimitCm = 0.72f;
	float wetBridgePeakEps = 1.e-5f;

	[[nodiscard]] static constexpr StrandMotionConfig defaults() noexcept { return {}; }

	[[nodiscard]] static ::engine::core::ConfigResult<StrandMotionConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		StrandMotionConfig cfg{};
		cfg.blockTargetPoints = r.requireUint( "block_target_points", 32u, 65536u );
		cfg.velocityBlendGain = r.requireFloat( "velocity_blend_gain", 0.01f, 1.f );
		cfg.hullOuterPaddingCm = r.requireFloat( "hull_outer_padding_cm", 0.f, 20.f );
		cfg.maxFibreRadiusCm = r.requireFloat( "max_fibre_radius_cm", 1.e-4f, 2.f );
		cfg.bundledRadiusThresholdCm = r.requireFloat( "bundled_radius_threshold_cm", 1.e-4f, 2.f );
		cfg.stiffnessNumerator = r.requireFloat( "stiffness_numerator", 1.f, 1.e7f );
		cfg.stiffnessSpanOffsetCm = r.requireFloat( "stiffness_span_offset_cm", 0.1f, 100.f );
		cfg.stiffnessMin = r.requireFloat( "stiffness_min", 0.1f, 1.e4f );
		cfg.stiffnessMax = r.requireFloat( "stiffness_max", 0.1f, 1.e5f );
		cfg.maxSpringHz2 = r.requireFloat( "max_spring_hz2", 1.f, 1.e6f );
		cfg.maxClearanceCm = r.requireFloat( "max_clearance_cm", 0.f, 20.f );
		cfg.maxFreeLimitCm = r.requireFloat( "max_free_limit_cm", 0.1f, 100.f );
		cfg.anchoredTipLimitCm = r.requireFloat( "anchored_tip_limit_cm", 0.01f, 50.f );
		cfg.wetBridgePeakEps = r.requireFloat( "wet_bridge_peak_eps", 1.e-8f, 0.1f );
		if ( r.ok() && cfg.stiffnessMin > cfg.stiffnessMax ) {
			r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "stiffness_min",
					"stiffness_min must not exceed stiffness_max" );
		}
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<StrandMotionConfig>( std::move( status ).error() );
		return ::engine::core::configOk<StrandMotionConfig>( cfg );
	}
};

} // namespace game::orra::characters::nell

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
#if defined( __aarch64__ )
			auto& plan = fit->blockPlans.emplace_back();
			struct Bucket {
				uint32_t count, pin;
				std::vector<uint32_t> members;
			};
			std::vector<Bucket> buckets;
			for ( unsigned ci = block.first; ci < block.last; ++ci ) {
				const auto& c = curves[ci];
				if ( c.tip != 0 ) {
					plan.anchoredCurves.push_back( ci );
					continue;
				}
				auto it = std::find_if( buckets.begin(), buckets.end(), [&]( const Bucket& b ) {
					return b.count == c.count && b.pin == c.pin;
				} );
				if ( it == buckets.end() )
					buckets.push_back( { c.count, c.pin, { ci } } );
				else
					it->members.push_back( ci );
			}
			for ( const auto& bucket : buckets ) {
				for ( size_t off = 0; off < bucket.members.size(); off += 4 ) {
					Batch4 batch{};
					batch.count = bucket.count;
					batch.pin = bucket.pin;
					batch.lanes = uint32_t( std::min<size_t>( 4, bucket.members.size() - off ) );
					for ( uint32_t l = 0; l < 4; ++l )
						batch.curves[l] = bucket.members[off + ( l < batch.lanes ? l : 0 )];
					const uint32_t lm[4] = { batch.lanes > 0 ? ~0u : 0u, batch.lanes > 1 ? ~0u : 0u,
											 batch.lanes > 2 ? ~0u : 0u, batch.lanes > 3 ? ~0u : 0u };
					batch.laneMask = vld1q_u32( lm );
					const float sh[4] = { curves[batch.curves[0]].shelter, curves[batch.curves[1]].shelter,
										  curves[batch.curves[2]].shelter, curves[batch.curves[3]].shelter };
					batch.shelter = vld1q_f32( sh );
					batch.hasWet = false;
					for ( uint32_t l = 0; l < batch.lanes; ++l )
						batch.hasWet |= curves[batch.curves[l]].wetFamily != 0;
					batch.soaOffset = uint32_t( fit->soa.size() );
					fit->soa.resize( fit->soa.size() + batch.count );
					auto* soa = fit->soa.data() + batch.soaOffset;
					const auto* samp = next.data->samples.data();
					const auto* matAll = fit->material.data();
					for ( uint32_t j = 0; j < batch.count; ++j ) {
						const uint32_t s0 = curves[batch.curves[0]].first + j;
						const uint32_t s1 = curves[batch.curves[1]].first + j;
						const uint32_t s2 = curves[batch.curves[2]].first + j;
						const uint32_t s3 = curves[batch.curves[3]].first + j;
						auto& row = soa[j];
						row.calmX = pack4( samp[s0].calm.x, samp[s1].calm.x, samp[s2].calm.x, samp[s3].calm.x );
						row.calmY = pack4( samp[s0].calm.y, samp[s1].calm.y, samp[s2].calm.y, samp[s3].calm.y );
						row.calmZ = pack4( samp[s0].calm.z, samp[s1].calm.z, samp[s2].calm.z, samp[s3].calm.z );
						if ( j > 0 ) {
							const V3 e0 = samp[s0].calm - samp[s0 - 1].calm;
							const V3 e1 = samp[s1].calm - samp[s1 - 1].calm;
							const V3 e2 = samp[s2].calm - samp[s2 - 1].calm;
							const V3 e3 = samp[s3].calm - samp[s3 - 1].calm;
							row.restX = pack4( e0.x, e1.x, e2.x, e3.x );
							row.restY = pack4( e0.y, e1.y, e2.y, e3.y );
							row.restZ = pack4( e0.z, e1.z, e2.z, e3.z );
						} else {
							row.restX = row.restY = row.restZ = vdupq_n_f32( 0.f );
						}
						row.tanX = pack4( matAll[s0].tangent.x, matAll[s1].tangent.x, matAll[s2].tangent.x,
										  matAll[s3].tangent.x );
						row.tanY = pack4( matAll[s0].tangent.y, matAll[s1].tangent.y, matAll[s2].tangent.y,
										  matAll[s3].tangent.y );
						row.tanZ = pack4( matAll[s0].tangent.z, matAll[s1].tangent.z, matAll[s2].tangent.z,
										  matAll[s3].tangent.z );
						row.reach =
							pack4( matAll[s0].reach, matAll[s1].reach, matAll[s2].reach, matAll[s3].reach );
						row.flow = pack4( matAll[s0].flow, matAll[s1].flow, matAll[s2].flow, matAll[s3].flow );
						row.spring =
							pack4( matAll[s0].spring, matAll[s1].spring, matAll[s2].spring, matAll[s3].spring );
						row.freedom = pack4( matAll[s0].freedom, matAll[s1].freedom, matAll[s2].freedom,
											 matAll[s3].freedom );
						row.blend =
							pack4( matAll[s0].blend, matAll[s1].blend, matAll[s2].blend, matAll[s3].blend );
						row.limit =
							pack4( matAll[s0].limit, matAll[s1].limit, matAll[s2].limit, matAll[s3].limit );
					}
					plan.batches.push_back( batch );
				}
			}
			if ( !plan.batches.empty() ) {
				block.bx.resize( longest );
				block.by.resize( longest );
				block.bz.resize( longest );
				block.pvx.resize( longest );
				block.pvy.resize( longest );
				block.pvz.resize( longest );
				block.wx.resize( longest );
				block.wy.resize( longest );
				block.wz.resize( longest );
				block.nvx.resize( longest );
				block.nvy.resize( longest );
				block.nvz.resize( longest );
				block.slx.resize( longest );
				block.sly.resize( longest );
				block.slz.resize( longest );
				block.nmx.resize( longest );
				block.nmy.resize( longest );
				block.nmz.resize( longest );
				block.press.resize( longest );
			}
#endif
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
		float shift2 = 0.f, rotFrob2 = 0.f;
		bool stationary = true;
	};
	struct Loads {
		M4 accel, wind;
		V3 gravity;
		float mass, loss, wet, transverse;
	};
#if defined( __aarch64__ )
	struct SoaRow {
		float32x4_t calmX, calmY, calmZ;
		float32x4_t restX, restY, restZ;
		float32x4_t tanX, tanY, tanZ;
		float32x4_t reach, flow, spring, freedom, blend, limit;
	};
	struct Batch4 {
		uint32_t curves[4];
		uint32_t count, pin, lanes, soaOffset;
		uint32x4_t laneMask;
		float32x4_t shelter;
		bool hasWet;
	};
	struct BlockPlan {
		std::vector<Batch4> batches;
		std::vector<unsigned> anchoredCurves;
	};
#endif
	struct Block {
		unsigned first, last;
		std::vector<Work> rows;
		std::vector<unsigned> candidates;
#if defined( __aarch64__ )
		std::vector<float32x4_t> bx, by, bz;
		std::vector<float32x4_t> pvx, pvy, pvz;
		std::vector<float32x4_t> wx, wy, wz;
		std::vector<float32x4_t> nvx, nvy, nvz;
		std::vector<float32x4_t> slx, sly, slz;
		std::vector<float32x4_t> nmx, nmy, nmz;
		std::vector<float32x4_t> press;
#endif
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
#if defined( __aarch64__ )
		std::vector<SoaRow> soa;
		std::vector<BlockPlan> blockPlans;
#endif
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
			bool hullMoved = simd_any( h.centre != h.prior );
			for ( unsigned k = 0; k < 3; ++k )
				hullMoved |= simd_any( h.axes.columns[k] != h.last.columns[k] );
			h.stationary = !hullMoved;
			if ( hullMoved ) {
				h.shift2 = simd_length_squared( h.centre - h.prior );
				h.rotFrob2 = simd_length_squared( h.axes.columns[0] - h.last.columns[0] ) +
							 simd_length_squared( h.axes.columns[1] - h.last.columns[1] ) +
							 simd_length_squared( h.axes.columns[2] - h.last.columns[2] );
			} else {
				h.shift2 = 0.f;
				h.rotFrob2 = 0.f;
			}
			moved |= hullMoved;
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
			const float fade = ::engine::graph::expDecay( 0.f, 1.f, 1.f / response.bridgeSeconds, dt );
			run( families.size(), 8,
				 [&]( size_t i ) { movingFilms[i] = couple( families[i], air.wetFraction, fade ); } );
		} else if ( lastAir.wetFraction > 0.f )
			std::fill( film.state.begin(), film.state.end(), 0.f );
		run( blocks.size(), 1, [&]( size_t k ) {
			auto& block = blocks[k];
			block.peak2 = 0;
#if defined( __aarch64__ )
			const auto& plan = fitting->blockPlans[k];
			for ( const auto& batch : plan.batches )
				integrate4( batch, load, bulk, block, pads );
			for ( unsigned j : plan.anchoredCurves )
				integrate( data->curves[j], load, bulk, block, pads );
#else
			for ( unsigned j = block.first; j < block.last; ++j )
				integrate( data->curves[j], load, bulk, block, pads );
#endif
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
		const float reach2 = reach * reach;
		const float end = response.ruptureCm;
		const float end2 = end * end;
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
			if ( d2 >= end2 ) {
				peak = std::max( peak, bridge );
				bridge = 0;
				continue;
			}
			const float target = std::exp( -d2 / reach2 );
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
	// Returns bit 0 = swept, bit 1 = corrected.
	uint8_t contacts( const Curve& c, Block& block, unsigned count, bool refine = false ) const {
		if ( !count )
			return 0;
		Work* s = block.rows.data();
		const auto* rest = data->samples.data() + c.first;
		const auto* mat = fitting->material.data() + c.first;
		const unsigned end = c.count - c.tip;
		bool swept = false, corrected = false;
		float padCache[32];
		V3 invCache[32];
		float maxInv2Cache[32];
		V3 prevW[32];
		const unsigned cachedCount = std::min( count, 32u );
		for ( unsigned k = 0; k < cachedCount; ++k )
			padCache[k] = -1.f;
		uint32_t prevValidMask = 0u;
		for ( unsigned j = c.pin; j < end + unsigned( c.tip != 0 ); ++j ) {
			auto& a = s[j - 1];
			auto& b = s[j];
			const float padding = j == end ? mat[j - 1].clearance : mat[j].clearance;
			V3 low = simd_min( simd_min( a.wanted, b.wanted ), simd_min( a.before, b.before ) );
			V3 high = simd_max( simd_max( a.wanted, b.wanted ), simd_max( a.before, b.before ) );
			uint32_t nextValidMask = 0u;
			for ( unsigned k = 0; k < count; ++k ) {
				const unsigned index = block.candidates[k];
				const auto& h = hulls[index];
				if ( simd_any( ( h.low > high ) | ( h.high < low ) ) )
					continue;
				const V3 radius = h.radii + padding;
				V3 inverse;
				float maxInv2;
				if ( k < 32u ) {
					if ( padCache[k] != padding ) {
						padCache[k] = padding;
						invCache[k] = 1.f / radius;
						const float mi = simd_reduce_max( invCache[k] );
						maxInv2Cache[k] = mi * mi;
					}
					inverse = invCache[k];
					maxInv2 = maxInv2Cache[k];
				} else {
					inverse = 1.f / radius;
					const float mi = simd_reduce_max( inverse );
					maxInv2 = mi * mi;
				}
				const V3 w0 = ( k < 32u && ( prevValidMask & ( 1u << k ) ) )
								  ? prevW[k]
								  : simd_mul( a.wanted - h.centre, h.axes );
				const V3 w1 = simd_mul( b.wanted - h.centre, h.axes );
				if ( k < 32u ) {
					prevW[k] = w1;
					nextValidMask |= ( 1u << k );
				}
				const V3 q0 = w0 * inverse;
				const V3 q1 = w1 * inverse;
				float u = closest( q0, q1 );
				V3 site = q0 + u * ( q1 - q0 );
				const float d2 = simd_length_squared( site );
				// Apply the continuous test only when movement can reach
				// this surface, or escape through its opposite wall.
				bool crossed = false;
				V3 unit{};
				V3 prior{};
				bool havePrior = false;
				if ( refine ) {
					if ( d2 >= 1.f )
						continue;
				} else {
					if ( d2 >= 1.f ) {
						const float ptMove2 = std::max( simd_length_squared( a.wanted - a.before ),
														simd_length_squared( b.wanted - b.before ) );
						const float bound2 =
							h.stationary
								? ( 1.01f * ptMove2 * maxInv2 + 1.e-8f )
								: ( 3.03f *
										( ptMove2 +
										  1.02f *
											  std::max( simd_length_squared( w0 ), simd_length_squared( w1 ) ) *
											  h.rotFrob2 +
										  h.shift2 ) *
										maxInv2 +
									1.e-8f );
						const float bDiff = d2 - 1.f - bound2;
						if ( bDiff > 0.f && bDiff * bDiff > 4.f * bound2 )
							continue;
					}
					const V3 start0 = simd_mul( a.before - h.prior, h.last ) * inverse;
					const V3 start1 = simd_mul( b.before - h.prior, h.last ) * inverse;
					prior = start0 + u * ( start1 - start0 );
					havePrior = true;
					if ( d2 >= 1.f || simd_dot( site, prior ) <= 0.f ) {
						const float speed2 =
							std::max( simd_length_squared( q0 - start0 ), simd_length_squared( q1 - start1 ) );
						const float diff = d2 - 1.f - speed2;
						if ( d2 >= 1.f && diff > 0.f && diff * diff > 4.f * speed2 )
							continue;
						crossed = crossing( start0, start1, q0, q1, u, unit );
						if ( !crossed && d2 >= 1.f )
							continue;
						site = q0 + u * ( q1 - q0 );
					}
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
					else {
						if ( !havePrior ) {
							const V3 start0 = simd_mul( a.before - h.prior, h.last ) * inverse;
							const V3 start1 = simd_mul( b.before - h.prior, h.last ) * inverse;
							prior = start0 + u * ( start1 - start0 );
						}
						if ( simd_length_squared( prior ) > 1.e-12f )
							unit = simd_normalize( prior );
						else if ( level > 0.f )
							unit = simd_normalize( fitted );
						else
							continue;
					}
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
				prevValidMask = 0u;
				nextValidMask = 0u;
				low = simd_min( simd_min( a.wanted, b.wanted ), simd_min( a.before, b.before ) );
				high = simd_max( simd_max( a.wanted, b.wanted ), simd_max( a.before, b.before ) );
			}
			prevValidMask = nextValidMask;
		}
		return uint8_t( ( swept ? 1u : 0u ) | ( corrected ? 2u : 0u ) );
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
			const auto target = [&]() {
				if constexpr ( std::is_invocable_v<const Field&, unsigned, V3> )
					return bulk( c.first + j, p[j].calm );
				else
					return bulk( p[j].calm );
			}();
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
		const bool swept = ( contacts( c, block, count ) & 1u ) != 0;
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
				if ( !( contacts( c, block, count, true ) & 2u ) )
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

#if defined( __aarch64__ )
	static inline float32x4_t pack4( float a, float b, float c, float d ) {
		const float v[4] = { a, b, c, d };
		return vld1q_f32( v );
	}
	static inline void setLane( float32x4_t& v, unsigned lane, float x ) {
		alignas( 16 ) float tmp[4];
		vst1q_f32( tmp, v );
		tmp[lane] = x;
		v = vld1q_f32( tmp );
	}
	static inline float32x4_t dot3( float32x4_t ax, float32x4_t ay, float32x4_t az, float32x4_t bx,
									float32x4_t by, float32x4_t bz ) {
		return vaddq_f32( vaddq_f32( vmulq_f32( ax, bx ), vmulq_f32( ay, by ) ), vmulq_f32( az, bz ) );
	}
	static inline void limit4( float32x4_t& x, float32x4_t& y, float32x4_t& z, float32x4_t amount ) {
		const float32x4_t d = dot3( x, y, z, x, y, z );
		const float32x4_t a2 = vmulq_f32( amount, amount );
		const uint32x4_t over = vcgtq_f32( d, a2 );
		if ( vmaxvq_u32( over ) ) {
			const float32x4_t safeD = vbslq_f32( over, d, vdupq_n_f32( 1.f ) );
			const float32x4_t scale = vdivq_f32( amount, vsqrtq_f32( safeD ) );
			x = vbslq_f32( over, vmulq_f32( x, scale ), x );
			y = vbslq_f32( over, vmulq_f32( y, scale ), y );
			z = vbslq_f32( over, vmulq_f32( z, scale ), z );
		}
	}
	static inline void fibreAxis4( float32x4_t cx, float32x4_t cy, float32x4_t cz, float32x4_t fx,
								   float32x4_t fy, float32x4_t fz, float32x4_t& ox, float32x4_t& oy,
								   float32x4_t& oz ) {
		const float32x4_t l2 = dot3( cx, cy, cz, cx, cy, cz );
		const uint32x4_t ok = vcgtq_f32( l2, vdupq_n_f32( 1.e-10f ) );
		const float32x4_t safeL2 = vbslq_f32( ok, l2, vdupq_n_f32( 1.f ) );
		const float32x4_t len = vsqrtq_f32( safeL2 );
		ox = vbslq_f32( ok, vdivq_f32( cx, len ), fx );
		oy = vbslq_f32( ok, vdivq_f32( cy, len ), fy );
		oz = vbslq_f32( ok, vdivq_f32( cz, len ), fz );
	}
	struct Mat4Bcast {
		float32x4_t c0x, c0y, c0z, c1x, c1y, c1z, c2x, c2y, c2z, c3x, c3y, c3z;
		static Mat4Bcast from( const M4& m ) {
			return {
				vdupq_n_f32( m.columns[0].x ), vdupq_n_f32( m.columns[0].y ), vdupq_n_f32( m.columns[0].z ),
				vdupq_n_f32( m.columns[1].x ), vdupq_n_f32( m.columns[1].y ), vdupq_n_f32( m.columns[1].z ),
				vdupq_n_f32( m.columns[2].x ), vdupq_n_f32( m.columns[2].y ), vdupq_n_f32( m.columns[2].z ),
				vdupq_n_f32( m.columns[3].x ), vdupq_n_f32( m.columns[3].y ), vdupq_n_f32( m.columns[3].z ) };
		}
		void point( float32x4_t px, float32x4_t py, float32x4_t pz, float32x4_t& ox, float32x4_t& oy,
					float32x4_t& oz ) const {
			ox = vaddq_f32(
				vaddq_f32( vaddq_f32( vmulq_f32( c0x, px ), vmulq_f32( c1x, py ) ), vmulq_f32( c2x, pz ) ),
				c3x );
			oy = vaddq_f32(
				vaddq_f32( vaddq_f32( vmulq_f32( c0y, px ), vmulq_f32( c1y, py ) ), vmulq_f32( c2y, pz ) ),
				c3y );
			oz = vaddq_f32(
				vaddq_f32( vaddq_f32( vmulq_f32( c0z, px ), vmulq_f32( c1z, py ) ), vmulq_f32( c2z, pz ) ),
				c3z );
		}
	};

	template <class Field>
	void integrate4( const Batch4& batch, const Loads& load, const Field& bulk, Block& block,
					 const fibre::Sweep& pads ) {
		const unsigned count = batch.count;
		const unsigned pin = batch.pin;
		const unsigned lanes = batch.lanes;
		const Curve* cPtr[4] = { &data->curves[batch.curves[0]], &data->curves[batch.curves[1]],
								 &data->curves[batch.curves[2]], &data->curves[batch.curves[3]] };
		const uint32_t first[4] = { cPtr[0]->first, cPtr[1]->first, cPtr[2]->first, cPtr[3]->first };
		const auto& response = film.base->data;
		const SoaRow* soa = fitting->soa.data() + batch.soaOffset;
		float32x4_t* bx = block.bx.data();
		float32x4_t* by = block.by.data();
		float32x4_t* bz = block.bz.data();
		float32x4_t* pvx = block.pvx.data();
		float32x4_t* pvy = block.pvy.data();
		float32x4_t* pvz = block.pvz.data();
		float32x4_t* wx = block.wx.data();
		float32x4_t* wy = block.wy.data();
		float32x4_t* wz = block.wz.data();
		float32x4_t* nvx = block.nvx.data();
		float32x4_t* nvy = block.nvy.data();
		float32x4_t* nvz = block.nvz.data();
		float32x4_t* slx = block.slx.data();
		float32x4_t* sly = block.sly.data();
		float32x4_t* slz = block.slz.data();
		float32x4_t* nmx = block.nmx.data();
		float32x4_t* nmy = block.nmy.data();
		float32x4_t* nmz = block.nmz.data();
		float32x4_t* press = block.press.data();

		const float32x4_t vZero = vdupq_n_f32( 0.f );
		const float32x4_t vOne = vdupq_n_f32( 1.f );
		const float32x4_t vDt = vdupq_n_f32( dt );
		const float32x4_t vHz = vdupq_n_f32( float( SimulationHz ) );
		const float32x4_t vMaxVel = vdupq_n_f32( 270.f );
		const float32x4_t vBend = vdupq_n_f32( std::min( 4950.f, 3200.f * data->material.curl / load.mass ) );
		const float32x4_t vMassLoad = vdupq_n_f32( load.mass );
		const float32x4_t vLoss = vdupq_n_f32( load.loss );
		const float32x4_t vShelter = batch.shelter;
		const float32x4_t vShelterDrag = vsubq_f32( vOne, vmulq_f32( vdupq_n_f32( .56f ), vShelter ) );
		const float32x4_t vShelterFree = vsubq_f32( vOne, vmulq_f32( vdupq_n_f32( .52f ), vShelter ) );
		const float32x4_t vEntrain = vmulq_f32( vShelter, vdupq_n_f32( 95.f + 115.f * load.wet ) );
		const float32x4_t vDampBase =
			vaddq_f32( vdupq_n_f32( response.dryDampingHz ), vmulq_f32( vdupq_n_f32( 7.f ), vShelter ) );
		const float32x4_t vWetDamp = vdupq_n_f32( response.wetDampingHz * load.wet );
		const float32x4_t vFive = vdupq_n_f32( 5.f );
		const float32x4_t vAxialDrag = vdupq_n_f32( response.axialDragHz );
		const float32x4_t vCrossDrag = vdupq_n_f32( response.crossDragHz );
		const float32x4_t vTransverse = vdupq_n_f32( load.transverse );
		const float32x4_t vGravX = vdupq_n_f32( load.gravity.x );
		const float32x4_t vGravY = vdupq_n_f32( load.gravity.y );
		const float32x4_t vGravZ = vdupq_n_f32( load.gravity.z );
		const Mat4Bcast windM = Mat4Bcast::from( load.wind );
		const Mat4Bcast accelM = Mat4Bcast::from( load.accel );

		// Gather active node state into L1-resident SoA scratch.
		bx[pin - 1] = wx[pin - 1] = soa[pin - 1].calmX;
		by[pin - 1] = wy[pin - 1] = soa[pin - 1].calmY;
		bz[pin - 1] = wz[pin - 1] = soa[pin - 1].calmZ;
		for ( unsigned j = pin; j < count; ++j ) {
			const auto& n0 = nodes[first[0] + j];
			const auto& n1 = nodes[first[1] + j];
			const auto& n2 = nodes[first[2] + j];
			const auto& n3 = nodes[first[3] + j];
			bx[j] = pack4( n0.point.x, n1.point.x, n2.point.x, n3.point.x );
			by[j] = pack4( n0.point.y, n1.point.y, n2.point.y, n3.point.y );
			bz[j] = pack4( n0.point.z, n1.point.z, n2.point.z, n3.point.z );
			pvx[j] = pack4( n0.velocity.x, n1.velocity.x, n2.velocity.x, n3.velocity.x );
			pvy[j] = pack4( n0.velocity.y, n1.velocity.y, n2.velocity.y, n3.velocity.y );
			pvz[j] = pack4( n0.velocity.z, n1.velocity.z, n2.velocity.z, n3.velocity.z );
		}

		float32x4_t loX = soa[pin - 1].calmX, hiX = loX;
		float32x4_t loY = soa[pin - 1].calmY, hiY = loY;
		float32x4_t loZ = soa[pin - 1].calmZ, hiZ = loZ;
		const bool wetActive = load.wet > 0.f && batch.hasWet;

		for ( unsigned j = pin; j < count; ++j ) {
			const auto& row = soa[j];
			press[j] = vZero;
			const float32x4_t befX = bx[j], befY = by[j], befZ = bz[j];
			const float32x4_t dX = vsubq_f32( befX, row.calmX );
			const float32x4_t dY = vsubq_f32( befY, row.calmY );
			const float32x4_t dZ = vsubq_f32( befZ, row.calmZ );
			const float32x4_t parX = vsubq_f32( bx[j - 1], soa[j - 1].calmX );
			const float32x4_t parY = vsubq_f32( by[j - 1], soa[j - 1].calmY );
			const float32x4_t parZ = vsubq_f32( bz[j - 1], soa[j - 1].calmZ );

			float32x4_t wpX, wpY, wpZ;
			windM.point( befX, befY, befZ, wpX, wpY, wpZ );
			const float32x4_t relX = vsubq_f32( wpX, pvx[j] );
			const float32x4_t relY = vsubq_f32( wpY, pvy[j] );
			const float32x4_t relZ = vsubq_f32( wpZ, pvz[j] );

			const unsigned nextIdx = j + 1 < count ? j + 1 : count - 1;
			float32x4_t axX, axY, axZ;
			fibreAxis4( vsubq_f32( bx[nextIdx], bx[j - 1] ), vsubq_f32( by[nextIdx], by[j - 1] ),
						vsubq_f32( bz[nextIdx], bz[j - 1] ), row.tanX, row.tanY, row.tanZ, axX, axY, axZ );
			const float32x4_t axDot = dot3( relX, relY, relZ, axX, axY, axZ );
			const float32x4_t axialX = vmulq_f32( axX, axDot );
			const float32x4_t axialY = vmulq_f32( axY, axDot );
			const float32x4_t axialZ = vmulq_f32( axZ, axDot );
			const float32x4_t acrossX = vsubq_f32( relX, axialX );
			const float32x4_t acrossY = vsubq_f32( relY, axialY );
			const float32x4_t acrossZ = vsubq_f32( relZ, axialZ );
			const float32x4_t acrossLen =
				vsqrtq_f32( dot3( acrossX, acrossY, acrossZ, acrossX, acrossY, acrossZ ) );
			const float32x4_t resistance = vmulq_f32( vmulq_f32( row.flow, vLoss ), vShelterDrag );
			const float32x4_t crossCoeff = vaddq_f32( vCrossDrag, vmulq_f32( vTransverse, acrossLen ) );
			const float32x4_t dragX = vmulq_f32(
				resistance, vaddq_f32( vmulq_f32( vAxialDrag, axialX ), vmulq_f32( crossCoeff, acrossX ) ) );
			const float32x4_t dragY = vmulq_f32(
				resistance, vaddq_f32( vmulq_f32( vAxialDrag, axialY ), vmulq_f32( crossCoeff, acrossY ) ) );
			const float32x4_t dragZ = vmulq_f32(
				resistance, vaddq_f32( vmulq_f32( vAxialDrag, axialZ ), vmulq_f32( crossCoeff, acrossZ ) ) );

			float32x4_t tgtX, tgtY, tgtZ;
			if constexpr ( requires( const Field& f, const uint32_t idx[4], float32x4_t v, float32x4_t& o ) {
							   f.eval4( idx, v, v, v, o, o, o );
						   } ) {
				const uint32_t idx4[4] = { first[0] + j, first[1] + j, first[2] + j, first[3] + j };
				bulk.eval4( idx4, row.calmX, row.calmY, row.calmZ, tgtX, tgtY, tgtZ );
			} else {
				V3 t[4];
				for ( unsigned l = 0; l < lanes; ++l ) {
					const unsigned si = first[l] + j;
					if constexpr ( std::is_invocable_v<const Field&, unsigned, V3> )
						t[l] = bulk( si, data->samples[si].calm );
					else
						t[l] = bulk( data->samples[si].calm );
				}
				for ( unsigned l = lanes; l < 4; ++l )
					t[l] = t[0];
				tgtX = pack4( t[0].x, t[1].x, t[2].x, t[3].x );
				tgtY = pack4( t[0].y, t[1].y, t[2].y, t[3].y );
				tgtZ = pack4( t[0].z, t[1].z, t[2].z, t[3].z );
			}

			const float32x4_t pull = vdivq_f32( row.spring, vMassLoad );
			const float32x4_t gain = vaddq_f32( vEntrain, pull );
			float32x4_t fX = vmulq_f32( gain, vsubq_f32( tgtX, dX ) );
			float32x4_t fY = vmulq_f32( gain, vsubq_f32( tgtY, dY ) );
			float32x4_t fZ = vmulq_f32( gain, vsubq_f32( tgtZ, dZ ) );

			if ( wetActive ) {
				V3 wf[4]{};
				for ( unsigned l = 0; l < lanes; ++l )
					if ( cPtr[l]->wetFamily )
						wf[l] = wetForce[first[l] + j];
				for ( unsigned l = lanes; l < 4; ++l )
					wf[l] = wf[0];
				fX = vaddq_f32( fX, pack4( wf[0].x, wf[1].x, wf[2].x, wf[3].x ) );
				fY = vaddq_f32( fY, pack4( wf[0].y, wf[1].y, wf[2].y, wf[3].y ) );
				fZ = vaddq_f32( fZ, pack4( wf[0].z, wf[1].z, wf[2].z, wf[3].z ) );
			}

			if ( j + 1 < count ) {
				const float32x4_t nxtX = vsubq_f32( bx[j + 1], soa[j + 1].calmX );
				const float32x4_t nxtY = vsubq_f32( by[j + 1], soa[j + 1].calmY );
				const float32x4_t nxtZ = vsubq_f32( bz[j + 1], soa[j + 1].calmZ );
				fX = vaddq_f32(
					fX,
					vmulq_f32(
						vBend,
						vsubq_f32( vaddq_f32( parX, vmulq_f32( row.blend, vsubq_f32( nxtX, parX ) ) ), dX ) ) );
				fY = vaddq_f32(
					fY,
					vmulq_f32(
						vBend,
						vsubq_f32( vaddq_f32( parY, vmulq_f32( row.blend, vsubq_f32( nxtY, parY ) ) ), dY ) ) );
				fZ = vaddq_f32(
					fZ,
					vmulq_f32(
						vBend,
						vsubq_f32( vaddq_f32( parZ, vmulq_f32( row.blend, vsubq_f32( nxtZ, parZ ) ) ), dZ ) ) );
			}

			float32x4_t impX, impY, impZ;
			accelM.point( befX, befY, befZ, impX, impY, impZ );
			const float32x4_t free = vmulq_f32( row.freedom, vShelterFree );
			const float32x4_t chgX =
				vsubq_f32( vmulq_f32( vDt, vaddq_f32( fX, vmulq_f32( free, vaddq_f32( vGravX, dragX ) ) ) ),
						   vmulq_f32( free, impX ) );
			const float32x4_t chgY =
				vsubq_f32( vmulq_f32( vDt, vaddq_f32( fY, vmulq_f32( free, vaddq_f32( vGravY, dragY ) ) ) ),
						   vmulq_f32( free, impY ) );
			const float32x4_t chgZ =
				vsubq_f32( vmulq_f32( vDt, vaddq_f32( fZ, vmulq_f32( free, vaddq_f32( vGravZ, dragZ ) ) ) ),
						   vmulq_f32( free, impZ ) );
			const float32x4_t damping = vaddq_f32(
				vOne,
				vmulq_f32(
					vDt, vaddq_f32( vaddq_f32( vDampBase, vmulq_f32( vFive, vsubq_f32( vOne, row.freedom ) ) ),
									vWetDamp ) ) );
			float32x4_t velX = vdivq_f32( vaddq_f32( pvx[j], chgX ), damping );
			float32x4_t velY = vdivq_f32( vaddq_f32( pvy[j], chgY ), damping );
			float32x4_t velZ = vdivq_f32( vaddq_f32( pvz[j], chgZ ), damping );
			limit4( velX, velY, velZ, vMaxVel );

			float32x4_t dispX = vaddq_f32( dX, vmulq_f32( vDt, velX ) );
			float32x4_t dispY = vaddq_f32( dY, vmulq_f32( vDt, velY ) );
			float32x4_t dispZ = vaddq_f32( dZ, vmulq_f32( vDt, velZ ) );
			limit4( dispX, dispY, dispZ, row.limit );

			const float32x4_t wantX = vaddq_f32( row.calmX, dispX );
			const float32x4_t wantY = vaddq_f32( row.calmY, dispY );
			const float32x4_t wantZ = vaddq_f32( row.calmZ, dispZ );
			wx[j] = wantX;
			wy[j] = wantY;
			wz[j] = wantZ;
			loX = vminq_f32( loX, vminq_f32( wantX, befX ) );
			loY = vminq_f32( loY, vminq_f32( wantY, befY ) );
			loZ = vminq_f32( loZ, vminq_f32( wantZ, befZ ) );
			hiX = vmaxq_f32( hiX, vmaxq_f32( wantX, befX ) );
			hiY = vmaxq_f32( hiY, vmaxq_f32( wantY, befY ) );
			hiZ = vmaxq_f32( hiZ, vmaxq_f32( wantZ, befZ ) );
		}

		alignas( 16 ) float loAX[4], loAY[4], loAZ[4], hiAX[4], hiAY[4], hiAZ[4];
		vst1q_f32( loAX, loX );
		vst1q_f32( loAY, loY );
		vst1q_f32( loAZ, loZ );
		vst1q_f32( hiAX, hiX );
		vst1q_f32( hiAY, hiY );
		vst1q_f32( hiAZ, hiZ );

		const float friction = std::lerp( response.contactFriction, response.wetFriction, load.wet );
		alignas( 16 ) float stepScaleArr[4];
		bool anyPressure = false;
		Work* s = block.rows.data();

		for ( unsigned l = 0; l < lanes; ++l ) {
			const Curve& c = *cPtr[l];
			const V3 loL{ loAX[l], loAY[l], loAZ[l] };
			const V3 hiL{ hiAX[l], hiAY[l], hiAZ[l] };
			const unsigned cCount = overlapping( loL, hiL, block.candidates.data() );
			const bool mightComb = pads.count && pads.overlaps( loL - .05f, hiL + .05f );
			bool swept = false, touched = false;
			if ( cCount || mightComb ) {
				const auto* p = data->samples.data() + c.first;
				s[pin - 1] = { p[pin - 1].calm, p[pin - 1].calm, {}, 0, 0 };
				for ( unsigned j = pin; j < count; ++j ) {
					alignas( 16 ) float abx[4], aby[4], abz[4], awx[4], awy[4], awz[4];
					vst1q_f32( abx, bx[j] );
					vst1q_f32( aby, by[j] );
					vst1q_f32( abz, bz[j] );
					vst1q_f32( awx, wx[j] );
					vst1q_f32( awy, wy[j] );
					vst1q_f32( awz, wz[j] );
					auto& row = s[j];
					row.before = { abx[l], aby[l], abz[l] };
					row.wanted = { awx[l], awy[l], awz[l] };
					row.pressure = 0.f;
					row.normal = {};
					row.slip = {};
				}
				const uint8_t hitFlags = cCount ? contacts( c, block, cCount ) : 0;
				swept = ( hitFlags & 1u ) != 0;
				const bool hullHit = ( hitFlags & 2u ) != 0 || swept;
				if ( mightComb )
					touched = comb( c, s, pads, loL, hiL, friction );
				if ( swept ) {
					const auto* mat = fitting->material.data() + c.first;
					auto swingAxisScalar = [&]( unsigned j, V3 target, V3 parent ) {
						const auto rest = p[j].calm - p[j - 1].calm;
						const auto before = s[j].before - s[j - 1].before;
						const float reach = mat[j].reach;
						const auto aimed = rest + limit( target - parent - rest, fibreBendRatio * reach );
						const auto edge = before + limit( aimed - before, .82f * reach );
						return simd_normalize( edge );
					};
					for ( int pass = 0; pass < 3; ++pass ) {
						for ( unsigned j = pin; j < count; ++j ) {
							const auto parent = s[j - 1].wanted;
							s[j].wanted = parent + mat[j].reach * swingAxisScalar( j, s[j].wanted, parent );
						}
						if ( !( contacts( c, block, cCount, true ) & 2u ) )
							break;
					}
				}
				if ( hullHit || touched ) {
					if ( hullHit && !anyPressure ) {
						for ( unsigned j = pin; j < count; ++j ) {
							slx[j] = sly[j] = slz[j] = vZero;
							nmx[j] = nmy[j] = nmz[j] = vZero;
						}
						anyPressure = true;
					}
					for ( unsigned j = pin; j < count; ++j ) {
						const auto& row = s[j];
						setLane( wx[j], l, row.wanted.x );
						setLane( wy[j], l, row.wanted.y );
						setLane( wz[j], l, row.wanted.z );
						if ( hullHit && row.pressure > 0.f ) {
							setLane( press[j], l, row.pressure );
							setLane( nmx[j], l, row.normal.x );
							setLane( nmy[j], l, row.normal.y );
							setLane( nmz[j], l, row.normal.z );
							setLane( slx[j], l, row.slip.x );
							setLane( sly[j], l, row.slip.y );
							setLane( slz[j], l, row.slip.z );
						}
					}
				}
			}
			stepScaleArr[l] = swept ? .82f : touched ? .155f : .085f;
		}
		for ( unsigned l = lanes; l < 4; ++l )
			stepScaleArr[l] = stepScaleArr[0];
		const float32x4_t vStepScale = vld1q_f32( stepScaleArr );
		const float32x4_t vBendRatio = vdupq_n_f32( fibreBendRatio );
		const float32x4_t vFriction = vdupq_n_f32( friction );
		const float32x4_t vFbGain = vdupq_n_f32( .18f );
		const float32x4_t vFbMax = vdupq_n_f32( 80.f );

		float32x4_t curParX = soa[pin - 1].calmX;
		float32x4_t curParY = soa[pin - 1].calmY;
		float32x4_t curParZ = soa[pin - 1].calmZ;

		for ( unsigned j = pin; j < count; ++j ) {
			const auto& row = soa[j];
			const float32x4_t wantX = wx[j], wantY = wy[j], wantZ = wz[j];
			const float32x4_t befEdgeX = vsubq_f32( bx[j], bx[j - 1] );
			const float32x4_t befEdgeY = vsubq_f32( by[j], by[j - 1] );
			const float32x4_t befEdgeZ = vsubq_f32( bz[j], bz[j - 1] );

			float32x4_t aimDX = vsubq_f32( vsubq_f32( wantX, curParX ), row.restX );
			float32x4_t aimDY = vsubq_f32( vsubq_f32( wantY, curParY ), row.restY );
			float32x4_t aimDZ = vsubq_f32( vsubq_f32( wantZ, curParZ ), row.restZ );
			limit4( aimDX, aimDY, aimDZ, vmulq_f32( vBendRatio, row.reach ) );

			float32x4_t edgeDX = vsubq_f32( vaddq_f32( row.restX, aimDX ), befEdgeX );
			float32x4_t edgeDY = vsubq_f32( vaddq_f32( row.restY, aimDY ), befEdgeY );
			float32x4_t edgeDZ = vsubq_f32( vaddq_f32( row.restZ, aimDZ ), befEdgeZ );
			limit4( edgeDX, edgeDY, edgeDZ, vmulq_f32( vStepScale, row.reach ) );

			const float32x4_t edgeX = vaddq_f32( befEdgeX, edgeDX );
			const float32x4_t edgeY = vaddq_f32( befEdgeY, edgeDY );
			const float32x4_t edgeZ = vaddq_f32( befEdgeZ, edgeDZ );
			const float32x4_t invEdgeLen =
				vdivq_f32( vOne, vsqrtq_f32( dot3( edgeX, edgeY, edgeZ, edgeX, edgeY, edgeZ ) ) );
			const float32x4_t axisX = vmulq_f32( edgeX, invEdgeLen );
			const float32x4_t axisY = vmulq_f32( edgeY, invEdgeLen );
			const float32x4_t axisZ = vmulq_f32( edgeZ, invEdgeLen );

			const float32x4_t tgtX = vaddq_f32( curParX, vmulq_f32( row.reach, axisX ) );
			const float32x4_t tgtY = vaddq_f32( curParY, vmulq_f32( row.reach, axisY ) );
			const float32x4_t tgtZ = vaddq_f32( curParZ, vmulq_f32( row.reach, axisZ ) );

			if ( j > pin ) {
				const float32x4_t proj = vmulq_f32( dot3( axisX, axisY, axisZ, vsubq_f32( wantX, tgtX ),
														  vsubq_f32( wantY, tgtY ), vsubq_f32( wantZ, tgtZ ) ),
													vHz );
				float32x4_t fbX = vmulq_f32( axisX, proj );
				float32x4_t fbY = vmulq_f32( axisY, proj );
				float32x4_t fbZ = vmulq_f32( axisZ, proj );
				limit4( fbX, fbY, fbZ, vFbMax );
				nvx[j - 1] = vaddq_f32( nvx[j - 1], vmulq_f32( vFbGain, fbX ) );
				nvy[j - 1] = vaddq_f32( nvy[j - 1], vmulq_f32( vFbGain, fbY ) );
				nvz[j - 1] = vaddq_f32( nvz[j - 1], vmulq_f32( vFbGain, fbZ ) );
			}

			float32x4_t stepX = vsubq_f32( tgtX, bx[j] );
			float32x4_t stepY = vsubq_f32( tgtY, by[j] );
			float32x4_t stepZ = vsubq_f32( tgtZ, bz[j] );
			if ( anyPressure ) {
				const uint32x4_t hasP = vcgtq_f32( press[j], vZero );
				if ( vmaxvq_u32( hasP ) ) {
					const float32x4_t relX = vsubq_f32( stepX, slx[j] );
					const float32x4_t relY = vsubq_f32( stepY, sly[j] );
					const float32x4_t relZ = vsubq_f32( stepZ, slz[j] );
					const float32x4_t nDot = dot3( nmx[j], nmy[j], nmz[j], relX, relY, relZ );
					float32x4_t tangX = vsubq_f32( relX, vmulq_f32( nmx[j], nDot ) );
					float32x4_t tangY = vsubq_f32( relY, vmulq_f32( nmy[j], nDot ) );
					float32x4_t tangZ = vsubq_f32( relZ, vmulq_f32( nmz[j], nDot ) );
					limit4( tangX, tangY, tangZ, vmulq_f32( vFriction, press[j] ) );
					stepX = vbslq_f32( hasP, vsubq_f32( stepX, tangX ), stepX );
					stepY = vbslq_f32( hasP, vsubq_f32( stepY, tangY ), stepY );
					stepZ = vbslq_f32( hasP, vsubq_f32( stepZ, tangZ ), stepZ );
				}
			}

			float32x4_t velX = vmulq_f32( stepX, vHz );
			float32x4_t velY = vmulq_f32( stepY, vHz );
			float32x4_t velZ = vmulq_f32( stepZ, vHz );
			limit4( velX, velY, velZ, vMaxVel );

			wx[j] = curParX = tgtX;
			wy[j] = curParY = tgtY;
			wz[j] = curParZ = tgtZ;
			nvx[j] = velX;
			nvy[j] = velY;
			nvz[j] = velZ;
		}

		// Commit updated node positions and velocities.
		for ( unsigned j = pin; j < count; ++j ) {
			alignas( 16 ) float pxA[4], pyA[4], pzA[4], vxA[4], vyA[4], vzA[4];
			vst1q_f32( pxA, wx[j] );
			vst1q_f32( pyA, wy[j] );
			vst1q_f32( pzA, wz[j] );
			vst1q_f32( vxA, nvx[j] );
			vst1q_f32( vyA, nvy[j] );
			vst1q_f32( vzA, nvz[j] );
			for ( unsigned l = 0; l < lanes; ++l )
				nodes[first[l] + j] = { { pxA[l], pyA[l], pzA[l] }, { vxA[l], vyA[l], vzA[l] } };
		}

		// Form local frames from adjacent edge swings in 4-wide NEON.
		const float32x4_t vTwo = vdupq_n_f32( 2.f );
		const float32x4_t vSwingEps = vdupq_n_f32( 1.e-6f );
		auto swingAt = [&]( unsigned j, float32x4_t& ox, float32x4_t& oy, float32x4_t& oz, float32x4_t& ow ) {
			const auto& row = soa[j];
			const float32x4_t rx = row.restX, ry = row.restY, rz = row.restZ;
			const float32x4_t lx = vsubq_f32( wx[j], wx[j - 1] );
			const float32x4_t ly = vsubq_f32( wy[j], wy[j - 1] );
			const float32x4_t lz = vsubq_f32( wz[j], wz[j - 1] );
			const float32x4_t length = vmulq_f32( row.reach, vsqrtq_f32( dot3( lx, ly, lz, lx, ly, lz ) ) );
			const float32x4_t w = vaddq_f32( length, dot3( rx, ry, rz, lx, ly, lz ) );
			const uint32x4_t valid = vcgtq_f32( w, vmulq_f32( vSwingEps, length ) );
			const float32x4_t cx = vsubq_f32( vmulq_f32( ry, lz ), vmulq_f32( rz, ly ) );
			const float32x4_t cy = vsubq_f32( vmulq_f32( rz, lx ), vmulq_f32( rx, lz ) );
			const float32x4_t cz = vsubq_f32( vmulq_f32( rx, ly ), vmulq_f32( ry, lx ) );
			const float32x4_t q2 = vaddq_f32( dot3( cx, cy, cz, cx, cy, cz ), vmulq_f32( w, w ) );
			const float32x4_t safeQ2 = vbslq_f32( valid, q2, vOne );
			const float32x4_t invQ = vdivq_f32( vOne, vsqrtq_f32( safeQ2 ) );
			ox = vbslq_f32( valid, vmulq_f32( cx, invQ ), vZero );
			oy = vbslq_f32( valid, vmulq_f32( cy, invQ ), vZero );
			oz = vbslq_f32( valid, vmulq_f32( cz, invQ ), vZero );
			ow = vbslq_f32( valid, vmulq_f32( w, invQ ), vOne );
		};

		float32x4_t aqX, aqY, aqZ, aqW;
		swingAt( pin, aqX, aqY, aqZ, aqW );
		const bool checkPeak = block.peak2 < FibreRest::speed2;
		float32x4_t vPeak2 = vdupq_n_f32( block.peak2 );

		for ( unsigned j = pin; j < count; ++j ) {
			float32x4_t bqX = aqX, bqY = aqY, bqZ = aqZ, bqW = aqW;
			if ( j + 1 < count )
				swingAt( j + 1, bqX, bqY, bqZ, bqW );
			const auto& row = soa[j];
			const float32x4_t mx = vaddq_f32( aqX, vmulq_f32( row.blend, vsubq_f32( bqX, aqX ) ) );
			const float32x4_t my = vaddq_f32( aqY, vmulq_f32( row.blend, vsubq_f32( bqY, aqY ) ) );
			const float32x4_t mz = vaddq_f32( aqZ, vmulq_f32( row.blend, vsubq_f32( bqZ, aqZ ) ) );
			const float32x4_t mw = vaddq_f32( aqW, vmulq_f32( row.blend, vsubq_f32( bqW, aqW ) ) );
			const float32x4_t invM = vdivq_f32(
				vOne, vsqrtq_f32( vaddq_f32( dot3( mx, my, mz, mx, my, mz ), vmulq_f32( mw, mw ) ) ) );
			const float32x4_t qx = vmulq_f32( mx, invM );
			const float32x4_t qy = vmulq_f32( my, invM );
			const float32x4_t qz = vmulq_f32( mz, invM );
			const float32x4_t qw = vmulq_f32( mw, invM );
			aqX = bqX;
			aqY = bqY;
			aqZ = bqZ;
			aqW = bqW;

			if ( checkPeak ) {
				const float32x4_t phX = vmulq_f32( vsubq_f32( wx[j], bx[j] ), vHz );
				const float32x4_t phY = vmulq_f32( vsubq_f32( wy[j], by[j] ), vHz );
				const float32x4_t phZ = vmulq_f32( vsubq_f32( wz[j], bz[j] ), vHz );
				const float32x4_t chX = vsubq_f32( nvx[j], pvx[j] );
				const float32x4_t chY = vsubq_f32( nvy[j], pvy[j] );
				const float32x4_t chZ = vsubq_f32( nvz[j], pvz[j] );
				const float32x4_t p2 =
					vmaxq_f32( dot3( phX, phY, phZ, phX, phY, phZ ), dot3( chX, chY, chZ, chX, chY, chZ ) );
				const float32x4_t masked =
					vreinterpretq_f32_u32( vandq_u32( vreinterpretq_u32_f32( p2 ), batch.laneMask ) );
				vPeak2 = vmaxq_f32( vPeak2, masked );
			}

			const float32x4_t twX =
				vmulq_f32( vTwo, vsubq_f32( vmulq_f32( qy, row.calmZ ), vmulq_f32( qz, row.calmY ) ) );
			const float32x4_t twY =
				vmulq_f32( vTwo, vsubq_f32( vmulq_f32( qz, row.calmX ), vmulq_f32( qx, row.calmZ ) ) );
			const float32x4_t twZ =
				vmulq_f32( vTwo, vsubq_f32( vmulq_f32( qx, row.calmY ), vmulq_f32( qy, row.calmX ) ) );
			const float32x4_t rotX = vaddq_f32( vaddq_f32( row.calmX, vmulq_f32( qw, twX ) ),
												vsubq_f32( vmulq_f32( qy, twZ ), vmulq_f32( qz, twY ) ) );
			const float32x4_t rotY = vaddq_f32( vaddq_f32( row.calmY, vmulq_f32( qw, twY ) ),
												vsubq_f32( vmulq_f32( qz, twX ), vmulq_f32( qx, twZ ) ) );
			const float32x4_t rotZ = vaddq_f32( vaddq_f32( row.calmZ, vmulq_f32( qw, twZ ) ),
												vsubq_f32( vmulq_f32( qx, twY ), vmulq_f32( qy, twX ) ) );
			const float32x4_t shX = vsubq_f32( wx[j], rotX );
			const float32x4_t shY = vsubq_f32( wy[j], rotY );
			const float32x4_t shZ = vsubq_f32( wz[j], rotZ );

			alignas( 16 ) float qxA[4], qyA[4], qzA[4], qwA[4], sxA[4], syA[4], szA[4];
			vst1q_f32( qxA, qx );
			vst1q_f32( qyA, qy );
			vst1q_f32( qzA, qz );
			vst1q_f32( qwA, qw );
			vst1q_f32( sxA, shX );
			vst1q_f32( syA, shY );
			vst1q_f32( szA, shZ );
			for ( unsigned l = 0; l < lanes; ++l )
				frames[first[l] + j] = { { qxA[l], qyA[l], qzA[l], qwA[l] }, { sxA[l], syA[l], szA[l], 0.f } };
		}
		if ( checkPeak )
			block.peak2 = std::max( block.peak2, vmaxvq_f32( vPeak2 ) );
	}
#endif
};
} // namespace orra
