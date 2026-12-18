// ============================================================================
// Comprehensive C++20 + Live Apple Silicon Metal 3.1 GPU Verification Suite:
//   - Suite 0: Mirrored Config Registry Validation & Strict Negative Controls
//              + Strict Metal 3.1 (-fmetal-math-mode=safe -Werror) Compilation
//   - Suite 1: CaptureProofVerifier (SHA-256 Build/Shot/Take/Asset/PNG Proof,
//              MP4 3GPP FullBox, Swapped-Frame & Truncated-Track Rejection,
//              Byte-Identity & Single-Switch A/B Validation)
//   - Suite 2: ReplayDeterminismAuditor (Monotonic PTS/DTS, 60/24 fps Cadence,
//              Stereo 48 kHz A/V Sync, ORTP v4 Tape & Forged-Origin Rejection)
//   - Suite 3: VisualRegressionMetrics (Rec.709/ACEScg Luma, PSNR, SSIM,
//              P99/Max, Signed Side-Diff, Spatial Outliers, Motion-Compensated
//              2nd-Diff Temporal Flicker + RMS Edge Energy, JSON/MD Scorecard)
//   - Suite 4: LightSurveyReader (Receipted Binary <16f>/<I> Round-Trip,
//              Camera Projection Witness, Emitter/Probe Extraction, and
//              Tamper / NaN / Bounds / OOB / Shear Negative Controls)
//   - Suite 5: ProceduralSurfaceBakes (All 5 Bakes: Micro-Pore Cellular Grain,
//              Anisotropic Linear Striae, Woven Textile Micro-Weave x4 Patterns,
//              Blue-Noise Scatter/Curl-Flow, Planckian Blackbody Thermal LUT
//              800 K..20,000 K -> CPU <-> Live Metal 3.1 GPU Parity & Timing)
// ============================================================================

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Diagnostics/CaptureProofAndVisualRegression.hpp"
#include "Engine/Lighting/LightSurveyReader.hpp"
#include "Engine/Procedural/ProceduralSurfaceBakes.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unistd.h>
#include <vector>

namespace {

using namespace engine::core;
using namespace engine::diagnostics;
using namespace engine::lighting;
using namespace engine::procedural;

void need( bool ok, const std::string& msg, NSError* err = nil ) {
	if ( !ok ) {
		std::string full = msg;
		if ( err != nil && err.localizedDescription != nil ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

std::filesystem::path resolveRepoPath( const std::string& relFromRepo ) {
	const std::filesystem::path p1( relFromRepo );
	if ( std::filesystem::exists( p1 ) )
		return p1;
	if ( relFromRepo.rfind( "OrraMetal/", 0 ) == 0 ) {
		const std::filesystem::path p2( relFromRepo.substr( 10u ) );
		if ( std::filesystem::exists( p2 ) )
			return p2;
	}
	throw std::runtime_error( "Unable to locate repository file: " + relFromRepo );
}

std::string readTextFile( const std::filesystem::path& path ) {
	std::ifstream file( path );
	need( bool( file ), "Unable to open text file: " + path.string() );
	return std::string{ std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() };
}

void writeBytesFile( const std::filesystem::path& path, std::span<const uint8_t> bytes ) {
	if ( path.has_parent_path() )
		std::filesystem::create_directories( path.parent_path() );
	std::ofstream ofs( path, std::ios::binary | std::ios::trunc );
	need( bool( ofs ), "Unable to open file for writing: " + path.string() );
	if ( !bytes.empty() )
		ofs.write( reinterpret_cast<const char*>( bytes.data() ), static_cast<std::streamsize>( bytes.size() ) );
	need( ofs.good(), "Failed writing bytes to: " + path.string() );
}

void writeTextFile( const std::filesystem::path& path, std::string_view text ) {
	writeBytesFile(
		path, std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( text.data() ), text.size() ) );
}

std::string stripPragmaOnce( std::string s ) {
	const std::string tag = "#pragma once";
	size_t pos = s.find( tag );
	while ( pos != std::string::npos ) {
		const size_t eol = s.find( '\n', pos );
		s.erase( pos, ( eol == std::string::npos ) ? ( s.size() - pos ) : ( eol - pos + 1u ) );
		pos = s.find( tag );
	}
	return s;
}

std::string expandEngineMetalIncludes( const std::string& src, std::vector<std::string>& included ) {
	std::string out;
	out.reserve( src.size() + 8192u );
	size_t pos = 0u;
	while ( pos < src.size() ) {
		const size_t eol = src.find( '\n', pos );
		const std::string line =
			( eol == std::string::npos ) ? src.substr( pos ) : src.substr( pos, eol - pos );
		const size_t incPos = line.find( "#include \"Engine/" );
		if ( incPos != std::string::npos ) {
			const size_t q0 = line.find( '"', incPos );
			const size_t q1 = ( q0 != std::string::npos ) ? line.find( '"', q0 + 1u ) : std::string::npos;
			if ( q0 != std::string::npos && q1 != std::string::npos ) {
				const std::string rel = line.substr( q0 + 1u, q1 - q0 - 1u );
				const std::string fullRel = "OrraMetal/" + rel;
				if ( std::find( included.begin(), included.end(), fullRel ) == included.end() ) {
					included.push_back( fullRel );
					out += expandEngineMetalIncludes( stripPragmaOnce( readTextFile( resolveRepoPath( fullRel ) ) ),
													  included );
					out += '\n';
				}
				if ( eol == std::string::npos )
					break;
				pos = eol + 1u;
				continue;
			}
		}
		out += line;
		if ( eol != std::string::npos )
			out += '\n';
		if ( eol == std::string::npos )
			break;
		pos = eol + 1u;
	}
	return out;
}

id<MTLLibrary> compileMetal31Strict( id<MTLDevice> device, const std::string& metalRelPath, const char* label ) {
	std::vector<std::string> included;
	const std::string raw = readTextFile( resolveRepoPath( metalRelPath ) );
	const std::string expanded = expandEngineMetalIncludes( raw, included );
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
	opts.mathMode = MTLMathModeSafe;
	NSError* err = nil;
	id<MTLLibrary> lib = [device newLibraryWithSource:[NSString stringWithUTF8String:expanded.c_str()]
											  options:opts
												error:&err];
	need( lib != nil, std::string( "Metal 3.1 shader compile failed for " ) + label, err );
	need( err == nil, std::string( "Metal 3.1 shader emitted compiler warning (-Werror) for " ) + label, err );
	return lib;
}

struct ScopedTempDir {
	std::filesystem::path root{};

	explicit ScopedTempDir( const std::string& tag ) {
		root = std::filesystem::temp_directory_path() /
			   ( "orra_phase3a_" + tag + "_" + std::to_string( ::getpid() ) );
		std::error_code ec;
		std::filesystem::remove_all( root, ec );
		std::filesystem::create_directories( root );
	}
	~ScopedTempDir() {
		std::error_code ec;
		std::filesystem::remove_all( root, ec );
	}
};

std::vector<uint8_t> makeSyntheticRgba8( uint32_t w, uint32_t h, uint8_t seedOffset ) {
	std::vector<uint8_t> px( static_cast<size_t>( w ) * h * 4u, 255u );
	for ( uint32_t y = 0u; y < h; ++y ) {
		for ( uint32_t x = 0u; x < w; ++x ) {
			const size_t i = ( static_cast<size_t>( y ) * w + x ) * 4u;
			px[i + 0u] = static_cast<uint8_t>( ( x * 5u + y * 3u + seedOffset ) & 0xFFu );
			px[i + 1u] = static_cast<uint8_t>( ( x * 2u + y * 7u + seedOffset * 3u ) & 0xFFu );
			px[i + 2u] = static_cast<uint8_t>( ( ( x ^ y ) * 4u + seedOffset * 5u ) & 0xFFu );
			px[i + 3u] = 255u;
		}
	}
	return px;
}

// ============================================================================
// Suite 0: Mirrored Config Registry & Strict Metal 3.1 Shader Compilation
// ============================================================================

void runSuite0ConfigsAndMetalCompile( id<MTLDevice> device, CaptureProofAndVisualRegressionConfig& outDiagCfg,
									  LightSurveyReaderConfig& outSurveyCfg,
									  ProceduralSurfaceBakesConfig& outProcCfg, id<MTLLibrary>& outMetalLib ) {
	ConfigRegistry reg;

	auto diagRes = CaptureProofAndVisualRegressionConfig::loadDefaultConfig( reg );
	need( bool( diagRes ), "Failed loading capture_proof_and_visual_regression_config.json: " +
							   ( diagRes ? std::string{} : diagRes.error().format() ) );
	outDiagCfg = *diagRes.value();
	need( outDiagCfg.enabled && outDiagCfg.schemaVersion == 1u && outDiagCfg.expectedVideoFps == 60u &&
			  outDiagCfg.referenceFilmFps == 24u,
		  "Unexpected defaults in capture_proof_and_visual_regression_config.json" );

	auto surveyRes = LightSurveyReaderConfig::loadDefaultConfig( reg );
	need( bool( surveyRes ), "Failed loading light_survey_reader_config.json: " +
								 ( surveyRes ? std::string{} : surveyRes.error().format() ) );
	outSurveyCfg = *surveyRes.value();
	need( outSurveyCfg.enabled && outSurveyCfg.schemaVersion == 1u &&
			  std::abs( outSurveyCfg.maxCameraShearDot - 2e-6 ) < 1e-12,
		  "Unexpected defaults in light_survey_reader_config.json" );

	auto procRes = ProceduralSurfaceBakesConfig::loadDefaultConfig( reg );
	need( bool( procRes ), "Failed loading procedural_surface_bakes_config.json: " +
							   ( procRes ? std::string{} : procRes.error().format() ) );
	outProcCfg = *procRes.value();
	need( outProcCfg.enabled && outProcCfg.schemaVersion == 1u && outProcCfg.thermalMinKelvin == 800.0f &&
			  outProcCfg.thermalMaxKelvin == 20000.0f,
		  "Unexpected defaults in procedural_surface_bakes_config.json" );

	// Negative control 1: unknown key rejected loudly by finishStrict()
	auto badUnknown = reg.loadFromMemory<LightSurveyReaderConfig>(
		"Test/BadSurveyUnknown",
		R"({"schema_version":1,"enabled":true,"receipt_product_prefix":"OrraEngine",
		"require_product_prefix_match":true,"expected_survey_version":1,"max_spec_bytes":16777216,
		"max_mesh_bytes":1073741824,"max_parcels":65536,"max_emitters":65536,"max_probes":16384,
		"max_camera_shear_dot":0.000002,"max_projection_error_px":0.25,"min_projection_witness_points":20,
		"min_axis_length":1e-10,"sensor_width_mm":36.0,"min_clip_w":2.0,"max_world_coord_cm":10000000.0,
		"default_point_emitter_radius_cm":14.0,"validate_triangle_material_uniformity":true,
		"require_companion_frame_receipt":true,"unknown_typo_field":123})" );
	need( !badUnknown && badUnknown.error().code == ConfigErrorCode::UnknownKey,
		  "Expected UnknownKey rejection for misspelled LightSurveyReaderConfig field" );

	// Negative control 2: invalid schema_version rejected loudly
	auto badSchema = reg.loadFromMemory<LightSurveyReaderConfig>(
		"Test/BadSurveySchema",
		R"({"schema_version":2,"enabled":true,"receipt_product_prefix":"OrraEngine",
		"require_product_prefix_match":true,"expected_survey_version":1,"max_spec_bytes":16777216,
		"max_mesh_bytes":1073741824,"max_parcels":65536,"max_emitters":65536,"max_probes":16384,
		"max_camera_shear_dot":0.000002,"max_projection_error_px":0.25,"min_projection_witness_points":20,
		"min_axis_length":1e-10,"sensor_width_mm":36.0,"min_clip_w":2.0,"max_world_coord_cm":10000000.0,
		"default_point_emitter_radius_cm":14.0,"validate_triangle_material_uniformity":true,
		"require_companion_frame_receipt":true})" );
	need( !badSchema && badSchema.error().code == ConfigErrorCode::SchemaVersionMismatch,
		  "Expected SchemaVersionMismatch for schema_version=2" );

	// Negative control 3: inverted thermal bounds rejected loudly
	auto badThermal = reg.loadFromMemory<ProceduralSurfaceBakesConfig>(
		"Test/BadProcThermal",
		R"({"schema_version":1,"enabled":true,"default_texture_size":128,"max_texture_size":4096,
		"default_seed":42,"gpu_threadgroup_width":16,"gpu_threadgroup_height":16,
		"max_cpu_gpu_parity_abs_error":0.001,"max_wrap_seam_error":0.25,"micro_pore_span_mm":180.0,
		"micro_pore_density":0.35,"micro_pore_radius_norm":0.32,"micro_pore_cluster_density":0.22,
		"striae_frequency":28.0,"striae_orientation_rad":0.15,"striae_warp_amplitude":0.35,
		"striae_residual_scale":0.22,"striae_amplitude":0.65,"weave_default_pattern":"twill",
		"weave_ends_per_cm":32.0,"weave_picks_per_cm":24.0,"weave_span_cm":2.0,"weave_yarn_width_ratio":0.78,
		"weave_crimp_amplitude":0.42,"weave_twist_angle_rad":0.24,"weave_slope_rms":0.114,
		"weave_charlie_roughness":0.32,"blue_noise_flow_octaves":4,"blue_noise_base_frequency":6,
		"blue_noise_flow_amplitude":1.0,"thermal_lut_size":256,"thermal_min_kelvin":4500.0,
		"thermal_max_kelvin":3000.0,"thermal_spectral_step_nm":2.0,"thermal_log_spacing":true})" );
	need( !badThermal && badThermal.error().code == ConfigErrorCode::RangeViolation,
		  "Expected RangeViolation when thermal_min_kelvin >= thermal_max_kelvin" );

