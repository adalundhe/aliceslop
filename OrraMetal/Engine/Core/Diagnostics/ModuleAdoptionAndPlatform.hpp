#pragma once
#ifndef ORRA_ENGINE_CORE_DIAGNOSTICS_MODULE_ADOPTION_AND_PLATFORM_HPP_INCLUDED
#define ORRA_ENGINE_CORE_DIAGNOSTICS_MODULE_ADOPTION_AND_PLATFORM_HPP_INCLUDED

// Pure C++20 / ObjC++ implementation of:
//   - ModuleAdoptionAndPlatformConfig (strict mirrored Engine config schema)
//   - Apple Silicon hardware topology discovery & topology-derived thread counts
//   - Explicit platform contract & startup Metal / Apple Silicon capability gate
//   - Direct pure-C++20 Mach-O 64-bit LC_SYMTAB / N_STAB (N_SO, N_OSO) / N_EXT parser
//   - Real computed ModuleAdoptionAuditor separating Core vs Frontier modules
//     across all 5 evidence tiers (included < compiled < linked < configured < ran)
//
// 100% Engine-generic: consumer source roots, build artifacts, binaries, and
// session receipts are passed explicitly via ModuleAdoptionAuditRequest.

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined( __APPLE__ )
#include <Availability.h>
#include <cxxabi.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <mach-o/stab.h>
#include <sys/sysctl.h>
#endif

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::core::platform {

// ============================================================================
// 1. Strict Mirrored Config Schema
//    Mirrors Engine/Config/Core/Diagnostics/module_adoption_and_platform_config.json
// ============================================================================

struct ModuleAdoptionAndPlatformConfig {
	uint32_t schemaVersion = kModuleAdoptionSchemaVersion;
	uint32_t minMacOsMajor = 14u;
	uint32_t minMacOsMinor = 0u;
	uint32_t minAppleGpuFamily = 7u;
	bool requireMetal31 = true;
	bool requireSimdgroupMatrix = true;
	bool requireStageBoundaryTimestampCounters = true;
	bool requireUnifiedMemory = true;
	bool requireRaytracing = false; // Optional by default; callers requiring RT opt in explicitly.
	bool failOnMissingPlatformFeature = true;
	uint32_t maxTrackedRanModules = kModuleUseRegistryCapacity;
	uint32_t maxSessionReceiptsRead = 40u;
	std::vector<std::string> frontierFolderMarkers{};
	std::vector<std::string> excludedEngineFolders{};
	std::vector<std::string> bareIncludeRoots{};
	uint32_t minRenderEncodeThreads = 2u;
	uint32_t minSimWorkerThreads = 2u;
	uint32_t minIoWorkerThreads = 1u;
	uint32_t minCompileWorkerThreads = 2u;

	[[nodiscard]] static engine::core::ConfigResult<ModuleAdoptionAndPlatformConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		ModuleAdoptionAndPlatformConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( kModuleAdoptionSchemaVersion );
		cfg.minMacOsMajor = r.requireUint( "min_macos_major", 11u, 99u );
		cfg.minMacOsMinor = r.requireUint( "min_macos_minor", 0u, 99u );
		cfg.minAppleGpuFamily = r.requireUint( "min_apple_gpu_family", 1u, 100u );
		cfg.requireMetal31 = r.requireBool( "require_metal31" );
		cfg.requireSimdgroupMatrix = r.requireBool( "require_simdgroup_matrix" );
		cfg.requireStageBoundaryTimestampCounters =
			r.requireBool( "require_stage_boundary_timestamp_counters" );
		cfg.requireUnifiedMemory = r.requireBool( "require_unified_memory" );
		cfg.requireRaytracing = r.requireBool( "require_raytracing" );
		cfg.failOnMissingPlatformFeature = r.requireBool( "fail_on_missing_platform_feature" );
		cfg.maxTrackedRanModules =
			r.requireUint( "max_tracked_ran_modules", 1u, kModuleUseRegistryCapacity );
		cfg.maxSessionReceiptsRead = r.requireUint( "max_session_receipts_read", 1u, 10000u );
		cfg.frontierFolderMarkers = r.requireStringVector( "frontier_folder_markers", 1u, 64u );
		cfg.excludedEngineFolders = r.requireStringVector( "excluded_engine_folders", 0u, 64u );
		cfg.bareIncludeRoots = r.requireStringVector( "bare_include_roots", 0u, 64u );
		cfg.minRenderEncodeThreads = r.requireUint( "min_render_encode_threads", 1u, 256u );
		cfg.minSimWorkerThreads = r.requireUint( "min_sim_worker_threads", 1u, 256u );
		cfg.minIoWorkerThreads = r.requireUint( "min_io_worker_threads", 1u, 256u );
		cfg.minCompileWorkerThreads = r.requireUint( "min_compile_worker_threads", 1u, 256u );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<ModuleAdoptionAndPlatformConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<ModuleAdoptionAndPlatformConfig>( std::move( cfg ) );
	}
};

[[nodiscard]] inline engine::core::ConfigResult<const ModuleAdoptionAndPlatformConfig*>
loadModuleAdoptionAndPlatformConfig( engine::core::ConfigRegistry& registry ) {
	auto res = registry.loadEngine<ModuleAdoptionAndPlatformConfig>(
		"Core/Diagnostics/ModuleAdoptionAndPlatform" );
	if ( res ) {
		ModuleUseRegistry::instance().setCapacityLimit( res.value()->maxTrackedRanModules );
	}
	return res;
}

// ============================================================================
// 2. Hardware Topology Discovery & Platform Capability Contract
// ============================================================================

namespace detail::platform_probe {

#if defined( __APPLE__ )
[[nodiscard]] inline bool sysctlReadUint32( const char* name, uint32_t& out ) noexcept {
	uint32_t val32 = 0u;
	size_t len = sizeof( val32 );
	if ( ::sysctlbyname( name, &val32, &len, nullptr, 0u ) == 0 && len == sizeof( val32 ) ) {
		out = val32;
		return true;
	}
	uint64_t val64 = 0ull;
	len = sizeof( val64 );
	if ( ::sysctlbyname( name, &val64, &len, nullptr, 0u ) == 0 && len == sizeof( val64 ) ) {
		out = static_cast<uint32_t>(
			std::min<uint64_t>( val64, std::numeric_limits<uint32_t>::max() ) );
		return true;
	}
	return false;
}

[[nodiscard]] inline bool sysctlReadUint64( const char* name, uint64_t& out ) noexcept {
	uint64_t val64 = 0ull;
	size_t len = sizeof( val64 );
	if ( ::sysctlbyname( name, &val64, &len, nullptr, 0u ) == 0 && len == sizeof( val64 ) ) {
		out = val64;
		return true;
	}
	uint32_t val32 = 0u;
	len = sizeof( val32 );
	if ( ::sysctlbyname( name, &val32, &len, nullptr, 0u ) == 0 && len == sizeof( val32 ) ) {
		out = static_cast<uint64_t>( val32 );
		return true;
	}
	return false;
}

[[nodiscard]] inline std::string sysctlReadString( const char* name ) {
	size_t len = 0u;
	if ( ::sysctlbyname( name, nullptr, &len, nullptr, 0u ) != 0 || len == 0u ) {
		return {};
	}
	std::string buf( len, '\0' );
	if ( ::sysctlbyname( name, buf.data(), &len, nullptr, 0u ) != 0 ) {
		return {};
	}
	while ( !buf.empty() && buf.back() == '\0' ) {
		buf.pop_back();
	}
	return buf;
}
#endif

inline bool parseDottedVersion( std::string_view text, uint32_t& outMajor, uint32_t& outMinor,
								uint32_t& outPatch ) noexcept {
	outMajor = 0u;
	outMinor = 0u;
	outPatch = 0u;
	if ( text.empty() ) {
		return false;
	}
	const char* cur = text.data();
	const char* const end = text.data() + text.size();

	auto readPart = [&]( uint32_t& dst ) -> bool {
		if ( cur >= end ) {
			return false;
		}
		uint32_t v = 0u;
		const auto [ptr, ec] = std::from_chars( cur, end, v );
		if ( ec != std::errc{} || ptr == cur ) {
			return false;
		}
		dst = v;
		cur = ptr;
		return true;
	};

	if ( !readPart( outMajor ) ) {
		return false;
	}
	if ( cur < end && *cur == '.' ) {
		++cur;
		if ( !readPart( outMinor ) ) {
			return false;
		}
	}
	if ( cur < end && *cur == '.' ) {
		++cur;
		(void)readPart( outPatch );
	}
	return true;
}

inline void decodeDeploymentTarget( uint32_t encoded, uint32_t& outMajor, uint32_t& outMinor,
									uint32_t& outPatch ) noexcept {
	if ( encoded >= 100000u ) {
		outMajor = encoded / 10000u;
		outMinor = ( encoded / 100u ) % 100u;
		outPatch = encoded % 100u;
	} else if ( encoded >= 1000u ) {
		outMajor = encoded / 100u;
		outMinor = ( encoded / 10u ) % 10u;
		outPatch = encoded % 10u;
	} else {
		outMajor = 0u;
		outMinor = 0u;
		outPatch = 0u;
	}
}

} // namespace detail::platform_probe

[[nodiscard]] inline OsVersionPod queryOsVersion( std::string* versionStringOut = nullptr,
												  std::string* buildStringOut = nullptr,
												  std::string* deploymentTargetStringOut = nullptr ) {
	OsVersionPod ver{};
#if defined( __MAC_OS_X_VERSION_MIN_REQUIRED )
	ver.deploymentTargetEncoded = static_cast<uint32_t>( __MAC_OS_X_VERSION_MIN_REQUIRED );
	detail::platform_probe::decodeDeploymentTarget( ver.deploymentTargetEncoded, ver.deploymentTargetMajor,
													ver.deploymentTargetMinor, ver.deploymentTargetPatch );
#endif
	if ( deploymentTargetStringOut != nullptr ) {
		*deploymentTargetStringOut = std::to_string( ver.deploymentTargetMajor ) + "." +
									 std::to_string( ver.deploymentTargetMinor ) + "." +
									 std::to_string( ver.deploymentTargetPatch );
	}

#if defined( __APPLE__ )
	const std::string prodVer = detail::platform_probe::sysctlReadString( "kern.osproductversion" );
	if ( !prodVer.empty() ) {
		(void)detail::platform_probe::parseDottedVersion( prodVer, ver.major, ver.minor, ver.patch );
		if ( versionStringOut != nullptr ) {
			*versionStringOut = prodVer;
		}
	}
	if ( buildStringOut != nullptr ) {
		*buildStringOut = detail::platform_probe::sysctlReadString( "kern.osversion" );
	}
#else
	if ( versionStringOut != nullptr ) {
		*versionStringOut = "0.0.0";
	}
	if ( buildStringOut != nullptr ) {
		buildStringOut->clear();
	}
#endif
	return ver;
}

// Pure topology-derived worker pool sizing. Zero hardcoded platform thread counts:
// every count scales strictly from observed P-core, E-core, and physical core counts.
inline void computeTopologyDerivedWorkers( CpuTopology& topo, uint32_t minRenderEncodeThreads,
										   uint32_t minSimWorkerThreads, uint32_t minIoWorkerThreads,
										   uint32_t minCompileWorkerThreads ) noexcept {
	const uint32_t total = topo.totalPhysicalCores > 0u ? topo.totalPhysicalCores : 1u;
	const uint32_t perf = topo.perfCoreCount > 0u ? topo.perfCoreCount : total;
	const uint32_t eff = topo.effCoreCount;

	const uint32_t renderRaw = perf >= 4u ? ( perf / 2u ) : ( perf > 1u ? ( perf - 1u ) : 1u );
	const uint32_t simRaw = perf > 1u ? ( perf - 1u ) : 1u;
	const uint32_t ioRaw = eff > 0u ? eff : std::max<uint32_t>( 1u, total / 4u );
	const uint32_t compileRaw = total > 1u ? ( total - 1u ) : 1u;

	const uint32_t renderFloor = std::min( std::max<uint32_t>( 1u, minRenderEncodeThreads ), total );
	const uint32_t simFloor = std::min( std::max<uint32_t>( 1u, minSimWorkerThreads ), total );
	const uint32_t ioFloor = std::min( std::max<uint32_t>( 1u, minIoWorkerThreads ), total );
	const uint32_t compileFloor = std::min( std::max<uint32_t>( 1u, minCompileWorkerThreads ), total );

	topo.renderEncodeThreads = std::min( total, std::max( renderFloor, renderRaw ) );
	topo.simWorkerThreads = std::min( total, std::max( simFloor, simRaw ) );
	topo.ioWorkerThreads = std::min( total, std::max( ioFloor, ioRaw ) );
	topo.compileWorkerThreads = std::min( total, std::max( compileFloor, compileRaw ) );
}

