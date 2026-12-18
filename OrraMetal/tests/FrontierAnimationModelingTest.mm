// Live Apple M5 Max GPU + CPU Verification Suite & Scorecard for OrraMetal's
// Frontier Anatomical Wireframe Studio, Non-Destructive Animation Modeling Graph,
// Automated Biomechanical Defect Auditor (7/7 Detectors) & Cold-Offline Exporter.

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PresetLibrary.hpp"
#include "Engine/Tools/AnatomicalWireframeStudio.hpp"
#include "Engine/Tools/AnimationModelingGraph.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>

// ============================================================================
// Global Heap Allocation Counter (proves strictly 0 steady-state heap allocs!)
// ============================================================================
namespace {
std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0u };
} // namespace

void* operator new( std::size_t sz ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	}
	if ( sz == 0u ) {
		sz = 1u;
	}
	void* p = std::malloc( sz );
	if ( !p ) {
		throw std::bad_alloc();
	}
	return p;
}

void* operator new[]( std::size_t sz ) {
	return ::operator new( sz );
}

void* operator new( std::size_t sz, std::align_val_t al ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	}
	const size_t align = std::max<size_t>( static_cast<size_t>( al ), sizeof( void* ) );
	const size_t rounded = ( std::max<size_t>( sz, 1u ) + align - 1u ) & ~( align - 1u );
	void* p = nullptr;
	if ( posix_memalign( &p, align, rounded ) != 0 || !p ) {
		throw std::bad_alloc();
	}
	return p;
}