	// Strict Metal 3.1 safe-math -Werror compilation
	outMetalLib = compileMetal31Strict( device, "OrraMetal/Engine/Procedural/ProceduralSurfaceBakes.metal",
										"ProceduralSurfaceBakes.metal" );
	std::printf( "[Suite 0] PASS: 3 mirrored configs + negative controls + strict Metal 3.1 compile\n" );
}

// ============================================================================
// Suite 1: Capture Proof Verifier (SHA-256 Manifest, MP4 Box, PNG, Swap Reject)
// ============================================================================

void runSuite1CaptureProof( const CaptureProofAndVisualRegressionConfig& cfg ) {
	ScopedTempDir tmp( "capture_proof" );
	const CaptureProofVerifier verifier( cfg );

	const std::filesystem::path receiptsRoot = tmp.root / "Receipts";
	const std::filesystem::path captureDir = tmp.root / "ShotA";
	const std::filesystem::path captureCopyDir = tmp.root / "ShotB";
	const std::filesystem::path binPath = tmp.root / "Products" / "EngineBin";
	const std::filesystem::path shaderPath = tmp.root / "Products" / "Shaders.metallib";
	const std::filesystem::path assetPath = tmp.root / "Assets" / "SurfaceTile.bin";
	const std::filesystem::path swapPngPath = tmp.root / "swap_valid.png";

	const std::string binPayload = "ORRA_ENGINE_BINARY_PAYLOAD_V1";
	const std::string shaderPayload = "ORRA_METAL31_SHADER_LIB_V1";
	const std::string assetPayload = "ORRA_SURFACE_ASSET_BYTES_V1";
	writeTextFile( binPath, binPayload );
	writeTextFile( shaderPath, shaderPayload );
	writeTextFile( assetPath, assetPayload );

	const std::string binSha = verifier.sha256File( binPath, 1u << 20u ).value().toHex();
	const std::string shaderSha = verifier.sha256File( shaderPath, 1u << 20u ).value().toHex();
	const std::string assetSha = verifier.sha256File( assetPath, 1u << 20u ).value().toHex();
	const std::string compileSha =
		CaptureProofVerifier::sha256Bytes(
			std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( "clang20+metal31" ), 15u ) )
			.toHex();

	// Write Build record
	const std::string buildJson = "{\"version\":2,\"compile_sha256\":\"" + compileSha +
								  "\",\"sha256\":{\"EngineBin\":\"" + binSha + "\",\"Shaders.metallib\":\"" +
								  shaderSha + "\"}}";
	const std::string buildId =
		CaptureProofVerifier::sha256Bytes(
			std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( buildJson.data() ), buildJson.size() ) )
			.toHex();
	writeTextFile( receiptsRoot / "Builds" / ( buildId + ".json" ), buildJson );

	// Write Shot record
	const std::string shotJson = "{\"version\":1,\"build\":\"" + buildId +
								 "\",\"gpu\":\"Apple Silicon Test GPU\",\"ray_mode\":\"hardware\","
								 "\"scripted\":true,\"options\":[\"--width\",\"32\",\"--frames\",\"4\"],"
								 "\"assets\":{\"SurfaceTile.bin\":\"" +
								 assetSha + "\"}}";
	const std::string shotId =
		CaptureProofVerifier::sha256Bytes(
			std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( shotJson.data() ), shotJson.size() ) )
			.toHex();
	writeTextFile( receiptsRoot / "Shots" / ( shotId + ".json" ), shotJson );

	const std::string launchPrefix = cfg.receiptProductPrefix + " build " + buildId + " shot " + shotId;
	const std::string stampsSha =
		CaptureProofVerifier::sha256Bytes(
			std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( "deterministic_stamps" ), 20u ) )
			.toHex();

	// Write Take record
	const uint32_t kW = 32u;
	const uint32_t kH = 18u;
	const uint32_t kFrames = 4u;
	const std::string takeJson = "{\"version\":2,\"launch\":\"" + launchPrefix +
								 "\",\"width\":32,\"height\":18,\"pictures\":4,\"start_tick\":0,"
								 "\"input_ticks\":8,\"stamps\":\"" +
								 stampsSha +
								 "\",\"render\":{\"samples\":4,\"compensation\":1.0,\"view\":\"beauty\","
								 "\"unculled\":false}}";
	const std::string takeId =
		CaptureProofVerifier::sha256Bytes(
			std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( takeJson.data() ), takeJson.size() ) )
			.toHex();
	writeTextFile( receiptsRoot / "Takes" / ( takeId + ".json" ), takeJson );

	const std::string receiptNote = launchPrefix + " take " + takeId;

	// Encode 4 valid PNGs + 1 distinct valid swap-control PNG
	std::ostringstream framesArr;
	framesArr << '[';
	std::vector<std::string> frameNames;
	for ( uint32_t i = 0u; i < kFrames; ++i ) {
		const auto rgba = makeSyntheticRgba8( kW, kH, static_cast<uint8_t>( i * 19u + 7u ) );
		const auto png = CaptureProofVerifier::encodeStoredRgba8Png( kW, kH, rgba );
		const std::string fname = "000" + std::to_string( i ) + ".png";
		frameNames.push_back( fname );
		writeBytesFile( captureDir / fname, png );
		writeBytesFile( captureCopyDir / fname, png );
		const std::string fSha = CaptureProofVerifier::sha256Bytes( png ).toHex();
		if ( i > 0u )
			framesArr << ',';
		framesArr << '[' << i << ",\"" << fname << "\",\"" << fSha << "\"]";
	}
	framesArr << ']';

	const auto swapRgba = makeSyntheticRgba8( kW, kH, 211u );
	const auto swapPng = CaptureProofVerifier::encodeStoredRgba8Png( kW, kH, swapRgba );
	writeBytesFile( swapPngPath, swapPng );

	const std::string manifestJson = "{\"version\":1,\"receipt\":\"" + receiptNote +
									 "\",\"sparse\":false,\"frames\":" + framesArr.str() + "}";
	const std::string manifestPin =
		CaptureProofVerifier::sha256Bytes(
			std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( manifestJson.data() ),
									  manifestJson.size() ) )
			.toHex();
	writeTextFile( captureDir / "frames.json", manifestJson );

	const std::vector<std::pair<std::string, std::filesystem::path>> products = {
		{ "EngineBin", binPath },
		{ "Shaders.metallib", shaderPath },
	};
	const std::vector<std::pair<std::string, std::filesystem::path>> assets = {
		{ "SurfaceTile.bin", assetPath },
	};

	// Positive test: full cryptographic proof + swap-rejection control
	auto okRes = verifier.verifyStillManifest( captureDir, manifestPin, receiptsRoot, products, assets, swapPngPath );
	need( bool( okRes ), "Expected valid still manifest proof to pass: " +
							 ( okRes ? std::string{} : okRes.error().format() ) );
	need( okRes.value().verifiedPngCount == kFrames && okRes.value().verifiedBuildProducts == 2u &&
			  okRes.value().verifiedAssets == 1u && okRes.value().rejectedSwapFrameIndex == std::optional<uint32_t>( 1u ),
		  "VerifiedCaptureSummary counts or rejectedSwapFrameIndex mismatch" );

	// Negative test 1: swap frame 0001.png with another valid same-dimension PNG
	const auto origFrame1Path = captureDir / "0001.png";
	const auto origFrame1Backup = tmp.root / "0001_orig.png";
	std::filesystem::copy_file( origFrame1Path, origFrame1Backup );
	writeBytesFile( origFrame1Path, swapPng );
	auto swappedRes = verifier.verifyStillManifest( captureDir, manifestPin, receiptsRoot, products, assets );
	need( !swappedRes && swappedRes.error().status == DiagnosticStatus::SwappedFrameDetected,
		  "Expected SwappedFrameDetected when substituting a different valid PNG" );
	std::filesystem::copy_file( origFrame1Backup, origFrame1Path,
								std::filesystem::copy_options::overwrite_existing );

	// Negative test 2: truncated capture (remove last frame)
	const auto origFrame3Path = captureDir / "0003.png";
	const auto origFrame3Backup = tmp.root / "0003_orig.png";
	std::filesystem::copy_file( origFrame3Path, origFrame3Backup );
	std::filesystem::remove( origFrame3Path );
	auto truncRes = verifier.verifyStillManifest( captureDir, manifestPin, receiptsRoot, products, assets );
	need( !truncRes && truncRes.error().status == DiagnosticStatus::TruncatedTrackDetected,
		  "Expected TruncatedTrackDetected when final frame is missing" );
	std::filesystem::copy_file( origFrame3Backup, origFrame3Path );

	// Negative test 3: unexpected stray file in capture directory
	writeTextFile( captureDir / "stray.txt", "unexpected" );
	auto extraRes = verifier.verifyStillManifest( captureDir, manifestPin, receiptsRoot, products, assets );
	need( !extraRes && extraRes.error().status == DiagnosticStatus::UnexpectedDirectoryEntry,
		  "Expected UnexpectedDirectoryEntry for extra file" );
	std::filesystem::remove( captureDir / "stray.txt" );

	// Negative test 4: corrupt PNG CRC32
	std::vector<uint8_t> corruptPng = swapPng;
	corruptPng[30] ^= 0xFFu; // flip byte inside IHDR CRC32
	auto badPngRes = verifier.verifyPngBytes( corruptPng, kW, kH );
	need( !badPngRes && badPngRes.error().status == DiagnosticStatus::PngCorrupt,
		  "Expected PngCorrupt when PNG chunk CRC32 is damaged" );

	// MP4 3GPP moov->udta->dscp FullBox round-trip + malformed box rejection
	const auto mp4Bytes = CaptureProofVerifier::buildMinimalMp4ProofContainer( receiptNote );
	auto descRes = CaptureProofVerifier::extractMp4Description( mp4Bytes );
	need( bool( descRes ) && descRes.value() == receiptNote, "MP4 3GPP description round-trip mismatch" );
	auto parsedReceipt = verifier.parseReceiptNote( descRes.value() );
	need( bool( parsedReceipt ) && parsedReceipt.value().buildDigest.toHex() == buildId &&
			  parsedReceipt.value().shotDigest.toHex() == shotId &&
			  parsedReceipt.value().takeDigest.toHex() == takeId,
		  "Parsed receipt digests mismatch" );
	std::vector<uint8_t> badMp4( mp4Bytes.begin(), mp4Bytes.begin() + 12 );
	auto badMp4Res = CaptureProofVerifier::extractMp4Description( badMp4 );
	need( !badMp4Res && badMp4Res.error().status == DiagnosticStatus::Mp4BoxInvalid,
		  "Expected Mp4BoxInvalid for truncated MP4" );

	// Byte-identity comparison & single-switch validation
	auto idRes = verifier.compareCaptureSetsByteIdentical( captureDir, captureCopyDir, kW, kH, frameNames );
	need( bool( idRes ) && idRes.value().size() == kFrames, "Byte-identity comparison failed on identical sets" );
	auto aliasRes = verifier.compareCaptureSetsByteIdentical( captureDir, captureDir, kW, kH, frameNames );
	need( !aliasRes, "Byte-identity comparison must reject aliased directories" );

	auto swOk = verifier.verifySingleSwitchOptions( { "--width", "1920", "--rays", "software", "--samples", "4" },
													{ "--width", "1920", "--rays", "hardware", "--samples", "4" },
													"--rays" );
	need( bool( swOk ) && swOk.value().first == "software" && swOk.value().second == "hardware",
		  "Single-switch comparison failed on valid controlled pair" );
	auto swBad = verifier.verifySingleSwitchOptions( { "--width", "1920", "--rays", "software", "--samples", "2" },
													 { "--width", "1920", "--rays", "hardware", "--samples", "4" },
													 "--rays" );
	need( !swBad, "Single-switch comparison must reject changes outside the selected switch" );

	std::printf( "[Suite 1] PASS: CaptureProofVerifier (SHA-256 manifest, MP4 box, PNG, swap/trunc reject)\n" );
}

