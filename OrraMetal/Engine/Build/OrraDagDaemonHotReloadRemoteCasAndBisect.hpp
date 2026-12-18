#pragma once

#include "Engine/Build/OrraDag.hpp"
#include "Engine/Build/OrraDagDaemonHotReloadRemoteCasAndBisect.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <filesystem>
#include <iomanip>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <queue>
#include <set>
#include <shared_mutex>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <typeinfo>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <compression.h>
#include <dirent.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <sys/clonefile.h>
#include <sys/event.h>
#include <sys/file.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/time.h>
#include <unistd.h>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::build {

namespace frontier_detail {

inline constexpr uint32_t kRemoteCasFrameMagic = 0x52434153u; // "RCAS"
inline constexpr uint32_t kRemoteCasFrameVersion = 1u;

[[nodiscard]] inline uint64_t nextHotSeq() noexcept {
	static std::atomic<uint64_t> seq{ 1u };
	return seq.fetch_add( 1u, std::memory_order_relaxed );
}

// Raise soft RLIMIT_NOFILE up to min(desiredFds, kern.maxfilesperproc) so kqueue
// EVFILT_VNODE watchers can monitor large workspaces on macOS where default soft limit is 256.
inline void ensureProcessFdLimit( uint64_t desiredFds ) noexcept {
	struct rlimit rl{};
	if ( ::getrlimit( RLIMIT_NOFILE, &rl ) != 0 )
		return;

	uint64_t kernelCap = 10240ull;
	int maxFilesPerProc = 0;
	size_t sysLen = sizeof( maxFilesPerProc );
	if ( ::sysctlbyname( "kern.maxfilesperproc", &maxFilesPerProc, &sysLen, nullptr, 0u ) == 0 &&
		 maxFilesPerProc > 256 ) {
		kernelCap = static_cast<uint64_t>( maxFilesPerProc );
	}

	uint64_t hardCap = kernelCap;
	if ( rl.rlim_max != RLIM_INFINITY )
		hardCap = std::min<uint64_t>( hardCap, static_cast<uint64_t>( rl.rlim_max ) );

	const uint64_t target = std::min<uint64_t>( desiredFds, hardCap );
	if ( rl.rlim_cur != RLIM_INFINITY && target > static_cast<uint64_t>( rl.rlim_cur ) ) {
		struct rlimit updated = rl;
		updated.rlim_cur = static_cast<rlim_t>( target );
		(void)::setrlimit( RLIMIT_NOFILE, &updated );
	}
}

[[nodiscard]] inline std::string normalizeRelPath( std::string_view raw ) {
	if ( raw.empty() )
		return {};
	std::string cleaned;
	cleaned.reserve( raw.size() );
	for ( const char ch : raw ) {
		cleaned.push_back( ch == '\\' ? '/' : ch );
	}
	std::filesystem::path p( cleaned );
	std::string norm = p.lexically_normal().generic_string();
	while ( norm.size() >= 2u && norm[0] == '.' && norm[1] == '/' )
		norm.erase( 0u, 2u );
	while ( !norm.empty() && norm.back() == '/' )
		norm.pop_back();
	if ( norm == "." )
		norm.clear();
	return norm;
}

[[nodiscard]] inline std::pair<std::string, std::string> splitParentAndLeaf( std::string_view relPath ) {
	const size_t slash = relPath.find_last_of( '/' );
	if ( slash == std::string_view::npos )
		return { std::string{}, std::string( relPath ) };
	return { std::string( relPath.substr( 0u, slash ) ), std::string( relPath.substr( slash + 1u ) ) };
}

[[nodiscard]] inline std::string joinRelPath( std::string_view parent, std::string_view leaf ) {
	if ( parent.empty() )
		return std::string( leaf );
	std::string out;
	out.reserve( parent.size() + 1u + leaf.size() );
	out.append( parent );
	out.push_back( '/' );
	out.append( leaf );
	return out;
}

[[nodiscard]] inline bool isIdentChar( char ch ) noexcept {
	const unsigned char u = static_cast<unsigned char>( ch );
	return std::isalnum( u ) != 0 || ch == '_';
}

// Distinguish C++14 numeric digit separators (e.g. 16'384, 0xFF'AA) from single-quoted
// character literals (including u'x', U'x', L'x', and u8'x').
[[nodiscard]] inline bool isCppCharLiteralStart( std::string_view src, size_t quoteIdx ) noexcept {
	if ( quoteIdx == 0u )
		return true;
	const char prev = src[quoteIdx - 1u];
	if ( !isIdentChar( prev ) )
		return true;
	if ( ( prev == 'u' || prev == 'U' || prev == 'L' ) &&
		 ( quoteIdx == 1u || !isIdentChar( src[quoteIdx - 2u] ) ) ) {
		return true;
	}
	if ( prev == '8' && quoteIdx >= 2u && src[quoteIdx - 2u] == 'u' &&
		 ( quoteIdx == 2u || !isIdentChar( src[quoteIdx - 3u] ) ) ) {
		return true;
	}
	return false;
}

// Strips C/C++ line and block comments and normalizes insignificant whitespace while
// preserving string literals, character literals, raw string literals, and token boundaries.
[[nodiscard]] inline std::string stripCommentsAndNormalizeCppInterface( std::string_view src ) {
	std::string noComments;
	noComments.reserve( src.size() );

	const size_t n = src.size();
	size_t i = 0u;
	while ( i < n ) {
		const char ch = src[i];

		// Raw string literal R"delim(...)delim"
		if ( ch == 'R' && i + 1u < n && src[i + 1u] == '"' && ( i == 0u || !isIdentChar( src[i - 1u] ) ) ) {
			const size_t openParen = src.find( '(', i + 2u );
			if ( openParen != std::string_view::npos && openParen - ( i + 2u ) <= 16u ) {
				const std::string_view delim = src.substr( i + 2u, openParen - ( i + 2u ) );
				bool validDelim = true;
				for ( const char dc : delim ) {
					if ( dc == ' ' || dc == '\t' || dc == '\n' || dc == '\r' || dc == ')' || dc == '\\' ) {
						validDelim = false;
						break;
					}
				}
				if ( validDelim ) {
					std::string endSeq;
					endSeq.reserve( delim.size() + 2u );
					endSeq.push_back( ')' );
					endSeq.append( delim );
					endSeq.push_back( '"' );
					const size_t closePos = src.find( endSeq, openParen + 1u );
					if ( closePos != std::string_view::npos ) {
						const size_t endIdx = closePos + endSeq.size();
						noComments.append( src.substr( i, endIdx - i ) );
						i = endIdx;
						continue;
					}
				}
			}
		}

		// Standard string or character literal (ignore C++14 digit separators such as 16'384)
		if ( ch == '"' || ( ch == '\'' && isCppCharLiteralStart( src, i ) ) ) {
			const char quote = ch;
			noComments.push_back( ch );
			++i;
			while ( i < n ) {
				const char c = src[i];
				noComments.push_back( c );
				++i;
				if ( c == '\\' && i < n ) {
					noComments.push_back( src[i] );
					++i;
					continue;
				}
				if ( c == quote )
					break;
			}
			continue;
		}

		// Line comment // ...
		if ( ch == '/' && i + 1u < n && src[i + 1u] == '/' ) {
			i += 2u;
			while ( i < n && src[i] != '\n' )
				++i;
			continue;
		}

		// Block comment /* ... */ — preserve exact newline count so __LINE__ / std::source_location never drift!
		if ( ch == '/' && i + 1u < n && src[i + 1u] == '*' ) {
			i += 2u;
			size_t newlineCount = 0u;
			while ( i + 1u < n && !( src[i] == '*' && src[i + 1u] == '/' ) ) {
				if ( src[i] == '\n' )
					++newlineCount;
				++i;
			}
			if ( i + 1u < n )
				i += 2u;
			else
				i = n;
			if ( newlineCount > 0u ) {
				noComments.append( newlineCount, '\n' );
			} else {
				noComments.push_back( ' ' );
			}
			continue;
		}

		noComments.push_back( ch );
		++i;
	}

	// Normalize horizontal whitespace per line while preserving every '\n' line boundary so
	// __LINE__ and std::source_location::current().line() remain exact across early-cutoff checks.
	std::string canonical;
	canonical.reserve( noComments.size() );
	size_t lineStart = 0u;
	while ( lineStart < noComments.size() ) {
		size_t lineEnd = noComments.find( '\n', lineStart );
		const bool hasNewline = ( lineEnd != std::string::npos );
		if ( !hasNewline )
			lineEnd = noComments.size();

		std::string lineNorm;
		bool inSpace = false;
		bool inStr = false;
		char strQuote = '\0';
		for ( size_t p = lineStart; p < lineEnd; ++p ) {
			const char c = noComments[p];
			if ( inStr ) {
				lineNorm.push_back( c );
				if ( c == '\\' && p + 1u < lineEnd ) {
					lineNorm.push_back( noComments[++p] );
					continue;
				}
				if ( c == strQuote )
					inStr = false;
				continue;
			}
			if ( c == '"' || ( c == '\'' && isCppCharLiteralStart( noComments, p ) ) ) {
				if ( inSpace && !lineNorm.empty() )
					lineNorm.push_back( ' ' );
				inSpace = false;
				inStr = true;
				strQuote = c;
				lineNorm.push_back( c );
				continue;
			}
			if ( c == ' ' || c == '\t' || c == '\r' || c == '\v' || c == '\f' ) {
				inSpace = true;
				continue;
			}
			if ( inSpace && !lineNorm.empty() )
				lineNorm.push_back( ' ' );
			inSpace = false;
			lineNorm.push_back( c );
		}
		canonical.append( lineNorm );
		if ( hasNewline )
			canonical.push_back( '\n' );
		lineStart = hasNewline ? ( lineEnd + 1u ) : noComments.size();
	}
	return canonical;
}

template <class FnPtr> [[nodiscard]] inline FnPtr castDlsym( void* sym ) noexcept {
	static_assert( sizeof( FnPtr ) == sizeof( void* ), "Function pointer must match void* size" );
	FnPtr fn = nullptr;
	std::memcpy( &fn, &sym, sizeof( fn ) );
	return fn;
}

inline void appendCompilerPrefix( const std::string& compilerPath, std::vector<std::string>& argv ) {
	const std::filesystem::path p( compilerPath );
	argv.push_back( compilerPath );
	if ( p.filename() == "xcrun" ) {
		argv.push_back( "clang++" );
	}
}

inline std::vector<uint8_t>& tlsLzfseEncodeScratch( size_t bytes ) {
	static thread_local std::vector<uint8_t> buf;
	if ( buf.size() < bytes )
		buf.resize( bytes );
	return buf;
}

inline std::vector<uint8_t>& tlsLzfseDecodeScratch( size_t bytes ) {
	static thread_local std::vector<uint8_t> buf;
	if ( buf.size() < bytes )
		buf.resize( bytes );
	return buf;
}

[[nodiscard]] inline DagResult<std::vector<uint8_t>>
encodeRemoteCasWireFrame( std::span<const uint8_t> payload, const Digest256& digest, bool enableLzfse,
						  uint32_t minCompressBytes, uint64_t maxBlobBytes ) {
	if ( payload.size() > maxBlobBytes ) {
		return dagErr<std::vector<uint8_t>>( DagStatus::ConfigError, "RemoteCasWireFrame",
											 "blob size exceeds remote_cas_max_blob_bytes limit" );
	}

	RemoteCasWireCodec usedCodec = RemoteCasWireCodec::Raw;
	std::vector<uint8_t> compressedBuf;
	std::span<const uint8_t> storedSpan = payload;

	if ( enableLzfse && payload.size() >= static_cast<size_t>( minCompressBytes ) ) {
		const size_t scratchBytes = ::compression_encode_scratch_buffer_size( COMPRESSION_LZFSE );
		void* scratch = ( scratchBytes > 0u ) ? tlsLzfseEncodeScratch( scratchBytes ).data() : nullptr;
		const size_t dstCap = payload.size() + std::max<size_t>( payload.size() / 8u, 4096u );
		compressedBuf.resize( dstCap );
		const size_t written = ::compression_encode_buffer( compressedBuf.data(), compressedBuf.size(),
															payload.data(), payload.size(), scratch,
															COMPRESSION_LZFSE );
		if ( written > 0u && written < payload.size() ) {
			compressedBuf.resize( written );
			storedSpan = std::span<const uint8_t>( compressedBuf.data(), compressedBuf.size() );
			usedCodec = RemoteCasWireCodec::Lzfse;
		}
	}

	RemoteCasWireHeader hdr{};
	hdr.magic = kRemoteCasFrameMagic;
	hdr.version = kRemoteCasFrameVersion;
	hdr.codec = static_cast<uint32_t>( usedCodec );
	hdr.payloadCrc32 = engine::core::fastCrc32( storedSpan );
	hdr.uncompressedBytes = static_cast<uint64_t>( payload.size() );
	hdr.storedBytes = static_cast<uint64_t>( storedSpan.size() );
	hdr.expectedSha256 = digest.bytes;

	std::vector<uint8_t> frame( sizeof( RemoteCasWireHeader ) + storedSpan.size() );
	std::memcpy( frame.data(), &hdr, sizeof( RemoteCasWireHeader ) );
	if ( !storedSpan.empty() ) {
		std::memcpy( frame.data() + sizeof( RemoteCasWireHeader ), storedSpan.data(), storedSpan.size() );
	}
	return dagOk<std::vector<uint8_t>>( std::move( frame ) );
}

[[nodiscard]] inline DagResult<std::vector<uint8_t>>
decodeRemoteCasWireFrame( std::span<const uint8_t> frame, const Digest256& expectedDigest,
						  uint64_t maxBlobBytes ) {
	if ( frame.size() < sizeof( RemoteCasWireHeader ) ) {
		return dagErr<std::vector<uint8_t>>( DagStatus::CasCorrupt, "RemoteCasWireFrame",
											 "truncated remote CAS wire frame header" );
	}
	RemoteCasWireHeader hdr{};
	std::memcpy( &hdr, frame.data(), sizeof( RemoteCasWireHeader ) );
	if ( hdr.magic != kRemoteCasFrameMagic || hdr.version != kRemoteCasFrameVersion ) {
		return dagErr<std::vector<uint8_t>>( DagStatus::CasCorrupt, "RemoteCasWireFrame",
											 "remote CAS wire frame magic or version mismatch" );
	}
	if ( hdr.uncompressedBytes > maxBlobBytes ) {
		return dagErr<std::vector<uint8_t>>( DagStatus::ConfigError, "RemoteCasWireFrame",
											 "remote blob exceeds remote_cas_max_blob_bytes limit" );
	}
	if ( hdr.storedBytes != ( frame.size() - sizeof( RemoteCasWireHeader ) ) ) {
		return dagErr<std::vector<uint8_t>>( DagStatus::CasCorrupt, "RemoteCasWireFrame",
											 "remote CAS wire frame stored byte count mismatch" );
	}

	const std::span<const uint8_t> storedPayload =
		frame.subspan( sizeof( RemoteCasWireHeader ), static_cast<size_t>( hdr.storedBytes ) );
	const uint32_t actualCrc = engine::core::fastCrc32( storedPayload );
	if ( actualCrc != hdr.payloadCrc32 ) {
		return dagErr<std::vector<uint8_t>>( DagStatus::CasCorrupt, "RemoteCasWireFrame",
											 "remote CAS wire payload CRC32 mismatch" );
	}

	Digest256 headerDigest{};
	headerDigest.bytes = hdr.expectedSha256;
	if ( headerDigest != expectedDigest ) {
		return dagErr<std::vector<uint8_t>>( DagStatus::CasCorrupt, "RemoteCasWireFrame",
											 "remote CAS wire header SHA-256 does not match requested digest" );
	}

	std::vector<uint8_t> decoded;
	const auto codec = static_cast<RemoteCasWireCodec>( hdr.codec );
	if ( codec == RemoteCasWireCodec::Raw ) {
		if ( hdr.storedBytes != hdr.uncompressedBytes ) {
			return dagErr<std::vector<uint8_t>>( DagStatus::CasCorrupt, "RemoteCasWireFrame",
												 "raw wire frame stored/uncompressed length mismatch" );
		}
		decoded.assign( storedPayload.begin(), storedPayload.end() );
	} else if ( codec == RemoteCasWireCodec::Lzfse ) {
		if ( hdr.uncompressedBytes == 0u ) {
			if ( hdr.storedBytes != 0u ) {
				return dagErr<std::vector<uint8_t>>( DagStatus::CasCorrupt, "RemoteCasWireFrame",
													 "non-empty LZFSE payload for zero-length blob" );
			}
			decoded.clear();
		} else {
			if ( hdr.storedBytes == 0u ) {
				return dagErr<std::vector<uint8_t>>( DagStatus::CasCorrupt, "RemoteCasWireFrame",
													 "empty LZFSE payload for non-zero uncompressedBytes" );
			}
			if ( hdr.uncompressedBytes >= static_cast<uint64_t>( std::numeric_limits<size_t>::max() ) ) {
				return dagErr<std::vector<uint8_t>>( DagStatus::CasCorrupt, "RemoteCasWireFrame",
													 "LZFSE declared uncompressedBytes overflows size_t" );
			}
			// Bound decode allocation safely against storedBytes ratio before zero-filling memory.
			constexpr uint64_t kLzfseDirectRatioCap = 64ull;
			constexpr uint64_t kLzfseAbsoluteRatioCap = 4096ull;
			constexpr uint64_t kLzfseSmallFloorBytes = 65536ull;
			if ( hdr.uncompressedBytes > kLzfseSmallFloorBytes &&
				 ( hdr.uncompressedBytes / hdr.storedBytes ) > kLzfseAbsoluteRatioCap ) {
				return dagErr<std::vector<uint8_t>>( DagStatus::CasCorrupt, "RemoteCasWireFrame",
													 "LZFSE declared expansion ratio exceeds safe decode bound" );
			}

			const size_t expectedLen = static_cast<size_t>( hdr.uncompressedBytes );
			const bool allowDirectAlloc =
				( hdr.uncompressedBytes <= kLzfseSmallFloorBytes ) ||
				( ( hdr.uncompressedBytes / hdr.storedBytes ) <= kLzfseDirectRatioCap );

			if ( allowDirectAlloc ) {
				const size_t scratchBytes = ::compression_decode_scratch_buffer_size( COMPRESSION_LZFSE );
				void* scratch = ( scratchBytes > 0u ) ? tlsLzfseDecodeScratch( scratchBytes ).data() : nullptr;
				// +1 sentinel byte distinguishes exact-size output from buffer-too-small truncation.
				decoded.resize( expectedLen + 1u );
				const size_t outLen = ::compression_decode_buffer( decoded.data(), decoded.size(),
																   storedPayload.data(), storedPayload.size(),
																   scratch, COMPRESSION_LZFSE );
				if ( outLen != expectedLen ) {
					return dagErr<std::vector<uint8_t>>( DagStatus::CasCorrupt, "RemoteCasWireFrame",
														 "LZFSE decompression failed or produced wrong byte count" );
				}
				decoded.resize( outLen );
			} else {
				// High declared expansion ratio: stream-decode in bounded chunks so corrupt headers
				// fail immediately without allocating or zero-filling expectedLen bytes up front.
				compression_stream stream{};
				if ( ::compression_stream_init( &stream, COMPRESSION_STREAM_DECODE, COMPRESSION_LZFSE ) !=
					 COMPRESSION_STATUS_OK ) {
					return dagErr<std::vector<uint8_t>>( DagStatus::CasCorrupt, "RemoteCasWireFrame",
														 "LZFSE stream decoder initialization failed" );
				}
				struct StreamDestroyGuard {
					compression_stream* s;
					~StreamDestroyGuard() noexcept { (void)::compression_stream_destroy( s ); }
				} streamGuard{ &stream };

				const size_t maxAllowed = expectedLen + 1u;
				const uint64_t ratioSeed = ( hdr.storedBytes <= ( std::numeric_limits<uint64_t>::max() / 16ull ) )
											   ? ( hdr.storedBytes * 16ull )
											   : kLzfseSmallFloorBytes;
				decoded.reserve( std::min<size_t>(
					expectedLen, static_cast<size_t>( std::max<uint64_t>( kLzfseSmallFloorBytes, ratioSeed ) ) ) );

				std::array<uint8_t, 32768> outBuf;
				stream.src_ptr = storedPayload.data();
				stream.src_size = storedPayload.size();
				bool streamEnded = false;
				while ( !streamEnded ) {
					if ( decoded.size() >= maxAllowed ) {
						return dagErr<std::vector<uint8_t>>(
							DagStatus::CasCorrupt, "RemoteCasWireFrame",
							"LZFSE streaming output exceeded declared uncompressedBytes" );
					}
					const size_t step = std::min<size_t>( outBuf.size(), maxAllowed - decoded.size() );
					const size_t srcBefore = stream.src_size;
					stream.dst_ptr = outBuf.data();
					stream.dst_size = step;
					const compression_status st =
						::compression_stream_process( &stream, COMPRESSION_STREAM_FINALIZE );
					const size_t produced = step - stream.dst_size;
					if ( produced > 0u ) {
						decoded.insert( decoded.end(), outBuf.data(), outBuf.data() + produced );
					}
					if ( st == COMPRESSION_STATUS_END ) {
						streamEnded = true;
					} else if ( st == COMPRESSION_STATUS_ERROR ||
								( produced == 0u && stream.src_size == srcBefore ) ) {
						return dagErr<std::vector<uint8_t>>( DagStatus::CasCorrupt, "RemoteCasWireFrame",
															 "LZFSE streaming decompression failed or truncated" );
					}
				}
				if ( decoded.size() != expectedLen ) {
					return dagErr<std::vector<uint8_t>>(
						DagStatus::CasCorrupt, "RemoteCasWireFrame",
						"LZFSE streaming decompression produced wrong byte count" );
				}
			}
		}
	} else {
		return dagErr<std::vector<uint8_t>>( DagStatus::CasCorrupt, "RemoteCasWireFrame",
											 "unknown remote CAS wire codec id" );
	}

	const Digest256 actualDigest = Sha256::hashBytes( decoded );
	if ( actualDigest != expectedDigest ) {
		return dagErr<std::vector<uint8_t>>( DagStatus::CasCorrupt, "RemoteCasWireFrame",
											 "SHA-256 verification failed on fetched remote CAS blob" );
	}
	return dagOk<std::vector<uint8_t>>( std::move( decoded ) );
}

} // namespace frontier_detail