[[nodiscard]] inline CpuTopology queryCpuTopology( uint32_t minRenderEncodeThreads = 1u,
												   uint32_t minSimWorkerThreads = 1u,
												   uint32_t minIoWorkerThreads = 1u,
												   uint32_t minCompileWorkerThreads = 1u ) noexcept {
	CpuTopology topo{};
#if defined( __APPLE__ )
	uint32_t pCores = 0u;
	uint32_t eCores = 0u;
	uint32_t physCores = 0u;
	uint32_t logCores = 0u;
	uint32_t cacheLine = 0u;
	uint32_t l1d = 0u;
	uint32_t l2p = 0u;
	uint32_t l2e = 0u;
	uint64_t memBytes = 0ull;

	const bool hasPerf0 =
		detail::platform_probe::sysctlReadUint32( "hw.perflevel0.physicalcpu", pCores );
	const bool hasPerf1 =
		detail::platform_probe::sysctlReadUint32( "hw.perflevel1.physicalcpu", eCores );
	(void)detail::platform_probe::sysctlReadUint32( "hw.physicalcpu", physCores );
	(void)detail::platform_probe::sysctlReadUint32( "hw.logicalcpu", logCores );
	(void)detail::platform_probe::sysctlReadUint32( "hw.cachelinesize", cacheLine );
	if ( !detail::platform_probe::sysctlReadUint32( "hw.perflevel0.l1dcachesize", l1d ) ) {
		(void)detail::platform_probe::sysctlReadUint32( "hw.l1dcachesize", l1d );
	}
	if ( !detail::platform_probe::sysctlReadUint32( "hw.perflevel0.l2cachesize", l2p ) ) {
		(void)detail::platform_probe::sysctlReadUint32( "hw.l2cachesize", l2p );
	}
	(void)detail::platform_probe::sysctlReadUint32( "hw.perflevel1.l2cachesize", l2e );
	(void)detail::platform_probe::sysctlReadUint64( "hw.memsize", memBytes );

	if ( physCores == 0u ) {
		physCores = std::max<uint32_t>( 1u, pCores + eCores );
	}
	if ( logCores == 0u ) {
		logCores = physCores;
	}
	if ( !hasPerf0 || pCores == 0u ) {
		pCores = physCores;
	}

	topo.perfCoreCount = pCores;
	topo.effCoreCount = hasPerf1 ? eCores : 0u;
	topo.totalPhysicalCores = physCores;
	topo.totalLogicalCores = logCores;
	topo.cacheLineBytes = cacheLine;
	topo.l1DataCacheBytes = l1d;
	topo.l2PerfCacheBytes = l2p;
	topo.l2EffCacheBytes = l2e;
	topo.physicalMemoryBytes = memBytes;
	topo.heterogeneousAppleSilicon = ( topo.perfCoreCount > 0u && topo.effCoreCount > 0u );
#else
	topo.perfCoreCount = 1u;
	topo.effCoreCount = 0u;
	topo.totalPhysicalCores = 1u;
	topo.totalLogicalCores = 1u;
	topo.cacheLineBytes = 64u;
#endif
	computeTopologyDerivedWorkers( topo, minRenderEncodeThreads, minSimWorkerThreads, minIoWorkerThreads,
								   minCompileWorkerThreads );
	return topo;
}

[[nodiscard]] inline CpuTopology queryCpuTopology( const ModuleAdoptionAndPlatformConfig& cfg ) noexcept {
	return queryCpuTopology( cfg.minRenderEncodeThreads, cfg.minSimWorkerThreads, cfg.minIoWorkerThreads,
							 cfg.minCompileWorkerThreads );
}

struct PlatformCapabilities {
	PlatformCapabilitiesPod pod{};
	CpuTopology topology{};
	std::string osVersionString{};
	std::string osBuildString{};
	std::string deploymentTargetString{};
	std::string cpuBrandString{};
	std::string machineArchString{};
	std::string machineModelString{};
	std::string gpuDeviceName{};
};

struct PlatformCheckReport {
	bool passed = false;
	bool strictFailEnabled = true;
	PlatformCapabilities capabilities{};
	std::vector<std::string> missingCapabilities{};
	std::vector<std::string> diagnosticLines{};

	[[nodiscard]] std::string formatSummary() const {
		std::ostringstream oss;
		oss << "PlatformCheck[" << ( passed ? "PASS" : "FAIL" ) << "] os=" << capabilities.osVersionString
			<< " (minTarget=" << capabilities.deploymentTargetString << ")"
			<< " cpu=" << capabilities.cpuBrandString << " P=" << capabilities.topology.perfCoreCount
			<< " E=" << capabilities.topology.effCoreCount
			<< " phys=" << capabilities.topology.totalPhysicalCores
			<< " workers(render=" << capabilities.topology.renderEncodeThreads
			<< ",sim=" << capabilities.topology.simWorkerThreads
			<< ",io=" << capabilities.topology.ioWorkerThreads
			<< ",compile=" << capabilities.topology.compileWorkerThreads << ")"
			<< " gpu=\"" << capabilities.gpuDeviceName << "\""
			<< " appleFamily=" << capabilities.pod.detectedAppleGpuFamily;
		if ( !missingCapabilities.empty() ) {
			oss << " missing=[";
			for ( size_t i = 0u; i < missingCapabilities.size(); ++i ) {
				if ( i > 0u ) {
					oss << ", ";
				}
				oss << missingCapabilities[i];
			}
			oss << "]";
		}
		return oss.str();
	}

	[[nodiscard]] std::string toJson() const {
		std::string out;
		out.reserve( 1024u );
		out.append( "{\n" );
		out.append( "  \"schema_version\": 1,\n" );
		out.append( "  \"passed\": " );
		out.append( passed ? "true" : "false" );
		out.append( ",\n  \"strict_fail_enabled\": " );
		out.append( strictFailEnabled ? "true" : "false" );
		out.append( ",\n  \"os\": {\n" );
		out.append( "    \"version\": " );
		detail::use_registry::appendEscapedJsonString( out, capabilities.osVersionString );
		out.append( ",\n    \"build\": " );
		detail::use_registry::appendEscapedJsonString( out, capabilities.osBuildString );
		out.append( ",\n    \"deployment_target\": " );
		detail::use_registry::appendEscapedJsonString( out, capabilities.deploymentTargetString );
		out.append( ",\n    \"major\": " + std::to_string( capabilities.pod.osVersion.major ) );
		out.append( ",\n    \"minor\": " + std::to_string( capabilities.pod.osVersion.minor ) );
		out.append( ",\n    \"patch\": " + std::to_string( capabilities.pod.osVersion.patch ) );
		out.append( "\n  },\n  \"topology\": {\n" );
		out.append( "    \"cpu_brand\": " );
		detail::use_registry::appendEscapedJsonString( out, capabilities.cpuBrandString );
		out.append( ",\n    \"arch\": " );
		detail::use_registry::appendEscapedJsonString( out, capabilities.machineArchString );
		out.append( ",\n    \"model\": " );
		detail::use_registry::appendEscapedJsonString( out, capabilities.machineModelString );
		out.append( ",\n    \"perf_cores\": " + std::to_string( capabilities.topology.perfCoreCount ) );
		out.append( ",\n    \"eff_cores\": " + std::to_string( capabilities.topology.effCoreCount ) );
		out.append( ",\n    \"total_physical_cores\": " +
					std::to_string( capabilities.topology.totalPhysicalCores ) );
		out.append( ",\n    \"total_logical_cores\": " +
					std::to_string( capabilities.topology.totalLogicalCores ) );
		out.append( ",\n    \"cache_line_bytes\": " +
					std::to_string( capabilities.topology.cacheLineBytes ) );
		out.append( ",\n    \"physical_memory_bytes\": " +
					std::to_string( capabilities.topology.physicalMemoryBytes ) );
		out.append( ",\n    \"render_encode_threads\": " +
					std::to_string( capabilities.topology.renderEncodeThreads ) );
		out.append( ",\n    \"sim_worker_threads\": " +
					std::to_string( capabilities.topology.simWorkerThreads ) );
		out.append( ",\n    \"io_worker_threads\": " +
					std::to_string( capabilities.topology.ioWorkerThreads ) );
		out.append( ",\n    \"compile_worker_threads\": " +
					std::to_string( capabilities.topology.compileWorkerThreads ) );
		out.append( "\n  },\n  \"gpu\": {\n" );
		out.append( "    \"name\": " );
		detail::use_registry::appendEscapedJsonString( out, capabilities.gpuDeviceName );
		out.append( ",\n    \"available\": " );
		out.append( capabilities.pod.hasMetalDevice ? "true" : "false" );
		out.append( ",\n    \"apple_gpu_family\": " +
					std::to_string( capabilities.pod.detectedAppleGpuFamily ) );
		out.append( ",\n    \"metal3\": " );
		out.append( capabilities.pod.supportsMetal3 ? "true" : "false" );
		out.append( ",\n    \"metal31\": " );
		out.append( capabilities.pod.supportsMetal31 ? "true" : "false" );
		out.append( ",\n    \"simdgroup_matrix\": " );
		out.append( capabilities.pod.supportsSimdgroupMatrix ? "true" : "false" );
		out.append( ",\n    \"stage_boundary_counters\": " );
		out.append( capabilities.pod.supportsStageBoundaryCounters ? "true" : "false" );
		out.append( ",\n    \"timestamp_counter_set\": " );
		out.append( capabilities.pod.supportsTimestampCounterSet ? "true" : "false" );
		out.append( ",\n    \"unified_memory\": " );
		out.append( capabilities.pod.hasUnifiedMemory ? "true" : "false" );
		out.append( ",\n    \"raytracing\": " );
		out.append( capabilities.pod.supportsRaytracing ? "true" : "false" );
		out.append( ",\n    \"raytracing_api\": " );
		out.append( capabilities.pod.supportsRaytracing ? "true" : "false" );
		out.append( ",\n    \"hardware_raytracing_intersector\": " );
		out.append( capabilities.pod.supportsHardwareRaytracingIntersector ? "true" : "false" );
		out.append( ",\n    \"recommended_max_working_set_bytes\": " +
					std::to_string( capabilities.pod.recommendedMaxWorkingSetBytes ) );
		out.append( ",\n    \"max_buffer_length_bytes\": " +
					std::to_string( capabilities.pod.maxBufferLengthBytes ) );
		out.append( "\n  },\n  \"missing_capabilities\": [" );
		for ( size_t i = 0u; i < missingCapabilities.size(); ++i ) {
			if ( i > 0u ) {
				out.append( ", " );
			}
			detail::use_registry::appendEscapedJsonString( out, missingCapabilities[i] );
		}
		out.append( "]\n}" );
		return out;
	}
};

[[nodiscard]] inline RayTracingResolution
resolveRayTracingBackend( RayTracingBackendPolicy policy, const PlatformCapabilitiesPod& caps,
						  bool sceneAccelAvailable, bool softwarePathAvailable = true ) noexcept {
	RayTracingResolution out{};
	switch ( policy ) {
		case RayTracingBackendPolicy::Disabled:
			out.backend = ActiveRayTracingBackend::None;
			out.satisfied = true;
			return out;
		case RayTracingBackendPolicy::SoftwareOnly:
			out.backend = softwarePathAvailable ? ActiveRayTracingBackend::Software : ActiveRayTracingBackend::None;
			out.satisfied = softwarePathAvailable;
			out.usedSoftwareFallback = softwarePathAvailable;
			return out;
		case RayTracingBackendPolicy::HardwareOptIn:
			if ( caps.supportsHardwareRaytracingIntersector && sceneAccelAvailable ) {
				out.backend = ActiveRayTracingBackend::HardwareIntersector;
				out.satisfied = true;
				out.usedHardwareIntersector = true;
				out.usedMetalRayApi = true;
				return out;
			}
			if ( caps.supportsRaytracing && sceneAccelAvailable ) {
				out.backend = ActiveRayTracingBackend::MetalComputeRayApi;
				out.satisfied = true;
				out.usedMetalRayApi = true;
				return out;
			}
			if ( softwarePathAvailable ) {
				out.backend = ActiveRayTracingBackend::Software;
				out.satisfied = true;
				out.usedSoftwareFallback = true;
				return out;
			}
			out.backend = ActiveRayTracingBackend::None;
			out.satisfied = false;
			return out;
		case RayTracingBackendPolicy::HardwareRequired:
			if ( !caps.supportsRaytracing || !sceneAccelAvailable ) {
				out.backend = ActiveRayTracingBackend::None;
				out.satisfied = false;
				return out;
			}
			if ( caps.supportsHardwareRaytracingIntersector ) {
				out.backend = ActiveRayTracingBackend::HardwareIntersector;
				out.satisfied = true;
				out.usedHardwareIntersector = true;
				out.usedMetalRayApi = true;
				return out;
			}
			out.backend = ActiveRayTracingBackend::MetalComputeRayApi;
			out.satisfied = true;
			out.usedMetalRayApi = true;
			return out;
	}
	return out;
}