// ============================================================================
// Suite 2: ReplayDeterminismAuditor (Cadence, A/V Sync, ORTP v4 Tape Parity)
// ============================================================================

void runSuite2ReplayDeterminism( const CaptureProofAndVisualRegressionConfig& cfg ) {
	const ReplayDeterminismAuditor auditor( cfg );

	// 1. Exact 60 fps cadence (120 frames, timebase 1/60000, duration 1000)
	constexpr uint32_t kFrames60 = 120u;
	std::vector<VideoPacketTiming> pkts60( kFrames60 );
	for ( uint32_t i = 0u; i < kFrames60; ++i ) {
		pkts60[i] = VideoPacketTiming{ static_cast<int64_t>( i ) * 1000, static_cast<int64_t>( i ) * 1000, 1000, 1,
									   60000 };
	}
	const auto rep60 = auditor.auditVideoPackets( pkts60, kFrames60, 60u );
	need( rep60.passed && rep60.monotonicPts && rep60.monotonicDts && rep60.cadenceOk,
		  "60 fps video packet audit failed: " + rep60.detail );

	// 2. Exact 24 fps film cadence (48 frames, timebase 1/24000, duration 1000) + hold mapping
	constexpr uint32_t kFrames24 = 48u;
	std::vector<VideoPacketTiming> pkts24( kFrames24 );
	for ( uint32_t i = 0u; i < kFrames24; ++i ) {
		pkts24[i] = VideoPacketTiming{ static_cast<int64_t>( i ) * 1000, static_cast<int64_t>( i ) * 1000, 1000, 1,
									   24000 };
	}
	const auto rep24 = auditor.auditVideoPackets( pkts24, kFrames24, 24u );
	need( rep24.passed && rep24.targetFps == 24u, "24 fps film packet audit failed: " + rep24.detail );
	need( ReplayDeterminismAuditor::map24FpsReferenceFrameAt60Fps( 0u ) == 0u &&
			  ReplayDeterminismAuditor::map24FpsReferenceFrameAt60Fps( 2u ) == 0u &&
			  ReplayDeterminismAuditor::map24FpsReferenceFrameAt60Fps( 3u ) == 1u &&
			  ReplayDeterminismAuditor::map24FpsReferenceFrameAt60Fps( 60u ) == 24u,
		  "24 fps -> 60 fps hold mapping mismatch" );

	// Negative controls: truncated video, non-monotonic PTS, cadence drift
	const auto repTruncV = auditor.auditVideoPackets(
		std::span<const VideoPacketTiming>( pkts60.data(), kFrames60 - 1u ), kFrames60, 60u );
	need( !repTruncV.passed && repTruncV.truncatedVideo && repTruncV.status == DiagnosticStatus::TruncatedTrackDetected,
		  "Truncated video stream was not rejected" );

	auto badCadence = pkts60;
	badCadence[10].pts += 17;
	const auto repCad = auditor.auditVideoPackets( badCadence, kFrames60, 60u );
	need( !repCad.passed && repCad.status == DiagnosticStatus::CadenceViolation,
		  "Cadence drift packet was not rejected" );

	auto badDts = pkts60;
	badDts[5].dts = badDts[5].pts + 50;
	const auto repDts = auditor.auditVideoPackets( badDts, kFrames60, 60u );
	need( !repDts.passed && !repDts.monotonicDts, "DTS > PTS violation was not rejected" );

	// 3. Audio track & A/V sync audit (2.0 seconds @ 48 kHz stereo = 96,000 stereo frames)
	AudioTrackInfo audio{};
	audio.sampleRateHz = 48000u;
	audio.channels = 2u;
	audio.startPts = 0;
	audio.durationTs = 96000;
	audio.timeBaseNum = 1;
	audio.timeBaseDen = 48000;
	std::vector<float> pcm( 96000u * 2u, 0.0f );
	for ( size_t i = 0u; i < 96000u; ++i ) {
		const float s = 0.25f * std::sin( 6.2831853f * 440.0f * static_cast<float>( i ) / 48000.0f );
		pcm[i * 2u + 0u] = s;
		pcm[i * 2u + 1u] = s * 0.8f;
	}
	const auto repAvOk = auditor.auditAudioAndAvSync( audio, pcm, kFrames60, 60u );
	need( repAvOk.passed && repAvOk.avSyncOk && repAvOk.avDriftMs < 1e-6,
		  "Valid A/V sync audit failed: " + repAvOk.detail );

	auto badAudioDrift = audio;
	badAudioDrift.durationTs = 96000 + 480; // +10 ms drift
	const auto repDrift = auditor.auditAudioAndAvSync( badAudioDrift, pcm, kFrames60, 60u );
	need( !repDrift.passed && repDrift.status == DiagnosticStatus::AvSyncViolation,
		  "10 ms A/V drift was not rejected" );

	const auto repTruncA = auditor.auditAudioAndAvSync(
		audio, std::span<const float>( pcm.data(), pcm.size() - 100u ), kFrames60, 60u );
	need( !repTruncA.passed && repTruncA.truncatedAudio && repTruncA.status == DiagnosticStatus::TruncatedTrackDetected,
		  "Truncated audio sample track was not rejected" );

	auto clippedPcm = pcm;
	clippedPcm[500] = 1.0f;
	const auto repClip = auditor.auditAudioAndAvSync( audio, clippedPcm, kFrames60, 60u );
	need( !repClip.passed && repClip.status == DiagnosticStatus::AudioSignalViolation,
		  "Clipped audio sample was not rejected" );

	// 4. ORTP v4 binary tape round-trip, signed-zero bit sensitivity, and forged-origin control
	auto makeDigest = []( std::string_view tag ) {
		return CaptureProofVerifier::sha256Bytes(
			std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( tag.data() ), tag.size() ) );
	};

	ParsedOrtpTape tape{};
	tape.lane = 2u;
	tape.sampleRateHz = 120u;
	tape.tickCount = 16u;
	tape.buildDigest = makeDigest( "build_v1" );
	tape.shotDigest = makeDigest( "shot_source_1" );
	tape.assetsJsonDigest = makeDigest( "assets_v1" );
	tape.initialHeaderWords[0] = 0u;
	tape.initialHeaderWords[1] = 0x1122334455667788ull;
	tape.initialHeaderWords[2] = 0x99AABBCCDDEEFF00ull;
	tape.initialHeaderWords[3] = 0xCAFEBABE12345678ull;
	tape.initialEncounter.u64Fields[0] = 7u;
	tape.initialEncounter.u64Fields[1] = 13u;
	tape.initialEncounter.token = -3;
	tape.initialEncounter.type = 2;
	tape.initialEncounter.isolated = -1;
	tape.initialEncounter.beat = 4u;
	tape.initialEncounter.eligible = 1u;
	tape.initialEncounter.victories = 0;

	tape.rows.resize( tape.tickCount );
	for ( uint32_t i = 0u; i < tape.tickCount; ++i ) {
		OrtpTickRow& r = tape.rows[i];
		const float signedZero = ( i == 3u ) ? -0.0f : 0.0f;
		r.inputWords[0] = std::bit_cast<uint32_t>( 0.25f * static_cast<float>( i ) );
		r.inputWords[1] = std::bit_cast<uint32_t>( signedZero );
		r.inputWords[2] = std::bit_cast<uint32_t>( 0.1f * static_cast<float>( i ) );
		r.inputWords[3] = std::bit_cast<uint32_t>( -0.05f );
		r.inputWords[4] = std::bit_cast<uint32_t>( 1.0f );
		r.inputWords[5] = std::bit_cast<uint32_t>( 145.0f );
		r.flags[0] = static_cast<int8_t>( i % 2u );
		r.flags[4] = 1;
		r.answers = static_cast<int32_t>( i );
		r.rootWords[0] = std::bit_cast<uint32_t>( signedZero );
		r.gaitWords[0] = std::bit_cast<uint32_t>( 1.25f );
		r.motorHash = 0x100000ull + i * 31ull;
		r.witnessHash = 0x200000ull + i * 17ull;
		r.poseHash = 0x300000ull + i * 13ull;
		r.parryFlag = static_cast<uint8_t>( i == 5u ? 1u : 0u );
		r.focusFlag = static_cast<uint8_t>( i >= 4u ? 1u : 0u );
		r.actionBits = ( i & 0x0FFFu );
		r.commandStamp = r.computeCommandStamp( i );
	}

	const auto expectedTraceDigest = ReplayDeterminismAuditor::computeStateTraceDigest( tape );
	const auto tapeBytes = ReplayDeterminismAuditor::serializeOrtpTape( tape );

	ReplayParityDescriptor srcDesc{};
	srcDesc.buildDigest = tape.buildDigest;
	srcDesc.shotDigest = tape.shotDigest;
	srcDesc.assetsJsonDigest = tape.assetsJsonDigest;
	srcDesc.gpuName = "Apple Silicon GPU";
	srcDesc.rayMode = "hardware";
	srcDesc.lightingMode = "hybrid";
	srcDesc.viewMode = "beauty";
	srcDesc.width = 1920u;
	srcDesc.height = 1080u;
	srcDesc.samples = 4u;
	srcDesc.exposureCompensation = 1.0;
	srcDesc.pictures = 8u;
	srcDesc.startTick = 0u;
	srcDesc.inputTicks = 16u;
	srcDesc.stampsDigest = expectedTraceDigest;

	ReplayParityDescriptor repDesc = srcDesc;
	repDesc.shotDigest = makeDigest( "shot_replay_2" );

	const auto parity = auditor.auditReplayParity( tapeBytes, srcDesc, repDesc, true );
	need( parity.passed && parity.verifiedTicks == 16u && parity.rejectedForgedOrigin,
		  "ORTP v4 replay parity or forged-origin negative control failed: " + parity.detail );

	// Signed-zero sensitivity check: changing -0.0f to +0.0f MUST change state-trace digest!
	ParsedOrtpTape posZeroTape = tape;
	posZeroTape.rows[3].rootWords[0] = std::bit_cast<uint32_t>( +0.0f );
	const auto posZeroDigest = ReplayDeterminismAuditor::computeStateTraceDigest( posZeroTape );
	need( !( posZeroDigest == expectedTraceDigest ),
		  "State-trace digest must distinguish -0.0f from +0.0f IEEE-754 float bits" );

	// Tampered byte in tape must fail trailing SHA-256 seal
	auto tamperedTape = tapeBytes;
	tamperedTape[kOrtpHeaderBytes + 70u] ^= 0x01u;
	const auto tamperRep = auditor.auditReplayParity( tamperedTape, srcDesc, repDesc, false );
	need( !tamperRep.passed && tamperRep.status == DiagnosticStatus::TapeSealInvalid,
		  "Tampered ORTP tape was not rejected with TapeSealInvalid" );

	std::printf( "[Suite 2] PASS: ReplayDeterminismAuditor (60/24 fps cadence, A/V sync, ORTP v4 parity)\n" );
}

