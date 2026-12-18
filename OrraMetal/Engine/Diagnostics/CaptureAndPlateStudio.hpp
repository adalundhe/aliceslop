#pragma once
#ifndef ORRA_ENGINE_DIAGNOSTICS_CAPTURE_AND_PLATE_STUDIO_HPP_INCLUDED
#define ORRA_ENGINE_DIAGNOSTICS_CAPTURE_AND_PLATE_STUDIO_HPP_INCLUDED

// ============================================================================
// CaptureAndPlateStudio.hpp — Native Engine-Generic Capture, Side-by-Side
// Plate Comparison & Automated Visual/Motion Review Subsystem.
//
// Provides:
//   1. CaptureSessionController (pure C++20):
//      - Declarative shot planning with dry-RGB default guardrails (rejects
//        accidental wet/graded captures unless explicitly authorized).
//      - Exact rational presentation-time cadence mapper (e.g., 24 fps -> 60 fps
//        with zero drift and zero frame blending).
//      - Atomic single-previous-version (or N-version) archive rotation into
//        `Previous/` (skips rotation when staged output is byte-identical).
//      - Strict RFC 8259 JSON and Markdown comparison scorecard exporters.
//   2. MotionAndContactAuditor (pure C++20):
//      - Grounded contact slip distance (cm), floor penetration (cm),
//        joint angular velocity / snap detection (deg/frame), contralateral
//        vs ipsilateral limb phase correlation, and transition-seam adjacent-
//        frame position & velocity continuity checks.
//   3. CPU Reference Evaluators (pure C++20):
//      - `composeSideBySideCpu`, `evaluateRoiComparisonCpu`,
//        `estimateLocalTranslationCpu`, `evaluateTemporalShimmerCpu`,
//        `evaluateTemporalShimmerSequenceCpu`.
//   4. PlateComparatorGpu (`#ifdef __OBJC__`-only class, zero ABI/ODR issues):
//      - Live Apple Silicon Metal 3.1 compute runner executing
//        `plateSideBySideCompositeKernel`, `plateRoiErrorReduceKernel`, and
//        `plateTemporalShimmerKernel` directly on Metal textures.
//
// Compiles cleanly under BOTH:
//   - Pure C++20:    -x c++ -std=c++20 -Wall -Wextra -Werror
//   - Objective-C++: -x objective-c++ -std=c++20 -fobjc-arc -Wall -Wextra -Werror
//
// 100% engine-generic. Zero project-specific dependencies.
// ============================================================================

