#pragma once
#ifndef ORRA_ENGINE_DIAGNOSTICS_BENCHMARK_BASELINE_STORE_H_INCLUDED
#define ORRA_ENGINE_DIAGNOSTICS_BENCHMARK_BASELINE_STORE_H_INCLUDED

// Pure C++20 trivially-copyable PODs, enums, ABI constants, and constexpr name
// helpers for OrraMetal's Versioned Raw-Sample Benchmark Baseline Store,
// Statistical Regression Gate (Welch t-test, Mann-Whitney U, deterministic
// bootstrap 95% CI), and Zero-Unmeasured-Multiplier Policy Auditor.
//
// Zero Objective-C, Metal, or project-specific dependencies.

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace engine::diagnostics::benchmarks {

// Immutable ABI / numerical tolerance constants (policy thresholds load strictly
// from Diagnostics/benchmark_baseline_store_config.json).
inline constexpr uint32_t kBenchmarkConfigSchemaVersion = 1u;
inline constexpr uint32_t kBaselineFileSchemaVersion = 1u;
inline constexpr double kComputedStatsToleranceAbs = 1.0e-4;
inline constexpr double kComputedStatsToleranceRel = 1.0e-5;

enum class BaselineStoreErrorCode : uint8_t {
	Ok = 0u,
	IoError = 1u,
	ParseError = 2u,
	SchemaMismatch = 3u,
	InsufficientSamples = 4u,
	NonFiniteSample = 5u,
	NegativeSample = 6u,
	TamperedComputedStats = 7u,
	MissingQuietLease = 8u,
	DuplicateSeries = 9u,
	InvalidField = 10u,
};

[[nodiscard]] constexpr std::string_view
baselineStoreErrorCodeName( BaselineStoreErrorCode code ) noexcept {
	switch ( code ) {
		case BaselineStoreErrorCode::Ok:
			return "Ok";
		case BaselineStoreErrorCode::IoError:
			return "IoError";
		case BaselineStoreErrorCode::ParseError:
			return "ParseError";
		case BaselineStoreErrorCode::SchemaMismatch:
			return "SchemaMismatch";
		case BaselineStoreErrorCode::InsufficientSamples:
			return "InsufficientSamples";
		case BaselineStoreErrorCode::NonFiniteSample:
			return "NonFiniteSample";
		case BaselineStoreErrorCode::NegativeSample:
			return "NegativeSample";
		case BaselineStoreErrorCode::TamperedComputedStats:
			return "TamperedComputedStats";
		case BaselineStoreErrorCode::MissingQuietLease:
			return "MissingQuietLease";
		case BaselineStoreErrorCode::DuplicateSeries:
			return "DuplicateSeries";
		case BaselineStoreErrorCode::InvalidField:
			return "InvalidField";
	}
	return "Unknown";
}

enum class RegressionVerdict : uint8_t {
	Pass = 0u,
	Improved = 1u,
	Regressed = 2u,
	InsufficientSamples = 3u,
	HardwareMismatch = 4u,
	InvalidInput = 5u,
};

[[nodiscard]] constexpr std::string_view regressionVerdictName( RegressionVerdict verdict ) noexcept {
	switch ( verdict ) {
		case RegressionVerdict::Pass:
			return "Pass";
		case RegressionVerdict::Improved:
			return "Improved";
		case RegressionVerdict::Regressed:
			return "Regressed";
		case RegressionVerdict::InsufficientSamples:
			return "InsufficientSamples";
		case RegressionVerdict::HardwareMismatch:
			return "HardwareMismatch";
		case RegressionVerdict::InvalidInput:
			return "InvalidInput";
	}
	return "Unknown";
}

enum class ClaimAuditStatus : uint8_t {
	Accepted = 0u,
	RejectedMissingSubjectSeries = 1u,
	RejectedMissingReferenceSeries = 2u,
	RejectedSceneFixtureMismatch = 3u,
	RejectedHardwareMismatch = 4u,
	RejectedUnverifiedQuietLease = 5u,
	RejectedInsufficientSamples = 6u,
	RejectedUnmeasuredMultiplierText = 7u,
	RejectedMultiplierMismatch = 8u,
	RejectedInvalidClaim = 9u,
};

[[nodiscard]] constexpr std::string_view claimAuditStatusName( ClaimAuditStatus status ) noexcept {
	switch ( status ) {
		case ClaimAuditStatus::Accepted:
			return "Accepted";
		case ClaimAuditStatus::RejectedMissingSubjectSeries:
			return "RejectedMissingSubjectSeries";
		case ClaimAuditStatus::RejectedMissingReferenceSeries:
			return "RejectedMissingReferenceSeries";
		case ClaimAuditStatus::RejectedSceneFixtureMismatch:
			return "RejectedSceneFixtureMismatch";
		case ClaimAuditStatus::RejectedHardwareMismatch:
			return "RejectedHardwareMismatch";
		case ClaimAuditStatus::RejectedUnverifiedQuietLease:
			return "RejectedUnverifiedQuietLease";
		case ClaimAuditStatus::RejectedInsufficientSamples:
			return "RejectedInsufficientSamples";
		case ClaimAuditStatus::RejectedUnmeasuredMultiplierText:
			return "RejectedUnmeasuredMultiplierText";
		case ClaimAuditStatus::RejectedMultiplierMismatch:
			return "RejectedMultiplierMismatch";
		case ClaimAuditStatus::RejectedInvalidClaim:
			return "RejectedInvalidClaim";
	}
	return "Unknown";
}

// Always derived strictly from rawSamplesMs; never authored by hand.
struct ComputedSampleStats {
	uint32_t sampleCount = 0u;
	uint32_t pad0 = 0u;
	double minMs = 0.0;
	double p50Ms = 0.0;
	double p95Ms = 0.0;
	double p99Ms = 0.0;
	double maxMs = 0.0;
	double meanMs = 0.0;
	double stddevMs = 0.0;
	double madMs = 0.0;

	[[nodiscard]] constexpr bool operator==( const ComputedSampleStats& ) const noexcept = default;
};

struct StatisticalGatePod {
	double medianRatio = 1.0;
	double medianDeltaPct = 0.0;
	double meanRatio = 1.0;
	double welchTStatistic = 0.0;
	double welchDegreesOfFreedom = 0.0;
	double welchTwoTailedPValue = 1.0;
	double mannWhitneyU = 0.0;
	double mannWhitneyZ = 0.0;
	double mannWhitneyTwoTailedPValue = 1.0;
	double bootstrapRatioCiLow = 1.0;
	double bootstrapRatioCiHigh = 1.0;
	RegressionVerdict verdict = RegressionVerdict::InvalidInput;
	bool statisticallySignificant = false;
	bool exceedsRegressionThreshold = false;
	uint8_t pad[5]{};

	[[nodiscard]] constexpr bool operator==( const StatisticalGatePod& ) const noexcept = default;
};

static_assert( std::is_trivially_copyable_v<ComputedSampleStats> );
static_assert( std::is_trivially_copyable_v<StatisticalGatePod> );

} // namespace engine::diagnostics::benchmarks

#endif // ORRA_ENGINE_DIAGNOSTICS_BENCHMARK_BASELINE_STORE_H_INCLUDED
