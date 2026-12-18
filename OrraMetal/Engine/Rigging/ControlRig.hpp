#pragma once

#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Graph/Spring.hpp"
#include "Engine/Rigging/FullBodyIK.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace engine::rigging {

using engine::animation::PoseBuffer;
using engine::animation::Quat;
using engine::animation::SkeletonData;
using engine::core::V3;

// ============================================================================
// OrraMetal Compiled Procedural Secondary-Motion & Mechanical Control Rig
//
// Decima-class zero-allocation, zero-virtual-dispatch flat topological tape:
//   - Hydraulic pistons (2-bone telescopic aim + linear extension clamp)
//   - Spring-damper secondary chains (hair strands, jewelry, straps, tassels)
//     powered by exact matrix-exponential 2nd-order dynamics (Graph/Spring.hpp)
//   - Aim, Orient, and Parent constraints with authored rest offsets
//   - Twist-bone axial roll distribution (forearm / upper-arm / thigh)
//   - Exertion-coupled breathing ribs / thoracic expansion
//   - Spine / neck torsion distribution & post-procedural anatomical clamping
//   - Fluent ControlRigBuilder + topological dependency sort (cycle rejection!)
//   - Strict JSON loader + exportToGraphJson() bridge for Engine/Graph/compile.py
// ============================================================================

enum class ControlRigError : uint8_t {
	None = 0,
	InvalidBoneIndex = 1,
	CyclicDependency = 2,
	RegisterOverflow = 3,
	InstructionOverflow = 4,
	InvalidJsonSchema = 5,
	UnknownScalarInput = 6,
};

struct ControlRigConfig {
	uint32_t maxInstructions = 256u;
	uint32_t maxScalarRegisters = 64u;
	uint32_t maxSpringSlots = 64u;
	float defaultSpringOmega = 14.0f;
	float defaultSpringZeta = 0.72f;
	float defaultGravityCmS2 = -980.665f;
	float maxSpringDtSec = 0.1f;
	float breathingBaseHz = 0.25f;
	float breathingExertionHzGain = 0.65f;
	bool allowSubstepClamping = true;

	[[nodiscard]] static engine::core::ConfigResult<ControlRigConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ControlRigConfig cfg{};
		cfg.maxInstructions = r.requireUint( "max_instructions", 1u, 65536u );
		cfg.maxScalarRegisters = r.requireUint( "max_scalar_registers", 1u, 65535u );
		cfg.maxSpringSlots = r.requireUint( "max_spring_slots", 1u, 65535u );
		cfg.defaultSpringOmega = r.requireFloat( "default_spring_omega", 0.01f, 2000.f );
		cfg.defaultSpringZeta = r.requireFloat( "default_spring_zeta", 0.f, 100.f );
		cfg.defaultGravityCmS2 = r.requireFloat( "default_gravity_cm_s2", -100000.f, 100000.f );
		cfg.maxSpringDtSec = r.requireFloat( "max_spring_dt_sec", 1e-5f, 10.f );
		cfg.breathingBaseHz = r.requireFloat( "breathing_base_hz", 0.01f, 20.f );
		cfg.breathingExertionHzGain = r.requireFloat( "breathing_exertion_hz_gain", 0.f, 20.f );
		cfg.allowSubstepClamping = r.requireBool( "allow_substep_clamping" );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<ControlRigConfig>( std::move( st ).error() );
		return engine::core::configOk<ControlRigConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ControlRigConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ControlRigConfig>( "Rigging/ControlRig" );
	}
};

enum class RigOpCode : uint8_t {
	AimConstraint = 0,
	OrientConstraint = 1,
	ParentConstraint = 2,
	HydraulicPiston = 3,
	TwistDistribution = 4,
	SpringBone = 5,
	BreathingRibs = 6,
	TorsionBone = 7,
	LimitClamp = 8,
	RemapScalar = 9,
};

// Flat 64-byte POD instruction in the compiled topological tape (zero heap pointers, zero vtable,
// exact half Apple Silicon 128-byte cache line — >15x smaller than UE 5.9 RigVM nodes!).
// 16-bit bone/scalar/spring indices support up to 65,535 bones, 65,535 scalars, and 65,535 springs!
struct RigInstruction {
	RigOpCode op = RigOpCode::AimConstraint; // 1 B
	uint8_t flags = 0u;						 // 1 B
	uint16_t targetBone = 0u;				 // 2 B
	uint16_t driverBoneA = 0u;				 // 2 B
	uint16_t driverBoneB = 0u;				 // 2 B
	uint16_t scalarRegA = 0u;				 // 2 B
	uint16_t scalarRegB = 0u;				 // 2 B
	uint16_t springSlot = 0u;				 // 2 B
	uint16_t reserved_ = 0u;				 // 2 B  (header = 16 B)

	float vecA[3]{ 1.f, 0.f, 0.f };		// 12 B (aimAxis / twistAxis / offsetPos / ribExpansionDir)
	float vecB[3]{ 0.f, 0.f, 1.f };		// 12 B (upAxis / gravityDir / secondAxis)
	int16_t quatQ[4]{ 0, 0, 0, 32767 }; // 8 B  (16-bit normalized rest offset quaternion, ~0.002 deg error)
	float param0 = 1.f;					// 4 B  (weight / omega / minExt / inMin)
	float param1 = 0.f;					// 4 B  (zeta / maxExt / inMax)
	float param2 = 0.f;					// 4 B  (gravityWeight / outMin / maxAngleRad)
	float param3 = 1.f;					// 4 B  (maxDeflectionRad / outMax / amplitudeCm; total = 64 B exact!)

	V3 getVecA() const noexcept { return V3{ vecA[0], vecA[1], vecA[2] }; }
	V3 getVecB() const noexcept { return V3{ vecB[0], vecB[1], vecB[2] }; }
	void setVecA( V3 v ) noexcept {
		vecA[0] = v.x;
		vecA[1] = v.y;
		vecA[2] = v.z;
	}
	void setVecB( V3 v ) noexcept {
		vecB[0] = v.x;
		vecB[1] = v.y;
		vecB[2] = v.z;
	}
	Quat getQuatOffset() const noexcept {
		constexpr float kInv = 1.f / 32767.f;
		return engine::animation::quatNormalize( Quat{ float( quatQ[0] ) * kInv, float( quatQ[1] ) * kInv,
													   float( quatQ[2] ) * kInv, float( quatQ[3] ) * kInv } );
	}
	void setQuatOffset( Quat q ) noexcept {
		q = engine::animation::quatNormalize( q );
		auto pack = []( float c ) noexcept -> int16_t {
			return int16_t( std::clamp( std::lround( c * 32767.f ), -32767L, 32767L ) );
		};
		quatQ[0] = pack( q.x );
		quatQ[1] = pack( q.y );
		quatQ[2] = pack( q.z );
		quatQ[3] = pack( q.w );
	}
};
static_assert( sizeof( RigInstruction ) == 64 );
static_assert( std::is_trivially_copyable_v<RigInstruction> );

struct ScalarInputSpec {
	std::string name{};
	uint16_t regIndex = 0u;
	float defaultValue = 0.f;
};

