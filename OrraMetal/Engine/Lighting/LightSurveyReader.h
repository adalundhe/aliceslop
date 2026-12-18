#pragma once
#ifndef ORRA_ENGINE_LIGHTING_LIGHT_SURVEY_READER_H_INCLUDED
#define ORRA_ENGINE_LIGHTING_LIGHT_SURVEY_READER_H_INCLUDED

// Pure C++20 binary <16f>/<I> ABI structs, enums, error model, emitter/probe
// descriptors, completeness receipt, and mirrored schema config for OrraMetal's
// Receipted Scene Light Survey Reader.
//
// Zero Objective-C, Metal, or project-specific dependencies. Compiles cleanly
// under both pure C++20 (-x c++) and Objective-C++ (-x objective-c++) with
// -std=c++20 -Wall -Wextra -Werror.

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace engine::lighting {

// ============================================================================
// Immutable Binary Survey ABI Constants (<16f> vertex / <I> index)
// ============================================================================

inline constexpr uint32_t kLightSurveyConfigSchemaVersion = 1u;
inline constexpr size_t kSurveyVertexFloatCount = 16u;
inline constexpr size_t kSurveyVertexBytes = kSurveyVertexFloatCount * sizeof( float ); // 64 bytes
inline constexpr size_t kSurveyIndexBytes = sizeof( uint32_t );						  // 4 bytes

// Exact little-endian <16f> binary vertex layout (64 bytes, trivially copyable).
struct SurveyVertex16f {
	float px = 0.0f;			   // [0]  local X (cm, relative to parcel.relativeCm)
	float py = 0.0f;			   // [1]  local Y (cm)
	float pz = 0.0f;			   // [2]  local Z (cm)
	float materialTag = 0.0f;	   // [3]  surface material tag ID (float-encoded integer)
	float nx = 0.0f;			   // [4]  vertex normal X
	float ny = 0.0f;			   // [5]  vertex normal Y
	float nz = 1.0f;			   // [6]  vertex normal Z
	float roughness = 0.5f;		   // [7]  linear surface roughness
	float tintR = 1.0f;			   // [8]  source albedo / emissive tint R
	float tintG = 1.0f;			   // [9]  source albedo / emissive tint G
	float tintB = 1.0f;			   // [10] source albedo / emissive tint B
	float emissiveStrength = 0.0f; // [11] emissive strength (>= 0)
	float u = 0.0f;				   // [12] surface texture U
	float v = 0.0f;				   // [13] surface texture V
	float aux = 0.0f;			   // [14] auxiliary scalar attribute
	float uvFlags = 0.0f;		   // [15] UV tiling / shading flags
};
static_assert( sizeof( SurveyVertex16f ) == kSurveyVertexBytes, "SurveyVertex16f must be exact 64-byte <16f>" );
static_assert( std::is_trivially_copyable_v<SurveyVertex16f> );

using SurveyIndex = uint32_t;
static_assert( sizeof( SurveyIndex ) == kSurveyIndexBytes );

// ============================================================================
// Status Codes, Error Model & Result Type
// ============================================================================

enum class SurveyStatus : uint8_t {
	Ok = 0u,
	InvalidArgument,
	IoError,
	ParseError,
	UnsupportedVersion,
	ReceiptMismatch,
	FrameReceiptMismatch,
	MeshDigestMismatch,
	ParcelLayoutInvalid,
	MeshTruncatedOrTrailing,
	IndexOutOfBounds,
	NonFiniteData,
	BoundsViolation,
	MixedTriangleMaterial,
	CollapsedCameraAxis,
	CameraShearViolation,
	ProjectionCalibrationFailed,
};

[[nodiscard]] constexpr std::string_view surveyStatusName( SurveyStatus status ) noexcept {
	switch ( status ) {
		case SurveyStatus::Ok:
			return "Ok";
		case SurveyStatus::InvalidArgument:
			return "InvalidArgument";
		case SurveyStatus::IoError:
			return "IoError";
		case SurveyStatus::ParseError:
			return "ParseError";
		case SurveyStatus::UnsupportedVersion:
			return "UnsupportedVersion";
		case SurveyStatus::ReceiptMismatch:
			return "ReceiptMismatch";
		case SurveyStatus::FrameReceiptMismatch:
			return "FrameReceiptMismatch";
		case SurveyStatus::MeshDigestMismatch:
			return "MeshDigestMismatch";
		case SurveyStatus::ParcelLayoutInvalid:
			return "ParcelLayoutInvalid";
		case SurveyStatus::MeshTruncatedOrTrailing:
			return "MeshTruncatedOrTrailing";
		case SurveyStatus::IndexOutOfBounds:
			return "IndexOutOfBounds";
		case SurveyStatus::NonFiniteData:
			return "NonFiniteData";
		case SurveyStatus::BoundsViolation:
			return "BoundsViolation";
		case SurveyStatus::MixedTriangleMaterial:
			return "MixedTriangleMaterial";
		case SurveyStatus::CollapsedCameraAxis:
			return "CollapsedCameraAxis";
		case SurveyStatus::CameraShearViolation:
			return "CameraShearViolation";
		case SurveyStatus::ProjectionCalibrationFailed:
			return "ProjectionCalibrationFailed";
	}
	return "Unknown";
}

struct SurveyError {
	SurveyStatus status = SurveyStatus::Ok;
	std::string context{};
	std::string message{};

	[[nodiscard]] std::string format() const {
		std::ostringstream oss;
		oss << '[' << surveyStatusName( status ) << ']';
		if ( !context.empty() )
			oss << ' ' << context << ':';
		if ( !message.empty() )
			oss << ' ' << message;
		return oss.str();
	}
};

template <class T> using SurveyResult = engine::fx::Result<T, SurveyError>;

template <class T> [[nodiscard]] inline SurveyResult<T> surveyOk( T value ) {
	return SurveyResult<T>::success( std::move( value ) );
}

template <class T> [[nodiscard]] inline SurveyResult<T> surveyErr( SurveyError error ) {
	return SurveyResult<T>::failure( std::move( error ) );
}

template <class T>
[[nodiscard]] inline SurveyResult<T> surveyErr( SurveyStatus status, std::string context, std::string message ) {
	return SurveyResult<T>::failure( SurveyError{ status, std::move( context ), std::move( message ) } );
}

// ============================================================================
// Mirrored Engine Config Schema
//   Engine/Lighting/LightSurveyReader ->
//   Engine/Config/Lighting/light_survey_reader_config.json
// ============================================================================

struct LightSurveyReaderConfig {
	uint32_t schemaVersion = kLightSurveyConfigSchemaVersion;
	bool enabled = true;
	std::string receiptProductPrefix = "OrraEngine";
	bool requireProductPrefixMatch = true;
	uint32_t expectedSurveyVersion = 1u;
	uint32_t maxSpecBytes = 16777216u;
	uint32_t maxMeshBytes = 1073741824u;
	uint32_t maxParcels = 65536u;
	uint32_t maxEmitters = 65536u;
	uint32_t maxProbes = 16384u;
	double maxCameraShearDot = 2e-6;
	double maxProjectionErrorPx = 0.25;
	uint32_t minProjectionWitnessPoints = 20u;
	double minAxisLength = 1e-10;
	double sensorWidthMm = 36.0;
	double minClipW = 2.0;
	double maxWorldCoordCm = 10000000.0;
	double defaultPointEmitterRadiusCm = 14.0;
	bool validateTriangleMaterialUniformity = true;
	bool requireCompanionFrameReceipt = true;

	[[nodiscard]] bool operator==( const LightSurveyReaderConfig& ) const = default;

	[[nodiscard]] static engine::core::ConfigResult<LightSurveyReaderConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		LightSurveyReaderConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( kLightSurveyConfigSchemaVersion );
		cfg.enabled = r.requireBool( "enabled" );
		cfg.receiptProductPrefix = r.requireString( "receipt_product_prefix", false );
		cfg.requireProductPrefixMatch = r.requireBool( "require_product_prefix_match" );
		cfg.expectedSurveyVersion = r.requireUint( "expected_survey_version", 1u, 16u );
		cfg.maxSpecBytes = r.requireUint( "max_spec_bytes", 1024u, 256u * 1024u * 1024u );
		cfg.maxMeshBytes = r.requireUint( "max_mesh_bytes", 1024u, 2147483648u );
		cfg.maxParcels = r.requireUint( "max_parcels", 1u, 1048576u );
		cfg.maxEmitters = r.requireUint( "max_emitters", 1u, 1048576u );
		cfg.maxProbes = r.requireUint( "max_probes", 1u, 1048576u );
		cfg.maxCameraShearDot = r.requireDouble( "max_camera_shear_dot", 1e-12, 1e-1 );
		cfg.maxProjectionErrorPx = r.requireDouble( "max_projection_error_px", 1e-6, 10.0 );
		cfg.minProjectionWitnessPoints = r.requireUint( "min_projection_witness_points", 1u, 10000u );
		cfg.minAxisLength = r.requireDouble( "min_axis_length", 1e-15, 1e-3 );
		cfg.sensorWidthMm = r.requireDouble( "sensor_width_mm", 1.0, 200.0 );
		cfg.minClipW = r.requireDouble( "min_clip_w", 1e-4, 1000.0 );
		cfg.maxWorldCoordCm = r.requireDouble( "max_world_coord_cm", 100.0, 1e12 );
		cfg.defaultPointEmitterRadiusCm = r.requireDouble( "default_point_emitter_radius_cm", 0.01, 10000.0 );
		cfg.validateTriangleMaterialUniformity = r.requireBool( "validate_triangle_material_uniformity" );
		cfg.requireCompanionFrameReceipt = r.requireBool( "require_companion_frame_receipt" );

		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<LightSurveyReaderConfig>( std::move( st ).error() );
		return engine::core::configOk<LightSurveyReaderConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const LightSurveyReaderConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<LightSurveyReaderConfig>( "Lighting/LightSurveyReader" );
	}
};

