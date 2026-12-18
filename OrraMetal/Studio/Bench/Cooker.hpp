#pragma once

// Offline GPU-cooker bench wrapping NativeGpuAssetCooker's pure-C++20 meshlet + ClusterLodDag
// builder, QuantizedVertex16 round-trip audit, Kaiser mipmap downsampler, ASTC/BC7 RGBA codecs,
// and ORCK v2 zero-copy bundle packer/validator (strictly zero unlinked Accelerate/libcompression calls).

#include "Bench.hpp"
#include "Engine/Cooker/NativeGpuAssetCooker.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace orra::bench {

class CookerLab final : public Lab {
public:
	[[nodiscard]] Card card() const override {
		return {
			"cooker",
			"Cooker",
			"NativeGpuAssetCooker pure-C++20 meshlet DAG builder, QuantizedVertex16 packer, ASTC/BC7 RGBA codecs, and ORCK v2 bundler.",
			"OrraMetal/Engine/Cooker/NativeGpuAssetCooker.hpp",
		};
	}

protected:
	void describe( Knobs& knobs ) override {
		knobs.whole( "gridSubdiv", gridSubdiv_, 8, 40,
					 "Subdivisions per side of the procedural terrain-patch mesh (2*N*N triangles)." );
		knobs.whole( "lodCount", lodCount_, 1, 5,
					 "Requested ClusterLodDag simplification depth (LOD 0..N-1)." );
		knobs.number( "alphaOpacity", alphaOpacity_, 0.0, 1.0,
					  "Minimum alpha opacity of the RGBA test texture (1.0 uses opaque ASTC CEM-8; <1.0 uses RGBA CEM-12 / BC7 Mode 6)." );
		knobs.choice( "codec", codec_, { "astc_4x4", "astc_6x6", "astc_8x8", "bc7_mode6" },
					  "Block-compression codec for the cooked texture mipchain." );
		knobs.whole( "maxMeshletTris", maxMeshletTris_, 32, 124,
					 "Maximum triangles per 3D-Hilbert spatial meshlet." );
		knobs.number( "lodSimplifyRatio", lodSimplifyRatio_, 0.25, 0.85,
					  "Target triangle retention ratio per QEM simplification level." );
		knobs.whole( "textureSize", textureSize_, 32, 128,
					 "Square base texture dimension in texels before Kaiser mip downsampling." );
	}

	void changed() override { cookAll(); }

	void actions( Registry& methods, const std::string& owner ) override {
		methods.add( Method{
			owner + ".cook",
			"Re-runs meshlet DAG cooking, QuantizedVertex16 round-trip error audit, ASTC/BC7 RGBA encoding, and ORCK v2 bundle verification.",
			Access::Write,
			schema::nothing(),
			schema::any(),
			[this]( const Json&, Call& ) {
				cookAll();
				return remote::ok( state() );
			},
		} );
		methods.add( Method{
			owner + ".reset",
			"Restores default cooker settings and re-cooks the mesh and texture bundle.",
			Access::Write,
			schema::nothing(),
			schema::any(),
			[this]( const Json&, Call& ) {
				gridSubdiv_ = 18;
				lodCount_ = 4;
				alphaOpacity_ = 0.65;
				codec_ = "astc_4x4";
				maxMeshletTris_ = 64;
				lodSimplifyRatio_ = 0.48;
				textureSize_ = 64;
				cookAll();
				return remote::ok( state() );
			},
		} );
	}