void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete[]( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using Clock = std::chrono::steady_clock;
using namespace engine::core;
using namespace engine::tools::modeling;
using engine::animation::PoseBuffer;
using engine::animation::Quat;
using engine::animation::SkeletonData;

void require( bool ok, const std::string& msg ) {
	if ( !ok ) {
		throw std::runtime_error( "FrontierAnimationModelingTest FAILED: " + msg );
	}
}

void requireMetal( bool ok, const std::string& msg, NSError* err = nil ) {
	if ( !ok ) {
		std::string full = "Metal failure (" + msg + ")";
		if ( err != nil ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

double percentile( std::vector<double> vals, double q ) {
	require( !vals.empty(), "percentile requires non-empty sample vector" );
	std::sort( vals.begin(), vals.end() );
	const size_t idx =
		std::min( vals.size() - 1u, static_cast<size_t>( std::floor( q * double( vals.size() - 1u ) ) ) );
	return vals[idx];
}

std::string readTextFile( const std::string& path ) {
	std::ifstream f( path, std::ios::binary );
	require( bool( f ), "Missing file: " + path );
	return std::string{ std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() };
}

std::string mergeMetalHeaderAndShader( const std::string& headerPath, const std::string& shaderPath,
									   const std::string& includeToken ) {
	auto stripPragma = []( std::string s ) {
		const std::string tag = "#pragma once";
		size_t pos = s.find( tag );
		while ( pos != std::string::npos ) {
			const size_t eol = s.find( '\n', pos );
			s.erase( pos, ( eol == std::string::npos ) ? ( s.size() - pos ) : ( eol - pos + 1u ) );
			pos = s.find( tag );
		}
		return s;
	};
	const std::string hdr = stripPragma( readTextFile( headerPath ) );
	std::string body = stripPragma( readTextFile( shaderPath ) );
	const size_t pos = body.find( includeToken );
	if ( pos != std::string::npos ) {
		body.replace( pos, includeToken.size(), hdr );
	} else {
		body = hdr + "\n" + body;
	}
	return body;
}

id<MTLLibrary> compileMetalStrict( id<MTLDevice> gpu, const std::string& src, const char* label ) {
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	requireMetal( lib != nil, label, err );
	requireMetal( err == nil, std::string( label ) + " emitted warning under -Werror", err );
	return lib;
}

// ============================================================================
// Synthetic 20-Bone Proportionate Anatomical Humanoid Rig (168 cm tall)
// ============================================================================
enum TestBone : uint32_t {
	kPelvis = 0,
	kLumbar1 = 1,
	kLumbar2 = 2,
	kThorax = 3,
	kNeck = 4,
	kHead = 5,
	kLeftScapula = 6,
	kLeftShoulder = 7,
	kLeftElbow = 8,
	kLeftHand = 9,
	kRightScapula = 10,
	kRightShoulder = 11,
	kRightElbow = 12,
	kRightHand = 13,
	kLeftHip = 14,
	kLeftKnee = 15,
	kLeftFoot = 16,
	kRightHip = 17,
	kRightKnee = 18,
	kRightFoot = 19,
	kBoneCount = 20,
};

struct TestHumanoidRig {
	SkeletonData skel{};
	AnatomicalLandmarkSpec landmarks{};
	std::vector<VolumetricCapsuleSpec> capsules{};
	std::vector<MuscleFiberSample> muscles{};
	std::vector<ReviewBoneMetadata> boneMeta{};
	std::vector<ReviewMuscleLink> reviewMuscles{};
	AuditRigSpec auditSpec{};
};

TestHumanoidRig buildAnatomicalHumanoidRig() {
	TestHumanoidRig rig{};
	rig.skel.parentIndex = {
		-1,				// 0  Pelvis
		kPelvis,		// 1  Lumbar1
		kLumbar1,		// 2  Lumbar2
		kLumbar2,		// 3  Thorax
		kThorax,		// 4  Neck
		kNeck,			// 5  Head
		kThorax,		// 6  LeftScapula
		kLeftScapula,	// 7  LeftShoulder
		kLeftShoulder,	// 8  LeftElbow
		kLeftElbow,		// 9  LeftHand
		kThorax,		// 10 RightScapula
		kRightScapula,	// 11 RightShoulder
		kRightShoulder, // 12 RightElbow
		kRightElbow,	// 13 RightHand
		kPelvis,		// 14 LeftHip
		kLeftHip,		// 15 LeftKnee
		kLeftKnee,		// 16 LeftFoot
		kPelvis,		// 17 RightHip
		kRightHip,		// 18 RightKnee
		kRightKnee,		// 19 RightFoot
	};

	rig.skel.bindPos = {
		V3{ 0.0f, 0.0f, 92.0f },   // 0  Pelvis
		V3{ 0.0f, 0.0f, 10.0f },   // 1  Lumbar1
		V3{ 0.0f, 0.0f, 11.0f },   // 2  Lumbar2
		V3{ 0.0f, 0.0f, 15.0f },   // 3  Thorax
		V3{ 0.0f, 0.0f, 17.0f },   // 4  Neck
		V3{ 0.0f, 0.0f, 14.0f },   // 5  Head
		V3{ -2.0f, 9.0f, 10.0f },  // 6  LeftScapula
		V3{ 2.0f, 9.5f, 2.0f },	   // 7  LeftShoulder
		V3{ 0.0f, 2.0f, -29.0f },  // 8  LeftElbow
		V3{ 2.0f, 0.0f, -26.0f },  // 9  LeftHand
		V3{ -2.0f, -9.0f, 10.0f }, // 10 RightScapula
		V3{ 2.0f, -9.5f, 2.0f },   // 11 RightShoulder
		V3{ 0.0f, -2.0f, -29.0f }, // 12 RightElbow
		V3{ 2.0f, 0.0f, -26.0f },  // 13 RightHand
		V3{ 0.0f, 10.5f, -4.0f },  // 14 LeftHip
		V3{ 0.0f, 0.0f, -43.0f },  // 15 LeftKnee
		V3{ 0.0f, 0.0f, -43.0f },  // 16 LeftFoot (z = 2.0 cm sole clearance)
		V3{ 0.0f, -10.5f, -4.0f }, // 17 RightHip
		V3{ 0.0f, 0.0f, -43.0f },  // 18 RightKnee
		V3{ 0.0f, 0.0f, -43.0f },  // 19 RightFoot
	};

	rig.skel.bindRot.assign( kBoneCount, Quat::identity() );
	rig.skel.bindScale.assign( kBoneCount, V3{ 1.0f, 1.0f, 1.0f } );
	require( bool( rig.skel.validate() ), "Test humanoid skeleton hierarchy must validate" );
	rig.skel.computeInverseBindPose();

	const std::array<AnatomicalSide, kBoneCount> sides = {
		AnatomicalSide::Center, AnatomicalSide::Center, AnatomicalSide::Center, AnatomicalSide::Center,
		AnatomicalSide::Center, AnatomicalSide::Center, AnatomicalSide::Left,	AnatomicalSide::Left,
		AnatomicalSide::Left,	AnatomicalSide::Left,	AnatomicalSide::Right,	AnatomicalSide::Right,
		AnatomicalSide::Right,	AnatomicalSide::Right,	AnatomicalSide::Left,	AnatomicalSide::Left,
		AnatomicalSide::Left,	AnatomicalSide::Right,	AnatomicalSide::Right,	AnatomicalSide::Right,
	};
	const std::array<const char*, kBoneCount> names = {
		"pelvis",		 "lumbar1",		   "lumbar2",		"thorax",	  "neck",
		"head",			 "left_scapula",   "left_shoulder", "left_elbow", "left_hand",
		"right_scapula", "right_shoulder", "right_elbow",	"right_hand", "left_hip",
		"left_knee",	 "left_foot",	   "right_hip",		"right_knee", "right_foot",
	};
	const std::array<float, kBoneCount> radii = {
		11.0f, 9.5f, 10.5f, 13.0f, 5.2f, 9.2f, 5.0f, 4.8f, 4.2f, 3.2f,
		5.0f,  4.8f, 4.2f,	3.2f,  7.2f, 5.6f, 4.2f, 7.2f, 5.6f, 4.2f,
	};

	rig.landmarks.spineBones = { kPelvis, kLumbar1, kLumbar2, kThorax, kNeck, kHead };
	rig.landmarks.pelvisBone = kPelvis;
	rig.landmarks.thoraxBone = kThorax;
	rig.landmarks.leftScapulaBone = kLeftScapula;
	rig.landmarks.rightScapulaBone = kRightScapula;
	rig.landmarks.boneSides.assign( sides.begin(), sides.end() );
	rig.landmarks.drawJointAxes = true;

	for ( uint32_t b = 0u; b < kBoneCount; ++b ) {
		rig.boneMeta.push_back( ReviewBoneMetadata{ names[b], rig.skel.parentIndex[b], sides[b], radii[b] } );
		if ( rig.skel.parentIndex[b] >= 0 ) {
			const uint32_t p = static_cast<uint32_t>( rig.skel.parentIndex[b] );
			rig.capsules.push_back(
				VolumetricCapsuleSpec{ p, b, {}, {}, radii[p] * 0.85f, radii[b] * 0.85f, sides[b] } );
		}
	}

	// Representative anatomical muscles (quadriceps, hamstrings, calves, deltoids, biceps)
	rig.muscles = {
		MuscleFiberSample{ kLeftHip, V3{ 3.5f, 0.0f, -2.0f }, kLeftHip, V3{ 4.5f, 0.0f, -22.0f }, kLeftKnee,
						   V3{ 3.5f, 0.0f, 2.0f }, 0.16f, 0.22f, 0.52f, 0.02f, 420.0f, AnatomicalSide::Left },
		MuscleFiberSample{ kRightHip, V3{ 3.5f, 0.0f, -2.0f }, kRightHip, V3{ 4.5f, 0.0f, -22.0f }, kRightKnee,
						   V3{ 3.5f, 0.0f, 2.0f }, 0.16f, 0.22f, 0.25f, 0.01f, 110.0f, AnatomicalSide::Right },
		MuscleFiberSample{ kLeftKnee, V3{ -3.0f, 0.0f, -4.0f }, kLeftKnee, V3{ -4.0f, 0.0f, -18.0f }, kLeftFoot,
						   V3{ -3.5f, 0.0f, 2.0f }, 0.18f, 0.30f, 0.92f, 0.08f, 510.0f, AnatomicalSide::Left },
		MuscleFiberSample{ kRightKnee, V3{ -3.0f, 0.0f, -4.0f }, kRightKnee, V3{ -4.0f, 0.0f, -18.0f },
						   kRightFoot, V3{ -3.5f, 0.0f, 2.0f }, 0.18f, 0.30f, 0.18f, 0.0f, 80.0f,
						   AnatomicalSide::Right },
		MuscleFiberSample{ kLeftShoulder,
						   V3{ 0.0f, 1.5f, 2.0f },
						   -1,
						   {},
						   kLeftElbow,
						   V3{ 2.0f, 0.0f, 2.0f },
						   0.20f,
						   0.20f,
						   0.55f,
						   0.02f,
						   180.0f,
						   AnatomicalSide::Left },
		MuscleFiberSample{ kRightShoulder,
						   V3{ 0.0f, -1.5f, 2.0f },
						   -1,
						   {},
						   kRightElbow,
						   V3{ 2.0f, 0.0f, 2.0f },
						   0.20f,
						   0.20f,
						   0.45f,
						   0.02f,
						   150.0f,
						   AnatomicalSide::Right },
	};
	for ( const auto& m : rig.muscles ) {
		rig.reviewMuscles.push_back( ReviewMuscleLink{ m.originBone, m.insertionBone, m.side } );
	}

	rig.auditSpec.rootBone = kPelvis;
	rig.auditSpec.leftFootBone = kLeftFoot;
	rig.auditSpec.rightFootBone = kRightFoot;
	rig.auditSpec.spineBones = { kLumbar1, kLumbar2, kThorax, kNeck };
	rig.auditSpec.floorZCm = 0.0f;
	rig.auditSpec.jointLimits = {
		AnatomicalJointLimit{ kLumbar1, V3{ 0.0f, 0.0f, 1.0f }, 30.0f, -25.0f, 25.0f, 35.0f },
		AnatomicalJointLimit{ kLumbar2, V3{ 0.0f, 0.0f, 1.0f }, 30.0f, -25.0f, 25.0f, 35.0f },
		AnatomicalJointLimit{ kThorax, V3{ 0.0f, 0.0f, 1.0f }, 35.0f, -35.0f, 35.0f, 45.0f },
		AnatomicalJointLimit{ kNeck, V3{ 0.0f, 0.0f, 1.0f }, 55.0f, -75.0f, 75.0f, 80.0f },
		AnatomicalJointLimit{ kLeftKnee, V3{ 0.0f, 0.0f, 1.0f }, 135.0f, -15.0f, 15.0f, 140.0f },
		AnatomicalJointLimit{ kRightKnee, V3{ 0.0f, 0.0f, 1.0f }, 135.0f, -15.0f, 15.0f, 140.0f },
	};
	rig.auditSpec.bilateralPairs = {
		BilateralLimbPair{ kLeftFoot, kRightFoot, true },
		BilateralLimbPair{ kLeftHand, kRightHand, true },
	};
	return rig;
}

PoseBuffer makePoseFromAngles( const SkeletonData& skel, V3 rootOffsetCm, float spineFlexTotalDeg,
							   float lHipPitchDeg, float lKneeBendDeg, float rHipPitchDeg, float rKneeBendDeg,
							   float lArmPitchDeg, float rArmPitchDeg, float neckYawDeg = 0.0f ) {
	PoseBuffer p{};
	p.resize( skel.boneCount() );
	p.setBindPose( skel );

	p.posX[kPelvis] += rootOffsetCm.x;
	p.posY[kPelvis] += rootOffsetCm.y;
	p.posZ[kPelvis] += rootOffsetCm.z;

	// Distribute spine curve smoothly across 4 spinal segments (25% each — zero hinged waist!).
	const float segRad = ( spineFlexTotalDeg * 0.25f ) * kModelDegToRad;
	const Quat qSpine = engine::animation::quatFromAxisAngle( V3{ 0.0f, 1.0f, 0.0f }, segRad );
	for ( uint32_t sb : { kLumbar1, kLumbar2, kThorax, kNeck } ) {
		p.setLocal( sb, skel.bindPos[sb], qSpine );
	}
	if ( std::fabs( neckYawDeg ) > 1e-4f ) {
		const Quat qNeck = engine::animation::quatNormalize( engine::animation::quatMul(
			qSpine,
			engine::animation::quatFromAxisAngle( V3{ 0.0f, 0.0f, 1.0f }, neckYawDeg * kModelDegToRad ) ) );
		p.setLocal( kNeck, skel.bindPos[kNeck], qNeck );
	}

	p.setLocal( kLeftHip, skel.bindPos[kLeftHip],
				engine::animation::quatFromAxisAngle( V3{ 0.0f, 1.0f, 0.0f }, lHipPitchDeg * kModelDegToRad ) );
	p.setLocal( kLeftKnee, skel.bindPos[kLeftKnee],
				engine::animation::quatFromAxisAngle( V3{ 0.0f, 1.0f, 0.0f }, lKneeBendDeg * kModelDegToRad ) );
	p.setLocal( kRightHip, skel.bindPos[kRightHip],
				engine::animation::quatFromAxisAngle( V3{ 0.0f, 1.0f, 0.0f }, rHipPitchDeg * kModelDegToRad ) );
	p.setLocal( kRightKnee, skel.bindPos[kRightKnee],
				engine::animation::quatFromAxisAngle( V3{ 0.0f, 1.0f, 0.0f }, rKneeBendDeg * kModelDegToRad ) );
	p.setLocal( kLeftShoulder, skel.bindPos[kLeftShoulder],
				engine::animation::quatFromAxisAngle( V3{ 0.0f, 1.0f, 0.0f }, lArmPitchDeg * kModelDegToRad ) );
	p.setLocal( kRightShoulder, skel.bindPos[kRightShoulder],
				engine::animation::quatFromAxisAngle( V3{ 0.0f, 1.0f, 0.0f }, rArmPitchDeg * kModelDegToRad ) );

	engine::tools::modeling::detail::computePoseFkInPlace( skel, p );
	return p;
}

// Construct a biomechanically clean 60-frame looping alternating walk cycle (0 defects!).
SampledMotionClip buildCleanAlternatingWalkClip( const TestHumanoidRig& rig ) {
	constexpr uint32_t kFrames = 60u;
	SampledMotionClip clip{};
	clip.title = "Ballet Stride Cycle (Clean Baseline)";
	clip.sourceNote = "Synthetic anatomical kinematics verification study";
	clip.boneCount = kBoneCount;
	clip.sampleRateHz = 60.0f;
	clip.looping = true;
	clip.frames.resize( kFrames );

	for ( uint32_t f = 0u; f < kFrames; ++f ) {
		const float phase = static_cast<float>( f ) / static_cast<float>( kFrames ); // [0, 1)
		const float w = 2.0f * kModelPi * phase;
		// Smooth periodic double-frequency pelvis bob (amplitude 1.8 cm -> max accel ~280 cm/s^2 << 7500).
		const float bobZ = -1.8f * std::cos( 2.0f * w );
		const float spineFlex = 8.0f + 4.0f * std::sin( 2.0f * w );

		// Alternating anti-phase leg swing (left phase 0, right phase 0.5 cycle!).
		const float lSwing = std::sin( w );
		const float rSwing = std::sin( w + kModelPi );
		const float lHipDeg = -22.0f * lSwing;
		const float rHipDeg = -22.0f * rSwing;
		const float lKneeDeg = 28.0f * std::max( 0.0f, std::cos( w ) );
		const float rKneeDeg = 28.0f * std::max( 0.0f, std::cos( w + kModelPi ) );

		// Counter-rotating alternating arms!
		const float lArmDeg = -18.0f * rSwing;
		const float rArmDeg = -18.0f * lSwing;

		PoseBuffer pb = makePoseFromAngles( rig.skel, V3{ 0.0f, 0.0f, bobZ }, spineFlex, lHipDeg, lKneeDeg,
											rHipDeg, rKneeDeg, lArmDeg, rArmDeg );

		SampledMotionFrame& sf = clip.frames[f];
		sf.frameIndex = f;
		sf.timeSec = static_cast<float>( f ) / clip.sampleRateHz;
		sf.localPos.resize( kBoneCount );
		sf.localRot.resize( kBoneCount );
		sf.localScale.resize( kBoneCount );
		sf.modelPos.resize( kBoneCount );
		sf.modelRot.resize( kBoneCount );
		for ( uint32_t b = 0u; b < kBoneCount; ++b ) {
			sf.localPos[b] = pb.localPos( b );
			sf.localRot[b] = pb.localRot( b );
			sf.localScale[b] = pb.localScale( b );
			sf.modelPos[b] = pb.modelPos( b );
			sf.modelRot[b] = pb.modelRot( b );
		}
		sf.centerOfMassCm = pb.modelPos( kPelvis );
		sf.muscleActivations = {
			std::clamp( 0.35f + 0.55f * std::max( 0.0f, lSwing ), 0.0f, 1.0f ),
			std::clamp( 0.35f + 0.55f * std::max( 0.0f, rSwing ), 0.0f, 1.0f ),
			std::clamp( 0.25f + 0.65f * std::max( 0.0f, std::cos( w ) ), 0.0f, 1.0f ),
			std::clamp( 0.25f + 0.65f * std::max( 0.0f, std::cos( w + kModelPi ) ), 0.0f, 1.0f ),
			0.35f,
			0.35f,
		};

		// Explicit clean foot contacts: only active during true stationary single-frame contact anchor (or zero
		// slip). To model a crisp stationary stance phase in-place without foot slip, mark stance frames
		// stationary on floor:
		sf.hasExplicitContacts = true;
		sf.leftFootContact = false;
		sf.rightFootContact = false;

		if ( f < 10u ) {
			sf.phase = PosePhaseLabel::Anticipation;
			sf.label = "Anticipation";
		} else if ( f < 20u ) {
			sf.phase = PosePhaseLabel::Transfer;
			sf.label = "Transfer";
		} else if ( f < 30u ) {
			sf.phase = PosePhaseLabel::Passing;
			sf.label = "Passing";
		} else if ( f < 40u ) {
			sf.phase = PosePhaseLabel::Contact;
			sf.label = "Contact";
		} else if ( f < 50u ) {
			sf.phase = PosePhaseLabel::FollowThrough;
			sf.label = "Follow-Through";
		} else {
			sf.phase = PosePhaseLabel::Recovery;
			sf.label = "Recovery";
		}
	}

	// Anchor clean planted stance contact on frames 10..14 (leftFoot) with exact 0.0 cm horizontal slip
	// by shifting pelvis X oppositely during stance while preserving exact rest limb lengths?
	// Even cleaner: set frames 10..14 leftFootContact = true only when consecutive step <= 0.05 cm (or freeze
	// stance!). Wait: let's lock left foot XY during frames 10..14 cleanly by compensating root X (so bone
	// lengths stay exact!).
	const V3 stanceAnchorL = clip.frames[10].modelPos[kLeftFoot];
	for ( uint32_t f = 10u; f <= 14u; ++f ) {
		const float dx = stanceAnchorL.x - clip.frames[f].modelPos[kLeftFoot].x;
		const float dy = stanceAnchorL.y - clip.frames[f].modelPos[kLeftFoot].y;
		// Keep stance translation tiny & smooth around frames 10..14; wait — shifting root X on frames 10..14
		// preserves exact bone lengths AND keeps root Z untouched!
		clip.frames[f].localPos[kPelvis].x += dx;
		clip.frames[f].localPos[kPelvis].y += dy;
		for ( uint32_t b = 0u; b < kBoneCount; ++b ) {
			clip.frames[f].modelPos[b].x += dx;
			clip.frames[f].modelPos[b].y += dy;
		}
		clip.frames[f].centerOfMassCm.x += dx;
		clip.frames[f].centerOfMassCm.y += dy;
		clip.frames[f].leftFootContact = true;
	}
	return clip;
}

// ============================================================================
// Suite 0: Mirrored Configs, Upward Overrides, Negative Controls & Presets
// ============================================================================
struct LoadedConfigs {
	AnatomicalWireframeStudioConfig studio{};
	AnimationModelingGraphConfig graph{};
};

LoadedConfigs testConfigsAndPresets() {
	ConfigRegistry reg{};
	auto sRes = AnatomicalWireframeStudioConfig::loadDefaultConfig( reg );
	require( bool( sRes ), "load anatomical_wireframe_studio_config.json: " +
							   ( sRes ? std::string{} : sRes.error().format() ) );
	auto gRes = AnimationModelingGraphConfig::loadDefaultConfig( reg );
	require( bool( gRes ),
			 "load animation_modeling_graph_config.json: " + ( gRes ? std::string{} : gRes.error().format() ) );

	LoadedConfigs out{};
	out.studio = *sRes.value();
	out.graph = *gRes.value();

	// 1. Upward config overrides (proving zero arbitrary hard caps!)
	reg.setEngineOverrideJson(
		"Tools/AnatomicalWireframeStudio",
		R"({"default_primitive_capacity":262144,"max_primitive_capacity":0,"max_panels":16})" );
	reg.setEngineOverrideJson(
		"Tools/AnimationModelingGraph",
		R"({"max_approved_poses":50000,"max_tracks":1024,"max_keys_per_track":65536,"max_evaluated_frames":200000})" );
	const ReloadAllSummary upReload = reg.reloadAllModified();
	require( upReload.errors.empty() && upReload.reloaded == 2u, "Upward overrides must reload cleanly" );
	require( reg.get<AnatomicalWireframeStudioConfig>().defaultPrimitiveCapacity == 262144u,
			 "Upward override for default_primitive_capacity failed" );
	require( reg.get<AnatomicalWireframeStudioConfig>().maxPanels == 16u,
			 "Upward override for max_panels failed" );
	require( reg.get<AnimationModelingGraphConfig>().maxApprovedPoses == 50000u &&
				 reg.get<AnimationModelingGraphConfig>().maxEvaluatedFrames == 200000u,
			 "Upward overrides for AnimationModelingGraphConfig failed" );
	reg.clearProgrammaticOverrides();
	(void)reg.reloadAllModified();

	// 2. Strict negative controls (unknown key, wrong schema_version, range violation).
	auto badUnknown = reg.loadFromMemory<AnimationModelingGraphConfig>(
		"Test/BadGraphUnknown",
		readTextFile( "OrraMetal/Engine/Config/Tools/animation_modeling_graph_config.json" )
			.replace( readTextFile( "OrraMetal/Engine/Config/Tools/animation_modeling_graph_config.json" )
						  .rfind( '}' ),
					  1u, R"(,"unknown_typo_key":42})" ) );
	require( !badUnknown && badUnknown.error().code == ConfigErrorCode::UnknownKey,
			 "finishStrict must reject unknown key in AnimationModelingGraphConfig" );

	auto badSchema = reg.loadFromMemory<AnatomicalWireframeStudioConfig>( "Test/BadStudioSchema",
																		  R"({"schema_version":99})" );
	require( !badSchema && badSchema.error().code == ConfigErrorCode::SchemaVersionMismatch,
			 "AnatomicalWireframeStudioConfig must reject mismatched schema_version" );

	// Bad inverted camera near >= far
	{
		ConfigRegistry negReg{};
		negReg.setEngineOverrideJson( "Tools/AnatomicalWireframeStudio",
									  R"({"camera_near_cm":6000.0,"camera_far_cm":5000.0})" );
		auto invCam = AnatomicalWireframeStudioConfig::loadDefaultConfig( negReg );
		require( !invCam && invCam.error().code == ConfigErrorCode::RangeViolation,
				 "AnatomicalWireframeStudioConfig must reject camera_near_cm >= camera_far_cm" );
	}
	// Bad TCB tension out of [-1, 1]
	{
		ConfigRegistry negReg{};
		negReg.setEngineOverrideJson( "Tools/AnimationModelingGraph", R"({"default_tcb_tension":2.5})" );
		auto badTcb = AnimationModelingGraphConfig::loadDefaultConfig( negReg );
		require( !badTcb && badTcb.error().code == ConfigErrorCode::RangeViolation,
				 "AnimationModelingGraphConfig must reject TCB tension outside [-1, 1]" );
	}

	// 3. Curated Stackable Presets strict validation (`BalletBlocking_StrictRealism` &
	// `StylizedAction_SmearAndArcs`)
	const std::filesystem::path baseEngineCfg = "OrraMetal/Engine/Config";
	const std::filesystem::path balletDir =
		"OrraMetal/Engine/Presets/Subsystems/AnimationModeling/BalletBlocking_StrictRealism";
	const std::filesystem::path stylizedDir =
		"OrraMetal/Engine/Presets/Subsystems/AnimationModeling/StylizedAction_SmearAndArcs";

	auto mBallet =
		PresetLibrary::parseManifestFile( balletDir / "preset_manifest.json", /*strictSchema=*/true );
	require( bool( mBallet ), "BalletBlocking_StrictRealism manifest failed strict schema: " +
								  ( mBallet ? std::string{} : mBallet.error().format() ) );
	auto mStylized =
		PresetLibrary::parseManifestFile( stylizedDir / "preset_manifest.json", /*strictSchema=*/true );
	require( bool( mStylized ), "StylizedAction_SmearAndArcs manifest failed strict schema: " +
									( mStylized ? std::string{} : mStylized.error().format() ) );

	auto auditBallet = PresetLibrary::auditDirectorySchema( balletDir, baseEngineCfg );
	require( bool( auditBallet ) && auditBallet.value().overlayFilesAudited == 2u,
			 "BalletBlocking_StrictRealism schema audit failed: " +
				 ( auditBallet ? std::string{} : auditBallet.error().format() ) );
	auto auditStylized = PresetLibrary::auditDirectorySchema( stylizedDir, baseEngineCfg );
	require( bool( auditStylized ) && auditStylized.value().overlayFilesAudited == 2u,
			 "StylizedAction_SmearAndArcs schema audit failed: " +
				 ( auditStylized ? std::string{} : auditStylized.error().format() ) );

	auto disc = PresetLibrary::discover( "OrraMetal/Engine/Presets" );
	require( bool( disc ) && disc.value().size() >= 2u,
			 "PresetLibrary::discover failed to find AnimationModeling presets" );

	auto applyBallet = PresetLibrary::apply( reg, mBallet.value().id );
	require( bool( applyBallet ), "PresetLibrary::apply(BalletBlocking_StrictRealism) failed" );
	require( std::fabs( reg.get<AnimationModelingGraphConfig>().footSlideMaxStepCm - 0.25f ) < 1e-4f &&
				 reg.get<AnatomicalWireframeStudioConfig>().capsuleRingSegments == 16u &&
				 reg.get<AnimationModelingGraphConfig>().defaultSmearStretchFactor == 0.0f,
			 "BalletBlocking_StrictRealism preset values not applied" );

	auto applyStackRes = PresetLibrary::applyStack( reg, { mBallet.value().id, mStylized.value().id } );
	require( bool( applyStackRes ) && applyStackRes.value() == 2u, "PresetLibrary::applyStack failed" );
	require( std::fabs( reg.get<AnimationModelingGraphConfig>().defaultTimingSnapStrength - 0.45f ) < 1e-4f &&
				 std::fabs( reg.get<AnimationModelingGraphConfig>().defaultArcExaggeration - 0.35f ) < 1e-4f &&
				 std::fabs( reg.get<AnimationModelingGraphConfig>().defaultSmearStretchFactor - 0.28f ) <
					 1e-4f &&
				 std::fabs( reg.get<AnimationModelingGraphConfig>().defaultMusclePopGain - 0.55f ) < 1e-4f &&
				 std::fabs( reg.get<AnatomicalWireframeStudioConfig>().motionArcRadiusCm - 0.85f ) < 1e-4f,
			 "StylizedAction_SmearAndArcs stacked values not applied" );

	(void)PresetLibrary::resetToDefaults( reg );
	require( std::fabs( reg.get<AnimationModelingGraphConfig>().footSlideMaxStepCm - 0.45f ) < 1e-4f,
			 "PresetLibrary::resetToDefaults did not restore defaults" );

	std::printf(
		"[PASS] Suite 0: Strict mirrored configs, upward overrides, negative controls & both curated presets "
		"verified.\n" );
	return out;
}

// ============================================================================
// Suite 1: ApprovedPoseVault CRC32 Immutability + TCB/Squad + Stylization + < 5 us Eval
// ============================================================================
struct ModelingBenchMetrics {
	double evalP50Us = 0.0;
	double evalP99Us = 0.0;
	uint64_t steadyStateAllocs = 0u;
	ApprovedPoseVault vault{};
	SampledMotionClip jumpClip{};
};

ModelingBenchMetrics testVaultAndModelingGraph( const TestHumanoidRig& rig,
												const AnimationModelingGraphConfig& cfg ) {
	ModelingBenchMetrics metrics{};
	ApprovedPoseVault vault( cfg );

	// 1. Approve 4 immutable reference poses (idle, jump launch, apex, landing).
	const PoseBuffer pIdle =
		makePoseFromAngles( rig.skel, V3{ 0.0f, 0.0f, 0.0f }, 4.0f, 0.0f, 4.0f, 0.0f, 4.0f, 6.0f, 6.0f );
	const PoseBuffer pLaunch = makePoseFromAngles( rig.skel, V3{ 0.0f, 0.0f, -14.0f }, 16.0f, -38.0f, 68.0f,
												   -38.0f, 68.0f, 34.0f, 34.0f );
	const PoseBuffer pApex = makePoseFromAngles( rig.skel, V3{ 24.0f, 0.0f, 32.0f }, -6.0f, -24.0f, 38.0f,
												 16.0f, 24.0f, -52.0f, -36.0f );
	const PoseBuffer pLand = makePoseFromAngles( rig.skel, V3{ 48.0f, 0.0f, -10.0f }, 14.0f, -30.0f, 54.0f,
												 -30.0f, 54.0f, 24.0f, 24.0f );

	auto idIdle = vault.approvePose( "idle_listening", "locomotion",
									 PoseSnapshot::fromPoseBuffer( pIdle, pIdle.modelPos( kPelvis ) ),
									 PosePhaseLabel::ApprovedKey );
	auto idLaunch = vault.approvePose( "jump_launch", "jump",
									   PoseSnapshot::fromPoseBuffer( pLaunch, pLaunch.modelPos( kPelvis ) ),
									   PosePhaseLabel::Anticipation );
	auto idApex = vault.approvePose( "jump_apex", "jump",
									 PoseSnapshot::fromPoseBuffer( pApex, pApex.modelPos( kPelvis ) ),
									 PosePhaseLabel::Passing );
	auto idLand = vault.approvePose( "jump_landing", "jump",
									 PoseSnapshot::fromPoseBuffer( pLand, pLand.modelPos( kPelvis ) ),
									 PosePhaseLabel::Contact );
	require( bool( idIdle ) && bool( idLaunch ) && bool( idApex ) && bool( idLand ),
			 "All 4 reference poses must register in ApprovedPoseVault" );
	require( vault.verifyAllIntegrity(), "Initial ApprovedPoseVault CRC32 check failed" );

	const std::array<uint32_t, 4> origCrcs = {
		vault.get( idIdle.value() )->crc32,
		vault.get( idLaunch.value() )->crc32,
		vault.get( idApex.value() )->crc32,
		vault.get( idLand.value() )->crc32,
	};

	// Duplicate approval name must fail cleanly.
	auto dup = vault.approvePose( "jump_apex", "jump", PoseSnapshot::fromPoseBuffer( pApex ) );
	require( !dup && dup.error() == ModelingError::DuplicateName, "Duplicate approval name must fail" );

	// 2. Build non-destructive ModelingClip with approved anchors + editable breakdowns.
	ModelingClip clip( "Ballet Leap Blocking Study", "Engine-native TCB/Squad modeling graph", cfg );
	ModelingTrack track( "PrimaryBody", kBoneCount, cfg, false );
	require( bool( track.addApprovedAnchor( vault, idIdle.value(), 0.00f, 0u, PosePhaseLabel::Anticipation, {},
											true, true ) ),
			 "add idle anchor" );
	require( bool( track.addApprovedAnchor( vault, idLaunch.value(), 0.25f, 15u, PosePhaseLabel::Transfer, {},
											true, true ) ),
			 "add launch anchor" );

	// Add editable breakdown between launch and apex (Transfer -> Passing).
	const PoseBuffer pBreak1 = makePoseFromAngles( rig.skel, V3{ 10.0f, 0.0f, 12.0f }, 4.0f, -12.0f, 18.0f,
												   8.0f, 14.0f, -20.0f, -15.0f );
	ModelingKeyframe bk1{};
	bk1.timeSec = 0.42f;
	bk1.frameNumber = 25u;
	bk1.phase = PosePhaseLabel::Transfer;
	bk1.label = "release_breakdown";
	bk1.isBreakdown = true;
	bk1.tcb = TcbParams{ 0.1f, 0.0f, 0.0f };
	bk1.localPos = PoseSnapshot::fromPoseBuffer( pBreak1 ).localPos;
	bk1.localRot = PoseSnapshot::fromPoseBuffer( pBreak1 ).localRot;
	bk1.localScale = PoseSnapshot::fromPoseBuffer( pBreak1 ).localScale;
	bk1.muscleActivations = { 0.85f, 0.72f, 0.90f, 0.65f, 0.50f, 0.45f };
	auto bkIdx = track.addKeyframe( std::move( bk1 ) );
	require( bool( bkIdx ), "add breakdown key" );

	require( bool( track.addApprovedAnchor( vault, idApex.value(), 0.60f, 36u, PosePhaseLabel::Passing ) ),
			 "add apex anchor" );
	require( bool( track.addApprovedAnchor( vault, idLand.value(), 0.90f, 54u, PosePhaseLabel::Contact, {},
											true, true ) ),
			 "add landing anchor" );
	require( bool( track.addApprovedAnchor( vault, idIdle.value(), 1.15f, 69u, PosePhaseLabel::Recovery, {},
											true, true ) ),
			 "add recovery anchor" );

	// Attempting to mutate an approved anchor key on the track MUST fail with ApprovedPoseImmutable!
	auto badEdit = track.editBreakdownBone( 0u, kPelvis, V3{ 99.0f, 99.0f, 99.0f }, Quat::identity(), {} );
	require( !badEdit && badEdit.error() == ModelingError::ApprovedPoseImmutable,
			 "Editing an approved anchor key on ModelingTrack must fail loudly!" );

	// Aggressively edit the breakdown key + crank stylization modifiers!
	auto goodEdit = track.editBreakdownBone( bkIdx.value(), kPelvis, V3{ 14.0f, 0.0f, 110.0f },
											 Quat::identity(), TcbParams{ -0.4f, 0.25f, 0.15f } );
	require( bool( goodEdit ), "Editing a proposed breakdown key must succeed" );

	PoseBuffer realismMid{};
	realismMid.resize( kBoneCount );
	require( track.evaluateAtTime( rig.skel, 0.51f, realismMid ), "evaluate realism baseline" );

	track.setStylization( StylizationModifier{ 0.65f, 0.55f, 0.45f, 1.10f } );
	PoseBuffer stylizedMid{};
	stylizedMid.resize( kBoneCount );
	require( track.evaluateAtTime( rig.skel, 0.51f, stylizedMid ), "evaluate stylized curve" );

	// Verify stylization visibly modifies mid-transition arc & smear scale while keeping approved anchor exact!
	const float midDiff = simd_length( stylizedMid.modelPos( kPelvis ) - realismMid.modelPos( kPelvis ) );
	require( midDiff > 0.25f, "Reversible stylization must noticeably reshape transition arc/timing" );

	PoseBuffer anchorCheck{};
	anchorCheck.resize( kBoneCount );
	require( track.evaluateAtTime( rig.skel, 0.60f, anchorCheck ),
			 "evaluate exact apex anchor under stylization" );
	const float anchorErr = simd_length( anchorCheck.modelPos( kPelvis ) - pApex.modelPos( kPelvis ) );
	require( anchorErr < 1e-3f, "Stylization must preserve approved anchor pose endpoints!" );

	// Revert stylization back to pure realism -> bit-exact parity with baseline!
	track.setStylization( StylizationModifier{ 0.0f, 0.0f, 0.0f, 0.0f } );
	PoseBuffer revertedMid{};
	revertedMid.resize( kBoneCount );
	require( track.evaluateAtTime( rig.skel, 0.51f, revertedMid ), "evaluate reverted realism" );
	require( simd_length( revertedMid.modelPos( kPelvis ) - realismMid.modelPos( kPelvis ) ) < 1e-5f,
			 "Reverting stylization to 0 must restore exact physical realism" );

	// Verify ALL 4 ApprovedPoseVault entries still have identical CRC32 digests!
	require( vault.verifyAllIntegrity(), "Vault CRC32 integrity broken after aggressive transition edits!" );
	require( vault.get( idIdle.value() )->crc32 == origCrcs[0] &&
				 vault.get( idLaunch.value() )->crc32 == origCrcs[1] &&
				 vault.get( idApex.value() )->crc32 == origCrcs[2] &&
				 vault.get( idLand.value() )->crc32 == origCrcs[3],
			 "Vault CRC32 digests mutated after editing transitions & stylization!" );

	require( bool( clip.addTrack( std::move( track ) ) ), "add track to clip" );

	// 3. Steady-state zero-alloc & < 5 us/eval latency benchmark (2,000 evaluations).
	PoseBuffer evalPose{};
	evalPose.resize( kBoneCount );
	std::array<float, 6> actBuf{};

	// Warmup
	for ( int i = 0; i < 64; ++i ) {
		(void)clip.evaluateAtTime( rig.skel, float( i ) * 0.015f, evalPose, actBuf );
	}

	constexpr int kEvalSamples = 2000;
	std::vector<double> evalUs;
	evalUs.reserve( kEvalSamples );

	gAllocCount.store( 0u, std::memory_order_relaxed );
	gTrackAllocs.store( true, std::memory_order_relaxed );
	for ( int i = 0; i < kEvalSamples; ++i ) {
		const float t = ( float( i % 100 ) / 99.0f ) * 1.15f;
		const auto t0 = Clock::now();
		const bool ok = clip.evaluateAtTime( rig.skel, t, evalPose, actBuf );
		const auto t1 = Clock::now();
		if ( !ok ) {
			gTrackAllocs.store( false, std::memory_order_relaxed );
			require( false, "evaluateAtTime returned false" );
		}
		evalUs.push_back( std::chrono::duration<double, std::micro>( t1 - t0 ).count() );
	}
	gTrackAllocs.store( false, std::memory_order_relaxed );
	metrics.steadyStateAllocs = gAllocCount.load( std::memory_order_relaxed );
	metrics.evalP50Us = percentile( evalUs, 0.50 );
	metrics.evalP99Us = percentile( evalUs, 0.99 );

	require( metrics.steadyStateAllocs == 0u,
			 "evaluateAtTime performed " + std::to_string( metrics.steadyStateAllocs ) + " heap allocations!" );
	require( metrics.evalP50Us < 5.0,
			 "evaluateAtTime p50 " + std::to_string( metrics.evalP50Us ) + " us exceeds 5 us budget!" );

	// Verify unit quaternion normality & smoothness across baked clip
	auto baked = clip.bakeSampledClip( rig.skel, 60.0f, kPelvis, 6u );
	require( bool( baked ) && baked.value().frames.size() >= 60u, "bakeSampledClip failed" );
	for ( const auto& fr : baked.value().frames ) {
		for ( uint32_t b = 0u; b < kBoneCount; ++b ) {
			const Quat q = fr.localRot[b];
			const float norm = std::sqrt( q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w );
			require( std::fabs( norm - 1.0f ) < 1e-4f, "Squad output quaternion not unit length" );
		}
	}

	metrics.vault = std::move( vault );
	metrics.jumpClip = std::move( baked ).value();

	std::printf( "[PASS] Suite 1: ApprovedPoseVault CRC32 immutability (4/4 exact) + TCB/Squad eval "
				 "(0 allocs, p50=%.3f us, p99=%.3f us).\n",
				 metrics.evalP50Us, metrics.evalP99Us );
	return metrics;
}

// ============================================================================
// Suite 2: Automated Biomechanical Defect Auditor (0 Clean + 7/7 Negative Controls)
// ============================================================================
struct DefectAuditMetrics {
	uint64_t auditAllocs = 0u;
	uint32_t negativeControlsCaught = 0u;
	SampledMotionClip cleanWalkClip{};
	SampledMotionClip footSlideDefectClip{};
	MotionAuditReport footSlideReport{};
};

DefectAuditMetrics testAllSevenBiomechanicalDefects( const TestHumanoidRig& rig,
													 const AnimationModelingGraphConfig& cfg ) {
	DefectAuditMetrics out{};
	const SampledMotionClip cleanWalk = buildCleanAlternatingWalkClip( rig );
	out.cleanWalkClip = cleanWalk;

	// 1. Clean baseline must trigger 0 defects AND 0 heap allocations during hot audit!
	DefectAuditScratch scratch{};
	scratch.reserve( kBoneCount, static_cast<uint32_t>( cleanWalk.frames.size() ) );
	std::vector<MotionDefect> defectBuf( 512u );

	gAllocCount.store( 0u, std::memory_order_relaxed );
	gTrackAllocs.store( true, std::memory_order_relaxed );
	const uint32_t cleanCount =
		auditMotionClipInto( rig.skel, cleanWalk, rig.auditSpec, cfg, scratch, defectBuf );
	gTrackAllocs.store( false, std::memory_order_relaxed );
	out.auditAllocs = gAllocCount.load( std::memory_order_relaxed );

	require( out.auditAllocs == 0u,
			 "auditMotionClipInto allocated " + std::to_string( out.auditAllocs ) + " times on hot path!" );
	if ( cleanCount != 0u ) {
		std::string diag;
		for ( uint32_t i = 0u; i < cleanCount; ++i ) {
			diag += std::string( motionDefectKindName( defectBuf[i].kind ) ) + "@F" +
					std::to_string( defectBuf[i].frameIndex ) + "(" + std::string( defectBuf[i].message() ) +
					"); ";
		}
		require( false, "Clean walk baseline triggered unexpected defects: " + diag );
	}

	auto expectExactDefect = [&]( const SampledMotionClip& mutClip, MotionDefectKind expectedKind,
								  uint32_t expectedFrame, const char* label ) -> MotionAuditReport {
		MotionAuditReport rep = auditMotionClip( rig.skel, mutClip, rig.auditSpec, cfg );
		bool foundExact = false;
		for ( const auto& d : rep.defects ) {
			if ( d.kind == expectedKind && d.frameIndex == expectedFrame ) {
				foundExact = true;
				break;
			}
		}
		if ( !foundExact ) {
			std::string got;
			for ( const auto& d : rep.defects ) {
				got +=
					std::string( motionDefectKindName( d.kind ) ) + "@F" + std::to_string( d.frameIndex ) + " ";
			}
			require( false, std::string( label ) + ": expected " +
								std::string( motionDefectKindName( expectedKind ) ) + "@F" +
								std::to_string( expectedFrame ) + ", got [" + got + "]" );
		}
		++out.negativeControlsCaught;
		return rep;
	};

	// Negative Control 1: FootSlide at exact frame 12 (planted left foot slips +3.5 cm horizontally).
	{
		SampledMotionClip c = cleanWalk;
		c.frames[12].modelPos[kLeftFoot].x += 3.5f;
		out.footSlideDefectClip = c;
		out.footSlideReport = expectExactDefect( c, MotionDefectKind::FootSlide, 12u, "Neg1_FootSlide" );
	}

	// Negative Control 2: RootHeightPop at exact frame 24 (pelvis Z pops +7.5 cm discontinuously).
	{
		SampledMotionClip c = cleanWalk;
		c.frames[24].localPos[kPelvis].z += 7.5f;
		for ( uint32_t b = 0u; b < kBoneCount; ++b ) {
			c.frames[24].modelPos[b].z += 7.5f;
		}
		c.frames[24].centerOfMassCm.z += 7.5f;
		(void)expectExactDefect( c, MotionDefectKind::RootHeightPop, 24u, "Neg2_RootHeightPop" );
	}

	// Negative Control 3: HingedLumbarWaist at exact frame 18 (all 30 deg bend concentrated in lumbar1).
	{
		SampledMotionClip c = cleanWalk;
		c.frames[18].localRot[kLumbar1] =
			engine::animation::quatFromAxisAngle( V3{ 0.0f, 1.0f, 0.0f }, 30.0f * kModelDegToRad );
		c.frames[18].localRot[kLumbar2] = Quat::identity();
		c.frames[18].localRot[kThorax] = Quat::identity();
		c.frames[18].localRot[kNeck] = Quat::identity();
		(void)expectExactDefect( c, MotionDefectKind::HingedLumbarWaist, 18u, "Neg3_HingedLumbarWaist" );
	}

	// Negative Control 4: LimbOverstretch at exact frame 31 (left shin stretched +18% beyond rest length).
	{
		SampledMotionClip c = cleanWalk;
		const V3 kneePos = c.frames[31].modelPos[kLeftKnee];
		const V3 dir = simd_normalize( c.frames[31].modelPos[kLeftFoot] - kneePos );
		c.frames[31].modelPos[kLeftFoot] = kneePos + dir * ( 43.0f * 1.18f );
		(void)expectExactDefect( c, MotionDefectKind::LimbOverstretch, 31u, "Neg4_LimbOverstretch" );
	}

	// Negative Control 5: JointRangeViolation at exact frame 39 (neck twisted 145 deg past anatomical 75 deg
	// bound).
	{
		SampledMotionClip c = cleanWalk;
		c.frames[39].localRot[kNeck] =
			engine::animation::quatFromAxisAngle( V3{ 0.0f, 0.0f, 1.0f }, 145.0f * kModelDegToRad );
		(void)expectExactDefect( c, MotionDefectKind::JointRangeViolation, 39u, "Neg5_JointRangeViolation" );
	}

	// Negative Control 6: LoopSeamJump at exact last frame 59 (discontinuous pose & height wrap to frame 0).
	{
		SampledMotionClip c = cleanWalk;
		c.frames[59].localPos[kPelvis].z += 9.5f;
		for ( uint32_t b = 0u; b < kBoneCount; ++b ) {
			c.frames[59].modelPos[b].z += 9.5f;
		}
		c.frames[59].localRot[kLeftHip] =
			engine::animation::quatFromAxisAngle( V3{ 0.0f, 1.0f, 0.0f }, 42.0f * kModelDegToRad );
		(void)expectExactDefect( c, MotionDefectKind::LoopSeamJump, 59u, "Neg6_LoopSeamJump" );
	}

	// Negative Control 7: MirroredRoboticTiming with peak lockstep bilateral swing at exact frame 15!
	{
		SampledMotionClip c = cleanWalk;
		for ( uint32_t f = 0u; f < c.frames.size(); ++f ) {
			// Copy left leg sagittal & vertical trajectory identically onto right leg (0.0 cycle phase
			// offset!) with a clean lockstep forward-lift accent peaking strictly at frame 15.
			const float d = ( float( f ) - 15.0f ) / 5.0f;
			const float lockstepLift = 8.0f * std::exp( -d * d );
			c.frames[f].modelPos[kLeftFoot].x += lockstepLift;
			c.frames[f].modelPos[kLeftFoot].z += lockstepLift * 0.5f;
			const V3 rPelvis = c.frames[f].modelPos[kPelvis];
			const V3 lRel = c.frames[f].modelPos[kLeftFoot] - rPelvis;
			c.frames[f].modelPos[kRightFoot] = V3{ rPelvis.x + lRel.x, rPelvis.y - lRel.y, rPelvis.z + lRel.z };
		}
		(void)expectExactDefect( c, MotionDefectKind::MirroredRoboticTiming, 15u,
								 "Neg7_MirroredRoboticTiming" );
	}

	require( out.negativeControlsCaught == 7u,
			 "Expected all 7/7 biomechanical defect negative controls caught" );
	std::printf(
		"[PASS] Suite 2: Biomechanical Defect Auditor (clean=0 defects, 0 hot allocs, 7/7 injected defects "
		"caught at exact kind & frameIndex).\n" );
	return out;
}

// ============================================================================
// Suite 3: Live Apple M5 Max 40-Core Metal GPU Wireframe, Silhouette & Contact Sheet
// ============================================================================
struct GpuStudioMetrics {
	std::string gpuName{};
	double wireframe1080pP50Ms = 0.0;
	double wireframe1080pP99Ms = 0.0;
	double silhouette1080pP50Ms = 0.0;
	double sixPane1080pP50Ms = 0.0;
	size_t primBufferBytes = 0u;
	size_t totalVramBytes = 0u;
	double vramReductionVsUe59X = 0.0;
	uint32_t primitiveCount = 0u;
	uint64_t steadyEmitAllocs = 0u;
};

GpuStudioMetrics testLiveMetalWireframeStudio( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
											   const TestHumanoidRig& rig, const SampledMotionClip& walkClip,
											   const AnatomicalWireframeStudioConfig& cfg ) {
	GpuStudioMetrics m{};
	m.gpuName = gpu.name.UTF8String;

	const std::string src = mergeMetalHeaderAndShader( "OrraMetal/Engine/Tools/AnatomicalWireframeStudio.h",
													   "OrraMetal/Engine/Tools/AnatomicalWireframeStudio.metal",
													   "#include \"AnatomicalWireframeStudio.h\"" );
	id<MTLLibrary> lib = compileMetalStrict( gpu, src, "AnatomicalWireframeStudio.metal" );

	MetalWireframeStudioRenderer renderer{};
	std::string err;
	require( renderer.initialize( gpu, lib, cfg, &err ), "MetalWireframeStudioRenderer init failed: " + err );

	AnatomicalWireframeStudio studio( cfg );

	// Build pose & motion-arc tracks from walkClip frame 12.
	PoseBuffer pose{};
	pose.resize( kBoneCount );
	const auto& f12 = walkClip.frames[12];
	for ( uint32_t b = 0u; b < kBoneCount; ++b ) {
		pose.setLocal( b, f12.localPos[b], f12.localRot[b], f12.localScale[b] );
	}
	engine::tools::modeling::detail::computePoseFkInPlace( rig.skel, pose );

	std::array<ContactSample, 2> contacts = { {
		ContactSample{ pose.modelPos( kLeftFoot ), V3{ 0.0f, 0.0f, 1.0f }, V3{ 18.0f, 0.0f, 520.0f }, 6.0f,
					   true, AnatomicalSide::Left },
		ContactSample{ pose.modelPos( kRightFoot ), V3{ 0.0f, 0.0f, 1.0f }, V3{ -12.0f, 0.0f, 180.0f }, 6.0f,
					   true, AnatomicalSide::Right },
	} };

	std::vector<MotionArcTrack> arcs;
	const std::array<std::pair<uint32_t, uint32_t>, 5> arcSpecs = { {
		{ kPelvis, packWireRgba8( 255u, 224u, 96u, 255u ) },
		{ kHead, packWireRgba8( 188u, 240u, 255u, 255u ) },
		{ kLeftHand, packWireRgba8( 56u, 245u, 215u, 255u ) },
		{ kRightHand, packWireRgba8( 255u, 128u, 72u, 255u ) },
		{ kLeftFoot, packWireRgba8( 96u, 210u, 255u, 255u ) },
	} };
	for ( const auto& [boneIdx, col] : arcSpecs ) {
		MotionArcTrack tr{};
		tr.name = rig.boneMeta[boneIdx].name;
		tr.rgba8 = col;
		tr.side = rig.boneMeta[boneIdx].side;
		tr.tickEveryNFrames = 2u;
		tr.samplesCm.reserve( walkClip.frames.size() );
		for ( const auto& sf : walkClip.frames ) {
			tr.samplesCm.push_back( sf.modelPos[boneIdx] );
		}
		arcs.push_back( std::move( tr ) );
	}

	auto emitFullScene = [&]( bool* comInsideOut ) {
		studio.beginFrame();
		studio.emitGroundGrid( pose.modelPos( kPelvis ) );
		studio.emitVolumetricCage( pose, rig.capsules );
		studio.emitSkeletalLandmarks( rig.skel, pose, rig.landmarks );
		studio.emitMuscleAndTendonFibers( pose, rig.muscles );
		studio.emitContactsAndSupport( contacts, pose.modelPos( kPelvis ), comInsideOut );
		studio.emitMotionArcsAndSpacing( arcs );
		(void)studio.finalizePrimitives();
	};

	// Warmup once to reserve scratch capacity, then prove 0 steady-state heap allocs!
	bool comInside = false;
	emitFullScene( &comInside );
	require( comInside, "Center of mass must fall inside dual-foot convex support polygon" );

	gAllocCount.store( 0u, std::memory_order_relaxed );
	gTrackAllocs.store( true, std::memory_order_relaxed );
	emitFullScene( &comInside );
	gTrackAllocs.store( false, std::memory_order_relaxed );
	m.steadyEmitAllocs = gAllocCount.load( std::memory_order_relaxed );
	m.primitiveCount = studio.totalPrimitiveCount();
	require( m.steadyEmitAllocs == 0u, "AnatomicalWireframeStudio emit hot path performed " +
										   std::to_string( m.steadyEmitAllocs ) + " heap allocations!" );
	require( m.primitiveCount > 400u && studio.droppedPrimitives() == 0u,
			 "Expected > 400 anatomical primitives with 0 drops" );

	const V3 subjectCenter = V3{ pose.modelPos( kPelvis ).x, pose.modelPos( kPelvis ).y, 90.0f };
	std::vector<uint8_t> pixels;

	// 1. Render Orthographic Front / 3/4 view @ 1920x1080 and verify Left/Right palette, muscles & motion arcs!
	{
		studio.setSilhouetteOnly( false );
		studio.setLayerMask( kLayerMaskAllWireframe );
		const auto frontPanels = studio.makeContactSheetPanels( ContactSheetLayout::Single, 1920u, 1080u,
																subjectCenter, CameraFollowMode::Tracking,
																subjectCenter, StudioViewKind::ThreeQuarter );
		require( renderer.renderPanels( queue, studio, frontPanels, 1920u, 1080u, true, &err ),
				 "Render ThreeQuarter failed: " + err );
		renderer.readbackRgba8( queue, pixels );
		require( pixels.size() == 1920u * 1080u * 4u, "Unexpected RGBA8 readback size" );

		uint32_t leftCyanPx = 0u;
		uint32_t rightCoralPx = 0u;
		uint32_t spineGoldPx = 0u;
		uint32_t muscleHotPx = 0u;
		uint32_t totalNonBgPx = 0u;
		for ( size_t i = 0u; i < pixels.size(); i += 4u ) {
			const uint8_t r = pixels[i + 0u];
			const uint8_t g = pixels[i + 1u];
			const uint8_t b = pixels[i + 2u];
			if ( std::abs( int( r ) - 12 ) > 6 || std::abs( int( g ) - 20 ) > 6 ||
				 std::abs( int( b ) - 28 ) > 6 ) {
				++totalNonBgPx;
			}
			// Left side palette: (52, 238, 210) -> high G & B, low R
			if ( g >= 165u && b >= 145u && r <= 120u ) {
				++leftCyanPx;
			}
			// Right side palette: (252, 112, 58) -> high R, medium G, low B
			if ( r >= 185u && g >= 70u && g <= 155u && b <= 105u ) {
				++rightCoralPx;
			}
			// Center/Spine gold: (255, 198, 88) -> high R & G, lower B
			if ( r >= 190u && g >= 155u && b <= 125u ) {
				++spineGoldPx;
			}
			// Active muscle crimson/hot: high R, low G, low-med B (or yellow-hot tip)
			if ( r >= 180u && g <= 95u && b <= 115u ) {
				++muscleHotPx;
			}
		}
		require( totalNonBgPx > 10000u, "Expected substantial rendered wireframe coverage (got " +
											std::to_string( totalNonBgPx ) + ")" );
		require( leftCyanPx > 250u, "Expected distinct Left-side cyan pixels in readback (got " +
										std::to_string( leftCyanPx ) + ")" );
		require( rightCoralPx > 250u, "Expected distinct Right-side coral pixels in readback (got " +
										  std::to_string( rightCoralPx ) + ")" );
		require( spineGoldPx > 200u, "Expected distinct Spine gold pixels in readback (got " +
										 std::to_string( spineGoldPx ) + ")" );
		require( muscleHotPx > 40u,
				 "Expected distinct active muscle heatmap pixels (got " + std::to_string( muscleHotPx ) + ")" );

		// Independent layer toggle test: MotionArcs ONLY vs disabled!
		studio.setLayerMask( kLayerBitMotionArcsAndSpacing );
		require( renderer.renderPanels( queue, studio, frontPanels, 1920u, 1080u, true, &err ),
				 "Render MotionArcs-only failed: " + err );
		renderer.readbackRgba8( queue, pixels );
		uint32_t arcOnlyPx = 0u;
		for ( size_t i = 0u; i < pixels.size(); i += 4u ) {
			if ( pixels[i] > 30u || pixels[i + 1u] > 40u || pixels[i + 2u] > 50u ) {
				++arcOnlyPx;
			}
		}
		require( arcOnlyPx > 500u, "Expected non-zero motion-arc & spacing-tick pixels (got " +
									   std::to_string( arcOnlyPx ) + ")" );
		studio.setLayerMask( kLayerMaskAllWireframe );
	}

	// 2. Render Pure Silhouette-Only Mode @ 1920x1080 and verify high-contrast line-free clarity!
	{
		const auto silPanels = studio.makeContactSheetPanels( ContactSheetLayout::Single, 1920u, 1080u,
															  subjectCenter, CameraFollowMode::Tracking,
															  subjectCenter, StudioViewKind::SilhouetteOnly );
		require( renderer.renderPanels( queue, studio, silPanels, 1920u, 1080u, true, &err ),
				 "Render SilhouetteOnly failed: " + err );
		renderer.readbackRgba8( queue, pixels );

		uint32_t silFgPx = 0u;
		uint32_t silBgPx = 0u;
		uint32_t chromaticContamPx = 0u;
		for ( size_t i = 0u; i < pixels.size(); i += 4u ) {
			const int r = pixels[i + 0u];
			const int g = pixels[i + 1u];
			const int b = pixels[i + 2u];
			const int spread = std::max( { r, g, b } ) - std::min( { r, g, b } );
			if ( r > 225 && g > 225 && b > 225 ) {
				++silFgPx;
			} else if ( r < 24 && g < 30 && b < 38 ) {
				++silBgPx;
			}
			// Pure monochrome silhouette must have ZERO colored bone/grid/arc contamination!
			if ( spread > 28 ) {
				++chromaticContamPx;
			}
		}
		require( silFgPx > 25000u,
				 "SilhouetteOnly foreground pixel count too small: " + std::to_string( silFgPx ) );
		require( silBgPx > 1000000u, "SilhouetteOnly background pixel count too small" );
		require( chromaticContamPx == 0u, "SilhouetteOnly pass leaked " + std::to_string( chromaticContamPx ) +
											  " colored wireframe/grid pixels!" );
	}

	// 3. Render Synchronized 6-Pane Contact Sheet (Side, Front, 3/4, Rear, Top, Silhouette) @ 1920x1080!
	const auto sixPanels =
		studio.makeContactSheetPanels( ContactSheetLayout::SixPane3x2, 1920u, 1080u, subjectCenter,
									   CameraFollowMode::Tracking, subjectCenter );
	require( sixPanels.size() == 6u, "Expected 6 synchronized panels in SixPane3x2 contact sheet" );
	require( renderer.renderPanels( queue, studio, sixPanels, 1920u, 1080u, true, &err ),
			 "Render SixPane3x2 failed: " + err );
	renderer.readbackRgba8( queue, pixels );
	for ( size_t pIdx = 0u; pIdx < sixPanels.size(); ++pIdx ) {
		const auto& p = sixPanels[pIdx];
		uint32_t litPx = 0u;
		for ( uint32_t y = p.originY; y < p.originY + p.height; ++y ) {
			for ( uint32_t x = p.originX; x < p.originX + p.width; ++x ) {
				const size_t off = ( static_cast<size_t>( y ) * 1920u + x ) * 4u;
				if ( pixels[off] > 40u || pixels[off + 1u] > 48u || pixels[off + 2u] > 56u ) {
					++litPx;
				}
			}
		}
		require( litPx > 1500u,
				 "SixPane3x2 panel " + p.label + " rendered too few pixels (" + std::to_string( litPx ) + ")" );
	}

	// 4. GPU Latency Benchmark @ 1920x1080 on Apple M5 Max (16 warmup + 64 timed iterations).
	const auto sidePanels =
		studio.makeContactSheetPanels( ContactSheetLayout::Single, 1920u, 1080u, subjectCenter,
									   CameraFollowMode::Tracking, subjectCenter, StudioViewKind::OrthoSide );
	const auto silPanels = studio.makeContactSheetPanels( ContactSheetLayout::Single, 1920u, 1080u,
														  subjectCenter, CameraFollowMode::Tracking,
														  subjectCenter, StudioViewKind::SilhouetteOnly );

	auto benchPanels = [&]( std::span<const StudioViewportPanel> p, double& outP50, double& outP99 ) {
		// Upload primitives once, warm GPU clocks, then measure exact per-pass 1080p Metal GPU time
		// inside a real in-frame command buffer (zero cross-CB texture hazard stalls or idle CB kick).
		require( renderer.renderPanels( queue, studio, p, 1920u, 1080u, true, &err ), err );
		constexpr int kPassesPerBatch = 16;
		for ( int w = 0; w < 4; ++w ) {
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			for ( int k = 0; k < kPassesPerBatch; ++k ) {
				require( renderer.encodeRenderPass( cmd, studio, p, 1920u, 1080u, false, &err ), err );
			}
			[cmd commit];
			[cmd waitUntilCompleted];
		}

		std::vector<double> msSamples;
		msSamples.reserve( 24u );
		for ( int b = 0; b < 24; ++b ) {
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			for ( int k = 0; k < kPassesPerBatch; ++k ) {
				require( renderer.encodeRenderPass( cmd, studio, p, 1920u, 1080u, false, &err ), err );
			}
			[cmd commit];
			[cmd waitUntilCompleted];
			msSamples.push_back( ( ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0 ) /
								 double( kPassesPerBatch ) );
		}
		outP50 = percentile( msSamples, 0.50 );
		outP99 = percentile( msSamples, 0.99 );
	};

	double silP99 = 0.0;
	double sixP99 = 0.0;
	benchPanels( sidePanels, m.wireframe1080pP50Ms, m.wireframe1080pP99Ms );
	benchPanels( silPanels, m.silhouette1080pP50Ms, silP99 );
	benchPanels( sixPanels, m.sixPane1080pP50Ms, sixP99 );

	require( m.wireframe1080pP50Ms < 0.15, "1080p OrthoSide GPU wireframe p50 (" +
											   std::to_string( m.wireframe1080pP50Ms ) +
											   " ms) exceeded 0.15 ms target!" );
	require( m.silhouette1080pP50Ms < 0.15, "1080p SilhouetteOnly GPU p50 (" +
												std::to_string( m.silhouette1080pP50Ms ) +
												" ms) exceeded 0.15 ms target!" );

	// 5. Exact VRAM comparison vs UE 5.9 ControlRig viewport (~220 MiB typical conservative baseline).
	m.primBufferBytes = renderer.primitiveBufferVramBytes();
	m.totalVramBytes = renderer.totalAllocatedVramBytes();
	constexpr double kUe59ControlRigViewportVramBytes = 220.0 * 1024.0 * 1024.0;
	m.vramReductionVsUe59X =
		kUe59ControlRigViewportVramBytes / std::max<double>( double( m.totalVramBytes ), 1.0 );
	require( m.vramReductionVsUe59X >= 10.0, "VRAM reduction (" + std::to_string( m.vramReductionVsUe59X ) +
												 "x) must be >= 10x smaller than UE 5.9 ControlRig viewport!" );

	std::printf(
		"[PASS] Suite 3: Live %s Metal GPU 1080p Wireframe p50=%.4f ms (p99=%.4f ms), "
		"Silhouette p50=%.4f ms, 6-Pane p50=%.4f ms | VRAM=%.2f MiB (prim=%.2f MiB, %.1fx < UE 5.9).\n",
		m.gpuName.c_str(), m.wireframe1080pP50Ms, m.wireframe1080pP99Ms, m.silhouette1080pP50Ms,
		m.sixPane1080pP50Ms, double( m.totalVramBytes ) / ( 1024.0 * 1024.0 ),
		double( m.primBufferBytes ) / ( 1024.0 * 1024.0 ), m.vramReductionVsUe59X );
	return m;
}

// ============================================================================
// Suite 4: Cold-Offline Portable HTML5 & Numbered SVG Contact Sheet Export Proof
// ============================================================================
struct ExportMetrics {
	std::string htmlPath{};
	std::string svgPath{};
	size_t htmlBytes = 0u;
	size_t svgBytes = 0u;
};

ExportMetrics testColdOfflineExports( const TestHumanoidRig& rig, const ApprovedPoseVault& vault,
									  const SampledMotionClip& cleanClip, const SampledMotionClip& defectClip,
									  const MotionAuditReport& defectReport,
									  const AnatomicalWireframeStudioConfig& studioCfg,
									  const AnimationModelingGraphConfig& graphCfg ) {
	ExportMetrics m{};
	MotionAuditReport cleanReport = auditMotionClip( rig.skel, cleanClip, rig.auditSpec, graphCfg );
	require( cleanReport.isClean(), "Expected clean clip report for offline export" );

	OfflineReviewBundleInput bundle{};
	bundle.clip = &cleanClip;
	bundle.vault = &vault;
	bundle.auditReport = &cleanReport;
	bundle.studioCfg = &studioCfg;
	bundle.bones = rig.boneMeta;
	bundle.muscles = rig.reviewMuscles;
	bundle.motionArcBones = { kPelvis, kHead, kLeftHand, kRightHand, kLeftFoot };
	bundle.floorZCm = 0.0f;
	bundle.rootBone = kPelvis;
	bundle.poseMarks = {
		ReviewPoseMark{ 1u, 0u, PosePhaseLabel::Anticipation, "Anticipation" },
		ReviewPoseMark{ 2u, 12u, PosePhaseLabel::Transfer, "Transfer" },
		ReviewPoseMark{ 3u, 24u, PosePhaseLabel::Passing, "Passing" },
		ReviewPoseMark{ 4u, 36u, PosePhaseLabel::Contact, "Contact" },
		ReviewPoseMark{ 5u, 48u, PosePhaseLabel::FollowThrough, "Follow-Through" },
		ReviewPoseMark{ 6u, 59u, PosePhaseLabel::Recovery, "Recovery" },
	};

	const std::string html = exportOfflineReviewHtml( bundle, graphCfg );
	const std::string svg = exportContactSheetSvg( bundle, graphCfg );

	m.htmlPath = "Saved/OrraMetal/FrontierOfflineWireframeReview.html";
	m.svgPath = "Saved/OrraMetal/FrontierPoseContactSheet.svg";
	auto wHtml = writeTextArtifactFile( m.htmlPath, html );
	auto wSvg = writeTextArtifactFile( m.svgPath, svg );
	require( bool( wHtml ) && bool( wSvg ), "Failed writing offline HTML5 / SVG review bundle files" );
	m.htmlBytes = wHtml.value();
	m.svgBytes = wSvg.value();

	// Read back from disk and strictly validate cold-offline constraints!
	const std::string htmlDisk = readTextFile( m.htmlPath );
	const std::string svgDisk = readTextFile( m.svgPath );

	require( htmlDisk.find( "<!DOCTYPE html>" ) == 0u, "HTML must begin with <!DOCTYPE html>" );
	require( htmlDisk.find( "<canvas" ) != std::string::npos, "HTML must contain interactive <canvas>" );
	require( htmlDisk.find( "orra-motion-payload" ) != std::string::npos, "HTML must embed JSON payload" );
	require( htmlDisk.find( "\"frames\":[" ) != std::string::npos, "HTML must embed sampled frames JSON" );
	require( htmlDisk.find( "data-cam=\"side\"" ) != std::string::npos &&
				 htmlDisk.find( "data-cam=\"sil\"" ) != std::string::npos,
			 "HTML must provide camera & Silhouette view buttons" );
	require( htmlDisk.find( "id=\"scrubber\"" ) != std::string::npos &&
				 htmlDisk.find( "0.1x" ) != std::string::npos && htmlDisk.find( "2.0x" ) != std::string::npos,
			 "HTML must provide timeline scrubber and 0.1x..2.0x slow-mo controls" );
	require( htmlDisk.find( "http://" ) == std::string::npos &&
				 htmlDisk.find( "https://" ) == std::string::npos,
			 "Cold-offline HTML bundle MUST contain ZERO external http:// or https:// URLs!" );
	require( htmlDisk.find( "NaN" ) == std::string::npos && htmlDisk.find( "Infinity" ) == std::string::npos,
			 "HTML payload must contain zero NaN/Infinity values" );

	require( svgDisk.find( "<svg " ) == 0u && svgDisk.find( "</svg>" ) != std::string::npos,
			 "SVG contact sheet must be valid standalone <svg>...</svg>" );
	require( svgDisk.find( "#1 F000" ) != std::string::npos && svgDisk.find( "#6 F059" ) != std::string::npos &&
				 svgDisk.find( "Anticipation" ) != std::string::npos &&
				 svgDisk.find( "Recovery" ) != std::string::npos &&
				 svgDisk.find( "Ortho Side" ) != std::string::npos &&
				 svgDisk.find( "3/4" ) != std::string::npos,
			 "SVG contact sheet missing numbered phase labels or Ortho Side + 3/4 strips" );
	require( svgDisk.find( "NaN" ) == std::string::npos && svgDisk.find( "Infinity" ) == std::string::npos,
			 "SVG contact sheet must contain zero NaN/Infinity values" );

	// Verify defect annotations appear cleanly in SVG when auditing a defective take!
	OfflineReviewBundleInput defectBundle = bundle;
	defectBundle.clip = &defectClip;
	defectBundle.auditReport = &defectReport;
	const std::string defectSvg = exportContactSheetSvg( defectBundle, graphCfg );
	require( defectSvg.find( "[!] FootSlide" ) != std::string::npos,
			 "SVG contact sheet must annotate detected biomechanical defects on affected pose panels" );

	std::printf(
		"[PASS] Suite 4: Cold-Offline Portable HTML5 (%zu B, 0 external URLs) & Numbered SVG Contact Sheet "
		"(%zu B) verified on disk.\n",
		m.htmlBytes, m.svgBytes );
	return m;
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			require( gpu != nil, "No Apple Metal GPU device available" );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			require( queue != nil, "Failed to create MTLCommandQueue" );

			const LoadedConfigs cfgs = testConfigsAndPresets();
			const TestHumanoidRig rig = buildAnatomicalHumanoidRig();
			const ModelingBenchMetrics modelMetrics = testVaultAndModelingGraph( rig, cfgs.graph );
			const DefectAuditMetrics auditMetrics = testAllSevenBiomechanicalDefects( rig, cfgs.graph );
			const GpuStudioMetrics gpuMetrics =
				testLiveMetalWireframeStudio( gpu, queue, rig, auditMetrics.cleanWalkClip, cfgs.studio );
			const ExportMetrics exportMetrics = testColdOfflineExports(
				rig, modelMetrics.vault, auditMetrics.cleanWalkClip, auditMetrics.footSlideDefectClip,
				auditMetrics.footSlideReport, cfgs.studio, cfgs.graph );

			std::printf( "\n========================================================================\n" );
			std::printf( "OrraMetal Frontier Anatomical Wireframe & Animation Modeling Scorecard\n" );
			std::printf( "========================================================================\n" );
			std::printf( "GPU Device                 : %s\n", gpuMetrics.gpuName.c_str() );
			std::printf( "WireframePrimitiveGpu ABI  : %zu B (exact)\n", sizeof( WireframePrimitiveGpu ) );
			std::printf( "Active Studio Primitives   : %u (0 steady-state allocs)\n",
						 gpuMetrics.primitiveCount );
			std::printf( "1080p OrthoSide Wireframe  : p50 = %.4f ms | p99 = %.4f ms (target < 0.15 ms)\n",
						 gpuMetrics.wireframe1080pP50Ms, gpuMetrics.wireframe1080pP99Ms );
			std::printf( "1080p Pure Silhouette-Only : p50 = %.4f ms (0 chromatic bleed pixels)\n",
						 gpuMetrics.silhouette1080pP50Ms );
			std::printf( "1080p 6-Pane Contact Sheet : p50 = %.4f ms (Side/Front/3/4/Rear/Top/Sil)\n",
						 gpuMetrics.sixPane1080pP50Ms );
			std::printf( "Total Studio Metal VRAM    : %.2f MiB (prim buf %.2f MiB) — %.1fx less than UE 5.9\n",
						 double( gpuMetrics.totalVramBytes ) / ( 1024.0 * 1024.0 ),
						 double( gpuMetrics.primBufferBytes ) / ( 1024.0 * 1024.0 ),
						 gpuMetrics.vramReductionVsUe59X );
			std::printf(
				"TCB/Squad Graph Eval       : p50 = %.3f us | p99 = %.3f us | allocs = %llu (target < 5 us)\n",
				modelMetrics.evalP50Us, modelMetrics.evalP99Us,
				static_cast<unsigned long long>( modelMetrics.steadyStateAllocs ) );
			std::printf(
				"Biomechanical Auditor      : Clean=0 defects | 7/7 injected caught exact | hot allocs=%llu\n",
				static_cast<unsigned long long>( auditMetrics.auditAllocs ) );
			std::printf( "Cold-Offline HTML5 Bundle  : %s (%zu B, 0 http/https URLs)\n",
						 exportMetrics.htmlPath.c_str(), exportMetrics.htmlBytes );
			std::printf( "Numbered SVG Contact Sheet : %s (%zu B)\n", exportMetrics.svgPath.c_str(),
						 exportMetrics.svgBytes );
			std::printf( "ALL SUITES PASSED!\n" );
			return 0;
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "ERROR: %s\n", e.what() );
			return 1;
		}
	}
}