// ============================================================================
// Suite 3: VisualRegressionMetrics (PSNR, SSIM, Flicker, Outliers, Scorecard)
// ============================================================================

void runSuite3VisualRegression( const CaptureProofAndVisualRegressionConfig& cfg ) {
	const VisualRegressionMetrics metrics( cfg );
	constexpr uint32_t kW = 64u;
	constexpr uint32_t kH = 48u;

	std::vector<uint8_t> baseRgb( static_cast<size_t>( kW ) * kH * 3u, 0u );
	for ( uint32_t y = 0u; y < kH; ++y ) {
		for ( uint32_t x = 0u; x < kW; ++x ) {
			const size_t i = ( static_cast<size_t>( y ) * kW + x ) * 3u;
			const bool stripe = ( ( x / 4u + y / 4u ) % 2u ) == 0u;
			baseRgb[i + 0u] = stripe ? 180u : 40u;
			baseRgb[i + 1u] = stripe ? 90u : 30u;
			baseRgb[i + 2u] = stripe ? 50u : 25u;
		}
	}
	const ImageViewU8 baseView{ baseRgb.data(), kW, kH, kW * 3u, PixelFormat::Rgb8 };

	// 1. Exact self-comparison
	const auto exactRes = metrics.compareImages( baseView, baseView );
	need( bool( exactRes ), "Exact self-comparison failed" );
	need( exactRes.value().psnrDb == kPsnrExactMatchDb && std::abs( exactRes.value().ssim - 1.0 ) < 1e-12 &&
			  exactRes.value().changedPixels == 0u && exactRes.value().passed,
		  "Self-comparison did not yield exact identity metrics" );

	// 2. Uniform +10 red-only shift tests Rec.709 vs ACEScg luma distinction & signed diff
	std::vector<uint8_t> shiftedRed = baseRgb;
	for ( size_t i = 0u; i < shiftedRed.size(); i += 3u )
		shiftedRed[i] = static_cast<uint8_t>( std::min<int>( 255, static_cast<int>( shiftedRed[i] ) + 10 ) );
	const ImageViewU8 shiftedView{ shiftedRed.data(), kW, kH, kW * 3u, PixelFormat::Rgb8 };

	const auto rec709Res = metrics.compareImages( baseView, shiftedView, std::nullopt, ColorSpace::Rec709 ).value();
	const auto acesRes = metrics.compareImages( baseView, shiftedView, std::nullopt, ColorSpace::AcesCg ).value();
	need( std::abs( rec709Res.meanSignedLumaDelta - 2.126390059 ) < 1e-4 &&
			  std::abs( acesRes.meanSignedLumaDelta - 2.722287168 ) < 1e-4 &&
			  rec709Res.maxChannelDelta == 10.0,
		  "Rec.709 vs ACEScg signed luma delta mismatch" );

	// 3. Heavy box-blur candidate must fail edge energy ratio gate
	std::vector<uint8_t> blurredRgb = baseRgb;
	for ( uint32_t y = 1u; y + 1u < kH; ++y ) {
		for ( uint32_t x = 1u; x + 1u < kW; ++x ) {
			for ( uint32_t c = 0u; c < 3u; ++c ) {
				uint32_t sum = 0u;
				for ( int dy = -1; dy <= 1; ++dy )
					for ( int dx = -1; dx <= 1; ++dx )
						sum += baseRgb[( static_cast<size_t>( static_cast<int>( y ) + dy ) * kW +
										 static_cast<size_t>( static_cast<int>( x ) + dx ) ) *
										   3u +
									   c];
				blurredRgb[( static_cast<size_t>( y ) * kW + x ) * 3u + c] = static_cast<uint8_t>( sum / 9u );
			}
		}
	}
	const auto blurRes =
		metrics.compareImages( baseView, ImageViewU8{ blurredRgb.data(), kW, kH, kW * 3u, PixelFormat::Rgb8 } )
			.value();
	need( blurRes.edgeEnergyRatio < 0.85 && !blurRes.passed,
		  "Blurred candidate must trigger edge energy regression failure" );

	// 4. Spatial outlier detection: 3 isolated bright fireflies vs 1 broad lit 8x8 patch
	std::vector<uint8_t> darkScene( static_cast<size_t>( kW ) * kH * 3u, 22u );
	// Broad lit patch (must NOT be flagged as isolated firefly)
	for ( uint32_t y = 6u; y < 14u; ++y ) {
		for ( uint32_t x = 6u; x < 14u; ++x ) {
			const size_t i = ( static_cast<size_t>( y ) * kW + x ) * 3u;
			darkScene[i + 0u] = 240u;
			darkScene[i + 1u] = 240u;
			darkScene[i + 2u] = 240u;
		}
	}
	// Inject 3 isolated 1px white impulses
	const std::array<std::pair<uint32_t, uint32_t>, 3> fireflies = {
		std::make_pair( 30u, 20u ),
		std::make_pair( 42u, 28u ),
		std::make_pair( 50u, 12u ),
	};
	for ( const auto& [fx, fy] : fireflies ) {
		const size_t i = ( static_cast<size_t>( fy ) * kW + fx ) * 3u;
		darkScene[i + 0u] = 250u;
		darkScene[i + 1u] = 245u;
		darkScene[i + 2u] = 240u;
	}
	const std::array<ImageViewU8, 1> outlierSeq = {
		ImageViewU8{ darkScene.data(), kW, kH, kW * 3u, PixelFormat::Rgb8 }
	};
	const auto outRep = metrics.detectSpatialOutliers( outlierSeq ).value();
	need( outRep.outlierCount == 3u && outRep.hasWorst,
		  "Expected exactly 3 isolated outliers (got " + std::to_string( outRep.outlierCount ) + ")" );

	// 5. Temporal 2nd-difference flicker:
	//    (a) Linear ramp I(t) = 40 + 15*t -> exact 0.0 flicker
	//    (b) Alternating +20 / -20 / +20 -> |d2| = 80, normalized = 80 / sqrt(6)
	//    (c) Translating pattern (+1 px/frame) -> motion compensation suppresses false flicker!
	std::vector<std::vector<uint8_t>> rampBufs( 4u, std::vector<uint8_t>( static_cast<size_t>( kW ) * kH * 3u ) );
	std::vector<ImageViewU8> rampViews;
	for ( uint32_t t = 0u; t < 4u; ++t ) {
		std::fill( rampBufs[t].begin(), rampBufs[t].end(), static_cast<uint8_t>( 40u + 15u * t ) );
		rampViews.push_back( ImageViewU8{ rampBufs[t].data(), kW, kH, kW * 3u, PixelFormat::Rgb8 } );
	}
	const auto rampFlicker = metrics.computeTemporalFlicker( rampViews ).value();
	need( rampFlicker.normalizedFlickerIndex < 1e-9,
		  "Linear temporal brightness ramp must produce zero 2nd-diff flicker" );

	std::vector<std::vector<uint8_t>> altBufs( 3u, std::vector<uint8_t>( static_cast<size_t>( kW ) * kH * 3u ) );
	std::fill( altBufs[0].begin(), altBufs[0].end(), 120u );
	std::fill( altBufs[1].begin(), altBufs[1].end(), 80u );
	std::fill( altBufs[2].begin(), altBufs[2].end(), 120u );
	const std::array<ImageViewU8, 3> altViews = {
		ImageViewU8{ altBufs[0].data(), kW, kH, kW * 3u, PixelFormat::Rgb8 },
		ImageViewU8{ altBufs[1].data(), kW, kH, kW * 3u, PixelFormat::Rgb8 },
		ImageViewU8{ altBufs[2].data(), kW, kH, kW * 3u, PixelFormat::Rgb8 },
	};
	const auto altFlicker = metrics.computeTemporalFlicker( altViews ).value();
	const double expectedNormFlicker = 80.0 / std::sqrt( 6.0 );
	need( std::abs( altFlicker.normalizedFlickerIndex - expectedNormFlicker ) < 1e-4,
		  "Alternating flicker index disagrees with 80/sqrt(6)" );

	// Translating high-contrast feature (+1 px/frame in X): explicit & block-matched MC give ~0 flicker
	std::vector<std::vector<uint8_t>> panBufs( 3u, std::vector<uint8_t>( static_cast<size_t>( kW ) * kH * 3u, 30u ) );
	std::vector<ImageViewU8> panViews;
	for ( uint32_t t = 0u; t < 3u; ++t ) {
		for ( uint32_t y = 8u; y < 40u; ++y ) {
			for ( uint32_t x = 10u + t; x < 34u + t; ++x ) {
				const size_t i = ( static_cast<size_t>( y ) * kW + x ) * 3u;
				panBufs[t][i + 0u] = 200u;
				panBufs[t][i + 1u] = 190u;
				panBufs[t][i + 2u] = 180u;
			}
		}
		panViews.push_back( ImageViewU8{ panBufs[t].data(), kW, kH, kW * 3u, PixelFormat::Rgb8 } );
	}
	const auto autoMcFlicker = metrics.computeTemporalFlicker( panViews ).value();
	need( autoMcFlicker.normalizedFlickerIndex < 0.05 && autoMcFlicker.meanEdgeEnergyRms > 1.0,
		  "Block-matched motion-compensated flicker should be near zero for pure 1px/frame pan" );

	// Explicit motion-vector path: prev pixel is at (x - 1, y), next pixel is at (x + 1, y)
	const std::vector<MotionVector2f> flowPrev( static_cast<size_t>( kW ) * kH, MotionVector2f{ -1.0f, 0.0f } );
	const std::vector<MotionVector2f> flowNext( static_cast<size_t>( kW ) * kH, MotionVector2f{ +1.0f, 0.0f } );
	const std::array<std::span<const MotionVector2f>, 3> prevSpans = { flowPrev, flowPrev, flowPrev };
	const std::array<std::span<const MotionVector2f>, 3> nextSpans = { flowNext, flowNext, flowNext };
	const auto explicitMcFlicker = metrics.computeTemporalFlicker( panViews, prevSpans, nextSpans ).value();
	need( explicitMcFlicker.usedExplicitMotionVectors && explicitMcFlicker.normalizedFlickerIndex < 1e-6,
		  "Explicit motion-vector flicker should be zero for exact 1px/frame pan" );

	// 6. A/B Scorecard JSON (strict RFC 8259 round-trip) + Markdown
	const std::vector<std::pair<std::string, RectI>> rois = {
		{ "CenterTile", RectI{ 8u, 8u, 32u, 24u } },
	};
	const auto card =
		metrics.buildAbScorecard( "BaselineA", "CandidateB", baseView, baseView, rois, rampViews, rampViews ).value();
	need( card.allPassed, "Identical A/B scorecard should pass" );
	const std::string jsonOut = card.toJson();
	auto parsedCard = parseConfigJson( jsonOut, "scorecard.json" );
	need( bool( parsedCard ) && parsedCard.value().isObject() &&
			  parsedCard.value().asObject().find( "all_passed" )->asBool(),
		  "A/B scorecard JSON must parse cleanly as strict RFC 8259 JSON" );
	const std::string mdOut = card.toMarkdown();
	need( mdOut.find( "# Visual Regression A/B Scorecard" ) != std::string::npos &&
			  mdOut.find( "CenterTile" ) != std::string::npos && mdOut.find( "PASS" ) != std::string::npos,
		  "A/B scorecard Markdown output missing expected sections" );

	std::printf( "[Suite 3] PASS: VisualRegressionMetrics (PSNR, SSIM, Rec709/ACEScg, Flicker, Outliers, Scorecard)\n" );
}

