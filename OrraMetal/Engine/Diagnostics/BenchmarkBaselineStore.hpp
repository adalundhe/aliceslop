#pragma once
#ifndef ORRA_ENGINE_DIAGNOSTICS_BENCHMARK_BASELINE_STORE_HPP_INCLUDED
#define ORRA_ENGINE_DIAGNOSTICS_BENCHMARK_BASELINE_STORE_HPP_INCLUDED

// Pure C++20 / ObjC++ implementation of OrraMetal's Versioned Raw-Sample
// Benchmark Baseline Store, Statistical Regression Gate, and
// Zero-Unmeasured-Multiplier Policy Auditor:
//   - BenchmarkBaselineStoreConfig (strict mirrored Engine config schema)
//   - BenchmarkBaselineFile & BenchmarkSeries (stores EVERY raw sample,
//     hardware CPU/GPU/OS fingerprint, commit/content digest, quiet-lease
//     receipt, and recomputes p50/p95/p99/mean/min/max/stddev/mad directly
//     from raw samples — rejecting hand-typed or tampered summaries)
//   - compareAgainstBaseline (exact median ratio, Welch two-sample t-test
//     with exact incomplete-beta Student-t p-value, Mann-Whitney U rank test
//     with tie & continuity correction, and deterministic 95% bootstrap CI)
//   - auditComparisonClaim (rejects any Nx faster / Nx leaner ratio claim
//     unless BOTH subject and reference have recorded raw-sample arrays
//     measured on the same scene/fixture and matching hardware)

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.hpp"
#include "Engine/Diagnostics/BenchmarkBaselineStore.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <set>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#if defined( __APPLE__ ) || defined( __unix__ )
#include <unistd.h>
#endif

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::diagnostics::benchmarks {

// ============================================================================
// 1. Strict Mirrored Config Schema
//    Mirrors Engine/Config/Diagnostics/benchmark_baseline_store_config.json
// ============================================================================

struct BenchmarkBaselineStoreConfig {
	uint32_t schemaVersion = kBenchmarkConfigSchemaVersion;
	uint32_t baselineSchemaVersion = kBaselineFileSchemaVersion;
	uint32_t minRawSamples = 15u;
	uint32_t maxRawSamplesPerSeries = 100000u;
	double regressionThresholdPct = 5.0;
	double improvementThresholdPct = 5.0;
	double significanceAlpha = 0.05;
	uint32_t bootstrapResamples = 2000u;
	double bootstrapConfidenceLevel = 0.95;
	uint64_t bootstrapSeed = 1337ull;
	bool requireQuietLeaseReceipt = true;
	bool requireMatchingHardwareFingerprint = true;
	bool forbidUnmeasuredMultipliers = true;

	[[nodiscard]] static engine::core::ConfigResult<BenchmarkBaselineStoreConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		BenchmarkBaselineStoreConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( kBenchmarkConfigSchemaVersion );
		cfg.baselineSchemaVersion = r.requireUint( "baseline_schema_version", 1u, 100u );
		cfg.minRawSamples = r.requireUint( "min_raw_samples", 3u, 100000u );
		cfg.maxRawSamplesPerSeries = r.requireUint( "max_raw_samples_per_series", 3u, 10000000u );
		cfg.regressionThresholdPct = r.requireDouble( "regression_threshold_pct", 0.01, 1000.0 );
		cfg.improvementThresholdPct = r.requireDouble( "improvement_threshold_pct", 0.01, 1000.0 );
		cfg.significanceAlpha = r.requireDouble( "significance_alpha", 1.0e-6, 0.5 );
		cfg.bootstrapResamples = r.requireUint( "bootstrap_resamples", 100u, 100000u );
		cfg.bootstrapConfidenceLevel = r.requireDouble( "bootstrap_confidence_level", 0.5, 0.999 );
		cfg.bootstrapSeed = static_cast<uint64_t>(
			r.requireInt64( "bootstrap_seed", 1, std::numeric_limits<int64_t>::max() ) );
		cfg.requireQuietLeaseReceipt = r.requireBool( "require_quiet_lease_receipt" );
		cfg.requireMatchingHardwareFingerprint = r.requireBool( "require_matching_hardware_fingerprint" );
		cfg.forbidUnmeasuredMultipliers = r.requireBool( "forbid_unmeasured_multipliers" );

		if ( r.ok() && cfg.minRawSamples > cfg.maxRawSamplesPerSeries ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "min_raw_samples",
					"min_raw_samples must be <= max_raw_samples_per_series" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<BenchmarkBaselineStoreConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<BenchmarkBaselineStoreConfig>( std::move( cfg ) );
	}
};

[[nodiscard]] inline engine::core::ConfigResult<const BenchmarkBaselineStoreConfig*>
loadBenchmarkBaselineStoreConfig( engine::core::ConfigRegistry& registry ) {
	return registry.loadEngine<BenchmarkBaselineStoreConfig>( "Diagnostics/BenchmarkBaselineStore" );
}

// ============================================================================
// 2. Typed Store Error, Hardware Fingerprint, Series & Baseline File Types
// ============================================================================

struct BaselineStoreError {
	BaselineStoreErrorCode code = BaselineStoreErrorCode::Ok;
	std::string context{};
	std::string message{};

	[[nodiscard]] std::string format() const {
		std::string out = "[";
		out.append( baselineStoreErrorCodeName( code ) );
		out.append( "] " );
		if ( !context.empty() ) {
			out.append( context );
			out.append( ": " );
		}
		out.append( message );
		return out;
	}
};

template <class T> using BaselineResult = engine::fx::Result<T, BaselineStoreError>;

template <class T> [[nodiscard]] inline BaselineResult<T> baselineOk( T value ) {
	return BaselineResult<T>::success( std::move( value ) );
}

template <class T> [[nodiscard]] inline BaselineResult<T> baselineErr( BaselineStoreError err ) {
	return BaselineResult<T>::failure( std::move( err ) );
}

struct HardwareFingerprint {
	std::string cpuModel{};
	std::string gpuModel{};
	std::string osVersion{};
	std::string osBuild{};
	std::string arch{};
	uint32_t perfCoreCount = 0u;
	uint32_t effCoreCount = 0u;
	uint32_t totalPhysicalCores = 0u;
	uint64_t physicalMemoryBytes = 0ull;

	[[nodiscard]] bool matchesHardware( const HardwareFingerprint& other ) const noexcept {
		return cpuModel == other.cpuModel && gpuModel == other.gpuModel && arch == other.arch &&
			   perfCoreCount == other.perfCoreCount && effCoreCount == other.effCoreCount &&
			   totalPhysicalCores == other.totalPhysicalCores &&
			   physicalMemoryBytes == other.physicalMemoryBytes;
	}
};

[[nodiscard]] inline HardwareFingerprint
captureCurrentHardwareFingerprint( std::string_view gpuModelName = {} ) {
	HardwareFingerprint hw{};
	const auto topo = engine::core::platform::queryCpuTopology();
	(void)engine::core::platform::queryOsVersion( &hw.osVersion, &hw.osBuild, nullptr );
#if defined( __APPLE__ )
	hw.cpuModel =
		engine::core::platform::detail::platform_probe::sysctlReadString( "machdep.cpu.brand_string" );
	hw.arch = engine::core::platform::detail::platform_probe::sysctlReadString( "hw.machine" );
#endif
	if ( hw.cpuModel.empty() ) {
		hw.cpuModel = "unknown_cpu";
	}
	if ( hw.arch.empty() ) {
		hw.arch = "unknown_arch";
	}
	hw.gpuModel = gpuModelName.empty() ? std::string( "unspecified_gpu" ) : std::string( gpuModelName );
	hw.perfCoreCount = topo.perfCoreCount;
	hw.effCoreCount = topo.effCoreCount;
	hw.totalPhysicalCores = topo.totalPhysicalCores;
	hw.physicalMemoryBytes = topo.physicalMemoryBytes;
	return hw;
}

#ifdef __OBJC__
[[nodiscard]] inline HardwareFingerprint captureCurrentHardwareFingerprint( id<MTLDevice> device ) {
	std::string gpuName;
	if ( device != nil && device.name != nil ) {
		gpuName = std::string( [device.name UTF8String] );
	}
	return captureCurrentHardwareFingerprint( gpuName );
}
#endif

// ============================================================================
// 3. Exact Statistical Computations From Raw Sample Arrays
// ============================================================================

namespace detail::bench_stats {

inline constexpr uint64_t kFnvOffsetBasis64 = 14695981039346656037ull;
inline constexpr uint64_t kFnvPrime64 = 1099511628211ull;

[[nodiscard]] inline uint64_t hashText64( std::string_view text ) noexcept {
	uint64_t h = kFnvOffsetBasis64;
	for ( const unsigned char ch : text ) {
		h ^= static_cast<uint64_t>( ch );
		h *= kFnvPrime64;
	}
	h ^= static_cast<uint64_t>( text.size() ) * 0x9e3779b97f4a7c15ull;
	h ^= h >> 33u;
	h *= 0xff51afd7ed558ccdull;
	h ^= h >> 33u;
	return h;
}

class SplitMix64 {
	uint64_t state_;

public:
	explicit constexpr SplitMix64( uint64_t seed ) noexcept
		: state_( seed == 0ull ? 0x9e3779b97f4a7c15ull : seed ) {}

	[[nodiscard]] constexpr uint64_t next() noexcept {
		uint64_t z = ( state_ += 0x9e3779b97f4a7c15ull );
		z = ( z ^ ( z >> 30u ) ) * 0xbf58476d1ce4e5b9ull;
		z = ( z ^ ( z >> 27u ) ) * 0x94d049bb133111ebull;
		return z ^ ( z >> 31u );
	}
};

// R-7 linear interpolation percentile over a non-empty sorted ascending slice.
[[nodiscard]] inline double percentileFromSorted( std::span<const double> sorted, double q ) noexcept {
	const size_t n = sorted.size();
	if ( n == 0u ) {
		return 0.0;
	}
	if ( n == 1u ) {
		return sorted[0];
	}
	const double clampedQ = std::clamp( q, 0.0, 1.0 );
	const double pos = clampedQ * static_cast<double>( n - 1u );
	const size_t lo = static_cast<size_t>( std::floor( pos ) );
	const size_t hi = std::min( n - 1u, lo + 1u );
	const double frac = pos - static_cast<double>( lo );
	return sorted[lo] + frac * ( sorted[hi] - sorted[lo] );
}

// Fast O(N) exact median via nth_element (matches R-7 p50 bit-for-bit).
[[nodiscard]] inline double exactMedianInPlace( std::vector<double>& scratch ) noexcept {
	const size_t n = scratch.size();
	if ( n == 0u ) {
		return 0.0;
	}
	const size_t mid = n / 2u;
	std::nth_element( scratch.begin(), scratch.begin() + static_cast<std::ptrdiff_t>( mid ),
					  scratch.end() );
	const double hi = scratch[mid];
	if ( ( n & 1u ) != 0u ) {
		return hi;
	}
	const double lo = *std::max_element( scratch.begin(), scratch.begin() + static_cast<std::ptrdiff_t>( mid ) );
	return 0.5 * ( lo + hi );
}

// Continued fraction evaluation for regularized incomplete beta I_x(a, b).
[[nodiscard]] inline double betaContinuedFraction( double a, double b, double x ) noexcept {
	constexpr int kMaxIterations = 250;
	constexpr double kEps = 3.0e-12;
	constexpr double kFpMin = 1.0e-300;

	const double qab = a + b;
	const double qap = a + 1.0;
	const double qam = a - 1.0;

	double c = 1.0;
	double d = 1.0 - qab * x / qap;
	if ( std::abs( d ) < kFpMin ) {
		d = kFpMin;
	}
	d = 1.0 / d;
	double h = d;

	for ( int m = 1; m <= kMaxIterations; ++m ) {
		const double dm = static_cast<double>( m );
		const double m2 = 2.0 * dm;

		double aa = dm * ( b - dm ) * x / ( ( qam + m2 ) * ( a + m2 ) );
		d = 1.0 + aa * d;
		if ( std::abs( d ) < kFpMin ) {
			d = kFpMin;
		}
		c = 1.0 + aa / c;
		if ( std::abs( c ) < kFpMin ) {
			c = kFpMin;
		}
		d = 1.0 / d;
		h *= d * c;

		aa = -( a + dm ) * ( qab + dm ) * x / ( ( a + m2 ) * ( qap + m2 ) );
		d = 1.0 + aa * d;
		if ( std::abs( d ) < kFpMin ) {
			d = kFpMin;
		}
		c = 1.0 + aa / c;
		if ( std::abs( c ) < kFpMin ) {
			c = kFpMin;
		}
		d = 1.0 / d;
		const double delta = d * c;
		h *= delta;
		if ( std::abs( delta - 1.0 ) < kEps ) {
			break;
		}
	}
	return h;
}

[[nodiscard]] inline double regularizedIncompleteBeta( double x, double a, double b ) noexcept {
	if ( x <= 0.0 ) {
		return 0.0;
	}
	if ( x >= 1.0 ) {
		return 1.0;
	}
	const double logBt = std::lgamma( a + b ) - std::lgamma( a ) - std::lgamma( b ) +
						 a * std::log( x ) + b * std::log( 1.0 - x );
	const double bt = std::exp( logBt );
	if ( x < ( a + 1.0 ) / ( a + b + 2.0 ) ) {
		return std::clamp( bt * betaContinuedFraction( a, b, x ) / a, 0.0, 1.0 );
	}
	return std::clamp( 1.0 - bt * betaContinuedFraction( b, a, 1.0 - x ) / b, 0.0, 1.0 );
}

[[nodiscard]] inline double studentTTwoTailedPValue( double tStat, double df ) noexcept {
	if ( !std::isfinite( tStat ) ) {
		return 0.0;
	}
	if ( df <= 0.0 || !std::isfinite( df ) ) {
		return 1.0;
	}
	const double t2 = tStat * tStat;
	const double x = df / ( df + t2 );
	return std::clamp( regularizedIncompleteBeta( x, 0.5 * df, 0.5 ), 0.0, 1.0 );
}

inline void computeWelchTTest( std::span<const double> baseline, std::span<const double> candidate,
							   double& outT, double& outDf, double& outTwoTailedP ) noexcept {
	outT = 0.0;
	outDf = 0.0;
	outTwoTailedP = 1.0;
	const size_t n1 = baseline.size();
	const size_t n2 = candidate.size();
	if ( n1 < 2u || n2 < 2u ) {
		return;
	}

	auto meanAndVar = []( std::span<const double> xs, double& meanOut, double& varOut ) noexcept {
		double sum = 0.0;
		for ( const double v : xs ) {
			sum += v;
		}
		meanOut = sum / static_cast<double>( xs.size() );
		double sq = 0.0;
		for ( const double v : xs ) {
			const double diff = v - meanOut;
			sq += diff * diff;
		}
		varOut = sq / static_cast<double>( xs.size() - 1u );
	};

	double m1 = 0.0;
	double v1 = 0.0;
	double m2 = 0.0;
	double v2 = 0.0;
	meanAndVar( baseline, m1, v1 );
	meanAndVar( candidate, m2, v2 );

	const double se1 = v1 / static_cast<double>( n1 );
	const double se2 = v2 / static_cast<double>( n2 );
	const double seSum = se1 + se2;
	if ( seSum <= 0.0 ) {
		if ( std::abs( m2 - m1 ) <= 1.0e-15 ) {
			outT = 0.0;
			outDf = static_cast<double>( n1 + n2 - 2u );
			outTwoTailedP = 1.0;
		} else {
			outT = ( m2 > m1 ) ? 1.0e9 : -1.0e9;
			outDf = static_cast<double>( n1 + n2 - 2u );
			outTwoTailedP = 0.0;
		}
		return;
	}

	outT = ( m2 - m1 ) / std::sqrt( seSum );
	const double denom = ( se1 * se1 ) / static_cast<double>( n1 - 1u ) +
						 ( se2 * se2 ) / static_cast<double>( n2 - 1u );
	outDf = denom > 0.0 ? ( ( seSum * seSum ) / denom ) : static_cast<double>( n1 + n2 - 2u );
	outTwoTailedP = studentTTwoTailedPValue( outT, outDf );
}

inline void computeMannWhitneyU( std::span<const double> baseline, std::span<const double> candidate,
								 double& outU, double& outZ, double& outTwoTailedP ) {
	outU = 0.0;
	outZ = 0.0;
	outTwoTailedP = 1.0;
	const size_t n1 = baseline.size();
	const size_t n2 = candidate.size();
	if ( n1 == 0u || n2 == 0u ) {
		return;
	}

	struct TaggedSample {
		double value = 0.0;
		uint8_t isCandidate = 0u;
	};
	std::vector<TaggedSample> combined;
	combined.reserve( n1 + n2 );
	for ( const double v : baseline ) {
		combined.push_back( TaggedSample{ v, 0u } );
	}
	for ( const double v : candidate ) {
		combined.push_back( TaggedSample{ v, 1u } );
	}
	std::sort( combined.begin(), combined.end(),
			   []( const TaggedSample& a, const TaggedSample& b ) noexcept { return a.value < b.value; } );

	double rankSumCandidate = 0.0;
	double tieTermSum = 0.0;
	const size_t totalN = combined.size();
	size_t i = 0u;
	while ( i < totalN ) {
		size_t j = i + 1u;
		while ( j < totalN && combined[j].value == combined[i].value ) {
			++j;
		}
		const double avgRank = 0.5 * static_cast<double>( ( i + 1u ) + j );
		const double tieCount = static_cast<double>( j - i );
		if ( j - i > 1u ) {
			tieTermSum += ( tieCount * tieCount * tieCount - tieCount );
		}
		for ( size_t k = i; k < j; ++k ) {
			if ( combined[k].isCandidate != 0u ) {
				rankSumCandidate += avgRank;
			}
		}
		i = j;
	}

	const double dn1 = static_cast<double>( n1 );
	const double dn2 = static_cast<double>( n2 );
	const double dN = static_cast<double>( totalN );
	const double u2 = rankSumCandidate - 0.5 * dn2 * ( dn2 + 1.0 );
	const double u1 = dn1 * dn2 - u2;
	outU = std::min( u1, u2 );

	const double meanU = 0.5 * dn1 * dn2;
	double tieCorrection = 0.0;
	if ( totalN > 1u ) {
		tieCorrection = tieTermSum / ( dN * ( dN - 1.0 ) );
	}
	const double varU = ( dn1 * dn2 / 12.0 ) * ( ( dN + 1.0 ) - tieCorrection );
	if ( varU <= 0.0 ) {
		outZ = 0.0;
		outTwoTailedP = 1.0;
		return;
	}
	const double diff = std::abs( u2 - meanU );
	const double continuity = std::max( 0.0, diff - 0.5 );
	const double sign = ( u2 >= meanU ) ? 1.0 : -1.0;
	outZ = sign * ( continuity / std::sqrt( varU ) );
	outTwoTailedP = std::clamp( std::erfc( std::abs( outZ ) / std::sqrt( 2.0 ) ), 0.0, 1.0 );
}

inline void computeDeterministicBootstrapMedianRatioCi( std::span<const double> denomSamples,
														std::span<const double> numerSamples,
														uint32_t resamples, double confidenceLevel,
														uint64_t seed, double& outCiLow,
														double& outCiHigh ) {
	outCiLow = 1.0;
	outCiHigh = 1.0;
	const size_t nDenom = denomSamples.size();
	const size_t nNumer = numerSamples.size();
	if ( nDenom == 0u || nNumer == 0u || resamples == 0u ) {
		return;
	}

	SplitMix64 rng( seed );
	std::vector<double> scratchDenom( nDenom, 0.0 );
	std::vector<double> scratchNumer( nNumer, 0.0 );
	std::vector<double> ratios;
	ratios.reserve( resamples );

	for ( uint32_t b = 0u; b < resamples; ++b ) {
		for ( size_t i = 0u; i < nDenom; ++i ) {
			scratchDenom[i] = denomSamples[static_cast<size_t>( rng.next() % nDenom )];
		}
		for ( size_t i = 0u; i < nNumer; ++i ) {
			scratchNumer[i] = numerSamples[static_cast<size_t>( rng.next() % nNumer )];
		}
		const double medDenom = exactMedianInPlace( scratchDenom );
		const double medNumer = exactMedianInPlace( scratchNumer );
		if ( medDenom > 0.0 ) {
			ratios.push_back( medNumer / medDenom );
		} else if ( medNumer == 0.0 ) {
			ratios.push_back( 1.0 );
		}
	}

	if ( ratios.empty() ) {
		return;
	}
	std::sort( ratios.begin(), ratios.end() );
	const double tail = 0.5 * ( 1.0 - std::clamp( confidenceLevel, 0.5, 0.999 ) );
	outCiLow = percentileFromSorted( ratios, tail );
	outCiHigh = percentileFromSorted( ratios, 1.0 - tail );
}

inline void appendStrictJsonDouble( std::string& out, double value ) {
	if ( !std::isfinite( value ) ) {
		throw std::invalid_argument( "non-finite double forbidden in strict RFC 8259 JSON" );
	}
	if ( value == 0.0 ) {
		value = 0.0;
	}
	std::array<char, 64> buf{};
	const auto [end, ec] =
		std::to_chars( buf.data(), buf.data() + buf.size(), value, std::chars_format::general );
	if ( ec != std::errc{} ) {
		throw std::runtime_error( "failed to format finite double for JSON output" );
	}
	out.append( buf.data(), static_cast<size_t>( end - buf.data() ) );
}

[[nodiscard]] inline bool statWithinTolerance( double a, double b ) noexcept {
	const double scale = std::max( std::abs( a ), std::abs( b ) );
	const double tol = std::max( kComputedStatsToleranceAbs, kComputedStatsToleranceRel * scale );
	return std::abs( a - b ) <= tol;
}

} // namespace detail::bench_stats

[[nodiscard]] inline BaselineResult<ComputedSampleStats>
computeSampleStats( std::span<const double> rawSamplesMs, std::string_view context = {} ) {
	if ( rawSamplesMs.empty() ) {
		return baselineErr<ComputedSampleStats>( BaselineStoreError{
			BaselineStoreErrorCode::InsufficientSamples,
			std::string( context ),
			"cannot compute benchmark statistics from an empty raw sample array",
		} );
	}

	std::vector<double> sorted;
	sorted.reserve( rawSamplesMs.size() );
	double sum = 0.0;
	for ( size_t i = 0u; i < rawSamplesMs.size(); ++i ) {
		const double s = rawSamplesMs[i];
		if ( !std::isfinite( s ) ) {
			return baselineErr<ComputedSampleStats>( BaselineStoreError{
				BaselineStoreErrorCode::NonFiniteSample,
				std::string( context ),
				"non-finite raw sample at index " + std::to_string( i ),
			} );
		}
		if ( s < 0.0 ) {
			return baselineErr<ComputedSampleStats>( BaselineStoreError{
				BaselineStoreErrorCode::NegativeSample,
				std::string( context ),
				"negative raw sample at index " + std::to_string( i ),
			} );
		}
		sorted.push_back( s );
		sum += s;
	}

	std::sort( sorted.begin(), sorted.end() );
	ComputedSampleStats stats{};
	stats.sampleCount = static_cast<uint32_t>( sorted.size() );
	stats.minMs = sorted.front();
	stats.p50Ms = detail::bench_stats::percentileFromSorted( sorted, 0.50 );
	stats.p95Ms = detail::bench_stats::percentileFromSorted( sorted, 0.95 );
	stats.p99Ms = detail::bench_stats::percentileFromSorted( sorted, 0.99 );
	stats.maxMs = sorted.back();
	stats.meanMs = sum / static_cast<double>( sorted.size() );

	if ( sorted.size() >= 2u ) {
		double sq = 0.0;
		for ( const double s : sorted ) {
			const double diff = s - stats.meanMs;
			sq += diff * diff;
		}
		stats.stddevMs = std::sqrt( sq / static_cast<double>( sorted.size() - 1u ) );
	} else {
		stats.stddevMs = 0.0;
	}

	std::vector<double> absDevs;
	absDevs.reserve( sorted.size() );
	for ( const double s : sorted ) {
		absDevs.push_back( std::abs( s - stats.p50Ms ) );
	}
	std::sort( absDevs.begin(), absDevs.end() );
	stats.madMs = detail::bench_stats::percentileFromSorted( absDevs, 0.50 );

	return baselineOk<ComputedSampleStats>( stats );
}

struct BenchmarkSeries {
	std::string benchmarkId{};
	std::string sceneFixtureId{};
	std::string subjectName{};
	std::string unit = "ms";
	std::vector<double> rawSamplesMs{};
	uint32_t warmupSamplesDiscarded = 0u;
	bool lowerIsBetter = true;

	[[nodiscard]] BaselineResult<ComputedSampleStats> computeStats() const {
		return computeSampleStats( rawSamplesMs, benchmarkId + "/" + subjectName );
	}
};

struct BenchmarkBaselineFile {
	uint32_t baselineSchemaVersion = kBaselineFileSchemaVersion;
	std::string baselineId{};
	std::string createdUtcIso8601{};
	std::string gitCommitOrContentDigest{};
	bool quietLeaseVerified = false;
	std::string quietLeaseReceiptId{};
	HardwareFingerprint hardware{};
	std::vector<BenchmarkSeries> series{};

	[[nodiscard]] const BenchmarkSeries* findSeries( std::string_view benchmarkId,
													 std::string_view sceneFixtureId,
													 std::string_view subjectName ) const noexcept {
		for ( const auto& s : series ) {
			if ( s.benchmarkId == benchmarkId && s.sceneFixtureId == sceneFixtureId &&
				 s.subjectName == subjectName ) {
				return &s;
			}
		}
		return nullptr;
	}

	[[nodiscard]] const BenchmarkSeries*
	findSeriesIgnoringFixture( std::string_view benchmarkId, std::string_view subjectName ) const noexcept {
		for ( const auto& s : series ) {
			if ( s.benchmarkId == benchmarkId && s.subjectName == subjectName ) {
				return &s;
			}
		}
		return nullptr;
	}
};

// ============================================================================
// 4. Baseline Validation, Strict RFC 8259 JSON Serialization & Atomic Persistence
// ============================================================================

[[nodiscard]] inline BaselineResult<engine::fx::Unit>
validateBaselineFile( const BenchmarkBaselineFile& file, const BenchmarkBaselineStoreConfig& cfg ) {
	if ( file.baselineSchemaVersion != cfg.baselineSchemaVersion ) {
		return baselineErr<engine::fx::Unit>( BaselineStoreError{
			BaselineStoreErrorCode::SchemaMismatch,
			file.baselineId,
			"baseline schema_version " + std::to_string( file.baselineSchemaVersion ) + " != expected " +
				std::to_string( cfg.baselineSchemaVersion ),
		} );
	}
	if ( file.baselineId.empty() ) {
		return baselineErr<engine::fx::Unit>( BaselineStoreError{
			BaselineStoreErrorCode::InvalidField,
			{},
			"baseline_id must not be empty",
		} );
	}
	if ( file.gitCommitOrContentDigest.empty() ) {
		return baselineErr<engine::fx::Unit>( BaselineStoreError{
			BaselineStoreErrorCode::InvalidField,
			file.baselineId,
			"git_commit_or_digest must not be empty",
		} );
	}
	if ( cfg.requireQuietLeaseReceipt &&
		 ( !file.quietLeaseVerified || file.quietLeaseReceiptId.empty() ) ) {
		return baselineErr<engine::fx::Unit>( BaselineStoreError{
			BaselineStoreErrorCode::MissingQuietLease,
			file.baselineId,
			"quiet lease receipt is required (quiet_lease_verified=true and non-empty receipt id)",
		} );
	}
	if ( file.hardware.cpuModel.empty() || file.hardware.gpuModel.empty() || file.hardware.osVersion.empty() ||
		 file.hardware.arch.empty() || file.hardware.totalPhysicalCores == 0u ) {
		return baselineErr<engine::fx::Unit>( BaselineStoreError{
			BaselineStoreErrorCode::InvalidField,
			file.baselineId,
			"hardware fingerprint fields (cpu, gpu, os, arch, total_physical_cores) are required",
		} );
	}
	if ( file.series.empty() ) {
		return baselineErr<engine::fx::Unit>( BaselineStoreError{
			BaselineStoreErrorCode::InsufficientSamples,
			file.baselineId,
			"baseline file must contain at least one raw-sample benchmark series",
		} );
	}

	std::set<std::tuple<std::string, std::string, std::string>> seenKeys;
	for ( const auto& s : file.series ) {
		if ( s.benchmarkId.empty() || s.sceneFixtureId.empty() || s.subjectName.empty() || s.unit.empty() ) {
			return baselineErr<engine::fx::Unit>( BaselineStoreError{
				BaselineStoreErrorCode::InvalidField,
				file.baselineId,
				"series benchmark_id, scene_fixture_id, subject_name, and unit must not be empty",
			} );
		}
		const auto key = std::make_tuple( s.benchmarkId, s.sceneFixtureId, s.subjectName );
		if ( !seenKeys.insert( key ).second ) {
			return baselineErr<engine::fx::Unit>( BaselineStoreError{
				BaselineStoreErrorCode::DuplicateSeries,
				s.benchmarkId + "@" + s.sceneFixtureId + "/" + s.subjectName,
				"duplicate benchmark series key in baseline file",
			} );
		}
		if ( s.rawSamplesMs.size() < static_cast<size_t>( cfg.minRawSamples ) ) {
			return baselineErr<engine::fx::Unit>( BaselineStoreError{
				BaselineStoreErrorCode::InsufficientSamples,
				s.benchmarkId + "/" + s.subjectName,
				"raw sample count " + std::to_string( s.rawSamplesMs.size() ) + " < min_raw_samples " +
					std::to_string( cfg.minRawSamples ),
			} );
		}
		if ( s.rawSamplesMs.size() > static_cast<size_t>( cfg.maxRawSamplesPerSeries ) ) {
			return baselineErr<engine::fx::Unit>( BaselineStoreError{
				BaselineStoreErrorCode::InvalidField,
				s.benchmarkId + "/" + s.subjectName,
				"raw sample count exceeds max_raw_samples_per_series",
			} );
		}
		auto statsRes = s.computeStats();
		if ( !statsRes ) {
			return baselineErr<engine::fx::Unit>( std::move( statsRes ).error() );
		}
	}

	return baselineOk<engine::fx::Unit>( engine::fx::Unit{} );
}

[[nodiscard]] inline BaselineResult<std::string>
serializeBaselineFileJson( const BenchmarkBaselineFile& file, const BenchmarkBaselineStoreConfig& cfg ) {
	if ( auto valid = validateBaselineFile( file, cfg ); !valid ) {
		return baselineErr<std::string>( std::move( valid ).error() );
	}

	using engine::core::platform::detail::use_registry::appendEscapedJsonString;
	using detail::bench_stats::appendStrictJsonDouble;

	std::string out;
	out.reserve( 1024u + file.series.size() * 512u );
	out.append( "{\n" );
	out.append( "  \"schema_version\": " + std::to_string( file.baselineSchemaVersion ) + ",\n" );
	out.append( "  \"baseline_id\": " );
	appendEscapedJsonString( out, file.baselineId );
	out.append( ",\n  \"created_utc\": " );
	appendEscapedJsonString( out, file.createdUtcIso8601 );
	out.append( ",\n  \"git_commit_or_digest\": " );
	appendEscapedJsonString( out, file.gitCommitOrContentDigest );
	out.append( ",\n  \"quiet_lease_verified\": " );
	out.append( file.quietLeaseVerified ? "true" : "false" );
	out.append( ",\n  \"quiet_lease_receipt_id\": " );
	appendEscapedJsonString( out, file.quietLeaseReceiptId );

	out.append( ",\n  \"hardware\": {\n" );
	out.append( "    \"cpu_model\": " );
	appendEscapedJsonString( out, file.hardware.cpuModel );
	out.append( ",\n    \"gpu_model\": " );
	appendEscapedJsonString( out, file.hardware.gpuModel );
	out.append( ",\n    \"os_version\": " );
	appendEscapedJsonString( out, file.hardware.osVersion );
	out.append( ",\n    \"os_build\": " );
	appendEscapedJsonString( out, file.hardware.osBuild );
	out.append( ",\n    \"arch\": " );
	appendEscapedJsonString( out, file.hardware.arch );
	out.append( ",\n    \"perf_cores\": " + std::to_string( file.hardware.perfCoreCount ) );
	out.append( ",\n    \"eff_cores\": " + std::to_string( file.hardware.effCoreCount ) );
	out.append( ",\n    \"total_physical_cores\": " + std::to_string( file.hardware.totalPhysicalCores ) );
	out.append( ",\n    \"physical_memory_bytes\": " +
				std::to_string( file.hardware.physicalMemoryBytes ) );
	out.append( "\n  },\n  \"series\": [\n" );

	for ( size_t i = 0u; i < file.series.size(); ++i ) {
		const auto& s = file.series[i];
		auto statsRes = s.computeStats();
		if ( !statsRes ) {
			return baselineErr<std::string>( std::move( statsRes ).error() );
		}
		const ComputedSampleStats& st = statsRes.value();

		if ( i > 0u ) {
			out.append( ",\n" );
		}
		out.append( "    {\n" );
		out.append( "      \"benchmark_id\": " );
		appendEscapedJsonString( out, s.benchmarkId );
		out.append( ",\n      \"scene_fixture_id\": " );
		appendEscapedJsonString( out, s.sceneFixtureId );
		out.append( ",\n      \"subject_name\": " );
		appendEscapedJsonString( out, s.subjectName );
		out.append( ",\n      \"unit\": " );
		appendEscapedJsonString( out, s.unit );
		out.append( ",\n      \"warmup_samples_discarded\": " +
					std::to_string( s.warmupSamplesDiscarded ) );
		out.append( ",\n      \"lower_is_better\": " );
		out.append( s.lowerIsBetter ? "true" : "false" );
		out.append( ",\n      \"raw_samples_ms\": [" );
		for ( size_t k = 0u; k < s.rawSamplesMs.size(); ++k ) {
			if ( k > 0u ) {
				out.append( ", " );
			}
			appendStrictJsonDouble( out, s.rawSamplesMs[k] );
		}
		out.append( "],\n      \"computed_stats\": {\n" );
		out.append( "        \"sample_count\": " + std::to_string( st.sampleCount ) + ",\n" );
		out.append( "        \"min_ms\": " );
		appendStrictJsonDouble( out, st.minMs );
		out.append( ",\n        \"p50_ms\": " );
		appendStrictJsonDouble( out, st.p50Ms );
		out.append( ",\n        \"p95_ms\": " );
		appendStrictJsonDouble( out, st.p95Ms );
		out.append( ",\n        \"p99_ms\": " );
		appendStrictJsonDouble( out, st.p99Ms );
		out.append( ",\n        \"max_ms\": " );
		appendStrictJsonDouble( out, st.maxMs );
		out.append( ",\n        \"mean_ms\": " );
		appendStrictJsonDouble( out, st.meanMs );
		out.append( ",\n        \"stddev_ms\": " );
		appendStrictJsonDouble( out, st.stddevMs );
		out.append( ",\n        \"mad_ms\": " );
		appendStrictJsonDouble( out, st.madMs );
		out.append( "\n      }\n    }" );
	}

	out.append( "\n  ]\n}\n" );
	return baselineOk<std::string>( std::move( out ) );
}

[[nodiscard]] inline BaselineResult<BenchmarkBaselineFile>
parseBaselineFileJson( std::string_view jsonText, const BenchmarkBaselineStoreConfig& cfg,
					   std::string_view filePath = "<memory>" ) {
	auto docRes = engine::core::parseConfigJson( jsonText, filePath );
	if ( !docRes ) {
		return baselineErr<BenchmarkBaselineFile>( BaselineStoreError{
			BaselineStoreErrorCode::ParseError,
			std::string( filePath ),
			docRes.error().format(),
		} );
	}
	if ( !docRes.value().isObject() ) {
		return baselineErr<BenchmarkBaselineFile>( BaselineStoreError{
			BaselineStoreErrorCode::ParseError,
			std::string( filePath ),
			"baseline root JSON value must be an object",
		} );
	}

	const auto& rootObj = docRes.value().asObject();
	engine::core::ConfigReader r( rootObj, filePath );
	BenchmarkBaselineFile file{};
	file.baselineSchemaVersion = r.requireSchemaVersion( cfg.baselineSchemaVersion );
	file.baselineId = r.requireString( "baseline_id" );
	file.createdUtcIso8601 = r.requireString( "created_utc", true );
	file.gitCommitOrContentDigest = r.requireString( "git_commit_or_digest" );
	file.quietLeaseVerified = r.requireBool( "quiet_lease_verified" );
	file.quietLeaseReceiptId = r.requireString( "quiet_lease_receipt_id", true );

	r.requireObject( "hardware", [&]( engine::core::ConfigReader& hr ) {
		file.hardware.cpuModel = hr.requireString( "cpu_model" );
		file.hardware.gpuModel = hr.requireString( "gpu_model" );
		file.hardware.osVersion = hr.requireString( "os_version" );
		file.hardware.osBuild = hr.requireString( "os_build", true );
		file.hardware.arch = hr.requireString( "arch" );
		file.hardware.perfCoreCount = hr.requireUint( "perf_cores", 0u, 1024u );
		file.hardware.effCoreCount = hr.requireUint( "eff_cores", 0u, 1024u );
		file.hardware.totalPhysicalCores = hr.requireUint( "total_physical_cores", 1u, 1024u );
		file.hardware.physicalMemoryBytes = static_cast<uint64_t>(
			hr.requireInt64( "physical_memory_bytes", 0, std::numeric_limits<int64_t>::max() ) );
	} );

	std::optional<BaselineStoreError> tamperErr;
	r.requireObjectArray(
		"series", 1u, 10000u, [&]( size_t /*idx*/, engine::core::ConfigReader& sr ) {
			BenchmarkSeries s{};
			s.benchmarkId = sr.requireString( "benchmark_id" );
			s.sceneFixtureId = sr.requireString( "scene_fixture_id" );
			s.subjectName = sr.requireString( "subject_name" );
			s.unit = sr.requireString( "unit" );
			s.warmupSamplesDiscarded = sr.requireUint( "warmup_samples_discarded", 0u, 1000000u );
			s.lowerIsBetter = sr.requireBool( "lower_is_better" );

			const engine::core::ConfigArray* rawArr =
				sr.requireArray( "raw_samples_ms", 1u, cfg.maxRawSamplesPerSeries );
			if ( rawArr != nullptr ) {
				s.rawSamplesMs.reserve( rawArr->size() );
				for ( size_t k = 0u; k < rawArr->size(); ++k ) {
					const auto& elem = ( *rawArr )[k];
					if ( !elem.isNumber() ) {
						sr.fail( engine::core::ConfigErrorCode::TypeMismatch, "raw_samples_ms",
								 "expected numeric raw sample" );
						break;
					}
					const double v = elem.asNumber();
					if ( !std::isfinite( v ) || v < 0.0 ) {
						sr.fail( engine::core::ConfigErrorCode::RangeViolation, "raw_samples_ms",
								 "raw sample must be finite and >= 0" );
						break;
					}
					s.rawSamplesMs.push_back( v );
				}
			}

			// Verify serialized computed_stats strictly matches recomputed raw statistics
			// so hand-typed or forged summary numbers are always rejected loudly!
			ComputedSampleStats claimedStats{};
			bool sawComputedStats = false;
			sr.requireObject( "computed_stats", [&]( engine::core::ConfigReader& cr ) {
				sawComputedStats = true;
				claimedStats.sampleCount = cr.requireUint( "sample_count", 1u, cfg.maxRawSamplesPerSeries );
				claimedStats.minMs = cr.requireDoubleAtLeast( "min_ms", 0.0 );
				claimedStats.p50Ms = cr.requireDoubleAtLeast( "p50_ms", 0.0 );
				claimedStats.p95Ms = cr.requireDoubleAtLeast( "p95_ms", 0.0 );
				claimedStats.p99Ms = cr.requireDoubleAtLeast( "p99_ms", 0.0 );
				claimedStats.maxMs = cr.requireDoubleAtLeast( "max_ms", 0.0 );
				claimedStats.meanMs = cr.requireDoubleAtLeast( "mean_ms", 0.0 );
				claimedStats.stddevMs = cr.requireDoubleAtLeast( "stddev_ms", 0.0 );
				claimedStats.madMs = cr.requireDoubleAtLeast( "mad_ms", 0.0 );
			} );

			if ( sr.ok() && sawComputedStats && !s.rawSamplesMs.empty() ) {
				auto recomputedRes = s.computeStats();
				if ( recomputedRes ) {
					const ComputedSampleStats& actual = recomputedRes.value();
					const bool mismatch =
						claimedStats.sampleCount != actual.sampleCount ||
						!detail::bench_stats::statWithinTolerance( claimedStats.minMs, actual.minMs ) ||
						!detail::bench_stats::statWithinTolerance( claimedStats.p50Ms, actual.p50Ms ) ||
						!detail::bench_stats::statWithinTolerance( claimedStats.p95Ms, actual.p95Ms ) ||
						!detail::bench_stats::statWithinTolerance( claimedStats.p99Ms, actual.p99Ms ) ||
						!detail::bench_stats::statWithinTolerance( claimedStats.maxMs, actual.maxMs ) ||
						!detail::bench_stats::statWithinTolerance( claimedStats.meanMs, actual.meanMs ) ||
						!detail::bench_stats::statWithinTolerance( claimedStats.stddevMs, actual.stddevMs ) ||
						!detail::bench_stats::statWithinTolerance( claimedStats.madMs, actual.madMs );
					if ( mismatch && !tamperErr.has_value() ) {
						tamperErr = BaselineStoreError{
							BaselineStoreErrorCode::TamperedComputedStats,
							s.benchmarkId + "/" + s.subjectName,
							"serialized computed_stats disagree with raw_samples_ms (hand-typed or "
							"tampered summary rejected)",
						};
					}
				}
			}

			file.series.push_back( std::move( s ) );
		} );

	if ( auto st = r.finishStrict(); !st ) {
		const auto& ce = st.error();
		const BaselineStoreErrorCode code =
			( ce.code == engine::core::ConfigErrorCode::SchemaVersionMismatch )
				? BaselineStoreErrorCode::SchemaMismatch
				: BaselineStoreErrorCode::ParseError;
		return baselineErr<BenchmarkBaselineFile>( BaselineStoreError{
			code,
			std::string( filePath ),
			ce.format(),
		} );
	}
	if ( tamperErr.has_value() ) {
		return baselineErr<BenchmarkBaselineFile>( std::move( *tamperErr ) );
	}
	if ( auto valid = validateBaselineFile( file, cfg ); !valid ) {
		return baselineErr<BenchmarkBaselineFile>( std::move( valid ).error() );
	}
	return baselineOk<BenchmarkBaselineFile>( std::move( file ) );
}

[[nodiscard]] inline BaselineResult<engine::fx::Unit>
saveBaselineFile( const std::filesystem::path& path, const BenchmarkBaselineFile& file,
				  const BenchmarkBaselineStoreConfig& cfg ) {
	auto jsonRes = serializeBaselineFileJson( file, cfg );
	if ( !jsonRes ) {
		return baselineErr<engine::fx::Unit>( std::move( jsonRes ).error() );
	}

	std::error_code ec;
	if ( path.has_parent_path() ) {
		std::filesystem::create_directories( path.parent_path(), ec );
		if ( ec ) {
			return baselineErr<engine::fx::Unit>( BaselineStoreError{
				BaselineStoreErrorCode::IoError,
				path.string(),
				"failed to create parent directory: " + ec.message(),
			} );
		}
	}

#if defined( __APPLE__ ) || defined( __unix__ )
	const std::string pidSuffix = std::to_string( static_cast<long long>( ::getpid() ) );
#else
	const std::string pidSuffix = "tmp";
#endif
	const std::filesystem::path tempPath = path.string() + "." + pidSuffix + ".tmp";
	{
		std::ofstream out( tempPath, std::ios::binary | std::ios::trunc );
		if ( !out ) {
			return baselineErr<engine::fx::Unit>( BaselineStoreError{
				BaselineStoreErrorCode::IoError,
				tempPath.string(),
				"failed to open temporary baseline file for writing",
			} );
		}
		out.write( jsonRes.value().data(), static_cast<std::streamsize>( jsonRes.value().size() ) );
		out.flush();
		if ( !out.good() ) {
			std::filesystem::remove( tempPath, ec );
			return baselineErr<engine::fx::Unit>( BaselineStoreError{
				BaselineStoreErrorCode::IoError,
				tempPath.string(),
				"I/O error while writing baseline file",
			} );
		}
	}

	std::filesystem::rename( tempPath, path, ec );
	if ( ec ) {
		std::error_code rmEc;
		std::filesystem::remove( tempPath, rmEc );
		return baselineErr<engine::fx::Unit>( BaselineStoreError{
			BaselineStoreErrorCode::IoError,
			path.string(),
			"atomic rename failed: " + ec.message(),
		} );
	}
	return baselineOk<engine::fx::Unit>( engine::fx::Unit{} );
}

[[nodiscard]] inline BaselineResult<BenchmarkBaselineFile>
loadBaselineFile( const std::filesystem::path& path, const BenchmarkBaselineStoreConfig& cfg ) {
	std::ifstream in( path, std::ios::binary );
	if ( !in ) {
		return baselineErr<BenchmarkBaselineFile>( BaselineStoreError{
			BaselineStoreErrorCode::IoError,
			path.string(),
			"failed to open baseline file for reading",
		} );
	}
	std::ostringstream oss;
	oss << in.rdbuf();
	if ( in.bad() ) {
		return baselineErr<BenchmarkBaselineFile>( BaselineStoreError{
			BaselineStoreErrorCode::IoError,
			path.string(),
			"I/O error while reading baseline file",
		} );
	}
	return parseBaselineFileJson( oss.str(), cfg, path.string() );
}

// ============================================================================
// 5. Statistical Regression Gate (Welch t, Mann-Whitney U, 95% Bootstrap CI)
// ============================================================================

struct RegressionComparisonResult {
	StatisticalGatePod gate{};
	std::string benchmarkId{};
	std::string sceneFixtureId{};
	std::string subjectName{};
	ComputedSampleStats baselineStats{};
	ComputedSampleStats candidateStats{};
	std::string summary{};
};

[[nodiscard]] inline RegressionComparisonResult
compareAgainstBaseline( const BenchmarkSeries& baseline, const BenchmarkSeries& candidate,
						const BenchmarkBaselineStoreConfig& cfg,
						const HardwareFingerprint* baselineHw = nullptr,
						const HardwareFingerprint* candidateHw = nullptr ) {
	RegressionComparisonResult res{};
	res.benchmarkId = candidate.benchmarkId.empty() ? baseline.benchmarkId : candidate.benchmarkId;
	res.sceneFixtureId =
		candidate.sceneFixtureId.empty() ? baseline.sceneFixtureId : candidate.sceneFixtureId;
	res.subjectName = candidate.subjectName.empty() ? baseline.subjectName : candidate.subjectName;

	if ( baseline.sceneFixtureId != candidate.sceneFixtureId ||
		 baseline.lowerIsBetter != candidate.lowerIsBetter ) {
		res.gate.verdict = RegressionVerdict::InvalidInput;
		res.summary = "baseline and candidate differ in scene_fixture_id or lower_is_better polarity";
		return res;
	}

	if ( cfg.requireMatchingHardwareFingerprint && baselineHw != nullptr && candidateHw != nullptr &&
		 !baselineHw->matchesHardware( *candidateHw ) ) {
		res.gate.verdict = RegressionVerdict::HardwareMismatch;
		res.summary = "hardware fingerprint mismatch between baseline (" + baselineHw->cpuModel + " / " +
					  baselineHw->gpuModel + ") and candidate (" + candidateHw->cpuModel + " / " +
					  candidateHw->gpuModel + ")";
		return res;
	}

	if ( baseline.rawSamplesMs.size() < static_cast<size_t>( cfg.minRawSamples ) ||
		 candidate.rawSamplesMs.size() < static_cast<size_t>( cfg.minRawSamples ) ) {
		res.gate.verdict = RegressionVerdict::InsufficientSamples;
		res.summary = "insufficient raw samples (baseline=" +
					  std::to_string( baseline.rawSamplesMs.size() ) +
					  ", candidate=" + std::to_string( candidate.rawSamplesMs.size() ) +
					  ", required>=" + std::to_string( cfg.minRawSamples ) + ")";
		return res;
	}

	auto baseStatsRes = baseline.computeStats();
	auto candStatsRes = candidate.computeStats();
	if ( !baseStatsRes || !candStatsRes ) {
		res.gate.verdict = RegressionVerdict::InvalidInput;
		res.summary = !baseStatsRes ? baseStatsRes.error().format() : candStatsRes.error().format();
		return res;
	}
	res.baselineStats = baseStatsRes.value();
	res.candidateStats = candStatsRes.value();

	if ( res.baselineStats.p50Ms <= 0.0 ) {
		res.gate.verdict = RegressionVerdict::InvalidInput;
		res.summary = "baseline median must be > 0 for ratio regression analysis";
		return res;
	}

	res.gate.medianRatio = res.candidateStats.p50Ms / res.baselineStats.p50Ms;
	res.gate.medianDeltaPct = ( res.gate.medianRatio - 1.0 ) * 100.0;
	res.gate.meanRatio =
		res.baselineStats.meanMs > 0.0 ? ( res.candidateStats.meanMs / res.baselineStats.meanMs ) : 1.0;

	detail::bench_stats::computeWelchTTest( baseline.rawSamplesMs, candidate.rawSamplesMs,
											res.gate.welchTStatistic, res.gate.welchDegreesOfFreedom,
											res.gate.welchTwoTailedPValue );
	detail::bench_stats::computeMannWhitneyU( baseline.rawSamplesMs, candidate.rawSamplesMs,
											  res.gate.mannWhitneyU, res.gate.mannWhitneyZ,
											  res.gate.mannWhitneyTwoTailedPValue );

	const uint64_t bootSeed = cfg.bootstrapSeed ^ detail::bench_stats::hashText64( res.benchmarkId ) ^
							  ( detail::bench_stats::hashText64( res.sceneFixtureId ) << 1u );
	detail::bench_stats::computeDeterministicBootstrapMedianRatioCi(
		baseline.rawSamplesMs, candidate.rawSamplesMs, cfg.bootstrapResamples,
		cfg.bootstrapConfidenceLevel, bootSeed, res.gate.bootstrapRatioCiLow,
		res.gate.bootstrapRatioCiHigh );

	const bool pSignificant = ( res.gate.welchTwoTailedPValue < cfg.significanceAlpha ) ||
							  ( res.gate.mannWhitneyTwoTailedPValue < cfg.significanceAlpha );
	const bool ciExcludesUnity =
		( res.gate.bootstrapRatioCiLow > 1.0 ) || ( res.gate.bootstrapRatioCiHigh < 1.0 );
	res.gate.statisticallySignificant = pSignificant && ciExcludesUnity;

	if ( baseline.lowerIsBetter ) {
		const double regLimit = 1.0 + ( cfg.regressionThresholdPct / 100.0 );
		const double impLimit = std::max( 0.0, 1.0 - ( cfg.improvementThresholdPct / 100.0 ) );
		res.gate.exceedsRegressionThreshold = res.gate.medianRatio > regLimit;
		if ( res.gate.exceedsRegressionThreshold &&
			 ( res.gate.statisticallySignificant || res.gate.bootstrapRatioCiLow > 1.0 ) ) {
			res.gate.verdict = RegressionVerdict::Regressed;
		} else if ( res.gate.medianRatio < impLimit && res.gate.statisticallySignificant &&
					res.gate.bootstrapRatioCiHigh < 1.0 ) {
			res.gate.verdict = RegressionVerdict::Improved;
		} else {
			res.gate.verdict = RegressionVerdict::Pass;
		}
	} else {
		const double regLimit = std::max( 0.0, 1.0 - ( cfg.regressionThresholdPct / 100.0 ) );
		const double impLimit = 1.0 + ( cfg.improvementThresholdPct / 100.0 );
		res.gate.exceedsRegressionThreshold = res.gate.medianRatio < regLimit;
		if ( res.gate.exceedsRegressionThreshold &&
			 ( res.gate.statisticallySignificant || res.gate.bootstrapRatioCiHigh < 1.0 ) ) {
			res.gate.verdict = RegressionVerdict::Regressed;
		} else if ( res.gate.medianRatio > impLimit && res.gate.statisticallySignificant &&
					res.gate.bootstrapRatioCiLow > 1.0 ) {
			res.gate.verdict = RegressionVerdict::Improved;
		} else {
			res.gate.verdict = RegressionVerdict::Pass;
		}
	}

	std::ostringstream oss;
	oss << "[" << regressionVerdictName( res.gate.verdict ) << "] " << res.benchmarkId << " ("
		<< res.sceneFixtureId << ") ratio=" << res.gate.medianRatio << " (" << res.gate.medianDeltaPct
		<< "%) ci95=[" << res.gate.bootstrapRatioCiLow << ", " << res.gate.bootstrapRatioCiHigh
		<< "] welch_p=" << res.gate.welchTwoTailedPValue
		<< " mwu_p=" << res.gate.mannWhitneyTwoTailedPValue;
	res.summary = oss.str();
	return res;
}

[[nodiscard]] inline RegressionComparisonResult
compareAgainstBaseline( const BenchmarkBaselineFile& baselineFile,
						const BenchmarkBaselineFile& candidateFile, std::string_view benchmarkId,
						std::string_view sceneFixtureId, std::string_view subjectName,
						const BenchmarkBaselineStoreConfig& cfg ) {
	RegressionComparisonResult errRes{};
	errRes.benchmarkId = std::string( benchmarkId );
	errRes.sceneFixtureId = std::string( sceneFixtureId );
	errRes.subjectName = std::string( subjectName );

	if ( cfg.requireQuietLeaseReceipt &&
		 ( !baselineFile.quietLeaseVerified || baselineFile.quietLeaseReceiptId.empty() ||
		   !candidateFile.quietLeaseVerified || candidateFile.quietLeaseReceiptId.empty() ) ) {
		errRes.gate.verdict = RegressionVerdict::InvalidInput;
		errRes.summary = "both baseline and candidate must have verified quiet-lease receipts";
		return errRes;
	}
	const BenchmarkSeries* baseSeries = baselineFile.findSeries( benchmarkId, sceneFixtureId, subjectName );
	const BenchmarkSeries* candSeries =
		candidateFile.findSeries( benchmarkId, sceneFixtureId, subjectName );
	if ( baseSeries == nullptr || candSeries == nullptr ) {
		errRes.gate.verdict = RegressionVerdict::InvalidInput;
		errRes.summary = "matching benchmark series not found in both baseline and candidate files";
		return errRes;
	}
	return compareAgainstBaseline( *baseSeries, *candSeries, cfg, &baselineFile.hardware,
								   &candidateFile.hardware );
}

// ============================================================================
// 6. Zero-Unmeasured-Multiplier Policy (`auditComparisonClaim`)
// ============================================================================

struct ComparisonClaim {
	std::string claimText{};
	std::string benchmarkId{};
	std::string sceneFixtureId{};
	std::string subjectName{};
	std::string referenceName{};
	double claimedMultiplier = 0.0;
	double allowedRelativeDiscrepancyPct = 5.0;
};

struct ClaimAuditResult {
	ClaimAuditStatus status = ClaimAuditStatus::RejectedInvalidClaim;
	bool accepted = false;
	double claimedMultiplier = 0.0;
	double measuredMultiplier = 0.0;
	double bootstrapMultiplierCiLow = 0.0;
	double bootstrapMultiplierCiHigh = 0.0;
	uint32_t subjectSampleCount = 0u;
	uint32_t referenceSampleCount = 0u;
	std::string reason{};
};

// Detects comparative multiplier phrasing (`2.5x faster`, `3x leaner`, `10x speedup`, etc.)
// and extracts the first numeric multiplier if present.
[[nodiscard]] inline bool containsMultiplierClaimPattern( std::string_view text,
														  double* parsedMultiplierOut = nullptr ) {
	auto isWordChar = []( char ch ) noexcept {
		const unsigned char u = static_cast<unsigned char>( ch );
		return std::isalnum( u ) != 0 || ch == '_';
	};
	auto toLowerAscii = []( std::string_view s ) {
		std::string out;
		out.reserve( s.size() );
		for ( const char ch : s ) {
			out.push_back( static_cast<char>( std::tolower( static_cast<unsigned char>( ch ) ) ) );
		}
		return out;
	};

	const std::string lower = toLowerAscii( text );
	static constexpr std::array<std::string_view, 15> kComparativeKeywords = {
		"faster",	 "slower",	   "leaner",	"smaller",	"larger",
		"lower",	 "higher",	   "better",	"speedup",	"reduction",
		"throughput", "memory",	   "vram",		"times",	"less",
	};

	const size_t n = lower.size();
	for ( size_t i = 0u; i < n; ++i ) {
		if ( !std::isdigit( static_cast<unsigned char>( lower[i] ) ) ) {
			continue;
		}
		if ( i > 0u && isWordChar( lower[i - 1u] ) ) {
			continue;
		}
		size_t j = i;
		bool sawDot = false;
		while ( j < n ) {
			if ( std::isdigit( static_cast<unsigned char>( lower[j] ) ) ) {
				++j;
			} else if ( lower[j] == '.' && !sawDot && j + 1u < n &&
						std::isdigit( static_cast<unsigned char>( lower[j + 1u] ) ) ) {
				sawDot = true;
				++j;
			} else {
				break;
			}
		}
		// Expect `x` immediately after the number (not part of a hex literal or identifier).
		if ( j >= n || lower[j] != 'x' ) {
			i = j;
			continue;
		}
		if ( j + 1u < n && isWordChar( lower[j + 1u] ) ) {
			i = j;
			continue;
		}

		// Parse the numeric value.
		double mult = 0.0;
		const std::string_view numTok( lower.data() + i, j - i );
		if ( !engine::core::detail::parseStrictDouble( numTok, mult ) || mult <= 0.0 ) {
			i = j;
			continue;
		}

		// Check whether a comparative keyword appears nearby (within 40 chars before or after).
		const size_t winStart = ( i > 40u ) ? ( i - 40u ) : 0u;
		const size_t winEnd = std::min( n, j + 48u );
		const std::string_view window( lower.data() + winStart, winEnd - winStart );
		bool hasKeyword = false;
		for ( const auto kw : kComparativeKeywords ) {
			if ( window.find( kw ) != std::string_view::npos ) {
				hasKeyword = true;
				break;
			}
		}
		if ( hasKeyword ) {
			if ( parsedMultiplierOut != nullptr ) {
				*parsedMultiplierOut = mult;
			}
			return true;
		}
		i = j;
	}
	return false;
}

[[nodiscard]] inline ClaimAuditResult
auditComparisonClaim( const ComparisonClaim& claim, const BenchmarkBaselineFile& subjectFile,
					  const BenchmarkBaselineFile& referenceFile,
					  const BenchmarkBaselineStoreConfig& cfg ) {
	ClaimAuditResult res{};
	if ( claim.benchmarkId.empty() || claim.sceneFixtureId.empty() || claim.subjectName.empty() ||
		 claim.referenceName.empty() || claim.subjectName == claim.referenceName ) {
		res.status = ClaimAuditStatus::RejectedInvalidClaim;
		res.reason = "comparison claim requires non-empty benchmark_id, scene_fixture_id, distinct "
					 "subject_name and reference_name";
		return res;
	}

	double effectiveClaimed = claim.claimedMultiplier;
	double parsedFromText = 0.0;
	const bool textHasMultiplier = containsMultiplierClaimPattern( claim.claimText, &parsedFromText );
	if ( effectiveClaimed <= 0.0 && textHasMultiplier ) {
		effectiveClaimed = parsedFromText;
	}
	if ( !std::isfinite( effectiveClaimed ) || effectiveClaimed <= 0.0 ) {
		res.status = ClaimAuditStatus::RejectedInvalidClaim;
		res.reason = "comparison claim must specify a positive finite claimed multiplier";
		return res;
	}
	res.claimedMultiplier = effectiveClaimed;

	if ( cfg.requireQuietLeaseReceipt &&
		 ( !subjectFile.quietLeaseVerified || subjectFile.quietLeaseReceiptId.empty() ||
		   !referenceFile.quietLeaseVerified || referenceFile.quietLeaseReceiptId.empty() ) ) {
		res.status = ClaimAuditStatus::RejectedUnverifiedQuietLease;
		res.reason = "zero-unmeasured-multiplier policy requires verified quiet-lease receipts on both "
					 "subject and reference baselines";
		return res;
	}

	if ( cfg.requireMatchingHardwareFingerprint &&
		 !subjectFile.hardware.matchesHardware( referenceFile.hardware ) ) {
		res.status = ClaimAuditStatus::RejectedHardwareMismatch;
		res.reason = "subject and reference measurements were collected on different hardware fingerprints";
		return res;
	}

	const BenchmarkSeries* subjectSeries =
		subjectFile.findSeries( claim.benchmarkId, claim.sceneFixtureId, claim.subjectName );
	if ( subjectSeries == nullptr ) {
		if ( subjectFile.findSeriesIgnoringFixture( claim.benchmarkId, claim.subjectName ) != nullptr ) {
			res.status = ClaimAuditStatus::RejectedSceneFixtureMismatch;
			res.reason = "subject '" + claim.subjectName + "' has no raw-sample series on scene fixture '" +
						 claim.sceneFixtureId + "'";
		} else {
			res.status = ClaimAuditStatus::RejectedMissingSubjectSeries;
			res.reason = "unmeasured multiplier rejected: missing raw-sample series for subject '" +
						 claim.subjectName + "' on benchmark '" + claim.benchmarkId + "'";
		}
		return res;
	}

	const BenchmarkSeries* referenceSeries =
		referenceFile.findSeries( claim.benchmarkId, claim.sceneFixtureId, claim.referenceName );
	if ( referenceSeries == nullptr ) {
		if ( referenceFile.findSeriesIgnoringFixture( claim.benchmarkId, claim.referenceName ) !=
			 nullptr ) {
			res.status = ClaimAuditStatus::RejectedSceneFixtureMismatch;
			res.reason = "reference '" + claim.referenceName +
						 "' was measured on a different scene fixture than '" + claim.sceneFixtureId + "'";
		} else {
			res.status = ClaimAuditStatus::RejectedMissingReferenceSeries;
			res.reason = "unmeasured multiplier rejected: missing raw-sample series for reference '" +
						 claim.referenceName + "' on benchmark '" + claim.benchmarkId + "'";
		}
		return res;
	}

	if ( subjectSeries->lowerIsBetter != referenceSeries->lowerIsBetter ) {
		res.status = ClaimAuditStatus::RejectedInvalidClaim;
		res.reason = "subject and reference series disagree on lower_is_better polarity";
		return res;
	}

	res.subjectSampleCount = static_cast<uint32_t>( subjectSeries->rawSamplesMs.size() );
	res.referenceSampleCount = static_cast<uint32_t>( referenceSeries->rawSamplesMs.size() );
	if ( res.subjectSampleCount < cfg.minRawSamples || res.referenceSampleCount < cfg.minRawSamples ) {
		res.status = ClaimAuditStatus::RejectedInsufficientSamples;
		res.reason = "both subject and reference must have >= " + std::to_string( cfg.minRawSamples ) +
					 " raw samples (subject=" + std::to_string( res.subjectSampleCount ) +
					 ", reference=" + std::to_string( res.referenceSampleCount ) + ")";
		return res;
	}

	auto subjStatsRes = subjectSeries->computeStats();
	auto refStatsRes = referenceSeries->computeStats();
	if ( !subjStatsRes || !refStatsRes ) {
		res.status = ClaimAuditStatus::RejectedInvalidClaim;
		res.reason = !subjStatsRes ? subjStatsRes.error().format() : refStatsRes.error().format();
		return res;
	}
	const ComputedSampleStats& subjStats = subjStatsRes.value();
	const ComputedSampleStats& refStats = refStatsRes.value();
	if ( subjStats.p50Ms <= 0.0 || refStats.p50Ms <= 0.0 ) {
		res.status = ClaimAuditStatus::RejectedInvalidClaim;
		res.reason = "subject and reference medians must be strictly positive";
		return res;
	}

	const uint64_t seed = cfg.bootstrapSeed ^ detail::bench_stats::hashText64( claim.benchmarkId ) ^
						  detail::bench_stats::hashText64( claim.subjectName ) ^
						  ( detail::bench_stats::hashText64( claim.referenceName ) << 1u );
	if ( subjectSeries->lowerIsBetter ) {
		res.measuredMultiplier = refStats.p50Ms / subjStats.p50Ms;
		detail::bench_stats::computeDeterministicBootstrapMedianRatioCi(
			subjectSeries->rawSamplesMs, referenceSeries->rawSamplesMs, cfg.bootstrapResamples,
			cfg.bootstrapConfidenceLevel, seed, res.bootstrapMultiplierCiLow,
			res.bootstrapMultiplierCiHigh );
	} else {
		res.measuredMultiplier = subjStats.p50Ms / refStats.p50Ms;
		detail::bench_stats::computeDeterministicBootstrapMedianRatioCi(
			referenceSeries->rawSamplesMs, subjectSeries->rawSamplesMs, cfg.bootstrapResamples,
			cfg.bootstrapConfidenceLevel, seed, res.bootstrapMultiplierCiLow,
			res.bootstrapMultiplierCiHigh );
	}

	const double allowedPct = std::max( 0.0, claim.allowedRelativeDiscrepancyPct );
	const double relDiscrepancyPct =
		( std::abs( effectiveClaimed - res.measuredMultiplier ) / res.measuredMultiplier ) * 100.0;
	if ( cfg.forbidUnmeasuredMultipliers && relDiscrepancyPct > allowedPct ) {
		res.status = ClaimAuditStatus::RejectedMultiplierMismatch;
		std::ostringstream oss;
		oss << "claimed multiplier " << effectiveClaimed << "x disagrees with measured median ratio "
			<< res.measuredMultiplier << "x (discrepancy " << relDiscrepancyPct << "% > allowed "
			<< allowedPct << "%, ci95=[" << res.bootstrapMultiplierCiLow << ", "
			<< res.bootstrapMultiplierCiHigh << "])";
		res.reason = oss.str();
		return res;
	}

	res.status = ClaimAuditStatus::Accepted;
	res.accepted = true;
	std::ostringstream oss;
	oss << "accepted measured multiplier " << res.measuredMultiplier << "x (claimed " << effectiveClaimed
		<< "x, ci95=[" << res.bootstrapMultiplierCiLow << ", " << res.bootstrapMultiplierCiHigh
		<< "], n_subject=" << res.subjectSampleCount << ", n_reference=" << res.referenceSampleCount
		<< ")";
	res.reason = oss.str();
	return res;
}

[[nodiscard]] inline ClaimAuditResult
auditComparisonClaim( const ComparisonClaim& claim, const BenchmarkBaselineFile& baselineFile,
					  const BenchmarkBaselineStoreConfig& cfg ) {
	return auditComparisonClaim( claim, baselineFile, baselineFile, cfg );
}

// Audits a free-form benchmark report string: if it asserts any comparative multiplier
// (e.g. `3.2x faster`, `2x leaner`), it MUST be backed by at least one accepted measured
// ComparisonClaim against raw-sample series!
[[nodiscard]] inline ClaimAuditResult
auditReportTextForUnmeasuredClaims( std::string_view reportText,
									const std::vector<ComparisonClaim>& backingClaims,
									const BenchmarkBaselineFile& baselineFile,
									const BenchmarkBaselineStoreConfig& cfg ) {
	double textMult = 0.0;
	const bool hasMultPhrase = containsMultiplierClaimPattern( reportText, &textMult );
	if ( !hasMultPhrase ) {
		ClaimAuditResult ok{};
		ok.status = ClaimAuditStatus::Accepted;
		ok.accepted = true;
		ok.reason = "report text contains no comparative multiplier claims";
		return ok;
	}
	if ( backingClaims.empty() ) {
		ClaimAuditResult rej{};
		rej.status = ClaimAuditStatus::RejectedUnmeasuredMultiplierText;
		rej.claimedMultiplier = textMult;
		rej.reason = "report text asserts a comparative multiplier (" + std::to_string( textMult ) +
					 "x) with zero raw-sample backing claims";
		return rej;
	}
	for ( const auto& claim : backingClaims ) {
		ClaimAuditResult sub = auditComparisonClaim( claim, baselineFile, cfg );
		if ( !sub.accepted ) {
			return sub;
		}
	}
	ClaimAuditResult ok{};
	ok.status = ClaimAuditStatus::Accepted;
	ok.accepted = true;
	ok.claimedMultiplier = textMult;
	ok.reason = "all comparative multiplier claims in report text are backed by verified raw samples";
	return ok;
}

} // namespace engine::diagnostics::benchmarks

#endif // ORRA_ENGINE_DIAGNOSTICS_BENCHMARK_BASELINE_STORE_HPP_INCLUDED