// ============================================================================
// Survey Geometry, Camera, Emitter, Probe & Completeness Receipt Types
// ============================================================================

enum class SurveyCoordinateTarget : uint8_t {
	Native = 0u,
	RightHandedZUp = 1u, // (x, -y, z)
	RightHandedYUp = 2u, // (x, z, y)
};

enum class SurveyEmitterKind : uint8_t {
	Point = 0u,
	Area = 1u,
	Directional = 2u,
	EmissiveSurface = 3u,
};

[[nodiscard]] constexpr std::string_view surveyEmitterKindName( SurveyEmitterKind kind ) noexcept {
	switch ( kind ) {
		case SurveyEmitterKind::Point:
			return "Point";
		case SurveyEmitterKind::Area:
			return "Area";
		case SurveyEmitterKind::Directional:
			return "Directional";
		case SurveyEmitterKind::EmissiveSurface:
			return "EmissiveSurface";
	}
	return "Unknown";
}

struct SurveyVec3d {
	double x = 0.0;
	double y = 0.0;
	double z = 0.0;

	[[nodiscard]] constexpr double operator[]( size_t idx ) const noexcept {
		return idx == 0u ? x : ( idx == 1u ? y : z );
	}
};
static_assert( std::is_trivially_copyable_v<SurveyVec3d> );

