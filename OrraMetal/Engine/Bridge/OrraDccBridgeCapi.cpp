#include "Engine/Bridge/OrraDccBridgeCapi.h"
#include "Engine/Bridge/DccBridgeEngine.hpp"

#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <sstream>
#include <string>
#include <string_view>

struct OrraBridgeHandle {
	engine::bridge::DccBridgeEngine engine{};
	engine::bridge::DccLiveSyncClient liveClient{};
};

namespace {

int32_t mapBridgeErrorToStatus( engine::bridge::BridgeErrorCode code ) noexcept {
	using engine::bridge::BridgeErrorCode;
	switch ( code ) {
		case BridgeErrorCode::None:
			return ORRA_BRIDGE_OK;
		case BridgeErrorCode::FileNotFound:
			return ORRA_BRIDGE_ERR_NOT_FOUND;
		case BridgeErrorCode::IoError:
			return ORRA_BRIDGE_ERR_IO;
		case BridgeErrorCode::PayloadTooLarge:
		case BridgeErrorCode::InvalidArgument:
		case BridgeErrorCode::AbiMismatch:
			return ORRA_BRIDGE_ERR_INVALID_ARG;
		case BridgeErrorCode::ParseError:
		case BridgeErrorCode::CompressedStreamError:
			return ORRA_BRIDGE_ERR_PARSE;
		case BridgeErrorCode::UnsupportedFormat:
			return ORRA_BRIDGE_ERR_UNSUPPORTED;
		case BridgeErrorCode::ForbiddenOslDetected:
			return ORRA_BRIDGE_ERR_FORBIDDEN_OSL;
		case BridgeErrorCode::ValidationFailed:
			return ORRA_BRIDGE_ERR_VALIDATION;
		case BridgeErrorCode::CookFailed:
			return ORRA_BRIDGE_ERR_COOK;
		case BridgeErrorCode::SocketError:
			return ORRA_BRIDGE_ERR_SOCKET;
	}
	return ORRA_BRIDGE_ERR_INTERNAL;
}

bool writeOutString( std::string_view text, char** outStr, size_t* outLen ) noexcept {
	if ( outStr != nullptr ) {
		*outStr = nullptr;
	}
	if ( outLen != nullptr ) {
		*outLen = 0u;
	}
	if ( outStr == nullptr ) {
		return true;
	}
	char* buf = static_cast<char*>( std::malloc( text.size() + 1u ) );
	if ( buf == nullptr ) {
		return false;
	}
	if ( !text.empty() ) {
		std::memcpy( buf, text.data(), text.size() );
	}
	buf[text.size()] = '\0';
	*outStr = buf;
	if ( outLen != nullptr ) {
		*outLen = text.size();
	}
	return true;
}

std::string buildErrorJson( engine::bridge::BridgeErrorCode code, std::string_view msg ) {
	std::ostringstream oss;
	oss << "{\"abi_version\":" << engine::bridge::kDccBridgeAbiVersion << ",\"ok\":false,\"error_code\":\""
		<< engine::bridge::bridgeErrorCodeName( code ) << "\",\"error_message\":\"";
	engine::bridge::appendBridgeJsonEscaped( oss, msg );
	oss << "\"}";
	return oss.str();
}

} // namespace

