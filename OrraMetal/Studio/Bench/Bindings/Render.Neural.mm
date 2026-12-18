// Render: small networks that stand in for something larger. One learns the light of a room while the game runs,
// and one is what a stack of material textures is packed into.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/Render/Neural/NeuralRadianceCache.hpp"
#include "Engine/Render/Neural/NeuralTextureCompression.hpp"

#include <random>

using namespace engine::render::neural;
using orra::bench::Gpu;
using orra::bench::Picture;

namespace {

// --- The radiance cache ---------------------------------------------------------------------------------

inline constexpr uint32_t floorSide = 64;
inline constexpr float roomHalfCm = 290.f;
inline constexpr simd_float3 filmedFrom{ 0.f, -450.f, 160.f };

// The floor of a room under one lamp, with a partition that keeps its light out of an alcove and a red carpet
// along one wall: what a path tracer would hand the cache to learn from, a few thousand samples a frame.
struct Room {
	simd_float3 lightRgb{ 3.2f, 1.9f, .7f };
	// The lamp is turned down half way through, and the cache has to learn the room again.
	float lightScale = 1.f;
	// How many places it is taught in a step. No more than 32 are one group of the GPU's threads, whose sums come
	// out the same every time; with more, two runs of the same lesson differ in their last digits.
	uint32_t trainSamples = 32, seed = 1;
	float exposure = 1.f;
};

// What the lamp sends up from one place on the floor.
[[nodiscard]] simd_float3 lit( simd_float3 posCm, const Room& in ) {
	const simd_float3 toLight = simd_float3{ 40.f, 0.f, 380.f } - posCm;
	const float far2 = std::max( simd_length_squared( toLight ), 1600.f );
	const bool alcove = posCm.x < -8.f && posCm.y > 130.f;
	const simd_float3 albedo = posCm.x < -200.f ? simd_float3{ .85f, .16f, .12f } : simd_float3{ .72f, .72f, .72f };
	return albedo * in.lightRgb * ( in.lightScale * toLight.z / std::sqrt( far2 ) * 90000.f / far2 * ( alcove ? .03f : 1.f ) );
}

struct Learner {
	NeuralRadianceCacheEngine engine;
	uint32_t frame = 0;
};

struct Learning {
	// Of the samples of this step, before the network was changed by them.
	float lastBatchMse = 0.f;
	uint32_t stepIndex = 0;
};

struct Learnt {
	// What the cache says of a place in the light and of one behind the partition, 63 cm apart.
	simd_float3 litRgb{}, alcoveRgb{};
	NrcMemoryFootprint memory{};
	uint64_t totalModelVramBytes = 0;
	// The floor from above as the cache has it, with the alcove at the top left.
	Picture floor;
};

// --- Texture compression --------------------------------------------------------------------------------

// A wall of bricks as a stack of twelve material channels. The size and the steps are this page's own, far
// smaller than the config's so that an encoding fits a call; it is done on one core. The rest is the config's.
struct Material {
	uint32_t side = 32, bricksAcross = 3, trainSteps = 64;
	uint32_t seed = 0x51A7BEEFu;
};

// Where across the texture it is read, from 0 at the left and the top.
struct Scan {
	float u = .3f, v = .4f;
};

struct Packed {
	std::vector<float> reference;
	NtcCompressedTexture asset;
	std::vector<float> decoded;
	NtcQualityReport quality;
};

struct Texel {
	simd_float3 albedo{};
	float roughness = 0.f, curvature = 0.f, wear = 0.f;
};

struct Unpacked {
	// What it was packed into, and against what.
	uint64_t totalCompressedBytes = 0, latentBytes = 0, mlpBytes = 0, uncompressedRgba8Bytes = 0, astc4x4Bytes = 0;
	double bitsPerTexel = 0., compressionRatioVsRgba8 = 0., compressionRatioVsAstc4x4 = 0.;
	// As the encoder found it, and as the GPU's decoder gives it back.
	double achievedPsnrDb = 0.;
	bool meetsTargetPsnr = false;
	NtcQualityReport decodedOnGpu{};
	Texel reference, decoded;
	// The albedo before and after.
	Picture original, unpacked;
};

[[nodiscard]] std::vector<float> bricks( const Material& in ) {
	std::vector<float> out( size_t( in.side ) * in.side * kNtcChannelCount );
	const float courses = 2.f * float( std::max( in.bricksAcross, 1u ) );
	for ( uint32_t y = 0; y < in.side; ++y )
		for ( uint32_t x = 0; x < in.side; ++x ) {
			const float u = ( float( x ) + .5f ) / float( in.side ), v = ( float( y ) + .5f ) / float( in.side );
			const float course = std::floor( v * courses );
			const float along = u * float( in.bricksAcross ) + .5f * std::fmod( course, 2.f );
			// How far into its brick a texel is, from 0 at the mortar to 1 in the middle.
			const float inU = 1.f - std::abs( 2.f * ( along - std::floor( along ) ) - 1.f ), inV = 1.f - std::abs( 2.f * ( v * courses - course ) - 1.f );
			const float into = std::clamp( std::min( inU * 6.f, inV * 3.f ), 0.f, 1.f );
			const float tint = .5f + .5f * std::sin( 12.9898f * std::floor( along ) + 78.233f * course );
			float* texel = &out[( size_t( y ) * in.side + x ) * kNtcChannelCount];
			texel[kNtcAlbedoR] = std::lerp( .62f, .5f + .14f * tint, into );
			texel[kNtcAlbedoG] = std::lerp( .6f, .2f + .08f * tint, into );
			texel[kNtcAlbedoB] = std::lerp( .56f, .14f + .05f * tint, into );
			texel[kNtcNormalX] = .5f + .4f * ( 1.f - into ) * ( along - std::floor( along ) < .5f ? -1.f : 1.f );
			texel[kNtcNormalY] = .5f + .4f * ( 1.f - into ) * ( v * courses - course < .5f ? -1.f : 1.f );
			texel[kNtcRoughness] = std::lerp( .95f, .7f + .1f * tint, into );
			texel[kNtcMetallic] = 0.f;
			texel[kNtcPorosity] = std::lerp( .9f, .55f, into );
			texel[kNtcAnisotropy] = .5f;
			texel[kNtcCurvature] = 1.f - into;
			texel[kNtcWear] = u;
			texel[kNtcThickness] = .3f + .6f * v;
		}
	return out;
}

[[nodiscard]] Texel texelOf( const std::vector<float>& stack, uint32_t side, const Scan& at ) {
	const uint32_t x = std::min( uint32_t( std::clamp( at.u, 0.f, 1.f ) * float( side ) ), side - 1 );
	const uint32_t y = std::min( uint32_t( std::clamp( at.v, 0.f, 1.f ) * float( side ) ), side - 1 );
	const float* texel = &stack[( size_t( y ) * side + x ) * kNtcChannelCount];
	return { { texel[kNtcAlbedoR], texel[kNtcAlbedoG], texel[kNtcAlbedoB] }, texel[kNtcRoughness], texel[kNtcCurvature], texel[kNtcWear] };
}

[[nodiscard]] Picture albedoOf( const std::vector<float>& stack, uint32_t side ) {
	Picture out;
	out.width = out.height = std::min( side, orra::bench::largestPicture );
	out.ready = true;
	for ( uint32_t y = 0; y < out.height; ++y )
		for ( uint32_t x = 0; x < out.width; ++x ) {
			const float* texel = &stack[( size_t( y * side / out.height ) * side + x * side / out.width ) * kNtcChannelCount];
			out.pixels.push_back( simd_make_float4( texel[kNtcAlbedoR], texel[kNtcAlbedoG], texel[kNtcAlbedoB], 1.f ) );
		}
	return out;
}

const orra::bench::Bound neural{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Render/Neural/NeuralRadianceCache.hpp", "Online radiance cache training and inference" )
		.config<NeuralRadianceCacheConfig>()
		.input<Room>()
		.limit( "lightRgb", 0., 16. )
		.limit( "lightScale", 0., 4. )
		.limit( "trainSamples", 32, 4096 )
		.limit( "exposure", 0., 10. )
		.make( []( Gpu& gpu, const NeuralRadianceCacheConfig& config ) {
			// A picture of its own size, with everything else as the config has it.
			NeuralRadianceCacheConfig small = config;
			small.inferenceWidth = small.inferenceHeight = floorSide;
			Learner made;
			std::string problem;
			if ( !made.engine.initialize( gpu.device(), gpu.library( "OrraMetal/Engine/Render/Neural/NeuralRadianceCache.metal" ), small,
										  &problem ) )
				throw std::runtime_error( problem );
			std::vector<NrcQuery> queries;
			for ( uint32_t i = 0; i < floorSide * floorSide; ++i ) {
				const simd_float3 at{ roomHalfCm * ( 2.f * ( float( i % floorSide ) + .5f ) / float( floorSide ) - 1.f ),
									  roomHalfCm * ( 1.f - 2.f * ( float( i / floorSide ) + .5f ) / float( floorSide ) ), 4.f };
				queries.push_back( makeNrcQuery( at, filmedFrom - at, simd_float3{ 0.f, 0.f, 1.f }, .6f ) );
			}
			made.engine.uploadInferenceQueries( queries );
			return made;
		} )
		.step( []( Gpu& gpu, Learner& learner, const Room& in ) {
			std::mt19937 random( in.seed * 7919u + learner.frame );
			std::uniform_real_distribution<float> place( -roomHalfCm, roomHalfCm );
			std::vector<NrcTrainSample> batch;
			for ( uint32_t i = 0; i < in.trainSamples; ++i ) {
				const simd_float3 at{ place( random ), place( random ), 4.f };
				batch.push_back( makeNrcTrainSample( at, filmedFrom - at, simd_float3{ 0.f, 0.f, 1.f }, .6f, lit( at, in ) ) );
			}
			const uint32_t count = learner.engine.uploadTrainingBatch( batch );
			gpu.run( [&]( id<MTLCommandBuffer> commands ) {
				learner.engine.encodeTrainStep( commands, count, false );
				learner.engine.encodeInference( commands, floorSide, floorSide, true );
			} );
			++learner.frame;
			return Learning{ learner.engine.lastBatchMse(), learner.engine.stepIndex() };
		} )
		.answer( []( const Learner& learner, const Room& in ) {
			const std::span<const simd_float4> radiance = learner.engine.inferenceOutputSpan( floorSide * floorSide );
			// Eight rows down from the far wall, either side of the partition.
			Learnt out{ radiance[8 * floorSide + 35].xyz, radiance[8 * floorSide + 28].xyz, learner.engine.memoryFootprint(),
						learner.engine.modelVramBytes(), {} };
			out.floor.width = out.floor.height = floorSide;
			for ( const simd_float4 pixel : radiance )
				out.floor.pixels.push_back( simd_make_float4( pixel.xyz * in.exposure, 1.f ) );
			return out;
		} )
		.over( "lightScale", { { 0., 1. }, { 1.5, 1. }, { 1.5, .25 } } )
		.during( 3., 30. );

	bind.at( "OrraMetal/Engine/Render/Neural/NeuralTextureCompression.hpp", "Neural texture codec size and quality" )
		.config<NeuralTextureCompressionConfig>()
		.input<Material>()
		.input<Scan>()
		.limit( "side", 16, 128 )
		.limit( "bricksAcross", 1, 16 )
		.limit( "trainSteps", 1, 512 )
		.limit( "u", 0., 1. )
		.limit( "v", 0., 1. )
		.make( []( Gpu& gpu, const NeuralTextureCompressionConfig& config, const Material& in ) {
			NeuralTextureCompressionConfig small = config;
			small.textureWidth = small.textureHeight = in.side;
			small.trainSteps = in.trainSteps;
			small.useAllCores = false;
			Packed made;
			made.reference = bricks( in );
			made.asset = NtcEncoder::encodeCpu( made.reference, small, in.seed );
			NtcGpuDecoder decoder;
			std::string problem;
			if ( !decoder.initialize( gpu.device(), gpu.library( "OrraMetal/Engine/Render/Neural/NeuralTextureCompression.metal" ), made.asset,
									  &problem ) )
				throw std::runtime_error( problem );
			gpu.run( [&]( id<MTLCommandBuffer> commands ) { decoder.encodeDecode( commands, true ); } );
			const std::span<const float> decoded = decoder.decodedChannelsSpan();
			made.decoded.assign( decoded.begin(), decoded.end() );
			made.quality = computeNtcQualityReport( made.reference, made.decoded, in.side * in.side );
			return made;
		} )
		.answer( []( const Packed& packed, const Scan& at ) {
			const NtcCompressedTexture& asset = packed.asset;
			return Unpacked{ asset.totalCompressedBytes(),
							 asset.latentBytes(),
							 asset.mlpBytes(),
							 asset.uncompressedRgba8Bytes(),
							 asset.astc4x4Bytes(),
							 asset.bitsPerTexel(),
							 asset.compressionRatioVsRgba8(),
							 asset.compressionRatioVsAstc4x4(),
							 asset.achievedPsnrDb,
							 asset.meetsTargetPsnr,
							 packed.quality,
							 texelOf( packed.reference, asset.width, at ),
							 texelOf( packed.decoded, asset.width, at ),
							 albedoOf( packed.reference, asset.width ),
							 albedoOf( packed.decoded, asset.width ) };
		} )
		.sweep( "u", 0., 1. );
} };

} // namespace