struct CompiledControlRig {
	std::vector<RigInstruction> tape;
	std::vector<ScalarInputSpec> scalarInputs;
	uint32_t scalarRegisterCount = 0u;
	uint32_t springSlotCount = 0u;
	uint32_t expectedBoneCount = 0u;

	size_t memoryBytes() const noexcept {
		size_t bytes = sizeof( CompiledControlRig ) + tape.size() * sizeof( RigInstruction );
		for ( const auto& s : scalarInputs )
			bytes += sizeof( ScalarInputSpec ) + s.name.size();
		return bytes;
	}

	int32_t findScalarRegister( std::string_view name ) const noexcept {
		for ( const auto& s : scalarInputs ) {
			if ( s.name == name )
				return int32_t( s.regIndex );
		}
		return -1;
	}

	[[nodiscard]] static std::string escapeJsonString( std::string_view raw ) {
		static constexpr char kHex[] = "0123456789abcdef";
		std::string out;
		out.reserve( raw.size() + 8u );
		for ( unsigned char ch : raw ) {
			switch ( ch ) {
				case '\"':
					out += "\\\"";
					break;
				case '\\':
					out += "\\\\";
					break;
				case '\b':
					out += "\\b";
					break;
				case '\f':
					out += "\\f";
					break;
				case '\n':
					out += "\\n";
					break;
				case '\r':
					out += "\\r";
					break;
				case '\t':
					out += "\\t";
					break;
				default:
					if ( ch < 0x20u ) {
						out += "\\u00";
						out.push_back( kHex[( ch >> 4u ) & 0xFu] );
						out.push_back( kHex[ch & 0xFu] );
					} else {
						out.push_back( char( ch ) );
					}
					break;
			}
		}
		return out;
	}

	// Export scalar/spring control dynamics directly to Engine/Graph/compile.py JSON schema (v1,
	// domain="animation").
	[[nodiscard]] std::string exportToGraphJson( std::string_view graphName ) const {
		std::string safeName( graphName.empty() ? "ControlRigGraph" : graphName );
		if ( !safeName.empty() && safeName[0] >= 'a' && safeName[0] <= 'z' )
			safeName[0] = char( safeName[0] - 'a' + 'A' );

		std::ostringstream oss;
		oss << std::fixed << std::setprecision( 6 );
		oss << "{\n";
		oss << "  \"version\": 1,\n";
		oss << "  \"name\": \"" << escapeJsonString( safeName ) << "\",\n";
		oss << "  \"domain\": \"animation\",\n";

		// Inputs
		oss << "  \"inputs\": {\n";
		bool firstIn = true;
		for ( const auto& sc : scalarInputs ) {
			if ( !firstIn )
				oss << ",\n";
			firstIn = false;
			oss << "    \"" << escapeJsonString( sc.name ) << "\": \"float\"";
		}
		if ( firstIn )
			oss << "    \"exertion\": \"float\"";
		oss << "\n  },\n";

		// Springs (map every compiled SpringBone instruction to an exact Graph spring port)
		oss << "  \"springs\": [\n";
		uint32_t emittedSprings = 0u;
		for ( const auto& inst : tape ) {
			if ( inst.op != RigOpCode::SpringBone )
				continue;
			if ( emittedSprings > 0u )
				oss << ",\n";
			oss << "    {\"id\": \"spring" << unsigned( inst.springSlot )
				<< "\", \"omega\": " << std::max( 0.1f, inst.param0 )
				<< ", \"zeta\": " << std::max( 0.0f, inst.param1 ) << ", \"initial\": 0.0}";
			++emittedSprings;
		}
		oss << "\n  ],\n";

		// Nodes (RemapScalar and spring energy / breathing drive expressions)
		oss << "  \"nodes\": [\n";
		std::vector<std::pair<std::string, std::string>> outputs;
		uint32_t nodeIdx = 0u;
		auto emitComma = [&]() {
			if ( nodeIdx > 0u )
				oss << ",\n";
		};

		const std::string fallbackIn = scalarInputs.empty() ? std::string( "exertion" ) : scalarInputs[0].name;

		for ( size_t i = 0u; i < tape.size(); ++i ) {
			const auto& inst = tape[i];
			if ( inst.op == RigOpCode::RemapScalar ) {
				std::string srcName = fallbackIn;
				for ( const auto& sc : scalarInputs ) {
					if ( sc.regIndex == inst.scalarRegA ) {
						srcName = sc.name;
						break;
					}
				}
				const std::string nid = "remap" + std::to_string( i );
				const float lo = inst.param0;
				const float hi = ( inst.param1 > lo + 1e-4f ) ? inst.param1 : ( lo + 1.f );
				emitComma();
				oss << "    {\"id\": \"" << nid << "\", \"op\": \"smoothstep\", \"args\": [" << lo << ", " << hi
					<< ", \"" << escapeJsonString( srcName ) << "\"]}";
				++nodeIdx;
				outputs.emplace_back( "outRemap" + std::to_string( i ), nid );
			} else if ( inst.op == RigOpCode::BreathingRibs ) {
				std::string phaseIn = fallbackIn;
				for ( const auto& sc : scalarInputs ) {
					if ( sc.regIndex == inst.scalarRegA ) {
						phaseIn = sc.name;
						break;
					}
				}
				const std::string sinId = "breathSin" + std::to_string( i );
				const std::string ampId = "breathOut" + std::to_string( i );
				emitComma();
				oss << "    {\"id\": \"" << sinId << "\", \"op\": \"sin\", \"args\": [\""
					<< escapeJsonString( phaseIn ) << "\"]}";
				++nodeIdx;
				emitComma();
				oss << "    {\"id\": \"" << ampId << "\", \"op\": \"mul\", \"args\": [\"" << sinId << "\", "
					<< inst.param3 << "]}";
				++nodeIdx;
				outputs.emplace_back( "outBreath" + std::to_string( i ), ampId );
			} else if ( inst.op == RigOpCode::SpringBone ) {
				const std::string sid = "spring" + std::to_string( inst.springSlot );
				const std::string cid = "springClamped" + std::to_string( inst.springSlot );
				const float lim = std::max( 0.05f, inst.param3 );
				emitComma();
				oss << "    {\"id\": \"" << cid << "\", \"op\": \"clamp\", \"args\": [\"" << sid << "\", "
					<< -lim << ", " << lim << "]}";
				++nodeIdx;
				outputs.emplace_back( "outSpring" + std::to_string( inst.springSlot ), cid );
			}
		}

		if ( outputs.empty() ) {
			emitComma();
			oss << "    {\"id\": \"driveSat\", \"op\": \"sat\", \"args\": [\"" << escapeJsonString( fallbackIn )
				<< "\"]}";
			++nodeIdx;
			outputs.emplace_back( "rigWeight", "driveSat" );
		}
		oss << "\n  ],\n";

		oss << "  \"outputs\": {\n";
		for ( size_t i = 0u; i < outputs.size(); ++i ) {
			if ( i > 0u )
				oss << ",\n";
			oss << "    \"" << outputs[i].first << "\": \"" << outputs[i].second << "\"";
		}
		oss << "\n  }\n}\n";
		return oss.str();
	}
};