	void results( Json& out ) const override {
		out.set( "cookCount", int64_t( cookCount_ ) )
			.set( "meshCookOk", meshCookOk_ )
			.set( "textureCookOk", textureCookOk_ )
			.set( "orckViewValid", orckViewValid_ )
			.set( "orckVersion", int64_t( orckVersion_ ) )
			.set( "inputVertices", int64_t( inputVertices_ ) )
			.set( "inputTriangles", int64_t( inputTriangles_ ) )
			.set( "lodLevelsOut", int64_t( lodLevelsOut_ ) )
			.set( "totalMeshlets", int64_t( totalMeshlets_ ) )
			.set( "dagNodeCount", int64_t( dagNodeCount_ ) )
			.set( "quantizedVertexCount", int64_t( quantizedVertexCount_ ) )
			.set( "acmrBefore", rounded( acmrBefore_, 1000. ) )
			.set( "acmrAfter", rounded( acmrAfter_, 1000. ) )
			.set( "rawMeshBytes", int64_t( rawMeshBytes_ ) )
			.set( "cookedMeshBytes", int64_t( cookedMeshBytes_ ) )
			.set( "vertexCompressionRatio", rounded( vertexCompressionRatio_, 1000. ) )
			.set( "meshCompressionRatio", rounded( meshCompressionRatio_, 1000. ) )
			.set( "cookTimeMs", rounded( cookTimeMs_, 1000. ) )
			.set( "throughputTrisPerMs", rounded( throughputTrisPerMs_, 100. ) )
			.set( "maxQuantPosErrorMm", rounded( maxQuantPosErrorMm_, 10000. ) )
			.set( "rmsQuantPosErrorMm", rounded( rmsQuantPosErrorMm_, 10000. ) )
			.set( "maxQuantNormalErrorDeg", rounded( maxQuantNormalErrorDeg_, 1000. ) )
			.set( "maxQuantUvError", rounded( maxQuantUvError_, 100000. ) )
			.set( "mipCount", int64_t( mipCount_ ) )
			.set( "rawTextureBytes", int64_t( rawTextureBytes_ ) )
			.set( "cookedTextureBytes", int64_t( cookedTextureBytes_ ) )
			.set( "textureCompressionRatio", rounded( textureCompressionRatio_, 1000. ) )
			.set( "usesRgbaAlphaMode", usesRgbaAlphaMode_ )
			.set( "psnrRgbDb", rounded( psnrRgbDb_, 100. ) )
			.set( "psnrRgbaDb", rounded( psnrRgbaDb_, 100. ) )
			.set( "psnrAlphaDb", rounded( psnrAlphaDb_, 100. ) )
			.set( "maxAlphaError", int64_t( maxAlphaError_ ) )
			.set( "meanAlphaError", rounded( meanAlphaError_, 1000. ) )
			.set( "orckChunkCount", int64_t( orckChunkCount_ ) )
			.set( "orckHeaderBytes", int64_t( orckHeaderBytes_ ) )
			.set( "orckChunkTableBytes", int64_t( orckChunkTableBytes_ ) )
			.set( "orckMeshPayloadBytes", int64_t( orckMeshPayloadBytes_ ) )
			.set( "orckDagPayloadBytes", int64_t( orckDagPayloadBytes_ ) )
			.set( "orckTexturePayloadBytes", int64_t( orckTexturePayloadBytes_ ) )
			.set( "orckAlignmentPaddingBytes", int64_t( orckAlignmentPaddingBytes_ ) )
			.set( "orckTotalBytes", int64_t( orckTotalBytes_ ) );

		Json lods = Json::array();
		for ( const LodSummary& l : lodSummaries_ ) {
			lods.push( Json::object()
						   .set( "lodLevel", int64_t( l.lodLevel ) )
						   .set( "meshlets", int64_t( l.meshlets ) )
						   .set( "vertices", int64_t( l.vertices ) )
						   .set( "triangles", int64_t( l.triangles ) )
						   .set( "maxGeometricErrorMm", rounded( l.maxGeometricErrorM * 1000.0, 1000. ) ) );
		}
		out.set( "lodSpans", std::move( lods ) );

		Json codecs = Json::array();
		for ( const CodecEval& ce : codecSweep_ ) {
			codecs.push( Json::object()
							 .set( "codec", ce.name )
							 .set( "cookedBytes", int64_t( ce.cookedBytes ) )
							 .set( "compressionRatio", rounded( ce.compressionRatio, 1000. ) )
							 .set( "psnrRgbDb", rounded( ce.psnrRgbDb, 100. ) )
							 .set( "psnrRgbaDb", rounded( ce.psnrRgbaDb, 100. ) )
							 .set( "psnrAlphaDb", rounded( ce.psnrAlphaDb, 100. ) ) );
		}
		out.set( "codecSweep", std::move( codecs ) );

		Json charts = Json::array();
		charts.push( chart( "LOD meshlet & triangle reduction", "LOD level", "Count (triangles / 10)",
							{ Curve{ "Meshlets", lodMeshletCurve_, "first" },
							  Curve{ "Triangles / 10", lodTriCurve_, "second" } } ) );
		charts.push( chart( "LOD geometric error bound", "LOD level", "Max QEM error (mm)",
							{ Curve{ "Geometric error", lodErrorCurve_, "third" } } ) );
		charts.push( chart( "Codec RGBA vs RGB PSNR", "Codec (0:ASTC4 1:ASTC6 2:ASTC8 3:BC7)", "PSNR (dB) / Ratio",
							{ Curve{ "RGBA PSNR (dB)", codecRgbaPsnrCurve_, "first" },
							  Curve{ "RGB PSNR (dB)", codecRgbPsnrCurve_, "second" },
							  Curve{ "Compression ratio (x)", codecRatioCurve_, "fourth" } } ) );
		out.set( "charts", std::move( charts ) );

		Figure fig( "m" );
		fig.box( "ground", { boundsMin_[0], boundsMin_[1] }, { boundsMax_[0], boundsMax_[1] }, "Mesh AABB" );
		if ( !hilbertCenters_.empty() ) {
			fig.line( "second", hilbertCenters_, "3D Hilbert meshlet order" );
			for ( size_t i = 0u; i < hilbertCenters_.size(); ++i ) {
				fig.dot( "first", hilbertCenters_[i], i == 0u ? "LOD0 meshlets" : "" );
			}
		}
		out.set( "figure", std::move( fig ).json() );
	}

private:
	struct LodSummary {
		uint32_t lodLevel = 0u;
		uint32_t meshlets = 0u;
		uint32_t vertices = 0u;
		uint32_t triangles = 0u;
		double maxGeometricErrorM = 0.0;
	};

	struct PsnrMetrics {
		double rgbDb = 0.0;
		double rgbaDb = 0.0;
		double alphaDb = 0.0;
		uint32_t maxAlphaErr = 0u;
		double meanAlphaErr = 0.0;
	};

	struct CodecEval {
		std::string name;
		uint64_t cookedBytes = 0u;
		double compressionRatio = 0.0;
		double psnrRgbDb = 0.0;
		double psnrRgbaDb = 0.0;
		double psnrAlphaDb = 0.0;
		uint32_t maxAlphaErr = 0u;
		double meanAlphaErr = 0.0;
	};

	// Pure C++20 PSNR (identical formula to NativeGpuAssetCooker::computePsnrDb without Accelerate vDSP).
	[[nodiscard]] static PsnrMetrics computePsnrMetricsCpu( std::span<const uint8_t> refRgba,
															std::span<const uint8_t> decRgba ) noexcept {
		PsnrMetrics m{};
		const size_t n = std::min( refRgba.size(), decRgba.size() ) / 4u;
		if ( n == 0u ) {
			return m;
		}
		double sseRgb = 0.0;
		double sseAlpha = 0.0;
		double absAlpha = 0.0;
		uint32_t maxA = 0u;
		for ( size_t i = 0u; i < n; ++i ) {
			const size_t o = i * 4u;
			const double dr = double( refRgba[o + 0u] ) - double( decRgba[o + 0u] );
			const double dg = double( refRgba[o + 1u] ) - double( decRgba[o + 1u] );
			const double db = double( refRgba[o + 2u] ) - double( decRgba[o + 2u] );
			const double da = double( refRgba[o + 3u] ) - double( decRgba[o + 3u] );
			sseRgb += dr * dr + dg * dg + db * db;
			sseAlpha += da * da;
			const uint32_t aErr = static_cast<uint32_t>( std::abs( int( refRgba[o + 3u] ) - int( decRgba[o + 3u] ) ) );
			maxA = std::max( maxA, aErr );
			absAlpha += double( aErr );
		}
		const auto mseToPsnr = []( double mse ) noexcept -> double {
			if ( mse <= 1e-12 ) {
				return 99.0;
			}
			return std::clamp( 10.0 * std::log10( ( 255.0 * 255.0 ) / mse ), 0.0, 99.0 );
		};
		const double mseRgb = sseRgb / ( double( n ) * 3.0 );
		const double mseRgba = ( sseRgb + sseAlpha ) / ( double( n ) * 4.0 );
		const double mseAlpha = sseAlpha / double( n );
		m.rgbDb = mseToPsnr( mseRgb );
		m.rgbaDb = mseToPsnr( mseRgba );
		m.alphaDb = mseToPsnr( mseAlpha );
		m.maxAlphaErr = maxA;
		m.meanAlphaErr = absAlpha / double( n );
		return m;
	}