[[nodiscard]] inline PlatformCheckReport
evaluatePlatformCapabilities( const PlatformCapabilities& caps,
							  const ModuleAdoptionAndPlatformConfig& cfg ) {
	PlatformCheckReport report{};
	report.strictFailEnabled = cfg.failOnMissingPlatformFeature;
	report.capabilities = caps;

	const OsVersionPod& os = caps.pod.osVersion;
	const bool osOk = ( os.major > cfg.minMacOsMajor ) ||
					  ( os.major == cfg.minMacOsMajor && os.minor >= cfg.minMacOsMinor );
	if ( !osOk ) {
		report.missingCapabilities.push_back(
			"macos_version_>=_" + std::to_string( cfg.minMacOsMajor ) + "." +
			std::to_string( cfg.minMacOsMinor ) + " (detected " + std::to_string( os.major ) + "." +
			std::to_string( os.minor ) + "." + std::to_string( os.patch ) + ")" );
	}

	if ( !caps.pod.hasMetalDevice ) {
		report.missingCapabilities.push_back( "metal_device_unavailable" );
	} else {
		if ( caps.pod.detectedAppleGpuFamily < cfg.minAppleGpuFamily ) {
			report.missingCapabilities.push_back(
				"apple_gpu_family_>=_" + std::to_string( cfg.minAppleGpuFamily ) + " (detected Apple" +
				std::to_string( caps.pod.detectedAppleGpuFamily ) + ")" );
		}
		if ( cfg.requireMetal31 && !caps.pod.supportsMetal31 ) {
			report.missingCapabilities.push_back( "metal_3_1" );
		}
		if ( cfg.requireSimdgroupMatrix && !caps.pod.supportsSimdgroupMatrix ) {
			report.missingCapabilities.push_back( "simdgroup_matrix" );
		}
		if ( cfg.requireStageBoundaryTimestampCounters ) {
			if ( !caps.pod.supportsStageBoundaryCounters ) {
				report.missingCapabilities.push_back( "mtl_counter_sampling_at_stage_boundary" );
			}
			if ( !caps.pod.supportsTimestampCounterSet ) {
				report.missingCapabilities.push_back( "mtl_common_counter_set_timestamp" );
			}
		}
		if ( cfg.requireUnifiedMemory && !caps.pod.hasUnifiedMemory ) {
			report.missingCapabilities.push_back( "unified_memory" );
		}
		if ( cfg.requireRaytracing && !caps.pod.supportsRaytracing ) {
			report.missingCapabilities.push_back( "metal_raytracing" );
		}
	}

	report.passed = report.missingCapabilities.empty();
	report.diagnosticLines.push_back( report.formatSummary() );
	return report;
}

[[nodiscard]] inline PlatformCheckReport
verifyStartupPlatformCapabilities( const PlatformCapabilities& caps,
								   const ModuleAdoptionAndPlatformConfig& cfg ) {
	return evaluatePlatformCapabilities( caps, cfg );
}

#ifdef __OBJC__
[[nodiscard]] inline PlatformCapabilities
probeLivePlatformCapabilities( id<MTLDevice> device, const ModuleAdoptionAndPlatformConfig& cfg ) {
	PlatformCapabilities caps{};
	caps.pod.osVersion = queryOsVersion( &caps.osVersionString, &caps.osBuildString,
										 &caps.deploymentTargetString );
	caps.topology = queryCpuTopology( cfg );
#if defined( __APPLE__ )
	caps.cpuBrandString = detail::platform_probe::sysctlReadString( "machdep.cpu.brand_string" );
	caps.machineArchString = detail::platform_probe::sysctlReadString( "hw.machine" );
	caps.machineModelString = detail::platform_probe::sysctlReadString( "hw.model" );
#endif

	uint32_t mask = 0u;
	if ( caps.pod.osVersion.major > cfg.minMacOsMajor ||
		 ( caps.pod.osVersion.major == cfg.minMacOsMajor &&
		   caps.pod.osVersion.minor >= cfg.minMacOsMinor ) ) {
		mask |= capabilityBit( PlatformCapabilityFlag::MacOsVersion );
	}

	if ( device != nil ) {
		caps.pod.hasMetalDevice = true;
		mask |= capabilityBit( PlatformCapabilityFlag::MetalDeviceAvailable );

		NSString* devName = device.name;
		if ( devName != nil ) {
			caps.gpuDeviceName = std::string( [devName UTF8String] );
		}

		uint32_t family = 0u;
		if ( @available( macOS 14.0, * ) ) {
			if ( [device supportsFamily:MTLGPUFamilyApple9] ) {
				family = 9u;
			}
		}
		if ( family == 0u ) {
			if ( @available( macOS 13.0, * ) ) {
				if ( [device supportsFamily:MTLGPUFamilyApple8] ) {
					family = 8u;
				}
			}
		}
		if ( family == 0u ) {
			if ( [device supportsFamily:MTLGPUFamilyApple7] ) {
				family = 7u;
			} else if ( [device supportsFamily:MTLGPUFamilyApple6] ) {
				family = 6u;
			} else if ( [device supportsFamily:MTLGPUFamilyApple5] ) {
				family = 5u;
			} else if ( [device supportsFamily:MTLGPUFamilyApple4] ) {
				family = 4u;
			} else if ( [device supportsFamily:MTLGPUFamilyApple3] ) {
				family = 3u;
			} else if ( [device supportsFamily:MTLGPUFamilyApple2] ) {
				family = 2u;
			} else if ( [device supportsFamily:MTLGPUFamilyApple1] ) {
				family = 1u;
			}
		}
		caps.pod.detectedAppleGpuFamily = family;
		if ( family >= cfg.minAppleGpuFamily ) {
			mask |= capabilityBit( PlatformCapabilityFlag::AppleGpuFamily );
		}

		bool metal3 = false;
		if ( @available( macOS 13.0, * ) ) {
			metal3 = [device supportsFamily:MTLGPUFamilyMetal3] ? true : false;
		}
		caps.pod.supportsMetal3 = metal3;
		caps.pod.supportsMetal31 =
			metal3 && ( caps.pod.osVersion.major > 14u ||
						( caps.pod.osVersion.major == 14u && caps.pod.osVersion.minor >= 0u ) );
		if ( caps.pod.supportsMetal31 ) {
			mask |= capabilityBit( PlatformCapabilityFlag::Metal31 );
		}

		caps.pod.supportsSimdgroupMatrix = ( family >= 7u );
		if ( caps.pod.supportsSimdgroupMatrix ) {
			mask |= capabilityBit( PlatformCapabilityFlag::SimdgroupMatrix );
		}

		caps.pod.hasUnifiedMemory = device.hasUnifiedMemory ? true : false;
		if ( caps.pod.hasUnifiedMemory ) {
			mask |= capabilityBit( PlatformCapabilityFlag::UnifiedMemory );
		}

		caps.pod.supportsRaytracing = device.supportsRaytracing ? true : false;
		if ( caps.pod.supportsRaytracing ) {
			mask |= capabilityBit( PlatformCapabilityFlag::Raytracing );
		}
		caps.pod.supportsHardwareRaytracingIntersector = caps.pod.supportsRaytracing && ( family >= 9u );
		if ( caps.pod.supportsHardwareRaytracingIntersector ) {
			mask |= capabilityBit( PlatformCapabilityFlag::HardwareRaytracingIntersector );
		}

		caps.pod.supportsStageBoundaryCounters =
			[device supportsCounterSampling:MTLCounterSamplingPointAtStageBoundary] ? true : false;
		if ( caps.pod.supportsStageBoundaryCounters ) {
			mask |= capabilityBit( PlatformCapabilityFlag::StageBoundaryCounters );
		}

		bool hasTimestampSet = false;
		NSArray<id<MTLCounterSet>>* counterSets = device.counterSets;
		if ( counterSets != nil ) {
			for ( id<MTLCounterSet> cs in counterSets ) {
				if ( [cs.name isEqualToString:MTLCommonCounterSetTimestamp] ) {
					hasTimestampSet = true;
					break;
				}
			}
		}
		caps.pod.supportsTimestampCounterSet = hasTimestampSet;
		if ( hasTimestampSet ) {
			mask |= capabilityBit( PlatformCapabilityFlag::TimestampCounterSet );
		}

		caps.pod.recommendedMaxWorkingSetBytes =
			static_cast<uint64_t>( device.recommendedMaxWorkingSetSize );
		caps.pod.maxBufferLengthBytes = static_cast<uint64_t>( device.maxBufferLength );
		const MTLSize maxTg = device.maxThreadsPerThreadgroup;
		caps.pod.maxThreadsPerThreadgroupX = static_cast<uint32_t>( maxTg.width );
		caps.pod.maxThreadsPerThreadgroupY = static_cast<uint32_t>( maxTg.height );
		caps.pod.maxThreadsPerThreadgroupZ = static_cast<uint32_t>( maxTg.depth );
	}

	caps.pod.capabilityMask = mask;
	return caps;
}

[[nodiscard]] inline PlatformCheckReport
verifyStartupPlatformCapabilities( id<MTLDevice> device, const ModuleAdoptionAndPlatformConfig& cfg ) {
	const PlatformCapabilities caps = probeLivePlatformCapabilities( device, cfg );
	return evaluatePlatformCapabilities( caps, cfg );
}

[[nodiscard]] inline PlatformCheckReport
verifyStartupPlatformCapabilitiesOrThrow( id<MTLDevice> device,
										  const ModuleAdoptionAndPlatformConfig& cfg ) {
	PlatformCheckReport report = verifyStartupPlatformCapabilities( device, cfg );
	if ( !report.passed && cfg.failOnMissingPlatformFeature ) {
		throw std::runtime_error( "Startup platform capability contract failed: " +
								  report.formatSummary() );
	}
	return report;
}
#endif

// ============================================================================
// 3. Real Pure-C++20 Mach-O 64-bit Binary Parser (LC_SYMTAB + N_STAB + N_EXT)
// ============================================================================

struct MachOSymbolTable {
	MachOParseStatus status = MachOParseStatus::FileNotFound;
	std::string errorMessage{};
	bool is64Bit = false;
	bool isFatUniversal = false;
	bool hasSymtab = false;
	uint32_t cpuType = 0u;
	uint32_t fileType = 0u;
	uint32_t loadCommandCount = 0u;
	uint32_t totalSymbols = 0u;
	uint32_t stabRecordCount = 0u;
	uint32_t definedExternalCount = 0u;
	uint32_t definedLocalCount = 0u;
	std::vector<std::string> debugSourceFiles{};
	std::vector<std::string> debugObjectFiles{};
	std::vector<std::string> definedExternalSymbols{};
	std::vector<std::string> definedLocalSymbols{};
	std::vector<std::string> demangledDefinedSymbols{};
	std::vector<std::string> qualifiedDefinedScopes{};

	[[nodiscard]] bool hasQualifiedScope( std::string_view qualifiedName ) const noexcept {
		return std::binary_search(
			qualifiedDefinedScopes.begin(), qualifiedDefinedScopes.end(), qualifiedName,
			[]( std::string_view lhs, std::string_view rhs ) noexcept { return lhs < rhs; } );
	}
};

namespace detail::macho_parser {

[[nodiscard]] inline uint32_t readBigEndian32( const uint8_t* ptr ) noexcept {
	return ( static_cast<uint32_t>( ptr[0] ) << 24u ) | ( static_cast<uint32_t>( ptr[1] ) << 16u ) |
		   ( static_cast<uint32_t>( ptr[2] ) << 8u ) | static_cast<uint32_t>( ptr[3] );
}

[[nodiscard]] inline uint64_t readBigEndian64( const uint8_t* ptr ) noexcept {
	return ( static_cast<uint64_t>( readBigEndian32( ptr ) ) << 32u ) |
		   static_cast<uint64_t>( readBigEndian32( ptr + 4u ) );
}

// Extracts the qualified C++ identifier chain from a demangled symbol definition,
// stripping function parameter lists `(...)` and template parameter lists `<...>`
// so return/argument types never create false symbol matches.
inline void collectQualifiedScopesFromDemangled( std::string_view demangled,
												 std::vector<std::string>& outScopes ) {
	if ( demangled.empty() ) {
		return;
	}
	std::string cleaned;
	cleaned.reserve( demangled.size() );

	uint32_t angleDepth = 0u;
	uint32_t parenDepth = 0u;
	for ( size_t i = 0u; i < demangled.size(); ++i ) {
		const char ch = demangled[i];
		if ( ch == '(' && angleDepth == 0u ) {
			// Stop at the top-level parameter list (unless this is `operator()`).
			const bool isOpCall = cleaned.size() >= 8u &&
								  cleaned.compare( cleaned.size() - 8u, 8u, "operator" ) == 0;
			if ( isOpCall ) {
				++parenDepth;
				continue;
			}
			break;
		}
		if ( parenDepth > 0u ) {
			if ( ch == '(' ) {
				++parenDepth;
			} else if ( ch == ')' ) {
				--parenDepth;
			}
			continue;
		}
		if ( ch == '<' ) {
			// Ignore `operator<`, `operator<=`, `operator<<`
			const bool isOp = cleaned.size() >= 8u &&
							  cleaned.compare( cleaned.size() - 8u, 8u, "operator" ) == 0;
			if ( !isOp ) {
				++angleDepth;
				continue;
			}
		} else if ( ch == '>' && angleDepth > 0u ) {
			--angleDepth;
			continue;
		}
		if ( angleDepth == 0u ) {
			cleaned.push_back( ch );
		}
	}

	// Find the last token containing `::` (the defined symbol itself, not a return type).
	std::string_view chosen;
	size_t pos = 0u;
	while ( pos < cleaned.size() ) {
		while ( pos < cleaned.size() &&
				( std::isspace( static_cast<unsigned char>( cleaned[pos] ) ) || cleaned[pos] == '*' ||
				  cleaned[pos] == '&' ) ) {
			++pos;
		}
		const size_t start = pos;
		while ( pos < cleaned.size() && !std::isspace( static_cast<unsigned char>( cleaned[pos] ) ) ) {
			++pos;
		}
		std::string_view tok( cleaned.data() + start, pos - start );
		while ( !tok.empty() && ( tok.back() == '*' || tok.back() == '&' ) ) {
			tok.remove_suffix( 1u );
		}
		if ( tok.find( "::" ) != std::string_view::npos ) {
			chosen = tok;
		}
	}

	if ( chosen.empty() ) {
		return;
	}

	std::vector<std::string_view> parts;
	size_t cur = 0u;
	while ( cur <= chosen.size() ) {
		const size_t sep = chosen.find( "::", cur );
		const std::string_view seg =
			( sep == std::string_view::npos ) ? chosen.substr( cur ) : chosen.substr( cur, sep - cur );
		if ( !seg.empty() ) {
			parts.push_back( seg );
		}
		if ( sep == std::string_view::npos ) {
			break;
		}
		cur = sep + 2u;
	}

	if ( parts.size() < 2u ) {
		return;
	}
	std::string acc( parts[0] );
	for ( size_t i = 1u; i < parts.size(); ++i ) {
		acc.append( "::" );
		acc.append( parts[i] );
		outScopes.push_back( acc );
	}
}

[[nodiscard]] inline std::string demangleItaniumSymbol( std::string_view rawSym ) {
	std::string_view candidate = rawSym;
	if ( candidate.size() > 1u && candidate[0] == '_' ) {
		candidate.remove_prefix( 1u );
	}
#if defined( __APPLE__ )
	if ( candidate.size() >= 2u && candidate[0] == '_' && candidate[1] == 'Z' ) {
		int status = 0;
		std::string nulTerminated( candidate );
		char* demangled = abi::__cxa_demangle( nulTerminated.c_str(), nullptr, nullptr, &status );
		if ( status == 0 && demangled != nullptr ) {
			std::string out( demangled );
			std::free( demangled );
			return out;
		}
		if ( demangled != nullptr ) {
			std::free( demangled );
		}
	}
#endif
	return std::string( candidate );
}

} // namespace detail::macho_parser