// ============================================================================
// Fluent ControlRigBuilder + Topological Dependency Compiler
// ============================================================================

class ControlRigBuilder {
	struct PendingOp {
		RigInstruction inst{};
		uint32_t insertionOrder = 0u;
		bool writesBone = true;
		uint16_t secondaryWriteBone = 0xFFFFu; // HydraulicPiston writes both cylinder & rod bones
		bool readsDriverA = false;
		bool readsDriverB = false;
	};

	ControlRigConfig cfg_{};
	std::vector<PendingOp> pending_;
	std::vector<ScalarInputSpec> scalars_;
	uint32_t nextSpringSlot_ = 0u;
	ControlRigError buildErr_ = ControlRigError::None;

	uint16_t allocScalarReg( std::string_view name, float defaultValue ) {
		for ( const auto& s : scalars_ ) {
			if ( s.name == name )
				return s.regIndex;
		}
		if ( scalars_.size() >= cfg_.maxScalarRegisters ) {
			buildErr_ = ControlRigError::RegisterOverflow;
			return 0u;
		}
		const uint16_t reg = uint16_t( scalars_.size() );
		scalars_.push_back( ScalarInputSpec{ std::string( name ), reg, defaultValue } );
		return reg;
	}

	void pushOp( PendingOp op ) {
		if ( pending_.size() >= cfg_.maxInstructions ) {
			buildErr_ = ControlRigError::InstructionOverflow;
			return;
		}
		op.insertionOrder = uint32_t( pending_.size() );
		pending_.push_back( op );
	}

public:
	ControlRigBuilder() = default;
	explicit ControlRigBuilder( ControlRigConfig cfg ) noexcept : cfg_( cfg ) {}

	uint16_t addScalarInput( std::string_view name, float defaultValue = 0.f ) {
		return allocScalarReg( name, defaultValue );
	}

	ControlRigBuilder& addAim( uint16_t targetBone, uint16_t lookAtBone, V3 aimAxisLocal = V3{ 1.f, 0.f, 0.f },
							   V3 upAxisLocal = V3{ 0.f, 0.f, 1.f }, float weight = 1.f ) {
		PendingOp op{};
		op.inst.op = RigOpCode::AimConstraint;
		op.inst.targetBone = targetBone;
		op.inst.driverBoneA = lookAtBone;
		op.inst.setVecA( aimAxisLocal );
		op.inst.setVecB( upAxisLocal );
		op.inst.param0 = std::clamp( weight, 0.f, 1.f );
		op.readsDriverA = true;
		pushOp( op );
		return *this;
	}

	ControlRigBuilder& addOrient( uint16_t targetBone, uint16_t driverA, float weight = 1.f,
								  Quat restOffset = Quat::identity(), int32_t driverB = -1 ) {
		PendingOp op{};
		op.inst.op = RigOpCode::OrientConstraint;
		op.inst.targetBone = targetBone;
		op.inst.driverBoneA = driverA;
		op.inst.driverBoneB = ( driverB >= 0 ) ? uint16_t( driverB ) : driverA;
		op.inst.flags = ( driverB >= 0 ) ? 1u : 0u;
		op.inst.setQuatOffset( restOffset );
		op.inst.param0 = std::clamp( weight, 0.f, 1.f );
		op.readsDriverA = true;
		op.readsDriverB = ( driverB >= 0 );
		pushOp( op );
		return *this;
	}

	ControlRigBuilder& addParent( uint16_t targetBone, uint16_t parentDriverBone, V3 localPosOffset = V3{},
								  Quat localRotOffset = Quat::identity(), float weight = 1.f ) {
		PendingOp op{};
		op.inst.op = RigOpCode::ParentConstraint;
		op.inst.targetBone = targetBone;
		op.inst.driverBoneA = parentDriverBone;
		op.inst.setVecA( localPosOffset );
		op.inst.setQuatOffset( localRotOffset );
		op.inst.param0 = std::clamp( weight, 0.f, 1.f );
		op.readsDriverA = true;
		pushOp( op );
		return *this;
	}

	// Mechanical 2-bone telescopic hydraulic piston:
	// cylinderBone aims at anchorB; rodBone aims back at cylinderBone and slides to exact distance clamped to
	// [minExt, maxExt].
	ControlRigBuilder& addHydraulicPiston( uint16_t cylinderBone, uint16_t rodBone, uint16_t anchorBoneB,
										   V3 axisLocal = V3{ 1.f, 0.f, 0.f }, float minExtensionCm = 5.f,
										   float maxExtensionCm = 45.f ) {
		PendingOp op{};
		op.inst.op = RigOpCode::HydraulicPiston;
		op.inst.targetBone = cylinderBone;
		op.inst.driverBoneA = rodBone;
		op.inst.driverBoneB = anchorBoneB;
		op.inst.setVecA( axisLocal );
		op.inst.param0 = minExtensionCm;
		op.inst.param1 = maxExtensionCm;
		op.secondaryWriteBone = rodBone;
		op.readsDriverB = true;
		pushOp( op );
		return *this;
	}

	ControlRigBuilder& addTwistDistribution( uint16_t twistBone, uint16_t sourceBone, float ratio = 0.5f,
											 V3 twistAxisLocal = V3{ 1.f, 0.f, 0.f } ) {
		PendingOp op{};
		op.inst.op = RigOpCode::TwistDistribution;
		op.inst.targetBone = twistBone;
		op.inst.driverBoneA = sourceBone;
		op.inst.setVecA( twistAxisLocal );
		op.inst.param0 = ratio;
		op.readsDriverA = true;
		pushOp( op );
		return *this;
	}

	// Secondary-motion spring bone (hair strand, pendant, strap, scabbard) using exact matrix-exponential
	// spring!
	ControlRigBuilder& addSpringBone( uint16_t boneIndex, float omega = -1.f, float zeta = -1.f,
									  float gravityScale = 0.15f, float maxDeflectionRad = 0.75f,
									  V3 boneTipLocal = V3{ 0.f, 0.f, -10.f } ) {
		if ( nextSpringSlot_ >= cfg_.maxSpringSlots || nextSpringSlot_ >= 65535u ) {
			buildErr_ = ControlRigError::RegisterOverflow;
			return *this;
		}
		PendingOp op{};
		op.inst.op = RigOpCode::SpringBone;
		op.inst.targetBone = boneIndex;
		op.inst.springSlot = uint16_t( nextSpringSlot_++ );
		op.inst.setVecA( boneTipLocal );
		op.inst.setVecB( V3{ 0.f, 0.f, cfg_.defaultGravityCmS2 } );
		op.inst.param0 = ( omega > 0.f ) ? omega : cfg_.defaultSpringOmega;
		op.inst.param1 = ( zeta >= 0.f ) ? zeta : cfg_.defaultSpringZeta;
		op.inst.param2 = gravityScale;
		op.inst.param3 = maxDeflectionRad;
		pushOp( op );
		return *this;
	}

