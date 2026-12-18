#pragma once

#include <stddef.h>
#include <stdint.h>

#ifndef ORRA_BRIDGE_API
#if defined( __GNUC__ ) || defined( __clang__ )
#define ORRA_BRIDGE_API __attribute__( ( visibility( "default" ) ) )
#else
#define ORRA_BRIDGE_API
#endif
#endif

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// OrraMetal DCC Bridge Stable C ABI (liborra_bridge.dylib)
//
// Consumed by:
//   - Thin Blender Python host shim (ctypes)
//   - Thin Maya Python host shim (ctypes)
//   - Native Maya C++ MPxCommand plugin (.bundle)
//   - External DCC / studio pipeline tooling
//
// Ownership:
//   - Every heap string returned via `out_*` MUST be released by calling
//     `orra_bridge_free_string( ptr )`.
//   - No C++ exceptions ever cross this ABI boundary.
// ============================================================================

typedef struct OrraBridgeHandle OrraBridgeHandle;

typedef enum OrraBridgeStatus {
	ORRA_BRIDGE_OK = 0,
	ORRA_BRIDGE_ERR_INVALID_ARG = -1,
	ORRA_BRIDGE_ERR_NOT_FOUND = -2,
	ORRA_BRIDGE_ERR_PARSE = -3,
	ORRA_BRIDGE_ERR_FORBIDDEN_OSL = -4,
	ORRA_BRIDGE_ERR_VALIDATION = -5,
	ORRA_BRIDGE_ERR_COOK = -6,
	ORRA_BRIDGE_ERR_IO = -7,
	ORRA_BRIDGE_ERR_SOCKET = -8,
	ORRA_BRIDGE_ERR_UNSUPPORTED = -9,
	ORRA_BRIDGE_ERR_INTERNAL = -10,
} OrraBridgeStatus;

typedef enum OrraBridgeHostTargetId {
	ORRA_BRIDGE_TARGET_BLENDER_PYTHON = 0,
	ORRA_BRIDGE_TARGET_MAYA_PYTHON = 1,
	ORRA_BRIDGE_TARGET_MAYA_CPP_PLUGIN = 2,
} OrraBridgeHostTargetId;

ORRA_BRIDGE_API uint32_t orra_bridge_abi_version( void );

ORRA_BRIDGE_API OrraBridgeHandle* orra_bridge_create( void );
ORRA_BRIDGE_API void orra_bridge_destroy( OrraBridgeHandle* handle );

ORRA_BRIDGE_API int32_t orra_bridge_import_file( OrraBridgeHandle* handle, const char* path, char** out_json,
												 size_t* out_len );

ORRA_BRIDGE_API int32_t orra_bridge_validate_and_cook_json( OrraBridgeHandle* handle, const char* asset_json,
															const char* out_orck_path, char** out_report_json,
															size_t* out_len );

ORRA_BRIDGE_API int32_t orra_bridge_check_osl_json( OrraBridgeHandle* handle, const char* graph_json,
													char** out_report_json, size_t* out_len );

ORRA_BRIDGE_API int32_t orra_bridge_push_live_sync( OrraBridgeHandle* handle, const char* endpoint_or_dir,
													const char* payload_json, char** out_report_json,
													size_t* out_len );

ORRA_BRIDGE_API int32_t orra_bridge_install_host_shim( OrraBridgeHandle* handle, uint32_t target_id,
													   const char* dest_dir, char** out_installed_path,
													   size_t* out_len );

ORRA_BRIDGE_API void orra_bridge_free_string( char* ptr );

#ifdef __cplusplus
}
#endif