[[nodiscard]] inline MachOSymbolTable parseMachO64Binary( const std::filesystem::path& binaryPath ) {
	MachOSymbolTable result{};
	std::error_code ec;
	if ( binaryPath.empty() || !std::filesystem::exists( binaryPath, ec ) || ec ) {
		result.status = MachOParseStatus::FileNotFound;
		result.errorMessage = "binary file does not exist: " + binaryPath.string();
		return result;
	}
	if ( !std::filesystem::is_regular_file( binaryPath, ec ) || ec ) {
		result.status = MachOParseStatus::ReadError;
		result.errorMessage = "binary path is not a regular file: " + binaryPath.string();
		return result;
	}

	std::ifstream file( binaryPath, std::ios::binary | std::ios::ate );
	if ( !file ) {
		result.status = MachOParseStatus::ReadError;
		result.errorMessage = "failed to open binary: " + binaryPath.string();
		return result;
	}
	const std::streamoff rawSize = file.tellg();
	if ( rawSize <= 0 ) {
		result.status = MachOParseStatus::Truncated;
		result.errorMessage = "binary file is empty: " + binaryPath.string();
		return result;
	}
	file.seekg( 0, std::ios::beg );
	std::vector<uint8_t> bytes( static_cast<size_t>( rawSize ) );
	if ( !file.read( reinterpret_cast<char*>( bytes.data() ), rawSize ) ) {
		result.status = MachOParseStatus::ReadError;
		result.errorMessage = "failed to read binary bytes: " + binaryPath.string();
		return result;
	}

#if !defined( __APPLE__ )
	result.status = MachOParseStatus::UnsupportedArch;
	result.errorMessage = "Mach-O parsing requires Apple Mach-O headers";
	return result;
#else
	if ( bytes.size() < 4u ) {
		result.status = MachOParseStatus::Truncated;
		result.errorMessage = "file smaller than 4-byte Mach-O magic";
		return result;
	}

	uint64_t sliceOffset = 0ull;
	uint64_t sliceSize = static_cast<uint64_t>( bytes.size() );
	const uint32_t bigMagic = detail::macho_parser::readBigEndian32( bytes.data() );

	if ( bigMagic == FAT_MAGIC || bigMagic == FAT_MAGIC_64 ) {
		result.isFatUniversal = true;
		if ( bytes.size() < 8u ) {
			result.status = MachOParseStatus::Truncated;
			result.errorMessage = "truncated fat Mach-O header";
			return result;
		}
		const uint32_t nfat = detail::macho_parser::readBigEndian32( bytes.data() + 4u );
		const size_t entrySize = ( bigMagic == FAT_MAGIC ) ? 20u : 32u;
		if ( nfat == 0u ||
			 8ull + static_cast<uint64_t>( nfat ) * static_cast<uint64_t>( entrySize ) >
				 static_cast<uint64_t>( bytes.size() ) ) {
			result.status = MachOParseStatus::Truncated;
			result.errorMessage = "truncated fat Mach-O architecture table";
			return result;
		}

		bool foundSlice = false;
		for ( uint32_t i = 0u; i < nfat; ++i ) {
			const uint8_t* entry = bytes.data() + 8u + static_cast<size_t>( i ) * entrySize;
			const uint32_t archCpu = detail::macho_parser::readBigEndian32( entry );
			const uint64_t archOff = ( bigMagic == FAT_MAGIC )
										 ? static_cast<uint64_t>(
											   detail::macho_parser::readBigEndian32( entry + 8u ) )
										 : detail::macho_parser::readBigEndian64( entry + 8u );
			const uint64_t archSz = ( bigMagic == FAT_MAGIC )
										? static_cast<uint64_t>(
											  detail::macho_parser::readBigEndian32( entry + 12u ) )
										: detail::macho_parser::readBigEndian64( entry + 16u );

			if ( archCpu == static_cast<uint32_t>( CPU_TYPE_ARM64 ) ) {
				sliceOffset = archOff;
				sliceSize = archSz;
				foundSlice = true;
				break;
			}
			if ( !foundSlice && ( archCpu & static_cast<uint32_t>( CPU_ARCH_ABI64 ) ) != 0u ) {
				sliceOffset = archOff;
				sliceSize = archSz;
				foundSlice = true;
			}
		}
		if ( !foundSlice ) {
			result.status = MachOParseStatus::UnsupportedArch;
			result.errorMessage = "no 64-bit slice found in universal Mach-O binary";
			return result;
		}
		if ( sliceOffset > static_cast<uint64_t>( bytes.size() ) ||
			 sliceSize > static_cast<uint64_t>( bytes.size() ) - sliceOffset ) {
			result.status = MachOParseStatus::Truncated;
			result.errorMessage = "universal Mach-O slice exceeds file bounds";
			return result;
		}
	}

	const uint8_t* const sliceData = bytes.data() + static_cast<size_t>( sliceOffset );
	if ( sliceSize < sizeof( struct mach_header_64 ) ) {
		result.status = MachOParseStatus::Truncated;
		result.errorMessage = "Mach-O slice smaller than mach_header_64";
		return result;
	}

	struct mach_header_64 hdr{};
	std::memcpy( &hdr, sliceData, sizeof( hdr ) );
	if ( hdr.magic == MH_MAGIC ) {
		result.status = MachOParseStatus::UnsupportedArch;
		result.errorMessage = "32-bit Mach-O binary is unsupported (expected MH_MAGIC_64)";
		return result;
	}
	if ( hdr.magic != MH_MAGIC_64 ) {
		result.status = MachOParseStatus::InvalidMagic;
		result.errorMessage = "invalid Mach-O magic (expected MH_MAGIC_64)";
		return result;
	}

	result.is64Bit = true;
	result.cpuType = static_cast<uint32_t>( hdr.cputype );
	result.fileType = hdr.filetype;
	result.loadCommandCount = hdr.ncmds;

	const uint64_t cmdsEnd =
		static_cast<uint64_t>( sizeof( struct mach_header_64 ) ) + static_cast<uint64_t>( hdr.sizeofcmds );
	if ( cmdsEnd > sliceSize ) {
		result.status = MachOParseStatus::Truncated;
		result.errorMessage = "Mach-O load commands exceed slice bounds";
		return result;
	}

	uint64_t cmdOff = sizeof( struct mach_header_64 );
	bool foundSymtab = false;
	struct symtab_command symtab{};

	for ( uint32_t i = 0u; i < hdr.ncmds; ++i ) {
		if ( cmdOff + sizeof( struct load_command ) > cmdsEnd ) {
			result.status = MachOParseStatus::Truncated;
			result.errorMessage = "truncated Mach-O load_command header";
			return result;
		}
		struct load_command lc{};
		std::memcpy( &lc, sliceData + static_cast<size_t>( cmdOff ), sizeof( lc ) );
		if ( lc.cmdsize < sizeof( struct load_command ) || cmdOff + lc.cmdsize > cmdsEnd ) {
			result.status = MachOParseStatus::Truncated;
			result.errorMessage = "invalid Mach-O load_command size";
			return result;
		}
		if ( lc.cmd == LC_SYMTAB ) {
			if ( lc.cmdsize < sizeof( struct symtab_command ) ) {
				result.status = MachOParseStatus::Truncated;
				result.errorMessage = "truncated LC_SYMTAB command";
				return result;
			}
			std::memcpy( &symtab, sliceData + static_cast<size_t>( cmdOff ), sizeof( symtab ) );
			foundSymtab = true;
			break;
		}
		cmdOff += lc.cmdsize;
	}

	if ( !foundSymtab ) {
		result.status = MachOParseStatus::NoSymtab;
		result.errorMessage = "Mach-O binary has no LC_SYMTAB load command";
		return result;
	}

	const uint64_t symTableBytes =
		static_cast<uint64_t>( symtab.nsyms ) * static_cast<uint64_t>( sizeof( struct nlist_64 ) );
	if ( static_cast<uint64_t>( symtab.symoff ) > sliceSize ||
		 symTableBytes > sliceSize - static_cast<uint64_t>( symtab.symoff ) ||
		 static_cast<uint64_t>( symtab.stroff ) > sliceSize ||
		 static_cast<uint64_t>( symtab.strsize ) > sliceSize - static_cast<uint64_t>( symtab.stroff ) ) {
		result.status = MachOParseStatus::Truncated;
		result.errorMessage = "LC_SYMTAB symbol or string table exceeds slice bounds";
		return result;
	}

	result.hasSymtab = true;
	result.totalSymbols = symtab.nsyms;
	const uint8_t* const symBase = sliceData + symtab.symoff;
	const char* const strBase = reinterpret_cast<const char*>( sliceData + symtab.stroff );
	const uint32_t strSize = symtab.strsize;

	auto readStrtab = [&]( uint32_t strx ) -> std::string_view {
		if ( strx >= strSize ) {
			return {};
		}
		const char* start = strBase + strx;
		const size_t maxLen = static_cast<size_t>( strSize - strx );
		const void* nul = std::memchr( start, '\0', maxLen );
		const size_t actualLen =
			nul ? static_cast<size_t>( static_cast<const char*>( nul ) - start ) : maxLen;
		return std::string_view( start, actualLen );
	};

	std::string currentSoDir;
	for ( uint32_t s = 0u; s < symtab.nsyms; ++s ) {
		struct nlist_64 nl{};
		std::memcpy( &nl, symBase + static_cast<size_t>( s ) * sizeof( struct nlist_64 ), sizeof( nl ) );
		const std::string_view rawName = readStrtab( nl.n_un.n_strx );

		if ( ( nl.n_type & N_STAB ) != 0u ) {
			++result.stabRecordCount;
			if ( nl.n_type == N_SO ) {
				if ( rawName.empty() ) {
					currentSoDir.clear();
				} else if ( rawName.back() == '/' ) {
					currentSoDir.assign( rawName );
				} else if ( !currentSoDir.empty() && rawName.front() != '/' ) {
					result.debugSourceFiles.push_back( currentSoDir + std::string( rawName ) );
				} else {
					result.debugSourceFiles.emplace_back( rawName );
				}
			} else if ( nl.n_type == N_SOL ) {
				if ( !rawName.empty() ) {
					result.debugSourceFiles.emplace_back( rawName );
				}
			} else if ( nl.n_type == N_OSO ) {
				if ( !rawName.empty() ) {
					result.debugObjectFiles.emplace_back( rawName );
				}
			}
			continue;
		}

		// Non-stab symbol: only count symbols actually defined in a binary section (N_SECT).
		if ( ( nl.n_type & N_TYPE ) == N_SECT && !rawName.empty() ) {
			if ( ( nl.n_type & N_EXT ) != 0u ) {
				++result.definedExternalCount;
				result.definedExternalSymbols.emplace_back( rawName );
			} else {
				++result.definedLocalCount;
				result.definedLocalSymbols.emplace_back( rawName );
			}

			std::string demangled = detail::macho_parser::demangleItaniumSymbol( rawName );
			detail::macho_parser::collectQualifiedScopesFromDemangled( demangled,
																	   result.qualifiedDefinedScopes );
			result.demangledDefinedSymbols.push_back( std::move( demangled ) );
		}
	}

	auto dedupSort = []( std::vector<std::string>& vec ) {
		std::sort( vec.begin(), vec.end() );
		vec.erase( std::unique( vec.begin(), vec.end() ), vec.end() );
	};
	dedupSort( result.debugSourceFiles );
	dedupSort( result.debugObjectFiles );
	dedupSort( result.qualifiedDefinedScopes );

	result.status = MachOParseStatus::Ok;
	return result;
#endif
}

// ============================================================================
// 4. Real Computed Engine Module Adoption Auditor (Core vs Frontier Separate)
// ============================================================================

struct ModuleAdoptionAuditRequest {
	std::filesystem::path engineRoot{};
	std::filesystem::path workspaceRoot{};
	std::vector<std::filesystem::path> consumerSourceRoots{};
	std::filesystem::path buildDepDir{};
	std::vector<std::string> expectedBuildObjects{};
	std::vector<std::filesystem::path> extraDepFiles{};
	std::filesystem::path buildManifestPath{};
	std::filesystem::path consumerBinaryPath{};
	std::filesystem::path sessionReceiptsDir{};
	std::vector<std::filesystem::path> explicitReceiptFiles{};
	const engine::core::ConfigRegistry* liveConfigRegistry = nullptr;
	std::vector<std::string> extraConfiguredPaths{};
	const ModuleUseRegistry* liveUseRegistry = nullptr;
	bool includeLiveUseRegistry = true;
};