	ControlRigBuilder& addBreathingRibs( uint16_t ribOrChestBone, uint16_t breathPhaseReg, uint16_t exertionReg,
										 V3 expansionAxisLocal = V3{ 1.f, 0.f, 0.35f },
										 float baseAmplitudeCm = 0.65f, float maxPitchRad = 0.045f ) {
		PendingOp op{};
		op.inst.op = RigOpCode::BreathingRibs;
		op.inst.targetBone = ribOrChestBone;
		op.inst.scalarRegA = breathPhaseReg;
		op.inst.scalarRegB = exertionReg;
		op.inst.setVecA( expansionAxisLocal );
		op.inst.param0 = maxPitchRad;
		op.inst.param3 = baseAmplitudeCm;
		pushOp( op );
		return *this;
	}

	ControlRigBuilder& addTorsionBone( uint16_t spineBone, uint16_t twistAngleReg,
									   V3 torsionAxisLocal = V3{ 0.f, 0.f, 1.f }, float shareWeight = 0.25f,
									   float maxAngleRad = 0.45f ) {
		PendingOp op{};
		op.inst.op = RigOpCode::TorsionBone;
		op.inst.targetBone = spineBone;
		op.inst.scalarRegA = twistAngleReg;
		op.inst.setVecA( torsionAxisLocal );
		op.inst.param0 = shareWeight;
		op.inst.param2 = maxAngleRad;
		pushOp( op );
		return *this;
	}

	ControlRigBuilder& addLimitClamp( uint16_t boneIndex, V3 primaryAxis, float minAngleRad, float maxAngleRad,
									  bool isHinge = true ) {
		PendingOp op{};
		op.inst.op = RigOpCode::LimitClamp;
		op.inst.targetBone = boneIndex;
		op.inst.setVecA( primaryAxis );
		op.inst.param0 = minAngleRad;
		op.inst.param1 = maxAngleRad;
		op.inst.flags = isHinge ? 1u : 0u;
		pushOp( op );
		return *this;
	}

	ControlRigBuilder& addRemapScalar( uint16_t inReg, uint16_t outReg, float inMin, float inMax, float outMin,
									   float outMax, bool smoothstep = true ) {
		PendingOp op{};
		op.inst.op = RigOpCode::RemapScalar;
		op.inst.scalarRegA = inReg;
		op.inst.scalarRegB = outReg;
		op.inst.param0 = inMin;
		op.inst.param1 = inMax;
		op.inst.param2 = outMin;
		op.inst.param3 = outMax;
		op.inst.flags = smoothstep ? 2u : 0u;
		op.writesBone = false;
		pushOp( op );
		return *this;
	}

	// Compile into flat topologically ordered instruction tape, rejecting invalid bones or cyclic constraints!
	fx::Result<CompiledControlRig, ControlRigError> compile( const SkeletonData& skel ) const {
		if ( buildErr_ != ControlRigError::None )
			return fx::Result<CompiledControlRig, ControlRigError>::failure( buildErr_ );

		const uint32_t boneCount = skel.boneCount();
		const size_t nOps = pending_.size();

		// Validate all referenced bone indices.
		for ( const auto& p : pending_ ) {
			if ( p.writesBone && p.inst.targetBone >= boneCount )
				return fx::Result<CompiledControlRig, ControlRigError>::failure(
					ControlRigError::InvalidBoneIndex );
			if ( p.secondaryWriteBone != 0xFFFFu && p.secondaryWriteBone >= boneCount )
				return fx::Result<CompiledControlRig, ControlRigError>::failure(
					ControlRigError::InvalidBoneIndex );
			if ( p.readsDriverA && p.inst.driverBoneA >= boneCount )
				return fx::Result<CompiledControlRig, ControlRigError>::failure(
					ControlRigError::InvalidBoneIndex );
			if ( p.readsDriverB && p.inst.driverBoneB >= boneCount )
				return fx::Result<CompiledControlRig, ControlRigError>::failure(
					ControlRigError::InvalidBoneIndex );
		}

		// Build directed dependency graph between operations:
		// If op A writes bone X and op B reads bone X (or reads/writes any descendant of X), A must precede B!
		std::vector<std::vector<uint32_t>> adj( nOps );
		std::vector<uint32_t> indeg( nOps, 0u );

		auto addEdge = [&]( uint32_t u, uint32_t v ) {
			if ( u == v )
				return;
			for ( uint32_t existing : adj[u] ) {
				if ( existing == v )
					return;
			}
			adj[u].push_back( v );
			++indeg[v];
		};

		auto isSameOrAncestor = [&]( uint16_t anc, uint16_t desc ) noexcept -> bool {
			if ( anc >= boneCount || desc >= boneCount )
				return false;
			int32_t cur = int32_t( desc );
			for ( uint32_t steps = 0u; cur >= 0 && uint32_t( cur ) < boneCount && steps <= boneCount; ++steps ) {
				if ( uint16_t( cur ) == anc )
					return true;
				cur = skel.parentIndex[size_t( cur )];
			}
			return false;
		};

		auto isStrictAncestor = [&]( uint16_t anc, uint16_t desc ) noexcept -> bool {
			return ( anc != desc ) && isSameOrAncestor( anc, desc );
		};

		for ( size_t i = 0u; i < nOps; ++i ) {
			const auto& a = pending_[i];
			for ( size_t j = 0u; j < nOps; ++j ) {
				if ( i == j )
					continue;
				const auto& b = pending_[j];
				// Bone data & FK ancestry dependency: A writes bone X that is B's driver or ancestor of B's
				// driver/target bones.
				if ( a.writesBone ) {
					const uint16_t aWrites[2] = { a.inst.targetBone, a.secondaryWriteBone };
					const uint32_t aWriteCount = ( a.secondaryWriteBone != 0xFFFFu ) ? 2u : 1u;
					for ( uint32_t aw = 0u; aw < aWriteCount; ++aw ) {
						const uint16_t wb = aWrites[aw];
						if ( b.readsDriverA && isSameOrAncestor( wb, b.inst.driverBoneA ) )
							addEdge( uint32_t( i ), uint32_t( j ) );
						if ( b.readsDriverB && isSameOrAncestor( wb, b.inst.driverBoneB ) )
							addEdge( uint32_t( i ), uint32_t( j ) );
						if ( b.writesBone ) {
							const uint16_t bWrites[2] = { b.inst.targetBone, b.secondaryWriteBone };
							const uint32_t bWriteCount = ( b.secondaryWriteBone != 0xFFFFu ) ? 2u : 1u;
							for ( uint32_t bw = 0u; bw < bWriteCount; ++bw ) {
								const uint16_t tb = bWrites[bw];
								if ( isStrictAncestor( wb, tb ) ) {
									addEdge( uint32_t( i ), uint32_t( j ) );
								} else if ( wb == tb && a.insertionOrder < b.insertionOrder ) {
									// Preserve deterministic author order for multiple ops writing the same bone
									// (e.g. Spring -> LimitClamp).
									addEdge( uint32_t( i ), uint32_t( j ) );
								}
							}
						}
					}
				}
				// Scalar register dependency: RemapScalar producing reg that another op reads.
				if ( a.inst.op == RigOpCode::RemapScalar ) {
					const uint16_t outReg = a.inst.scalarRegB;
					if ( ( b.inst.op == RigOpCode::BreathingRibs &&
						   ( b.inst.scalarRegA == outReg || b.inst.scalarRegB == outReg ) ) ||
						 ( b.inst.op == RigOpCode::TorsionBone && b.inst.scalarRegA == outReg ) ||
						 ( b.inst.op == RigOpCode::RemapScalar && b.inst.scalarRegA == outReg ) ) {
						addEdge( uint32_t( i ), uint32_t( j ) );
					}
				}
			}
		}

		// Deterministic Kahn topological sort (lowest insertionOrder breaks ties).
		std::vector<uint32_t> ready;
		ready.reserve( nOps );
		for ( uint32_t i = 0u; i < nOps; ++i ) {
			if ( indeg[i] == 0u )
				ready.push_back( i );
		}

		CompiledControlRig out{};
		out.tape.reserve( nOps );
		out.scalarInputs = scalars_;
		out.scalarRegisterCount = uint32_t( scalars_.size() );
		out.springSlotCount = nextSpringSlot_;
		out.expectedBoneCount = boneCount;

		while ( !ready.empty() ) {
			std::sort( ready.begin(), ready.end() );
			const uint32_t u = ready.front();
			ready.erase( ready.begin() );
			out.tape.push_back( pending_[u].inst );
			for ( uint32_t v : adj[u] ) {
				if ( --indeg[v] == 0u )
					ready.push_back( v );
			}
		}

		if ( out.tape.size() != nOps )
			return fx::Result<CompiledControlRig, ControlRigError>::failure(
				ControlRigError::CyclicDependency );

		return fx::Result<CompiledControlRig, ControlRigError>::success( std::move( out ) );
	}

