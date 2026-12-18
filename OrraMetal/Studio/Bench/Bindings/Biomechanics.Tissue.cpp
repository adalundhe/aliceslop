// Biomechanics, tissue: the skin over a working muscle, and muscle compartments pressed against each other. Bound on the
// engine's CPU reference, which matches its Metal kernels vertex for vertex.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Biomechanics/GpuMuscleFasciaSkin.hpp"
#include "Engine/Biomechanics/MusculotendonAnatomy.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

using namespace engine::biomechanics;
using orra::bench::Figure;
using orra::bench::Point;

namespace {

constexpr simd_float3 yAxis{ 0.f, 1.f, 0.f };

// --- The skin over a working muscle --------------------------------------------------------------------------

struct Contraction {
	float kneeFlexionDeg = 20.f, excitation01 = .8f;
	float restBellyRadiusCm = 3.f, peakIsometricForceN = 2200.f;
	// The skin and fascia over the muscle, and how freely it slides.
	float dermisThicknessCm = .25f, fasciaSlide01 = .3f;
	bool tendonProminent = true;
};

// The skin down the front of the muscle, from its origin to its insertion: how far the engine lifts each vertex by
// the belly and by the tendon, and the strain between them.
struct Covered {
	float bellyBulgeCm = 0.f, tendonPop01 = 0.f;
	float liveBellyRadiusCm = 0.f, fiberStrain = 0.f, tendonTension01 = 0.f;
	std::vector<float> muscleBulgeCm, tendonPopAlong01, microStrain;
};

constexpr uint32_t alongMuscle = 32;
// Where the belly and the tendon are read along the muscle, as a fraction of it.
constexpr uint32_t bellyVertex = 12, tendonVertex = 28;

// The knee extensor of the engine's test: a thigh, a shank, and a muscle whose tendon runs over a cylinder at the
// joint. Its capsule is what the engine packs from it, and the skin is laid along the front of that capsule.
struct Thigh {
	MusculotendonRig rig;
	GpuMuscleFasciaSkinSystem skin;
	std::array<SegmentPose, 2> poses{};
	std::array<GpuMuscleCapsuleState, 1> capsules{}, ping{}, resolved{};
	std::vector<GpuBioSkinVertexInput> vertices = std::vector<GpuBioSkinVertexInput>( alongMuscle );
	std::vector<GpuBioSkinTopology> topology = std::vector<GpuBioSkinTopology>( alongMuscle );
	std::vector<GpuBioSkinVertexOutput> out = std::vector<GpuBioSkinVertexOutput>( alongMuscle );

	Thigh( const MusculotendonAnatomyConfig& anatomy, const GpuMuscleFasciaSkinConfig& config, const Contraction& in )
		: rig( anatomy ), skin( config ) {
		const uint32_t thigh = rig.addSegment( BodySegmentDef{} );
		const uint32_t shank = rig.addSegment( BodySegmentDef{ 1u, thigh, AnatomicalRegion::CalfAnkle } );
		SynovialJointDef knee;
		knee.kind = SynovialJointKind::Condyloid;
		knee.parentSegment = thigh;
		knee.childSegment = shank;
		const uint32_t joint = rig.addJoint( knee );
		const uint32_t condyle[1] = { rig.addWrapSurface( { WrapSurfaceKind::Cylinder, thigh, {}, yAxis, { 1.f, 0.f, 0.f }, { 3.6f, 3.6f, 3.6f }, 1.f } ) };
		MusculotendonDef muscle;
		muscle.originBone = thigh;
		muscle.insertionBone = shank;
		muscle.originLocalCm = { 2.5f, 0.f, 28.f };
		muscle.insertionLocalCm = { 2.5f, 0.f, -12.f };
		muscle.primaryJointIndex = joint;
		muscle.optimalFiberLengthM = .09f;
		muscle.tendonSlackLengthM = .31f;
		muscle.peakIsometricForceN = in.peakIsometricForceN;
		muscle.restBellyRadiusCm = in.restBellyRadiusCm;
		muscle.isTendonProminent = in.tendonProminent;
		(void)rig.addMuscle( muscle, {}, condyle );
		rig.initializeRestLengthsFromPose( poses );
	}