struct ModuleAdoptionRecord {
	std::string id{};
	std::string domain{};
	bool isFrontier = false;
	AdoptionLevel level = AdoptionLevel::None;
	EvidenceState included = EvidenceState::Unknown;
	EvidenceState compiled = EvidenceState::Unknown;
	EvidenceState linked = EvidenceState::Unknown;
	EvidenceState configured = EvidenceState::Unknown;
	EvidenceState ran = EvidenceState::Unknown;
	std::vector<std::string> files{};
	std::vector<std::string> includedBy{};
	std::string mirroredConfigRel{};
	bool hasMirroredConfigFile = false;
	std::string linkedMatchedEvidence{};
};

struct DomainAdoptionSummary {
	std::string domain{};
	AdoptionCountsPod all{};
	AdoptionCountsPod core{};
	AdoptionCountsPod frontier{};
};

struct ObservedBuildSummary {
	bool buildInputsProvided = false;
	bool isPartialBuild = false;
	uint32_t expectedObjectCount = 0u;
	uint32_t depFilesRead = 0u;
	std::vector<std::string> missingDepFiles{};
};

struct ObservedBinarySummary {
	bool provided = false;
	std::string path{};
	MachOParseStatus parseStatus = MachOParseStatus::FileNotFound;
	uint32_t totalSymbols = 0u;
	uint32_t stabRecords = 0u;
	uint32_t definedExternalSymbols = 0u;
	uint32_t debugSourceCount = 0u;
	uint32_t debugObjectCount = 0u;
};

struct ObservedSessionSummary {
	uint32_t receiptsRead = 0u;
	uint32_t configuredPathsObserved = 0u;
	uint32_t liveRanModulesObserved = 0u;
	uint32_t receiptRanModulesObserved = 0u;
	std::string newestReceiptName{};
};

struct AdoptionSummary {
	AdoptionCountsPod allModules{};
	AdoptionCountsPod coreModules{};
	AdoptionCountsPod frontierModules{};
	std::vector<DomainAdoptionSummary> domains{};
	ObservedBuildSummary build{};
	ObservedBinarySummary binary{};
	ObservedSessionSummary sessions{};
	std::vector<ModuleAdoptionRecord> modules{};

	[[nodiscard]] const ModuleAdoptionRecord* findModule( std::string_view moduleId ) const noexcept {
		for ( const auto& rec : modules ) {
			if ( rec.id == moduleId ) {
				return &rec;
			}
		}
		return nullptr;
	}

	[[nodiscard]] std::string toJson() const {
		auto appendCounts = []( std::string& out, const AdoptionCountsPod& c, std::string_view indent ) {
			out.append( "{\n" );
			out.append( indent );
			out.append( "  \"modules\": " + std::to_string( c.totalModules ) + ",\n" );
			out.append( indent );
			out.append( "  \"reached\": " + std::to_string( c.reachedCount() ) + ",\n" );
			out.append( indent );
			out.append( "  \"by_level\": {\n" );
			out.append( indent );
			out.append( "    \"ran\": " + std::to_string( c.levelRan ) + ",\n" );
			out.append( indent );
			out.append( "    \"configured\": " + std::to_string( c.levelConfigured ) + ",\n" );
			out.append( indent );
			out.append( "    \"linked\": " + std::to_string( c.levelLinked ) + ",\n" );
			out.append( indent );
			out.append( "    \"compiled\": " + std::to_string( c.levelCompiled ) + ",\n" );
			out.append( indent );
			out.append( "    \"included\": " + std::to_string( c.levelIncluded ) + ",\n" );
			out.append( indent );
			out.append( "    \"none\": " + std::to_string( c.levelNone ) + "\n" );
			out.append( indent );
			out.append( "  }\n" );
			out.append( indent );
			out.push_back( '}' );
		};

		std::string out;
		out.reserve( modules.size() * 256u + 1024u );
		out.append( "{\n" );
		out.append( "  \"schema_version\": 1,\n" );
		out.append( "  \"levels\": [\"ran\", \"configured\", \"linked\", \"compiled\", \"included\", "
					"\"none\"],\n" );
		out.append( "  \"observed\": {\n" );
		out.append( "    \"build\": {\n" );
		out.append( "      \"provided\": " );
		out.append( build.buildInputsProvided ? "true" : "false" );
		out.append( ",\n      \"partial_build\": " );
		out.append( build.isPartialBuild ? "true" : "false" );
		out.append( ",\n      \"expected_objects\": " + std::to_string( build.expectedObjectCount ) );
		out.append( ",\n      \"dep_files_read\": " + std::to_string( build.depFilesRead ) );
		out.append( ",\n      \"missing\": [" );
		for ( size_t i = 0u; i < build.missingDepFiles.size(); ++i ) {
			if ( i > 0u ) {
				out.append( ", " );
			}
			detail::use_registry::appendEscapedJsonString( out, build.missingDepFiles[i] );
		}
		out.append( "]\n    },\n" );

		out.append( "    \"binary\": {\n" );
		out.append( "      \"provided\": " );
		out.append( binary.provided ? "true" : "false" );
		out.append( ",\n      \"path\": " );
		detail::use_registry::appendEscapedJsonString( out, binary.path );
		out.append( ",\n      \"status\": " );
		detail::use_registry::appendEscapedJsonString( out, machOParseStatusName( binary.parseStatus ) );
		out.append( ",\n      \"total_symbols\": " + std::to_string( binary.totalSymbols ) );
		out.append( ",\n      \"stab_records\": " + std::to_string( binary.stabRecords ) );
		out.append( ",\n      \"defined_external_symbols\": " +
					std::to_string( binary.definedExternalSymbols ) );
		out.append( ",\n      \"debug_sources\": " + std::to_string( binary.debugSourceCount ) );
		out.append( ",\n      \"debug_objects\": " + std::to_string( binary.debugObjectCount ) );
		out.append( "\n    },\n" );

		out.append( "    \"sessions\": {\n" );
		out.append( "      \"receipts_read\": " + std::to_string( sessions.receiptsRead ) );
		out.append( ",\n      \"configured_paths_observed\": " +
					std::to_string( sessions.configuredPathsObserved ) );
		out.append( ",\n      \"live_ran_modules\": " +
					std::to_string( sessions.liveRanModulesObserved ) );
		out.append( ",\n      \"receipt_ran_modules\": " +
					std::to_string( sessions.receiptRanModulesObserved ) );
		out.append( ",\n      \"newest\": " );
		if ( sessions.newestReceiptName.empty() ) {
			out.append( "null" );
		} else {
			detail::use_registry::appendEscapedJsonString( out, sessions.newestReceiptName );
		}
		out.append( "\n    }\n  },\n" );

		out.append( "  \"summary\": {\n" );
		out.append( "    \"all\": " );
		appendCounts( out, allModules, "    " );
		out.append( ",\n    \"core\": " );
		appendCounts( out, coreModules, "    " );
		out.append( ",\n    \"frontier\": " );
		appendCounts( out, frontierModules, "    " );
		out.append( "\n  },\n" );

		out.append( "  \"domains\": {\n" );
		for ( size_t i = 0u; i < domains.size(); ++i ) {
			const auto& d = domains[i];
			if ( i > 0u ) {
				out.append( ",\n" );
			}
			out.append( "    " );
			detail::use_registry::appendEscapedJsonString( out, d.domain );
			out.append( ": {\n      \"all\": " );
			appendCounts( out, d.all, "      " );
			out.append( ",\n      \"core\": " );
			appendCounts( out, d.core, "      " );
			out.append( ",\n      \"frontier\": " );
			appendCounts( out, d.frontier, "      " );
			out.append( "\n    }" );
		}
		out.append( "\n  },\n" );

		out.append( "  \"modules\": [\n" );
		for ( size_t i = 0u; i < modules.size(); ++i ) {
			const auto& m = modules[i];
			if ( i > 0u ) {
				out.append( ",\n" );
			}
			out.append( "    {\n      \"id\": " );
			detail::use_registry::appendEscapedJsonString( out, m.id );
			out.append( ",\n      \"domain\": " );
			detail::use_registry::appendEscapedJsonString( out, m.domain );
			out.append( ",\n      \"frontier\": " );
			out.append( m.isFrontier ? "true" : "false" );
			out.append( ",\n      \"level\": " );
			detail::use_registry::appendEscapedJsonString( out, adoptionLevelName( m.level ) );
			out.append( ",\n      \"included\": " );
			out.append( evidenceStateName( m.included ) );
			out.append( ",\n      \"compiled\": " );
			out.append( evidenceStateName( m.compiled ) );
			out.append( ",\n      \"linked\": " );
			out.append( evidenceStateName( m.linked ) );
			out.append( ",\n      \"configured\": " );
			out.append( evidenceStateName( m.configured ) );
			out.append( ",\n      \"ran\": " );
			out.append( evidenceStateName( m.ran ) );
			out.append( ",\n      \"included_by_count\": " + std::to_string( m.includedBy.size() ) );
			out.append( "\n    }" );
		}
		out.append( "\n  ]\n}" );
		return out;
	}

	[[nodiscard]] std::string toMarkdown() const {
		std::ostringstream oss;
		oss << "# Computed Engine Module Adoption Summary\n\n";
		oss << "| Tier | Total | Reached | Ran | Configured | Linked | Compiled | Included | None |\n";
		oss << "| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |\n";
		auto emitRow = [&]( std::string_view label, const AdoptionCountsPod& c ) {
			oss << "| " << label << " | " << c.totalModules << " | " << c.reachedCount() << " | "
				<< c.levelRan << " | " << c.levelConfigured << " | " << c.levelLinked << " | "
				<< c.levelCompiled << " | " << c.levelIncluded << " | " << c.levelNone << " |\n";
		};
		emitRow( "Core", coreModules );
		emitRow( "Frontier", frontierModules );
		emitRow( "All", allModules );

		if ( !domains.empty() ) {
			oss << "\n## By Domain (Core vs Frontier)\n\n";
			oss << "| Domain | Core (Reached/Total) | Frontier (Reached/Total) | Ran | Configured | "
				   "Linked | Compiled | Included | None |\n";
			oss << "| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |\n";
			for ( const auto& d : domains ) {
				oss << "| " << d.domain << " | " << d.core.reachedCount() << "/" << d.core.totalModules
					<< " | " << d.frontier.reachedCount() << "/" << d.frontier.totalModules << " | "
					<< d.all.levelRan << " | " << d.all.levelConfigured << " | " << d.all.levelLinked
					<< " | " << d.all.levelCompiled << " | " << d.all.levelIncluded << " | "
					<< d.all.levelNone << " |\n";
			}
		}

		oss << "\n## Observed Provenance\n\n";
		oss << "- Build inputs provided: " << ( build.buildInputsProvided ? "yes" : "no" )
			<< " (partial=" << ( build.isPartialBuild ? "yes" : "no" )
			<< ", depfiles_read=" << build.depFilesRead << ")\n";
		oss << "- Binary parsed: " << ( binary.provided ? binary.path : std::string( "none" ) )
			<< " (status=" << machOParseStatusName( binary.parseStatus )
			<< ", n_ext=" << binary.definedExternalSymbols << ", n_stab=" << binary.stabRecords << ")\n";
		oss << "- Sessions: receipts_read=" << sessions.receiptsRead
			<< ", configured_paths=" << sessions.configuredPathsObserved
			<< ", live_ran=" << sessions.liveRanModulesObserved
			<< ", receipt_ran=" << sessions.receiptRanModulesObserved << "\n";
		return oss.str();
	}
};