// ============================================================================
// 1. Resident macOS kqueue(2) / EVFILT_VNODE + In-Memory Merkle Build Daemon
// ============================================================================

class ResidentKqueueMerkleDaemon {
	struct WatchEntry {
		uint64_t watchId = 0u;
		int fd = -1;
		bool isDir = false;
		std::string relPath{};
		Sha256::FileStatSnapshot lastStat{};
		Digest256 contentDigest{};
		uint64_t lastEventNs = 0u;
	};

	struct MerkleDirNode {
		std::map<std::string, Digest256> childFileDigests{};
		std::map<std::string, Digest256> childDirDigests{};
		Digest256 merkleDigest{};
	};

	OrraDagFrontierConfig cfg_{};
	bool enabled_ = true;
	int kqFd_ = -1;
	uint64_t nextWatchId_ = 1u;
	std::filesystem::path workspaceRoot_{};
	std::vector<struct kevent> eventScratch_{};

	std::unordered_map<uint64_t, WatchEntry> watchesById_{};
	std::unordered_map<std::string, uint64_t> fileWatchIdByRel_{};
	std::unordered_map<std::string, uint64_t> dirWatchIdByRel_{};
	std::unordered_map<std::string, MerkleDirNode> merkleDirs_{};

	// Reverse include-dependency graph: header -> including headers, file -> TU nodes, node -> downstream nodes.
	std::unordered_map<std::string, std::vector<std::string>> reverseHeaderToHeaders_{};
	std::unordered_map<std::string, std::vector<std::string>> reverseFileToNodes_{};
	std::unordered_map<std::string, std::vector<std::string>> reverseNodeToNodes_{};

	static constexpr int kWatchOpenFlags =
#ifdef O_EVTONLY
		O_EVTONLY | O_CLOEXEC;
#else
		O_RDONLY | O_CLOEXEC;
#endif

	static constexpr uint32_t kFileEventMask =
		NOTE_WRITE | NOTE_EXTEND | NOTE_ATTRIB | NOTE_DELETE | NOTE_RENAME | NOTE_REVOKE;
	static constexpr uint32_t kDirEventMask =
		NOTE_WRITE | NOTE_EXTEND | NOTE_DELETE | NOTE_RENAME | NOTE_REVOKE | NOTE_LINK;

	[[nodiscard]] static bool shouldIgnoreName( std::string_view name ) noexcept {
		return name == "." || name == ".." || name == ".git" || name == ".DS_Store";
	}

	[[nodiscard]] static Digest256 computeDirMerkleDigest( const MerkleDirNode& node ) noexcept {
		Sha256 h;
		h.updateString( "ORRA_MERKLE_DIR_V1" );
		h.updateU64( static_cast<uint64_t>( node.childFileDigests.size() ) );
		for ( const auto& [name, dig] : node.childFileDigests ) {
			h.updateString( "F" );
			h.updateString( name );
			h.updateDigest( dig );
		}
		h.updateU64( static_cast<uint64_t>( node.childDirDigests.size() ) );
		for ( const auto& [name, dig] : node.childDirDigests ) {
			h.updateString( "D" );
			h.updateString( name );
			h.updateDigest( dig );
		}
		return h.finish();
	}

	[[nodiscard]] DagResult<uint64_t> attachWatchLocked( const std::string& relPath,
														 const std::filesystem::path& absPath, bool isDir,
														 const Sha256::FileStatSnapshot& statSnap,
														 const Digest256& digest ) {
		if ( isDir ) {
			if ( dirWatchIdByRel_.size() >= cfg_.kqueueMaxWatchedDirs ) {
				return dagErr<uint64_t>( DagStatus::ConfigError, relPath,
										 "kqueue_max_watched_dirs limit exceeded" );
			}
		} else {
			if ( fileWatchIdByRel_.size() >= cfg_.kqueueMaxWatchedFiles ) {
				return dagErr<uint64_t>( DagStatus::ConfigError, relPath,
										 "kqueue_max_watched_files limit exceeded" );
			}
		}

		const int fd = ::open( absPath.c_str(), kWatchOpenFlags );
		if ( fd < 0 ) {
			return dagErr<uint64_t>( DagStatus::IoError, absPath.string(),
									 std::string( "open(O_EVTONLY) failed: " ) + std::strerror( errno ) );
		}

		const uint64_t watchId = nextWatchId_++;
		struct kevent kev{};
		EV_SET( &kev, static_cast<uintptr_t>( fd ), EVFILT_VNODE, static_cast<uint16_t>( EV_ADD | EV_CLEAR ),
				isDir ? kDirEventMask : kFileEventMask, 0,
				reinterpret_cast<void*>( static_cast<uintptr_t>( watchId ) ) );
		if ( ::kevent( kqFd_, &kev, 1, nullptr, 0, nullptr ) != 0 ) {
			const int savedErr = errno;
			::close( fd );
			return dagErr<uint64_t>( DagStatus::IoError, absPath.string(),
									 std::string( "kevent(EV_ADD) failed: " ) + std::strerror( savedErr ) );
		}

		WatchEntry entry{};
		entry.watchId = watchId;
		entry.fd = fd;
		entry.isDir = isDir;
		entry.relPath = relPath;
		entry.lastStat = statSnap;
		entry.contentDigest = digest;
		entry.lastEventNs = 0u;

		watchesById_.emplace( watchId, std::move( entry ) );
		if ( isDir )
			dirWatchIdByRel_[relPath] = watchId;
		else
			fileWatchIdByRel_[relPath] = watchId;
		return dagOk<uint64_t>( watchId );
	}

	// Open fd and register EVFILT_VNODE EV_ADD BEFORE hashing file content so neither an in-place
	// write nor an atomic save can slip unobserved between hashing and watching.
	[[nodiscard]] DagResult<uint64_t> attachAndHashFileLocked( const std::string& relPath,
															   const std::filesystem::path& absPath,
															   Sha256::FileStatSnapshot& outStat,
															   Digest256& outDigest ) {
		if ( fileWatchIdByRel_.size() >= cfg_.kqueueMaxWatchedFiles ) {
			return dagErr<uint64_t>( DagStatus::ConfigError, relPath,
									 "kqueue_max_watched_files limit exceeded" );
		}

		for ( int attempt = 0; attempt < 3; ++attempt ) {
			const int fd = ::open( absPath.c_str(), kWatchOpenFlags | O_NOFOLLOW );
			if ( fd < 0 ) {
				return dagErr<uint64_t>( DagStatus::IoError, absPath.string(),
										 std::string( "open(O_EVTONLY) failed: " ) + std::strerror( errno ) );
			}

			struct stat watchSt{};
			const int fstatRc = ::fstat( fd, &watchSt );
			if ( fstatRc != 0 || !S_ISREG( watchSt.st_mode ) ) {
				const int savedErr = errno;
				::close( fd );
				return dagErr<uint64_t>( DagStatus::IoError, absPath.string(),
										 fstatRc != 0
											 ? ( std::string( "fstat failed: " ) + std::strerror( savedErr ) )
											 : "path is not a regular file" );
			}

			const uint64_t watchId = nextWatchId_++;
			struct kevent kev{};
			EV_SET( &kev, static_cast<uintptr_t>( fd ), EVFILT_VNODE, static_cast<uint16_t>( EV_ADD | EV_CLEAR ),
					kFileEventMask, 0, reinterpret_cast<void*>( static_cast<uintptr_t>( watchId ) ) );
			if ( ::kevent( kqFd_, &kev, 1, nullptr, 0, nullptr ) != 0 ) {
				const int savedErr = errno;
				::close( fd );
				return dagErr<uint64_t>( DagStatus::IoError, absPath.string(),
										 std::string( "kevent(EV_ADD) failed: " ) + std::strerror( savedErr ) );
			}

			Sha256::FileStatSnapshot hashedSnap{};
			auto digRes = Sha256::hashFileWithStat( absPath, &hashedSnap );
			if ( !digRes ) {
				::close( fd );
				return dagErr<uint64_t>( std::move( digRes ).error() );
			}

			const Sha256::FileStatSnapshot watchSnap = Sha256::snapshotFromStat( watchSt );
			if ( hashedSnap.dev != watchSnap.dev || hashedSnap.inode != watchSnap.inode ) {
				// Concurrent atomic save swapped the inode between open(O_EVTONLY) and hash; retry on new inode.
				::close( fd );
				continue;
			}

			WatchEntry entry{};
			entry.watchId = watchId;
			entry.fd = fd;
			entry.isDir = false;
			entry.relPath = relPath;
			entry.lastStat = hashedSnap;
			entry.contentDigest = digRes.value();
			entry.lastEventNs = 0u;

			watchesById_.emplace( watchId, std::move( entry ) );
			fileWatchIdByRel_[relPath] = watchId;
			outStat = hashedSnap;
			outDigest = digRes.value();
			return dagOk<uint64_t>( watchId );
		}

		return dagErr<uint64_t>( DagStatus::IoError, absPath.string(),
								 "file inode changed repeatedly while attaching kqueue watch" );
	}

	[[nodiscard]] std::vector<std::string> collectWatchedFilesInSubtree( const std::string& dirRel ) const {
		std::vector<std::string> files;
		const std::string prefix = dirRel.empty() ? std::string{} : ( dirRel + "/" );
		for ( const auto& kv : fileWatchIdByRel_ ) {
			if ( prefix.empty() || kv.first.starts_with( prefix ) )
				files.push_back( kv.first );
		}
		std::sort( files.begin(), files.end() );
		return files;
	}

	void removeWatchById( uint64_t watchId ) noexcept {
		auto it = watchesById_.find( watchId );
		if ( it == watchesById_.end() )
			return;
		const bool isDir = it->second.isDir;
		const std::string rel = it->second.relPath;
		if ( it->second.fd >= 0 ) {
			::close( it->second.fd );
		}
		watchesById_.erase( it );
		if ( isDir ) {
			auto mapIt = dirWatchIdByRel_.find( rel );
			if ( mapIt != dirWatchIdByRel_.end() && mapIt->second == watchId )
				dirWatchIdByRel_.erase( mapIt );
		} else {
			auto mapIt = fileWatchIdByRel_.find( rel );
			if ( mapIt != fileWatchIdByRel_.end() && mapIt->second == watchId )
				fileWatchIdByRel_.erase( mapIt );
		}
	}

	void removeFileWatchByRel( const std::string& relPath ) noexcept {
		if ( auto it = fileWatchIdByRel_.find( relPath ); it != fileWatchIdByRel_.end() ) {
			const uint64_t wid = it->second;
			removeWatchById( wid );
		}
	}

	void removeDirSubtreeWatches( const std::string& dirRel ) {
		std::vector<uint64_t> toRemove;
		const std::string prefix = dirRel.empty() ? std::string{} : ( dirRel + "/" );
		for ( const auto& [wid, entry] : watchesById_ ) {
			if ( entry.relPath == dirRel || ( !prefix.empty() && entry.relPath.starts_with( prefix ) ) ) {
				toRemove.push_back( wid );
			}
		}
		for ( const uint64_t wid : toRemove )
			removeWatchById( wid );

		for ( auto it = merkleDirs_.begin(); it != merkleDirs_.end(); ) {
			if ( it->first == dirRel || ( !prefix.empty() && it->first.starts_with( prefix ) ) )
				it = merkleDirs_.erase( it );
			else
				++it;
		}
	}