	Covered step( const Contraction& in, float dt ) {
		poses[1].rot = engine::animation::quatFromAxisAngle( yAxis, in.kneeFlexionDeg * kBioDegToRad );
		const std::array<float, 1> excitation{ in.excitation01 }, fatigue{ 1.f };
		MusculotendonStepInput input;
		input.segmentPoses = poses;
		input.excitations01 = excitation;
		input.fatigueForceScale01 = fatigue;
		(void)rig.step( input, dt, 1u );
		(void)GpuMuscleFasciaSkinSystem::packCapsulesFromSimulation( rig, nullptr, capsules );

		// The skin as the skeleton would pose it, down the capsule's front: over the belly on its rest radius, and over
		// the tendon zone the capsule reports on the cord, which the engine takes at 0.35 of that radius.
		const float tendonStart = capsules[0].physState.w;
		const simd_float3 from{ capsules[0].p0AndRestRadiusCm.x, capsules[0].p0AndRestRadiusCm.y, capsules[0].p0AndRestRadiusCm.z };
		const simd_float3 to{ capsules[0].p1AndLiveRadiusCm.x, capsules[0].p1AndLiveRadiusCm.y, capsules[0].p1AndLiveRadiusCm.z };
		const simd_float3 axis = simd_normalize( to - from ), front = simd_normalize( simd_cross( axis, yAxis ) );
		const float spacing = simd_length( to - from ) / float( alongMuscle - 1 );
		const uint16_t muscles[4] = { 0u, kGpuBioInvalidMuscle16, kGpuBioInvalidMuscle16, kGpuBioInvalidMuscle16 };
		const float weights[4] = { 1.f, 0.f, 0.f, 0.f };
		for ( uint32_t i = 0; i < alongMuscle; ++i ) {
			const float along = float( i ) / float( alongMuscle - 1 );
			const float overTendon = std::clamp( ( along - ( tendonStart - .08f ) ) / .12f, 0.f, 1.f );
			const float radiusCm = in.restBellyRadiusCm * ( 1.f - .65f * overTendon );
			const simd_float3 at = from + ( to - from ) * along + front * ( radiusCm + in.dermisThicknessCm );
			vertices[i].posedPosAndThicknessCm = BioVec4{ at.x, at.y, at.z, in.dermisThicknessCm };
			vertices[i].posedNormAndSlideMask = BioVec4{ front.x, front.y, front.z, in.fasciaSlide01 };
			vertices[i].bindingMeta = GpuMuscleFasciaSkinSystem::packMuscleBindings( muscles, weights );
			GpuBioSkinTopology& link = topology[i];
			link.neighborA = i > 0 ? i - 1 : kGpuBioInvalidIndex;
			link.neighborB = i + 1 < alongMuscle ? i + 1 : kGpuBioInvalidIndex;
			link.restLenA = link.restLenB = spacing;
			link.landmarkIdxA = link.landmarkIdxB = kGpuBioInvalidIndex;
			link.tendonAffinity = 1.f;
			link.blushAffinity = 1.f;
		}
		const GpuBioDispatchParams params = skin.buildDispatchParams( alongMuscle, 1u, 0u );
		(void)skin.resolveMuscleContactsCpu( capsules, ping, resolved, params );
		GpuMuscleFasciaSkinSystem::deformSkinCpu( vertices, topology, resolved, {}, out, params );

		Covered covered{ out[bellyVertex].surfaceSignals.w,
						 out[tendonVertex].surfaceSignals.y,
						 capsules[0].p1AndLiveRadiusCm.w,
						 capsules[0].physState.y,
						 capsules[0].physState.z,
						 {},
						 {},
						 {} };
		for ( const GpuBioSkinVertexOutput& vertex : out ) {
			covered.muscleBulgeCm.push_back( vertex.surfaceSignals.w );
			covered.tendonPopAlong01.push_back( vertex.surfaceSignals.y );
			covered.microStrain.push_back( vertex.posAndMicroStrain.w );
		}
		return covered;
	}
};

// --- Compartments pressed together -----------------------------------------------------------------------------

struct Compartments {
	// Two parallel compartments 22 cm long, as in the engine's test: 4.2 cm apart there, 3 cm in radius each.
	float centreGapCm = 4.2f, radiusCm = 3.f, lengthCm = 22.f;
};

struct Pressed {
	uint32_t overlappingPairsBefore = 0, overlappingPairsAfter = 0;
	float maxPenetrationBeforeCm = 0.f, maxPenetrationAfterCm = 0.f;
	// How far the first one is flattened toward the second, and its radius in the other two directions.
	float ovalization01 = 0.f, liveRadiusCm = 0.f;
	simd_float3 contactNormal{};
};

[[nodiscard]] std::array<GpuMuscleCapsuleState, 2> pressed( const GpuMuscleFasciaSkinSystem& system, const Compartments& in,
															 TissueContactDiagnostics& told ) {
	std::array<GpuMuscleCapsuleState, 2> pair{}, ping{}, out{};
	for ( uint32_t i = 0; i < 2; ++i ) {
		const float x = ( i == 0 ? -.5f : .5f ) * in.centreGapCm;
		pair[i].p0AndRestRadiusCm = BioVec4{ x, 0.f, 0.f, in.radiusCm };
		pair[i].p1AndLiveRadiusCm = BioVec4{ x, 0.f, in.lengthCm, in.radiusCm };
		pair[i].tissueParams = BioVec4{ .75f, .2f, .2f, 1.f };
		pair[i].meta = BioUint4{ i, 5u, 1u, GpuMuscleFlagAllowContactResolve };
	}
	told = system.resolveMuscleContactsCpu( pair, ping, out, system.buildDispatchParams( 0u, 2u, 0u ) );
	return out;
}

// --- The bindings ------------------------------------------------------------------------------------------------

const orra::bench::Bound tissue{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Biomechanics/GpuMuscleFasciaSkin.hpp", "Skin bulge and tendon ridge over a working muscle" )
		.config<GpuMuscleFasciaSkinConfig>()
		.input<Contraction>()
		.limit( "kneeFlexionDeg", 0., 140. )
		.limit( "restBellyRadiusCm", .5, 8. )
		.limit( "peakIsometricForceN", 50., 8000. )
		.limit( "dermisThicknessCm", .02, 2. )
		.make( []( const GpuMuscleFasciaSkinConfig& config, const Contraction& in ) {
			// The muscle model takes the engine's default anatomy; the skin takes this page's config.
			return Thigh( MusculotendonAnatomyConfig{}, config, in );
		} )
		.step( []( Thigh& made, const Contraction& in, float dt ) { return made.step( in, dt ); } )
		.answer( "gpuVramBytes", []() {
			return uint64_t( GpuMuscleFasciaSkinSystem::computeRequiredGpuVramBytes( alongMuscle, 1u, 0u ) );
		} )
		.line( "muscleBulgeCm", "alongMuscle01", 0., 1. )
		.line( "tendonPopAlong01", "alongMuscle01", 0., 1. )
		.line( "microStrain", "alongMuscle01", 0., 1. )
		// The knee bends and comes back while the muscle rests, then works.
		.over( "kneeFlexionDeg", { { 0., 20. }, { 1., 20. }, { 2., 110. }, { 3., 110. }, { 4., 20. } } )
		.over( "excitation01", { { 0., .05 }, { .5, .05 }, { .5, .8 }, { 4.5, .8 }, { 4.5, .05 } } )
		.during( 5., 60. )
		.figure( []( const Thigh& made ) {
			// From the side: the muscle's line, and its skin at rest and as the engine moves it.
			std::vector<Point> rest, moved;
			for ( uint32_t i = 0; i < alongMuscle; ++i ) {
				rest.push_back( { made.vertices[i].posedPosAndThicknessCm.x, made.vertices[i].posedPosAndThicknessCm.z } );
				moved.push_back( { made.out[i].posAndMicroStrain.x, made.out[i].posAndMicroStrain.z } );
			}
			const GpuMuscleCapsuleState& capsule = made.capsules[0];
			Figure figure( "cm" );
			figure.line( "solid", { { capsule.p0AndRestRadiusCm.x, capsule.p0AndRestRadiusCm.z }, { capsule.p1AndLiveRadiusCm.x, capsule.p1AndLiveRadiusCm.z } },
						 "Muscle" );
			figure.line( "quiet", rest, "Skin at rest" ).line( "first", moved, "Skin" );
			return figure;
		} );

	bind.at( "OrraMetal/Engine/Biomechanics/GpuMuscleFasciaSkin.hpp", "Contact between muscle compartments, flattened at equal area",
			 "Compartments" )
		.config<GpuMuscleFasciaSkinConfig>()
		.input<Compartments>()
		.limit( "centreGapCm", 0., 20. )
		.limit( "radiusCm", .3, 10. )
		.make( []( const GpuMuscleFasciaSkinConfig& config ) { return GpuMuscleFasciaSkinSystem( config ); } )
		.answer( []( const GpuMuscleFasciaSkinSystem& system, const Compartments& in ) {
			TissueContactDiagnostics told;
			const std::array<GpuMuscleCapsuleState, 2> out = pressed( system, in, told );
			const BioVec4 contact = out[0].contactNormalAndOval;
			return Pressed{ told.overlappingPairsBefore, told.overlappingPairsAfter, told.maxPenetrationBeforeCm,
							told.maxPenetrationAfterCm,	 contact.w,					 out[0].p1AndLiveRadiusCm.w,
							{ contact.x, contact.y, contact.z } };
		} )
		.sweep( "centreGapCm", 2., 8. )
		.figure( []( const GpuMuscleFasciaSkinSystem& system, const Compartments& in ) {
			// Across the two at their middle: each cross-section as the engine's ovalization leaves it.
			TissueContactDiagnostics told;
			const std::array<GpuMuscleCapsuleState, 2> out = pressed( system, in, told );
			Figure figure( "cm" );
			for ( uint32_t i = 0; i < 2; ++i ) {
				const GpuMuscleCapsuleState& capsule = out[i];
				std::vector<Point> section;
				for ( int k = 0; k <= 48; ++k ) {
					const float turn = kBioTwoPi * float( k ) / 48.f;
					const BioVec3 direction{ std::cos( turn ), std::sin( turn ), 0.f };
					const float radius = gpu_bio_detail::evalOvalizedCrossSectionRadius( capsule.p1AndLiveRadiusCm.w, direction,
																						  capsule.contactNormalAndOval );
					section.push_back( { capsule.p0AndRestRadiusCm.x + radius * direction.x, radius * direction.y } );
				}
				figure.area( i == 0 ? "first" : "second", section, i == 0 ? "First" : "Second" );
			}
			return figure;
		} );
} };

} // namespace