struct SurveyParcelMeta {
	uint32_t parcelIndex = 0u;
	uint32_t lod = 0u;
	SurveyVec3d relativeCm{};
	uint32_t vertexCount = 0u;
	uint32_t indexCount = 0u;
	uint64_t byteOffset = 0u;
	uint32_t firstVertexOffset = 0u;
	uint32_t firstIndexOffset = 0u;
	SurveyVec3d boundsMinCm{};
	SurveyVec3d boundsMaxCm{};
};
static_assert( std::is_trivially_copyable_v<SurveyParcelMeta> );

struct SurveyCamera {
	uint32_t viewportWidth = 0u;
	uint32_t viewportHeight = 0u;
	double cocPx = 0.0;
	double focusDistanceCm = 0.0;
	double exposureGain = 1.0;
	SurveyVec3d eyeCm{};
	double focalPx = 0.0;
	double lensMm = 0.0;
	std::array<double, 2> jitter{};
	std::array<double, 2> sensorShift{};
	SurveyVec3d rightAxis{};
	SurveyVec3d upAxis{};
	SurveyVec3d forwardAxis{};
	std::array<std::array<double, 4>, 4> clipRows{};
};
static_assert( std::is_trivially_copyable_v<SurveyCamera> );

struct SurveyEmitter {
	SurveyEmitterKind kind = SurveyEmitterKind::Point;
	uint32_t id = 0u;
	SurveyVec3d positionCm{};
	SurveyVec3d direction{};
	std::array<double, 3> colorRgb{ 1.0, 1.0, 1.0 };
	double intensity = 0.0;
	double radiantPowerWatts = 0.0;
	double radiusCm = 14.0;
	std::array<double, 2> areaExtentCm{};
	int32_t materialTag = -1;
	uint32_t triangleCount = 0u;
};
static_assert( std::is_trivially_copyable_v<SurveyEmitter> );