	// Pure C++20 BC7 Mode 6 (RGBA7777 + 2 p-bits + 4-bit weights) CPU encoder whose bit layout
	// matches engine::cooker::decodeBc7Mode6BlocksCpu bit-for-bit.
	[[nodiscard]] static std::vector<uint8_t> encodeBc7Mode6BlocksCpu( std::span<const uint8_t> srcRgba,
																	   uint32_t width, uint32_t height ) {
		using namespace engine::cooker;
		const uint32_t blocksX = ( width + 3u ) / 4u;
		const uint32_t blocksY = ( height + 3u ) / 4u;
		std::vector<uint8_t> out( static_cast<size_t>( blocksX ) * static_cast<size_t>( blocksY ) * 16u, 0u );

		for ( uint32_t by = 0u; by < blocksY; ++by ) {
			for ( uint32_t bx = 0u; bx < blocksX; ++bx ) {
				float px[16][4]{};
				float mu[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
				for ( uint32_t ty = 0u; ty < 4u; ++ty ) {
					const uint32_t sy = std::min( by * 4u + ty, height - 1u );
					for ( uint32_t tx = 0u; tx < 4u; ++tx ) {
						const uint32_t sx = std::min( bx * 4u + tx, width - 1u );
						const size_t off = ( static_cast<size_t>( sy ) * width + sx ) * 4u;
						const uint32_t k = ty * 4u + tx;
						for ( uint32_t c = 0u; c < 4u; ++c ) {
							px[k][c] = float( srcRgba[off + c] );
							mu[c] += px[k][c];
						}
					}
				}
				for ( uint32_t c = 0u; c < 4u; ++c ) {
					mu[c] *= ( 1.0f / 16.0f );
				}

				// 4D PCA covariance & power iteration for initial RGBA endpoints.
				float cov[16] = {};
				float axis[4] = { 1.0f, 0.0f, 0.0f, 0.0f };
				float bestDistSq = 0.0f;
				for ( uint32_t k = 0u; k < 16u; ++k ) {
					float d[4];
					float dSq = 0.0f;
					for ( uint32_t c = 0u; c < 4u; ++c ) {
						d[c] = px[k][c] - mu[c];
						dSq += d[c] * d[c];
					}
					if ( dSq > bestDistSq ) {
						bestDistSq = dSq;
						const float invL = 1.0f / std::sqrt( dSq );
						for ( uint32_t c = 0u; c < 4u; ++c ) {
							axis[c] = d[c] * invL;
						}
					}
					for ( uint32_t a = 0u; a < 4u; ++a ) {
						for ( uint32_t b = 0u; b < 4u; ++b ) {
							cov[a * 4u + b] += d[a] * d[b];
						}
					}
				}
				for ( uint32_t it = 0u; it < 6u; ++it ) {
					float nv[4] = {};
					float lenSq = 0.0f;
					for ( uint32_t a = 0u; a < 4u; ++a ) {
						for ( uint32_t b = 0u; b < 4u; ++b ) {
							nv[a] += cov[a * 4u + b] * axis[b];
						}
						lenSq += nv[a] * nv[a];
					}
					if ( lenSq <= 1e-10f ) {
						break;
					}
					const float invL = 1.0f / std::sqrt( lenSq );
					for ( uint32_t a = 0u; a < 4u; ++a ) {
						axis[a] = nv[a] * invL;
					}
				}

				float tMin = 1e9f;
				float tMax = -1e9f;
				for ( uint32_t k = 0u; k < 16u; ++k ) {
					float proj = 0.0f;
					for ( uint32_t c = 0u; c < 4u; ++c ) {
						proj += ( px[k][c] - mu[c] ) * axis[c];
					}
					tMin = std::min( tMin, proj );
					tMax = std::max( tMax, proj );
				}
				float e0[4], e1[4];
				for ( uint32_t c = 0u; c < 4u; ++c ) {
					e0[c] = std::clamp( mu[c] + axis[c] * tMin, 0.0f, 255.0f );
					e1[c] = std::clamp( mu[c] + axis[c] * tMax, 0.0f, 255.0f );
				}

				// Two alternating least-squares refinement passes against exact BC7 4-bit weights.
				for ( uint32_t pass = 0u; pass < 2u; ++pass ) {
					float dir[4];
					float lenSq = 0.0f;
					for ( uint32_t c = 0u; c < 4u; ++c ) {
						dir[c] = e1[c] - e0[c];
						lenSq += dir[c] * dir[c];
					}
					const float invLenSq = ( lenSq > 1e-5f ) ? ( 1.0f / lenSq ) : 0.0f;
					float a00 = 0.0f, a01 = 0.0f, a11 = 0.0f;
					float b0[4] = {}, b1[4] = {};
					for ( uint32_t k = 0u; k < 16u; ++k ) {
						float proj = 0.0f;
						for ( uint32_t c = 0u; c < 4u; ++c ) {
							proj += ( px[k][c] - e0[c] ) * dir[c];
						}
						const float t = ( invLenSq > 0.0f ) ? std::clamp( proj * invLenSq, 0.0f, 1.0f ) : 0.0f;
						const uint32_t qi = std::min<uint32_t>(
							static_cast<uint32_t>( std::lrintf( t * 15.0f ) ), 15u );
						const float wf = static_cast<float>( cookerBc7Weight4( qi ) ) * ( 1.0f / 64.0f );
						const float omw = 1.0f - wf;
						a00 += omw * omw;
						a01 += omw * wf;
						a11 += wf * wf;
						for ( uint32_t c = 0u; c < 4u; ++c ) {
							b0[c] += omw * px[k][c];
							b1[c] += wf * px[k][c];
						}
					}
					const float det = a00 * a11 - a01 * a01;
					if ( det > 1e-4f ) {
						const float invDet = 1.0f / det;
						for ( uint32_t c = 0u; c < 4u; ++c ) {
							e0[c] = std::clamp( ( a11 * b0[c] - a01 * b1[c] ) * invDet, 0.0f, 255.0f );
							e1[c] = std::clamp( ( a00 * b1[c] - a01 * b0[c] ) * invDet, 0.0f, 255.0f );
						}
					}
				}

				// Search all 4 (p0, p1) bit combinations for minimal quantized block SSE.
				float bestSse = 1e30f;
				uint32_t bestEp0[4] = {};
				uint32_t bestEp1[4] = {};
				uint32_t bestP0 = 0u;
				uint32_t bestP1 = 0u;
				uint32_t bestIdx[16] = {};

				for ( uint32_t p0 = 0u; p0 < 2u; ++p0 ) {
					for ( uint32_t p1 = 0u; p1 < 2u; ++p1 ) {
						uint32_t q0[4], q1[4], full0[4], full1[4];
						for ( uint32_t c = 0u; c < 4u; ++c ) {
							q0[c] = static_cast<uint32_t>( std::clamp<int32_t>(
								static_cast<int32_t>( std::lrintf( ( e0[c] - float( p0 ) ) * 0.5f ) ), 0, 127 ) );
							q1[c] = static_cast<uint32_t>( std::clamp<int32_t>(
								static_cast<int32_t>( std::lrintf( ( e1[c] - float( p1 ) ) * 0.5f ) ), 0, 127 ) );
							full0[c] = ( q0[c] << 1u ) | p0;
							full1[c] = ( q1[c] << 1u ) | p1;
						}
						float candSse = 0.0f;
						uint32_t candIdx[16] = {};
						for ( uint32_t k = 0u; k < 16u; ++k ) {
							float bestPixErr = 1e30f;
							uint32_t bestI = 0u;
							for ( uint32_t i = 0u; i < 16u; ++i ) {
								const uint32_t w = cookerBc7Weight4( i );
								const uint32_t omw = 64u - w;
								float err = 0.0f;
								for ( uint32_t c = 0u; c < 4u; ++c ) {
									const float recon =
										float( ( full0[c] * omw + full1[c] * w + 32u ) >> 6u );
									const float d = recon - px[k][c];
									err += d * d;
								}
								if ( err < bestPixErr ) {
									bestPixErr = err;
									bestI = i;
								}
							}
							candIdx[k] = bestI;
							candSse += bestPixErr;
						}
						if ( candSse < bestSse ) {
							bestSse = candSse;
							bestP0 = p0;
							bestP1 = p1;
							for ( uint32_t c = 0u; c < 4u; ++c ) {
								bestEp0[c] = q0[c];
								bestEp1[c] = q1[c];
							}
							std::memcpy( bestIdx, candIdx, sizeof( bestIdx ) );
						}
					}
				}

				// Enforce Mode 6 anchor bit constraint (idx[0] < 8 -> 3-bit anchor).
				if ( bestIdx[0] >= 8u ) {
					for ( uint32_t c = 0u; c < 4u; ++c ) {
						std::swap( bestEp0[c], bestEp1[c] );
					}
					std::swap( bestP0, bestP1 );
					for ( uint32_t k = 0u; k < 16u; ++k ) {
						bestIdx[k] = 15u - bestIdx[k];
					}
				}

				uint32_t blk[4] = {};
				detail::writeBits128( blk, 0u, 7u, kBc7Mode6PrefixBits );
				detail::writeBits128( blk, 7u, 7u, bestEp0[0] );
				detail::writeBits128( blk, 14u, 7u, bestEp1[0] );
				detail::writeBits128( blk, 21u, 7u, bestEp0[1] );
				detail::writeBits128( blk, 28u, 7u, bestEp1[1] );
				detail::writeBits128( blk, 35u, 7u, bestEp0[2] );
				detail::writeBits128( blk, 42u, 7u, bestEp1[2] );
				detail::writeBits128( blk, 49u, 7u, bestEp0[3] );
				detail::writeBits128( blk, 56u, 7u, bestEp1[3] );
				detail::writeBits128( blk, 63u, 1u, bestP0 );
				detail::writeBits128( blk, 64u, 1u, bestP1 );
				detail::writeBits128( blk, 65u, 3u, bestIdx[0] );
				for ( uint32_t k = 1u; k < 16u; ++k ) {
					detail::writeBits128( blk, 68u + ( k - 1u ) * 4u, 4u, bestIdx[k] );
				}
				std::memcpy( out.data() + ( static_cast<size_t>( by ) * blocksX + bx ) * 16u, blk, 16u );
			}
		}
		return out;
	}

	static void buildProceduralMesh( uint32_t subdiv, std::vector<engine::cooker::CookVertex>& outVerts,
									 std::vector<uint32_t>& outIndices ) {
		const uint32_t stride = subdiv + 1u;
		outVerts.clear();
		outVerts.reserve( static_cast<size_t>( stride ) * stride );
		outIndices.clear();
		outIndices.reserve( static_cast<size_t>( subdiv ) * subdiv * 6u );

		constexpr float kSpanM = 8.0f;
		const auto heightAt = []( float x, float y ) noexcept -> float {
			return 0.72f * std::sin( x * 0.75f ) * std::cos( y * 0.65f ) +
				   0.26f * std::cos( ( x + y ) * 1.15f ) +
				   0.14f * std::sin( x * 1.9f - y * 1.4f );
		};

		for ( uint32_t iy = 0u; iy <= subdiv; ++iy ) {
			const float v = float( iy ) / float( subdiv );
			const float y = ( v - 0.5f ) * kSpanM;
			for ( uint32_t ix = 0u; ix <= subdiv; ++ix ) {
				const float u = float( ix ) / float( subdiv );
				const float x = ( u - 0.5f ) * kSpanM;
				const float z = heightAt( x, y );
				constexpr float kEps = 0.02f;
				const float dzdx = ( heightAt( x + kEps, y ) - heightAt( x - kEps, y ) ) / ( 2.0f * kEps );
				const float dzdy = ( heightAt( x, y + kEps ) - heightAt( x, y - kEps ) ) / ( 2.0f * kEps );
				const float invN = 1.0f / std::sqrt( dzdx * dzdx + dzdy * dzdy + 1.0f );
				const float invT = 1.0f / std::sqrt( 1.0f + dzdx * dzdx );

				engine::cooker::CookVertex cv{};
				cv.px = x;
				cv.py = y;
				cv.pz = z;
				cv.nx = -dzdx * invN;
				cv.ny = -dzdy * invN;
				cv.nz = invN;
				cv.tx = invT;
				cv.ty = 0.0f;
				cv.tz = dzdx * invT;
				cv.tw = 1.0f;
				cv.u = u;
				cv.v = v;
				outVerts.push_back( cv );
			}
		}

		for ( uint32_t iy = 0u; iy < subdiv; ++iy ) {
			for ( uint32_t ix = 0u; ix < subdiv; ++ix ) {
				const uint32_t a = iy * stride + ix;
				const uint32_t b = a + 1u;
				const uint32_t c = a + stride;
				const uint32_t d = c + 1u;
				outIndices.push_back( a );
				outIndices.push_back( b );
				outIndices.push_back( d );
				outIndices.push_back( a );
				outIndices.push_back( d );
				outIndices.push_back( c );
			}
		}
	}

	static void buildProceduralTexture( uint32_t dim, double minAlpha01, std::vector<uint8_t>& outRgba ) {
		outRgba.resize( static_cast<size_t>( dim ) * static_cast<size_t>( dim ) * 4u, 255u );
		const double aLo = std::clamp( minAlpha01, 0.0, 1.0 );
		for ( uint32_t y = 0u; y < dim; ++y ) {
			const double fy = ( double( y ) + 0.5 ) / double( dim );
			for ( uint32_t x = 0u; x < dim; ++x ) {
				const double fx = ( double( x ) + 0.5 ) / double( dim );
				const double dx = fx - 0.5;
				const double dy = fy - 0.5;
				const double rad = std::sqrt( dx * dx + dy * dy );
				const double ring = 0.5 + 0.5 * std::sin( rad * 26.0 );
				const double wave = 0.5 + 0.5 * std::cos( ( fx * 2.0 - fy * 1.5 ) * 6.28318530718 );
				const double patch = ( ( ( x >> 3u ) ^ ( y >> 3u ) ) & 1u ) ? 0.14 : -0.06;

				const double r = std::clamp( 0.22 + 0.55 * fx + 0.16 * ring + patch, 0.0, 1.0 );
				const double g = std::clamp( 0.18 + 0.48 * fy + 0.22 * wave - 0.5 * patch, 0.0, 1.0 );
				const double b = std::clamp( 0.65 - 0.38 * rad + 0.18 * ( 1.0 - ring ), 0.0, 1.0 );
				double a = 1.0;
				if ( aLo < 0.999 ) {
					const double mask = std::clamp( 1.0 - std::max( 0.0, ( rad - 0.14 ) / 0.36 ), 0.0, 1.0 );
					a = aLo + ( 1.0 - aLo ) * mask;
				}
				const size_t off = ( static_cast<size_t>( y ) * dim + x ) * 4u;
				outRgba[off + 0u] = static_cast<uint8_t>( std::lrint( r * 255.0 ) );
				outRgba[off + 1u] = static_cast<uint8_t>( std::lrint( g * 255.0 ) );
				outRgba[off + 2u] = static_cast<uint8_t>( std::lrint( b * 255.0 ) );
				outRgba[off + 3u] = static_cast<uint8_t>( std::lrint( a * 255.0 ) );
			}
		}
	}

	static bool encodeAndDecodeCodecCpu( const std::string& codecName, std::span<const uint8_t> srcRgba,
										 uint32_t width, uint32_t height, std::vector<uint8_t>& outEncoded,
										 std::vector<uint8_t>& outDecoded ) {
		using namespace engine::cooker;
		if ( codecName == "bc7_mode6" ) {
			outEncoded = encodeBc7Mode6BlocksCpu( srcRgba, width, height );
			auto dec = decodeBc7Mode6BlocksCpu( outEncoded, width, height );
			if ( !dec ) {
				return false;
			}
			outDecoded = std::move( dec ).value();
			return true;
		}
		uint32_t blockDim = 4u;
		if ( codecName == "astc_6x6" ) {
			blockDim = 6u;
		} else if ( codecName == "astc_8x8" ) {
			blockDim = 8u;
		}
		auto enc = encodeAstcLdrBlocksCpu( srcRgba, width, height, blockDim, blockDim, 2u );
		if ( !enc ) {
			return false;
		}
		outEncoded = std::move( enc ).value();
		auto dec = decodeAstcLdrBlocksCpu( outEncoded, width, height, blockDim, blockDim );
		if ( !dec ) {
			return false;
		}
		outDecoded = std::move( dec ).value();
		return true;
	}

	[[nodiscard]] static engine::cooker::CookedTextureCodec resolveCodecEnum( const std::string& name ) noexcept {
		using namespace engine::cooker;
		if ( name == "astc_6x6" ) {
			return kCodecAstc6x6Ldr;
		}
		if ( name == "astc_8x8" ) {
			return kCodecAstc8x8Ldr;
		}
		if ( name == "bc7_mode6" ) {
			return kCodecBc7Unorm;
		}
		return kCodecAstc4x4Ldr;
	}

	// Packs uncompressed ORCK v2 chunks using the exact OrckV2BundleHeader + CookedStreamChunkHeader
	// ABI, IEEE-802.3 CRC32, and FIPS 180-4 SHA-256 without invoking unlinked libcompression symbols.
	[[nodiscard]] static std::vector<uint8_t> packUncompressedOrckV2Bundle(
		std::span<const engine::cooker::StreamChunkInput> chunks,
		const engine::cooker::NativeGpuAssetCookerConfig& cfg,
		engine::cooker::CookedTextureCodec texCodec,
		uint32_t meshletV2Count,
		uint32_t quantizedVertexCount,
		uint32_t dagNodeCount,
		uint64_t& outPaddingBytes ) {
		using namespace engine::cooker;
		outPaddingBytes = 0u;
		const uint64_t align = std::max<uint64_t>( cfg.sectionAlignmentBytes, 16u );
		uint64_t chunkTableOffset = 0u;
		(void)detail::checkedAlignUpU64( sizeof( OrckV2BundleHeader ), align, chunkTableOffset );
		outPaddingBytes += ( chunkTableOffset - sizeof( OrckV2BundleHeader ) );

		const uint64_t chunkTableBytes = uint64_t( chunks.size() ) * sizeof( CookedStreamChunkHeader );
		uint64_t tableEnd = 0u;
		uint64_t payloadOffset = 0u;
		(void)detail::checkedAddU64( chunkTableOffset, chunkTableBytes, tableEnd );
		(void)detail::checkedAlignUpU64( tableEnd, align, payloadOffset );
		outPaddingBytes += ( payloadOffset - tableEnd );

		std::vector<CookedStreamChunkHeader> headers( chunks.size() );
		uint64_t cursor = payloadOffset;
		for ( size_t i = 0u; i < chunks.size(); ++i ) {
			const auto& src = chunks[i];
			uint64_t alignedCursor = 0u;
			(void)detail::checkedAlignUpU64( cursor, align, alignedCursor );
			outPaddingBytes += ( alignedCursor - cursor );
			cursor = alignedCursor;

			CookedStreamChunkHeader ch{};
			ch.chunkMagic = kCookedStreamChunkMagic;
			ch.codec = static_cast<uint32_t>( kChunkUncompressed );
			ch.uncompressedBytes = static_cast<uint32_t>( src.payload.size() );
			ch.compressedBytes = static_cast<uint32_t>( src.payload.size() );
			ch.fileOffset = cursor;
			ch.crc32 = engine::core::fastCrc32( src.payload );
			ch.mipOrLodLevel = src.mipOrLodLevel;
			ch.flags = static_cast<uint16_t>( src.flags | kChunkFlagMtlIoReady );
			const auto sha = engine::persistence::frontier::Sha256::hash( src.payload );
			std::memcpy( ch.contentSha256Prefix, sha.data(), sizeof( ch.contentSha256Prefix ) );
			headers[i] = ch;

			cursor += uint64_t( src.payload.size() );
		}

		uint64_t totalBytes = 0u;
		(void)detail::checkedAlignUpU64( cursor, align, totalBytes );
		outPaddingBytes += ( totalBytes - cursor );

		OrckV2BundleHeader hdr{};
		hdr.magic = kOrckV2Magic;
		hdr.version = kOrckV2Version;
		hdr.schemaVersion = kOrckV2SchemaVersion;
		hdr.flags = kOrraCookFlagLittleEndianArm64;
		hdr.totalBytes = totalBytes;
		for ( uint8_t b = 0u; b < 16u; ++b ) {
			hdr.bundleUuid[b] = static_cast<uint8_t>( 0xC0u + b );
		}
		hdr.chunkCount = static_cast<uint32_t>( headers.size() );
		hdr.meshletV2Count = meshletV2Count;
		hdr.quantizedVertexCount = quantizedVertexCount;
		hdr.dagNodeCount = dagNodeCount;
		hdr.textureCodec = static_cast<uint32_t>( texCodec );
		hdr.chunkCompressionCodec = static_cast<uint32_t>( kChunkUncompressed );
		hdr.chunkTableOffset = chunkTableOffset;
		hdr.payloadOffset = payloadOffset;
		hdr.v1CompatOffset = 0u;
		hdr.v1CompatBytes = 0u;
		const std::span<const uint8_t> tableSpan(
			reinterpret_cast<const uint8_t*>( headers.data() ),
			headers.size() * sizeof( CookedStreamChunkHeader ) );
		hdr.headerCrc32 = detail::computeOrckV2HeaderCrc( hdr, tableSpan );

		std::vector<uint8_t> bundle( static_cast<size_t>( totalBytes ), 0u );
		std::memcpy( bundle.data(), &hdr, sizeof( hdr ) );
		if ( !headers.empty() ) {
			std::memcpy( bundle.data() + chunkTableOffset, headers.data(),
						 headers.size() * sizeof( CookedStreamChunkHeader ) );
		}
		for ( size_t i = 0u; i < chunks.size(); ++i ) {
			if ( !chunks[i].payload.empty() ) {
				std::memcpy( bundle.data() + headers[i].fileOffset, chunks[i].payload.data(),
							 chunks[i].payload.size() );
			}
		}
		return bundle;
	}

	void cookAll() {
		using namespace engine::cooker;
		++cookCount_;

		NativeGpuAssetCookerConfig cfg{};
		cfg.enabled = true;
		cfg.maxMeshletVertices = 64u;
		cfg.maxMeshletTriangles = static_cast<uint32_t>( std::clamp<int64_t>( maxMeshletTris_, 32, 124 ) );
		cfg.maxLodLevels = static_cast<uint32_t>( std::clamp<int64_t>( lodCount_, 1, 5 ) );
		cfg.lodSimplifyRatio = static_cast<float>( std::clamp( lodSimplifyRatio_, 0.25, 0.85 ) );
		cfg.threadWorkerBudget = 1u;
		cfg.chunkCompressionCodec = "uncompressed";
		cfg.verifyChecksumOnUnpack = true;
		cfg.enableGpuAcceleration = false;

		if ( codec_ == "astc_6x6" ) {
			cfg.astcBlockWidth = 6u;
			cfg.astcBlockHeight = 6u;
		} else if ( codec_ == "astc_8x8" ) {
			cfg.astcBlockWidth = 8u;
			cfg.astcBlockHeight = 8u;
		} else {
			cfg.astcBlockWidth = 4u;
			cfg.astcBlockHeight = 4u;
		}

		// 1. Procedural mesh -> Forsyth + QEM multi-LOD + 3D Hilbert meshlets + QuantizedVertex16 + ClusterLodDag.
		std::vector<CookVertex> vertices;
		std::vector<uint32_t> indices;
		const uint32_t subdiv = static_cast<uint32_t>( std::clamp<int64_t>( gridSubdiv_, 8, 40 ) );
		buildProceduralMesh( subdiv, vertices, indices );

		inputVertices_ = static_cast<uint32_t>( vertices.size() );
		inputTriangles_ = static_cast<uint32_t>( indices.size() / 3u );
		rawMeshBytes_ = uint64_t( vertices.size() ) * sizeof( CookVertex ) +
						uint64_t( indices.size() ) * sizeof( uint32_t );

		lodSummaries_.clear();
		lodMeshletCurve_.clear();
		lodTriCurve_.clear();
		lodErrorCurve_.clear();
		hilbertCenters_.clear();

		auto meshRes = cookMeshToMeshletsAndLodDag( vertices, indices, cfg );
		meshCookOk_ = static_cast<bool>( meshRes );

		std::vector<uint8_t> meshPayload;
		std::vector<uint8_t> dagPayload;
		uint32_t mlCount = 0u;
		uint32_t qvCount = 0u;
		uint32_t dagCount = 0u;

		if ( meshRes ) {
			const CookedMeshAssetV2& cooked = meshRes.value();
			boundsMin_ = cooked.boundsMin;
			boundsMax_ = cooked.boundsMax;
			lodLevelsOut_ = static_cast<uint32_t>( cooked.lodSpans.size() );
			totalMeshlets_ = static_cast<uint32_t>( cooked.meshlets.size() );
			dagNodeCount_ = static_cast<uint32_t>( cooked.dagNodes.size() );
			quantizedVertexCount_ = static_cast<uint32_t>( cooked.quantizedVertices.size() );
			acmrBefore_ = cooked.stats.acmrBefore;
			acmrAfter_ = cooked.stats.acmrAfter;
			cookTimeMs_ = cooked.stats.cookTimeMs;
			throughputTrisPerMs_ = cooked.stats.throughputTrisPerMs;

			mlCount = totalMeshlets_;
			qvCount = quantizedVertexCount_;
			dagCount = dagNodeCount_;

			// Quantization error audit across every LOD0 QuantizedVertex16 entry.
			double maxPosErrM = 0.0;
			double sumPosErrSq = 0.0;
			double maxNormErrDeg = 0.0;
			double maxUvErr = 0.0;
			const size_t auditCount = std::min( cooked.quantizedVertices.size(), cooked.lodVertices.size() );
			for ( size_t i = 0u; i < auditCount; ++i ) {
				const CookVertex& ref = cooked.lodVertices[i];
				const CookVertex dec = unpackQuantizedVertex16( cooked.quantizedVertices[i], cooked.boundsMin,
																cooked.boundsMax );
				const double dx = double( dec.px ) - double( ref.px );
				const double dy = double( dec.py ) - double( ref.py );
				const double dz = double( dec.pz ) - double( ref.pz );
				const double d2 = dx * dx + dy * dy + dz * dz;
				maxPosErrM = std::max( maxPosErrM, std::sqrt( d2 ) );
				sumPosErrSq += d2;

				const double dotN = std::clamp(
					double( dec.nx ) * double( ref.nx ) + double( dec.ny ) * double( ref.ny ) +
						double( dec.nz ) * double( ref.nz ),
					-1.0, 1.0 );
				const double angDeg = std::acos( dotN ) * ( 180.0 / 3.14159265358979323846 );
				maxNormErrDeg = std::max( maxNormErrDeg, angDeg );

				maxUvErr = std::max( maxUvErr, std::max( std::fabs( double( dec.u ) - double( ref.u ) ),
														 std::fabs( double( dec.v ) - double( ref.v ) ) ) );
			}
			maxQuantPosErrorMm_ = maxPosErrM * 1000.0;
			rmsQuantPosErrorMm_ =
				( auditCount > 0u ) ? ( std::sqrt( sumPosErrSq / double( auditCount ) ) * 1000.0 ) : 0.0;
			maxQuantNormalErrorDeg_ = maxNormErrDeg;
			maxQuantUvError_ = maxUvErr;

			for ( const CookedLodLevelSpan& span : cooked.lodSpans ) {
				lodSummaries_.push_back( LodSummary{ span.lodLevel, span.meshletCount, span.vertexCount,
													 span.triangleCount, span.maxGeometricErrorM } );
				lodMeshletCurve_.push_back( { double( span.lodLevel ), double( span.meshletCount ) } );
				lodTriCurve_.push_back( { double( span.lodLevel ), double( span.triangleCount ) * 0.1 } );
				lodErrorCurve_.push_back( { double( span.lodLevel ), double( span.maxGeometricErrorM ) * 1000.0 } );
			}

			if ( !cooked.lodSpans.empty() ) {
				const CookedLodLevelSpan& lod0 = cooked.lodSpans.front();
				const uint32_t cap = std::min<uint32_t>( lod0.meshletCount, 128u );
				hilbertCenters_.reserve( cap );
				for ( uint32_t i = 0u; i < cap; ++i ) {
					const CookedMeshletV2& ml = cooked.meshlets[lod0.firstMeshlet + i];
					hilbertCenters_.push_back( { double( ml.boundCenter[0] ), double( ml.boundCenter[1] ) } );
				}
			}

			// Serialize meshlet + quantized vertex payload and DAG payload for ORCK v2 bundle.
			const size_t qvBytes = cooked.quantizedVertices.size() * sizeof( QuantizedVertex16 );
			const size_t viBytes = cooked.meshletVertexIndices.size() * sizeof( uint32_t );
			const size_t piBytes = cooked.meshletPrimIndices.size();
			const size_t mlBytes = cooked.meshlets.size() * sizeof( CookedMeshletV2 );
			meshPayload.resize( qvBytes + viBytes + piBytes + mlBytes );
			size_t off = 0u;
			if ( qvBytes > 0u ) {
				std::memcpy( meshPayload.data() + off, cooked.quantizedVertices.data(), qvBytes );
				off += qvBytes;
			}
			if ( viBytes > 0u ) {
				std::memcpy( meshPayload.data() + off, cooked.meshletVertexIndices.data(), viBytes );
				off += viBytes;
			}
			if ( piBytes > 0u ) {
				std::memcpy( meshPayload.data() + off, cooked.meshletPrimIndices.data(), piBytes );
				off += piBytes;
			}
			if ( mlBytes > 0u ) {
				std::memcpy( meshPayload.data() + off, cooked.meshlets.data(), mlBytes );
			}

			const size_t dagBytes = cooked.dagNodes.size() * sizeof( engine::world::ClusterDagNode );
			dagPayload.resize( dagBytes );
			if ( dagBytes > 0u ) {
				std::memcpy( dagPayload.data(), cooked.dagNodes.data(), dagBytes );
			}

			cookedMeshBytes_ = uint64_t( meshPayload.size() + dagPayload.size() );
			vertexCompressionRatio_ = double( sizeof( CookVertex ) ) / double( sizeof( QuantizedVertex16 ) );
			meshCompressionRatio_ =
				( cookedMeshBytes_ > 0u ) ? ( double( rawMeshBytes_ ) / double( cookedMeshBytes_ ) ) : 0.0;
		} else {
			lodLevelsOut_ = 0u;
			totalMeshlets_ = 0u;
			dagNodeCount_ = 0u;
			quantizedVertexCount_ = 0u;
			cookedMeshBytes_ = 0u;
			vertexCompressionRatio_ = 0.0;
			meshCompressionRatio_ = 0.0;
		}

		// 2. Procedural RGBA texture -> Kaiser mip pyramid -> ASTC/BC7 CPU encode & decode roundtrip.
		const uint32_t dim0 = static_cast<uint32_t>( std::clamp<int64_t>( textureSize_, 32, 128 ) );
		std::vector<uint8_t> mip0;
		buildProceduralTexture( dim0, alphaOpacity_, mip0 );
		const uint32_t dim1 = std::max<uint32_t>( 4u, dim0 / 2u );
		const uint32_t dim2 = std::max<uint32_t>( 4u, dim1 / 2u );
		const std::vector<uint8_t> mip1 =
			cookKaiserMipDownsampleCpu( mip0, dim0, dim0, dim1, dim1, cfg.kaiserAlpha, cfg.kaiserRadius, false );
		const std::vector<uint8_t> mip2 =
			cookKaiserMipDownsampleCpu( mip1, dim1, dim1, dim2, dim2, cfg.kaiserAlpha, cfg.kaiserRadius, false );

		mipCount_ = 3u;
		rawTextureBytes_ = uint64_t( mip0.size() + mip1.size() + mip2.size() );
		usesRgbaAlphaMode_ = ( alphaOpacity_ < 0.999 ) || ( codec_ == "bc7_mode6" );

		// Cross-codec sweep on Mip 0 for direct rate-distortion comparison.
		const std::array<std::string, 4> allCodecs = { "astc_4x4", "astc_6x6", "astc_8x8", "bc7_mode6" };
		codecSweep_.clear();
		codecRgbaPsnrCurve_.clear();
		codecRgbPsnrCurve_.clear();
		codecRatioCurve_.clear();

		std::vector<uint8_t> selectedMip0Enc;
		std::vector<uint8_t> selectedMip1Enc;
		std::vector<uint8_t> selectedMip2Enc;
		textureCookOk_ = false;

		for ( size_t ci = 0u; ci < allCodecs.size(); ++ci ) {
			std::vector<uint8_t> enc0;
			std::vector<uint8_t> dec0;
			if ( !encodeAndDecodeCodecCpu( allCodecs[ci], mip0, dim0, dim0, enc0, dec0 ) ) {
				continue;
			}
			const PsnrMetrics pm = computePsnrMetricsCpu( mip0, dec0 );
			const double ratio = enc0.empty() ? 0.0 : ( double( mip0.size() ) / double( enc0.size() ) );
			codecSweep_.push_back( CodecEval{ allCodecs[ci], uint64_t( enc0.size() ), ratio, pm.rgbDb, pm.rgbaDb,
											  pm.alphaDb, pm.maxAlphaErr, pm.meanAlphaErr } );
			codecRgbaPsnrCurve_.push_back( { double( ci ), pm.rgbaDb } );
			codecRgbPsnrCurve_.push_back( { double( ci ), pm.rgbDb } );
			codecRatioCurve_.push_back( { double( ci ), ratio } );

			if ( allCodecs[ci] == codec_ ) {
				selectedMip0Enc = std::move( enc0 );
				psnrRgbDb_ = pm.rgbDb;
				psnrRgbaDb_ = pm.rgbaDb;
				psnrAlphaDb_ = pm.alphaDb;
				maxAlphaError_ = pm.maxAlphaErr;
				meanAlphaError_ = pm.meanAlphaErr;
				std::vector<uint8_t> dec1, dec2;
				const bool ok1 = encodeAndDecodeCodecCpu( codec_, mip1, dim1, dim1, selectedMip1Enc, dec1 );
				const bool ok2 = encodeAndDecodeCodecCpu( codec_, mip2, dim2, dim2, selectedMip2Enc, dec2 );
				textureCookOk_ = ok1 && ok2;
			}
		}

		cookedTextureBytes_ =
			uint64_t( selectedMip0Enc.size() + selectedMip1Enc.size() + selectedMip2Enc.size() );
		textureCompressionRatio_ =
			( cookedTextureBytes_ > 0u ) ? ( double( rawTextureBytes_ ) / double( cookedTextureBytes_ ) ) : 0.0;

		// 3. Assemble ORCK v2 bundle & validate via Engine's inspectOrckBundleVersion + OrckV2StreamBundleView::open.
		std::vector<StreamChunkInput> chunkInputs;
		chunkInputs.push_back( StreamChunkInput{ meshPayload, 0u, kChunkFlagMeshletStream } );
		chunkInputs.push_back( StreamChunkInput{ dagPayload, 0u, kChunkFlagLodDag } );
		chunkInputs.push_back( StreamChunkInput{ selectedMip0Enc, 0u, kChunkFlagTextureMip } );
		chunkInputs.push_back( StreamChunkInput{ selectedMip1Enc, 1u, kChunkFlagTextureMip } );
		chunkInputs.push_back( StreamChunkInput{ selectedMip2Enc, 2u, kChunkFlagTextureMip } );

		uint64_t paddingBytes = 0u;
		const std::vector<uint8_t> bundle = packUncompressedOrckV2Bundle(
			chunkInputs, cfg, resolveCodecEnum( codec_ ), mlCount, qvCount, dagCount, paddingBytes );

		const auto verRes = inspectOrckBundleVersion( bundle );
		orckVersion_ = verRes ? verRes.value() : 0u;
		const auto viewRes = OrckV2StreamBundleView::open( bundle, cfg );
		orckViewValid_ = static_cast<bool>( viewRes );
		orckChunkCount_ = viewRes ? viewRes.value().chunkCount() : 0u;
		orckHeaderBytes_ = sizeof( OrckV2BundleHeader );
		orckChunkTableBytes_ = uint64_t( chunkInputs.size() ) * sizeof( CookedStreamChunkHeader );
		orckMeshPayloadBytes_ = uint64_t( meshPayload.size() );
		orckDagPayloadBytes_ = uint64_t( dagPayload.size() );
		orckTexturePayloadBytes_ = cookedTextureBytes_;
		orckAlignmentPaddingBytes_ = paddingBytes;
		orckTotalBytes_ = uint64_t( bundle.size() );
	}

	// Settings
	int64_t gridSubdiv_ = 18;
	int64_t lodCount_ = 4;
	double alphaOpacity_ = 0.65;
	std::string codec_ = "astc_4x4";
	int64_t maxMeshletTris_ = 64;
	double lodSimplifyRatio_ = 0.48;
	int64_t textureSize_ = 64;

	// State & Telemetry
	uint64_t cookCount_ = 0u;
	bool meshCookOk_ = false;
	bool textureCookOk_ = false;
	bool orckViewValid_ = false;
	uint32_t orckVersion_ = 0u;

	uint32_t inputVertices_ = 0u;
	uint32_t inputTriangles_ = 0u;
	uint32_t lodLevelsOut_ = 0u;
	uint32_t totalMeshlets_ = 0u;
	uint32_t dagNodeCount_ = 0u;
	uint32_t quantizedVertexCount_ = 0u;
	double acmrBefore_ = 0.0;
	double acmrAfter_ = 0.0;
	uint64_t rawMeshBytes_ = 0u;
	uint64_t cookedMeshBytes_ = 0u;
	double vertexCompressionRatio_ = 0.0;
	double meshCompressionRatio_ = 0.0;
	double cookTimeMs_ = 0.0;
	double throughputTrisPerMs_ = 0.0;
	double maxQuantPosErrorMm_ = 0.0;
	double rmsQuantPosErrorMm_ = 0.0;
	double maxQuantNormalErrorDeg_ = 0.0;
	double maxQuantUvError_ = 0.0;

	uint32_t mipCount_ = 0u;
	uint64_t rawTextureBytes_ = 0u;
	uint64_t cookedTextureBytes_ = 0u;
	double textureCompressionRatio_ = 0.0;
	bool usesRgbaAlphaMode_ = false;
	double psnrRgbDb_ = 0.0;
	double psnrRgbaDb_ = 0.0;
	double psnrAlphaDb_ = 0.0;
	uint32_t maxAlphaError_ = 0u;
	double meanAlphaError_ = 0.0;

	uint32_t orckChunkCount_ = 0u;
	uint64_t orckHeaderBytes_ = 0u;
	uint64_t orckChunkTableBytes_ = 0u;
	uint64_t orckMeshPayloadBytes_ = 0u;
	uint64_t orckDagPayloadBytes_ = 0u;
	uint64_t orckTexturePayloadBytes_ = 0u;
	uint64_t orckAlignmentPaddingBytes_ = 0u;
	uint64_t orckTotalBytes_ = 0u;

	std::array<float, 3> boundsMin_{ -4.0f, -4.0f, -1.0f };
	std::array<float, 3> boundsMax_{ 4.0f, 4.0f, 1.0f };
	std::vector<LodSummary> lodSummaries_;
	std::vector<CodecEval> codecSweep_;
	std::vector<Point> lodMeshletCurve_;
	std::vector<Point> lodTriCurve_;
	std::vector<Point> lodErrorCurve_;
	std::vector<Point> codecRgbaPsnrCurve_;
	std::vector<Point> codecRgbPsnrCurve_;
	std::vector<Point> codecRatioCurve_;
	std::vector<Point> hilbertCenters_;
};

} // namespace orra::bench