extern "C" {

ORRA_BRIDGE_API uint32_t orra_bridge_abi_version( void ) {
	return engine::bridge::kDccBridgeAbiVersion;
}

ORRA_BRIDGE_API OrraBridgeHandle* orra_bridge_create( void ) {
	try {
		engine::bridge::DccBridgeEngineConfig cfg{};
		engine::core::ConfigRegistry reg;
		if ( auto loaded = engine::bridge::DccBridgeEngineConfig::loadDefaultConfig( reg ); loaded ) {
			cfg = *loaded.value();
		}
		auto* handle = new OrraBridgeHandle();
		handle->engine.setConfig( cfg );
		handle->liveClient = engine::bridge::DccLiveSyncClient( cfg );
		return handle;
	} catch ( ... ) {
		return nullptr;
	}
}

ORRA_BRIDGE_API void orra_bridge_destroy( OrraBridgeHandle* handle ) {
	delete handle;
}

ORRA_BRIDGE_API int32_t orra_bridge_import_file( OrraBridgeHandle* handle, const char* path, char** out_json,
												 size_t* out_len ) {
	try {
		if ( handle == nullptr || path == nullptr || path[0] == '\0' ) {
			(void)writeOutString( buildErrorJson( engine::bridge::BridgeErrorCode::InvalidArgument,
												  "orra_bridge_import_file requires non-null handle and path" ),
								  out_json, out_len );
			return ORRA_BRIDGE_ERR_INVALID_ARG;
		}
		const auto imp = handle->engine.importFile( std::filesystem::path( path ) );
		if ( !imp.ok ) {
			std::ostringstream oss;
			oss << "{\"abi_version\":" << engine::bridge::kDccBridgeAbiVersion
				<< ",\"ok\":false,\"error_code\":\"" << engine::bridge::bridgeErrorCodeName( imp.errorCode )
				<< "\",\"error_message\":\"";
			engine::bridge::appendBridgeJsonEscaped( oss, imp.errorMessage );
			oss << "\",\"osl_audit\":" << imp.oslAudit.toJson() << "}";
			(void)writeOutString( oss.str(), out_json, out_len );
			return mapBridgeErrorToStatus( imp.errorCode );
		}
		const std::string canonical = engine::bridge::serializeSceneToOrraAssetJson( imp.package );
		if ( !writeOutString( canonical, out_json, out_len ) ) {
			return ORRA_BRIDGE_ERR_INTERNAL;
		}
		return ORRA_BRIDGE_OK;
	} catch ( ... ) {
		(void)writeOutString(
			buildErrorJson( engine::bridge::BridgeErrorCode::IoError, "Unhandled exception in import_file" ),
			out_json, out_len );
		return ORRA_BRIDGE_ERR_INTERNAL;
	}
}

ORRA_BRIDGE_API int32_t orra_bridge_validate_and_cook_json( OrraBridgeHandle* handle, const char* asset_json,
															const char* out_orck_path, char** out_report_json,
															size_t* out_len ) {
	try {
		if ( handle == nullptr || asset_json == nullptr ) {
			(void)writeOutString(
				buildErrorJson( engine::bridge::BridgeErrorCode::InvalidArgument,
								"orra_bridge_validate_and_cook_json requires non-null handle and asset_json" ),
				out_report_json, out_len );
			return ORRA_BRIDGE_ERR_INVALID_ARG;
		}

		const auto imp = handle->engine.importOrraAssetJson( asset_json, "<capi_asset_json>" );
		if ( !imp.ok ) {
			std::ostringstream oss;
			oss << "{\"abi_version\":" << engine::bridge::kDccBridgeAbiVersion
				<< ",\"ok\":false,\"error_code\":\"" << engine::bridge::bridgeErrorCodeName( imp.errorCode )
				<< "\",\"error_message\":\"";
			engine::bridge::appendBridgeJsonEscaped( oss, imp.errorMessage );
			oss << "\",\"osl_audit\":" << imp.oslAudit.toJson() << "}";
			(void)writeOutString( oss.str(), out_report_json, out_len );
			return mapBridgeErrorToStatus( imp.errorCode );
		}

		const auto cook = handle->engine.cookAndPack( imp.package );
		if ( !cook.ok ) {
			(void)writeOutString( cook.toJson(), out_report_json, out_len );
			return mapBridgeErrorToStatus( cook.errorCode );
		}

		if ( out_orck_path != nullptr && out_orck_path[0] != '\0' ) {
			std::string ioErr;
			if ( !engine::bridge::detail::atomicWriteFile( std::filesystem::path( out_orck_path ),
														   cook.orckBytes, ioErr ) ) {
				(void)writeOutString(
					buildErrorJson( engine::bridge::BridgeErrorCode::IoError, "Failed to write ORCK: " + ioErr ),
					out_report_json, out_len );
				return ORRA_BRIDGE_ERR_IO;
			}
		}

		if ( !writeOutString( cook.toJson(), out_report_json, out_len ) ) {
			return ORRA_BRIDGE_ERR_INTERNAL;
		}
		return ORRA_BRIDGE_OK;
	} catch ( ... ) {
		(void)writeOutString( buildErrorJson( engine::bridge::BridgeErrorCode::CookFailed,
											  "Unhandled exception in validate_and_cook_json" ),
							  out_report_json, out_len );
		return ORRA_BRIDGE_ERR_INTERNAL;
	}
}

ORRA_BRIDGE_API int32_t orra_bridge_check_osl_json( OrraBridgeHandle* handle, const char* graph_json,
													char** out_report_json, size_t* out_len ) {
	try {
		if ( handle == nullptr || graph_json == nullptr ) {
			(void)writeOutString(
				buildErrorJson( engine::bridge::BridgeErrorCode::InvalidArgument,
								"orra_bridge_check_osl_json requires non-null handle and graph_json" ),
				out_report_json, out_len );
			return ORRA_BRIDGE_ERR_INVALID_ARG;
		}
		const auto audit = engine::bridge::auditOslJson( graph_json );
		if ( !writeOutString( audit.toJson(), out_report_json, out_len ) ) {
			return ORRA_BRIDGE_ERR_INTERNAL;
		}
		return audit.passed ? ORRA_BRIDGE_OK : ORRA_BRIDGE_ERR_FORBIDDEN_OSL;
	} catch ( ... ) {
		(void)writeOutString( buildErrorJson( engine::bridge::BridgeErrorCode::ParseError,
											  "Unhandled exception in check_osl_json" ),
							  out_report_json, out_len );
		return ORRA_BRIDGE_ERR_INTERNAL;
	}
}

ORRA_BRIDGE_API int32_t orra_bridge_push_live_sync( OrraBridgeHandle* handle, const char* endpoint_or_dir,
													const char* payload_json, char** out_report_json,
													size_t* out_len ) {
	try {
		if ( handle == nullptr || endpoint_or_dir == nullptr || endpoint_or_dir[0] == '\0' ||
			 payload_json == nullptr ) {
			(void)writeOutString(
				buildErrorJson( engine::bridge::BridgeErrorCode::InvalidArgument,
								"orra_bridge_push_live_sync requires non-null handle, endpoint, and payload" ),
				out_report_json, out_len );
			return ORRA_BRIDGE_ERR_INVALID_ARG;
		}

		const auto osl = engine::bridge::auditOslJson( payload_json );
		if ( !osl.passed ) {
			(void)writeOutString( osl.toJson(), out_report_json, out_len );
			return ORRA_BRIDGE_ERR_FORBIDDEN_OSL;
		}

		std::string err;
		if ( !handle->liveClient.pushUnified( endpoint_or_dir, payload_json, err ) ) {
			(void)writeOutString( buildErrorJson( engine::bridge::BridgeErrorCode::SocketError, err ),
								  out_report_json, out_len );
			return ORRA_BRIDGE_ERR_SOCKET;
		}

		std::ostringstream oss;
		oss << "{\"abi_version\":" << engine::bridge::kDccBridgeAbiVersion << ",\"ok\":true,\"timestamp_utc\":\""
			<< engine::bridge::detail::utcNowIso8601() << "\",\"endpoint\":\"";
		engine::bridge::appendBridgeJsonEscaped( oss, endpoint_or_dir );
		oss << "\"}";
		if ( !writeOutString( oss.str(), out_report_json, out_len ) ) {
			return ORRA_BRIDGE_ERR_INTERNAL;
		}
		return ORRA_BRIDGE_OK;
	} catch ( ... ) {
		(void)writeOutString( buildErrorJson( engine::bridge::BridgeErrorCode::SocketError,
											  "Unhandled exception in push_live_sync" ),
							  out_report_json, out_len );
		return ORRA_BRIDGE_ERR_INTERNAL;
	}
}

ORRA_BRIDGE_API int32_t orra_bridge_install_host_shim( OrraBridgeHandle* handle, uint32_t target_id,
													   const char* dest_dir, char** out_installed_path,
													   size_t* out_len ) {
	try {
		if ( handle == nullptr || dest_dir == nullptr || dest_dir[0] == '\0' ||
			 target_id > static_cast<uint32_t>( ORRA_BRIDGE_TARGET_MAYA_CPP_PLUGIN ) ) {
			(void)writeOutString(
				buildErrorJson( engine::bridge::BridgeErrorCode::InvalidArgument,
								"orra_bridge_install_host_shim received invalid handle, target_id, or dest_dir" ),
				out_installed_path, out_len );
			return ORRA_BRIDGE_ERR_INVALID_ARG;
		}
		const auto target = static_cast<engine::bridge::BridgeHostTarget>( target_id );
		const auto res = handle->engine.installHostShim( target, std::filesystem::path( dest_dir ) );
		if ( !res.ok ) {
			(void)writeOutString( buildErrorJson( res.errorCode, res.errorMessage ), out_installed_path,
								  out_len );
			return mapBridgeErrorToStatus( res.errorCode );
		}
		if ( !writeOutString( res.installedPath, out_installed_path, out_len ) ) {
			return ORRA_BRIDGE_ERR_INTERNAL;
		}
		return ORRA_BRIDGE_OK;
	} catch ( ... ) {
		(void)writeOutString( buildErrorJson( engine::bridge::BridgeErrorCode::IoError,
											  "Unhandled exception in install_host_shim" ),
							  out_installed_path, out_len );
		return ORRA_BRIDGE_ERR_INTERNAL;
	}
}

ORRA_BRIDGE_API void orra_bridge_free_string( char* ptr ) {
	std::free( ptr );
}

} // extern "C"