	[[nodiscard]] DagResult<engine::fx::Unit>
	attachDirSubtree( const std::string& startDirRel, std::vector<DaemonDirtyEvent>* createdEvents,
					  std::set<std::string>& dirtyDirs, uint64_t& filesRehashed, uint64_t nowNs ) {
		std::queue<std::string> dirQueue;
		dirQueue.push( startDirRel );

		while ( !dirQueue.empty() ) {
			const std::string dirRel = std::move( dirQueue.front() );
			dirQueue.pop();

			const std::filesystem::path absDir = dirRel.empty() ? workspaceRoot_ : ( workspaceRoot_ / dirRel );
			struct stat dirSt{};
			if ( ::lstat( absDir.c_str(), &dirSt ) != 0 || !S_ISDIR( dirSt.st_mode ) )
				continue;

			if ( !dirWatchIdByRel_.contains( dirRel ) ) {
				auto attached =
					attachWatchLocked( dirRel, absDir, true, Sha256::snapshotFromStat( dirSt ), Digest256{} );
				if ( !attached )
					return dagErr<engine::fx::Unit>( std::move( attached ).error() );
			}
			merkleDirs_.try_emplace( dirRel );
			dirtyDirs.insert( dirRel );

			DIR* dp = ::opendir( absDir.c_str() );
			if ( dp == nullptr )
				continue;
			struct DirGuard {
				DIR* d;
				~DirGuard() noexcept {
					if ( d != nullptr )
						::closedir( d );
				}
			} dirGuard{ dp };

			while ( struct dirent* ent = ::readdir( dp ) ) {
				const std::string_view name( ent->d_name );
				if ( shouldIgnoreName( name ) )
					continue;
				const std::string childRel = frontier_detail::joinRelPath( dirRel, name );
				const std::filesystem::path childAbs = absDir / std::string( name );
				struct stat st{};
				if ( ::lstat( childAbs.c_str(), &st ) != 0 )
					continue;
				if ( S_ISDIR( st.st_mode ) ) {
					dirQueue.push( childRel );
				} else if ( S_ISREG( st.st_mode ) ) {
					Sha256::FileStatSnapshot snap{};
					Digest256 fileDigest{};
					auto attached = attachAndHashFileLocked( childRel, childAbs, snap, fileDigest );
					if ( !attached )
						return dagErr<engine::fx::Unit>( std::move( attached ).error() );
					++filesRehashed;
					merkleDirs_[dirRel].childFileDigests[std::string( name )] = fileDigest;
					if ( createdEvents != nullptr ) {
						createdEvents->push_back(
							DaemonDirtyEvent{ childRel, DaemonDirtyFlags::Created, nowNs, fileDigest } );
					}
				}
			}
		}
		return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	void propagateMerkleUpdates( const std::set<std::string>& initialDirtyDirs,
								 std::vector<std::string>& updatedPathsOut, uint64_t& dirsRehashedOut ) {
		if ( initialDirtyDirs.empty() )
			return;
		std::set<std::string> allDirty = initialDirtyDirs;
		for ( const std::string& d : initialDirtyDirs ) {
			std::string cur = d;
			while ( !cur.empty() ) {
				auto [parent, leaf] = frontier_detail::splitParentAndLeaf( cur );
				(void)leaf;
				allDirty.insert( parent );
				cur = std::move( parent );
			}
		}

		// Sort deepest paths first so every child digest is ready before its parent hashes.
		std::vector<std::string> ordered( allDirty.begin(), allDirty.end() );
		std::sort( ordered.begin(), ordered.end(), []( const std::string& a, const std::string& b ) {
			const size_t da = static_cast<size_t>( std::count( a.begin(), a.end(), '/' ) ) + ( a.empty() ? 0u : 1u );
			const size_t db = static_cast<size_t>( std::count( b.begin(), b.end(), '/' ) ) + ( b.empty() ? 0u : 1u );
			if ( da != db )
				return da > db;
			return a > b;
		} );

		for ( const std::string& dirRel : ordered ) {
			auto it = merkleDirs_.find( dirRel );
			if ( it == merkleDirs_.end() )
				continue;
			it->second.merkleDigest = computeDirMerkleDigest( it->second );
			++dirsRehashedOut;
			updatedPathsOut.push_back( dirRel.empty() ? "<root>" : dirRel );
			if ( !dirRel.empty() ) {
				auto [parent, leaf] = frontier_detail::splitParentAndLeaf( dirRel );
				if ( auto pit = merkleDirs_.find( parent ); pit != merkleDirs_.end() ) {
					pit->second.childDirDigests[leaf] = it->second.merkleDigest;
				}
			}
		}
	}

	[[nodiscard]] DagResult<std::vector<DaemonDirtyEvent>>
	pollDirtyEventsInternal( uint32_t timeoutMs, std::vector<std::string>& updatedMerklePaths,
							 uint64_t& filesRehashed, uint64_t& dirsRehashed ) {
		if ( !enabled_ || kqFd_ < 0 )
			return dagOk<std::vector<DaemonDirtyEvent>>( std::vector<DaemonDirtyEvent>{} );

		struct timespec ts{};
		ts.tv_sec = static_cast<time_t>( timeoutMs / 1000u );
		ts.tv_nsec = static_cast<long>( ( timeoutMs % 1000u ) * 1000000u );

		int n = 0;
		do {
			n = ::kevent( kqFd_, nullptr, 0, eventScratch_.data(), static_cast<int>( eventScratch_.size() ), &ts );
		} while ( n < 0 && errno == EINTR );

		if ( n < 0 ) {
			return dagErr<std::vector<DaemonDirtyEvent>>(
				DagStatus::IoError, workspaceRoot_.string(),
				std::string( "kevent(poll) failed: " ) + std::strerror( errno ) );
		}
		if ( n == 0 )
			return dagOk<std::vector<DaemonDirtyEvent>>( std::vector<DaemonDirtyEvent>{} );

		const uint64_t nowNs = detail::monotonicNowNs();
		const uint64_t debounceNs = static_cast<uint64_t>( cfg_.kqueueDebounceMs ) * 1000000ull;

		std::vector<std::pair<uint64_t, uint32_t>> fileEvents;
		std::vector<std::pair<uint64_t, uint32_t>> dirEvents;
		fileEvents.reserve( static_cast<size_t>( n ) );
		dirEvents.reserve( static_cast<size_t>( n ) );

		for ( int i = 0; i < n; ++i ) {
			const uint64_t watchId =
				static_cast<uint64_t>( reinterpret_cast<uintptr_t>( eventScratch_[static_cast<size_t>( i )].udata ) );
			const uint32_t fflags = eventScratch_[static_cast<size_t>( i )].fflags;
			auto wit = watchesById_.find( watchId );
			if ( wit == watchesById_.end() )
				continue;
			if ( wit->second.isDir )
				dirEvents.emplace_back( watchId, fflags );
			else
				fileEvents.emplace_back( watchId, fflags );
		}

		std::vector<DaemonDirtyEvent> outEvents;
		std::unordered_map<std::string, size_t> eventIdxByPath;
		std::unordered_map<std::string, std::unordered_set<std::string>> processedFilesByDir;
		std::set<std::string> dirtyDirs;

		auto emitOrCoalesce = [&]( const std::string& relPath, DaemonDirtyFlags flags,
								   const Digest256& digest ) {
			if ( auto it = eventIdxByPath.find( relPath ); it != eventIdxByPath.end() ) {
				outEvents[it->second].flags |= flags;
				outEvents[it->second].timestampNs = nowNs;
				outEvents[it->second].newDigest = digest;
				return;
			}
			eventIdxByPath.emplace( relPath, outEvents.size() );
			outEvents.push_back( DaemonDirtyEvent{ relPath, flags, nowNs, digest } );
		};

		// Pass 1: Process file-level EVFILT_VNODE events (O(1) rehash per mutated file only!).
		for ( const auto& [watchId, fflags] : fileEvents ) {
			auto wit = watchesById_.find( watchId );
			if ( wit == watchesById_.end() )
				continue;
			const std::string relPath = wit->second.relPath;
			const auto [parentDir, leafName] = frontier_detail::splitParentAndLeaf( relPath );
			const std::filesystem::path absPath = workspaceRoot_ / relPath;

			if ( !processedFilesByDir[parentDir].insert( relPath ).second ) {
				DaemonDirtyFlags extra = DaemonDirtyFlags::None;
				if ( ( fflags & ( NOTE_WRITE | NOTE_EXTEND | NOTE_ATTRIB ) ) != 0u )
					extra |= DaemonDirtyFlags::Modified;
				if ( ( fflags & NOTE_RENAME ) != 0u )
					extra |= DaemonDirtyFlags::Renamed;
				if ( ( fflags & NOTE_DELETE ) != 0u )
					extra |= DaemonDirtyFlags::Deleted;
				if ( auto it = eventIdxByPath.find( relPath ); it != eventIdxByPath.end() )
					outEvents[it->second].flags |= extra;
				continue;
			}

			const bool removedOrReplaced = ( fflags & ( NOTE_DELETE | NOTE_RENAME | NOTE_REVOKE ) ) != 0u;
			if ( removedOrReplaced ) {
				removeWatchById( watchId );
				struct stat st{};
				if ( ::lstat( absPath.c_str(), &st ) == 0 && S_ISREG( st.st_mode ) ) {
					// Atomic rename replacement (e.g. tmp + rename): open+EV_ADD watch before hashing new inode.
					Sha256::FileStatSnapshot snap{};
					Digest256 newDigest{};
					auto attached = attachAndHashFileLocked( relPath, absPath, snap, newDigest );
					if ( !attached )
						return dagErr<std::vector<DaemonDirtyEvent>>( std::move( attached ).error() );
					++filesRehashed;
					merkleDirs_[parentDir].childFileDigests[leafName] = newDigest;
					dirtyDirs.insert( parentDir );
					updatedMerklePaths.push_back( relPath );
					emitOrCoalesce( relPath, DaemonDirtyFlags::Modified | DaemonDirtyFlags::Renamed,
									newDigest );
				} else {
					if ( auto dit = merkleDirs_.find( parentDir ); dit != merkleDirs_.end() ) {
						dit->second.childFileDigests.erase( leafName );
					}
					dirtyDirs.insert( parentDir );
					updatedMerklePaths.push_back( relPath );
					const DaemonDirtyFlags df =
						( ( fflags & NOTE_RENAME ) != 0u ) ? ( DaemonDirtyFlags::Deleted | DaemonDirtyFlags::Renamed )
														   : DaemonDirtyFlags::Deleted;
					emitOrCoalesce( relPath, df, Digest256{} );
				}
				continue;
			}

			// In-place modification: re-hash ONLY this single file!
			Sha256::FileStatSnapshot snap{};
			auto digRes = Sha256::hashFileWithStat( absPath, &snap );
			if ( !digRes )
				continue;
			++filesRehashed;

			const bool contentChanged = ( digRes.value() != wit->second.contentDigest );
			const bool hasWriteOrExtend = ( fflags & ( NOTE_WRITE | NOTE_EXTEND ) ) != 0u;
			const bool suppressNoopAttrib =
				!contentChanged && !hasWriteOrExtend && debounceNs > 0u && wit->second.lastEventNs > 0u &&
				( nowNs >= wit->second.lastEventNs ) && ( ( nowNs - wit->second.lastEventNs ) < debounceNs );

			wit->second.lastStat = snap;
			wit->second.contentDigest = digRes.value();
			wit->second.lastEventNs = nowNs;

			if ( !suppressNoopAttrib ) {
				merkleDirs_[parentDir].childFileDigests[leafName] = digRes.value();
				dirtyDirs.insert( parentDir );
				updatedMerklePaths.push_back( relPath );
				emitOrCoalesce( relPath, DaemonDirtyFlags::Modified, digRes.value() );
			}
		}

		// Pass 2: Process directory-level EVFILT_VNODE events (ONLY direct children of mutated dir).
		std::unordered_set<std::string> processedDirs;
		for ( const auto& [watchId, fflags] : dirEvents ) {
			auto wit = watchesById_.find( watchId );
			if ( wit == watchesById_.end() )
				continue;
			const std::string dirRel = wit->second.relPath;
			if ( !processedDirs.insert( dirRel ).second )
				continue;

			const std::filesystem::path absDir = dirRel.empty() ? workspaceRoot_ : ( workspaceRoot_ / dirRel );
			struct stat dirSt{};
			const bool dirEventRemovedOrRenamed =
				( fflags & ( NOTE_DELETE | NOTE_RENAME | NOTE_REVOKE ) ) != 0u;
			const bool dirStillPresent = ( ::lstat( absDir.c_str(), &dirSt ) == 0 && S_ISDIR( dirSt.st_mode ) );
			const bool dirReplacedInode =
				dirStillPresent && dirEventRemovedOrRenamed &&
				( static_cast<uint64_t>( dirSt.st_ino ) != wit->second.lastStat.inode ||
				  static_cast<uint64_t>( dirSt.st_dev ) != wit->second.lastStat.dev );
			if ( dirEventRemovedOrRenamed && ( !dirStillPresent || dirReplacedInode ) ) {
				const std::vector<std::string> vanishedFiles = collectWatchedFilesInSubtree( dirRel );
				for ( const std::string& childFileRel : vanishedFiles ) {
					updatedMerklePaths.push_back( childFileRel );
					emitOrCoalesce( childFileRel, DaemonDirtyFlags::Deleted | DaemonDirtyFlags::Renamed,
									Digest256{} );
				}
				const auto [parentDir, leafName] = frontier_detail::splitParentAndLeaf( dirRel );
				removeDirSubtreeWatches( dirRel );
				if ( !dirRel.empty() ) {
					if ( auto pit = merkleDirs_.find( parentDir ); pit != merkleDirs_.end() )
						pit->second.childDirDigests.erase( leafName );
					dirtyDirs.insert( parentDir );
				}
				const DaemonDirtyFlags dirFlags =
					( ( fflags & NOTE_RENAME ) != 0u )
						? ( DaemonDirtyFlags::Deleted | DaemonDirtyFlags::Renamed )
						: DaemonDirtyFlags::Deleted;
				updatedMerklePaths.push_back( dirRel );
				emitOrCoalesce( dirRel, dirFlags, Digest256{} );
				if ( dirReplacedInode ) {
					std::vector<DaemonDirtyEvent> subCreated;
					auto subRes = attachDirSubtree( dirRel, &subCreated, dirtyDirs, filesRehashed, nowNs );
					if ( !subRes )
						return dagErr<std::vector<DaemonDirtyEvent>>( std::move( subRes ).error() );
					for ( const auto& ev : subCreated ) {
						updatedMerklePaths.push_back( ev.path );
						emitOrCoalesce( ev.path, ev.flags, ev.newDigest );
					}
					if ( !dirRel.empty() )
						dirtyDirs.insert( parentDir );
				}
				continue;
			}

			DIR* dp = ::opendir( absDir.c_str() );
			if ( dp == nullptr )
				continue;
			struct DirGuard {
				DIR* d;
				~DirGuard() noexcept {
					if ( d != nullptr )
						::closedir( d );
				}
			} dirGuard{ dp };

			auto& node = merkleDirs_[dirRel];
			std::unordered_set<std::string> seenNames;
			bool structuralChange = false;

			while ( struct dirent* ent = ::readdir( dp ) ) {
				const std::string_view name( ent->d_name );
				if ( shouldIgnoreName( name ) )
					continue;
				const std::string nameStr( name );
				seenNames.insert( nameStr );

				const bool knownFile = node.childFileDigests.contains( nameStr );
				const bool knownDir = node.childDirDigests.contains( nameStr );
				if ( knownFile || knownDir )
					continue;

				const std::string childRel = frontier_detail::joinRelPath( dirRel, name );
				const std::filesystem::path childAbs = absDir / nameStr;
				struct stat st{};
				if ( ::lstat( childAbs.c_str(), &st ) != 0 )
					continue;
				if ( S_ISREG( st.st_mode ) ) {
					Sha256::FileStatSnapshot snap{};
					Digest256 fileDigest{};
					auto attached = attachAndHashFileLocked( childRel, childAbs, snap, fileDigest );
					if ( !attached )
						return dagErr<std::vector<DaemonDirtyEvent>>( std::move( attached ).error() );
					++filesRehashed;
					node.childFileDigests[nameStr] = fileDigest;
					dirtyDirs.insert( dirRel );
					updatedMerklePaths.push_back( childRel );
					emitOrCoalesce( childRel, DaemonDirtyFlags::Created, fileDigest );
					structuralChange = true;
				} else if ( S_ISDIR( st.st_mode ) ) {
					std::vector<DaemonDirtyEvent> subCreated;
					auto subRes = attachDirSubtree( childRel, &subCreated, dirtyDirs, filesRehashed, nowNs );
					if ( !subRes )
						return dagErr<std::vector<DaemonDirtyEvent>>( std::move( subRes ).error() );
					for ( const auto& ev : subCreated ) {
						updatedMerklePaths.push_back( ev.path );
						emitOrCoalesce( ev.path, ev.flags, ev.newDigest );
					}
					dirtyDirs.insert( dirRel );
					structuralChange = true;
				}
			}

			// Detect vanished direct files not already reported by file-level events.
			std::vector<std::string> removedFiles;
			for ( const auto& kv : node.childFileDigests ) {
				if ( !seenNames.contains( kv.first ) )
					removedFiles.push_back( kv.first );
			}
			for ( const std::string& fname : removedFiles ) {
				const std::string childRel = frontier_detail::joinRelPath( dirRel, fname );
				removeFileWatchByRel( childRel );
				node.childFileDigests.erase( fname );
				dirtyDirs.insert( dirRel );
				updatedMerklePaths.push_back( childRel );
				emitOrCoalesce( childRel, DaemonDirtyFlags::Deleted, Digest256{} );
				structuralChange = true;
			}

			// Detect vanished direct subdirectories.
			std::vector<std::string> removedDirs;
			for ( const auto& kv : node.childDirDigests ) {
				if ( !seenNames.contains( kv.first ) )
					removedDirs.push_back( kv.first );
			}
			for ( const std::string& dname : removedDirs ) {
				const std::string childRel = frontier_detail::joinRelPath( dirRel, dname );
				const std::vector<std::string> vanishedFiles = collectWatchedFilesInSubtree( childRel );
				for ( const std::string& childFileRel : vanishedFiles ) {
					updatedMerklePaths.push_back( childFileRel );
					emitOrCoalesce( childFileRel, DaemonDirtyFlags::Deleted | DaemonDirtyFlags::Renamed,
									Digest256{} );
				}
				removeDirSubtreeWatches( childRel );
				node.childDirDigests.erase( dname );
				dirtyDirs.insert( dirRel );
				updatedMerklePaths.push_back( childRel );
				emitOrCoalesce( childRel, DaemonDirtyFlags::Deleted | DaemonDirtyFlags::Renamed, Digest256{} );
				structuralChange = true;
			}

			// Fallback: if this directory fired NOTE_WRITE with zero file events in this directory and
			// zero name delta (e.g., atomic rename whose file event had not yet coalesced), stat direct children only.
			const auto procDirIt = processedFilesByDir.find( dirRel );
			const bool dirHadProcessedFiles =
				( procDirIt != processedFilesByDir.end() && !procDirIt->second.empty() );
			if ( !structuralChange && !dirHadProcessedFiles ) {
				for ( auto& [fname, prevDigest] : node.childFileDigests ) {
					const std::string childRel = frontier_detail::joinRelPath( dirRel, fname );
					const std::filesystem::path childAbs = absDir / fname;
					struct stat st{};
					if ( ::lstat( childAbs.c_str(), &st ) != 0 || !S_ISREG( st.st_mode ) )
						continue;
					const auto curSnap = Sha256::snapshotFromStat( st );
					auto fit = fileWatchIdByRel_.find( childRel );
					if ( fit != fileWatchIdByRel_.end() ) {
						auto ew = watchesById_.find( fit->second );
						if ( ew != watchesById_.end() && ew->second.lastStat == curSnap )
							continue;
						removeWatchById( fit->second );
					}
					Sha256::FileStatSnapshot verifiedSnap{};
					Digest256 verifiedDigest{};
					auto attached = attachAndHashFileLocked( childRel, childAbs, verifiedSnap, verifiedDigest );
					if ( !attached )
						return dagErr<std::vector<DaemonDirtyEvent>>( std::move( attached ).error() );
					++filesRehashed;
					prevDigest = verifiedDigest;
					dirtyDirs.insert( dirRel );
					updatedMerklePaths.push_back( childRel );
					emitOrCoalesce( childRel, DaemonDirtyFlags::Modified | DaemonDirtyFlags::Renamed,
									verifiedDigest );
				}
			}
		}

		// Pass 3: Recompute ONLY mutated directories and their ancestor Merkle hashes to root!
		propagateMerkleUpdates( dirtyDirs, updatedMerklePaths, dirsRehashed );
		return dagOk<std::vector<DaemonDirtyEvent>>( std::move( outEvents ) );
	}

public:
	ResidentKqueueMerkleDaemon() = default;
	ResidentKqueueMerkleDaemon( const ResidentKqueueMerkleDaemon& ) = delete;
	ResidentKqueueMerkleDaemon& operator=( const ResidentKqueueMerkleDaemon& ) = delete;
	ResidentKqueueMerkleDaemon( ResidentKqueueMerkleDaemon&& ) = delete;
	ResidentKqueueMerkleDaemon& operator=( ResidentKqueueMerkleDaemon&& ) = delete;

	~ResidentKqueueMerkleDaemon() noexcept { stop(); }

	void configure( const OrraDagFrontierConfig& cfg ) {
		if ( !cfg.enabled ) {
			stop();
			enabled_ = false;
			return;
		}
		cfg_ = cfg;
		enabled_ = true;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
	[[nodiscard]] bool isOpen() const noexcept { return kqFd_ >= 0; }
	[[nodiscard]] size_t watchedFileCount() const noexcept { return fileWatchIdByRel_.size(); }
	[[nodiscard]] size_t watchedDirCount() const noexcept { return dirWatchIdByRel_.size(); }

	void stop() noexcept {
		for ( const auto& [wid, entry] : watchesById_ ) {
			(void)wid;
			if ( entry.fd >= 0 )
				::close( entry.fd );
		}
		watchesById_.clear();
		fileWatchIdByRel_.clear();
		dirWatchIdByRel_.clear();
		merkleDirs_.clear();
		if ( kqFd_ >= 0 ) {
			::close( kqFd_ );
			kqFd_ = -1;
		}
	}

	[[nodiscard]] DagResult<engine::fx::Unit> watchWorkspace( const std::filesystem::path& rootDir ) {
		if ( !enabled_ )
			return dagOk<engine::fx::Unit>( engine::fx::Unit{} );

		stop();
		std::error_code ec;
		if ( !std::filesystem::is_directory( rootDir, ec ) ) {
			return dagErr<engine::fx::Unit>( DagStatus::InvalidArgument, rootDir.string(),
											 "watch workspace root is not an existing directory" );
		}
		workspaceRoot_ = std::filesystem::weakly_canonical( rootDir, ec );
		if ( ec )
			workspaceRoot_ = rootDir;

		const uint64_t desiredFds = static_cast<uint64_t>( cfg_.kqueueMaxWatchedDirs ) +
									static_cast<uint64_t>( cfg_.kqueueMaxWatchedFiles ) + 256ull;
		frontier_detail::ensureProcessFdLimit( desiredFds );

		kqFd_ = ::kqueue();
		if ( kqFd_ < 0 ) {
			return dagErr<engine::fx::Unit>( DagStatus::IoError, workspaceRoot_.string(),
											 std::string( "kqueue() failed: " ) + std::strerror( errno ) );
		}
		(void)::fcntl( kqFd_, F_SETFD, FD_CLOEXEC );

		eventScratch_.resize( std::max<uint32_t>( 1u, cfg_.kqueueEventBatchCapacity ) );
		std::set<std::string> dirtyDirs;
		uint64_t filesRehashed = 0u;
		auto walkRes = attachDirSubtree( "", nullptr, dirtyDirs, filesRehashed, detail::monotonicNowNs() );
		if ( !walkRes ) {
			stop();
			return walkRes;
		}
		std::vector<std::string> initPaths;
		uint64_t initDirs = 0u;
		propagateMerkleUpdates( dirtyDirs, initPaths, initDirs );
		return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	void clearDependencyGraph() {
		reverseHeaderToHeaders_.clear();
		reverseFileToNodes_.clear();
		reverseNodeToNodes_.clear();
	}

	// Normalize absolute depfile / include paths relative to workspaceRoot_ so they match kqueue events.
	[[nodiscard]] std::string normalizeWorkspaceDepPath( std::string_view raw ) const {
		if ( raw.empty() )
			return {};
		const std::filesystem::path p( raw );
		if ( p.is_absolute() && !workspaceRoot_.empty() ) {
			std::error_code ec;
			std::filesystem::path canon = std::filesystem::weakly_canonical( p, ec );
			if ( ec )
				canon = p.lexically_normal();
			const std::filesystem::path rel = canon.lexically_relative( workspaceRoot_ );
			if ( !rel.empty() ) {
				const std::string relStr = rel.generic_string();
				if ( relStr != "." && relStr != ".." && !relStr.starts_with( "../" ) ) {
					return frontier_detail::normalizeRelPath( relStr );
				}
			}
		}
		return frontier_detail::normalizeRelPath( raw );
	}

	void registerHeaderInclude( std::string_view includerRelPath, std::string_view includedRelPath ) {
		const std::string incBy = normalizeWorkspaceDepPath( includerRelPath );
		const std::string incTarget = normalizeWorkspaceDepPath( includedRelPath );
		if ( incBy.empty() || incTarget.empty() || incBy == incTarget )
			return;
		auto& vec = reverseHeaderToHeaders_[incTarget];
		if ( std::find( vec.begin(), vec.end(), incBy ) == vec.end() )
			vec.push_back( incBy );
	}

	void registerIncludeDependencies( std::string_view nodeId, std::span<const std::string> includeRelPaths ) {
		if ( nodeId.empty() )
			return;
		const std::string nodeStr( nodeId );
		for ( const std::string& raw : includeRelPaths ) {
			const std::string norm = normalizeWorkspaceDepPath( raw );
			if ( norm.empty() )
				continue;
			auto& vec = reverseFileToNodes_[norm];
			if ( std::find( vec.begin(), vec.end(), nodeStr ) == vec.end() )
				vec.push_back( nodeStr );
		}
	}

	void registerIncludeDependenciesFromDepfile( std::string_view nodeId, const DepfileData& depfile ) {
		registerIncludeDependencies( nodeId, depfile.dependencies );
	}

	void registerNodeDependency( std::string_view consumerNodeId, std::string_view providerNodeId ) {
		if ( consumerNodeId.empty() || providerNodeId.empty() || consumerNodeId == providerNodeId )
			return;
		auto& vec = reverseNodeToNodes_[std::string( providerNodeId )];
		const std::string consumerStr( consumerNodeId );
		if ( std::find( vec.begin(), vec.end(), consumerStr ) == vec.end() )
			vec.push_back( consumerStr );
	}

	[[nodiscard]] Digest256 rootMerkleDigest() const noexcept {
		auto it = merkleDirs_.find( "" );
		return ( it != merkleDirs_.end() ) ? it->second.merkleDigest : Digest256{};
	}

	[[nodiscard]] std::optional<Digest256> fileDigest( std::string_view relPath ) const {
		const std::string norm = normalizeWorkspaceDepPath( relPath );
		auto fit = fileWatchIdByRel_.find( norm );
		if ( fit == fileWatchIdByRel_.end() )
			return std::nullopt;
		auto wit = watchesById_.find( fit->second );
		if ( wit == watchesById_.end() )
			return std::nullopt;
		return wit->second.contentDigest;
	}

	[[nodiscard]] DagResult<std::vector<DaemonDirtyEvent>>
	pollDirtyEvents( std::optional<uint32_t> timeoutMsOverride = std::nullopt ) {
		if ( !enabled_ || kqFd_ < 0 )
			return dagOk<std::vector<DaemonDirtyEvent>>( std::vector<DaemonDirtyEvent>{} );
		std::vector<std::string> updatedPaths;
		uint64_t filesRehashed = 0u;
		uint64_t dirsRehashed = 0u;
		const uint32_t effectiveTimeout =
			timeoutMsOverride.has_value() ? *timeoutMsOverride : cfg_.kqueueDefaultPollTimeoutMs;
		return pollDirtyEventsInternal( effectiveTimeout, updatedPaths, filesRehashed, dirsRehashed );
	}

	[[nodiscard]] DagResult<DaemonAffectedScanResult>
	pollAndComputeAffectedNodes( std::optional<uint32_t> timeoutMsOverride = std::nullopt ) {
		if ( !enabled_ || kqFd_ < 0 )
			return dagOk<DaemonAffectedScanResult>( DaemonAffectedScanResult{} );

		const uint64_t t0 = detail::monotonicNowNs();
		DaemonAffectedScanResult result{};
		const uint32_t effectiveTimeout =
			timeoutMsOverride.has_value() ? *timeoutMsOverride : cfg_.kqueueDefaultPollTimeoutMs;

		auto dirtyRes = pollDirtyEventsInternal( effectiveTimeout, result.updatedMerklePaths,
												 result.filesRehashed, result.dirsRehashed );
		if ( !dirtyRes )
			return dagErr<DaemonAffectedScanResult>( std::move( dirtyRes ).error() );
		result.dirtyEvents = std::move( dirtyRes ).value();

		// Transitive BFS over reverse header-include graph and reverse DAG node graph.
		std::unordered_set<std::string> visitedFiles;
		std::queue<std::string> fileQueue;
		auto seedFilePath = [&]( const std::string& path ) {
			if ( visitedFiles.insert( path ).second )
				fileQueue.push( path );
		};
		for ( const auto& ev : result.dirtyEvents ) {
			seedFilePath( ev.path );
			// If an event path matches a directory prefix in the dependency maps (e.g., directory rename/delete),
			// seed BFS with every tracked child header/file underneath that directory.
			if ( !ev.path.empty() &&
				 ( !fileWatchIdByRel_.contains( ev.path ) ||
				   hasDirtyFlag( ev.flags, DaemonDirtyFlags::Deleted ) ||
				   hasDirtyFlag( ev.flags, DaemonDirtyFlags::Renamed ) ) ) {
				const std::string dirPrefix = ev.path + "/";
				for ( const auto& kv : reverseFileToNodes_ ) {
					if ( kv.first.starts_with( dirPrefix ) )
						seedFilePath( kv.first );
				}
				for ( const auto& kv : reverseHeaderToHeaders_ ) {
					if ( kv.first.starts_with( dirPrefix ) )
						seedFilePath( kv.first );
				}
			}
		}

		std::unordered_set<std::string> visitedNodes;
		std::queue<std::string> nodeQueue;
		while ( !fileQueue.empty() ) {
			const std::string curFile = std::move( fileQueue.front() );
			fileQueue.pop();

			if ( auto nit = reverseFileToNodes_.find( curFile ); nit != reverseFileToNodes_.end() ) {
				for ( const std::string& nodeId : nit->second ) {
					if ( visitedNodes.insert( nodeId ).second )
						nodeQueue.push( nodeId );
				}
			}
			if ( auto hit = reverseHeaderToHeaders_.find( curFile ); hit != reverseHeaderToHeaders_.end() ) {
				for ( const std::string& parentHeader : hit->second ) {
					if ( visitedFiles.insert( parentHeader ).second )
						fileQueue.push( parentHeader );
				}
			}
		}

		while ( !nodeQueue.empty() ) {
			const std::string curNode = std::move( nodeQueue.front() );
			nodeQueue.pop();
			result.affectedNodes.push_back( curNode );
			if ( auto dit = reverseNodeToNodes_.find( curNode ); dit != reverseNodeToNodes_.end() ) {
				for ( const std::string& downstream : dit->second ) {
					if ( visitedNodes.insert( downstream ).second )
						nodeQueue.push( downstream );
				}
			}
		}

		std::sort( result.affectedNodes.begin(), result.affectedNodes.end() );
		result.rootMerkleDigest = rootMerkleDigest();
		const uint64_t t1 = detail::monotonicNowNs();
		result.scanElapsedMs = static_cast<double>( t1 - t0 ) * 1e-6;
		return dagOk<DaemonAffectedScanResult>( std::move( result ) );
	}

	// Independent full-tree Merkle computation oracle for verification parity tests.
	[[nodiscard]] static DagResult<Digest256> computeFullTreeMerkleOracle( const std::filesystem::path& rootDir ) {
		std::unordered_map<std::string, MerkleDirNode> dirs;
		std::set<std::string> allDirs;
		std::queue<std::string> q;
		q.push( "" );

		while ( !q.empty() ) {
			const std::string dirRel = std::move( q.front() );
			q.pop();
			allDirs.insert( dirRel );
			dirs.try_emplace( dirRel );

			const std::filesystem::path absDir = dirRel.empty() ? rootDir : ( rootDir / dirRel );
			DIR* dp = ::opendir( absDir.c_str() );
			if ( dp == nullptr ) {
				return dagErr<Digest256>( DagStatus::IoError, absDir.string(),
										  std::string( "opendir failed: " ) + std::strerror( errno ) );
			}
			struct DirGuard {
				DIR* d;
				~DirGuard() noexcept {
					if ( d != nullptr )
						::closedir( d );
				}
			} dirGuard{ dp };

			while ( struct dirent* ent = ::readdir( dp ) ) {
				const std::string_view name( ent->d_name );
				if ( shouldIgnoreName( name ) )
					continue;
				const std::string childRel = frontier_detail::joinRelPath( dirRel, name );
				const std::filesystem::path childAbs = absDir / std::string( name );
				struct stat st{};
				if ( ::lstat( childAbs.c_str(), &st ) != 0 )
					continue;
				if ( S_ISDIR( st.st_mode ) ) {
					q.push( childRel );
				} else if ( S_ISREG( st.st_mode ) ) {
					auto dig = Sha256::hashFile( childAbs );
					if ( !dig )
						return dagErr<Digest256>( std::move( dig ).error() );
					dirs[dirRel].childFileDigests[std::string( name )] = dig.value();
				}
			}
		}

		std::vector<std::string> ordered( allDirs.begin(), allDirs.end() );
		std::sort( ordered.begin(), ordered.end(), []( const std::string& a, const std::string& b ) {
			const size_t da = static_cast<size_t>( std::count( a.begin(), a.end(), '/' ) ) + ( a.empty() ? 0u : 1u );
			const size_t db = static_cast<size_t>( std::count( b.begin(), b.end(), '/' ) ) + ( b.empty() ? 0u : 1u );
			if ( da != db )
				return da > db;
			return a > b;
		} );
		for ( const std::string& dirRel : ordered ) {
			auto& node = dirs[dirRel];
			node.merkleDigest = computeDirMerkleDigest( node );
			if ( !dirRel.empty() ) {
				auto [parent, leaf] = frontier_detail::splitParentAndLeaf( dirRel );
				dirs[parent].childDirDigests[leaf] = node.merkleDigest;
			}
		}
		return dagOk<Digest256>( dirs[""].merkleDigest );
	}
};

// ============================================================================
// 2. C++20 Explicit Clang Modules (.pcm) & ThinLTO DAG Planner
// ============================================================================

class ClangModuleAndThinLtoPlanner {
	OrraDagFrontierConfig cfg_{};
	bool enabled_ = true;

	[[nodiscard]] static DagResult<uint64_t> pruneCacheDirByMtime( const std::filesystem::path& cacheDir,
																   uint64_t maxBytes ) {
		std::error_code ec;
		if ( cacheDir.empty() || !std::filesystem::is_directory( cacheDir, ec ) )
			return dagOk<uint64_t>( 0u );

		struct Entry {
			std::filesystem::path path{};
			uint64_t sizeBytes = 0u;
			int64_t mtimeNs = 0;
		};
		std::vector<Entry> entries;
		uint64_t totalBytes = 0u;
		for ( std::filesystem::recursive_directory_iterator it( cacheDir, ec );
			  !ec && it != std::filesystem::recursive_directory_iterator(); it.increment( ec ) ) {
			if ( !it->is_regular_file( ec ) || ec )
				continue;
			struct stat st{};
			if ( ::lstat( it->path().c_str(), &st ) != 0 || !S_ISREG( st.st_mode ) )
				continue;
			const uint64_t sz = st.st_size > 0 ? static_cast<uint64_t>( st.st_size ) : 0u;
			const int64_t mt =
				static_cast<int64_t>( st.st_mtimespec.tv_sec ) * 1000000000ll + st.st_mtimespec.tv_nsec;
			entries.push_back( Entry{ it->path(), sz, mt } );
			totalBytes += sz;
		}
		if ( totalBytes <= maxBytes )
			return dagOk<uint64_t>( 0u );

		std::sort( entries.begin(), entries.end(),
				   []( const Entry& a, const Entry& b ) { return a.mtimeNs < b.mtimeNs; } );
		uint64_t freed = 0u;
		for ( const Entry& e : entries ) {
			if ( totalBytes <= maxBytes )
				break;
			std::error_code remEc;
			if ( std::filesystem::remove( e.path, remEc ) && !remEc ) {
				totalBytes -= e.sizeBytes;
				freed += e.sizeBytes;
			}
		}
		return dagOk<uint64_t>( freed );
	}

public:
	ClangModuleAndThinLtoPlanner() = default;

	void configure( const OrraDagFrontierConfig& cfg ) {
		if ( !cfg.enabled ) {
			enabled_ = false;
			return;
		}
		cfg_ = cfg;
		enabled_ = true;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }

	[[nodiscard]] Digest256 computeInterfaceDigestFromText( std::string_view sourceText ) const {
		Sha256 h;
		if ( cfg_.enableEarlyCutoffInterfaceHash ) {
			h.updateString( "ORRA_PCM_IFACE_NORM_V1" );
			const std::string canonical = frontier_detail::stripCommentsAndNormalizeCppInterface( sourceText );
			h.updateString( canonical );
		} else {
			h.updateString( "ORRA_PCM_IFACE_RAW_V1" );
			h.updateString( sourceText );
		}
		return h.finish();
	}

	[[nodiscard]] DagResult<Digest256>
	computeInterfaceDigestFromFile( const std::filesystem::path& headerPath ) const {
		auto bytes = detail::readFileBytes( headerPath );
		if ( !bytes )
			return dagErr<Digest256>( std::move( bytes ).error() );
		const std::string_view text( reinterpret_cast<const char*>( bytes.value().data() ),
									 bytes.value().size() );
		return dagOk<Digest256>( computeInterfaceDigestFromText( text ) );
	}

	[[nodiscard]] DagResult<PlannedPcmBuildNode>
	planPcmModule( const PcmModuleSpec& spec,
				   const std::unordered_map<std::string, PlannedPcmBuildNode>& resolvedDeps = {},
				   uint32_t currentDepth = 0u ) const {
		if ( !enabled_ || !cfg_.enableExplicitPcmModules )
			return dagOk<PlannedPcmBuildNode>( PlannedPcmBuildNode{} );

		if ( spec.moduleName.empty() || spec.headerUnitPath.empty() || spec.outputPcmPath.empty() ) {
			return dagErr<PlannedPcmBuildNode>( DagStatus::InvalidArgument, "ClangModuleAndThinLtoPlanner",
												"PcmModuleSpec requires non-empty moduleName, headerUnitPath, and outputPcmPath" );
		}
		if ( currentDepth > cfg_.maxPcmTransitiveDepth ) {
			return dagErr<PlannedPcmBuildNode>( DagStatus::ConfigError, spec.moduleName,
												"PCM transitive module depth exceeds max_pcm_transitive_depth" );
		}

		auto ifaceRes = computeInterfaceDigestFromFile( spec.headerUnitPath );
		if ( !ifaceRes )
			return dagErr<PlannedPcmBuildNode>( std::move( ifaceRes ).error() );

		std::vector<std::string> sortedDeps = spec.depModuleNames;
		std::sort( sortedDeps.begin(), sortedDeps.end() );
		sortedDeps.erase( std::unique( sortedDeps.begin(), sortedDeps.end() ), sortedDeps.end() );

		for ( const std::string& depName : sortedDeps ) {
			if ( !resolvedDeps.contains( depName ) ) {
				return dagErr<PlannedPcmBuildNode>( DagStatus::NodeNotFound, spec.moduleName,
													"unresolved dependency PCM module: " + depName );
			}
		}

		const bool useThinLto = cfg_.enableThinLto && spec.enableThinLtoBitcode;
		const std::string toolFp = spec.compilerFingerprint.empty()
									   ? ( cfg_.compilerPath + "|std=" + cfg_.cxxStd + "|opt=" + cfg_.optFlag +
										   "|thinlto=" + ( useThinLto ? "1" : "0" ) )
									   : spec.compilerFingerprint;

		// Deterministic content-addressed action key (depends on normalized interface digest,
		// producer compilation flags, and every dependency's interfaceDigest + effective actionKey).
		Sha256 keyHash;
		keyHash.updateString( "ORRA_PCM_ACTION_V2" );
		keyHash.updateString( spec.moduleName );
		keyHash.updateString( toolFp );
		keyHash.updateBool( useThinLto );
		keyHash.updateBool( cfg_.enableEarlyCutoffInterfaceHash );
		keyHash.updateDigest( ifaceRes.value() );
		keyHash.updateDigest( spec.transitiveIncludeDigest );

		// Preserve original CLI flag order: include search paths (-I/-isystem) and -D/-U toggles are order-sensitive.
		keyHash.updateU64( static_cast<uint64_t>( spec.flags.size() ) );
		for ( const std::string& f : spec.flags )
			keyHash.updateString( f );

		keyHash.updateU64( static_cast<uint64_t>( sortedDeps.size() ) );
		for ( const std::string& depName : sortedDeps ) {
			const auto& depPlanned = resolvedDeps.at( depName );
			keyHash.updateString( depName );
			keyHash.updateDigest( depPlanned.interfaceDigest );
			keyHash.updateDigest( depPlanned.actionKey );
		}

		// Synthesize consistent Clang C++20 explicit header-unit (.pcm) producer command:
		//   -xc++-header -fmodule-header=user --precompile -fno-implicit-modules -fno-implicit-module-maps
		//   with -fmodule-file=<depHeaderPath>=<depPcmPath> matching consumer invocation!
		std::vector<std::string> argv;
		frontier_detail::appendCompilerPrefix( cfg_.compilerPath, argv );
		argv.push_back( "-std=" + cfg_.cxxStd );
		argv.push_back( cfg_.optFlag );
		argv.push_back( "-xc++-header" );
		argv.push_back( "-fmodule-header=user" );
		argv.push_back( "--precompile" );
		argv.push_back( "-fno-implicit-modules" );
		argv.push_back( "-fno-implicit-module-maps" );
		if ( useThinLto )
			argv.push_back( "-flto=thin" );
		for ( const std::string& depName : sortedDeps ) {
			const auto& depPlanned = resolvedDeps.at( depName );
			const std::string depKey =
				depPlanned.headerUnitPath.empty() ? depName : depPlanned.headerUnitPath.string();
			argv.push_back( "-fmodule-file=" + depKey + "=" + depPlanned.outputPcmPath.string() );
		}
		for ( const std::string& flag : spec.flags )
			argv.push_back( flag );
		argv.push_back( spec.headerUnitPath.string() );
		argv.push_back( "-o" );
		argv.push_back( spec.outputPcmPath.string() );

		PlannedPcmBuildNode planned{};
		planned.nodeId = "pcm:" + spec.moduleName;
		planned.moduleName = spec.moduleName;
		planned.headerUnitPath = spec.headerUnitPath;
		planned.interfaceDigest = ifaceRes.value();
		planned.actionKey = keyHash.finish();
		planned.outputPcmPath = spec.outputPcmPath;
		planned.argv = argv;

		DagNodeSpec node{};
		node.id = planned.nodeId;
		node.kind = NodeKind::Pch;
		node.inputFiles.push_back( spec.headerUnitPath );
		for ( const std::string& depName : sortedDeps ) {
			const auto& depPlanned = resolvedDeps.at( depName );
			node.deps.push_back( depPlanned.nodeId );
			node.inputFiles.push_back( depPlanned.outputPcmPath );
		}
		node.outputFiles = { spec.outputPcmPath };
		node.argv = argv;
		node.toolFingerprint = toolFp;
		node.requiresGpuOrCompileLock = true;
		node.allowEarlyCutoff = cfg_.enableEarlyCutoffInterfaceHash;
		node.cacheVolume = CacheVolumeKind::ClangModules;
		planned.dagNode = std::move( node );

		return dagOk<PlannedPcmBuildNode>( std::move( planned ) );
	}

	[[nodiscard]] DagResult<std::vector<PlannedPcmBuildNode>>
	planPcmGraph( const std::vector<PcmModuleSpec>& specs ) const {
		if ( !enabled_ || !cfg_.enableExplicitPcmModules )
			return dagOk<std::vector<PlannedPcmBuildNode>>( std::vector<PlannedPcmBuildNode>{} );

		std::unordered_map<std::string, size_t> idxByName;
		idxByName.reserve( specs.size() );
		for ( size_t i = 0u; i < specs.size(); ++i ) {
			if ( specs[i].moduleName.empty() ) {
				return dagErr<std::vector<PlannedPcmBuildNode>>( DagStatus::InvalidArgument, "planPcmGraph",
																 "empty moduleName in PcmModuleSpec" );
			}
			if ( !idxByName.emplace( specs[i].moduleName, i ).second ) {
				return dagErr<std::vector<PlannedPcmBuildNode>>(
					DagStatus::InvalidArgument, specs[i].moduleName, "duplicate moduleName in PCM graph" );
			}
		}

		// Kahn topological sort + exact transitive depth check + cycle detection.
		std::vector<uint32_t> inDegree( specs.size(), 0u );
		std::vector<std::vector<size_t>> consumers( specs.size() );
		for ( size_t i = 0u; i < specs.size(); ++i ) {
			std::unordered_set<std::string> seenDeps;
			for ( const std::string& dep : specs[i].depModuleNames ) {
				if ( !seenDeps.insert( dep ).second )
					continue;
				auto it = idxByName.find( dep );
				if ( it == idxByName.end() ) {
					return dagErr<std::vector<PlannedPcmBuildNode>>(
						DagStatus::NodeNotFound, specs[i].moduleName, "missing dependency module: " + dep );
				}
				consumers[it->second].push_back( i );
				++inDegree[i];
			}
		}

		std::vector<uint32_t> depth( specs.size(), 0u );
		std::queue<size_t> ready;
		for ( size_t i = 0u; i < specs.size(); ++i ) {
			if ( inDegree[i] == 0u )
				ready.push( i );
		}

		std::vector<size_t> topoOrder;
		topoOrder.reserve( specs.size() );
		while ( !ready.empty() ) {
			const size_t u = ready.front();
			ready.pop();
			topoOrder.push_back( u );
			for ( const size_t v : consumers[u] ) {
				depth[v] = std::max( depth[v], depth[u] + 1u );
				if ( --inDegree[v] == 0u )
					ready.push( v );
			}
		}
		if ( topoOrder.size() != specs.size() ) {
			return dagErr<std::vector<PlannedPcmBuildNode>>( DagStatus::CycleDetected, "planPcmGraph",
															 "circular module dependency detected in PCM graph" );
		}

		std::unordered_map<std::string, PlannedPcmBuildNode> resolved;
		resolved.reserve( specs.size() );
		std::vector<PlannedPcmBuildNode> out;
		out.reserve( specs.size() );
		for ( const size_t idx : topoOrder ) {
			auto res = planPcmModule( specs[idx], resolved, depth[idx] );
			if ( !res )
				return dagErr<std::vector<PlannedPcmBuildNode>>( std::move( res ).error() );
			resolved.emplace( specs[idx].moduleName, res.value() );
			out.push_back( std::move( res ).value() );
		}
		return dagOk<std::vector<PlannedPcmBuildNode>>( std::move( out ) );
	}

	[[nodiscard]] DagResult<PlannedThinLtoNode> planThinLtoCompile( const ThinLtoCompileSpec& spec ) const {
		if ( !enabled_ )
			return dagOk<PlannedThinLtoNode>( PlannedThinLtoNode{} );
		if ( spec.nodeId.empty() || spec.sourcePath.empty() || spec.outputObjectPath.empty() ) {
			return dagErr<PlannedThinLtoNode>( DagStatus::InvalidArgument, "planThinLtoCompile",
											   "ThinLtoCompileSpec requires nodeId, sourcePath, outputObjectPath" );
		}

		auto srcDigestRes = computeInterfaceDigestFromFile( spec.sourcePath );
		if ( !srcDigestRes )
			return dagErr<PlannedThinLtoNode>( std::move( srcDigestRes ).error() );

		const std::string toolFp = spec.compilerFingerprint.empty()
									   ? ( cfg_.compilerPath + "|std=" + cfg_.cxxStd + "|opt=" + cfg_.optFlag +
										   "|thinlto=" + ( cfg_.enableThinLto ? "1" : "0" ) )
									   : spec.compilerFingerprint;

		Sha256 keyHash;
		keyHash.updateString( "ORRA_THINLTO_COMPILE_V2" );
		keyHash.updateString( toolFp );
		keyHash.updateBool( cfg_.enableThinLto );
		keyHash.updateDigest( srcDigestRes.value() );
		keyHash.updateDigest( spec.transitiveIncludeDigest );

		auto sortedModDigests = spec.importedModuleInterfaceDigests;
		std::sort( sortedModDigests.begin(), sortedModDigests.end(),
				   []( const auto& a, const auto& b ) { return a.first < b.first; } );
		keyHash.updateU64( static_cast<uint64_t>( sortedModDigests.size() ) );
		for ( const auto& [mName, mDig] : sortedModDigests ) {
			keyHash.updateString( mName );
			keyHash.updateDigest( mDig );
		}

		// Include producer effective compilation keys (flags/deps) when supplied so consumer cache keys stay sound.
		auto sortedModActionKeys = spec.importedModuleActionKeys;
		std::sort( sortedModActionKeys.begin(), sortedModActionKeys.end(),
				   []( const auto& a, const auto& b ) { return a.first < b.first; } );
		keyHash.updateU64( static_cast<uint64_t>( sortedModActionKeys.size() ) );
		for ( const auto& [mName, mKey] : sortedModActionKeys ) {
			keyHash.updateString( mName );
			keyHash.updateDigest( mKey );
		}

		// Preserve original CLI flag order: include search paths (-I/-isystem) and -D/-U toggles are order-sensitive.
		keyHash.updateU64( static_cast<uint64_t>( spec.flags.size() ) );
		for ( const std::string& f : spec.flags )
			keyHash.updateString( f );

		std::vector<std::string> argv;
		frontier_detail::appendCompilerPrefix( cfg_.compilerPath, argv );
		argv.push_back( "-std=" + cfg_.cxxStd );
		argv.push_back( cfg_.optFlag );
		if ( cfg_.enableThinLto )
			argv.push_back( "-flto=thin" );
		if ( cfg_.enableExplicitPcmModules && !spec.importedPcms.empty() ) {
			// Match C++20 explicit header-unit mode emitted by planPcmModule (no legacy ObjC -fmodules).
			argv.push_back( "-fno-implicit-modules" );
			argv.push_back( "-fno-implicit-module-maps" );
			for ( const auto& [hdrOrModKey, pcmPath] : spec.importedPcms ) {
				argv.push_back( "-fmodule-file=" + hdrOrModKey + "=" + pcmPath.string() );
			}
		}
		for ( const std::string& flag : spec.flags )
			argv.push_back( flag );
		argv.push_back( "-c" );
		argv.push_back( spec.sourcePath.string() );
		argv.push_back( "-o" );
		argv.push_back( spec.outputObjectPath.string() );

		PlannedThinLtoNode out{};
		out.nodeId = spec.nodeId;
		out.actionKey = keyHash.finish();
		out.argv = argv;

		DagNodeSpec node{};
		node.id = spec.nodeId;
		node.kind = NodeKind::CxxCompile;
		node.inputFiles.push_back( spec.sourcePath );
		for ( const auto& [mName, pcmPath] : spec.importedPcms ) {
			node.deps.push_back( "pcm:" + mName );
			node.inputFiles.push_back( pcmPath );
		}
		node.outputFiles = { spec.outputObjectPath };
		node.argv = argv;
		node.toolFingerprint = toolFp;
		node.requiresGpuOrCompileLock = true;
		node.allowEarlyCutoff = cfg_.enableEarlyCutoffInterfaceHash;
		node.cacheVolume = CacheVolumeKind::ThinLto;
		out.dagNode = std::move( node );

		return dagOk<PlannedThinLtoNode>( std::move( out ) );
	}

	[[nodiscard]] DagResult<PlannedThinLtoNode> planThinLtoLink( const ThinLtoLinkSpec& spec ) const {
		if ( !enabled_ )
			return dagOk<PlannedThinLtoNode>( PlannedThinLtoNode{} );
		if ( spec.nodeId.empty() || spec.outputBinaryPath.empty() || spec.objectPaths.empty() ) {
			return dagErr<PlannedThinLtoNode>( DagStatus::InvalidArgument, "planThinLtoLink",
											   "ThinLtoLinkSpec requires nodeId, outputBinaryPath, and objectPaths" );
		}

		const std::string linkFp =
			spec.linkerFingerprint.empty()
				? ( cfg_.compilerPath + "|thinlto=" + ( cfg_.enableThinLto ? "1" : "0" ) +
					"|shared=" + ( spec.isSharedDylib ? "1" : "0" ) )
				: spec.linkerFingerprint;

		Sha256 keyHash;
		keyHash.updateString( "ORRA_THINLTO_LINK_V1" );
		keyHash.updateString( linkFp );
		keyHash.updateBool( cfg_.enableThinLto );
		keyHash.updateBool( spec.isSharedDylib );
		keyHash.updateU64( static_cast<uint64_t>( spec.objectPaths.size() ) );
		if ( spec.objectDigests.size() == spec.objectPaths.size() ) {
			for ( const Digest256& d : spec.objectDigests )
				keyHash.updateDigest( d );
		} else {
			for ( const std::filesystem::path& obj : spec.objectPaths ) {
				auto d = Sha256::hashFile( obj );
				if ( d )
					keyHash.updateDigest( d.value() );
				else
					keyHash.updateString( obj.generic_string() );
			}
		}
		// Preserve original linker flag order: libraries (-l/-L/-framework) and -Wl,* flags are order-sensitive.
		keyHash.updateU64( static_cast<uint64_t>( spec.flags.size() ) );
		for ( const std::string& f : spec.flags )
			keyHash.updateString( f );

		std::vector<std::string> argv;
		frontier_detail::appendCompilerPrefix( cfg_.compilerPath, argv );
		if ( cfg_.enableThinLto ) {
			argv.push_back( "-flto=thin" );
			if ( !spec.ltoCacheDir.empty() ) {
				argv.push_back( "-Wl,-cache_path_lto," + spec.ltoCacheDir.string() );
			}
		}
		if ( spec.isSharedDylib )
			argv.push_back( "-shared" );
		for ( const std::filesystem::path& obj : spec.objectPaths )
			argv.push_back( obj.string() );
		for ( const std::string& f : spec.flags )
			argv.push_back( f );
		argv.push_back( "-o" );
		argv.push_back( spec.outputBinaryPath.string() );

		PlannedThinLtoNode out{};
		out.nodeId = spec.nodeId;
		out.actionKey = keyHash.finish();
		out.ltoCacheDir = spec.ltoCacheDir;
		out.argv = argv;

		DagNodeSpec node{};
		node.id = spec.nodeId;
		node.kind = NodeKind::Link;
		node.inputFiles = spec.objectPaths;
		node.outputFiles = { spec.outputBinaryPath };
		node.argv = argv;
		node.toolFingerprint = linkFp;
		node.requiresGpuOrCompileLock = true;
		node.allowEarlyCutoff = true;
		node.cacheVolume = CacheVolumeKind::ThinLto;
		out.dagNode = std::move( node );

		return dagOk<PlannedThinLtoNode>( std::move( out ) );
	}

	[[nodiscard]] DagResult<uint64_t> enforcePcmCacheBudget( const std::filesystem::path& pcmCacheDir ) const {
		if ( !enabled_ )
			return dagOk<uint64_t>( 0u );
		return pruneCacheDirByMtime( pcmCacheDir, cfg_.pcmCacheMaxBytes );
	}

	[[nodiscard]] DagResult<uint64_t>
	enforceThinLtoCacheBudget( const std::filesystem::path& ltoCacheDir ) const {
		if ( !enabled_ )
			return dagOk<uint64_t>( 0u );
		return pruneCacheDirByMtime( ltoCacheDir, cfg_.thinLtoCacheMaxBytes );
	}
};

// ============================================================================
// 3. Zero-Restart Live Hot-Reload Manager (.dylib + MTLBinaryArchive + JSON)
// ============================================================================

class ZeroRestartHotReloadManager {
	struct DylibGeneration {
		void* dlHandle = nullptr;
		void* entrySymbol = nullptr;
		std::filesystem::path shadowPath{};
		HotReloadTransaction tx{};
	};

	struct JsonConfigGeneration {
		std::string rawJson{};
		std::string virtualPath{};
		std::vector<std::filesystem::path> overrideSearchRoots{};
		std::vector<std::pair<std::string, std::string>> programmaticOverrides{};
		std::shared_ptr<const void> effectiveSnapshot{};
		const std::type_info* snapshotType = nullptr;
		HotReloadTransaction tx{};
	};

	struct MetalArchiveGeneration {
		std::unordered_map<std::string, Digest256> shaderDigests{};
		HotReloadTransaction tx{};
	};

	OrraDagFrontierConfig cfg_{};
	std::atomic<bool> enabled_{ true };
	std::atomic<bool> metalArchiveEnabled_{ true };
	std::atomic<size_t> retiredDylibCount_{ 0u };
	std::atomic<size_t> dylibRollbackDepth_{ 0u };
	std::filesystem::path workspaceRoot_{};
	mutable std::mutex mutex_{};
	std::atomic<uint64_t> nextGenerationId_{ 1u };

	struct JsonSnapshotEntry {
		std::string key{};
		std::shared_ptr<const void> effectiveSnapshot{};
		const std::type_info* snapshotType = nullptr;
	};
	struct JsonSnapshotTable {
		std::vector<JsonSnapshotEntry> sorted{};
	};

	// Atomic lock-free hot-path readers for live dylib function table, JSON snapshots, and generations.
	std::atomic<void*> activeDylibSymbol_{ nullptr };
	std::atomic<uint64_t> activeDylibGen_{ 0u };
	std::atomic<const JsonSnapshotTable*> activeJsonTable_{ nullptr };
	std::deque<DylibGeneration> dylibHistory_{};
	// Retired dylib images stay resident until shutdown() or explicit collectRetiredImages()
	// once callers guarantee all lock-free activeDylibSymbolAs readers have quiesced.
	std::vector<DylibGeneration> deferredUnloadHandles_{};

	std::unordered_map<std::string, std::deque<JsonConfigGeneration>> jsonHistoryByKey_{};
	std::vector<std::unique_ptr<JsonSnapshotTable>> jsonTablesOwned_{};

	void publishJsonSnapshotTableLocked() {
		auto tbl = std::make_unique<JsonSnapshotTable>();
		tbl->sorted.reserve( jsonHistoryByKey_.size() );
		for ( const auto& [k, dq] : jsonHistoryByKey_ ) {
			if ( !dq.empty() ) {
				tbl->sorted.push_back(
					JsonSnapshotEntry{ k, dq.back().effectiveSnapshot, dq.back().snapshotType } );
			}
		}
		std::sort( tbl->sorted.begin(), tbl->sorted.end(),
				   []( const auto& a, const auto& b ) { return a.key < b.key; } );
		const JsonSnapshotTable* raw = tbl.get();
		jsonTablesOwned_.push_back( std::move( tbl ) );
		activeJsonTable_.store( raw, std::memory_order_release );
	}

	std::atomic<uint64_t> activeMetalArchiveGen_{ 0u };
	std::deque<MetalArchiveGeneration> metalArchiveHistory_{};

	[[nodiscard]] std::filesystem::path resolveShadowDir() const {
		const std::filesystem::path rel( cfg_.hotReloadShadowRelDir );
		if ( !workspaceRoot_.empty() )
			return workspaceRoot_ / rel;
		return std::filesystem::temp_directory_path() / rel;
	}

	static void unloadDylibGeneration( DylibGeneration& gen ) noexcept {
		if ( gen.dlHandle != nullptr ) {
			(void)::dlclose( gen.dlHandle );
			gen.dlHandle = nullptr;
		}
		gen.entrySymbol = nullptr;
		if ( !gen.shadowPath.empty() ) {
			std::error_code ec;
			std::filesystem::remove( gen.shadowPath, ec );
			gen.shadowPath.clear();
		}
	}

	[[nodiscard]] DagResult<std::filesystem::path>
	stageDylibShadow( const std::filesystem::path& srcDylib, uint64_t genId ) const {
		const std::filesystem::path shadowDir = resolveShadowDir();
		std::error_code ec;
		std::filesystem::create_directories( shadowDir, ec );
		if ( ec ) {
			return dagErr<std::filesystem::path>( DagStatus::IoError, shadowDir.string(),
												  "failed to create hot-reload shadow dir: " + ec.message() );
		}

		const std::string stem = srcDylib.stem().empty() ? std::string( "module" ) : srcDylib.stem().string();
		const std::string ext = srcDylib.extension().empty() ? std::string( ".dylib" ) : srcDylib.extension().string();
		const std::filesystem::path shadowPath =
			shadowDir / ( stem + "_gen" + std::to_string( genId ) + "_" + std::to_string( ::getpid() ) + "_" +
						  std::to_string( frontier_detail::nextHotSeq() ) + ext );

		// APFS clonefile(2) creates a distinct inode/path with zero-copy extents, defeating macOS dyld path caching.
		if ( cfg_.enableApfsClonefileShadow && ::clonefile( srcDylib.c_str(), shadowPath.c_str(), 0u ) == 0 ) {
			(void)::chmod( shadowPath.c_str(), 0755 );
			return dagOk<std::filesystem::path>( shadowPath );
		}

		auto bytes = detail::readFileBytes( srcDylib );
		if ( !bytes )
			return dagErr<std::filesystem::path>( std::move( bytes ).error() );
		auto wrote = detail::atomicWriteBytes( shadowPath, bytes.value(), 0755u, false );
		if ( !wrote )
			return dagErr<std::filesystem::path>( std::move( wrote ).error() );
		return dagOk<std::filesystem::path>( shadowPath );
	}

	void shutdownLocked() noexcept {
		activeDylibSymbol_.store( nullptr, std::memory_order_release );
		activeDylibGen_.store( 0u, std::memory_order_release );
		while ( !dylibHistory_.empty() ) {
			unloadDylibGeneration( dylibHistory_.back() );
			dylibHistory_.pop_back();
		}
		while ( !deferredUnloadHandles_.empty() ) {
			unloadDylibGeneration( deferredUnloadHandles_.back() );
			deferredUnloadHandles_.pop_back();
		}
		jsonHistoryByKey_.clear();
		activeMetalArchiveGen_.store( 0u, std::memory_order_release );
		activeJsonTable_.store( nullptr, std::memory_order_release );
		retiredDylibCount_.store( 0u, std::memory_order_release );
		dylibRollbackDepth_.store( 0u, std::memory_order_release );
		metalArchiveHistory_.clear();
		jsonTablesOwned_.clear();
	}

public:
	ZeroRestartHotReloadManager() = default;
	ZeroRestartHotReloadManager( const ZeroRestartHotReloadManager& ) = delete;
	ZeroRestartHotReloadManager& operator=( const ZeroRestartHotReloadManager& ) = delete;
	ZeroRestartHotReloadManager( ZeroRestartHotReloadManager&& ) = delete;
	ZeroRestartHotReloadManager& operator=( ZeroRestartHotReloadManager&& ) = delete;

	~ZeroRestartHotReloadManager() noexcept { shutdown(); }

	void configure( const OrraDagFrontierConfig& cfg, std::filesystem::path workspaceRoot = {} ) {
		std::lock_guard<std::mutex> lock( mutex_ );
		if ( !cfg.enabled ) {
			shutdownLocked();
			enabled_.store( false, std::memory_order_release );
			metalArchiveEnabled_.store( false, std::memory_order_release );
			return;
		}
		cfg_ = cfg;
		workspaceRoot_ = std::move( workspaceRoot );
		enabled_.store( true, std::memory_order_release );
		metalArchiveEnabled_.store( cfg.enableHotReloadMetalArchive, std::memory_order_release );
	}

	void shutdown() noexcept {
		std::lock_guard<std::mutex> lock( mutex_ );
		shutdownLocked();
	}

	// Explicitly dlclose retired dylib images once callers guarantee lock-free reader quiescence.
	size_t collectRetiredImages() noexcept {
		std::lock_guard<std::mutex> lock( mutex_ );
		const size_t collected = deferredUnloadHandles_.size();
		while ( !deferredUnloadHandles_.empty() ) {
			unloadDylibGeneration( deferredUnloadHandles_.back() );
			deferredUnloadHandles_.pop_back();
		}
		retiredDylibCount_.store( 0u, std::memory_order_release );
		return collected;
	}

	[[nodiscard]] size_t retiredDylibImageCount() const noexcept {
		return retiredDylibCount_.load( std::memory_order_acquire );
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_.load( std::memory_order_acquire ); }

	[[nodiscard]] bool isMetalArchiveHotReloadEnabled() const noexcept {
		return enabled_.load( std::memory_order_acquire ) &&
			   metalArchiveEnabled_.load( std::memory_order_acquire );
	}

	// Lock-free, zero-allocation hot-path JSON config snapshot reader.
	template <class T>
	[[nodiscard]] std::shared_ptr<const T> activeJsonConfigSnapshot( std::string_view key ) const noexcept {
		const JsonSnapshotTable* tbl = activeJsonTable_.load( std::memory_order_acquire );
		if ( tbl == nullptr )
			return nullptr;
		auto it = std::lower_bound(
			tbl->sorted.begin(), tbl->sorted.end(), key,
			[]( const JsonSnapshotEntry& entry, std::string_view k ) { return entry.key < k; } );
		if ( it == tbl->sorted.end() || it->key != key || !it->effectiveSnapshot ||
			 it->snapshotType == nullptr || *it->snapshotType != typeid( T ) ) {
			return nullptr;
		}
		return std::static_pointer_cast<const T>( it->effectiveSnapshot );
	}

	template <class FnPtr> [[nodiscard]] FnPtr activeDylibSymbolAs() const noexcept {
		void* raw = activeDylibSymbol_.load( std::memory_order_acquire );
		return raw ? frontier_detail::castDlsym<FnPtr>( raw ) : nullptr;
	}

	[[nodiscard]] uint64_t activeDylibGeneration() const noexcept {
		return activeDylibGen_.load( std::memory_order_acquire );
	}

	[[nodiscard]] size_t dylibRollbackDepth() const noexcept {
		return dylibRollbackDepth_.load( std::memory_order_acquire );
	}

	[[nodiscard]] uint64_t activeMetalArchiveGeneration() const noexcept {
		return activeMetalArchiveGen_.load( std::memory_order_acquire );
	}

	// Live C++ .dylib Hot-Reload via APFS clonefile shadow + dlopen(RTLD_NOW|RTLD_LOCAL) + ABI check.
	[[nodiscard]] DagResult<HotReloadTransaction> hotReloadDylib( const DylibReloadRequest& req ) {
		std::lock_guard<std::mutex> lock( mutex_ );
		if ( !enabled_ || !cfg_.enableHotReloadDylib )
			return dagOk<HotReloadTransaction>( HotReloadTransaction{} );

		if ( req.dylibPath.empty() || req.entrySymbolName.empty() ) {
			return dagErr<HotReloadTransaction>( DagStatus::InvalidArgument, "hotReloadDylib",
												 "dylibPath and entrySymbolName must be non-empty" );
		}

		const uint64_t genId = nextGenerationId_.fetch_add( 1u, std::memory_order_relaxed );

		auto shadowRes = stageDylibShadow( req.dylibPath, genId );
		if ( !shadowRes )
			return dagErr<HotReloadTransaction>( std::move( shadowRes ).error() );
		const std::filesystem::path shadowPath = std::move( shadowRes ).value();

		auto cleanupShadow = [&]() noexcept {
			std::error_code remEc;
			std::filesystem::remove( shadowPath, remEc );
		};

		auto digestRes = Sha256::hashFile( shadowPath );
		if ( !digestRes ) {
			cleanupShadow();
			return dagErr<HotReloadTransaction>( std::move( digestRes ).error() );
		}

		(void)::dlerror();
		void* handle = ::dlopen( shadowPath.c_str(), RTLD_NOW | RTLD_LOCAL );
		if ( handle == nullptr ) {
			const char* errStr = ::dlerror();
			cleanupShadow();
			return dagErr<HotReloadTransaction>( DagStatus::ExecutionFailed, req.dylibPath.string(),
												 std::string( "dlopen failed: " ) +
													 ( errStr ? errStr : "unknown dlerror" ) );
		}

		// Verify ABI compatibility symbol before exposing entry symbol.
		if ( !req.abiSymbolName.empty() ) {
			using AbiFn = uint32_t ( * )();
			void* abiSym = ::dlsym( handle, req.abiSymbolName.c_str() );
			if ( abiSym == nullptr ) {
				(void)::dlclose( handle );
				cleanupShadow();
				return dagErr<HotReloadTransaction>( DagStatus::ValidationFailed, req.abiSymbolName,
													 "missing required hot-reload ABI version export symbol" );
			}
			const uint32_t foundAbi = frontier_detail::castDlsym<AbiFn>( abiSym )();
			if ( foundAbi != cfg_.hotReloadExpectedAbiVersion ) {
				(void)::dlclose( handle );
				cleanupShadow();
				return dagErr<HotReloadTransaction>(
					DagStatus::ValidationFailed, req.abiSymbolName,
					"hot-reload ABI version mismatch: expected " +
						std::to_string( cfg_.hotReloadExpectedAbiVersion ) + ", got " +
						std::to_string( foundAbi ) );
			}
		}

		void* entrySym = ::dlsym( handle, req.entrySymbolName.c_str() );
		if ( entrySym == nullptr ) {
			(void)::dlclose( handle );
			cleanupShadow();
			return dagErr<HotReloadTransaction>( DagStatus::ValidationFailed, req.entrySymbolName,
												 "entry symbol not found in hot-reloaded dylib" );
		}

		if ( req.validator ) {
			auto validRes = req.validator( entrySym );
			if ( !validRes ) {
				(void)::dlclose( handle );
				cleanupShadow();
				return dagErr<HotReloadTransaction>( std::move( validRes ).error() );
			}
		}

		const uint32_t effectiveHistoryDepth = std::max<uint32_t>( 2u, cfg_.hotReloadRollbackHistoryDepth );

		HotReloadTransaction tx{};
		tx.generationId = genId;
		tx.patchKind = kPatchDylibCode;
		tx.artifactPath = req.dylibPath;
		tx.previousDigest = dylibHistory_.empty() ? Digest256{} : dylibHistory_.back().tx.newDigest;
		tx.newDigest = digestRes.value();
		tx.symbolExportName = req.entrySymbolName;
		tx.appliedAtNs = detail::monotonicNowNs();
		tx.rollbackAvailable = !dylibHistory_.empty();

		DylibGeneration gen{};
		gen.dlHandle = handle;
		gen.entrySymbol = entrySym;
		gen.shadowPath = shadowPath;
		gen.tx = tx;

		// Atomically publish new symbol table pointer; defer dlclose of evicted images until reader quiescence.
		dylibHistory_.push_back( std::move( gen ) );
		activeDylibSymbol_.store( entrySym, std::memory_order_release );
		activeDylibGen_.store( genId, std::memory_order_release );

		while ( dylibHistory_.size() > effectiveHistoryDepth ) {
			deferredUnloadHandles_.push_back( std::move( dylibHistory_.front() ) );
			dylibHistory_.pop_front();
		}
		dylibRollbackDepth_.store( dylibHistory_.size(), std::memory_order_release );
		retiredDylibCount_.store( deferredUnloadHandles_.size(), std::memory_order_release );

		return dagOk<HotReloadTransaction>( std::move( tx ) );
	}

	// Instant atomic rollback to previous resident dylib generation (zero recompile!).
	[[nodiscard]] DagResult<HotReloadTransaction> rollbackDylib() {
		std::lock_guard<std::mutex> lock( mutex_ );
		if ( !enabled_ || !cfg_.enableHotReloadDylib )
			return dagOk<HotReloadTransaction>( HotReloadTransaction{} );

		if ( dylibHistory_.size() < 2u ) {
			return dagErr<HotReloadTransaction>( DagStatus::VersionNotFound, "rollbackDylib",
												 "no previous dylib generation available for rollback" );
		}

		DylibGeneration badGen = std::move( dylibHistory_.back() );
		dylibHistory_.pop_back();
		const DylibGeneration& restored = dylibHistory_.back();
		const Digest256 badDigest = badGen.tx.newDigest;

		// Atomically restore previous live symbol pointer first; defer dlclose of rolled-back image
		// until explicit collectRetiredImages() or shutdown() guarantees reader quiescence.
		activeDylibSymbol_.store( restored.entrySymbol, std::memory_order_release );
		activeDylibGen_.store( restored.tx.generationId, std::memory_order_release );
		deferredUnloadHandles_.push_back( std::move( badGen ) );
		dylibRollbackDepth_.store( dylibHistory_.size(), std::memory_order_release );
		retiredDylibCount_.store( deferredUnloadHandles_.size(), std::memory_order_release );

		HotReloadTransaction tx{};
		tx.generationId = restored.tx.generationId;
		tx.patchKind = kPatchDylibCode;
		tx.artifactPath = restored.tx.artifactPath;
		tx.previousDigest = badDigest;
		tx.newDigest = restored.tx.newDigest;
		tx.symbolExportName = restored.tx.symbolExportName;
		tx.appliedAtNs = detail::monotonicNowNs();
		tx.rollbackAvailable = ( dylibHistory_.size() >= 2u );
		return dagOk<HotReloadTransaction>( std::move( tx ) );
	}

	// Live JSON Config Hot-Reload: strict RFC 8259 + schema validation before atomic swap.
	template <engine::core::ConfigSchema T>
	[[nodiscard]] DagResult<HotReloadTransaction>
	hotReloadJsonConfigText( engine::core::ConfigRegistry& registry, std::string_view key,
							 std::string_view jsonText, std::string_view virtualPath = "<hot_reload>" ) {
		std::lock_guard<std::mutex> lock( mutex_ );
		if ( !enabled_ || !cfg_.enableHotReloadJsonConfig )
			return dagOk<HotReloadTransaction>( HotReloadTransaction{} );
		if ( key.empty() ) {
			return dagErr<HotReloadTransaction>( DagStatus::InvalidArgument, "hotReloadJsonConfigText",
												 "config key must not be empty" );
		}

		const auto searchRootsSnap = registry.overrideSearchRoots();
		const auto overridesSnap = registry.programmaticOverridesSnapshot();
		auto loaded = registry.loadFromMemory<T>( key, jsonText, virtualPath );
		if ( !loaded ) {
			return dagErr<HotReloadTransaction>( DagStatus::ConfigError, std::string( key ),
												 loaded.error().format() );
		}

		auto& hist = jsonHistoryByKey_[std::string( key )];
		HotReloadTransaction tx{};
		tx.generationId = nextGenerationId_.fetch_add( 1u, std::memory_order_relaxed );
		tx.patchKind = kPatchJsonConfig;
		tx.artifactPath = std::filesystem::path( virtualPath );
		tx.previousDigest = hist.empty() ? Digest256{} : hist.back().tx.newDigest;
		tx.newDigest = Sha256::hashString( jsonText );
		tx.symbolExportName = std::string( key );
		tx.appliedAtNs = detail::monotonicNowNs();
		const uint32_t effectiveHistoryDepth = std::max<uint32_t>( 2u, cfg_.hotReloadRollbackHistoryDepth );
		tx.rollbackAvailable = !hist.empty();

		JsonConfigGeneration gen{};
		gen.rawJson = std::string( jsonText );
		gen.virtualPath = std::string( virtualPath );
		gen.overrideSearchRoots = searchRootsSnap;
		gen.programmaticOverrides = overridesSnap;
		gen.effectiveSnapshot = std::make_shared<const T>( *loaded.value() );
		gen.snapshotType = &typeid( T );
		gen.tx = tx;
		hist.push_back( std::move( gen ) );
		while ( hist.size() > effectiveHistoryDepth )
			hist.pop_front();
		publishJsonSnapshotTableLocked();
		return dagOk<HotReloadTransaction>( std::move( tx ) );
	}

	template <engine::core::ConfigSchema T>
	[[nodiscard]] DagResult<HotReloadTransaction>
	hotReloadJsonConfigFile( engine::core::ConfigRegistry& registry, std::string_view key,
							 const std::filesystem::path& jsonPath ) {
		{
			std::lock_guard<std::mutex> lock( mutex_ );
			if ( !enabled_ || !cfg_.enableHotReloadJsonConfig )
				return dagOk<HotReloadTransaction>( HotReloadTransaction{} );
		}
		auto bytes = detail::readFileBytes( jsonPath );
		if ( !bytes )
			return dagErr<HotReloadTransaction>( std::move( bytes ).error() );
		const std::string_view text( reinterpret_cast<const char*>( bytes.value().data() ),
									 bytes.value().size() );
		return hotReloadJsonConfigText<T>( registry, key, text, jsonPath.string() );
	}

	template <engine::core::ConfigSchema T>
	[[nodiscard]] DagResult<HotReloadTransaction>
	rollbackJsonConfig( engine::core::ConfigRegistry& registry, std::string_view key ) {
		std::lock_guard<std::mutex> lock( mutex_ );
		if ( !enabled_ || !cfg_.enableHotReloadJsonConfig )
			return dagOk<HotReloadTransaction>( HotReloadTransaction{} );

		auto it = jsonHistoryByKey_.find( std::string( key ) );
		if ( it == jsonHistoryByKey_.end() || it->second.size() < 2u ) {
			return dagErr<HotReloadTransaction>( DagStatus::VersionNotFound, std::string( key ),
												 "no previous JSON config generation available for rollback" );
		}

		JsonConfigGeneration popped = std::move( it->second.back() );
		it->second.pop_back();
		const JsonConfigGeneration& target = it->second.back();

		const auto prevSearchRoots = registry.overrideSearchRoots();
		const auto prevOverrides = registry.programmaticOverridesSnapshot();
		const bool overridesChanged =
			( prevSearchRoots != target.overrideSearchRoots || prevOverrides != target.programmaticOverrides );
		if ( overridesChanged ) {
			registry.replaceOverrides( target.overrideSearchRoots, target.programmaticOverrides );
		}

		auto restored = registry.loadFromMemory<T>( key, target.rawJson, target.virtualPath );
		if ( !restored ) {
			if ( overridesChanged )
				registry.replaceOverrides( prevSearchRoots, prevOverrides );
			it->second.push_back( std::move( popped ) );
			return dagErr<HotReloadTransaction>( DagStatus::ConfigError, std::string( key ),
												 restored.error().format() );
		}

		if ( target.effectiveSnapshot && target.snapshotType != nullptr && *target.snapshotType == typeid( T ) ) {
			const T& expected = *static_cast<const T*>( target.effectiveSnapshot.get() );
			if constexpr ( requires( const T& a, const T& b ) {
							   { a == b } -> std::convertible_to<bool>;
						   } ) {
				if ( !( *restored.value() == expected ) ) {
					if ( overridesChanged )
						registry.replaceOverrides( prevSearchRoots, prevOverrides );
					(void)registry.loadFromMemory<T>( key, popped.rawJson, popped.virtualPath );
					it->second.push_back( std::move( popped ) );
					return dagErr<HotReloadTransaction>(
						DagStatus::ValidationFailed, std::string( key ),
						"rolled-back JSON config drifted from retained effective config snapshot" );
				}
			}
		}

		publishJsonSnapshotTableLocked();
		HotReloadTransaction tx{};
		tx.generationId = target.tx.generationId;
		tx.patchKind = kPatchJsonConfig;
		tx.artifactPath = target.tx.artifactPath;
		tx.previousDigest = popped.tx.newDigest;
		tx.newDigest = target.tx.newDigest;
		tx.symbolExportName = std::string( key );
		tx.appliedAtNs = detail::monotonicNowNs();
		tx.rollbackAvailable = ( it->second.size() >= 2u );
		return dagOk<HotReloadTransaction>( std::move( tx ) );
	}

	// Live MTLBinaryArchive Shader Digest Delta Patch Tracker & Atomic Generation Swap.
	[[nodiscard]] DagResult<HotReloadTransaction>
	applyMetalArchiveDelta( const std::filesystem::path& archivePath,
							const std::unordered_map<std::string, Digest256>& shaderDigests,
							ShaderArchiveDelta* outDelta = nullptr ) {
		std::lock_guard<std::mutex> lock( mutex_ );
		if ( !enabled_ || !cfg_.enableHotReloadMetalArchive )
			return dagOk<HotReloadTransaction>( HotReloadTransaction{} );

		const std::unordered_map<std::string, Digest256> emptyPrev{};
		const auto& prevMap =
			metalArchiveHistory_.empty() ? emptyPrev : metalArchiveHistory_.back().shaderDigests;

		ShaderArchiveDelta delta{};
		delta.previousArchiveDigest =
			metalArchiveHistory_.empty() ? Digest256{} : metalArchiveHistory_.back().tx.newDigest;

		for ( const auto& [name, dig] : shaderDigests ) {
			auto pit = prevMap.find( name );
			if ( pit == prevMap.end() )
				delta.addedShaders.push_back( name );
			else if ( pit->second != dig )
				delta.modifiedShaders.push_back( name );
			else
				delta.unchangedShaders.push_back( name );
		}
		for ( const auto& kv : prevMap ) {
			if ( !shaderDigests.contains( kv.first ) )
				delta.removedShaders.push_back( kv.first );
		}
		std::sort( delta.addedShaders.begin(), delta.addedShaders.end() );
		std::sort( delta.modifiedShaders.begin(), delta.modifiedShaders.end() );
		std::sort( delta.removedShaders.begin(), delta.removedShaders.end() );
		std::sort( delta.unchangedShaders.begin(), delta.unchangedShaders.end() );

		// Deterministic archive digest combining sorted shader table + archive binary file (if present).
		Sha256 ah;
		ah.updateString( "ORRA_MTL_ARCHIVE_DELTA_V1" );
		std::vector<std::string> sortedNames;
		sortedNames.reserve( shaderDigests.size() );
		for ( const auto& kv : shaderDigests )
			sortedNames.push_back( kv.first );
		std::sort( sortedNames.begin(), sortedNames.end() );
		ah.updateU64( static_cast<uint64_t>( sortedNames.size() ) );
		for ( const std::string& name : sortedNames ) {
			ah.updateString( name );
			ah.updateDigest( shaderDigests.at( name ) );
		}
		if ( !archivePath.empty() ) {
			auto fileDig = Sha256::hashFile( archivePath );
			if ( fileDig )
				ah.updateDigest( fileDig.value() );
		}
		delta.newArchiveDigest = ah.finish();

		HotReloadTransaction tx{};
		tx.generationId = nextGenerationId_.fetch_add( 1u, std::memory_order_relaxed );
		tx.patchKind = kPatchMetalBinaryArchive;
		tx.artifactPath = archivePath;
		tx.previousDigest = delta.previousArchiveDigest;
		tx.newDigest = delta.newArchiveDigest;
		tx.symbolExportName = "MTLBinaryArchive";
		tx.appliedAtNs = detail::monotonicNowNs();
		const uint32_t effectiveHistoryDepth = std::max<uint32_t>( 2u, cfg_.hotReloadRollbackHistoryDepth );
		tx.rollbackAvailable = !metalArchiveHistory_.empty();

		metalArchiveHistory_.push_back( MetalArchiveGeneration{ shaderDigests, tx } );
		activeMetalArchiveGen_.store( tx.generationId, std::memory_order_release );
		while ( metalArchiveHistory_.size() > effectiveHistoryDepth )
			metalArchiveHistory_.pop_front();

		if ( outDelta != nullptr )
			*outDelta = std::move( delta );
		return dagOk<HotReloadTransaction>( std::move( tx ) );
	}

	[[nodiscard]] DagResult<HotReloadTransaction> rollbackMetalArchive() {
		std::lock_guard<std::mutex> lock( mutex_ );
		if ( !enabled_ || !cfg_.enableHotReloadMetalArchive )
			return dagOk<HotReloadTransaction>( HotReloadTransaction{} );

		if ( metalArchiveHistory_.size() < 2u ) {
			return dagErr<HotReloadTransaction>( DagStatus::VersionNotFound, "rollbackMetalArchive",
												 "no previous MTLBinaryArchive generation available" );
		}
		MetalArchiveGeneration popped = std::move( metalArchiveHistory_.back() );
		metalArchiveHistory_.pop_back();
		const MetalArchiveGeneration& restored = metalArchiveHistory_.back();
		activeMetalArchiveGen_.store( restored.tx.generationId, std::memory_order_release );

		HotReloadTransaction tx{};
		tx.generationId = restored.tx.generationId;
		tx.patchKind = kPatchMetalBinaryArchive;
		tx.artifactPath = restored.tx.artifactPath;
		tx.previousDigest = popped.tx.newDigest;
		tx.newDigest = restored.tx.newDigest;
		tx.symbolExportName = "MTLBinaryArchive";
		tx.appliedAtNs = detail::monotonicNowNs();
		tx.rollbackAvailable = ( metalArchiveHistory_.size() >= 2u );
		return dagOk<HotReloadTransaction>( std::move( tx ) );
	}

	[[nodiscard]] std::optional<Digest256> activeShaderDigest( std::string_view shaderName ) const {
		std::lock_guard<std::mutex> lock( mutex_ );
		if ( metalArchiveHistory_.empty() )
			return std::nullopt;
		const auto& m = metalArchiveHistory_.back().shaderDigests;
		auto it = m.find( std::string( shaderName ) );
		return ( it != m.end() ) ? std::optional<Digest256>( it->second ) : std::nullopt;
	}
};

#ifdef __OBJC__
// Optional Objective-C++ Metal 3.1 helper pairing live MTLBinaryArchive serialization &
// atomic id<MTLComputePipelineState> swapping with ZeroRestartHotReloadManager.
class MetalBinaryArchiveHotSwapper {
	struct LivePipelineSnapshot {
		uint64_t generationId = 0u;
		std::vector<std::pair<std::string, id<MTLComputePipelineState>>> sortedPipelines{};

		[[nodiscard]] id<MTLComputePipelineState> find( std::string_view kernelName ) const noexcept {
			auto it = std::lower_bound(
				sortedPipelines.begin(), sortedPipelines.end(), kernelName,
				[]( const auto& entry, std::string_view key ) { return entry.first < key; } );
			if ( it != sortedPipelines.end() && it->first == kernelName )
				return it->second;
			return nil;
		}
	};

	id<MTLDevice> device_ = nil;
	ZeroRestartHotReloadManager* manager_ = nullptr;
	mutable std::mutex mutex_{};
	std::deque<std::unique_ptr<LivePipelineSnapshot>> history_{};
	// Retired snapshots stay alive until configure()/destruction so lock-free activePipeline() readers never race.
	std::vector<std::unique_ptr<LivePipelineSnapshot>> retired_{};
	std::atomic<const LivePipelineSnapshot*> activeSnapshot_{ nullptr };
	uint32_t maxHistoryDepth_ = 16u;
	std::atomic<bool> enabled_{ true };

public:
	MetalBinaryArchiveHotSwapper() = default;

	void configure( id<MTLDevice> device, ZeroRestartHotReloadManager* manager,
					const OrraDagFrontierConfig& cfg ) {
		std::lock_guard<std::mutex> lock( mutex_ );
		device_ = device;
		manager_ = manager;
		enabled_.store( cfg.enabled && cfg.enableHotReloadMetalArchive, std::memory_order_release );
		maxHistoryDepth_ = std::max<uint32_t>( 2u, cfg.hotReloadRollbackHistoryDepth );
		activeSnapshot_.store( nullptr, std::memory_order_release );
		history_.clear();
		retired_.clear();
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_.load( std::memory_order_acquire ); }

	[[nodiscard]] DagResult<HotReloadTransaction>
	hotSwapComputeLibrary( id<MTLLibrary> library, const std::vector<std::string>& kernelNames,
						   const std::unordered_map<std::string, Digest256>& shaderDigests,
						   const std::filesystem::path& archiveOutPath, ShaderArchiveDelta* outDelta = nullptr ) {
		id<MTLDevice> dev = nil;
		ZeroRestartHotReloadManager* mgr = nullptr;
		bool isSwapEnabled = false;
		{
			std::lock_guard<std::mutex> lock( mutex_ );
			dev = device_;
			mgr = manager_;
			isSwapEnabled = enabled_.load( std::memory_order_acquire );
		}
		if ( !isSwapEnabled || ( mgr != nullptr && !mgr->isMetalArchiveHotReloadEnabled() ) ) {
			return dagOk<HotReloadTransaction>( HotReloadTransaction{} );
		}
		if ( dev == nil || library == nil || mgr == nullptr ) {
			return dagErr<HotReloadTransaction>( DagStatus::InvalidArgument, "MetalBinaryArchiveHotSwapper",
												 "device, library, and hot-reload manager must be non-null" );
		}

		@autoreleasepool {
			MTLBinaryArchiveDescriptor* archDesc = [MTLBinaryArchiveDescriptor new];
			archDesc.url = nil;
			NSError* err = nil;
			id<MTLBinaryArchive> archive = [dev newBinaryArchiveWithDescriptor:archDesc error:&err];
			if ( archive == nil ) {
				return dagErr<HotReloadTransaction>(
					DagStatus::ExecutionFailed, "MTLBinaryArchive",
					( err != nil && err.localizedDescription != nil )
						? std::string( [err.localizedDescription UTF8String] )
						: "failed to create writable MTLBinaryArchive" );
			}

			std::unordered_map<std::string, id<MTLComputePipelineState>> builtPipelines;
			builtPipelines.reserve( kernelNames.size() );
			for ( const std::string& kName : kernelNames ) {
				NSString* nsName = [NSString stringWithUTF8String:kName.c_str()];
				id<MTLFunction> fn = [library newFunctionWithName:nsName];
				if ( fn == nil ) {
					return dagErr<HotReloadTransaction>( DagStatus::ValidationFailed, kName,
														 "Metal compute kernel missing from library" );
				}
				MTLComputePipelineDescriptor* cpd = [MTLComputePipelineDescriptor new];
				cpd.computeFunction = fn;
				NSError* archErr = nil;
				if ( ![archive addComputePipelineFunctionsWithDescriptor:cpd error:&archErr] ) {
					return dagErr<HotReloadTransaction>(
						DagStatus::ExecutionFailed, kName,
						( archErr != nil && archErr.localizedDescription != nil )
							? std::string( [archErr.localizedDescription UTF8String] )
							: "failed adding kernel to MTLBinaryArchive" );
				}
				cpd.binaryArchives = @[ archive ];
				NSError* psoErr = nil;
				id<MTLComputePipelineState> pso = [dev newComputePipelineStateWithDescriptor:cpd
																					 options:MTLPipelineOptionNone
																				  reflection:nil
																					   error:&psoErr];
				if ( pso == nil ) {
					return dagErr<HotReloadTransaction>(
						DagStatus::ExecutionFailed, kName,
						( psoErr != nil && psoErr.localizedDescription != nil )
							? std::string( [psoErr.localizedDescription UTF8String] )
							: "failed compiling Metal compute PSO" );
				}
				builtPipelines.emplace( kName, pso );
			}

			// Lock hierarchy: MetalBinaryArchiveHotSwapper::mutex_ -> ZeroRestartHotReloadManager::mutex_.
			// Holding mutex_ across serialization, applyMetalArchiveDelta, and history_ push guarantees
			// concurrent swaps can never invert generation ordering between manager_ and history_.
			std::lock_guard<std::mutex> lock( mutex_ );
			if ( !enabled_.load( std::memory_order_acquire ) ||
				 ( manager_ != nullptr && !manager_->isMetalArchiveHotReloadEnabled() ) ) {
				return dagOk<HotReloadTransaction>( HotReloadTransaction{} );
			}
			if ( manager_ == nullptr || manager_ != mgr ) {
				return dagErr<HotReloadTransaction>( DagStatus::InvalidArgument, "MetalBinaryArchiveHotSwapper",
													 "hot-reload manager reconfigured during swap" );
			}
			if ( !archiveOutPath.empty() ) {
				std::error_code ec;
				if ( archiveOutPath.has_parent_path() )
					std::filesystem::create_directories( archiveOutPath.parent_path(), ec );
				NSURL* outUrl = [NSURL fileURLWithPath:[NSString stringWithUTF8String:archiveOutPath.c_str()]];
				NSError* serErr = nil;
				if ( ![archive serializeToURL:outUrl error:&serErr] ) {
					return dagErr<HotReloadTransaction>(
						DagStatus::IoError, archiveOutPath.string(),
						( serErr != nil && serErr.localizedDescription != nil )
							? std::string( [serErr.localizedDescription UTF8String] )
							: "MTLBinaryArchive serializeToURL failed" );
				}
			}

			auto txRes = manager_->applyMetalArchiveDelta( archiveOutPath, shaderDigests, outDelta );
			if ( !txRes )
				return txRes;

			auto snap = std::make_unique<LivePipelineSnapshot>();
			snap->generationId = txRes.value().generationId;
			snap->sortedPipelines.reserve( builtPipelines.size() );
			for ( auto& kv : builtPipelines )
				snap->sortedPipelines.emplace_back( kv.first, kv.second );
			std::sort( snap->sortedPipelines.begin(), snap->sortedPipelines.end(),
					   []( const auto& a, const auto& b ) { return a.first < b.first; } );
			const LivePipelineSnapshot* livePtr = snap.get();
			history_.push_back( std::move( snap ) );
			activeSnapshot_.store( livePtr, std::memory_order_release );
			while ( history_.size() > maxHistoryDepth_ ) {
				retired_.push_back( std::move( history_.front() ) );
				history_.pop_front();
			}
			return txRes;
		}
	}

	[[nodiscard]] DagResult<HotReloadTransaction> rollback() {
		std::lock_guard<std::mutex> lock( mutex_ );
		if ( !enabled_.load( std::memory_order_acquire ) ||
			 ( manager_ != nullptr && !manager_->isMetalArchiveHotReloadEnabled() ) ) {
			return dagOk<HotReloadTransaction>( HotReloadTransaction{} );
		}
		if ( manager_ == nullptr ) {
			return dagErr<HotReloadTransaction>( DagStatus::InvalidArgument, "MetalBinaryArchiveHotSwapper",
												 "manager is null" );
		}
		if ( history_.size() < 2u ) {
			return dagErr<HotReloadTransaction>( DagStatus::VersionNotFound, "MetalBinaryArchiveHotSwapper",
												 "no previous Metal pipeline snapshot available" );
		}
		auto txRes = manager_->rollbackMetalArchive();
		if ( !txRes )
			return txRes;
		retired_.push_back( std::move( history_.back() ) );
		history_.pop_back();
		activeSnapshot_.store( history_.back().get(), std::memory_order_release );
		return txRes;
	}

	// Lock-free, zero-allocation hot-path lookup (sorted binary search on string_view).
	[[nodiscard]] id<MTLComputePipelineState> activePipeline( std::string_view kernelName ) const noexcept {
		const LivePipelineSnapshot* snap = activeSnapshot_.load( std::memory_order_acquire );
		return snap ? snap->find( kernelName ) : nil;
	}
};
#endif

// ============================================================================
// 4. Shared Remote CAS Protocol (Pluggable Transport + LAN Shared Dir +
//    LZFSE Wire Compression + SHA-256 Verify + Speculative Pre-Warmer)
// ============================================================================

class IRemoteCasTransport {
public:
	virtual ~IRemoteCasTransport() = default;

	[[nodiscard]] virtual DagResult<bool> existsRemote( const Digest256& digest, uint32_t timeoutMs ) = 0;

	[[nodiscard]] virtual DagResult<std::vector<uint8_t>> fetchFrame( const Digest256& digest,
																	  uint32_t timeoutMs ) = 0;

	// Returns true if uploaded freshly, false if already existed remotely (deduplicated).
	[[nodiscard]] virtual DagResult<bool> uploadFrame( const Digest256& digest,
													   std::span<const uint8_t> wireFrame,
													   uint32_t timeoutMs ) = 0;
};

class SharedDirRemoteCasTransport final : public IRemoteCasTransport {
	std::filesystem::path remoteRoot_{};

	struct TimedFlockGuard {
		int fd = -1;

		TimedFlockGuard() = default;
		explicit TimedFlockGuard( int f ) noexcept : fd( f ) {}
		TimedFlockGuard( const TimedFlockGuard& ) = delete;
		TimedFlockGuard& operator=( const TimedFlockGuard& ) = delete;
		TimedFlockGuard( TimedFlockGuard&& o ) noexcept : fd( o.fd ) { o.fd = -1; }
		TimedFlockGuard& operator=( TimedFlockGuard&& o ) noexcept {
			if ( this != &o ) {
				release();
				fd = o.fd;
				o.fd = -1;
			}
			return *this;
		}
		~TimedFlockGuard() noexcept { release(); }

		void release() noexcept {
			if ( fd >= 0 ) {
				(void)::flock( fd, LOCK_UN );
				::close( fd );
				fd = -1;
			}
		}

		[[nodiscard]] static DagResult<TimedFlockGuard>
		acquire( const std::filesystem::path& path, bool exclusive, uint32_t timeoutMs ) {
			std::error_code ec;
			if ( path.has_parent_path() )
				std::filesystem::create_directories( path.parent_path(), ec );
			const int fd = ::open( path.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0644 );
			if ( fd < 0 ) {
				return dagErr<TimedFlockGuard>( DagStatus::IoError, path.string(),
												std::string( "open(lock) failed: " ) + std::strerror( errno ) );
			}
			const int op = ( exclusive ? LOCK_EX : LOCK_SH ) | LOCK_NB;
			const uint64_t deadlineNs =
				detail::monotonicNowNs() + static_cast<uint64_t>( timeoutMs ) * 1000000ull;
			for ( ;; ) {
				if ( ::flock( fd, op ) == 0 ) {
					return dagOk<TimedFlockGuard>( TimedFlockGuard( fd ) );
				}
				const int err = errno;
				if ( err == EINTR )
					continue;
				if ( err != EWOULDBLOCK && err != EAGAIN ) {
					::close( fd );
					return dagErr<TimedFlockGuard>( DagStatus::IoError, path.string(),
													std::string( "flock failed: " ) + std::strerror( err ) );
				}
				const uint64_t nowNs = detail::monotonicNowNs();
				if ( nowNs >= deadlineNs ) {
					::close( fd );
					return dagErr<TimedFlockGuard>(
						DagStatus::ProcessTimeout, path.string(),
						"timed out acquiring shared-dir remote CAS lock after " + std::to_string( timeoutMs ) +
							" ms" );
				}
				const uint64_t remainNs = deadlineNs - nowNs;
				const uint64_t sleepNs = std::min<uint64_t>( remainNs, 1000000ull );
				std::this_thread::sleep_for( std::chrono::nanoseconds( sleepNs ) );
			}
		}
	};

	[[nodiscard]] std::filesystem::path lockPath() const {
		return ( remoteRoot_ / ".orra_remote_cas.lock" ).lexically_normal();
	}

public:
	explicit SharedDirRemoteCasTransport( std::filesystem::path remoteRoot )
		: remoteRoot_( std::move( remoteRoot ) ) {}

	[[nodiscard]] const std::filesystem::path& root() const noexcept { return remoteRoot_; }

	[[nodiscard]] std::filesystem::path framePathFor( const Digest256& digest ) const {
		const std::string hex = digest.toHex();
		return remoteRoot_ / "frames" / hex.substr( 0u, 2u ) / hex.substr( 2u, 2u ) / ( hex + ".rcas" );
	}

	[[nodiscard]] DagResult<bool> existsRemote( const Digest256& digest, uint32_t /*timeoutMs*/ ) override {
		if ( digest.isZero() )
			return dagOk<bool>( false );
		struct stat st{};
		const std::filesystem::path p = framePathFor( digest );
		return dagOk<bool>( ::stat( p.c_str(), &st ) == 0 && S_ISREG( st.st_mode ) );
	}

	[[nodiscard]] DagResult<std::vector<uint8_t>> fetchFrame( const Digest256& digest,
															  uint32_t timeoutMs ) override {
		auto lk = TimedFlockGuard::acquire( lockPath(), false, timeoutMs );
		if ( !lk )
			return dagErr<std::vector<uint8_t>>( std::move( lk ).error() );

		const std::filesystem::path p = framePathFor( digest );
		struct stat st{};
		if ( ::stat( p.c_str(), &st ) != 0 || !S_ISREG( st.st_mode ) ) {
			return dagErr<std::vector<uint8_t>>( DagStatus::NodeNotFound, p.string(),
												 "remote CAS frame not found" );
		}
		return detail::readFileBytes( p );
	}

	[[nodiscard]] DagResult<bool> uploadFrame( const Digest256& digest, std::span<const uint8_t> wireFrame,
											   uint32_t timeoutMs ) override {
		auto lk = TimedFlockGuard::acquire( lockPath(), true, timeoutMs );
		if ( !lk )
			return dagErr<bool>( std::move( lk ).error() );

		const std::filesystem::path dst = framePathFor( digest );
		struct stat st{};
		if ( ::stat( dst.c_str(), &st ) == 0 && S_ISREG( st.st_mode ) )
			return dagOk<bool>( false );

		auto pub = detail::atomicCreateBytesExclusive( dst, wireFrame, 0444u, false );
		if ( !pub ) {
			if ( pub.error().status == DagStatus::VersionAlreadyExists )
				return dagOk<bool>( false );
			return dagErr<bool>( std::move( pub ).error() );
		}
		return dagOk<bool>( true );
	}
};

class SharedRemoteCasClient {
	OrraDagFrontierConfig cfg_{};
	bool enabled_ = true;
	ContentAddressedStore* localCas_ = nullptr;
	std::shared_ptr<IRemoteCasTransport> transport_{};

	std::atomic<uint64_t> remoteHits_{ 0u };
	std::atomic<uint64_t> remoteMisses_{ 0u };
	std::atomic<uint64_t> remoteUploads_{ 0u };
	std::atomic<uint64_t> bytesFetched_{ 0u };
	std::atomic<uint64_t> bytesUploaded_{ 0u };
	std::atomic<uint64_t> dedupSavedBytes_{ 0u };
	std::atomic<uint64_t> corruptRejected_{ 0u };
	std::atomic<uint64_t> prefetchedCount_{ 0u };

	mutable std::mutex prefetchThreadMutex_{};
	std::thread prefetchThread_{};

public:
	SharedRemoteCasClient() = default;
	SharedRemoteCasClient( const SharedRemoteCasClient& ) = delete;
	SharedRemoteCasClient& operator=( const SharedRemoteCasClient& ) = delete;
	SharedRemoteCasClient( SharedRemoteCasClient&& ) = delete;
	SharedRemoteCasClient& operator=( SharedRemoteCasClient&& ) = delete;

	~SharedRemoteCasClient() noexcept { waitForPrefetch(); }

	void configure( const OrraDagFrontierConfig& cfg, ContentAddressedStore* localCas,
					std::shared_ptr<IRemoteCasTransport> transport ) {
		std::lock_guard<std::mutex> lock( prefetchThreadMutex_ );
		if ( prefetchThread_.joinable() )
			prefetchThread_.join();
		if ( !cfg.enabled ) {
			enabled_ = false;
			localCas_ = nullptr;
			transport_.reset();
			return;
		}
		cfg_ = cfg;
		enabled_ = true;
		localCas_ = localCas;
		transport_ = std::move( transport );
	}

	[[nodiscard]] bool isEnabled() const noexcept {
		std::lock_guard<std::mutex> lock( prefetchThreadMutex_ );
		return enabled_;
	}

	void resetStats() noexcept {
		remoteHits_.store( 0u, std::memory_order_relaxed );
		remoteMisses_.store( 0u, std::memory_order_relaxed );
		remoteUploads_.store( 0u, std::memory_order_relaxed );
		bytesFetched_.store( 0u, std::memory_order_relaxed );
		bytesUploaded_.store( 0u, std::memory_order_relaxed );
		dedupSavedBytes_.store( 0u, std::memory_order_relaxed );
		corruptRejected_.store( 0u, std::memory_order_relaxed );
		prefetchedCount_.store( 0u, std::memory_order_relaxed );
	}

	[[nodiscard]] RemoteCasStats stats() const noexcept {
		RemoteCasStats s{};
		s.remoteHits = remoteHits_.load( std::memory_order_acquire );
		s.remoteMisses = remoteMisses_.load( std::memory_order_acquire );
		s.remoteUploads = remoteUploads_.load( std::memory_order_acquire );
		s.bytesFetched = bytesFetched_.load( std::memory_order_acquire );
		s.bytesUploaded = bytesUploaded_.load( std::memory_order_acquire );
		s.dedupSavedBytes = dedupSavedBytes_.load( std::memory_order_acquire );
		s.corruptRejected = corruptRejected_.load( std::memory_order_acquire );
		s.prefetchedCount = prefetchedCount_.load( std::memory_order_acquire );
		return s;
	}

	[[nodiscard]] DagResult<bool> uploadBlob( const Digest256& digest ) {
		if ( !enabled_ || !cfg_.enableRemoteCas )
			return dagOk<bool>( false );
		if ( localCas_ == nullptr || !transport_ ) {
			return dagErr<bool>( DagStatus::InvalidArgument, "SharedRemoteCasClient",
								 "local CAS and remote transport must be configured" );
		}

		const std::filesystem::path localBlobPath = localCas_->pathForBlob( digest );
		auto bytesRes = detail::readFileBytes( localBlobPath );
		if ( !bytesRes )
			return dagErr<bool>( std::move( bytesRes ).error() );
		const auto& payload = bytesRes.value();

		if ( payload.size() > cfg_.remoteCasMaxBlobBytes ) {
			return dagErr<bool>( DagStatus::ConfigError, digest.toHex(),
								 "blob exceeds remote_cas_max_blob_bytes limit" );
		}
		if ( Sha256::hashBytes( payload ) != digest ) {
			corruptRejected_.fetch_add( 1u, std::memory_order_relaxed );
			return dagErr<bool>( DagStatus::CasCorrupt, localBlobPath.string(),
								 "refusing to upload corrupt local CAS blob" );
		}

		auto existsRes = transport_->existsRemote( digest, cfg_.remoteCasTimeoutMs );
		if ( existsRes && existsRes.value() ) {
			dedupSavedBytes_.fetch_add( static_cast<uint64_t>( payload.size() ), std::memory_order_relaxed );
			return dagOk<bool>( false );
		}

		auto frameRes = frontier_detail::encodeRemoteCasWireFrame(
			payload, digest, cfg_.enableRemoteCasLzfse, cfg_.remoteCasMinCompressBytes,
			cfg_.remoteCasMaxBlobBytes );
		if ( !frameRes )
			return dagErr<bool>( std::move( frameRes ).error() );
		const auto& frame = frameRes.value();

		auto upRes = transport_->uploadFrame( digest, frame, cfg_.remoteCasTimeoutMs );
		if ( !upRes )
			return upRes;

		if ( upRes.value() ) {
			remoteUploads_.fetch_add( 1u, std::memory_order_relaxed );
			bytesUploaded_.fetch_add( static_cast<uint64_t>( frame.size() ), std::memory_order_relaxed );
			if ( payload.size() > frame.size() ) {
				dedupSavedBytes_.fetch_add( static_cast<uint64_t>( payload.size() - frame.size() ),
											std::memory_order_relaxed );
			}
		} else {
			dedupSavedBytes_.fetch_add( static_cast<uint64_t>( payload.size() ), std::memory_order_relaxed );
		}
		return upRes;
	}

	[[nodiscard]] DagResult<Digest256> uploadBytes( std::span<const uint8_t> bytes ) {
		if ( !enabled_ )
			return dagOk<Digest256>( Digest256{} );
		if ( localCas_ == nullptr ) {
			return dagErr<Digest256>( DagStatus::InvalidArgument, "SharedRemoteCasClient",
									  "local CAS must be configured" );
		}
		if ( bytes.size() > cfg_.remoteCasMaxBlobBytes ) {
			return dagErr<Digest256>( DagStatus::ConfigError, "uploadBytes",
									  "payload exceeds remote_cas_max_blob_bytes limit" );
		}
		auto putLocal = localCas_->putBytes( bytes );
		if ( !putLocal )
			return putLocal;
		if ( cfg_.enableRemoteCas && transport_ ) {
			auto up = uploadBlob( putLocal.value() );
			if ( !up )
				return dagErr<Digest256>( std::move( up ).error() );
		}
		return putLocal;
	}

	[[nodiscard]] DagResult<bool> fetchBlobToLocal( const Digest256& digest, bool isPrefetch = false ) {
		if ( !enabled_ || !cfg_.enableRemoteCas )
			return dagOk<bool>( false );
		if ( localCas_ == nullptr || !transport_ ) {
			return dagErr<bool>( DagStatus::InvalidArgument, "SharedRemoteCasClient",
								 "local CAS and remote transport must be configured" );
		}

		if ( localCas_->hasBlob( digest ) && bool( localCas_->verifyBlob( digest ) ) ) {
			return dagOk<bool>( true );
		}

		auto frameRes = transport_->fetchFrame( digest, cfg_.remoteCasTimeoutMs );
		if ( !frameRes ) {
			if ( frameRes.error().status == DagStatus::NodeNotFound )
				remoteMisses_.fetch_add( 1u, std::memory_order_relaxed );
			return dagErr<bool>( std::move( frameRes ).error() );
		}

		const auto& frame = frameRes.value();
		auto decodedRes =
			frontier_detail::decodeRemoteCasWireFrame( frame, digest, cfg_.remoteCasMaxBlobBytes );
		if ( !decodedRes ) {
			if ( decodedRes.error().status == DagStatus::CasCorrupt )
				corruptRejected_.fetch_add( 1u, std::memory_order_relaxed );
			return dagErr<bool>( std::move( decodedRes ).error() );
		}

		auto putLocal = localCas_->putBytes( decodedRes.value() );
		if ( !putLocal )
			return dagErr<bool>( std::move( putLocal ).error() );

		remoteHits_.fetch_add( 1u, std::memory_order_relaxed );
		bytesFetched_.fetch_add( static_cast<uint64_t>( frame.size() ), std::memory_order_relaxed );
		if ( isPrefetch )
			prefetchedCount_.fetch_add( 1u, std::memory_order_relaxed );
		return dagOk<bool>( true );
	}

	[[nodiscard]] DagResult<std::vector<uint8_t>> fetchBytes( const Digest256& digest ) {
		if ( !enabled_ )
			return dagOk<std::vector<uint8_t>>( std::vector<uint8_t>{} );
		if ( localCas_ == nullptr ) {
			return dagErr<std::vector<uint8_t>>( DagStatus::InvalidArgument, "SharedRemoteCasClient",
												 "local CAS must be configured" );
		}

		if ( !localCas_->hasBlob( digest ) || !bool( localCas_->verifyBlob( digest ) ) ) {
			auto fetched = fetchBlobToLocal( digest, false );
			if ( !fetched )
				return dagErr<std::vector<uint8_t>>( std::move( fetched ).error() );
		}

		auto bytesRes = detail::readFileBytes( localCas_->pathForBlob( digest ) );
		if ( !bytesRes )
			return bytesRes;
		if ( Sha256::hashBytes( bytesRes.value() ) != digest ) {
			corruptRejected_.fetch_add( 1u, std::memory_order_relaxed );
			return dagErr<std::vector<uint8_t>>( DagStatus::CasCorrupt, digest.toHex(),
												 "local CAS blob failed SHA-256 verification after fetch" );
		}
		return bytesRes;
	}

	// Bounded concurrent speculative pre-warmer pulling transitive target dependencies into local CAS.
	[[nodiscard]] DagResult<uint32_t> speculativePrefetch( std::span<const Digest256> transitiveDeps ) {
		if ( !enabled_ || !cfg_.enableRemoteCas || !cfg_.enableRemoteCasPrefetch || transitiveDeps.empty() )
			return dagOk<uint32_t>( 0u );
		if ( localCas_ == nullptr || !transport_ ) {
			return dagErr<uint32_t>( DagStatus::InvalidArgument, "speculativePrefetch",
									 "local CAS and remote transport must be configured" );
		}

		std::vector<Digest256> uniqueBatch;
		const size_t maxCount = std::min<size_t>( transitiveDeps.size(), cfg_.remoteCasPrefetchBatchLimit );
		uniqueBatch.reserve( maxCount );
		std::unordered_set<Digest256, Digest256Hash> seen;
		seen.reserve( maxCount );
		for ( const Digest256& d : transitiveDeps ) {
			if ( uniqueBatch.size() >= maxCount )
				break;
			if ( !d.isZero() && seen.insert( d ).second && !localCas_->hasBlob( d ) )
				uniqueBatch.push_back( d );
		}
		if ( uniqueBatch.empty() )
			return dagOk<uint32_t>( 0u );

		const size_t numWorkers =
			std::max<size_t>( 1u, std::min<size_t>( uniqueBatch.size(), cfg_.remoteCasMaxConcurrency ) );
		std::atomic<size_t> cursor{ 0u };
		std::atomic<uint32_t> pulled{ 0u };

		auto workerFn = [&]() {
			for ( ;; ) {
				const size_t idx = cursor.fetch_add( 1u, std::memory_order_relaxed );
				if ( idx >= uniqueBatch.size() )
					break;
				auto res = fetchBlobToLocal( uniqueBatch[idx], true );
				if ( res && res.value() )
					pulled.fetch_add( 1u, std::memory_order_relaxed );
			}
		};

		if ( numWorkers == 1u ) {
			workerFn();
		} else {
			std::vector<std::thread> workers;
			workers.reserve( numWorkers );
			for ( size_t w = 0u; w < numWorkers; ++w )
				workers.emplace_back( workerFn );
			for ( std::thread& t : workers ) {
				if ( t.joinable() )
					t.join();
			}
		}
		return dagOk<uint32_t>( pulled.load( std::memory_order_acquire ) );
	}

	void speculativePrefetchAsync( std::vector<Digest256> transitiveDeps ) {
		// Serialize joining any in-flight prefetch thread and spawning the next thread under one lock
		// so concurrent callers can never overwrite a joinable std::thread (preventing std::terminate).
		std::lock_guard<std::mutex> lock( prefetchThreadMutex_ );
		if ( !enabled_ || !cfg_.enableRemoteCas || !cfg_.enableRemoteCasPrefetch || transitiveDeps.empty() )
			return;
		if ( prefetchThread_.joinable() )
			prefetchThread_.join();
		prefetchThread_ = std::thread(
			[this, deps = std::move( transitiveDeps )]() { (void)speculativePrefetch( deps ); } );
	}

	void waitForPrefetch() noexcept {
		std::lock_guard<std::mutex> lock( prefetchThreadMutex_ );
		if ( prefetchThread_.joinable() )
			prefetchThread_.join();
	}
};

// ============================================================================
// 5. Automated O(log N) OrraDag Bisect Regression Pinpointing Engine
// ============================================================================

class OrraDagBisectEngine {
	OrraDagFrontierConfig cfg_{};
	bool enabled_ = true;

public:
	using BisectEvaluator = std::function<DagResult<BisectRevisionMetrics>( size_t index,
																			const std::string& revisionId )>;

	OrraDagBisectEngine() = default;

	void configure( const OrraDagFrontierConfig& cfg ) {
		if ( !cfg.enabled ) {
			enabled_ = false;
			return;
		}
		cfg_ = cfg;
		enabled_ = true;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }

	[[nodiscard]] static DagResult<engine::fx::Unit> validateGateFinite( const BisectMetricGate& gate ) {
		if ( !std::isfinite( gate.maxLatencyRegressionPct ) || gate.maxLatencyRegressionPct < 0.0 ) {
			return dagErr<engine::fx::Unit>( DagStatus::ValidationFailed, "BisectMetricGate",
											 "maxLatencyRegressionPct must be finite and >= 0" );
		}
		if ( !std::isfinite( gate.welchAlpha ) || gate.welchAlpha <= 0.0 || gate.welchAlpha >= 1.0 ) {
			return dagErr<engine::fx::Unit>( DagStatus::ValidationFailed, "BisectMetricGate",
											 "welchAlpha must be finite and in (0, 1)" );
		}
		if ( !std::isfinite( gate.maxFlipRegression ) || gate.maxFlipRegression < 0.0 ) {
			return dagErr<engine::fx::Unit>( DagStatus::ValidationFailed, "BisectMetricGate",
											 "maxFlipRegression must be finite and >= 0" );
		}
		if ( gate.maxVramRegressionBytes < 0 ) {
			return dagErr<engine::fx::Unit>( DagStatus::ValidationFailed, "BisectMetricGate",
											 "maxVramRegressionBytes must be >= 0" );
		}
		return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] static DagResult<engine::fx::Unit>
	validateMetricsFinite( const BisectRevisionMetrics& m, std::string_view role ) {
		const std::string ctx = m.revisionId.empty() ? std::string( role ) : m.revisionId;
		if ( !std::isfinite( m.flipError ) || m.flipError < 0.0 ) {
			return dagErr<engine::fx::Unit>( DagStatus::ValidationFailed, ctx,
											 "non-finite or negative FLIP error measurement rejected" );
		}
		if ( m.vramBytes > static_cast<uint64_t>( std::numeric_limits<int64_t>::max() ) ) {
			return dagErr<engine::fx::Unit>( DagStatus::ValidationFailed, ctx,
											 "vramBytes exceeds representable signed delta range" );
		}
		for ( size_t i = 0u; i < m.latencySamplesMs.size(); ++i ) {
			if ( !std::isfinite( m.latencySamplesMs[i] ) || m.latencySamplesMs[i] < 0.0 ) {
				return dagErr<engine::fx::Unit>( DagStatus::ValidationFailed, ctx,
												 "non-finite or negative latency sample #" + std::to_string( i ) +
													 " rejected" );
			}
		}
		return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] static DagResult<BisectRevisionVerdict>
	evaluateAgainstBaseline( size_t revisionIndex, const BisectRevisionMetrics& baseline,
							 const BisectRevisionMetrics& candidate, const BisectMetricGate& gate ) {
		if ( auto gv = validateGateFinite( gate ); !gv )
			return dagErr<BisectRevisionVerdict>( std::move( gv ).error() );
		if ( auto bv = validateMetricsFinite( baseline, "baseline" ); !bv )
			return dagErr<BisectRevisionVerdict>( std::move( bv ).error() );
		if ( auto cv = validateMetricsFinite( candidate, "candidate" ); !cv )
			return dagErr<BisectRevisionVerdict>( std::move( cv ).error() );

		const uint32_t minReq = std::max<uint32_t>( 2u, gate.minSamplesPerRevision );
		if ( baseline.latencySamplesMs.size() < minReq || candidate.latencySamplesMs.size() < minReq ) {
			return dagErr<BisectRevisionVerdict>(
				DagStatus::InvalidArgument, candidate.revisionId,
				"insufficient latency samples for Welch t-test (required >= " + std::to_string( minReq ) + ")" );
		}

		AbComparisonResult ab{};
		OrraAbComparator::evaluateTimings( baseline.latencySamplesMs, candidate.latencySamplesMs,
										   baseline.vramBytes, candidate.vramBytes, 0u, 0u,
										   gate.maxLatencyRegressionPct, gate.welchAlpha, true, false, ab );

		const double flipDelta = candidate.flipError - baseline.flipError;
		if ( !std::isfinite( ab.statsB.meanMs ) || !std::isfinite( ab.statsB.stddevMs ) ||
			 !std::isfinite( ab.deltaPct ) || !std::isfinite( ab.welchPValue ) || !std::isfinite( flipDelta ) ) {
			return dagErr<BisectRevisionVerdict>( DagStatus::ValidationFailed, candidate.revisionId,
												  "non-finite statistical comparison output rejected" );
		}

		BisectRevisionVerdict verdict{};
		verdict.revisionIndex = revisionIndex;
		verdict.revisionId = candidate.revisionId;
		verdict.meanMs = ab.statsB.meanMs;
		verdict.stddevMs = ab.statsB.stddevMs;
		verdict.latencyDeltaPct = ab.deltaPct;
		verdict.welchT = ab.welchT;
		verdict.welchDf = ab.welchDf;
		verdict.welchPValue = ab.welchPValue;
		verdict.vramDeltaBytes =
			static_cast<int64_t>( candidate.vramBytes ) - static_cast<int64_t>( baseline.vramBytes );
		verdict.flipDelta = flipDelta;
		verdict.canaryFailures = candidate.canaryFailures;
		verdict.oslValidationErrors = candidate.oslValidationErrors;

		verdict.latencyRegressed = ( ab.deltaPct > gate.maxLatencyRegressionPct ) && ( ab.welchT > 0.0 ) &&
								   ( ab.welchPValue < gate.welchAlpha );
		verdict.vramRegressed = ( verdict.vramDeltaBytes > gate.maxVramRegressionBytes );
		verdict.flipRegressed = ( verdict.flipDelta > gate.maxFlipRegression );
		verdict.canaryFailed = gate.requireZeroCanaryFailures &&
							   ( candidate.canaryFailures > 0u || candidate.oslValidationErrors > 0u );
		verdict.isBad =
			verdict.latencyRegressed || verdict.vramRegressed || verdict.flipRegressed || verdict.canaryFailed;

		return dagOk<BisectRevisionVerdict>( std::move( verdict ) );
	}

	// O(log N) binary search across [1 .. N-1] given a pre-evaluated baseline at index 0.
	[[nodiscard]] DagResult<BisectReport>
	bisectWithBaseline( const std::vector<std::string>& revisionIds,
						const BisectRevisionMetrics& baselineMetrics, const BisectEvaluator& evaluator,
						std::optional<BisectMetricGate> gateOverride = std::nullopt,
						uint32_t initialEvaluationsRun = 0u ) const {
		if ( !enabled_ )
			return dagOk<BisectReport>( BisectReport{} );
		if ( revisionIds.empty() || !evaluator ) {
			return dagErr<BisectReport>( DagStatus::InvalidArgument, "OrraDagBisectEngine",
										 "revisionIds and evaluator must be non-empty" );
		}

		const BisectMetricGate gate = gateOverride.has_value() ? *gateOverride : cfg_.toBisectGate();
		if ( auto gv = validateGateFinite( gate ); !gv )
			return dagErr<BisectReport>( std::move( gv ).error() );
		if ( auto bv = validateMetricsFinite( baselineMetrics, "baseline" ); !bv )
			return dagErr<BisectReport>( std::move( bv ).error() );
		const uint32_t minReq = std::max<uint32_t>( 2u, gate.minSamplesPerRevision );
		if ( baselineMetrics.latencySamplesMs.size() < minReq ) {
			return dagErr<BisectReport>( DagStatus::InvalidArgument, "OrraDagBisectEngine",
										 "baseline has fewer latency samples than bisect_min_samples" );
		}

		const AbSummaryStats baseSummary =
			detail::summarizeSamples( baselineMetrics.latencySamplesMs, baselineMetrics.vramBytes, 0u );

		BisectReport report{};
		report.totalCommits = revisionIds.size();
		report.evaluationsRun = initialEvaluationsRun;
		report.baselineMeanMs = baseSummary.meanMs;

		// If the baseline itself fails canary/OSL gate, pinpoint index 0 immediately.
		if ( gate.requireZeroCanaryFailures &&
			 ( baselineMetrics.canaryFailures > 0u || baselineMetrics.oslValidationErrors > 0u ) ) {
			report.foundRegression = true;
			report.firstBadIndex = 0u;
			report.firstBadRevisionId = revisionIds[0];
			report.firstBadMeanMs = baseSummary.meanMs;
			report.pValue = 1.0;
			report.flipDelta = 0.0;
			report.vramDeltaBytes = 0;
			return dagOk<BisectReport>( std::move( report ) );
		}

		if ( revisionIds.size() <= 1u )
			return dagOk<BisectReport>( std::move( report ) );

		size_t lo = 1u;
		size_t hi = revisionIds.size() - 1u;
		std::optional<BisectRevisionVerdict> bestBad;

		while ( lo <= hi ) {
			if ( report.evaluationsRun >= cfg_.bisectMaxEvaluations ) {
				return dagErr<BisectReport>( DagStatus::ConfigError, "OrraDagBisectEngine",
											 "bisect_max_evaluations cap exceeded" );
			}
			const size_t mid = lo + ( hi - lo ) / 2u;
			auto candRes = evaluator( mid, revisionIds[mid] );
			++report.evaluationsRun;
			if ( !candRes )
				return dagErr<BisectReport>( std::move( candRes ).error() );

			BisectRevisionMetrics cand = std::move( candRes ).value();
			if ( cand.revisionId.empty() )
				cand.revisionId = revisionIds[mid];

			auto verdictRes = evaluateAgainstBaseline( mid, baselineMetrics, cand, gate );
			if ( !verdictRes )
				return dagErr<BisectReport>( std::move( verdictRes ).error() );
			const BisectRevisionVerdict verdict = verdictRes.value();
			report.trace.push_back( verdict );

			if ( verdict.isBad ) {
				bestBad = verdict;
				if ( mid == 0u )
					break;
				hi = mid - 1u;
			} else {
				lo = mid + 1u;
			}
		}

		if ( bestBad.has_value() ) {
			report.foundRegression = true;
			report.firstBadIndex = bestBad->revisionIndex;
			report.firstBadRevisionId = bestBad->revisionId;
			report.firstBadMeanMs = bestBad->meanMs;
			report.pValue = bestBad->welchPValue;
			report.flipDelta = bestBad->flipDelta;
			report.vramDeltaBytes = bestBad->vramDeltaBytes;
		}
		return dagOk<BisectReport>( std::move( report ) );
	}

	// Full O(log N) bisect evaluating revision 0 as baseline + binary search over [1 .. N-1].
	// For N = 64 revisions, executes at most 1 + 6 = 7 evaluations total!
	[[nodiscard]] DagResult<BisectReport>
	bisect( const std::vector<std::string>& revisionIds, const BisectEvaluator& evaluator,
			std::optional<BisectMetricGate> gateOverride = std::nullopt ) const {
		if ( !enabled_ )
			return dagOk<BisectReport>( BisectReport{} );
		if ( revisionIds.empty() || !evaluator ) {
			return dagErr<BisectReport>( DagStatus::InvalidArgument, "OrraDagBisectEngine",
										 "revisionIds and evaluator must be non-empty" );
		}
		if ( cfg_.bisectMaxEvaluations == 0u ) {
			return dagErr<BisectReport>( DagStatus::ConfigError, "OrraDagBisectEngine",
										 "bisect_max_evaluations cap exceeded" );
		}

		auto baseRes = evaluator( 0u, revisionIds[0] );
		if ( !baseRes )
			return dagErr<BisectReport>( std::move( baseRes ).error() );
		BisectRevisionMetrics baseMetrics = std::move( baseRes ).value();
		if ( baseMetrics.revisionId.empty() )
			baseMetrics.revisionId = revisionIds[0];

		return bisectWithBaseline( revisionIds, baseMetrics, evaluator, gateOverride, 1u );
	}
};

} // namespace engine::build