struct SurveyProbe {
	uint32_t id = 0u;
	bool synthesizedFromEnvironment = false;
	bool hasExplicitSh = false;
	SurveyVec3d positionCm{};
	double radiusCm = 0.0;
	double daylightFactor = 0.0;
	std::array<double, 3> skyIrradianceRgb{};
	std::array<double, 3> groundBounceRgb{};
	std::array<std::array<double, 3>, 9> shL2Rgb{};
};
static_assert( std::is_trivially_copyable_v<SurveyProbe> );

struct SurveyMaterialCount {
	int32_t materialTag = 0;
	uint64_t triangleCount = 0u;
};
static_assert( std::is_trivially_copyable_v<SurveyMaterialCount> );

struct SurveyCompletenessReceipt {
	uint32_t surveyVersion = 1u;
	std::string receiptNote{};
	std::string specSha256Hex{};
	std::string meshSha256Hex{};
	std::string companionFrameSha256Hex{};
	uint32_t frameIndex = 0u;
	bool companionFrameVerified = false;
	uint32_t parcelCount = 0u;
	uint64_t totalVertices = 0u;
	uint64_t totalIndices = 0u;
	uint64_t totalTriangles = 0u;
	uint32_t emitterCount = 0u;
	uint32_t probeCount = 0u;
	SurveyVec3d worldBoundsMinCm{};
	SurveyVec3d worldBoundsMaxCm{};
};

struct ProjectionCalibrationResult {
	uint32_t witnessCount = 0u;
	double peakErrorPx = 0.0;
	bool passed = false;
};
static_assert( std::is_trivially_copyable_v<ProjectionCalibrationResult> );

struct LoadedLightSurvey {
	SurveyCompletenessReceipt receipt{};
	SurveyCamera camera{};
	SurveyVec3d originCm{};
	std::vector<SurveyParcelMeta> parcels{};
	std::vector<SurveyVertex16f> vertices{};
	std::vector<SurveyIndex> indices{};
	std::vector<SurveyEmitter> emitters{};
	std::vector<SurveyProbe> probes{};
	std::vector<SurveyMaterialCount> materialTriangleCounts{};
};

// Descriptor for writing / round-tripping a receipted binary light survey package.
struct SurveyWriteParcel {
	uint32_t lod = 0u;
	SurveyVec3d relativeCm{};
	std::vector<SurveyVertex16f> vertices{};
	std::vector<SurveyIndex> indices{};
};

struct SurveyWritePackage {
	std::string receiptNote{};
	uint32_t frameIndex = 0u;
	uint32_t viewportWidth = 1920u;
	uint32_t viewportHeight = 1080u;
	double cocPx = 0.0;
	double focusDistanceCm = 300.0;
	double exposureGain = 1.0;
	SurveyVec3d originCm{};
	SurveyVec3d eyeCm{};
	double focalPx = 1500.0;
	std::array<std::array<double, 4>, 4> clipRows{};
	double daylightFactor = 0.0;
	std::array<double, 3> directRgb{};
	SurveyVec3d directDirection{ 0.0, 0.0, -1.0 };
	double gasPower = 0.0;
	std::array<double, 3> gasRgb{ 1.0, 0.85, 0.65 };
	std::vector<std::array<double, 4>> pointLamps{}; // [x, y, z, intensity]
	std::array<double, 4> windowSource{};			 // [x, y, z, intensity]
	std::array<double, 4> windowTint{};				 // [r, g, b, halfWidthCm]
	std::vector<SurveyProbe> explicitProbes{};
	std::vector<SurveyWriteParcel> parcels{};
};

} // namespace engine::lighting

#endif // ORRA_ENGINE_LIGHTING_LIGHT_SURVEY_READER_H_INCLUDED