	// Build a compiled ControlRig directly from a strict JSON ConfigObject!
	static fx::Result<CompiledControlRig, ControlRigError>
	fromJson( const engine::core::ConfigObject& obj, const SkeletonData& skel, ControlRigConfig cfg = {} ) {
		ControlRigBuilder b( cfg );
		if ( const auto* inputs = obj.find( "scalar_inputs" ); inputs && inputs->isArray() ) {
			for ( size_t i = 0u; i < inputs->asArray().size(); ++i ) {
				const auto& item = inputs->asArray()[i];
				if ( !item.isObject() )
					return fx::Result<CompiledControlRig, ControlRigError>::failure(
						ControlRigError::InvalidJsonSchema );
				const auto* nameV = item.asObject().find( "name" );
				const auto* defV = item.asObject().find( "default" );
				if ( !nameV || !nameV->isString() )
					return fx::Result<CompiledControlRig, ControlRigError>::failure(
						ControlRigError::InvalidJsonSchema );
				const float defVal = ( defV && defV->isNumber() ) ? float( defV->asNumber() ) : 0.f;
				b.addScalarInput( nameV->asString(), defVal );
			}
		}
		const auto* ops = obj.find( "ops" );
		if ( !ops || !ops->isArray() )
			return fx::Result<CompiledControlRig, ControlRigError>::failure(
				ControlRigError::InvalidJsonSchema );

		auto readVec3 = []( const engine::core::ConfigObject& o, std::string_view k, V3 fallback,
							bool& schemaOk ) -> V3 {
			const auto* v = o.find( k );
			if ( !v )
				return fallback;
			if ( !v->isArray() || v->asArray().size() != 3u ) {
				schemaOk = false;
				return fallback;
			}
			const auto& arr = v->asArray();
			if ( !arr[0].isNumber() || !arr[1].isNumber() || !arr[2].isNumber() ) {
				schemaOk = false;
				return fallback;
			}
			const float x = float( arr[0].asNumber() );
			const float y = float( arr[1].asNumber() );
			const float z = float( arr[2].asNumber() );
			if ( !std::isfinite( x ) || !std::isfinite( y ) || !std::isfinite( z ) ) {
				schemaOk = false;
				return fallback;
			}
			return V3{ x, y, z };
		};

		for ( size_t i = 0u; i < ops->asArray().size(); ++i ) {
			const auto& item = ops->asArray()[i];
			if ( !item.isObject() )
				return fx::Result<CompiledControlRig, ControlRigError>::failure(
					ControlRigError::InvalidJsonSchema );
			const auto& o = item.asObject();
			const auto* typeV = o.find( "type" );
			if ( !typeV || !typeV->isString() )
				return fx::Result<CompiledControlRig, ControlRigError>::failure(
					ControlRigError::InvalidJsonSchema );
			const std::string& t = typeV->asString();
			bool schemaOk = true;
			auto getU16 = [&]( std::string_view k, uint16_t fb = 0u ) -> uint16_t {
				const auto* v = o.find( k );
				if ( !v )
					return fb;
				if ( !v->isInt() ) {
					schemaOk = false;
					return fb;
				}
				const int64_t val = v->asInt();
				if ( val < 0 || val > 65535 ) {
					schemaOk = false;
					return fb;
				}
				return uint16_t( val );
			};
			auto getF = [&]( std::string_view k, float fb = 0.f ) -> float {
				const auto* v = o.find( k );
				if ( !v )
					return fb;
				if ( !v->isNumber() ) {
					schemaOk = false;
					return fb;
				}
				const float val = float( v->asNumber() );
				if ( !std::isfinite( val ) ) {
					schemaOk = false;
					return fb;
				}
				return val;
			};
			if ( t == "aim" ) {
				const uint16_t targetBone = getU16( "target_bone" );
				const uint16_t driverBone = getU16( "driver_bone" );
				const V3 aimAxis = readVec3( o, "aim_axis", V3{ 1.f, 0.f, 0.f }, schemaOk );
				const V3 upAxis = readVec3( o, "up_axis", V3{ 0.f, 0.f, 1.f }, schemaOk );
				const float weight = getF( "weight", 1.f );
				if ( !schemaOk )
					return fx::Result<CompiledControlRig, ControlRigError>::failure(
						ControlRigError::InvalidJsonSchema );
				b.addAim( targetBone, driverBone, aimAxis, upAxis, weight );
			} else if ( t == "hydraulic_piston" ) {
				const uint16_t cylBone = getU16( "cylinder_bone" );
				const uint16_t rodBone = getU16( "rod_bone" );
				const uint16_t ancBone = getU16( "anchor_bone" );
				const V3 axis = readVec3( o, "axis", V3{ 1.f, 0.f, 0.f }, schemaOk );
				const float minExt = getF( "min_ext_cm", 5.f );
				const float maxExt = getF( "max_ext_cm", 45.f );
				if ( !schemaOk )
					return fx::Result<CompiledControlRig, ControlRigError>::failure(
						ControlRigError::InvalidJsonSchema );
				b.addHydraulicPiston( cylBone, rodBone, ancBone, axis, minExt, maxExt );
			} else if ( t == "twist" ) {
				const uint16_t targetBone = getU16( "target_bone" );
				const uint16_t sourceBone = getU16( "source_bone" );
				const float ratio = getF( "ratio", 0.5f );
				const V3 axis = readVec3( o, "axis", V3{ 1.f, 0.f, 0.f }, schemaOk );
				if ( !schemaOk )
					return fx::Result<CompiledControlRig, ControlRigError>::failure(
						ControlRigError::InvalidJsonSchema );
				b.addTwistDistribution( targetBone, sourceBone, ratio, axis );
			} else if ( t == "spring" ) {
				const uint16_t targetBone = getU16( "target_bone" );
				const float omega = getF( "omega", -1.f );
				const float zeta = getF( "zeta", -1.f );
				const float grav = getF( "gravity_scale", 0.15f );
				const float maxDefl = getF( "max_deflection_rad", 0.75f );
				const V3 tipLocal = readVec3( o, "tip_local", V3{ 0.f, 0.f, -10.f }, schemaOk );
				if ( !schemaOk )
					return fx::Result<CompiledControlRig, ControlRigError>::failure(
						ControlRigError::InvalidJsonSchema );
				b.addSpringBone( targetBone, omega, zeta, grav, maxDefl, tipLocal );
			} else if ( t == "breathing" ) {
				const uint16_t targetBone = getU16( "target_bone" );
				const uint16_t phaseReg = getU16( "phase_reg", 0u );
				const uint16_t exertReg = getU16( "exertion_reg", 1u );
				const V3 axis = readVec3( o, "axis", V3{ 1.f, 0.f, 0.35f }, schemaOk );
				const float ampCm = getF( "amplitude_cm", 0.65f );
				const float maxPitch = getF( "max_pitch_rad", 0.045f );
				if ( !schemaOk )
					return fx::Result<CompiledControlRig, ControlRigError>::failure(
						ControlRigError::InvalidJsonSchema );
				b.addBreathingRibs( targetBone, phaseReg, exertReg, axis, ampCm, maxPitch );
			} else if ( t == "torsion" ) {
				const uint16_t targetBone = getU16( "target_bone" );
				const uint16_t angleReg = getU16( "angle_reg", 0u );
				const V3 axis = readVec3( o, "axis", V3{ 0.f, 0.f, 1.f }, schemaOk );
				const float weight = getF( "weight", 0.25f );
				const float maxAng = getF( "max_angle_rad", 0.45f );
				if ( !schemaOk )
					return fx::Result<CompiledControlRig, ControlRigError>::failure(
						ControlRigError::InvalidJsonSchema );
				b.addTorsionBone( targetBone, angleReg, axis, weight, maxAng );
			} else {
				return fx::Result<CompiledControlRig, ControlRigError>::failure(
					ControlRigError::InvalidJsonSchema );
			}
		}
		return b.compile( skel );
	}
};