// ============================================================================
// Suite 4: LightSurveyReader (<16f>/<I> Binary Round-Trip & Tamper Controls)
// ============================================================================

void runSuite4LightSurveyReader( const LightSurveyReaderConfig& cfg ) {
	ScopedTempDir tmp( "light_survey" );
	const LightSurveyReader reader( cfg );

	const std::string bHex( 64u, 'a' );
	const std::string sHex( 64u, 'b' );
	const std::string tHex( 64u, 'c' );
	const std::string receipt = cfg.receiptProductPrefix + " build " + bHex + " shot " + sHex + " take " + tHex;

	// Build an exact orthogonal pinhole clip matrix:
	//   forward = (0, 0, 1), right = (1, 0, 0), up = (0, 1, 0), eye = (0, 0, 0), focalPx = 1000, 1920x1080
	//   x_ndc = (2 * focalPx / W) * (x / z) = (2000/1920) * x / z
	//   y_ndc = (2 * focalPx / H) * (y / z) = (2000/1080) * y / z
	const uint32_t kW = 1920u;
	const uint32_t kH = 1080u;
	const double focalPx = 1000.0;
	const double sx = ( 2.0 * focalPx ) / static_cast<double>( kW );
	const double sy = ( 2.0 * focalPx ) / static_cast<double>( kH );

	SurveyWritePackage pkg{};
	pkg.receiptNote = receipt;
	pkg.frameIndex = 2u;
	pkg.viewportWidth = kW;
	pkg.viewportHeight = kH;
	pkg.cocPx = 1.5;
	pkg.focusDistanceCm = 420.0;
	pkg.exposureGain = 1.25;
	pkg.originCm = SurveyVec3d{ 100.0, 200.0, 0.0 };
	pkg.eyeCm = SurveyVec3d{ 0.0, 0.0, 0.0 };
	pkg.focalPx = focalPx;
	pkg.clipRows = {
		std::array<double, 4>{ sx, 0.0, 0.0, 0.0 },
		std::array<double, 4>{ 0.0, sy, 0.0, 0.0 },
		std::array<double, 4>{ 0.0, 0.0, 1.0, 0.0 },
		std::array<double, 4>{ 0.0, 0.0, 1.0, 0.0 },
	};
	pkg.daylightFactor = 0.25;
	pkg.directRgb = { 0.85, 0.90, 1.0 };
	pkg.directDirection = SurveyVec3d{ 0.2, -0.3, -0.9327 };
	pkg.gasPower = 120.0;
	pkg.gasRgb = { 1.0, 0.72, 0.35 };
	pkg.pointLamps = {
		{ -120.0, 50.0, 400.0, 1.0 },
		{ 140.0, 60.0, 650.0, 0.8 },
	};
	pkg.windowSource = { 0.0, 180.0, 500.0, 0.6 };
	pkg.windowTint = { 0.7, 0.8, 1.0, 45.0 };

	SurveyProbe shProbe{};
	shProbe.positionCm = SurveyVec3d{ 0.0, 120.0, 350.0 };
	shProbe.radiusCm = 250.0;
	shProbe.skyIrradianceRgb = { 0.4, 0.5, 0.7 };
	shProbe.groundBounceRgb = { 0.12, 0.10, 0.08 };
	shProbe.hasExplicitSh = true;
	shProbe.shL2Rgb[0] = { 0.4, 0.5, 0.7 };
	pkg.explicitProbes.push_back( shProbe );

	// Parcel 0: stone quad (2 triangles, materialTag 41) + Parcel 1: emissive fixture (1 triangle, tag 45)
	SurveyWriteParcel p0{};
	p0.lod = 0u;
	p0.relativeCm = SurveyVec3d{ 0.0, 0.0, 300.0 };
	auto makeVert = []( float x, float y, float z, float tag, float emissive ) {
		SurveyVertex16f v{};
		v.px = x;
		v.py = y;
		v.pz = z;
		v.materialTag = tag;
		v.nx = 0.0f;
		v.ny = 0.0f;
		v.nz = -1.0f;
		v.roughness = 0.45f;
		v.tintR = 0.8f;
		v.tintG = 0.7f;
		v.tintB = 0.6f;
		v.emissiveStrength = emissive;
		v.u = x * 0.01f;
		v.v = y * 0.01f;
		return v;
	};
	p0.vertices = {
		makeVert( -80.0f, -40.0f, 0.0f, 41.0f, 0.0f ),
		makeVert( 80.0f, -40.0f, 0.0f, 41.0f, 0.0f ),
		makeVert( 80.0f, 40.0f, 0.0f, 41.0f, 0.0f ),
		makeVert( -80.0f, 40.0f, 0.0f, 41.0f, 0.0f ),
	};
	p0.indices = { 0u, 1u, 2u, 0u, 2u, 3u };

	SurveyWriteParcel p1{};
	p1.lod = 1u;
	p1.relativeCm = SurveyVec3d{ 40.0, 20.0, 420.0 };
	p1.vertices = {
		makeVert( -10.0f, -10.0f, 0.0f, 45.0f, 3.5f ),
		makeVert( 10.0f, -10.0f, 0.0f, 45.0f, 3.5f ),
		makeVert( 0.0f, 12.0f, 0.0f, 45.0f, 3.5f ),
	};
	p1.indices = { 0u, 1u, 2u };
	pkg.parcels = { p0, p1 };

	// Write companion capture directory + .survey directory for full disk round-trip!
	const std::filesystem::path captureBase = tmp.root / "StudyA";
	const std::filesystem::path surveyDir = tmp.root / "StudyA.survey";
	// Minimal valid PNG with exact 1920x1080 IHDR dimensions (only 24+ bytes header needed, use valid small stored PNG
	// matching viewport — or test companion with 32x18 viewport!). Let's make a companion test at 64x36 for speed!
	auto pkgDisk = pkg;
	pkgDisk.viewportWidth = 64u;
	pkgDisk.viewportHeight = 36u;
	pkgDisk.focalPx = 50.0;
	pkgDisk.clipRows[0][0] = ( 2.0 * 50.0 ) / 64.0;
	pkgDisk.clipRows[1][1] = ( 2.0 * 50.0 ) / 36.0;
	const auto compPng = CaptureProofVerifier::encodeStoredRgba8Png( 64u, 36u, makeSyntheticRgba8( 64u, 36u, 5u ) );
	const std::string compPngSha = CaptureProofVerifier::sha256Bytes( compPng ).toHex();
	writeBytesFile( captureBase / "0002.png", compPng );
	writeTextFile( captureBase / "frames.json", "{\"version\":1,\"receipt\":\"" + receipt +
													"\",\"sparse\":false,\"frames\":[[2,\"0002.png\",\"" +
													compPngSha + "\"]]}" );
	auto writeRes = LightSurveyReader::writeSurveyDirectory( surveyDir, pkgDisk );
	need( bool( writeRes ), "Failed writing survey directory: " +
								( writeRes ? std::string{} : writeRes.error().format() ) );

	auto diskLoadedRes = reader.readSurveyDirectory( surveyDir );
	need( bool( diskLoadedRes ), "Failed reading receipted survey directory: " +
									 ( diskLoadedRes ? std::string{} : diskLoadedRes.error().format() ) );
	const auto& loaded = diskLoadedRes.value();
	need( loaded.receipt.companionFrameVerified && loaded.receipt.companionFrameSha256Hex == compPngSha &&
			  loaded.receipt.parcelCount == 2u && loaded.receipt.totalVertices == 7u &&
			  loaded.receipt.totalTriangles == 3u,
		  "Loaded light survey completeness receipt mismatch" );
	// Emitters: 2 point lamps + 1 area window + 1 directional + 1 emissive surface = 5 emitters!
	// Probes: 1 explicit SH probe + 1 synthesized environment sky probe = 2 probes!
	need( loaded.emitters.size() == 5u && loaded.probes.size() == 2u,
		  "Expected 5 emitters and 2 probes (got " + std::to_string( loaded.emitters.size() ) + " emitters, " +
			  std::to_string( loaded.probes.size() ) + " probes)" );

	// Camera witness projection verification (exact vs deliberately shifted)
	const auto calOk = reader.verifyCameraProjection( loaded, [&]( const SurveyVec3d& q ) {
		const auto uv = reader.projectToScreen01( loaded.camera, q );
		need( uv.has_value(), "Expected valid witness projection" );
		return *uv;
	} );
	need( bool( calOk ) && calOk.value().passed && calOk.value().witnessCount >= 20u &&
			  calOk.value().peakErrorPx < 1e-6,
		  "Camera witness calibration failed on exact projector" );

	const auto calBad = reader.verifyCameraProjection( loaded, [&]( const SurveyVec3d& q ) {
		const auto uv = reader.projectToScreen01( loaded.camera, q ).value();
		return std::array<double, 2>{ uv[0] + 1.5 / 64.0, uv[1] };
	} );
	need( !calBad && calBad.error().status == SurveyStatus::ProjectionCalibrationFailed,
		  "Expected ProjectionCalibrationFailed for 1.5 px camera shift" );

	// Buffer-level negative controls: tamper, NaN, out-of-bounds, OOB index, mixed material, trailing bytes, shear
	auto [specBytes, meshBytes] = LightSurveyReader::serializeSurveyPackage( pkg );

	// 1. 1-byte tamper in mesh.bin -> MeshDigestMismatch
	auto tamperedMesh = meshBytes;
	tamperedMesh[0] ^= 0x80u;
	auto rTamper = reader.readFromBuffers( specBytes, tamperedMesh );
	need( !rTamper && rTamper.error().status == SurveyStatus::MeshDigestMismatch,
		  "Expected MeshDigestMismatch for 1-byte tampered mesh.bin" );

	// 2. NaN vertex -> NonFiniteData
	auto pkgNan = pkg;
	pkgNan.parcels[0].vertices[1].py = std::numeric_limits<float>::quiet_NaN();
	auto [specNan, meshNan] = LightSurveyReader::serializeSurveyPackage( pkgNan );
	auto rNan = reader.readFromBuffers( specNan, meshNan );
	need( !rNan && rNan.error().status == SurveyStatus::NonFiniteData,
		  "Expected NonFiniteData for NaN vertex coordinate" );

	// 3. Out-of-bounds vertex -> BoundsViolation
	auto pkgOobVert = pkg;
	pkgOobVert.parcels[0].vertices[0].px = 5e7f;
	auto [specOobV, meshOobV] = LightSurveyReader::serializeSurveyPackage( pkgOobVert );
	auto rOobV = reader.readFromBuffers( specOobV, meshOobV );
	need( !rOobV && rOobV.error().status == SurveyStatus::BoundsViolation,
		  "Expected BoundsViolation for vertex outside maxWorldCoordCm" );

	// 4. Out-of-bounds index -> IndexOutOfBounds
	auto pkgOobIdx = pkg;
	pkgOobIdx.parcels[0].indices[2] = 99u;
	auto [specOobI, meshOobI] = LightSurveyReader::serializeSurveyPackage( pkgOobIdx );
	auto rOobI = reader.readFromBuffers( specOobI, meshOobI );
	need( !rOobI && rOobI.error().status == SurveyStatus::IndexOutOfBounds,
		  "Expected IndexOutOfBounds for vertex index >= vertexCount" );

	// 5. Mixed triangle material tags -> MixedTriangleMaterial
	auto pkgMix = pkg;
	pkgMix.parcels[0].vertices[2].materialTag = 42.0f;
	auto [specMix, meshMix] = LightSurveyReader::serializeSurveyPackage( pkgMix );
	auto rMix = reader.readFromBuffers( specMix, meshMix );
	need( !rMix && rMix.error().status == SurveyStatus::MixedTriangleMaterial,
		  "Expected MixedTriangleMaterial when triangle vertices disagree on materialTag" );

	// 6. Camera shear -> CameraShearViolation
	auto pkgShear = pkg;
	pkgShear.clipRows[0][1] = 0.01;
	auto [specShear, meshShear] = LightSurveyReader::serializeSurveyPackage( pkgShear );
	auto rShear = reader.readFromBuffers( specShear, meshShear );
	need( !rShear && rShear.error().status == SurveyStatus::CameraShearViolation,
		  "Expected CameraShearViolation for sheared clip axes" );

	std::printf( "[Suite 4] PASS: LightSurveyReader (<16f>/<I> round-trip, witness, emitters/probes, 6 tamper checks)\n" );
}