namespace detail::adoption_scan {

[[nodiscard]] inline bool isModuleSuffix( std::string_view ext ) noexcept {
	return ext == ".hpp" || ext == ".h" || ext == ".inl" || ext == ".metal";
}

[[nodiscard]] inline bool isConsumerSourceSuffix( std::string_view ext ) noexcept {
	return ext == ".h" || ext == ".hpp" || ext == ".inl" || ext == ".cpp" || ext == ".mm" ||
		   ext == ".metal";
}

[[nodiscard]] inline bool isCppHeaderSuffix( std::string_view ext ) noexcept {
	return ext == ".h" || ext == ".hpp" || ext == ".inl";
}

[[nodiscard]] inline bool isIdentStart( char ch ) noexcept {
	const unsigned char u = static_cast<unsigned char>( ch );
	return std::isalpha( u ) != 0 || ch == '_';
}

[[nodiscard]] inline bool isIdentChar( char ch ) noexcept {
	const unsigned char u = static_cast<unsigned char>( ch );
	return std::isalnum( u ) != 0 || ch == '_';
}

[[nodiscard]] inline bool isSkippedDirName( std::string_view name ) noexcept {
	return name.empty() || name.front() == '.' || name == "__pycache__" || name == "build" ||
		   name == "Saved" || name == ".cache";
}

[[nodiscard]] inline std::string readFileText( const std::filesystem::path& path ) {
	std::ifstream file( path, std::ios::binary );
	if ( !file ) {
		return {};
	}
	std::ostringstream oss;
	oss << file.rdbuf();
	return oss.str();
}

// Strips C/C++ line and block comments (and optionally string/char literal bodies)
// while preserving newlines.
[[nodiscard]] inline std::string stripCppComments( std::string_view text,
												   bool stripStrings = false ) {
	std::string out;
	out.reserve( text.size() );
	const size_t n = text.size();
	size_t i = 0u;
	while ( i < n ) {
		const char ch = text[i];
		if ( ch == '/' && i + 1u < n && text[i + 1u] == '/' ) {
			while ( i < n && text[i] != '\n' ) {
				out.push_back( ' ' );
				++i;
			}
			continue;
		}
		if ( ch == '/' && i + 1u < n && text[i + 1u] == '*' ) {
			out.append( "  " );
			i += 2u;
			while ( i < n ) {
				if ( text[i] == '*' && i + 1u < n && text[i + 1u] == '/' ) {
					out.append( "  " );
					i += 2u;
					break;
				}
				out.push_back( text[i] == '\n' ? '\n' : ' ' );
				++i;
			}
			continue;
		}
		if ( ch == 'R' && i + 1u < n && text[i + 1u] == '"' ) {
			size_t dStart = i + 2u;
			size_t dEnd = dStart;
			while ( dEnd < n && text[dEnd] != '(' && text[dEnd] != '\\' &&
					!std::isspace( static_cast<unsigned char>( text[dEnd] ) ) ) {
				++dEnd;
			}
			if ( dEnd < n && text[dEnd] == '(' ) {
				const std::string closeSeq =
					")" + std::string( text.substr( dStart, dEnd - dStart ) ) + "\"";
				const size_t closePos = text.find( closeSeq, dEnd + 1u );
				const size_t endPos = ( closePos == std::string_view::npos )
										  ? n
										  : ( closePos + closeSeq.size() );
				if ( !stripStrings ) {
					out.append( text.substr( i, endPos - i ) );
				} else {
					out.append( "\"\"" );
					for ( size_t k = i + 2u; k < endPos; ++k ) {
						out.push_back( text[k] == '\n' ? '\n' : ' ' );
					}
				}
				i = endPos;
				continue;
			}
		}
		if ( ch == '"' || ch == '\'' ) {
			// Skip C++14 numeric digit separators (e.g., 10'000).
			if ( ch == '\'' && i > 0u && i + 1u < n &&
				 std::isxdigit( static_cast<unsigned char>( text[i - 1u] ) ) != 0 &&
				 std::isxdigit( static_cast<unsigned char>( text[i + 1u] ) ) != 0 ) {
				out.push_back( ch );
				++i;
				continue;
			}
			const char quote = ch;
			out.push_back( quote );
			++i;
			while ( i < n ) {
				const char c2 = text[i];
				if ( c2 == '\\' && i + 1u < n ) {
					if ( !stripStrings ) {
						out.push_back( c2 );
						out.push_back( text[i + 1u] );
					} else {
						out.push_back( ' ' );
						out.push_back( text[i + 1u] == '\n' ? '\n' : ' ' );
					}
					i += 2u;
					continue;
				}
				if ( c2 == quote ) {
					out.push_back( quote );
					++i;
					break;
				}
				out.push_back( stripStrings ? ( c2 == '\n' ? '\n' : ' ' ) : c2 );
				++i;
			}
			continue;
		}
		out.push_back( ch );
		++i;
	}
	return out;
}

[[nodiscard]] inline std::vector<std::string> extractQuotedIncludes( std::string_view code ) {
	std::vector<std::string> out;
	size_t pos = 0u;
	while ( pos < code.size() ) {
		const size_t lineEnd = code.find( '\n', pos );
		const std::string_view line =
			( lineEnd == std::string_view::npos ) ? code.substr( pos ) : code.substr( pos, lineEnd - pos );
		pos = ( lineEnd == std::string_view::npos ) ? code.size() : ( lineEnd + 1u );

		size_t i = 0u;
		while ( i < line.size() && ( line[i] == ' ' || line[i] == '\t' || line[i] == '\r' ) ) {
			++i;
		}
		if ( i >= line.size() || line[i] != '#' ) {
			continue;
		}
		++i;
		while ( i < line.size() && ( line[i] == ' ' || line[i] == '\t' ) ) {
			++i;
		}
		std::string_view kw;
		if ( line.substr( i ).starts_with( "include" ) ) {
			kw = "include";
		} else if ( line.substr( i ).starts_with( "import" ) ) {
			kw = "import";
		} else {
			continue;
		}
		i += kw.size();
		if ( i < line.size() && isIdentChar( line[i] ) ) {
			continue;
		}
		while ( i < line.size() && ( line[i] == ' ' || line[i] == '\t' ) ) {
			++i;
		}
		if ( i >= line.size() || line[i] != '"' ) {
			continue;
		}
		const size_t qStart = i + 1u;
		const size_t qEnd = line.find( '"', qStart );
		if ( qEnd != std::string_view::npos && qEnd > qStart ) {
			out.emplace_back( line.substr( qStart, qEnd - qStart ) );
		}
	}
	return out;
}

[[nodiscard]] inline bool isPathUnderRoot( const std::filesystem::path& candidate,
										   const std::filesystem::path& canonicalRoot,
										   std::string& outRelPosix ) {
	std::error_code ec;
	const std::filesystem::path rel = std::filesystem::relative( candidate, canonicalRoot, ec );
	if ( ec || rel.empty() ) {
		return false;
	}
	const std::string gen = rel.generic_string();
	if ( gen == "." || gen.starts_with( ".." ) ) {
		return false;
	}
	outRelPosix = gen;
	return true;
}

[[nodiscard]] inline std::optional<std::string>
resolveIncludeToEngineRel( std::string_view named, const std::filesystem::path& sourceFile,
						   const std::filesystem::path& workspaceRoot,
						   const std::filesystem::path& canonicalEngineRoot,
						   const std::vector<std::string>& bareIncludeRoots ) {
	std::vector<std::filesystem::path> candidates;
	candidates.reserve( 3u + bareIncludeRoots.size() );
	candidates.push_back( sourceFile.parent_path() / named );
	if ( !workspaceRoot.empty() ) {
		candidates.push_back( workspaceRoot / named );
	}
	candidates.push_back( canonicalEngineRoot / named );
	for ( const auto& bare : bareIncludeRoots ) {
		candidates.push_back( canonicalEngineRoot / bare / named );
	}

	for ( const auto& cand : candidates ) {
		std::error_code ec;
		if ( !std::filesystem::is_regular_file( cand, ec ) || ec ) {
			continue;
		}
		const std::filesystem::path resolved = std::filesystem::weakly_canonical( cand, ec );
		if ( ec ) {
			continue;
		}
		std::string rel;
		if ( isPathUnderRoot( resolved, canonicalEngineRoot, rel ) ) {
			return rel;
		}
	}
	return std::nullopt;
}

[[nodiscard]] inline std::vector<std::string> parseDepFilePaths( const std::filesystem::path& depPath ) {
	std::string raw = readFileText( depPath );
	if ( raw.empty() ) {
		return {};
	}
	// Unwrap backslash-newline continuations.
	std::string unwrapped;
	unwrapped.reserve( raw.size() );
	for ( size_t i = 0u; i < raw.size(); ++i ) {
		if ( raw[i] == '\\' && i + 1u < raw.size() && raw[i + 1u] == '\n' ) {
			unwrapped.push_back( ' ' );
			++i;
			continue;
		}
		if ( raw[i] == '\\' && i + 2u < raw.size() && raw[i + 1u] == '\r' && raw[i + 2u] == '\n' ) {
			unwrapped.push_back( ' ' );
			i += 2u;
			continue;
		}
		unwrapped.push_back( raw[i] );
	}

	std::vector<std::string> deps;
	size_t pos = 0u;
	while ( pos < unwrapped.size() ) {
		const size_t lineEnd = unwrapped.find( '\n', pos );
		const std::string_view line = ( lineEnd == std::string_view::npos )
										  ? std::string_view( unwrapped ).substr( pos )
										  : std::string_view( unwrapped ).substr( pos, lineEnd - pos );
		pos = ( lineEnd == std::string_view::npos ) ? unwrapped.size() : ( lineEnd + 1u );

		const size_t colon = line.find( ':' );
		if ( colon == std::string_view::npos ) {
			continue;
		}
		const std::string_view rhs = line.substr( colon + 1u );
		std::string tok;
		for ( size_t k = 0u; k < rhs.size(); ++k ) {
			if ( rhs[k] == '\\' && k + 1u < rhs.size() && rhs[k + 1u] == ' ' ) {
				tok.push_back( ' ' );
				++k;
			} else if ( std::isspace( static_cast<unsigned char>( rhs[k] ) ) != 0 ) {
				if ( !tok.empty() ) {
					deps.push_back( std::move( tok ) );
					tok.clear();
				}
			} else {
				tok.push_back( rhs[k] );
			}
		}
		if ( !tok.empty() ) {
			deps.push_back( std::move( tok ) );
		}
	}
	return deps;
}

[[nodiscard]] inline std::optional<std::string>
resolvePathTokenToEngineRel( std::string_view token, const std::filesystem::path& workspaceRoot,
							 const std::filesystem::path& canonicalEngineRoot ) {
	if ( token.empty() ) {
		return std::nullopt;
	}
	std::filesystem::path p( token );
	std::vector<std::filesystem::path> tries;
	if ( p.is_absolute() ) {
		tries.push_back( p );
	} else {
		if ( !workspaceRoot.empty() ) {
			tries.push_back( workspaceRoot / p );
			if ( workspaceRoot.has_parent_path() ) {
				tries.push_back( workspaceRoot.parent_path() / p );
			}
		}
		tries.push_back( canonicalEngineRoot / p );
		tries.push_back( p );
	}

	for ( const auto& cand : tries ) {
		std::error_code ec;
		const std::filesystem::path canon = std::filesystem::weakly_canonical( cand, ec );
		if ( ec ) {
			continue;
		}
		std::string rel;
		if ( isPathUnderRoot( canon, canonicalEngineRoot, rel ) ) {
			return rel;
		}
	}

	// Fallback: normalized Engine/ path token inside synthetic depfiles.
	std::string norm( token );
	std::replace( norm.begin(), norm.end(), '\\', '/' );
	const size_t marker = norm.find( "/Engine/" );
	if ( marker != std::string::npos ) {
		const std::string rel = norm.substr( marker + 8u );
		std::error_code ec;
		if ( std::filesystem::is_regular_file( canonicalEngineRoot / rel, ec ) && !ec ) {
			return rel;
		}
	} else if ( norm.starts_with( "Engine/" ) ) {
		const std::string rel = norm.substr( 7u );
		std::error_code ec;
		if ( std::filesystem::is_regular_file( canonicalEngineRoot / rel, ec ) && !ec ) {
			return rel;
		}
	}
	return std::nullopt;
}

// Extracts declared C++ qualified types and namespace-scope functions from a module's
// header files so Mach-O LC_SYMTAB N_SECT symbols can be matched at exact scope boundaries.
[[nodiscard]] inline std::set<std::string>
extractDeclaredQualifiedSymbols( const std::filesystem::path& engineRoot,
								 const std::vector<std::string>& relFiles ) {
	std::set<std::string> declared;

	struct NsFrame {
		int braceDepth = 0;
		std::vector<std::string> segs{};
	};

	auto isControlKeyword = []( std::string_view tok ) noexcept -> bool {
		return tok == "if" || tok == "for" || tok == "while" || tok == "switch" || tok == "catch" ||
			   tok == "return" || tok == "sizeof" || tok == "alignof" || tok == "decltype" ||
			   tok == "static_assert" || tok == "noexcept" || tok == "requires" || tok == "namespace" ||
			   tok == "using" || tok == "typedef" || tok == "template";
	};

	for ( const std::string& rel : relFiles ) {
		const std::filesystem::path p( rel );
		if ( !isCppHeaderSuffix( p.extension().string() ) ) {
			continue;
		}
		const std::string raw = readFileText( engineRoot / rel );
		if ( raw.empty() ) {
			continue;
		}
		const std::string stripped = stripCppComments( raw, true );

		// Remove preprocessor directive lines.
		std::string code;
		code.reserve( stripped.size() );
		size_t linePos = 0u;
		while ( linePos < stripped.size() ) {
			const size_t eol = stripped.find( '\n', linePos );
			const std::string_view ln = ( eol == std::string_view::npos )
											? std::string_view( stripped ).substr( linePos )
											: std::string_view( stripped ).substr( linePos, eol - linePos );
			linePos = ( eol == std::string_view::npos ) ? stripped.size() : ( eol + 1u );
			size_t f = 0u;
			while ( f < ln.size() && ( ln[f] == ' ' || ln[f] == '\t' ) ) {
				++f;
			}
			if ( f < ln.size() && ln[f] == '#' ) {
				code.push_back( '\n' );
			} else {
				code.append( ln );
				code.push_back( '\n' );
			}
		}

		// Simple C++ token stream preserving identifiers, `::`, `{`, `}`, `(`, `)`, `;`, `:`.
		std::vector<std::string> tokens;
		tokens.reserve( code.size() / 6u );
		for ( size_t i = 0u; i < code.size(); ) {
			const char ch = code[i];
			if ( std::isspace( static_cast<unsigned char>( ch ) ) != 0 ) {
				++i;
				continue;
			}
			if ( isIdentStart( ch ) ) {
				const size_t start = i;
				while ( i < code.size() && isIdentChar( code[i] ) ) {
					++i;
				}
				tokens.emplace_back( code.substr( start, i - start ) );
				continue;
			}
			if ( ch == ':' && i + 1u < code.size() && code[i + 1u] == ':' ) {
				tokens.emplace_back( "::" );
				i += 2u;
				continue;
			}
			tokens.emplace_back( 1u, ch );
			++i;
		}

		int braceDepth = 0;
		std::vector<NsFrame> nsStack;

		auto currentNamespace = [&]() -> std::string {
			std::string full;
			for ( const auto& frame : nsStack ) {
				for ( const auto& seg : frame.segs ) {
					if ( seg == "detail" || seg == "internal" || seg.ends_with( "_detail" ) ) {
						return {};
					}
					if ( !full.empty() ) {
						full.append( "::" );
					}
					full.append( seg );
				}
			}
			return full;
		};

		auto currentNamespaceDepth = [&]() -> int {
			return nsStack.empty() ? 0 : nsStack.back().braceDepth;
		};

		for ( size_t t = 0u; t < tokens.size(); ++t ) {
			const std::string& tok = tokens[t];
			if ( tok == "using" && t + 1u < tokens.size() && tokens[t + 1u] == "namespace" ) {
				++t;
				continue;
			}
			if ( tok == "namespace" ) {
				size_t j = t + 1u;
				std::vector<std::string> segs;
				if ( j < tokens.size() && tokens[j] != "{" && isIdentStart( tokens[j][0] ) ) {
					segs.push_back( tokens[j] );
					++j;
					while ( j + 1u < tokens.size() && tokens[j] == "::" &&
							isIdentStart( tokens[j + 1u][0] ) ) {
						segs.push_back( tokens[j + 1u] );
						j += 2u;
					}
				}
				if ( j < tokens.size() && tokens[j] == "{" ) {
					++braceDepth;
					nsStack.push_back( NsFrame{ braceDepth, std::move( segs ) } );
					t = j;
					continue;
				}
			}
			if ( tok == "{" ) {
				++braceDepth;
				continue;
			}
			if ( tok == "}" ) {
				if ( !nsStack.empty() && nsStack.back().braceDepth == braceDepth ) {
					nsStack.pop_back();
				}
				braceDepth = std::max( 0, braceDepth - 1 );
				continue;
			}

			// Type declaration: struct/class/union/enum [class|struct] Name ... {
			if ( tok == "struct" || tok == "class" || tok == "union" || tok == "enum" ) {
				size_t j = t + 1u;
				if ( tok == "enum" && j < tokens.size() &&
					 ( tokens[j] == "class" || tokens[j] == "struct" ) ) {
					++j;
				}
				// Skip alignas(...) or [[...]] attributes if present.
				while ( j < tokens.size() && ( tokens[j] == "alignas" || tokens[j] == "[" ) ) {
					if ( tokens[j] == "alignas" && j + 1u < tokens.size() && tokens[j + 1u] == "(" ) {
						int pd = 0;
						j += 1u;
						while ( j < tokens.size() ) {
							if ( tokens[j] == "(" ) {
								++pd;
							} else if ( tokens[j] == ")" ) {
								--pd;
								if ( pd == 0 ) {
									++j;
									break;
								}
							}
							++j;
						}
					} else if ( tokens[j] == "[" ) {
						int bd = 0;
						while ( j < tokens.size() ) {
							if ( tokens[j] == "[" ) {
								++bd;
							} else if ( tokens[j] == "]" ) {
								--bd;
								if ( bd == 0 ) {
									++j;
									break;
								}
							}
							++j;
						}
					} else {
						break;
					}
				}
				if ( j < tokens.size() && isIdentStart( tokens[j][0] ) ) {
					const std::string& typeName = tokens[j];
					// Look ahead up to `;` or `{` to confirm this is a definition, not a forward decl.
					size_t k = j + 1u;
					bool hasBody = false;
					while ( k < tokens.size() && tokens[k] != ";" && tokens[k] != "{" ) {
						++k;
					}
					if ( k < tokens.size() && tokens[k] == "{" ) {
						hasBody = true;
					}
					if ( hasBody ) {
						const std::string ns = currentNamespace();
						if ( !ns.empty() && braceDepth == currentNamespaceDepth() ) {
							declared.insert( ns + "::" + typeName );
						}
					}
				}
				continue;
			}

			// Namespace-scope free function declaration/definition: Ident ( ... ) [noexcept/const] { or ;
			if ( braceDepth == currentNamespaceDepth() && !nsStack.empty() && isIdentStart( tok[0] ) &&
				 !isControlKeyword( tok ) && t + 1u < tokens.size() && tokens[t + 1u] == "(" ) {
				// Avoid capturing attribute names or macro-like constructs inside parens.
				const bool precededByIdentOrClose =
					t > 0u && ( isIdentStart( tokens[t - 1u][0] ) || tokens[t - 1u] == ">" ||
								tokens[t - 1u] == "*" || tokens[t - 1u] == "&" || tokens[t - 1u] == "]" );
				if ( precededByIdentOrClose ) {
					const std::string ns = currentNamespace();
					if ( !ns.empty() ) {
						declared.insert( ns + "::" + tok );
					}
				}
			}
		}
	}
	return declared;
}

[[nodiscard]] inline bool isFrontierModuleId( std::string_view moduleId,
											  const std::vector<std::string>& markers ) noexcept {
	const size_t lastSlash = moduleId.rfind( '/' );
	if ( lastSlash == std::string_view::npos ) {
		return false;
	}
	const std::string_view dirPath = moduleId.substr( 0u, lastSlash );
	size_t pos = 0u;
	while ( pos <= dirPath.size() ) {
		const size_t sep = dirPath.find( '/', pos );
		const std::string_view part =
			( sep == std::string_view::npos ) ? dirPath.substr( pos ) : dirPath.substr( pos, sep - pos );
		for ( const auto& marker : markers ) {
			if ( !marker.empty() && part.find( marker ) != std::string_view::npos ) {
				return true;
			}
		}
		if ( sep == std::string_view::npos ) {
			break;
		}
		pos = sep + 1u;
	}
	return false;
}

[[nodiscard]] inline bool pathEndsWithBoundary( std::string_view fullPath,
												std::string_view suffix ) noexcept {
	if ( suffix.empty() || fullPath.size() < suffix.size() ) {
		return false;
	}
	if ( fullPath.compare( fullPath.size() - suffix.size(), suffix.size(), suffix ) != 0 ) {
		return false;
	}
	if ( fullPath.size() == suffix.size() ) {
		return true;
	}
	const char prev = fullPath[fullPath.size() - suffix.size() - 1u];
	return prev == '/' || prev == '\\';
}

inline void collectManifestCompiledTokens( const engine::core::ConfigObject& obj,
										   std::vector<std::string>& outTokens, bool& outIsPartial ) {
	if ( const auto* partialVal = obj.find( "partial" ); partialVal && partialVal->isBool() ) {
		if ( partialVal->asBool() ) {
			outIsPartial = true;
		}
	}
	if ( const auto* completeVal = obj.find( "complete" ); completeVal && completeVal->isBool() ) {
		if ( !completeVal->asBool() ) {
			outIsPartial = true;
		}
	}

	auto collectArray = [&]( std::string_view key ) {
		if ( const auto* v = obj.find( key ); v && v->isArray() ) {
			for ( const auto& elem : v->asArray().elements ) {
				if ( elem.isString() ) {
					outTokens.push_back( elem.asString() );
				}
			}
		}
	};
	collectArray( "compiled_files" );
	collectArray( "inputs" );
	collectArray( "dependencies" );

	if ( const auto* nodesVal = obj.find( "nodes" ); nodesVal && nodesVal->isArray() ) {
		for ( const auto& node : nodesVal->asArray().elements ) {
			if ( !node.isObject() ) {
				continue;
			}
			const auto& nodeObj = node.asObject();
			if ( const auto* st = nodeObj.find( "status" ); st && st->isString() ) {
				const std::string& s = st->asString();
				if ( s == "skipped" || s == "missing" || s == "failed" || s == "partial" ) {
					outIsPartial = true;
				}
			}
			if ( const auto* ins = nodeObj.find( "inputs" ); ins && ins->isArray() ) {
				for ( const auto& e : ins->asArray().elements ) {
					if ( e.isString() ) {
						outTokens.push_back( e.asString() );
					}
				}
			}
			if ( const auto* deps = nodeObj.find( "deps" ); deps && deps->isArray() ) {
				for ( const auto& e : deps->asArray().elements ) {
					if ( e.isString() ) {
						outTokens.push_back( e.asString() );
					}
				}
			}
		}
	}
}

} // namespace detail::adoption_scan