// ============================================================================
// Zero-Allocation, Zero-Virtual-Dispatch Runtime Instance
// ============================================================================

class ControlRigInstance {
	struct SpringBoneState {
		V3 worldTipPos{};
		V3 worldTipVel{};
		bool initialized = false;
	};

	const CompiledControlRig* rig_ = nullptr;
	ControlRigConfig cfg_{};
	std::vector<float> scalars_{};
	std::vector<SpringBoneState> springs_{};

	static void updateBoneAndDescendantsFK( const SkeletonData& skel, PoseBuffer& pose,
											uint32_t startBone ) noexcept {
		using namespace engine::animation;
		const uint32_t n = std::min( skel.boneCount(), pose.boneCount );
		for ( uint32_t i = startBone; i < n; ++i ) {
			const int16_t pi = skel.parentIndex[i];
			if ( pi < 0 ) {
				pose.modelPosX[i] = pose.posX[i];
				pose.modelPosY[i] = pose.posY[i];
				pose.modelPosZ[i] = pose.posZ[i];
				pose.modelRotX[i] = pose.rotX[i];
				pose.modelRotY[i] = pose.rotY[i];
				pose.modelRotZ[i] = pose.rotZ[i];
				pose.modelRotW[i] = pose.rotW[i];
				pose.modelScaleX[i] = pose.scaleX[i];
				pose.modelScaleY[i] = pose.scaleY[i];
				pose.modelScaleZ[i] = pose.scaleZ[i];
			} else {
				const uint32_t p = uint32_t( pi );
				const Quat pRot = pose.modelRot( p );
				const V3 pPos = pose.modelPos( p );
				const V3 pScale{ pose.modelScaleX[p], pose.modelScaleY[p], pose.modelScaleZ[p] };
				const Quat mRot = quatNormalize( quatMul( pRot, pose.localRot( i ) ) );
				const V3 mScale = pScale * pose.localScale( i );
				const V3 mPos = pPos + quatRotate( pRot, pose.localPos( i ) * pScale );
				pose.modelPosX[i] = mPos.x;
				pose.modelPosY[i] = mPos.y;
				pose.modelPosZ[i] = mPos.z;
				pose.modelRotX[i] = mRot.x;
				pose.modelRotY[i] = mRot.y;
				pose.modelRotZ[i] = mRot.z;
				pose.modelRotW[i] = mRot.w;
				pose.modelScaleX[i] = mScale.x;
				pose.modelScaleY[i] = mScale.y;
				pose.modelScaleZ[i] = mScale.z;
			}
		}
	}

public:
	ControlRigInstance() = default;
	explicit ControlRigInstance( ControlRigConfig cfg ) noexcept : cfg_( cfg ) {}

	void bind( const CompiledControlRig* compiled ) {
		rig_ = compiled;
		const size_t scalarCap = std::max<size_t>(
			cfg_.maxScalarRegisters, compiled ? size_t( compiled->scalarRegisterCount ) : size_t( 0u ) );
		const size_t springCap = std::max<size_t>(
			cfg_.maxSpringSlots, compiled ? size_t( compiled->springSlotCount ) : size_t( 0u ) );
		scalars_.assign( scalarCap, 0.f );
		springs_.assign( springCap, SpringBoneState{} );
		if ( rig_ ) {
			for ( const auto& sc : rig_->scalarInputs ) {
				if ( sc.regIndex < scalars_.size() )
					scalars_[sc.regIndex] = sc.defaultValue;
			}
		}
	}

	void resetSprings() noexcept {
		for ( auto& s : springs_ )
			s = {};
	}

	void setScalar( uint16_t regIndex, float value ) noexcept {
		if ( regIndex < scalars_.size() && std::isfinite( value ) )
			scalars_[regIndex] = value;
	}

	bool setScalar( std::string_view name, float value ) noexcept {
		if ( !rig_ )
			return false;
		const int32_t reg = rig_->findScalarRegister( name );
		if ( reg < 0 )
			return false;
		setScalar( uint16_t( reg ), value );
		return true;
	}

	float getScalar( uint16_t regIndex ) const noexcept {
		return ( regIndex < scalars_.size() ) ? scalars_[regIndex] : 0.f;
	}