// ============================================================================
// Suite 5: ProceduralSurfaceBakes (All 5 Bakes CPU <-> Live Metal 3.1 GPU)
// ============================================================================

void runSuite5ProceduralBakesCpuGpu( id<MTLDevice> device, id<MTLCommandQueue> queue, id<MTLLibrary> library,
									 const ProceduralSurfaceBakesConfig& cfg ) {
	const ProceduralSurfaceBaker baker( cfg );
	constexpr uint32_t kDim = 128u;
	constexpr uint32_t kThermalN = 512u;

	auto runAndCheck = [&]( const char* label, const ProceduralBakeParams& params, bool checkSeam ) {
		const ProceduralBakeOutput cpuOut = baker.bakeCpu( params );
		auto gpuRes = baker.bakeMetalGpu( device, queue, library, params );
		need( bool( gpuRes ), std::string( "Metal GPU bake failed for " ) + label + ": " +
								  ( gpuRes ? std::string{} : gpuRes.error() ) );
		const ProceduralBakeOutput& gpuOut = gpuRes.value();

		const ProceduralParityMetrics parity = baker.compareCpuGpuParity( cpuOut, gpuOut );
		need( parity.passed, std::string( "CPU <-> Metal 3.1 GPU parity failed for " ) + label +
								 " (maxPrimary=" + std::to_string( parity.maxAbsDiffPrimary ) +
								 ", maxSecondary=" + std::to_string( parity.maxAbsDiffSecondary ) + ")" );

		if ( checkSeam ) {
			const ProceduralSeamMetrics seam = baker.measureSeamContinuity( gpuOut );
			need( seam.passed, std::string( "Seamless wrap continuity failed for " ) + label );
		}

		std::printf( "  %-28s CPU %6.2f ms | GPU %6.2f ms | maxDiff P=%.2e S=%.2e | SHA=%s\n", label,
					 cpuOut.elapsedMs, gpuOut.elapsedMs, parity.maxAbsDiffPrimary, parity.maxAbsDiffSecondary,
					 gpuOut.digestSha256Hex.substr( 0u, 12u ).c_str() );
		return gpuOut;
	};

	// Bake 1: Micro-Pore Cellular Grain
	const auto pGrain = cfg.makeParams( BakeKindMicroPoreCellularGrain, kDim, kDim );
	const auto grainOut = runAndCheck( "1. MicroPoreCellularGrain", pGrain, true );
	const auto grainRgba8 = grainOut.packPrimaryToRgba8();
	need( grainRgba8.size() == static_cast<size_t>( kDim ) * kDim * 4u, "MicroPore RGBA8 pack size mismatch" );

	// Bake 2: Anisotropic Linear Striae / Crease Relief
	const auto pStriae = cfg.makeParams( BakeKindAnisotropicLinearStriae, kDim, kDim );
	const auto striaeOut = runAndCheck( "2. AnisotropicLinearStriae", pStriae, true );
	double coherenceSum = 0.0;
	for ( size_t i = 0u; i < striaeOut.texelCount(); ++i ) {
		coherenceSum += static_cast<double>( striaeOut.primary[i].w );
		const float tx = striaeOut.secondary[i].x;
		const float ty = striaeOut.secondary[i].y;
		const float tLen = std::sqrt( tx * tx + ty * ty );
		need( std::abs( tLen - 1.0f ) < 1e-3f, "Striae tangent vector must be unit length" );
	}
	need( coherenceSum / static_cast<double>( striaeOut.texelCount() ) > 0.5,
		  "Expected strong directional coherence for linear striae" );

	// Bake 3: Woven Textile Micro-Weave (all 4 weave architectures!)
	const std::array<std::pair<const char*, WeavePatternKind>, 4> weavePatterns = {
		std::make_pair( "3a. Weave (Plain)", WeavePatternPlain ),
		std::make_pair( "3b. Weave (Twill)", WeavePatternTwill ),
		std::make_pair( "3c. Weave (Satin)", WeavePatternSatin ),
		std::make_pair( "3d. Weave (Herringbone)", WeavePatternHerringbone ),
	};
	std::array<std::string, 4> weaveDigests{};
	for ( size_t wi = 0u; wi < weavePatterns.size(); ++wi ) {
		auto pw = cfg.makeParams( BakeKindWovenTextileMicroWeave, kDim, kDim );
		pw.weavePattern = static_cast<uint32_t>( weavePatterns[wi].second );
		const auto weaveOut = runAndCheck( weavePatterns[wi].first, pw, true );
		weaveDigests[wi] = weaveOut.digestSha256Hex;
		double sheenMax = 0.0;
		for ( size_t i = 0u; i < weaveOut.texelCount(); ++i ) {
			const float tx = weaveOut.secondary[i].x;
			const float ty = weaveOut.secondary[i].y;
			const float sheen = weaveOut.secondary[i].z;
			need( std::abs( std::sqrt( tx * tx + ty * ty ) - 1.0f ) < 1e-3f,
				  "Weave fiber tangent must be unit length" );
			need( sheen >= 0.0f && sheen <= 1.0f, "Charlie sheen weight must lie in [0, 1]" );
			sheenMax = std::max( sheenMax, static_cast<double>( sheen ) );
		}
		need( sheenMax > 0.05, "Expected non-trivial Charlie sheen micro-fiber grazing response" );
	}
	for ( size_t a = 0u; a < 4u; ++a ) {
		for ( size_t b = a + 1u; b < 4u; ++b ) {
			need( weaveDigests[a] != weaveDigests[b], "Distinct weave patterns must produce distinct bakes" );
		}
	}

	// Bake 4: Blue-Noise Scatter & Divergence-Free Curl Flow Field
	const auto pBlue = cfg.makeParams( BakeKindBlueNoiseScatterFlow, kDim, kDim );
	const auto blueOut = runAndCheck( "4. BlueNoiseScatterFlow", pBlue, true );
	const auto specStats = baker.analyzeBlueNoiseAndFlow( blueOut );
	need( specStats.pixelMean > 0.45 && specStats.pixelMean < 0.55 && specStats.lowToHighVarianceRatio < 0.04 &&
			  specStats.maxCurlDivergence < 1e-4,
		  "Blue-noise spectral suppression or divergence-free curl flow invariant violated (ratio=" +
			  std::to_string( specStats.lowToHighVarianceRatio ) +
			  ", maxDiv=" + std::to_string( specStats.maxCurlDivergence ) + ")" );

	// Bake 5: Planckian Blackbody Thermal LUT (800 K - 20,000 K, Rec.709 & ACEScg)
	const auto pTherm = cfg.makeParams( BakeKindPlanckianThermalLut, kThermalN, 1u );
	const auto thermOut = runAndCheck( "5. PlanckianThermalLut", pTherm, false );
	need( thermOut.primary.size() == kThermalN, "Thermal LUT size mismatch" );
	for ( size_t i = 0u; i < kThermalN; ++i ) {
		const auto& p709 = thermOut.primary[i];
		const auto& pAp1 = thermOut.secondary[i];
		const double lum709 = 0.2126390059 * p709.x + 0.7151686788 * p709.y + 0.0721923154 * p709.z;
		const double lumAp1 = 0.2722287168 * pAp1.x + 0.6740817658 * pAp1.y + 0.0536895174 * pAp1.z;
		need( std::abs( lum709 - 1.0 ) < 1e-3 && std::abs( lumAp1 - 1.0 ) < 1e-3,
			  "Thermal LUT Rec.709/ACEScg chromaticity rows must have unit luminance" );
		if ( i > 0u ) {
			need( p709.w > thermOut.primary[i - 1u].w && pAp1.w > thermOut.secondary[i - 1u].w,
				  "Thermal LUT log2 luminance and Kelvin must increase strictly monotonically" );
		}
	}
	const auto s800 = sampleThermalLut( thermOut, pTherm, 800.0f );
	const auto s6500 = sampleThermalLut( thermOut, pTherm, 6500.0f );
	const auto s20000 = sampleThermalLut( thermOut, pTherm, 20000.0f );
	need( s800.rec709Rgb.x > 3.5f && s800.rec709Rgb.z < 0.01f, "800 K emitter must be deep incandescent red" );
	need( std::abs( s6500.rec709Rgb.x - 1.0f ) < 0.15f && std::abs( s6500.rec709Rgb.y - 1.0f ) < 0.10f &&
			  std::abs( s6500.rec709Rgb.z - 1.0f ) < 0.15f,
		  "6500 K blackbody must lie near neutral white in Rec.709" );
	need( s20000.rec709Rgb.z > s20000.rec709Rgb.x && s20000.acesCgRgb.z > s20000.acesCgRgb.x,
		  "20000 K emitter must be strongly blue-weighted in both Rec.709 and ACEScg" );
	const auto incand = s6500.incandescenceRec709();
	need( std::isfinite( incand.x ) && incand.x > 0.0f, "Incandescence lookup must be finite and positive" );

	std::printf( "[Suite 5] PASS: ProceduralSurfaceBakes (5 bakes + 4 weave patterns CPU <-> Metal 3.1 GPU parity)\n" );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			id<MTLDevice> device = MTLCreateSystemDefaultDevice();
			need( device != nil, "No Apple Silicon / Metal GPU device available" );
			id<MTLCommandQueue> queue = [device newCommandQueue];
			need( queue != nil, "Failed creating MTLCommandQueue" );
			std::printf( "Running CaptureProofSurveyAndProceduralBakesTest on Metal GPU: %s\n",
						 device.name.UTF8String );

			CaptureProofAndVisualRegressionConfig diagCfg{};
			LightSurveyReaderConfig surveyCfg{};
			ProceduralSurfaceBakesConfig procCfg{};
			id<MTLLibrary> metalLib = nil;

			runSuite0ConfigsAndMetalCompile( device, diagCfg, surveyCfg, procCfg, metalLib );
			runSuite1CaptureProof( diagCfg );
			runSuite2ReplayDeterminism( diagCfg );
			runSuite3VisualRegression( diagCfg );
			runSuite4LightSurveyReader( surveyCfg );
			runSuite5ProceduralBakesCpuGpu( device, queue, metalLib, procCfg );

			std::printf( "ALL 6 SUITES PASSED (CaptureProof + ReplayParity + VisualRegression + LightSurvey + "
						 "ProceduralSurfaceBakes CPU/GPU)\n" );
			return 0;
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "TEST FAILURE: %s\n", e.what() );
			return 1;
		}
	}
}