#include "Engine/Diagnostics/CaptureAndPlateStudio.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifdef __OBJC__
#import <Availability.h>
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::diagnostics::capture {

// ============================================================================
// Host RGBA32F Image Container (Exact 1:1 Layout with MTLPixelFormatRGBA32Float)
// ============================================================================

struct Rgba32fImage {
	uint32_t width = 0u;
	uint32_t height = 0u;
	std::vector<float> rgba{};

	[[nodiscard]] static Rgba32fImage create( uint32_t w, uint32_t h, float r = 0.0f, float g = 0.0f,
											  float b = 0.0f, float a = 1.0f ) {
		Rgba32fImage img{};
		img.width = w;
		img.height = h;
		const size_t pixels = static_cast<size_t>( w ) * static_cast<size_t>( h );
		img.rgba.resize( pixels * 4u );
		for ( size_t i = 0u; i < pixels; ++i ) {
			const size_t base = i * 4u;
			img.rgba[base + 0u] = r;
			img.rgba[base + 1u] = g;
			img.rgba[base + 2u] = b;
			img.rgba[base + 3u] = a;
		}
		return img;
	}

	[[nodiscard]] bool valid() const noexcept {
		return width > 0u && height > 0u &&
			   rgba.size() == ( static_cast<size_t>( width ) * static_cast<size_t>( height ) * 4u );
	}

	[[nodiscard]] size_t pixelCount() const noexcept {
		return static_cast<size_t>( width ) * static_cast<size_t>( height );
	}

	[[nodiscard]] size_t rowBytes() const noexcept {
		return static_cast<size_t>( width ) * 4u * sizeof( float );
	}

	void setPixel( uint32_t x, uint32_t y, float r, float g, float b, float a = 1.0f ) noexcept {
		if ( x >= width || y >= height ) {
			return;
		}
		const size_t base = ( static_cast<size_t>( y ) * static_cast<size_t>( width ) + x ) * 4u;
		rgba[base + 0u] = r;
		rgba[base + 1u] = g;
		rgba[base + 2u] = b;
		rgba[base + 3u] = a;
	}

	[[nodiscard]] std::array<float, 4> getPixel( uint32_t x, uint32_t y ) const noexcept {
		if ( x >= width || y >= height ) {
			return { 0.0f, 0.0f, 0.0f, 1.0f };
		}
		const size_t base = ( static_cast<size_t>( y ) * static_cast<size_t>( width ) + x ) * 4u;
		return { rgba[base + 0u], rgba[base + 1u], rgba[base + 2u], rgba[base + 3u] };
	}
};

// ============================================================================
// Internal Pure C++20 Helpers
// ============================================================================

namespace detail {

inline constexpr double kRadToDeg = 57.2957795130823208768;

[[nodiscard]] inline bool pointInRect( uint32_t x, uint32_t y, const RoiRect& r ) noexcept {
	return r.width > 0u && r.height > 0u && x >= r.x && x < ( r.x + r.width ) && y >= r.y &&
		   y < ( r.y + r.height );
}

[[nodiscard]] inline bool pointOnRectBorder( uint32_t x, uint32_t y, const RoiRect& r ) noexcept {
	if ( !pointInRect( x, y, r ) ) {
		return false;
	}
	return x == r.x || x == ( r.x + r.width - 1u ) || y == r.y || y == ( r.y + r.height - 1u );
}

[[nodiscard]] inline float readScaledLumaCpu( const Rgba32fImage& img, uint32_t x, uint32_t y,
											  uint32_t colorSpace, float valueScale ) noexcept {
	ORRA_CPS_NO_FP_CONTRACT
	const auto px = img.getPixel( x, y );
	return cpsLuma( px[0] * valueScale, px[1] * valueScale, px[2] * valueScale, colorSpace );
}

[[nodiscard]] inline float sampleScaledLumaBilinearCpu( const Rgba32fImage& img, float fx, float fy,
														uint32_t colorSpace, float valueScale ) noexcept {
	ORRA_CPS_NO_FP_CONTRACT
	if ( img.width == 0u || img.height == 0u ) {
		return 0.0f;
	}
	const float maxX = static_cast<float>( img.width - 1u );
	const float maxY = static_cast<float>( img.height - 1u );
	const float cx = cpsClampF( fx, 0.0f, maxX );
	const float cy = cpsClampF( fy, 0.0f, maxY );
	const uint32_t x0 = static_cast<uint32_t>( std::floor( cx ) );
	const uint32_t y0 = static_cast<uint32_t>( std::floor( cy ) );
	const uint32_t x1 = std::min( x0 + 1u, img.width - 1u );
	const uint32_t y1 = std::min( y0 + 1u, img.height - 1u );
	const float tx = cx - static_cast<float>( x0 );
	const float ty = cy - static_cast<float>( y0 );
	if ( tx == 0.0f && ty == 0.0f ) {
		return readScaledLumaCpu( img, x0, y0, colorSpace, valueScale );
	}
	const float l00 = readScaledLumaCpu( img, x0, y0, colorSpace, valueScale );
	const float l10 = readScaledLumaCpu( img, x1, y0, colorSpace, valueScale );
	const float l01 = readScaledLumaCpu( img, x0, y1, colorSpace, valueScale );
	const float l11 = readScaledLumaCpu( img, x1, y1, colorSpace, valueScale );
	const float top = l00 + ( ( l10 - l00 ) * tx );
	const float bot = l01 + ( ( l11 - l01 ) * tx );
	return top + ( ( bot - top ) * ty );
}

[[nodiscard]] inline std::array<float, 2> sampleLumaGradientCentralCpu( const Rgba32fImage& img, uint32_t px,
																		uint32_t py, float offX, float offY,
																		bool applyMotion, uint32_t colorSpace,
																		float valueScale ) noexcept {
	ORRA_CPS_NO_FP_CONTRACT
	if ( !applyMotion || ( offX == 0.0f && offY == 0.0f ) ) {
		const float lL = readScaledLumaCpu( img, px - 1u, py, colorSpace, valueScale );
		const float lR = readScaledLumaCpu( img, px + 1u, py, colorSpace, valueScale );
		const float lU = readScaledLumaCpu( img, px, py - 1u, colorSpace, valueScale );
		const float lD = readScaledLumaCpu( img, px, py + 1u, colorSpace, valueScale );
		return { 0.5f * ( lR - lL ), 0.5f * ( lD - lU ) };
	}
	const float fx = static_cast<float>( px ) + offX;
	const float fy = static_cast<float>( py ) + offY;
	const float lL = sampleScaledLumaBilinearCpu( img, fx - 1.0f, fy, colorSpace, valueScale );
	const float lR = sampleScaledLumaBilinearCpu( img, fx + 1.0f, fy, colorSpace, valueScale );
	const float lU = sampleScaledLumaBilinearCpu( img, fx, fy - 1.0f, colorSpace, valueScale );
	const float lD = sampleScaledLumaBilinearCpu( img, fx, fy + 1.0f, colorSpace, valueScale );
	return { 0.5f * ( lR - lL ), 0.5f * ( lD - lU ) };
}

[[nodiscard]] inline bool filesByteIdentical( const std::filesystem::path& a,
											  const std::filesystem::path& b ) {
	std::error_code ec;
	const uintmax_t sizeA = std::filesystem::file_size( a, ec );
	if ( ec ) {
		return false;
	}
	const uintmax_t sizeB = std::filesystem::file_size( b, ec );
	if ( ec || sizeA != sizeB ) {
		return false;
	}
	std::ifstream fa( a, std::ios::binary );
	std::ifstream fb( b, std::ios::binary );
	if ( !fa || !fb ) {
		return false;
	}
	std::array<char, 8192> bufA{};
	std::array<char, 8192> bufB{};
	while ( fa && fb ) {
		fa.read( bufA.data(), static_cast<std::streamsize>( bufA.size() ) );
		fb.read( bufB.data(), static_cast<std::streamsize>( bufB.size() ) );
		const std::streamsize nA = fa.gcount();
		const std::streamsize nB = fb.gcount();
		if ( nA != nB ) {
			return false;
		}
		if ( nA > 0 && std::memcmp( bufA.data(), bufB.data(), static_cast<size_t>( nA ) ) != 0 ) {
			return false;
		}
	}
	return fa.eof() && fb.eof();
}

[[nodiscard]] inline bool moveFileAtomicOrCopy( const std::filesystem::path& src,
												const std::filesystem::path& dst, std::string& outError ) {
	std::error_code ec;
	if ( dst.has_parent_path() ) {
		std::filesystem::create_directories( dst.parent_path(), ec );
		if ( ec ) {
			outError = "failed to create parent directory: " + ec.message();
			return false;
		}
	}
	std::filesystem::rename( src, dst, ec );
	if ( !ec ) {
		return true;
	}
	// Fallback for cross-device moves: stage copy next to destination, then atomic rename.
	const std::filesystem::path tempDst =
		dst.parent_path() / ( "." + dst.filename().string() + ".staging_tmp" );
	ec.clear();
	std::filesystem::copy_file( src, tempDst, std::filesystem::copy_options::overwrite_existing, ec );
	if ( ec ) {
		outError = "failed to copy staged file across filesystems: " + ec.message();
		return false;
	}
	std::filesystem::rename( tempDst, dst, ec );
	if ( ec ) {
		std::error_code cleanupEc;
		std::filesystem::remove( tempDst, cleanupEc );
		outError = "failed to finalize atomic rename: " + ec.message();
		return false;
	}
	std::error_code rmEc;
	std::filesystem::remove( src, rmEc );
	return true;
}

[[nodiscard]] inline std::string jsonEscape( std::string_view text ) {
	std::string out;
	out.reserve( text.size() + 8u );
	for ( const char ch : text ) {
		switch ( ch ) {
			case '"':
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
				if ( static_cast<unsigned char>( ch ) < 0x20u ) {
					std::ostringstream hex;
					hex << "\\u" << std::hex << std::setw( 4 ) << std::setfill( '0' )
						<< static_cast<unsigned int>( static_cast<unsigned char>( ch ) );
					out += hex.str();
				} else {
					out.push_back( ch );
				}
				break;
		}
	}
	return out;
}

[[nodiscard]] inline std::string jsonNumberOrNull( double value ) {
	if ( !std::isfinite( value ) ) {
		return "null";
	}
	std::ostringstream oss;
	oss << std::setprecision( 9 ) << value;
	return oss.str();
}

[[nodiscard]] inline bool readSourceCandidate( std::string_view relPath, std::string& out ) {
	const std::string p( relPath );
	std::ifstream f( p, std::ios::binary );
	if ( !f ) {
		f.open( std::string( "OrraMetal/" ) + p, std::ios::binary );
	}
	if ( !f ) {
		f.open( std::string( "../" ) + p, std::ios::binary );
	}
	if ( !f ) {
		return false;
	}
	out.assign( std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() );
	return true;
}

[[nodiscard]] inline double angleBetweenVectorsDeg( const Vec3f& a, const Vec3f& b ) noexcept {
	const double la = a.length();
	const double lb = b.length();
	if ( la <= 1.0e-6 || lb <= 1.0e-6 ) {
		return 0.0;
	}
	const double cosTheta = std::clamp( Vec3f::dot( a, b ) / ( la * lb ), -1.0, 1.0 );
	return std::acos( cosTheta ) * kRadToDeg;
}

[[nodiscard]] inline double chainBendAngleDeg( const JointChainSample& s ) noexcept {
	const Vec3f upper = s.rootPositionCm - s.midPositionCm;
	const Vec3f lower = s.tipPositionCm - s.midPositionCm;
	return angleBetweenVectorsDeg( upper, lower );
}

[[nodiscard]] inline double pearsonCorrelation( std::span<const double> a,
												std::span<const double> b ) noexcept {
	const size_t n = std::min( a.size(), b.size() );
	if ( n < 2u ) {
		return 0.0;
	}
	double sumA = 0.0;
	double sumB = 0.0;
	for ( size_t i = 0u; i < n; ++i ) {
		sumA += a[i];
		sumB += b[i];
	}
	const double meanA = sumA / static_cast<double>( n );
	const double meanB = sumB / static_cast<double>( n );
	double cov = 0.0;
	double varA = 0.0;
	double varB = 0.0;
	for ( size_t i = 0u; i < n; ++i ) {
		const double da = a[i] - meanA;
		const double db = b[i] - meanB;
		cov += da * db;
		varA += da * da;
		varB += db * db;
	}
	if ( varA <= 1.0e-12 || varB <= 1.0e-12 ) {
		return 0.0;
	}
	return std::clamp( cov / std::sqrt( varA * varB ), -1.0, 1.0 );
}

[[nodiscard]] inline double computeSsimFromMoments( double muL, double muR, double varL, double varR,
													double covLR, double dynamicRange, double k1,
													double k2 ) noexcept {
	const double c1 = ( k1 * dynamicRange ) * ( k1 * dynamicRange );
	const double c2 = ( k2 * dynamicRange ) * ( k2 * dynamicRange );
	const double num = ( 2.0 * muL * muR + c1 ) * ( 2.0 * covLR + c2 );
	const double den = ( muL * muL + muR * muR + c1 ) * ( varL + varR + c2 );
	if ( den <= 0.0 ) {
		return 1.0;
	}
	return std::clamp( num / den, -1.0, 1.0 );
}

} // namespace detail

// ============================================================================
// Pure C++20 Reference Implementations (1:1 Mathematical Parity with Metal 3.1)
// ============================================================================

[[nodiscard]] inline Rgba32fImage composeSideBySideCpu( const Rgba32fImage& leftRef,
														const Rgba32fImage& rightEng,
														const PlateCompositeUniforms& u ) {
	ORRA_CPS_NO_FP_CONTRACT
	if ( u.outputWidth == 0u || u.outputHeight == 0u || u.panelWidth == 0u || u.panelHeight == 0u ) {
		return {};
	}
	Rgba32fImage out = Rgba32fImage::create( u.outputWidth, u.outputHeight, 0.0f, 0.0f, 0.0f, 1.0f );
	const bool hasHeatmap = ( u.flags & kPlateFlagAmplifiedHeatmapPanel ) != 0u;
	const bool highlightRoi = ( u.flags & kPlateFlagHighlightRoiBox ) != 0u && u.loupeSourceRoi.width > 0u &&
							  u.loupeSourceRoi.height > 0u;
	const bool hasLoupe = ( u.flags & kPlateFlagRoiLoupeInset ) != 0u && u.loupeZoom >= 1u &&
						  u.loupeSourceRoi.width > 0u && u.loupeSourceRoi.height > 0u;
	const bool hasSplit = ( u.flags & kPlateFlagCenterSplitLine ) != 0u && u.splitLineWidthPx > 0u;
	const uint32_t halfLeft = u.splitLineWidthPx / 2u;
	const uint32_t halfRight = u.splitLineWidthPx - halfLeft;

	for ( uint32_t y = 0u; y < u.outputHeight; ++y ) {
		if ( y >= u.panelHeight ) {
			continue;
		}
		for ( uint32_t x = 0u; x < u.outputWidth; ++x ) {
			std::array<float, 4> col{ 0.0f, 0.0f, 0.0f, 1.0f };
			if ( x < u.panelWidth ) {
				col = leftRef.getPixel( x, y );
			} else if ( x < ( 2u * u.panelWidth ) ) {
				col = rightEng.getPixel( x - u.panelWidth, y );
			} else if ( hasHeatmap && x < ( 3u * u.panelWidth ) ) {
				const uint32_t px = x - ( 2u * u.panelWidth );
				const auto l = leftRef.getPixel( px, y );
				const auto r = rightEng.getPixel( px, y );
				const float meanAbs = ( cpsAbsF( r[0] - l[0] ) + cpsAbsF( r[1] - l[1] ) +
										cpsAbsF( r[2] - l[2] ) ) *
									  ( 1.0f / 3.0f );
				const PlateRgb3 hm =
					cpsPerceptualHeatmapRgb( cpsClampF( meanAbs * u.heatmapGain, 0.0f, 1.0f ) );
				col = { hm.r, hm.g, hm.b, 1.0f };
			}

			if ( highlightRoi && x < ( 2u * u.panelWidth ) ) {
				const uint32_t localX = ( x < u.panelWidth ) ? x : ( x - u.panelWidth );
				if ( detail::pointOnRectBorder( localX, y, u.loupeSourceRoi ) ) {
					col = { 0.15f, 0.90f, 1.0f, 1.0f };
				}
			}

			if ( hasLoupe ) {
				if ( detail::pointInRect( x, y, u.loupeDestLeft ) ) {
					if ( detail::pointOnRectBorder( x, y, u.loupeDestLeft ) ) {
						col = { u.splitLineR, u.splitLineG, u.splitLineB, u.splitLineA };
					} else {
						const uint32_t sx =
							std::min( u.loupeSourceRoi.x + ( ( x - u.loupeDestLeft.x ) / u.loupeZoom ),
									  u.panelWidth - 1u );
						const uint32_t sy =
							std::min( u.loupeSourceRoi.y + ( ( y - u.loupeDestLeft.y ) / u.loupeZoom ),
									  u.panelHeight - 1u );
						col = leftRef.getPixel( sx, sy );
					}
				} else if ( detail::pointInRect( x, y, u.loupeDestRight ) ) {
					if ( detail::pointOnRectBorder( x, y, u.loupeDestRight ) ) {
						col = { u.splitLineR, u.splitLineG, u.splitLineB, u.splitLineA };
					} else {
						const uint32_t sx =
							std::min( u.loupeSourceRoi.x + ( ( x - u.loupeDestRight.x ) / u.loupeZoom ),
									  u.panelWidth - 1u );
						const uint32_t sy =
							std::min( u.loupeSourceRoi.y + ( ( y - u.loupeDestRight.y ) / u.loupeZoom ),
									  u.panelHeight - 1u );
						col = rightEng.getPixel( sx, sy );
					}
				}
			}

			if ( hasSplit ) {
				const bool onPrimarySeam =
					( ( x + halfLeft ) >= u.panelWidth ) && ( x < ( u.panelWidth + halfRight ) );
				const bool onHeatmapSeam = hasHeatmap && ( ( x + halfLeft ) >= ( 2u * u.panelWidth ) ) &&
										   ( x < ( ( 2u * u.panelWidth ) + halfRight ) );
				if ( onPrimarySeam || onHeatmapSeam ) {
					col = { u.splitLineR, u.splitLineG, u.splitLineB, u.splitLineA };
				}
			}

			out.setPixel( x, y, col[0], col[1], col[2], col[3] );
		}
	}
	return out;
}

[[nodiscard]] inline PixelRoiMetrics
reduceRoiTilesToMetrics( std::span<const PlateRoiReduceTileResult> tiles, const RoiRect& roi,
						 const CaptureAndPlateStudioConfig& cfg, std::string_view roiName = "roi",
						 PlateColorSpace colorSpace = kPlateColorSpaceRec709, double valueScale = 1.0 ) {
	PixelRoiMetrics m{};
	m.roiName = std::string( roiName );
	m.roi = roi;
	m.colorSpace = colorSpace;
	m.valueScale = valueScale;

	double sumAbsR = 0.0;
	double sumAbsG = 0.0;
	double sumAbsB = 0.0;
	double sumAbsLuma = 0.0;
	double sumSqR = 0.0;
	double sumSqG = 0.0;
	double sumSqB = 0.0;
	double sumSqLuma = 0.0;
	double sumLR = 0.0;
	double sumLG = 0.0;
	double sumLB = 0.0;
	double sumLumaL = 0.0;
	double sumRR = 0.0;
	double sumRG = 0.0;
	double sumRB = 0.0;
	double sumLumaR = 0.0;
	double sumLumaLSq = 0.0;
	double sumLumaRSq = 0.0;
	double sumLumaLR = 0.0;
	double sharedEdgeSum = 0.0;
	double maxAbsRgb = 0.0;
	double minLumaL = std::numeric_limits<double>::infinity();
	double maxLumaL = -std::numeric_limits<double>::infinity();
	double minLumaR = std::numeric_limits<double>::infinity();
	double maxLumaR = -std::numeric_limits<double>::infinity();
	double sumSignedR = 0.0;
	double sumSignedG = 0.0;
	double sumSignedB = 0.0;
	uint64_t totalPixels = 0u;
	uint64_t exactPixels = 0u;
	uint64_t edgePixels = 0u;

	for ( const PlateRoiReduceTileResult& t : tiles ) {
		if ( t.pixelCount == 0u ) {
			continue;
		}
		sumAbsR += static_cast<double>( t.sumAbsErrR );
		sumAbsG += static_cast<double>( t.sumAbsErrG );
		sumAbsB += static_cast<double>( t.sumAbsErrB );
		sumAbsLuma += static_cast<double>( t.sumAbsErrLuma );
		sumSqR += static_cast<double>( t.sumSqErrR );
		sumSqG += static_cast<double>( t.sumSqErrG );
		sumSqB += static_cast<double>( t.sumSqErrB );
		sumSqLuma += static_cast<double>( t.sumSqErrLuma );
		sumLR += static_cast<double>( t.sumLR );
		sumLG += static_cast<double>( t.sumLG );
		sumLB += static_cast<double>( t.sumLB );
		sumLumaL += static_cast<double>( t.sumLumaL );
		sumRR += static_cast<double>( t.sumRR );
		sumRG += static_cast<double>( t.sumRG );
		sumRB += static_cast<double>( t.sumRB );
		sumLumaR += static_cast<double>( t.sumLumaR );
		sumLumaLSq += static_cast<double>( t.sumLumaLSq );
		sumLumaRSq += static_cast<double>( t.sumLumaRSq );
		sumLumaLR += static_cast<double>( t.sumLumaLR );
		sharedEdgeSum += static_cast<double>( t.sharedEdgeEnergySum );
		maxAbsRgb = std::max( maxAbsRgb, static_cast<double>( t.maxAbsErrRgb ) );
		minLumaL = std::min( minLumaL, static_cast<double>( t.minLumaL ) );
		maxLumaL = std::max( maxLumaL, static_cast<double>( t.maxLumaL ) );
		minLumaR = std::min( minLumaR, static_cast<double>( t.minLumaR ) );
		maxLumaR = std::max( maxLumaR, static_cast<double>( t.maxLumaR ) );
		sumSignedR += static_cast<double>( t.sumSignedDiffR );
		sumSignedG += static_cast<double>( t.sumSignedDiffG );
		sumSignedB += static_cast<double>( t.sumSignedDiffB );
		totalPixels += static_cast<uint64_t>( t.pixelCount );
		exactPixels += static_cast<uint64_t>( t.exactPixelCount );
		edgePixels += static_cast<uint64_t>( t.edgePixelCount );
	}

	m.pixelCount = totalPixels;
	m.exactPixelCount = exactPixels;
	if ( totalPixels == 0u ) {
		m.psnrDb = 0.0;
		m.ssim = 0.0;
		m.passed = false;
		return m;
	}

	const double invN = 1.0 / static_cast<double>( totalPixels );
	const double muL = sumLumaL * invN;
	const double muR = sumLumaR * invN;
	double varL = std::max( 0.0, ( sumLumaLSq * invN ) - ( muL * muL ) );
	double varR = std::max( 0.0, ( sumLumaRSq * invN ) - ( muR * muR ) );
	double covLR = ( sumLumaLR * invN ) - ( muL * muR );
	if ( sumSqLuma <= 0.0 ) {
		varR = varL;
		covLR = varL;
	}

	m.lumaLeft = ChannelStats{ muL, minLumaL, maxLumaL, std::sqrt( varL ) };
	m.lumaRight = ChannelStats{ muR, minLumaR, maxLumaR, std::sqrt( varR ) };
	m.rgbLeft[0].mean = sumLR * invN;
	m.rgbLeft[1].mean = sumLG * invN;
	m.rgbLeft[2].mean = sumLB * invN;
	m.rgbRight[0].mean = sumRR * invN;
	m.rgbRight[1].mean = sumRG * invN;
	m.rgbRight[2].mean = sumRB * invN;

	m.meanSignedDiffRgb = { sumSignedR * invN, sumSignedG * invN, sumSignedB * invN };
	m.maeRgb = { sumAbsR * invN, sumAbsG * invN, sumAbsB * invN };
	m.mae = ( sumAbsR + sumAbsG + sumAbsB ) / ( 3.0 * static_cast<double>( totalPixels ) );
	m.maeLuma = sumAbsLuma * invN;

	const double mseRgb = ( sumSqR + sumSqG + sumSqB ) / ( 3.0 * static_cast<double>( totalPixels ) );
	const double mseLuma = sumSqLuma * invN;
	m.rmse = std::sqrt( std::max( 0.0, mseRgb ) );
	m.rmseLuma = std::sqrt( std::max( 0.0, mseLuma ) );
	m.maxAbsDiff = maxAbsRgb;
	m.p99AbsDiff = maxAbsRgb; // Upper bound when evaluated purely from tile reductions.

	if ( mseRgb <= 0.0 ) {
		m.psnrDb = std::numeric_limits<double>::infinity();
	} else {
		const double dyn = ( valueScale > 0.0 ) ? valueScale : 1.0;
		m.psnrDb = 10.0 * std::log10( ( dyn * dyn ) / mseRgb );
	}

	const double dyn = ( valueScale > 0.0 ) ? valueScale : 1.0;
	m.ssim = ( exactPixels == totalPixels && maxAbsRgb == 0.0 )
				 ? 1.0
				 : detail::computeSsimFromMoments( muL, muR, varL, varR, covLR, dyn, cfg.ssimK1, cfg.ssimK2 );
	m.sharedEdgeEnergyRms =
		( edgePixels > 0u )
			? std::sqrt( std::max( 0.0, sharedEdgeSum / static_cast<double>( edgePixels ) ) )
			: 0.0;

	m.passed = ( m.mae <= cfg.maxMae ) && ( m.rmse <= cfg.maxRmse ) && ( m.maxAbsDiff <= cfg.maxAbsDiff ) &&
			   ( m.psnrDb >= cfg.psnrPassDb ) && ( m.ssim >= cfg.ssimPassThreshold );
	return m;
}

[[nodiscard]] inline PixelRoiMetrics evaluateRoiComparisonCpu(
	const Rgba32fImage& leftRef, const Rgba32fImage& rightEng, const RoiRect& roi,
	const CaptureAndPlateStudioConfig& cfg, std::string_view roiName = "roi",
	PlateColorSpace colorSpace = kPlateColorSpaceRec709, float valueScale = 1.0f ) {
	ORRA_CPS_NO_FP_CONTRACT
	PixelRoiMetrics m{};
	m.roiName = std::string( roiName );
	m.colorSpace = colorSpace;
	m.valueScale = static_cast<double>( valueScale );
	if ( !leftRef.valid() || !rightEng.valid() ) {
		return m;
	}
	const uint32_t commonW = std::min( leftRef.width, rightEng.width );
	const uint32_t commonH = std::min( leftRef.height, rightEng.height );
	const RoiRect clamped = roi.clamped( commonW, commonH );
	m.roi = clamped;
	if ( clamped.empty() ) {
		return m;
	}

	const uint32_t rw = clamped.width;
	const uint32_t rh = clamped.height;
	const size_t n = static_cast<size_t>( rw ) * static_cast<size_t>( rh );
	m.pixelCount = static_cast<uint64_t>( n );

	std::array<double, 3> sumL{ 0.0, 0.0, 0.0 };
	std::array<double, 3> sumR{ 0.0, 0.0, 0.0 };
	std::array<double, 3> sumLSq{ 0.0, 0.0, 0.0 };
	std::array<double, 3> sumRSq{ 0.0, 0.0, 0.0 };
	std::array<double, 3> minL{ std::numeric_limits<double>::infinity(),
								std::numeric_limits<double>::infinity(),
								std::numeric_limits<double>::infinity() };
	std::array<double, 3> maxL{ -std::numeric_limits<double>::infinity(),
								-std::numeric_limits<double>::infinity(),
								-std::numeric_limits<double>::infinity() };
	std::array<double, 3> minR{ std::numeric_limits<double>::infinity(),
								std::numeric_limits<double>::infinity(),
								std::numeric_limits<double>::infinity() };
	std::array<double, 3> maxR{ -std::numeric_limits<double>::infinity(),
								-std::numeric_limits<double>::infinity(),
								-std::numeric_limits<double>::infinity() };
	std::array<double, 3> sumAbs{ 0.0, 0.0, 0.0 };
	std::array<double, 3> sumSq{ 0.0, 0.0, 0.0 };
	std::array<double, 3> sumSigned{ 0.0, 0.0, 0.0 };

	double sumLumaL = 0.0;
	double sumLumaR = 0.0;
	double sumLumaLSq = 0.0;
	double sumLumaRSq = 0.0;
	double sumAbsLuma = 0.0;
	double sumSqLuma = 0.0;
	double minLumaL = std::numeric_limits<double>::infinity();
	double maxLumaL = -std::numeric_limits<double>::infinity();
	double minLumaR = std::numeric_limits<double>::infinity();
	double maxLumaR = -std::numeric_limits<double>::infinity();
	double maxAbsRgb = 0.0;
	double sharedEdgeSum = 0.0;
	uint64_t exactPixels = 0u;
	uint64_t edgePixels = 0u;

	std::vector<double> perPixelErr;
	perPixelErr.reserve( n );

	// 2D prefix sums for O(1) local-window SSIM evaluation.
	const size_t stride = static_cast<size_t>( rw ) + 1u;
	const size_t prefixSize = stride * ( static_cast<size_t>( rh ) + 1u );
	std::vector<double> psL( prefixSize, 0.0 );
	std::vector<double> psR( prefixSize, 0.0 );
	std::vector<double> psL2( prefixSize, 0.0 );
	std::vector<double> psR2( prefixSize, 0.0 );
	std::vector<double> psLR( prefixSize, 0.0 );

	for ( uint32_t ly = 0u; ly < rh; ++ly ) {
		const uint32_t py = clamped.y + ly;
		for ( uint32_t lx = 0u; lx < rw; ++lx ) {
			const uint32_t px = clamped.x + lx;
			const auto rawL = leftRef.getPixel( px, py );
			const auto rawR = rightEng.getPixel( px, py );

			double pixelMaxAbs = 0.0;
			double pixelSumAbs = 0.0;
			for ( size_t c = 0u; c < 3u; ++c ) {
				const double vl = static_cast<double>( rawL[c] * valueScale );
				const double vr = static_cast<double>( rawR[c] * valueScale );
				const double d = vr - vl;
				const double ad = std::abs( d );
				sumL[c] += vl;
				sumR[c] += vr;
				sumLSq[c] += vl * vl;
				sumRSq[c] += vr * vr;
				minL[c] = std::min( minL[c], vl );
				maxL[c] = std::max( maxL[c], vl );
				minR[c] = std::min( minR[c], vr );
				maxR[c] = std::max( maxR[c], vr );
				sumAbs[c] += ad;
				sumSq[c] += d * d;
				sumSigned[c] += d;
				pixelMaxAbs = std::max( pixelMaxAbs, ad );
				pixelSumAbs += ad;
			}
			maxAbsRgb = std::max( maxAbsRgb, pixelMaxAbs );
			perPixelErr.push_back( pixelSumAbs / 3.0 );
			if ( pixelMaxAbs <= 1.0e-6 ) {
				++exactPixels;
			}

			const double lumaL = static_cast<double>( cpsLuma(
				rawL[0] * valueScale, rawL[1] * valueScale, rawL[2] * valueScale, colorSpace ) );
			const double lumaR = static_cast<double>( cpsLuma(
				rawR[0] * valueScale, rawR[1] * valueScale, rawR[2] * valueScale, colorSpace ) );
			const double dLuma = lumaR - lumaL;
			sumLumaL += lumaL;
			sumLumaR += lumaR;
			sumLumaLSq += lumaL * lumaL;
			sumLumaRSq += lumaR * lumaR;
			sumAbsLuma += std::abs( dLuma );
			sumSqLuma += dLuma * dLuma;
			minLumaL = std::min( minLumaL, lumaL );
			maxLumaL = std::max( maxLumaL, lumaL );
			minLumaR = std::min( minLumaR, lumaR );
			maxLumaR = std::max( maxLumaR, lumaR );

			const size_t idx = ( static_cast<size_t>( ly ) + 1u ) * stride + ( static_cast<size_t>( lx ) + 1u );
			const size_t up = idx - stride;
			const size_t left = idx - 1u;
			const size_t diag = up - 1u;
			psL[idx] = lumaL + psL[up] + psL[left] - psL[diag];
			psR[idx] = lumaR + psR[up] + psR[left] - psR[diag];
			psL2[idx] = ( lumaL * lumaL ) + psL2[up] + psL2[left] - psL2[diag];
			psR2[idx] = ( lumaR * lumaR ) + psR2[up] + psR2[left] - psR2[diag];
			psLR[idx] = ( lumaL * lumaR ) + psLR[up] + psLR[left] - psLR[diag];

			if ( lx > 0u && ( lx + 1u ) < rw && ly > 0u && ( ly + 1u ) < rh && px > 0u &&
				 ( px + 1u ) < commonW && py > 0u && ( py + 1u ) < commonH ) {
				const auto gL = detail::sampleLumaGradientCentralCpu( leftRef, px, py, 0.0f, 0.0f, false,
																	  colorSpace, valueScale );
				const auto gR = detail::sampleLumaGradientCentralCpu( rightEng, px, py, 0.0f, 0.0f, false,
																	  colorSpace, valueScale );
				sharedEdgeSum += static_cast<double>( ( gL[0] * gR[0] ) + ( gL[1] * gR[1] ) );
				++edgePixels;
			}
		}
	}

	const double invN = 1.0 / static_cast<double>( n );
	m.exactPixelCount = exactPixels;
	for ( size_t c = 0u; c < 3u; ++c ) {
		const double meanL = sumL[c] * invN;
		const double meanR = sumR[c] * invN;
		const double varL = std::max( 0.0, ( sumLSq[c] * invN ) - ( meanL * meanL ) );
		const double varR = std::max( 0.0, ( sumRSq[c] * invN ) - ( meanR * meanR ) );
		m.rgbLeft[c] = ChannelStats{ meanL, minL[c], maxL[c], std::sqrt( varL ) };
		m.rgbRight[c] = ChannelStats{ meanR, minR[c], maxR[c], std::sqrt( varR ) };
		m.meanSignedDiffRgb[c] = sumSigned[c] * invN;
		m.maeRgb[c] = sumAbs[c] * invN;
	}

	const double muL = sumLumaL * invN;
	const double muR = sumLumaR * invN;
	const double varL = std::max( 0.0, ( sumLumaLSq * invN ) - ( muL * muL ) );
	const double varR = std::max( 0.0, ( sumLumaRSq * invN ) - ( muR * muR ) );
	m.lumaLeft = ChannelStats{ muL, minLumaL, maxLumaL, std::sqrt( varL ) };
	m.lumaRight = ChannelStats{ muR, minLumaR, maxLumaR, std::sqrt( varR ) };

	m.mae = ( sumAbs[0] + sumAbs[1] + sumAbs[2] ) / ( 3.0 * static_cast<double>( n ) );
	m.maeLuma = sumAbsLuma * invN;
	const double mseRgb = ( sumSq[0] + sumSq[1] + sumSq[2] ) / ( 3.0 * static_cast<double>( n ) );
	const double mseLuma = sumSqLuma * invN;
	m.rmse = std::sqrt( std::max( 0.0, mseRgb ) );
	m.rmseLuma = std::sqrt( std::max( 0.0, mseLuma ) );
	m.maxAbsDiff = maxAbsRgb;

	std::sort( perPixelErr.begin(), perPixelErr.end() );
	const size_t p99Idx =
		std::min( n - 1u, static_cast<size_t>( std::floor( 0.99 * static_cast<double>( n - 1u ) ) ) );
	m.p99AbsDiff = perPixelErr[p99Idx];

	const double dyn = ( valueScale > 0.0f ) ? static_cast<double>( valueScale ) : 1.0;
	if ( mseRgb <= 0.0 ) {
		m.psnrDb = std::numeric_limits<double>::infinity();
	} else {
		m.psnrDb = 10.0 * std::log10( ( dyn * dyn ) / mseRgb );
	}

	if ( exactPixels == static_cast<uint64_t>( n ) && maxAbsRgb == 0.0 ) {
		m.ssim = 1.0;
	} else {
		const uint32_t rad = std::max<uint32_t>( 1u, cfg.ssimWindowRadius );
		auto boxSum = [&]( const std::vector<double>& ps, uint32_t x0, uint32_t y0, uint32_t x1,
						   uint32_t y1 ) -> double {
			const size_t a = static_cast<size_t>( y1 ) * stride + x1;
			const size_t b = static_cast<size_t>( y0 ) * stride + x1;
			const size_t c = static_cast<size_t>( y1 ) * stride + x0;
			const size_t d = static_cast<size_t>( y0 ) * stride + x0;
			return ps[a] - ps[b] - ps[c] + ps[d];
		};
		double ssimSum = 0.0;
		for ( uint32_t ly = 0u; ly < rh; ++ly ) {
			const uint32_t y0 = ( ly > rad ) ? ( ly - rad ) : 0u;
			const uint32_t y1 = std::min( rh, ly + rad + 1u );
			for ( uint32_t lx = 0u; lx < rw; ++lx ) {
				const uint32_t x0 = ( lx > rad ) ? ( lx - rad ) : 0u;
				const uint32_t x1 = std::min( rw, lx + rad + 1u );
				const double winN = static_cast<double>( ( x1 - x0 ) * ( y1 - y0 ) );
				const double invWin = 1.0 / winN;
				const double wMuL = boxSum( psL, x0, y0, x1, y1 ) * invWin;
				const double wMuR = boxSum( psR, x0, y0, x1, y1 ) * invWin;
				const double wVarL = std::max( 0.0, boxSum( psL2, x0, y0, x1, y1 ) * invWin - wMuL * wMuL );
				const double wVarR = std::max( 0.0, boxSum( psR2, x0, y0, x1, y1 ) * invWin - wMuR * wMuR );
				const double wCov = boxSum( psLR, x0, y0, x1, y1 ) * invWin - wMuL * wMuR;
				ssimSum += detail::computeSsimFromMoments( wMuL, wMuR, wVarL, wVarR, wCov, dyn, cfg.ssimK1,
														   cfg.ssimK2 );
			}
		}
		m.ssim = ssimSum * invN;
	}

	m.sharedEdgeEnergyRms =
		( edgePixels > 0u )
			? std::sqrt( std::max( 0.0, sharedEdgeSum / static_cast<double>( edgePixels ) ) )
			: 0.0;

	m.passed = ( m.mae <= cfg.maxMae ) && ( m.rmse <= cfg.maxRmse ) &&
			   ( m.p99AbsDiff <= cfg.maxP99AbsDiff ) && ( m.maxAbsDiff <= cfg.maxAbsDiff ) &&
			   ( m.psnrDb >= cfg.psnrPassDb ) && ( m.ssim >= cfg.ssimPassThreshold );
	return m;
}

[[nodiscard]] inline std::array<float, 2>
estimateLocalTranslationCpu( const Rgba32fImage& currFrame, const Rgba32fImage& otherFrame,
							 const RoiRect& roi, PlateColorSpace colorSpace = kPlateColorSpaceRec709,
							 int32_t searchRadiusPx = 4 ) {
	if ( !currFrame.valid() || !otherFrame.valid() ) {
		return { 0.0f, 0.0f };
	}
	const uint32_t w = std::min( currFrame.width, otherFrame.width );
	const uint32_t h = std::min( currFrame.height, otherFrame.height );
	const RoiRect r = roi.clamped( w, h );
	if ( r.width < 4u || r.height < 4u ) {
		return { 0.0f, 0.0f };
	}

	// Stage 1: Coarse integer SAD search across [-searchRadiusPx, +searchRadiusPx]^2.
	int32_t bestDx = 0;
	int32_t bestDy = 0;
	double bestCost = std::numeric_limits<double>::infinity();
	const int32_t rad = std::clamp( searchRadiusPx, 0, 16 );
	for ( int32_t dy = -rad; dy <= rad; ++dy ) {
		for ( int32_t dx = -rad; dx <= rad; ++dx ) {
			double sad = 0.0;
			uint64_t count = 0u;
			for ( uint32_t ly = 1u; ly + 1u < r.height; ++ly ) {
				const int32_t oy = static_cast<int32_t>( r.y + ly ) + dy;
				if ( oy < 0 || oy >= static_cast<int32_t>( h ) ) {
					continue;
				}
				for ( uint32_t lx = 1u; lx + 1u < r.width; ++lx ) {
					const int32_t ox = static_cast<int32_t>( r.x + lx ) + dx;
					if ( ox < 0 || ox >= static_cast<int32_t>( w ) ) {
						continue;
					}
					const float lCurr =
						detail::readScaledLumaCpu( currFrame, r.x + lx, r.y + ly, colorSpace, 1.0f );
					const float lOther = detail::readScaledLumaCpu(
						otherFrame, static_cast<uint32_t>( ox ), static_cast<uint32_t>( oy ), colorSpace,
						1.0f );
					sad += std::abs( static_cast<double>( lOther - lCurr ) );
					++count;
				}
			}
			if ( count > 0u ) {
				const double meanSad = sad / static_cast<double>( count );
				if ( meanSad < bestCost ) {
					bestCost = meanSad;
					bestDx = dx;
					bestDy = dy;
				}
			}
		}
	}

	// Stage 2: 6-iteration robust Lucas-Kanade subpixel refinement around coarse shift.
	float u = static_cast<float>( bestDx );
	float v = static_cast<float>( bestDy );
	for ( int iter = 0; iter < 6; ++iter ) {
		double sxx = 1.0e-4;
		double syy = 1.0e-4;
		double sxy = 0.0;
		double sex = 0.0;
		double sey = 0.0;
		for ( uint32_t ly = 1u; ly + 1u < r.height; ++ly ) {
			const uint32_t py = r.y + ly;
			for ( uint32_t lx = 1u; lx + 1u < r.width; ++lx ) {
				const uint32_t px = r.x + lx;
				const float lCurr = detail::readScaledLumaCpu( currFrame, px, py, colorSpace, 1.0f );
				const float lOther = detail::sampleScaledLumaBilinearCpu(
					otherFrame, static_cast<float>( px ) + u, static_cast<float>( py ) + v, colorSpace,
					1.0f );
				const auto gCurr = detail::sampleLumaGradientCentralCpu( currFrame, px, py, 0.0f, 0.0f, false,
																		 colorSpace, 1.0f );
				const auto gOther =
					detail::sampleLumaGradientCentralCpu( otherFrame, px, py, u, v, true, colorSpace, 1.0f );
				const double gx = 0.5 * static_cast<double>( gCurr[0] + gOther[0] );
				const double gy = 0.5 * static_cast<double>( gCurr[1] + gOther[1] );
				const double err = static_cast<double>( lOther - lCurr );
				const double weight = 1.0 / ( 1.0 + ( err / 0.05 ) * ( err / 0.05 ) );
				sxx += weight * gx * gx;
				syy += weight * gy * gy;
				sxy += weight * gx * gy;
				sex += weight * gx * err;
				sey += weight * gy * err;
			}
		}
		const double det = ( sxx * syy ) - ( sxy * sxy );
		if ( std::abs( det ) <= 1.0e-12 ) {
			break;
		}
		const double du = std::clamp( ( ( sxy * sey ) - ( syy * sex ) ) / det, -1.0, 1.0 );
		const double dv = std::clamp( ( ( sxy * sex ) - ( sxx * sey ) ) / det, -1.0, 1.0 );
		u += static_cast<float>( du );
		v += static_cast<float>( dv );
		if ( ( du * du + dv * dv ) < 1.0e-6 ) {
			break;
		}
	}
	return { u, v };
}

[[nodiscard]] inline TemporalShimmerReport
reduceShimmerTilesToReport( std::span<const PlateTemporalShimmerTileResult> tiles,
							const PlateTemporalShimmerUniforms& u, const CaptureAndPlateStudioConfig& cfg,
							std::string_view roiName = "roi" ) {
	TemporalShimmerReport rep{};
	rep.roiName = std::string( roiName );
	rep.roi = u.roi;
	rep.colorSpace = static_cast<PlateColorSpace>( u.colorSpace );
	rep.valueScale = static_cast<double>( u.valueScale );
	rep.estimatedPrevMotionPx = { u.prevMotionOffsetX, u.prevMotionOffsetY };
	rep.estimatedNextMotionPx = { u.nextMotionOffsetX, u.nextMotionOffsetY };

	double sumShimmer = 0.0;
	double maxShimmer = 0.0;
	double sumAligned = 0.0;
	double sumRaw = 0.0;
	double sumEdge = 0.0;
	double sumLuma = 0.0;
	double minLuma = std::numeric_limits<double>::infinity();
	double maxLuma = -std::numeric_limits<double>::infinity();
	uint64_t totalPixels = 0u;
	uint64_t edgePixels = 0u;

	for ( const PlateTemporalShimmerTileResult& t : tiles ) {
		if ( t.pixelCount == 0u ) {
			continue;
		}
		sumShimmer += static_cast<double>( t.sumShimmer );
		maxShimmer = std::max( maxShimmer, static_cast<double>( t.maxShimmer ) );
		sumAligned += static_cast<double>( t.sumAlignedDiff );
		sumRaw += static_cast<double>( t.sumRawDiff );
		sumEdge += static_cast<double>( t.sumSharedEdgeEnergy );
		sumLuma += static_cast<double>( t.sumLuma );
		minLuma = std::min( minLuma, static_cast<double>( t.minLuma ) );
		maxLuma = std::max( maxLuma, static_cast<double>( t.maxLuma ) );
		totalPixels += static_cast<uint64_t>( t.pixelCount );
		edgePixels += static_cast<uint64_t>( t.edgePixelCount );
	}

	rep.pixelCount = totalPixels;
	if ( totalPixels == 0u ) {
		rep.passed = false;
		return rep;
	}
	rep.frameTriplesEvaluated = 1u;
	const double invN = 1.0 / static_cast<double>( totalPixels );
	rep.meanLuma = sumLuma * invN;
	rep.minLuma = minLuma;
	rep.maxLuma = maxLuma;
	rep.meanRawFrameDiff = sumRaw * invN;
	rep.meanAlignedFrameDiff = sumAligned * invN;
	rep.meanShimmer = sumShimmer * invN;
	rep.maxShimmer = maxShimmer;
	rep.sharedEdgeEnergyRms =
		( edgePixels > 0u ) ? std::sqrt( std::max( 0.0, sumEdge / static_cast<double>( edgePixels ) ) ) : 0.0;

	rep.passed = ( rep.meanShimmer <= cfg.maxTemporalFlickerIndex ) &&
				 ( edgePixels == 0u || rep.sharedEdgeEnergyRms >= cfg.minSharedEdgeEnergy ||
				   ( maxLuma - minLuma ) <= 1.0e-5 );
	return rep;
}

[[nodiscard]] inline TemporalShimmerReport
evaluateTemporalShimmerCpu( const Rgba32fImage& prevFrame, const Rgba32fImage& currFrame,
							const Rgba32fImage& nextFrame, const PlateTemporalShimmerUniforms& u,
							const CaptureAndPlateStudioConfig& cfg, std::string_view roiName = "roi" ) {
	ORRA_CPS_NO_FP_CONTRACT
	if ( !prevFrame.valid() || !currFrame.valid() || !nextFrame.valid() ) {
		TemporalShimmerReport empty{};
		empty.roiName = std::string( roiName );
		return empty;
	}
	const uint32_t w = std::min( { prevFrame.width, currFrame.width, nextFrame.width, u.imageWidth } );
	const uint32_t h = std::min( { prevFrame.height, currFrame.height, nextFrame.height, u.imageHeight } );
	const RoiRect clamped = u.roi.clamped( w, h );
	if ( clamped.empty() ) {
		TemporalShimmerReport empty{};
		empty.roiName = std::string( roiName );
		return empty;
	}

	const bool applyMotion = ( u.flags & kShimmerFlagApplyMotionOffset ) != 0u;
	PlateTemporalShimmerTileResult acc{};

	double sumShimmer = 0.0;
	double maxShimmer = 0.0;
	double sumAligned = 0.0;
	double sumRaw = 0.0;
	double sumEdge = 0.0;
	double sumLuma = 0.0;
	double minLuma = std::numeric_limits<double>::infinity();
	double maxLuma = -std::numeric_limits<double>::infinity();
	uint64_t pixels = 0u;
	uint64_t edgePixels = 0u;

	for ( uint32_t ly = 0u; ly < clamped.height; ++ly ) {
		const uint32_t py = clamped.y + ly;
		for ( uint32_t lx = 0u; lx < clamped.width; ++lx ) {
			const uint32_t px = clamped.x + lx;
			const float lumaCurr =
				detail::readScaledLumaCpu( currFrame, px, py, u.colorSpace, u.valueScale );
			const float lumaNextRaw =
				detail::readScaledLumaCpu( nextFrame, px, py, u.colorSpace, u.valueScale );

			float lumaPrev = 0.0f;
			float lumaNext = 0.0f;
			if ( !applyMotion || ( u.prevMotionOffsetX == 0.0f && u.prevMotionOffsetY == 0.0f ) ) {
				lumaPrev = detail::readScaledLumaCpu( prevFrame, px, py, u.colorSpace, u.valueScale );
			} else {
				lumaPrev = detail::sampleScaledLumaBilinearCpu(
					prevFrame, static_cast<float>( px ) + u.prevMotionOffsetX,
					static_cast<float>( py ) + u.prevMotionOffsetY, u.colorSpace, u.valueScale );
			}
			if ( !applyMotion || ( u.nextMotionOffsetX == 0.0f && u.nextMotionOffsetY == 0.0f ) ) {
				lumaNext = lumaNextRaw;
			} else {
				lumaNext = detail::sampleScaledLumaBilinearCpu(
					nextFrame, static_cast<float>( px ) + u.nextMotionOffsetX,
					static_cast<float>( py ) + u.nextMotionOffsetY, u.colorSpace, u.valueScale );
			}

			const float secondDiff = ( lumaPrev - ( 2.0f * lumaCurr ) ) + lumaNext;
			const float shimmer = cpsAbsF( secondDiff ) * kInvSqrt6F;
			const float alignedDiff = cpsAbsF( lumaNext - lumaCurr );
			const float rawDiff = cpsAbsF( lumaNextRaw - lumaCurr );

			sumShimmer += static_cast<double>( shimmer );
			maxShimmer = std::max( maxShimmer, static_cast<double>( shimmer ) );
			sumAligned += static_cast<double>( alignedDiff );
			sumRaw += static_cast<double>( rawDiff );
			sumLuma += static_cast<double>( lumaCurr );
			minLuma = std::min( minLuma, static_cast<double>( lumaCurr ) );
			maxLuma = std::max( maxLuma, static_cast<double>( lumaCurr ) );
			++pixels;

			if ( lx > 0u && ( lx + 1u ) < clamped.width && ly > 0u && ( ly + 1u ) < clamped.height &&
				 px > 0u && ( px + 1u ) < w && py > 0u && ( py + 1u ) < h ) {
				const auto gPrev = detail::sampleLumaGradientCentralCpu(
					prevFrame, px, py, u.prevMotionOffsetX, u.prevMotionOffsetY, applyMotion, u.colorSpace,
					u.valueScale );
				const auto gCurr = detail::sampleLumaGradientCentralCpu(
					currFrame, px, py, 0.0f, 0.0f, false, u.colorSpace, u.valueScale );
				const auto gNext = detail::sampleLumaGradientCentralCpu(
					nextFrame, px, py, u.nextMotionOffsetX, u.nextMotionOffsetY, applyMotion, u.colorSpace,
					u.valueScale );
				const double corrPC = static_cast<double>( ( gPrev[0] * gCurr[0] ) + ( gPrev[1] * gCurr[1] ) );
				const double corrCN = static_cast<double>( ( gCurr[0] * gNext[0] ) + ( gCurr[1] * gNext[1] ) );
				sumEdge += 0.5 * ( corrPC + corrCN );
				++edgePixels;
			}
		}
	}

	acc.sumShimmer = static_cast<float>( sumShimmer );
	acc.maxShimmer = static_cast<float>( maxShimmer );
	acc.sumAlignedDiff = static_cast<float>( sumAligned );
	acc.sumRawDiff = static_cast<float>( sumRaw );
	acc.sumSharedEdgeEnergy = static_cast<float>( sumEdge );
	acc.sumLuma = static_cast<float>( sumLuma );
	acc.minLuma = static_cast<float>( minLuma );
	acc.maxLuma = static_cast<float>( maxLuma );
	acc.pixelCount = static_cast<uint32_t>( pixels );
	acc.edgePixelCount = static_cast<uint32_t>( edgePixels );

	PlateTemporalShimmerUniforms normalizedU = u;
	normalizedU.roi = clamped;
	std::array<PlateTemporalShimmerTileResult, 1> singleTile{ acc };
	return reduceShimmerTilesToReport( singleTile, normalizedU, cfg, roiName );
}

[[nodiscard]] inline TemporalShimmerReport evaluateTemporalShimmerSequenceCpu(
	std::span<const Rgba32fImage> frames, const RoiRect& roi, const CaptureAndPlateStudioConfig& cfg,
	bool estimateMotion = false, std::string_view roiName = "roi",
	PlateColorSpace colorSpace = kPlateColorSpaceRec709, float valueScale = 1.0f ) {
	TemporalShimmerReport agg{};
	agg.roiName = std::string( roiName );
	agg.roi = roi;
	agg.colorSpace = colorSpace;
	agg.valueScale = static_cast<double>( valueScale );
	if ( frames.size() < 3u ) {
		return agg;
	}

	double sumMeanLuma = 0.0;
	double sumRawDiff = 0.0;
	double sumAlignedDiff = 0.0;
	double sumMeanShimmer = 0.0;
	double sumEdgeEnergySq = 0.0;
	double peakShimmer = 0.0;
	double minLuma = std::numeric_limits<double>::infinity();
	double maxLuma = -std::numeric_limits<double>::infinity();
	uint32_t triples = 0u;

	for ( size_t i = 1u; ( i + 1u ) < frames.size(); ++i ) {
		PlateTemporalShimmerUniforms u{};
		u.imageWidth = frames[i].width;
		u.imageHeight = frames[i].height;
		u.colorSpace = colorSpace;
		u.roi = roi.clamped( frames[i].width, frames[i].height );
		u.valueScale = valueScale;
		if ( estimateMotion ) {
			const auto prevOff = estimateLocalTranslationCpu( frames[i], frames[i - 1u], u.roi, colorSpace );
			const auto nextOff = estimateLocalTranslationCpu( frames[i], frames[i + 1u], u.roi, colorSpace );
			u.flags = kShimmerFlagApplyMotionOffset;
			u.prevMotionOffsetX = prevOff[0];
			u.prevMotionOffsetY = prevOff[1];
			u.nextMotionOffsetX = nextOff[0];
			u.nextMotionOffsetY = nextOff[1];
			agg.estimatedPrevMotionPx = prevOff;
			agg.estimatedNextMotionPx = nextOff;
		}
		const TemporalShimmerReport r =
			evaluateTemporalShimmerCpu( frames[i - 1u], frames[i], frames[i + 1u], u, cfg, roiName );
		if ( r.pixelCount == 0u ) {
			continue;
		}
		sumMeanLuma += r.meanLuma;
		sumRawDiff += r.meanRawFrameDiff;
		sumAlignedDiff += r.meanAlignedFrameDiff;
		sumMeanShimmer += r.meanShimmer;
		sumEdgeEnergySq += r.sharedEdgeEnergyRms * r.sharedEdgeEnergyRms;
		peakShimmer = std::max( peakShimmer, r.maxShimmer );
		minLuma = std::min( minLuma, r.minLuma );
		maxLuma = std::max( maxLuma, r.maxLuma );
		agg.pixelCount += r.pixelCount;
		++triples;
	}

	if ( triples == 0u ) {
		return agg;
	}
	const double invT = 1.0 / static_cast<double>( triples );
	agg.frameTriplesEvaluated = triples;
	agg.meanLuma = sumMeanLuma * invT;
	agg.minLuma = minLuma;
	agg.maxLuma = maxLuma;
	agg.meanRawFrameDiff = sumRawDiff * invT;
	agg.meanAlignedFrameDiff = sumAlignedDiff * invT;
	agg.meanShimmer = sumMeanShimmer * invT;
	agg.maxShimmer = peakShimmer;
	agg.sharedEdgeEnergyRms = std::sqrt( std::max( 0.0, sumEdgeEnergySq * invT ) );
	agg.passed = ( agg.meanShimmer <= cfg.maxTemporalFlickerIndex ) &&
				 ( agg.sharedEdgeEnergyRms >= cfg.minSharedEdgeEnergy || ( maxLuma - minLuma ) <= 1.0e-5 );
	return agg;
}

// ============================================================================
// Pure C++20 CaptureSessionController
// ============================================================================

struct CaptureShotPlan {
	CaptureShotSpec spec{};
	PlateCadenceMapper cadenceMapper{};
	uint32_t plannedOutputFrames = 0u;
	std::vector<PlateCadenceEntry> cadenceSchedule{};
	std::vector<NamedRoiCrop> paddedRoiCrops{};
	PlateCompositeUniforms compositeTemplate{};
};

class CaptureSessionController {
public:
	explicit CaptureSessionController( CaptureAndPlateStudioConfig config = {} ) noexcept
		: config_( std::move( config ) ) {}

	[[nodiscard]] const CaptureAndPlateStudioConfig& config() const noexcept { return config_; }

	void setConfig( CaptureAndPlateStudioConfig config ) noexcept { config_ = std::move( config ); }

	[[nodiscard]] PlateCadenceMapper makeCadenceMapper( uint32_t referenceFps = 0u, uint32_t targetFps = 0u,
														uint32_t referenceFrameStart = 0u,
														uint32_t referenceFrameCount = 0u ) const noexcept {
		PlateCadenceMapper mapper{};
		mapper.referenceFps = ( referenceFps > 0u ) ? referenceFps : config_.referenceHoldFps;
		mapper.targetFps = ( targetFps > 0u ) ? targetFps : config_.targetFps;
		mapper.referenceFrameStart = referenceFrameStart;
		mapper.referenceFrameCount = referenceFrameCount;
		return mapper;
	}

	[[nodiscard]] CaptureStudioResult<bool>
	verifyCadenceSchedule( const PlateCadenceMapper& mapper, uint32_t outputFrameCount,
						   double* outMaxCycleSyncDriftSec = nullptr ) const {
		if ( !mapper.valid() ) {
			return captureErr<bool>( CaptureStudioStatus::CadenceError, "verifyCadenceSchedule",
									 "referenceFps and targetFps must both be > 0" );
		}
		if ( outputFrameCount == 0u ) {
			return captureErr<bool>( CaptureStudioStatus::InvalidArgument, "verifyCadenceSchedule",
									 "outputFrameCount must be > 0" );
		}
		uint32_t prevRef = mapper.mapOutputToRawReferenceIndex( 0u );
		for ( uint32_t outIdx = 0u; outIdx < outputFrameCount; ++outIdx ) {
			const PlateCadenceEntry entry = mapper.entryAt( outIdx );
			const uint32_t expectedRaw = mapper.mapOutputToRawReferenceIndex( outIdx );
			if ( entry.referenceFrameIndex != ( mapper.referenceFrameStart + expectedRaw ) ) {
				return captureErr<bool>( CaptureStudioStatus::CadenceError, "verifyCadenceSchedule",
										 "rational reference index mismatch at frame " +
											 std::to_string( outIdx ) );
			}
			if ( expectedRaw < prevRef ) {
				return captureErr<bool>( CaptureStudioStatus::CadenceError, "verifyCadenceSchedule",
										 "non-monotonic reference cadence at frame " +
											 std::to_string( outIdx ) );
			}
			prevRef = expectedRaw;
		}
		const double drift = mapper.maxCycleSyncDriftSeconds( outputFrameCount );
		if ( outMaxCycleSyncDriftSec != nullptr ) {
			*outMaxCycleSyncDriftSec = drift;
		}
		if ( !std::isfinite( drift ) || drift > 1.0e-12 ) {
			return captureErr<bool>( CaptureStudioStatus::CadenceError, "verifyCadenceSchedule",
									 "rational cycle-sync drift exceeded tolerance" );
		}
		return captureOk<bool>( true );
	}

	[[nodiscard]] CaptureStudioResult<CaptureShotPlan> planShot( const CaptureShotSpec& rawSpec ) const {
		if ( !config_.enabled ) {
			return captureErr<CaptureShotPlan>( CaptureStudioStatus::DisabledByConfig, "planShot",
												"CaptureAndPlateStudio is disabled by configuration" );
		}
		if ( rawSpec.shotName.empty() ) {
			return captureErr<CaptureShotPlan>( CaptureStudioStatus::InvalidArgument, "planShot",
												"shotName must not be empty" );
		}
		if ( rawSpec.width == 0u || rawSpec.height == 0u ) {
			return captureErr<CaptureShotPlan>( CaptureStudioStatus::InvalidArgument, "planShot",
												"shot width and height must be > 0" );
		}
		if ( !config_.isOutputFormatEnabled( rawSpec.outputFormat ) ) {
			return captureErr<CaptureShotPlan>(
				CaptureStudioStatus::PolicyRejected, rawSpec.shotName,
				std::string( "output format '" ) + std::string( captureOutputFormatName( rawSpec.outputFormat ) ) +
					"' is disabled by configuration" );
		}
		if ( !isDryUngradedColorMode( rawSpec.colorMode ) ) {
			if ( !rawSpec.explicitFixtureOverride || rawSpec.fixtureName.empty() ) {
				return captureErr<CaptureShotPlan>(
					CaptureStudioStatus::PolicyRejected, rawSpec.shotName,
					"non-dry or graded capture mode requires explicitFixtureOverride=true and a non-empty "
					"fixtureName" );
			}
			if ( config_.requireDryUngradedDefault && !config_.allowWetOrGradedFixtureOverride ) {
				return captureErr<CaptureShotPlan>(
					CaptureStudioStatus::PolicyRejected, rawSpec.shotName,
					"wet/graded fixture capture blocked by require_dry_ungraded_default policy" );
			}
		} else {
			if ( rawSpec.colorMode == CaptureColorMode::DryLinearRgb && !config_.dryRgbLinear ) {
				return captureErr<CaptureShotPlan>(
					CaptureStudioStatus::PolicyRejected, rawSpec.shotName,
					"DryLinearRgb requested while dry_rgb_linear is false in config" );
			}
			if ( ( rawSpec.colorMode == CaptureColorMode::DryDisplaySrgb ||
				   rawSpec.colorMode == CaptureColorMode::DryDisplayRec709 ) &&
				 !config_.dryRgbDisplay ) {
				return captureErr<CaptureShotPlan>(
					CaptureStudioStatus::PolicyRejected, rawSpec.shotName,
					"DryDisplay RGB requested while dry_rgb_display is false in config" );
			}
		}

		CaptureShotPlan plan{};
		plan.spec = rawSpec;
		if ( plan.spec.targetFps == 0u ) {
			plan.spec.targetFps = config_.targetFps;
		}
		if ( plan.spec.referenceFps == 0u ) {
			plan.spec.referenceFps = config_.referenceHoldFps;
		}
		plan.cadenceMapper =
			makeCadenceMapper( plan.spec.referenceFps, plan.spec.targetFps, plan.spec.referenceFrameStart,
							   plan.spec.referenceFrameCount );

		if ( plan.spec.engineFrameCount > 0u ) {
			plan.plannedOutputFrames = plan.spec.engineFrameCount;
		} else if ( plan.spec.referenceFrameCount > 0u ) {
			plan.plannedOutputFrames = plan.cadenceMapper.expectedOutputFrameCount( plan.spec.referenceFrameCount );
		} else {
			plan.plannedOutputFrames = plan.spec.targetFps;
		}
		plan.cadenceSchedule = plan.cadenceMapper.buildSchedule( plan.plannedOutputFrames );

		for ( const NamedRoiCrop& crop : plan.spec.roiCrops ) {
			if ( crop.rect.empty() || crop.rect.right() > plan.spec.width ||
				 crop.rect.bottom() > plan.spec.height ) {
				return captureErr<CaptureShotPlan>(
					CaptureStudioStatus::InvalidArgument, rawSpec.shotName,
					"ROI '" + crop.name + "' is empty or exceeds shot dimensions" );
			}
			NamedRoiCrop padded{};
			padded.name = crop.name;
			padded.rect = crop.rect.padded( config_.roiCropPaddingPx, plan.spec.width, plan.spec.height );
			plan.paddedRoiCrops.push_back( std::move( padded ) );
		}

		plan.compositeTemplate.panelWidth = plan.spec.width;
		plan.compositeTemplate.panelHeight = plan.spec.height;
		plan.compositeTemplate.outputWidth = plan.spec.width * 2u;
		plan.compositeTemplate.outputHeight = plan.spec.height;
		plan.compositeTemplate.flags = kPlateFlagCenterSplitLine |
									   ( ( plan.spec.colorMode == CaptureColorMode::DryLinearRgb )
											 ? kPlateFlagLinearInput
											 : kPlateFlagNone );
		plan.compositeTemplate.colorSpace = plan.spec.colorSpace;
		plan.compositeTemplate.splitLineWidthPx = config_.splitLineWidthPx;
		plan.compositeTemplate.loupeZoom = config_.loupeZoomFactor;
		plan.compositeTemplate.heatmapGain = config_.heatmapGain;
		return captureOk<CaptureShotPlan>( std::move( plan ) );
	}

	// Atomically publishes `stagedFile` to `destinationFile`, rotating at most
	// `config_.archivePreviousCount` prior version(s) into `Previous/` (default 1).
	[[nodiscard]] CaptureStudioResult<ArchiveRotationReceipt>
	archivePreviousOutput( const std::filesystem::path& stagedFile,
						   const std::filesystem::path& destinationFile,
						   const std::filesystem::path& archiveDirOverride = {} ) const {
		if ( stagedFile.empty() || destinationFile.empty() ) {
			return captureErr<ArchiveRotationReceipt>( CaptureStudioStatus::InvalidArgument,
													   "archivePreviousOutput",
													   "stagedFile and destinationFile must not be empty" );
		}
		std::error_code ec;
		if ( !std::filesystem::exists( stagedFile, ec ) || !std::filesystem::is_regular_file( stagedFile, ec ) ) {
			return captureErr<ArchiveRotationReceipt>( CaptureStudioStatus::IoError, "archivePreviousOutput",
													   "stagedFile does not exist: " + stagedFile.string() );
		}

		ArchiveRotationReceipt receipt{};
		receipt.publishedPath = destinationFile.string();

		const bool destExists = std::filesystem::exists( destinationFile, ec );
		if ( destExists && detail::filesByteIdentical( destinationFile, stagedFile ) ) {
			std::error_code rmEc;
			std::filesystem::remove( stagedFile, rmEc );
			receipt.skippedIdentical = true;
			return captureOk<ArchiveRotationReceipt>( std::move( receipt ) );
		}

		if ( destExists && config_.archivePreviousCount > 0u ) {
			const std::filesystem::path archiveDir =
				!archiveDirOverride.empty()
					? archiveDirOverride
					: ( destinationFile.parent_path() / config_.archiveDirectoryName );
			std::filesystem::create_directories( archiveDir, ec );
			if ( ec ) {
				return captureErr<ArchiveRotationReceipt>( CaptureStudioStatus::IoError,
														   "archivePreviousOutput",
														   "failed to create archive directory: " + ec.message() );
			}

			const std::string stem = destinationFile.stem().string();
			const std::string ext = destinationFile.extension().string();
			const std::filesystem::path primaryArchive = archiveDir / destinationFile.filename();

			if ( config_.archivePreviousCount > 1u ) {
				// Rotate older generations: .prev{k-1} -> .prev{k}, pruning beyond archivePreviousCount.
				for ( uint32_t k = config_.archivePreviousCount; k >= 2u; --k ) {
					const std::filesystem::path older =
						archiveDir / ( stem + ".prev" + std::to_string( k ) + ext );
					const std::filesystem::path newer =
						( k == 2u ) ? primaryArchive
									: ( archiveDir / ( stem + ".prev" + std::to_string( k - 1u ) + ext ) );
					if ( k == config_.archivePreviousCount && std::filesystem::exists( older, ec ) ) {
						std::filesystem::remove( older, ec );
						++receipt.prunedArchiveCount;
					}
					if ( std::filesystem::exists( newer, ec ) ) {
						std::string mvErr;
						if ( !detail::moveFileAtomicOrCopy( newer, older, mvErr ) ) {
							return captureErr<ArchiveRotationReceipt>( CaptureStudioStatus::IoError,
																	   "archivePreviousOutput", mvErr );
						}
					}
				}
			} else {
				// Strictly single-previous-version rule: prune any stale `.prev*` overflow entries.
				for ( const auto& entry : std::filesystem::directory_iterator( archiveDir, ec ) ) {
					if ( !entry.is_regular_file() ) {
						continue;
					}
					const std::string fn = entry.path().filename().string();
					const std::string prefix = stem + ".prev";
					if ( fn.starts_with( prefix ) && fn.ends_with( ext ) ) {
						std::error_code rmEc;
						std::filesystem::remove( entry.path(), rmEc );
						++receipt.prunedArchiveCount;
					}
				}
			}

			std::string archiveErr;
			if ( !detail::moveFileAtomicOrCopy( destinationFile, primaryArchive, archiveErr ) ) {
				return captureErr<ArchiveRotationReceipt>( CaptureStudioStatus::IoError,
														   "archivePreviousOutput", archiveErr );
			}
			receipt.rotatedExisting = true;
			receipt.archivedPreviousPath = primaryArchive.string();
		}

		std::string publishErr;
		if ( !detail::moveFileAtomicOrCopy( stagedFile, destinationFile, publishErr ) ) {
			return captureErr<ArchiveRotationReceipt>( CaptureStudioStatus::IoError, "archivePreviousOutput",
													   publishErr );
		}
		return captureOk<ArchiveRotationReceipt>( std::move( receipt ) );
	}

	[[nodiscard]] PlateComparisonScorecard
	buildScorecard( const CaptureShotSpec& spec, const PlateCadenceMapper& cadence, uint32_t framesEvaluated,
					std::vector<PixelRoiMetrics> roiMetrics,
					std::vector<TemporalShimmerReport> shimmerReports,
					std::optional<MotionAuditReport> motionReport = std::nullopt,
					std::optional<ArchiveRotationReceipt> archiveReceipt = std::nullopt ) const {
		PlateComparisonScorecard sc{};
		sc.shotName = spec.shotName;
		sc.subjectId = spec.subjectId;
		sc.colorMode = spec.colorMode;
		sc.colorSpace = spec.colorSpace;
		sc.referenceFps = cadence.referenceFps;
		sc.targetFps = cadence.targetFps;
		sc.framesEvaluated = framesEvaluated;

		double maxDrift = 0.0;
		const auto cadRes = verifyCadenceSchedule( cadence, std::max<uint32_t>( 1u, framesEvaluated ), &maxDrift );
		sc.cadenceVerified = static_cast<bool>( cadRes );
		sc.maxCycleSyncDriftSec = maxDrift;

		sc.allRoisPassed = !roiMetrics.empty();
		for ( const PixelRoiMetrics& r : roiMetrics ) {
			if ( !r.passed ) {
				sc.allRoisPassed = false;
			}
		}

		sc.temporalShimmerPassed = true;
		for ( const TemporalShimmerReport& sh : shimmerReports ) {
			if ( !sh.passed ) {
				sc.temporalShimmerPassed = false;
			}
		}

		sc.motionAuditPassed = !motionReport.has_value() || motionReport->passed;
		sc.overallPassed =
			sc.cadenceVerified && sc.allRoisPassed && sc.temporalShimmerPassed && sc.motionAuditPassed;
		sc.roiMetrics = std::move( roiMetrics );
		sc.shimmerReports = std::move( shimmerReports );
		sc.motionReport = std::move( motionReport );
		sc.archiveReceipt = std::move( archiveReceipt );
		return sc;
	}

	// Emits strict RFC 8259 JSON (no NaN/Infinity tokens; exact PSNR emits psnr_exact_match=true + null).
	[[nodiscard]] std::string exportScorecardJson( const PlateComparisonScorecard& sc ) const {
		std::ostringstream oss;
		oss << "{\n";
		oss << "  \"schema_version\": " << kCaptureStudioSchemaVersion << ",\n";
		oss << "  \"shot_name\": \"" << detail::jsonEscape( sc.shotName ) << "\",\n";
		oss << "  \"subject_id\": \"" << detail::jsonEscape( sc.subjectId ) << "\",\n";
		oss << "  \"color_mode\": \"" << captureColorModeName( sc.colorMode ) << "\",\n";
		oss << "  \"color_space\": \"" << plateColorSpaceName( sc.colorSpace ) << "\",\n";
		oss << "  \"reference_fps\": " << sc.referenceFps << ",\n";
		oss << "  \"target_fps\": " << sc.targetFps << ",\n";
		oss << "  \"frames_evaluated\": " << sc.framesEvaluated << ",\n";
		oss << "  \"cadence_verified\": " << ( sc.cadenceVerified ? "true" : "false" ) << ",\n";
		oss << "  \"max_cycle_sync_drift_sec\": " << detail::jsonNumberOrNull( sc.maxCycleSyncDriftSec ) << ",\n";
		oss << "  \"all_rois_passed\": " << ( sc.allRoisPassed ? "true" : "false" ) << ",\n";
		oss << "  \"temporal_shimmer_passed\": " << ( sc.temporalShimmerPassed ? "true" : "false" ) << ",\n";
		oss << "  \"motion_audit_passed\": " << ( sc.motionAuditPassed ? "true" : "false" ) << ",\n";
		oss << "  \"overall_passed\": " << ( sc.overallPassed ? "true" : "false" ) << ",\n";

		oss << "  \"roi_metrics\": [";
		for ( size_t i = 0u; i < sc.roiMetrics.size(); ++i ) {
			const PixelRoiMetrics& r = sc.roiMetrics[i];
			const bool exactPsnr = std::isinf( r.psnrDb ) && r.psnrDb > 0.0;
			oss << ( i == 0u ? "\n" : ",\n" );
			oss << "    {\n";
			oss << "      \"roi_name\": \"" << detail::jsonEscape( r.roiName ) << "\",\n";
			oss << "      \"rect\": [" << r.roi.x << ", " << r.roi.y << ", " << r.roi.width << ", "
				<< r.roi.height << "],\n";
			oss << "      \"pixel_count\": " << r.pixelCount << ",\n";
			oss << "      \"exact_pixel_count\": " << r.exactPixelCount << ",\n";
			oss << "      \"mae\": " << detail::jsonNumberOrNull( r.mae ) << ",\n";
			oss << "      \"rmse\": " << detail::jsonNumberOrNull( r.rmse ) << ",\n";
			oss << "      \"p99_abs_diff\": " << detail::jsonNumberOrNull( r.p99AbsDiff ) << ",\n";
			oss << "      \"max_abs_diff\": " << detail::jsonNumberOrNull( r.maxAbsDiff ) << ",\n";
			oss << "      \"psnr_exact_match\": " << ( exactPsnr ? "true" : "false" ) << ",\n";
			oss << "      \"psnr_db\": " << detail::jsonNumberOrNull( r.psnrDb ) << ",\n";
			oss << "      \"ssim\": " << detail::jsonNumberOrNull( r.ssim ) << ",\n";
			oss << "      \"shared_edge_energy_rms\": " << detail::jsonNumberOrNull( r.sharedEdgeEnergyRms )
				<< ",\n";
			oss << "      \"passed\": " << ( r.passed ? "true" : "false" ) << "\n";
			oss << "    }";
		}
		oss << ( sc.roiMetrics.empty() ? "],\n" : "\n  ],\n" );

		oss << "  \"shimmer_reports\": [";
		for ( size_t i = 0u; i < sc.shimmerReports.size(); ++i ) {
			const TemporalShimmerReport& sh = sc.shimmerReports[i];
			oss << ( i == 0u ? "\n" : ",\n" );
			oss << "    {\n";
			oss << "      \"roi_name\": \"" << detail::jsonEscape( sh.roiName ) << "\",\n";
			oss << "      \"frame_triples_evaluated\": " << sh.frameTriplesEvaluated << ",\n";
			oss << "      \"mean_luma\": " << detail::jsonNumberOrNull( sh.meanLuma ) << ",\n";
			oss << "      \"mean_shimmer\": " << detail::jsonNumberOrNull( sh.meanShimmer ) << ",\n";
			oss << "      \"max_shimmer\": " << detail::jsonNumberOrNull( sh.maxShimmer ) << ",\n";
			oss << "      \"shared_edge_energy_rms\": " << detail::jsonNumberOrNull( sh.sharedEdgeEnergyRms )
				<< ",\n";
			oss << "      \"passed\": " << ( sh.passed ? "true" : "false" ) << "\n";
			oss << "    }";
		}
		oss << ( sc.shimmerReports.empty() ? "],\n" : "\n  ],\n" );

		if ( sc.motionReport.has_value() ) {
			const MotionAuditReport& mr = *sc.motionReport;
			oss << "  \"motion_report\": {\n";
			oss << "    \"passed\": " << ( mr.passed ? "true" : "false" ) << ",\n";
			oss << "    \"total_frames_audited\": " << mr.totalFramesAudited << ",\n";
			oss << "    \"steady_span_count\": " << mr.steadySpanCount << ",\n";
			oss << "    \"max_contact_slip_cm\": " << detail::jsonNumberOrNull( mr.maxContactSlipCm ) << ",\n";
			oss << "    \"max_floor_penetration_cm\": " << detail::jsonNumberOrNull( mr.maxFloorPenetrationCm )
				<< ",\n";
			oss << "    \"max_angular_velocity_deg_per_frame\": "
				<< detail::jsonNumberOrNull( mr.maxAngularVelocityDegPerFrame ) << ",\n";
			oss << "    \"left_arm_right_leg_correlation\": "
				<< detail::jsonNumberOrNull( mr.leftArmRightLegCorrelation ) << ",\n";
			oss << "    \"right_arm_left_leg_correlation\": "
				<< detail::jsonNumberOrNull( mr.rightArmLeftLegCorrelation ) << ",\n";
			oss << "    \"transition_seam_count\": " << mr.transitionSeamCount << ",\n";
			oss << "    \"max_transition_position_jump_cm\": "
				<< detail::jsonNumberOrNull( mr.maxTransitionPositionJumpCm ) << ",\n";
			oss << "    \"max_transition_velocity_jump_cm_per_sec\": "
				<< detail::jsonNumberOrNull( mr.maxTransitionVelocityJumpCmPerSec ) << ",\n";
			oss << "    \"anomaly_count\": " << mr.anomalies.size() << "\n";
			oss << "  }\n";
		} else {
			oss << "  \"motion_report\": null\n";
		}
		oss << "}\n";
		return oss.str();
	}

	[[nodiscard]] std::string exportScorecardMarkdown( const PlateComparisonScorecard& sc ) const {
		std::ostringstream oss;
		oss << std::fixed << std::setprecision( 5 );
		oss << "# Plate Comparison Scorecard: " << sc.shotName << "\n\n";
		oss << "- **Subject:** `" << sc.subjectId << "`\n";
		oss << "- **Color Mode / Space:** `" << captureColorModeName( sc.colorMode ) << "` / `"
			<< plateColorSpaceName( sc.colorSpace ) << "`\n";
		oss << "- **Cadence:** " << sc.referenceFps << " fps -> " << sc.targetFps << " fps ("
			<< sc.framesEvaluated << " frames, verified=" << ( sc.cadenceVerified ? "PASS" : "FAIL" )
			<< ", cycle drift=" << sc.maxCycleSyncDriftSec << " s)\n";
		oss << "- **Overall Verdict:** **" << ( sc.overallPassed ? "PASS" : "FAIL" ) << "**\n\n";

		if ( !sc.roiMetrics.empty() ) {
			oss << "## Optical ROI Metrics\n\n";
			oss << "| ROI | MAE | RMSE | MaxDiff | PSNR (dB) | SSIM | Shared Edge RMS | Status |\n";
			oss << "| --- | ---: | ---: | ---: | ---: | ---: | ---: | :---: |\n";
			for ( const PixelRoiMetrics& r : sc.roiMetrics ) {
				oss << "| " << r.roiName << " | " << r.mae << " | " << r.rmse << " | " << r.maxAbsDiff << " | ";
				if ( std::isinf( r.psnrDb ) && r.psnrDb > 0.0 ) {
					oss << "inf";
				} else {
					oss << r.psnrDb;
				}
				oss << " | " << r.ssim << " | " << r.sharedEdgeEnergyRms << " | "
					<< ( r.passed ? "PASS" : "FAIL" ) << " |\n";
			}
			oss << "\n";
		}

		if ( !sc.shimmerReports.empty() ) {
			oss << "## Temporal Shimmer Metrics\n\n";
			oss << "| ROI | Mean Luma | Mean Shimmer | Max Shimmer | Shared Edge RMS | Status |\n";
			oss << "| --- | ---: | ---: | ---: | ---: | :---: |\n";
			for ( const TemporalShimmerReport& sh : sc.shimmerReports ) {
				oss << "| " << sh.roiName << " | " << sh.meanLuma << " | " << sh.meanShimmer << " | "
					<< sh.maxShimmer << " | " << sh.sharedEdgeEnergyRms << " | "
					<< ( sh.passed ? "PASS" : "FAIL" ) << " |\n";
			}
			oss << "\n";
		}

		if ( sc.motionReport.has_value() ) {
			const MotionAuditReport& mr = *sc.motionReport;
			oss << "## Motion & Contact Audit\n\n";
			oss << "- **Status:** " << ( mr.passed ? "PASS" : "FAIL" ) << " (" << mr.totalFramesAudited
				<< " frames, " << mr.anomalies.size() << " anomalies)\n";
			oss << "- **Peak Contact Slip:** " << mr.maxContactSlipCm << " cm (frame "
				<< mr.maxContactSlipFrame << ")\n";
			oss << "- **Peak Floor Penetration:** " << mr.maxFloorPenetrationCm << " cm (frame "
				<< mr.maxFloorPenetrationFrame << ")\n";
			oss << "- **Peak Angular Snap:** " << mr.maxAngularVelocityDegPerFrame << " deg/frame (frame "
				<< mr.maxAngularSnapFrame << ")\n";
			if ( mr.hasLimbPhaseMetrics ) {
				oss << "- **Contralateral Correlation (LA-RL / RA-LL):** " << mr.leftArmRightLegCorrelation
					<< " / " << mr.rightArmLeftLegCorrelation << "\n";
				oss << "- **Ipsilateral Correlation (LA-LL / RA-RL):** " << mr.leftArmLeftLegCorrelation
					<< " / " << mr.rightArmRightLegCorrelation << "\n";
			}
			oss << "- **Transition Seams Checked:** " << mr.transitionSeamCount << " (max pos jump "
				<< mr.maxTransitionPositionJumpCm << " cm, max vel jump "
				<< mr.maxTransitionVelocityJumpCmPerSec << " cm/s)\n";
		}
		return oss.str();
	}

private:
	CaptureAndPlateStudioConfig config_{};
};

// ============================================================================
// Pure C++20 MotionAndContactAuditor (Deterministic & Allocation-Light)
// ============================================================================

class MotionAndContactAuditor {
public:
	explicit MotionAndContactAuditor( MotionAuditThresholds thresholds = {} ) noexcept
		: thresholds_( thresholds ) {}

	explicit MotionAndContactAuditor( const CaptureAndPlateStudioConfig& config ) noexcept
		: thresholds_( config.toMotionAuditThresholds() ) {}

	[[nodiscard]] const MotionAuditThresholds& thresholds() const noexcept { return thresholds_; }

	[[nodiscard]] MotionAuditReport audit( std::span<const JointChainSample> chainSamples,
										   std::span<const ContactSample> contactSamples,
										   std::span<const Vec3f> actorRootPositionsCm = {} ) const {
		MotionAuditReport report{};
		const double fps = ( thresholds_.sampleRateHz > 0.0 ) ? thresholds_.sampleRateHz : 60.0;

		uint32_t maxFrameSeen = 0u;
		bool anyFrame = false;
		if ( !actorRootPositionsCm.empty() ) {
			maxFrameSeen = static_cast<uint32_t>( actorRootPositionsCm.size() - 1u );
			anyFrame = true;
		}
		for ( const JointChainSample& s : chainSamples ) {
			maxFrameSeen = anyFrame ? std::max( maxFrameSeen, s.frameIndex ) : s.frameIndex;
			anyFrame = true;
		}
		for ( const ContactSample& c : contactSamples ) {
			maxFrameSeen = anyFrame ? std::max( maxFrameSeen, c.frameIndex ) : c.frameIndex;
			anyFrame = true;
		}
		report.totalFramesAudited = anyFrame ? ( maxFrameSeen + 1u ) : 0u;

		auditContacts( contactSamples, report );
		auditChainsAndSeams( chainSamples, actorRootPositionsCm, fps, report );

		report.passed = report.anomalies.empty();
		return report;
	}

private:
	void auditContacts( std::span<const ContactSample> contactSamples, MotionAuditReport& report ) const {
		if ( contactSamples.empty() ) {
			return;
		}
		std::map<uint32_t, std::vector<const ContactSample*>> byEffector;
		for ( const ContactSample& c : contactSamples ) {
			byEffector[c.effectorId].push_back( &c );
		}

		for ( auto& [effectorId, list] : byEffector ) {
			std::sort( list.begin(), list.end(),
					   []( const ContactSample* a, const ContactSample* b ) {
						   return a->frameIndex < b->frameIndex;
					   } );

			bool hasAnchor = false;
			Vec3f plantAnchor{};
			uint32_t prevFrame = 0u;

			for ( const ContactSample* cur : list ) {
				const double penetrationCm =
					std::max( 0.0, static_cast<double>( cur->supportSurfaceHeightCm - cur->worldPositionCm.z ) );
				if ( penetrationCm > report.maxFloorPenetrationCm ) {
					report.maxFloorPenetrationCm = penetrationCm;
					report.maxFloorPenetrationFrame = cur->frameIndex;
					report.maxFloorPenetrationEffectorId = effectorId;
				}
				if ( penetrationCm > thresholds_.maxFloorPenetrationCm ) {
					report.anomalies.push_back( MotionAnomaly{
						"floor_penetration",
						cur->frameIndex,
						effectorId,
						penetrationCm,
						thresholds_.maxFloorPenetrationCm,
						"effector penetrated support plane below surface height",
					} );
				}

				if ( cur->inContact ) {
					const bool contiguous = hasAnchor && ( cur->frameIndex == ( prevFrame + 1u ) ) &&
											!cur->isTransitionBoundary;
					if ( !contiguous ) {
						plantAnchor = cur->worldPositionCm;
						hasAnchor = true;
					} else {
						const Vec3f disp = cur->worldPositionCm - plantAnchor;
						const double slipCm = disp.lengthXy();
						if ( slipCm > report.maxContactSlipCm ) {
							report.maxContactSlipCm = slipCm;
							report.maxContactSlipFrame = cur->frameIndex;
							report.maxContactSlipEffectorId = effectorId;
						}
						if ( slipCm > thresholds_.maxContactSlipCm ) {
							report.anomalies.push_back( MotionAnomaly{
								"contact_slip",
								cur->frameIndex,
								effectorId,
								slipCm,
								thresholds_.maxContactSlipCm,
								"grounded effector drifted horizontally from plant anchor",
							} );
						}
					}
					prevFrame = cur->frameIndex;
				} else {
					hasAnchor = false;
				}
			}
		}
	}

	void auditChainsAndSeams( std::span<const JointChainSample> chainSamples,
							  std::span<const Vec3f> actorRootPositionsCm, double fps,
							  MotionAuditReport& report ) const {
		if ( chainSamples.empty() ) {
			return;
		}
		std::map<uint32_t, std::vector<const JointChainSample*>> byChain;
		for ( const JointChainSample& s : chainSamples ) {
			byChain[s.chainId].push_back( &s );
		}

		std::vector<uint32_t> seamFrames;
		const JointChainSample* leftArmSampleHint = nullptr;
		const JointChainSample* rightArmSampleHint = nullptr;
		const JointChainSample* leftLegSampleHint = nullptr;
		const JointChainSample* rightLegSampleHint = nullptr;

		std::map<uint32_t, const JointChainSample*> roleFrames[4]; // LA, RA, LL, RL

		for ( auto& [chainId, list] : byChain ) {
			std::sort( list.begin(), list.end(),
					   []( const JointChainSample* a, const JointChainSample* b ) {
						   return a->frameIndex < b->frameIndex;
					   } );

			for ( const JointChainSample* s : list ) {
				switch ( s->role ) {
					case LimbChainRole::LeftArm:
						leftArmSampleHint = s;
						roleFrames[0][s->frameIndex] = s;
						break;
					case LimbChainRole::RightArm:
						rightArmSampleHint = s;
						roleFrames[1][s->frameIndex] = s;
						break;
					case LimbChainRole::LeftLeg:
						leftLegSampleHint = s;
						roleFrames[2][s->frameIndex] = s;
						break;
					case LimbChainRole::RightLeg:
						rightLegSampleHint = s;
						roleFrames[3][s->frameIndex] = s;
						break;
					case LimbChainRole::Generic:
					case LimbChainRole::Spine:
					case LimbChainRole::Appendage:
						break;
				}
			}

			for ( size_t i = 1u; i < list.size(); ++i ) {
				const JointChainSample& prev = *list[i - 1u];
				const JointChainSample& cur = *list[i];
				if ( cur.frameIndex != ( prev.frameIndex + 1u ) ) {
					continue;
				}

				// 1. Joint angular velocity / snap check (deg/frame).
				const double bendPrev = detail::chainBendAngleDeg( prev );
				const double bendCur = detail::chainBendAngleDeg( cur );
				const double bendDelta = std::abs( bendCur - bendPrev );
				const double upperSwing = detail::angleBetweenVectorsDeg( prev.midPositionCm - prev.rootPositionCm,
																		  cur.midPositionCm - cur.rootPositionCm );
				const double lowerSwing = detail::angleBetweenVectorsDeg( prev.tipPositionCm - prev.midPositionCm,
																		  cur.tipPositionCm - cur.midPositionCm );
				double explicitDelta = 0.0;
				if ( prev.hasExplicitJointAngle && cur.hasExplicitJointAngle ) {
					explicitDelta = std::abs( static_cast<double>( cur.primaryJointAngleDeg -
																   prev.primaryJointAngleDeg ) );
				}
				const double maxDeg = std::max( { bendDelta, upperSwing, lowerSwing, explicitDelta } );
				if ( maxDeg > report.maxAngularVelocityDegPerFrame ) {
					report.maxAngularVelocityDegPerFrame = maxDeg;
					report.maxAngularSnapFrame = cur.frameIndex;
					report.maxAngularSnapChainId = chainId;
				}
				if ( maxDeg > thresholds_.maxAngularSnapDegPerFrame ) {
					report.anomalies.push_back( MotionAnomaly{
						"angular_snap",
						cur.frameIndex,
						chainId,
						maxDeg,
						thresholds_.maxAngularSnapDegPerFrame,
						"joint chain exceeded per-frame angular velocity snap threshold",
					} );
				}

				// 2. Transition-seam continuity (adjacent-frame position & velocity jumps).
				const bool isSeam = cur.isTransitionBoundary || ( cur.clipSegmentId != prev.clipSegmentId );
				if ( isSeam ) {
					seamFrames.push_back( cur.frameIndex );
					const bool hasPrev2 = ( i >= 2u ) && ( list[i - 2u]->frameIndex + 1u == prev.frameIndex );
					const bool hasNext1 =
						( ( i + 1u ) < list.size() ) && ( list[i + 1u]->frameIndex == ( cur.frameIndex + 1u ) );

					const std::array<Vec3f, 3> curPts{ cur.rootPositionCm, cur.midPositionCm, cur.tipPositionCm };
					const std::array<Vec3f, 3> prevPts{ prev.rootPositionCm, prev.midPositionCm,
														prev.tipPositionCm };

					double seamPosJump = 0.0;
					double seamVelJump = 0.0;

					for ( size_t k = 0u; k < 3u; ++k ) {
						if ( hasPrev2 ) {
							const JointChainSample& prev2 = *list[i - 2u];
							const std::array<Vec3f, 3> prev2Pts{ prev2.rootPositionCm, prev2.midPositionCm,
																 prev2.tipPositionCm };
							const Vec3f velBefore = ( prevPts[k] - prev2Pts[k] );
							const Vec3f predicted = prevPts[k] + velBefore;
							const double posJump = ( curPts[k] - predicted ).length();
							seamPosJump = std::max( seamPosJump, posJump );

							const Vec3f velAcross = ( curPts[k] - prevPts[k] );
							const double dvAcross = ( velAcross - velBefore ).length() * fps;
							seamVelJump = std::max( seamVelJump, dvAcross );

							if ( hasNext1 ) {
								const JointChainSample& next1 = *list[i + 1u];
								const std::array<Vec3f, 3> next1Pts{ next1.rootPositionCm, next1.midPositionCm,
																	 next1.tipPositionCm };
								const Vec3f velAfter = ( next1Pts[k] - curPts[k] );
								const double dvAfter = ( velAfter - velBefore ).length() * fps;
								seamVelJump = std::max( seamVelJump, dvAfter );
							}
						} else {
							const double posJump = ( curPts[k] - prevPts[k] ).length();
							seamPosJump = std::max( seamPosJump, posJump );
						}
					}

					if ( seamPosJump > report.maxTransitionPositionJumpCm ) {
						report.maxTransitionPositionJumpCm = seamPosJump;
						report.maxTransitionPositionJumpFrame = cur.frameIndex;
					}
					if ( seamVelJump > report.maxTransitionVelocityJumpCmPerSec ) {
						report.maxTransitionVelocityJumpCmPerSec = seamVelJump;
						report.maxTransitionVelocityJumpFrame = cur.frameIndex;
					}
					if ( seamPosJump > thresholds_.maxTransitionPositionJumpCm ) {
						report.anomalies.push_back( MotionAnomaly{
							"transition_position_jump",
							cur.frameIndex,
							chainId,
							seamPosJump,
							thresholds_.maxTransitionPositionJumpCm,
							"joint chain exhibited positional pop across clip transition seam",
						} );
					}
					if ( seamVelJump > thresholds_.maxTransitionVelocityJumpCmPerSec ) {
						report.anomalies.push_back( MotionAnomaly{
							"transition_velocity_jump",
							cur.frameIndex,
							chainId,
							seamVelJump,
							thresholds_.maxTransitionVelocityJumpCmPerSec,
							"joint chain exhibited velocity discontinuity across clip transition seam",
						} );
					}
				}
			}
		}

		std::sort( seamFrames.begin(), seamFrames.end() );
		seamFrames.erase( std::unique( seamFrames.begin(), seamFrames.end() ), seamFrames.end() );
		report.transitionSeamCount = static_cast<uint32_t>( seamFrames.size() );

		// 3. Contralateral vs Ipsilateral limb phase correlation over steady ground-travel spans.
		if ( leftArmSampleHint == nullptr || rightArmSampleHint == nullptr || leftLegSampleHint == nullptr ||
			 rightLegSampleHint == nullptr ) {
			return;
		}

		// Collect frames where all 4 limb roles are present.
		std::vector<uint32_t> commonFrames;
		commonFrames.reserve( roleFrames[0].size() );
		for ( const auto& [frameIdx, ptr] : roleFrames[0] ) {
			(void)ptr;
			if ( roleFrames[1].contains( frameIdx ) && roleFrames[2].contains( frameIdx ) &&
				 roleFrames[3].contains( frameIdx ) ) {
				commonFrames.push_back( frameIdx );
			}
		}
		if ( commonFrames.size() < thresholds_.minSteadySpanFrames ) {
			return;
		}

		auto rootAt = [&]( uint32_t f ) -> Vec3f {
			if ( f < actorRootPositionsCm.size() ) {
				return actorRootPositionsCm[f];
			}
			const Vec3f lHip = roleFrames[2][f]->rootPositionCm;
			const Vec3f rHip = roleFrames[3][f]->rootPositionCm;
			return ( lHip + rHip ) * 0.5f;
		};

		std::vector<std::vector<uint32_t>> spans;
		std::vector<uint32_t> currentSpan;
		for ( size_t i = 1u; ( i + 1u ) < commonFrames.size(); ++i ) {
			const uint32_t fPrev = commonFrames[i - 1u];
			const uint32_t fCur = commonFrames[i];
			const uint32_t fNext = commonFrames[i + 1u];
			const bool contiguous = ( fCur == ( fPrev + 1u ) ) && ( fNext == ( fCur + 1u ) );
			if ( !contiguous ) {
				if ( currentSpan.size() >= thresholds_.minSteadySpanFrames ) {
					spans.push_back( std::move( currentSpan ) );
				}
				currentSpan.clear();
				continue;
			}
			const Vec3f delta = rootAt( fNext ) - rootAt( fPrev );
			const double speedXy = delta.lengthXy() * ( fps * 0.5 );
			const double speedZ = std::abs( static_cast<double>( delta.z ) ) * ( fps * 0.5 );
			const bool groundedSteady = ( speedXy >= thresholds_.minTravelSpeedCmPerSec ) &&
										( speedZ <= thresholds_.maxVerticalFlightSpeedCmPerSec );
			if ( groundedSteady ) {
				if ( !currentSpan.empty() && fCur != ( currentSpan.back() + 1u ) ) {
					if ( currentSpan.size() >= thresholds_.minSteadySpanFrames ) {
						spans.push_back( std::move( currentSpan ) );
					}
					currentSpan.clear();
				}
				currentSpan.push_back( fCur );
			} else {
				if ( currentSpan.size() >= thresholds_.minSteadySpanFrames ) {
					spans.push_back( std::move( currentSpan ) );
				}
				currentSpan.clear();
			}
		}
		if ( currentSpan.size() >= thresholds_.minSteadySpanFrames ) {
			spans.push_back( std::move( currentSpan ) );
		}

		report.steadySpanCount = static_cast<uint32_t>( spans.size() );
		if ( spans.empty() ) {
			return;
		}

		bool initializedCorr = false;
		for ( const std::vector<uint32_t>& span : spans ) {
			const Vec3f spanTravel = rootAt( span.back() ) - rootAt( span.front() );
			const double travelLen = spanTravel.lengthXy();
			if ( travelLen <= 1.0e-3 ) {
				continue;
			}
			const double ux = static_cast<double>( spanTravel.x ) / travelLen;
			const double uy = static_cast<double>( spanTravel.y ) / travelLen;

			std::array<std::vector<double>, 4> proj{};
			for ( size_t r = 0u; r < 4u; ++r ) {
				proj[r].reserve( span.size() );
				for ( const uint32_t f : span ) {
					const JointChainSample& s = *roleFrames[r][f];
					const Vec3f reach = s.tipPositionCm - s.rootPositionCm;
					proj[r].push_back( ( static_cast<double>( reach.x ) * ux ) +
									   ( static_cast<double>( reach.y ) * uy ) );
				}
			}

			const double corrLaRl = detail::pearsonCorrelation( proj[0], proj[3] );
			const double corrRaLl = detail::pearsonCorrelation( proj[1], proj[2] );
			const double corrLaLl = detail::pearsonCorrelation( proj[0], proj[2] );
			const double corrRaRl = detail::pearsonCorrelation( proj[1], proj[3] );

			if ( !initializedCorr ) {
				report.leftArmRightLegCorrelation = corrLaRl;
				report.rightArmLeftLegCorrelation = corrRaLl;
				report.leftArmLeftLegCorrelation = corrLaLl;
				report.rightArmRightLegCorrelation = corrRaRl;
				report.hasLimbPhaseMetrics = true;
				initializedCorr = true;
			} else {
				// Track worst-case correlation across all steady spans.
				report.leftArmRightLegCorrelation = std::min( report.leftArmRightLegCorrelation, corrLaRl );
				report.rightArmLeftLegCorrelation = std::min( report.rightArmLeftLegCorrelation, corrRaLl );
				report.leftArmLeftLegCorrelation = std::max( report.leftArmLeftLegCorrelation, corrLaLl );
				report.rightArmRightLegCorrelation = std::max( report.rightArmRightLegCorrelation, corrRaRl );
			}

			const bool contraOk = ( corrLaRl >= thresholds_.minContralateralCorrelation ) &&
								  ( corrRaLl >= thresholds_.minContralateralCorrelation );
			const bool ipsiOk = ( corrLaLl <= thresholds_.maxIpsilateralCorrelation ) &&
								( corrRaRl <= thresholds_.maxIpsilateralCorrelation );
			if ( !contraOk || !ipsiOk ) {
				const double worstMeasured =
					!contraOk ? std::min( corrLaRl, corrRaLl ) : std::max( corrLaLl, corrRaRl );
				const double limitVal =
					!contraOk ? thresholds_.minContralateralCorrelation : thresholds_.maxIpsilateralCorrelation;
				report.anomalies.push_back( MotionAnomaly{
					"limb_phase_coupling",
					span.front(),
					0u,
					worstMeasured,
					limitVal,
					"limbs failed contralateral counter-phase gait coupling check",
				} );
			}
		}
	}

	MotionAuditThresholds thresholds_{};
};

// ============================================================================
// Live Apple Silicon Metal 3.1 GPU Runner (`#ifdef __OBJC__` Only — Zero ABI/ODR Risk)
// ============================================================================

#ifdef __OBJC__

[[nodiscard]] inline id<MTLLibrary> compileCaptureStudioMetalLibrary(
	id<MTLDevice> device, std::string& outError,
	std::string_view headerRelPath = "Engine/Diagnostics/CaptureAndPlateStudio.h",
	std::string_view metalRelPath = "Engine/Diagnostics/CaptureAndPlateStudio.metal" ) {
	outError.clear();
	if ( device == nil ) {
		outError = "MTLDevice is nil";
		return nil;
	}
	std::string headerSrc;
	std::string metalSrc;
	if ( !detail::readSourceCandidate( headerRelPath, headerSrc ) ) {
		outError = std::string( "Failed to read CaptureAndPlateStudio header: " ) + std::string( headerRelPath );
		return nil;
	}
	if ( !detail::readSourceCandidate( metalRelPath, metalSrc ) ) {
		outError = std::string( "Failed to read CaptureAndPlateStudio metal source: " ) +
				   std::string( metalRelPath );
		return nil;
	}
	if ( headerSrc.starts_with( "#pragma once" ) ) {
		const size_t nl = headerSrc.find( '\n' );
		if ( nl != std::string::npos ) {
			headerSrc.erase( 0u, nl + 1u );
		}
	}
	const std::string combined = headerSrc + "\n#line 1\n" + metalSrc + "\n";

	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
#if defined( __MAC_15_0 )
	if ( @available( macOS 15.0, * ) ) {
		opts.mathMode = MTLMathModeSafe;
		opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
	}
#endif
	NSString* nsSrc = [[NSString alloc] initWithBytes:combined.data()
											   length:combined.size()
											 encoding:NSUTF8StringEncoding];
	NSError* err = nil;
	id<MTLLibrary> lib = [device newLibraryWithSource:nsSrc options:opts error:&err];
	if ( lib == nil ) {
		outError = ( err != nil && err.localizedDescription != nil && err.localizedDescription.UTF8String != nullptr )
					   ? std::string( err.localizedDescription.UTF8String )
					   : std::string( "Unknown Metal 3.1 CaptureAndPlateStudio compilation error" );
	}
	return lib;
}

class PlateComparatorGpu {
public:
	PlateComparatorGpu() = default;
	~PlateComparatorGpu() = default;
	PlateComparatorGpu( const PlateComparatorGpu& ) = delete;
	PlateComparatorGpu& operator=( const PlateComparatorGpu& ) = delete;
	PlateComparatorGpu( PlateComparatorGpu&& ) = default;
	PlateComparatorGpu& operator=( PlateComparatorGpu&& ) = default;

	[[nodiscard]] bool isInitialized() const noexcept {
		return device_ != nil && queue_ != nil && compositePso_ != nil && roiReducePso_ != nil &&
			   shimmerPso_ != nil && dummyDebugTex_ != nil;
	}

	[[nodiscard]] id<MTLDevice> device() const noexcept { return device_; }

	[[nodiscard]] bool initialize(
		id<MTLDevice> device, std::string& outError,
		std::string_view headerRelPath = "Engine/Diagnostics/CaptureAndPlateStudio.h",
		std::string_view metalRelPath = "Engine/Diagnostics/CaptureAndPlateStudio.metal" ) {
		id<MTLLibrary> lib = compileCaptureStudioMetalLibrary( device, outError, headerRelPath, metalRelPath );
		if ( lib == nil ) {
			return false;
		}
		return initializeFromLibrary( device, lib, outError );
	}

	[[nodiscard]] bool initializeFromLibrary( id<MTLDevice> device, id<MTLLibrary> library,
											  std::string& outError ) {
		outError.clear();
		if ( device == nil || library == nil ) {
			outError = "MTLDevice or MTLLibrary is nil";
			return false;
		}
		id<MTLCommandQueue> queue = [device newCommandQueue];
		if ( queue == nil ) {
			outError = "Failed to create MTLCommandQueue";
			return false;
		}

		auto makePso = [&]( NSString* fnName ) -> id<MTLComputePipelineState> {
			id<MTLFunction> fn = [library newFunctionWithName:fnName];
			if ( fn == nil ) {
				outError = std::string( "Missing Metal compute kernel: " ) + fnName.UTF8String;
				return nil;
			}
			NSError* err = nil;
			id<MTLComputePipelineState> pso = [device newComputePipelineStateWithFunction:fn error:&err];
			if ( pso == nil ) {
				outError = ( err != nil && err.localizedDescription != nil )
							   ? std::string( err.localizedDescription.UTF8String )
							   : ( std::string( "Failed to build PSO for " ) + fnName.UTF8String );
				return nil;
			}
			return pso;
		};

		id<MTLComputePipelineState> compPso = makePso( @"plateSideBySideCompositeKernel" );
		if ( compPso == nil ) {
			return false;
		}
		id<MTLComputePipelineState> roiPso = makePso( @"plateRoiErrorReduceKernel" );
		if ( roiPso == nil ) {
			return false;
		}
		id<MTLComputePipelineState> shimPso = makePso( @"plateTemporalShimmerKernel" );
		if ( shimPso == nil ) {
			return false;
		}

		MTLTextureDescriptor* dummyDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA32Float
															   width:1u
															  height:1u
														   mipmapped:NO];
		dummyDesc.storageMode = MTLStorageModeShared;
		dummyDesc.usage = MTLTextureUsageShaderWrite;
		id<MTLTexture> dummyTex = [device newTextureWithDescriptor:dummyDesc];
		if ( dummyTex == nil ) {
			outError = "Failed to allocate 1x1 dummy debug shimmer texture";
			return false;
		}

		device_ = device;
		queue_ = queue;
		library_ = library;
		compositePso_ = compPso;
		roiReducePso_ = roiPso;
		shimmerPso_ = shimPso;
		dummyDebugTex_ = dummyTex;
		return true;
	}

	[[nodiscard]] id<MTLTexture> uploadRgba32fTexture( const Rgba32fImage& image,
													   MTLTextureUsage usage = MTLTextureUsageShaderRead ) const {
		if ( !isInitialized() || !image.valid() ) {
			return nil;
		}
		MTLTextureDescriptor* desc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA32Float
															   width:image.width
															  height:image.height
														   mipmapped:NO];
		desc.storageMode = MTLStorageModeShared;
		desc.usage = usage;
		id<MTLTexture> tex = [device_ newTextureWithDescriptor:desc];
		if ( tex == nil ) {
			return nil;
		}
		const MTLRegion region = MTLRegionMake2D( 0u, 0u, image.width, image.height );
		[tex replaceRegion:region mipmapLevel:0u withBytes:image.rgba.data() bytesPerRow:image.rowBytes()];
		return tex;
	}

	[[nodiscard]] Rgba32fImage readbackRgba32fTexture( id<MTLTexture> tex ) const {
		if ( tex == nil || tex.width == 0u || tex.height == 0u ) {
			return {};
		}
		Rgba32fImage out = Rgba32fImage::create( static_cast<uint32_t>( tex.width ),
												 static_cast<uint32_t>( tex.height ) );
		const MTLRegion region = MTLRegionMake2D( 0u, 0u, tex.width, tex.height );
		[tex getBytes:out.rgba.data() bytesPerRow:out.rowBytes() fromRegion:region mipmapLevel:0u];
		return out;
	}

	[[nodiscard]] bool composeSideBySide( id<MTLTexture> leftRef, id<MTLTexture> rightEng,
										  id<MTLTexture> outPlate, const PlateCompositeUniforms& uniforms,
										  std::string& outError, uint32_t tgW = 16u,
										  uint32_t tgH = 16u ) const {
		outError.clear();
		if ( !isInitialized() ) {
			outError = "PlateComparatorGpu is not initialized";
			return false;
		}
		if ( leftRef == nil || rightEng == nil || outPlate == nil || uniforms.outputWidth == 0u ||
			 uniforms.outputHeight == 0u ) {
			outError = "Invalid textures or dimensions for composeSideBySide";
			return false;
		}
		const uint32_t safeTgW = std::clamp( tgW, 1u, 16u );
		const uint32_t safeTgH = std::clamp( tgH, 1u, 16u );
		const uint32_t gridX = ( uniforms.outputWidth + safeTgW - 1u ) / safeTgW;
		const uint32_t gridY = ( uniforms.outputHeight + safeTgH - 1u ) / safeTgH;

		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		if ( cmd == nil ) {
			outError = "Failed to allocate Metal command buffer";
			return false;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			outError = "Failed to allocate Metal compute encoder";
			return false;
		}
		[enc setComputePipelineState:compositePso_];
		[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0u];
		[enc setTexture:leftRef atIndex:0u];
		[enc setTexture:rightEng atIndex:1u];
		[enc setTexture:outPlate atIndex:2u];
		[enc dispatchThreadgroups:MTLSizeMake( gridX, gridY, 1u )
			threadsPerThreadgroup:MTLSizeMake( safeTgW, safeTgH, 1u )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			outError = ( cmd.error != nil && cmd.error.localizedDescription != nil )
						   ? std::string( cmd.error.localizedDescription.UTF8String )
						   : std::string( "plateSideBySideCompositeKernel GPU execution failed" );
			return false;
		}
		return true;
	}

	[[nodiscard]] bool composeSideBySideImages( const Rgba32fImage& leftRef, const Rgba32fImage& rightEng,
												const PlateCompositeUniforms& uniforms,
												Rgba32fImage& outPlate, std::string& outError ) const {
		id<MTLTexture> leftTex = uploadRgba32fTexture( leftRef, MTLTextureUsageShaderRead );
		id<MTLTexture> rightTex = uploadRgba32fTexture( rightEng, MTLTextureUsageShaderRead );
		if ( leftTex == nil || rightTex == nil ) {
			outError = "Failed to upload Left/Right RGBA32F textures";
			return false;
		}
		MTLTextureDescriptor* outDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA32Float
															   width:uniforms.outputWidth
															  height:uniforms.outputHeight
														   mipmapped:NO];
		outDesc.storageMode = MTLStorageModeShared;
		outDesc.usage = MTLTextureUsageShaderWrite | MTLTextureUsageShaderRead;
		id<MTLTexture> outTex = [device_ newTextureWithDescriptor:outDesc];
		if ( outTex == nil ) {
			outError = "Failed to allocate output composite texture";
			return false;
		}
		if ( !composeSideBySide( leftTex, rightTex, outTex, uniforms, outError ) ) {
			return false;
		}
		outPlate = readbackRgba32fTexture( outTex );
		return outPlate.valid();
	}

	[[nodiscard]] bool evaluateRoiComparison( id<MTLTexture> leftRef, id<MTLTexture> rightEng,
											  const RoiRect& roi, const CaptureAndPlateStudioConfig& cfg,
											  PixelRoiMetrics& outMetrics, std::string& outError,
											  std::string_view roiName = "roi",
											  PlateColorSpace colorSpace = kPlateColorSpaceRec709,
											  float valueScale = 1.0f ) const {
		outError.clear();
		if ( !isInitialized() ) {
			outError = "PlateComparatorGpu is not initialized";
			return false;
		}
		if ( leftRef == nil || rightEng == nil ) {
			outError = "Left or Right texture is nil";
			return false;
		}
		const uint32_t commonW = static_cast<uint32_t>( std::min( leftRef.width, rightEng.width ) );
		const uint32_t commonH = static_cast<uint32_t>( std::min( leftRef.height, rightEng.height ) );
		const RoiRect clamped = roi.clamped( commonW, commonH );
		if ( clamped.empty() ) {
			outError = "ROI is empty after clamping to texture bounds";
			return false;
		}

		const uint32_t tgW = std::clamp( cfg.gpuThreadgroupWidth, 1u, 16u );
		const uint32_t tgH = std::clamp( cfg.gpuThreadgroupHeight, 1u, 16u );
		const uint32_t tileGridX = ( clamped.width + tgW - 1u ) / tgW;
		const uint32_t tileGridY = ( clamped.height + tgH - 1u ) / tgH;
		const size_t tileCount = static_cast<size_t>( tileGridX ) * static_cast<size_t>( tileGridY );

		PlateRoiReduceUniforms u{};
		u.imageWidth = commonW;
		u.imageHeight = commonH;
		u.colorSpace = colorSpace;
		u.flags = kRoiReduceFlagIncludeEdges;
		u.roi = clamped;
		u.valueScale = valueScale;
		u.exactMatchTolerance = 1.0e-6f;
		u.tileGridX = tileGridX;
		u.tileGridY = tileGridY;

		id<MTLBuffer> tileBuf =
			[device_ newBufferWithLength:tileCount * sizeof( PlateRoiReduceTileResult )
								 options:MTLResourceStorageModeShared];
		if ( tileBuf == nil ) {
			outError = "Failed to allocate ROI tile reduction buffer";
			return false;
		}
		std::memset( tileBuf.contents, 0, tileCount * sizeof( PlateRoiReduceTileResult ) );

		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		id<MTLComputeCommandEncoder> enc = ( cmd != nil ) ? [cmd computeCommandEncoder] : nil;
		if ( cmd == nil || enc == nil ) {
			outError = "Failed to create Metal command buffer/encoder for ROI reduction";
			return false;
		}
		[enc setComputePipelineState:roiReducePso_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:tileBuf offset:0u atIndex:1u];
		[enc setTexture:leftRef atIndex:0u];
		[enc setTexture:rightEng atIndex:1u];
		[enc dispatchThreadgroups:MTLSizeMake( tileGridX, tileGridY, 1u )
			threadsPerThreadgroup:MTLSizeMake( tgW, tgH, 1u )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			outError = ( cmd.error != nil && cmd.error.localizedDescription != nil )
						   ? std::string( cmd.error.localizedDescription.UTF8String )
						   : std::string( "plateRoiErrorReduceKernel GPU execution failed" );
			return false;
		}

		const auto* tilesPtr = static_cast<const PlateRoiReduceTileResult*>( tileBuf.contents );
		outMetrics = reduceRoiTilesToMetrics( std::span<const PlateRoiReduceTileResult>( tilesPtr, tileCount ),
											  clamped, cfg, roiName, colorSpace,
											  static_cast<double>( valueScale ) );
		return true;
	}

	[[nodiscard]] bool evaluateRoiComparisonImages( const Rgba32fImage& leftRef, const Rgba32fImage& rightEng,
													const RoiRect& roi, const CaptureAndPlateStudioConfig& cfg,
													PixelRoiMetrics& outMetrics, std::string& outError,
													std::string_view roiName = "roi",
													PlateColorSpace colorSpace = kPlateColorSpaceRec709,
													float valueScale = 1.0f ) const {
		id<MTLTexture> leftTex = uploadRgba32fTexture( leftRef, MTLTextureUsageShaderRead );
		id<MTLTexture> rightTex = uploadRgba32fTexture( rightEng, MTLTextureUsageShaderRead );
		if ( leftTex == nil || rightTex == nil ) {
			outError = "Failed to upload Left/Right images to Metal textures";
			return false;
		}
		return evaluateRoiComparison( leftTex, rightTex, roi, cfg, outMetrics, outError, roiName, colorSpace,
									  valueScale );
	}

	[[nodiscard]] bool evaluateTemporalShimmer( id<MTLTexture> prevTex, id<MTLTexture> currTex,
												id<MTLTexture> nextTex,
												const PlateTemporalShimmerUniforms& rawUniforms,
												const CaptureAndPlateStudioConfig& cfg,
												TemporalShimmerReport& outReport, std::string& outError,
												std::string_view roiName = "roi",
												id<MTLTexture> debugMapOut = nil ) const {
		outError.clear();
		if ( !isInitialized() ) {
			outError = "PlateComparatorGpu is not initialized";
			return false;
		}
		if ( prevTex == nil || currTex == nil || nextTex == nil ) {
			outError = "One or more temporal frame textures are nil";
			return false;
		}
		const uint32_t commonW = static_cast<uint32_t>(
			std::min( { prevTex.width, currTex.width, nextTex.width } ) );
		const uint32_t commonH = static_cast<uint32_t>(
			std::min( { prevTex.height, currTex.height, nextTex.height } ) );
		const RoiRect clamped = rawUniforms.roi.clamped( commonW, commonH );
		if ( clamped.empty() ) {
			outError = "Temporal shimmer ROI is empty after clamping";
			return false;
		}

		const uint32_t tgW = std::clamp( cfg.gpuThreadgroupWidth, 1u, 16u );
		const uint32_t tgH = std::clamp( cfg.gpuThreadgroupHeight, 1u, 16u );
		const uint32_t tileGridX = ( clamped.width + tgW - 1u ) / tgW;
		const uint32_t tileGridY = ( clamped.height + tgH - 1u ) / tgH;
		const size_t tileCount = static_cast<size_t>( tileGridX ) * static_cast<size_t>( tileGridY );

		PlateTemporalShimmerUniforms u = rawUniforms;
		u.imageWidth = commonW;
		u.imageHeight = commonH;
		u.roi = clamped;
		u.tileGridX = tileGridX;
		u.tileGridY = tileGridY;
		if ( debugMapOut == nil ) {
			u.flags &= ~kShimmerFlagWriteDebugMap;
		}

		id<MTLBuffer> tileBuf =
			[device_ newBufferWithLength:tileCount * sizeof( PlateTemporalShimmerTileResult )
								 options:MTLResourceStorageModeShared];
		if ( tileBuf == nil ) {
			outError = "Failed to allocate temporal shimmer tile reduction buffer";
			return false;
		}
		std::memset( tileBuf.contents, 0, tileCount * sizeof( PlateTemporalShimmerTileResult ) );

		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		id<MTLComputeCommandEncoder> enc = ( cmd != nil ) ? [cmd computeCommandEncoder] : nil;
		if ( cmd == nil || enc == nil ) {
			outError = "Failed to create Metal command buffer/encoder for temporal shimmer";
			return false;
		}
		[enc setComputePipelineState:shimmerPso_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:tileBuf offset:0u atIndex:1u];
		[enc setTexture:prevTex atIndex:0u];
		[enc setTexture:currTex atIndex:1u];
		[enc setTexture:nextTex atIndex:2u];
		[enc setTexture:( debugMapOut != nil ? debugMapOut : dummyDebugTex_ ) atIndex:3u];
		[enc dispatchThreadgroups:MTLSizeMake( tileGridX, tileGridY, 1u )
			threadsPerThreadgroup:MTLSizeMake( tgW, tgH, 1u )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			outError = ( cmd.error != nil && cmd.error.localizedDescription != nil )
						   ? std::string( cmd.error.localizedDescription.UTF8String )
						   : std::string( "plateTemporalShimmerKernel GPU execution failed" );
			return false;
		}

		const auto* tilesPtr = static_cast<const PlateTemporalShimmerTileResult*>( tileBuf.contents );
		outReport = reduceShimmerTilesToReport(
			std::span<const PlateTemporalShimmerTileResult>( tilesPtr, tileCount ), u, cfg, roiName );
		return true;
	}

	[[nodiscard]] bool evaluateTemporalShimmerImages( const Rgba32fImage& prevImg,
													  const Rgba32fImage& currImg,
													  const Rgba32fImage& nextImg,
													  const PlateTemporalShimmerUniforms& uniforms,
													  const CaptureAndPlateStudioConfig& cfg,
													  TemporalShimmerReport& outReport, std::string& outError,
													  std::string_view roiName = "roi" ) const {
		id<MTLTexture> prevTex = uploadRgba32fTexture( prevImg, MTLTextureUsageShaderRead );
		id<MTLTexture> currTex = uploadRgba32fTexture( currImg, MTLTextureUsageShaderRead );
		id<MTLTexture> nextTex = uploadRgba32fTexture( nextImg, MTLTextureUsageShaderRead );
		if ( prevTex == nil || currTex == nil || nextTex == nil ) {
			outError = "Failed to upload temporal shimmer frames to Metal textures";
			return false;
		}
		return evaluateTemporalShimmer( prevTex, currTex, nextTex, uniforms, cfg, outReport, outError, roiName );
	}

private:
	id<MTLDevice> device_ = nil;
	id<MTLCommandQueue> queue_ = nil;
	id<MTLLibrary> library_ = nil;
	id<MTLComputePipelineState> compositePso_ = nil;
	id<MTLComputePipelineState> roiReducePso_ = nil;
	id<MTLComputePipelineState> shimmerPso_ = nil;
	id<MTLTexture> dummyDebugTex_ = nil;
};

#endif // __OBJC__

} // namespace engine::diagnostics::capture

#endif // ORRA_ENGINE_DIAGNOSTICS_CAPTURE_AND_PLATE_STUDIO_HPP_INCLUDED