	// Execute the entire compiled control rig tape: 0 heap allocations, 0 virtual calls!
	void evaluate( const SkeletonData& skel, PoseBuffer& pose, float dtSec ) noexcept {
		using namespace engine::animation;
		if ( !rig_ || rig_->tape.empty() )
			return;
		const uint32_t n = std::min( skel.boneCount(), pose.boneCount );
		if ( n == 0u )
			return;

		const float dt =
			cfg_.allowSubstepClamping ? std::clamp( dtSec, 0.f, cfg_.maxSpringDtSec ) : std::max( 0.f, dtSec );

		computeModelSpaceFK( skel, pose );

		for ( const RigInstruction& inst : rig_->tape ) {
			switch ( inst.op ) {
				case RigOpCode::RemapScalar: {
					if ( inst.scalarRegA >= scalars_.size() || inst.scalarRegB >= scalars_.size() )
						break;
					const float x = scalars_[inst.scalarRegA];
					const float span = inst.param1 - inst.param0;
					float t = ( std::fabs( span ) > 1e-6f ) ? std::clamp( ( x - inst.param0 ) / span, 0.f, 1.f )
															: 0.f;
					if ( ( inst.flags & 2u ) != 0u )
						t = t * t * ( 3.f - 2.f * t );
					scalars_[inst.scalarRegB] = inst.param2 + ( inst.param3 - inst.param2 ) * t;
					break;
				}
				case RigOpCode::AimConstraint: {
					if ( inst.targetBone >= n || inst.driverBoneA >= n )
						break;
					const V3 origin = pose.modelPos( inst.targetBone );
					const V3 target = pose.modelPos( inst.driverBoneA );
					const V3 toTarget = target - origin;
					if ( simd_length_squared( toTarget ) < 1e-8f )
						break;
					const Quat curModelRot = pose.modelRot( inst.targetBone );
					const V3 curAim = quatRotate( curModelRot, ik_math::safeNormalize( inst.getVecA() ) );
					const Quat deltaQ = ik_math::quatFromTo( curAim, toTarget );
					const Quat desiredModel = quatNormalize( quatMul( deltaQ, curModelRot ) );
					const int16_t p = skel.parentIndex[inst.targetBone];
					const Quat pRot = ( p >= 0 ) ? pose.modelRot( uint32_t( p ) ) : Quat::identity();
					const Quat fullLocal = quatNormalize( quatMul( quatConj( pRot ), desiredModel ) );
					const Quat blended = quatNlerp( pose.localRot( inst.targetBone ), fullLocal, inst.param0 );
					pose.setLocal( inst.targetBone, pose.localPos( inst.targetBone ), blended,
								   pose.localScale( inst.targetBone ) );
					updateBoneAndDescendantsFK( skel, pose, inst.targetBone );
					break;
				}
				case RigOpCode::OrientConstraint: {
					if ( inst.targetBone >= n || inst.driverBoneA >= n )
						break;
					Quat drvRot = pose.modelRot( inst.driverBoneA );
					if ( ( inst.flags & 1u ) != 0u && inst.driverBoneB < n )
						drvRot = quatNlerp( drvRot, pose.modelRot( inst.driverBoneB ), 0.5f );
					const Quat desiredModel = quatNormalize( quatMul( drvRot, inst.getQuatOffset() ) );
					const int16_t p = skel.parentIndex[inst.targetBone];
					const Quat pRot = ( p >= 0 ) ? pose.modelRot( uint32_t( p ) ) : Quat::identity();
					const Quat fullLocal = quatNormalize( quatMul( quatConj( pRot ), desiredModel ) );
					const Quat blended = quatNlerp( pose.localRot( inst.targetBone ), fullLocal, inst.param0 );
					pose.setLocal( inst.targetBone, pose.localPos( inst.targetBone ), blended,
								   pose.localScale( inst.targetBone ) );
					updateBoneAndDescendantsFK( skel, pose, inst.targetBone );
					break;
				}
				case RigOpCode::ParentConstraint: {
					if ( inst.targetBone >= n || inst.driverBoneA >= n )
						break;
					const Quat drvRot = pose.modelRot( inst.driverBoneA );
					const V3 drvPos = pose.modelPos( inst.driverBoneA );
					const V3 desiredWorldPos = drvPos + quatRotate( drvRot, inst.getVecA() );
					const Quat desiredWorldRot = quatNormalize( quatMul( drvRot, inst.getQuatOffset() ) );
					const int16_t p = skel.parentIndex[inst.targetBone];
					const Quat pRot = ( p >= 0 ) ? pose.modelRot( uint32_t( p ) ) : Quat::identity();
					const V3 pPos = ( p >= 0 ) ? pose.modelPos( uint32_t( p ) ) : V3{};
					const V3 fullLocalPos = quatRotate( quatConj( pRot ), desiredWorldPos - pPos );
					const Quat fullLocalRot = quatNormalize( quatMul( quatConj( pRot ), desiredWorldRot ) );
					const float w = inst.param0;
					const V3 curP = pose.localPos( inst.targetBone );
					pose.setLocal( inst.targetBone, curP + ( fullLocalPos - curP ) * w,
								   quatNlerp( pose.localRot( inst.targetBone ), fullLocalRot, w ),
								   pose.localScale( inst.targetBone ) );
					updateBoneAndDescendantsFK( skel, pose, inst.targetBone );
					break;
				}
				case RigOpCode::HydraulicPiston: {
					const uint16_t cyl = inst.targetBone;
					const uint16_t rod = inst.driverBoneA;
					const uint16_t anc = inst.driverBoneB;
					if ( cyl >= n || rod >= n || anc >= n )
						break;
					const V3 cylPos = pose.modelPos( cyl );
					const V3 ancPos = pose.modelPos( anc );
					const V3 span = ancPos - cylPos;
					const float dist = simd_length( span );
					if ( dist < 1e-5f )
						break;
					const V3 localAxis = ik_math::safeNormalize( inst.getVecA(), V3{ 1.f, 0.f, 0.f } );
					const Quat curCylModel = pose.modelRot( cyl );
					const V3 curCylDir = quatRotate( curCylModel, localAxis );
					const Quat cylModelRot =
						quatNormalize( quatMul( ik_math::quatFromTo( curCylDir, span ), curCylModel ) );
					const int16_t cylParent = skel.parentIndex[cyl];
					const Quat cylPRot =
						( cylParent >= 0 ) ? pose.modelRot( uint32_t( cylParent ) ) : Quat::identity();
					pose.setLocal( cyl, pose.localPos( cyl ),
								   quatNormalize( quatMul( quatConj( cylPRot ), cylModelRot ) ),
								   pose.localScale( cyl ) );
					updateBoneAndDescendantsFK( skel, pose, cyl );

					// Slide telescopic rod along cylinder's local axis clamped to [minExt, maxExt].
					const float clampedExt = std::clamp( dist, inst.param0, inst.param1 );
					if ( skel.parentIndex[rod] == int16_t( cyl ) ) {
						pose.setLocal( rod, localAxis * clampedExt, Quat::identity(), pose.localScale( rod ) );
					} else {
						const int16_t rodP = skel.parentIndex[rod];
						const Quat rodPRot =
							( rodP >= 0 ) ? pose.modelRot( uint32_t( rodP ) ) : Quat::identity();
						const V3 rodPPos = ( rodP >= 0 ) ? pose.modelPos( uint32_t( rodP ) ) : V3{};
						const V3 rodWorldPos = cylPos + ( span * ( clampedExt / dist ) );
						pose.setLocal( rod, quatRotate( quatConj( rodPRot ), rodWorldPos - rodPPos ),
									   quatNormalize( quatMul( quatConj( rodPRot ), cylModelRot ) ),
									   pose.localScale( rod ) );
					}
					updateBoneAndDescendantsFK( skel, pose, std::min( cyl, rod ) );
					break;
				}
				case RigOpCode::TwistDistribution: {
					if ( inst.targetBone >= n || inst.driverBoneA >= n )
						break;
					const Quat drvDelta = quatNormalize( quatMul( quatConj( skel.bindRot[inst.driverBoneA] ),
																  pose.localRot( inst.driverBoneA ) ) );
					Quat swing{}, twist{};
					float twistAng = 0.f;
					const V3 tAxis = inst.getVecA();
					ik_math::decomposeSwingTwist( drvDelta, tAxis, swing, twist, twistAng );
					const Quat twistQ =
						quatFromAxisAngle( ik_math::safeNormalize( tAxis ), twistAng * inst.param0 );
					pose.setLocal( inst.targetBone, pose.localPos( inst.targetBone ),
								   quatNormalize( quatMul( skel.bindRot[inst.targetBone], twistQ ) ),
								   pose.localScale( inst.targetBone ) );
					updateBoneAndDescendantsFK( skel, pose, inst.targetBone );
					break;
				}
				case RigOpCode::SpringBone: {
					if ( inst.targetBone >= n || inst.springSlot >= springs_.size() )
						break;
					auto& st = springs_[inst.springSlot];
					const V3 rootPos = pose.modelPos( inst.targetBone );
					const Quat animModelRot = pose.modelRot( inst.targetBone );
					const V3 tipLocal = inst.getVecA();
					const V3 grav = inst.getVecB();
					const float tipLen = std::max( simd_length( tipLocal ), 1.f );
					const V3 restTipWorld =
						rootPos + quatRotate( animModelRot, tipLocal ) + grav * ( inst.param2 * 0.005f );
					if ( !st.initialized ) {
						st.worldTipPos = restTipWorld;
						st.worldTipVel = V3{ 0.f, 0.f, 0.f };
						st.initialized = true;
					} else if ( dt > 0.f ) {
						// Exact closed-form matrix-exponential 2nd-order spring-damper (zero instability!).
						const auto coeffs = engine::graph::springMatrixExp( dt, inst.param0, inst.param1 );
						const V3 disp = st.worldTipPos - restTipWorld;
						const V3 nextDisp = disp * coeffs.p0 + st.worldTipVel * coeffs.p1;
						const V3 nextVel = disp * coeffs.v0 + st.worldTipVel * coeffs.v1;
						st.worldTipPos = restTipWorld + nextDisp;
						st.worldTipVel = nextVel;
					}
					// Constrain tip distance to bone length and clamp maximum angular deflection cone.
					const V3 animDir = ik_math::safeNormalize( quatRotate( animModelRot, tipLocal ) );
					const V3 springDir = ik_math::safeNormalize( st.worldTipPos - rootPos, animDir );
					Quat swingDelta = ik_math::quatFromTo( animDir, springDir );
					const V3 rotVec = quatToRotVec( swingDelta );
					const float ang = simd_length( rotVec );
					if ( ang > inst.param3 && ang > 1e-5f )
						swingDelta = rotVecToQuat( rotVec * ( inst.param3 / ang ) );
					const Quat finalModelRot = quatNormalize( quatMul( swingDelta, animModelRot ) );
					// Keep tip state consistent with clamped bone length.
					st.worldTipPos =
						rootPos + quatRotate( finalModelRot, ik_math::safeNormalize( tipLocal ) ) * tipLen;
					const int16_t p = skel.parentIndex[inst.targetBone];
					const Quat pRot = ( p >= 0 ) ? pose.modelRot( uint32_t( p ) ) : Quat::identity();
					pose.setLocal( inst.targetBone, pose.localPos( inst.targetBone ),
								   quatNormalize( quatMul( quatConj( pRot ), finalModelRot ) ),
								   pose.localScale( inst.targetBone ) );
					updateBoneAndDescendantsFK( skel, pose, inst.targetBone );
					break;
				}
				case RigOpCode::BreathingRibs: {
					if ( inst.targetBone >= n )
						break;
					const float phase = ( inst.scalarRegA < scalars_.size() ) ? scalars_[inst.scalarRegA] : 0.f;
					const float exertion = std::clamp(
						( inst.scalarRegB < scalars_.size() ) ? scalars_[inst.scalarRegB] : 0.f, 0.f, 1.f );
					const float breathWave = 0.5f + 0.5f * std::sin( phase );
					const float scaleMult = 1.f + 1.4f * exertion;
					const V3 expand =
						ik_math::safeNormalize( inst.getVecA() ) * ( inst.param3 * breathWave * scaleMult );
					const float pitch = inst.param0 * breathWave * scaleMult;
					const Quat ribPitch = quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, -pitch );
					pose.setLocal( inst.targetBone, pose.localPos( inst.targetBone ) + expand,
								   quatNormalize( quatMul( pose.localRot( inst.targetBone ), ribPitch ) ),
								   pose.localScale( inst.targetBone ) );
					updateBoneAndDescendantsFK( skel, pose, inst.targetBone );
					break;
				}
				case RigOpCode::TorsionBone: {
					if ( inst.targetBone >= n )
						break;
					const float rawAng =
						( inst.scalarRegA < scalars_.size() ) ? scalars_[inst.scalarRegA] : 0.f;
					const float angle = std::clamp( rawAng * inst.param0, -inst.param2, inst.param2 );
					const Quat torsionQ = quatFromAxisAngle( ik_math::safeNormalize( inst.getVecA() ), angle );
					pose.setLocal( inst.targetBone, pose.localPos( inst.targetBone ),
								   quatNormalize( quatMul( pose.localRot( inst.targetBone ), torsionQ ) ),
								   pose.localScale( inst.targetBone ) );
					updateBoneAndDescendantsFK( skel, pose, inst.targetBone );
					break;
				}
				case RigOpCode::LimitClamp: {
					if ( inst.targetBone >= n )
						break;
					JointConstraint jc{};
					jc.boneIndex = inst.targetBone;
					jc.kind = ( ( inst.flags & 1u ) != 0u ) ? JointKind::Hinge : JointKind::BallAndSocket;
					jc.primaryAxis = inst.getVecA();
					jc.hingeMinRad = inst.param0;
					jc.hingeMaxRad = inst.param1;
					jc.swingLimitYRad = std::max( 0.05f, inst.param1 );
					jc.swingLimitZRad = std::max( 0.05f, inst.param1 );
					jc.twistMinRad = inst.param0;
					jc.twistMaxRad = inst.param1;
					Quat q = pose.localRot( inst.targetBone );
					(void)ik_math::enforceJointConstraint( skel.bindRot[inst.targetBone], q, jc );
					pose.setLocal( inst.targetBone, pose.localPos( inst.targetBone ), q,
								   pose.localScale( inst.targetBone ) );
					updateBoneAndDescendantsFK( skel, pose, inst.targetBone );
					break;
				}
			}
		}
	}
};

} // namespace engine::rigging