class ModuleAdoptionAuditor {
public:
	[[nodiscard]] static AdoptionSummary audit( const ModuleAdoptionAuditRequest& req,
												const ModuleAdoptionAndPlatformConfig& cfg ) {
		AdoptionSummary summary{};
		std::error_code ec;
		if ( req.engineRoot.empty() || !std::filesystem::is_directory( req.engineRoot, ec ) || ec ) {
			return summary;
		}
		const std::filesystem::path canonicalEngineRoot =
			std::filesystem::weakly_canonical( req.engineRoot, ec );
		const std::filesystem::path workspaceRoot =
			req.workspaceRoot.empty() ? canonicalEngineRoot.parent_path()
									  : std::filesystem::weakly_canonical( req.workspaceRoot, ec );

		std::set<std::string> excludedTopDirs( cfg.excludedEngineFolders.begin(),
											   cfg.excludedEngineFolders.end() );

		// 1. Discover all Engine modules (path + stem grouped across .h/.hpp/.inl/.metal).
		std::map<std::string, std::vector<std::string>> moduleFiles;
		std::map<std::string, std::string> fileToModule;

		for ( auto it = std::filesystem::recursive_directory_iterator(
					  canonicalEngineRoot, std::filesystem::directory_options::skip_permission_denied, ec );
			  !ec && it != std::filesystem::recursive_directory_iterator(); it.increment( ec ) ) {
			const auto& entry = *it;
			const std::filesystem::path rel =
				std::filesystem::relative( entry.path(), canonicalEngineRoot, ec );
			if ( ec || rel.empty() ) {
				continue;
			}
			const std::string name = entry.path().filename().string();
			if ( entry.is_directory( ec ) ) {
				const std::string firstPart = rel.begin()->string();
				if ( detail::adoption_scan::isSkippedDirName( name ) ||
					 excludedTopDirs.contains( firstPart ) ) {
					it.disable_recursion_pending();
				}
				continue;
			}
			if ( !entry.is_regular_file( ec ) ) {
				continue;
			}
			if ( !rel.has_parent_path() || rel.parent_path().empty() ) {
				continue;
			}
			const std::string ext = entry.path().extension().string();
			if ( !detail::adoption_scan::isModuleSuffix( ext ) ) {
				continue;
			}
			const std::string relPosix = rel.generic_string();
			const std::string moduleId =
				( rel.parent_path() / entry.path().stem() ).generic_string();
			moduleFiles[moduleId].push_back( relPosix );
			fileToModule[relPosix] = moduleId;
		}
		for ( auto& entry : moduleFiles ) {
			std::sort( entry.second.begin(), entry.second.end() );
		}

		// 2. Evidence Tier 1: `included` (exact resolved #include / #import scan of consumer roots).
		const bool hasConsumerSources = !req.consumerSourceRoots.empty();
		std::map<std::string, std::set<std::string>> includedByMap;
		for ( const auto& rawRoot : req.consumerSourceRoots ) {
			if ( rawRoot.empty() || !std::filesystem::is_directory( rawRoot, ec ) || ec ) {
				continue;
			}
			const std::filesystem::path canonRoot = std::filesystem::weakly_canonical( rawRoot, ec );
			for ( auto it = std::filesystem::recursive_directory_iterator(
						  canonRoot, std::filesystem::directory_options::skip_permission_denied, ec );
				  !ec && it != std::filesystem::recursive_directory_iterator(); it.increment( ec ) ) {
				const auto& entry = *it;
				const std::string name = entry.path().filename().string();
				if ( entry.is_directory( ec ) ) {
					if ( detail::adoption_scan::isSkippedDirName( name ) ) {
						it.disable_recursion_pending();
					}
					continue;
				}
				if ( !entry.is_regular_file( ec ) ) {
					continue;
				}
				if ( !detail::adoption_scan::isConsumerSourceSuffix( entry.path().extension().string() ) ) {
					continue;
				}
				const std::string stripped =
					detail::adoption_scan::stripCppComments( detail::adoption_scan::readFileText( entry.path() ) );
				const auto includes = detail::adoption_scan::extractQuotedIncludes( stripped );
				const std::string consumerRel =
					std::filesystem::relative( entry.path(), workspaceRoot, ec ).generic_string();
				for ( const std::string& inc : includes ) {
					const auto target = detail::adoption_scan::resolveIncludeToEngineRel(
						inc, entry.path(), workspaceRoot, canonicalEngineRoot, cfg.bareIncludeRoots );
					if ( target.has_value() ) {
						if ( auto fm = fileToModule.find( *target ); fm != fileToModule.end() ) {
							includedByMap[fm->second].insert( consumerRel.empty() ? entry.path().generic_string()
																				  : consumerRel );
						}
					}
				}
			}
		}

		// 3. Evidence Tier 2: `compiled` (real .d depfiles / OrraDag manifest; Unknown on partial build).
		std::set<std::string> compiledRelFiles;
		bool compiledKnown = false;
		const bool hasBuildSpec = !req.expectedBuildObjects.empty() || !req.extraDepFiles.empty() ||
								  !req.buildManifestPath.empty();
		summary.build.buildInputsProvided = hasBuildSpec;
		summary.build.expectedObjectCount = static_cast<uint32_t>( req.expectedBuildObjects.size() );

		if ( hasBuildSpec ) {
			bool partial = false;
			if ( !req.expectedBuildObjects.empty() ) {
				for ( const std::string& objName : req.expectedBuildObjects ) {
					const std::filesystem::path depPath =
						req.buildDepDir / ( std::filesystem::path( objName ).stem().string() + ".d" );
					if ( !std::filesystem::is_regular_file( depPath, ec ) || ec ) {
						partial = true;
						summary.build.missingDepFiles.push_back( depPath.filename().string() );
						continue;
					}
					++summary.build.depFilesRead;
					for ( const std::string& tok : detail::adoption_scan::parseDepFilePaths( depPath ) ) {
						if ( auto rel = detail::adoption_scan::resolvePathTokenToEngineRel(
								 tok, workspaceRoot, canonicalEngineRoot ) ) {
							compiledRelFiles.insert( *rel );
						}
					}
				}
			}
			for ( const auto& extraDep : req.extraDepFiles ) {
				if ( !std::filesystem::is_regular_file( extraDep, ec ) || ec ) {
					partial = true;
					summary.build.missingDepFiles.push_back( extraDep.filename().string() );
					continue;
				}
				++summary.build.depFilesRead;
				for ( const std::string& tok : detail::adoption_scan::parseDepFilePaths( extraDep ) ) {
					if ( auto rel = detail::adoption_scan::resolvePathTokenToEngineRel(
							 tok, workspaceRoot, canonicalEngineRoot ) ) {
						compiledRelFiles.insert( *rel );
					}
				}
			}
			if ( !req.buildManifestPath.empty() ) {
				auto doc = engine::core::parseConfigFile( req.buildManifestPath );
				if ( !doc || !doc.value().isObject() ) {
					partial = true;
					summary.build.missingDepFiles.push_back( req.buildManifestPath.filename().string() );
				} else {
					std::vector<std::string> manifestTokens;
					detail::adoption_scan::collectManifestCompiledTokens( doc.value().asObject(),
																		  manifestTokens, partial );
					for ( const std::string& tok : manifestTokens ) {
						if ( auto rel = detail::adoption_scan::resolvePathTokenToEngineRel(
								 tok, workspaceRoot, canonicalEngineRoot ) ) {
							compiledRelFiles.insert( *rel );
						}
					}
				}
			}
			summary.build.isPartialBuild = partial;
			compiledKnown = !partial;
		}

		// 4. Evidence Tier 3: `linked` (direct pure-C++20 Mach-O 64-bit LC_SYMTAB parsing).
		std::optional<MachOSymbolTable> machO;
		if ( !req.consumerBinaryPath.empty() ) {
			summary.binary.provided = true;
			summary.binary.path = req.consumerBinaryPath.generic_string();
			MachOSymbolTable parsed = parseMachO64Binary( req.consumerBinaryPath );
			summary.binary.parseStatus = parsed.status;
			summary.binary.totalSymbols = parsed.totalSymbols;
			summary.binary.stabRecords = parsed.stabRecordCount;
			summary.binary.definedExternalSymbols = parsed.definedExternalCount;
			summary.binary.debugSourceCount = static_cast<uint32_t>( parsed.debugSourceFiles.size() );
			summary.binary.debugObjectCount = static_cast<uint32_t>( parsed.debugObjectFiles.size() );
			if ( parsed.status == MachOParseStatus::Ok ) {
				machO = std::move( parsed );
			}
		}

		// 5. Evidence Tiers 4 & 5: `configured` & `ran` (session receipts + live registries).
		std::vector<std::filesystem::path> receiptFiles = req.explicitReceiptFiles;
		if ( !req.sessionReceiptsDir.empty() &&
			 std::filesystem::is_directory( req.sessionReceiptsDir, ec ) && !ec ) {
			std::vector<std::pair<std::filesystem::file_time_type, std::filesystem::path>> dated;
			for ( const auto& entry : std::filesystem::directory_iterator( req.sessionReceiptsDir, ec ) ) {
				if ( ec ) {
					break;
				}
				if ( entry.is_regular_file( ec ) && entry.path().extension() == ".json" ) {
					const auto mtime = entry.last_write_time( ec );
					dated.emplace_back( mtime, entry.path() );
				}
			}
			std::sort( dated.begin(), dated.end(), []( const auto& a, const auto& b ) {
				if ( a.first != b.first ) {
					return a.first > b.first;
				}
				return a.second.filename().string() > b.second.filename().string();
			} );
			const size_t maxReceipts = static_cast<size_t>( cfg.maxSessionReceiptsRead );
			for ( size_t i = 0u; i < dated.size() && i < maxReceipts; ++i ) {
				receiptFiles.push_back( dated[i].second );
			}
		}

		std::set<std::string> observedConfigPaths( req.extraConfiguredPaths.begin(),
												   req.extraConfiguredPaths.end() );
		std::set<std::string> receiptRanModules;
		bool anyReceiptHadModules = false;
		uint32_t receiptsRead = 0u;

		for ( const auto& receiptPath : receiptFiles ) {
			auto doc = engine::core::parseConfigFile( receiptPath );
			if ( !doc || !doc.value().isObject() ) {
				continue;
			}
			++receiptsRead;
			if ( summary.sessions.newestReceiptName.empty() ) {
				summary.sessions.newestReceiptName = receiptPath.filename().string();
			}
			const auto& rootObj = doc.value().asObject();
			if ( const auto* assets = rootObj.find( "assets" ); assets && assets->isObject() ) {
				const auto& assetsObj = assets->asObject();
				for ( size_t i = 0u; i < assetsObj.size(); ++i ) {
					const std::string& key = assetsObj.memberAt( i ).key;
					if ( key.ends_with( "_config.json" ) ) {
						observedConfigPaths.insert( key );
					}
				}
			}
			if ( const auto* configs = rootObj.find( "configs" ); configs && configs->isArray() ) {
				for ( const auto& elem : configs->asArray().elements ) {
					if ( elem.isString() ) {
						observedConfigPaths.insert( elem.asString() );
					}
				}
			}
			if ( const auto* used = rootObj.find( "modules" ); used && used->isArray() ) {
				anyReceiptHadModules = true;
				for ( const auto& elem : used->asArray().elements ) {
					if ( elem.isString() && !elem.asString().empty() ) {
						receiptRanModules.insert( elem.asString() );
					}
				}
			}
		}

		if ( req.liveConfigRegistry != nullptr ) {
			const auto snapshot = req.liveConfigRegistry->sourceSnapshot();
			for ( const auto& src : snapshot ) {
				if ( !src.module.empty() ) {
					observedConfigPaths.insert( src.module.generic_string() );
				}
				if ( !src.key.empty() ) {
					observedConfigPaths.insert( src.key );
				}
				for ( const auto& inp : src.inputs ) {
					if ( !inp.file.empty() ) {
						observedConfigPaths.insert( inp.file.generic_string() );
					}
				}
			}
		}

		std::set<std::string> liveRanModules;
		bool hasLiveUseSource = false;
		if ( req.includeLiveUseRegistry || req.liveUseRegistry != nullptr ) {
			const ModuleUseRegistry& reg =
				req.liveUseRegistry != nullptr ? *req.liveUseRegistry : ModuleUseRegistry::instance();
			const auto snapped = reg.snapshotSortedModules();
			liveRanModules.insert( snapped.begin(), snapped.end() );
			hasLiveUseSource = true;
		}

		summary.sessions.receiptsRead = receiptsRead;
		summary.sessions.configuredPathsObserved = static_cast<uint32_t>( observedConfigPaths.size() );
		summary.sessions.liveRanModulesObserved = static_cast<uint32_t>( liveRanModules.size() );
		summary.sessions.receiptRanModulesObserved = static_cast<uint32_t>( receiptRanModules.size() );

		const bool hasConfigObservationSource =
			receiptsRead > 0u || req.liveConfigRegistry != nullptr || !req.extraConfiguredPaths.empty();
		const bool hasRanObservationSource = hasLiveUseSource || anyReceiptHadModules;
		const std::filesystem::path configRoot = canonicalEngineRoot / "Config";

		// 6. Assemble authoritative per-module adoption records & Core/Frontier aggregates.
		std::map<std::string, DomainAdoptionSummary> domainMap;

		for ( const auto& [moduleId, files] : moduleFiles ) {
			ModuleAdoptionRecord rec{};
			rec.id = moduleId;
			const size_t firstSlash = moduleId.find( '/' );
			rec.domain = ( firstSlash == std::string::npos ) ? moduleId : moduleId.substr( 0u, firstSlash );
			rec.isFrontier = detail::adoption_scan::isFrontierModuleId( moduleId, cfg.frontierFolderMarkers );
			rec.files = files;

			// Tier 1: included
			if ( hasConsumerSources ) {
				if ( auto it = includedByMap.find( moduleId ); it != includedByMap.end() ) {
					rec.included = EvidenceState::True;
					rec.includedBy.assign( it->second.begin(), it->second.end() );
				} else {
					rec.included = EvidenceState::False;
				}
			}

			// Tier 2: compiled
			if ( compiledKnown ) {
				bool anyCompiled = false;
				for ( const std::string& f : files ) {
					if ( compiledRelFiles.contains( f ) ) {
						anyCompiled = true;
						break;
					}
				}
				rec.compiled = anyCompiled ? EvidenceState::True : EvidenceState::False;
			}

			// Tier 3: linked (real Mach-O N_SO/N_OSO debug records + N_SECT defined symbols)
			if ( machO.has_value() ) {
				std::string matchedProof;
				// 3a. Direct N_SO / N_SOL debug source file provenance.
				for ( const std::string& f : files ) {
					for ( const std::string& dbgSrc : machO->debugSourceFiles ) {
						if ( detail::adoption_scan::pathEndsWithBoundary( dbgSrc, f ) ) {
							matchedProof = "N_SO:" + f;
							break;
						}
					}
					if ( !matchedProof.empty() ) {
						break;
					}
				}
				// 3b. Direct N_SECT defined C++ symbol matching declared module scopes.
				const auto declared =
					detail::adoption_scan::extractDeclaredQualifiedSymbols( canonicalEngineRoot, files );
				if ( matchedProof.empty() && !declared.empty() ) {
					for ( const std::string& decl : declared ) {
						if ( machO->hasQualifiedScope( decl ) ) {
							matchedProof = "LC_SYMTAB:" + decl;
							break;
						}
					}
				}
				if ( !matchedProof.empty() ) {
					rec.linked = EvidenceState::True;
					rec.linkedMatchedEvidence = std::move( matchedProof );
				} else if ( !declared.empty() ) {
					rec.linked = EvidenceState::False;
				} else {
					rec.linked = EvidenceState::Unknown;
				}
			}

			// Tier 4: configured
			auto relCfgRes = engine::core::detail::normalizeMirroredRelativeConfigPath( moduleId );
			if ( relCfgRes ) {
				rec.mirroredConfigRel = relCfgRes.value().generic_string();
				rec.hasMirroredConfigFile =
					std::filesystem::is_regular_file( configRoot / relCfgRes.value(), ec ) && !ec;
			}
			if ( hasConfigObservationSource && rec.hasMirroredConfigFile ) {
				bool matchedConfig = false;
				const std::string engineKey = "Engine/" + moduleId;
				const std::string engineCfgPath = "Engine/Config/" + rec.mirroredConfigRel;
				if ( req.liveConfigRegistry != nullptr &&
					 ( req.liveConfigRegistry->contains( engineKey ) ||
					   req.liveConfigRegistry->contains( moduleId ) ||
					   req.liveConfigRegistry->contains( engineCfgPath ) ) ) {
					matchedConfig = true;
				}
				if ( !matchedConfig ) {
					for ( const std::string& obs : observedConfigPaths ) {
						if ( obs == engineKey || obs == moduleId ||
							 detail::adoption_scan::pathEndsWithBoundary( obs, rec.mirroredConfigRel ) ) {
							matchedConfig = true;
							break;
						}
					}
				}
				rec.configured = matchedConfig ? EvidenceState::True : EvidenceState::False;
			}

			// Tier 5: ran
			if ( hasRanObservationSource ) {
				const bool didRun =
					liveRanModules.contains( moduleId ) || receiptRanModules.contains( moduleId );
				rec.ran = didRun ? EvidenceState::True : EvidenceState::False;
			}

			// Compute single authoritative level (strongest true evidence).
			if ( rec.ran == EvidenceState::True ) {
				rec.level = AdoptionLevel::Ran;
			} else if ( rec.configured == EvidenceState::True ) {
				rec.level = AdoptionLevel::Configured;
			} else if ( rec.linked == EvidenceState::True ) {
				rec.level = AdoptionLevel::Linked;
			} else if ( rec.compiled == EvidenceState::True ) {
				rec.level = AdoptionLevel::Compiled;
			} else if ( rec.included == EvidenceState::True ) {
				rec.level = AdoptionLevel::Included;
			} else {
				rec.level = AdoptionLevel::None;
			}

			summary.allModules.record( rec.level );
			if ( rec.isFrontier ) {
				summary.frontierModules.record( rec.level );
			} else {
				summary.coreModules.record( rec.level );
			}

			DomainAdoptionSummary& dom = domainMap[rec.domain];
			if ( dom.domain.empty() ) {
				dom.domain = rec.domain;
			}
			dom.all.record( rec.level );
			if ( rec.isFrontier ) {
				dom.frontier.record( rec.level );
			} else {
				dom.core.record( rec.level );
			}

			summary.modules.push_back( std::move( rec ) );
		}

		for ( auto& entry : domainMap ) {
			summary.domains.push_back( std::move( entry.second ) );
		}
		return summary;
	}
};

} // namespace engine::core::platform

#endif // ORRA_ENGINE_CORE_DIAGNOSTICS_MODULE_ADOPTION_AND_PLATFORM_HPP_INCLUDED
