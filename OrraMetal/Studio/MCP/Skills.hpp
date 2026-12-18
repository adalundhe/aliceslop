#pragma once

#include "Json.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace orra::mcp {

// ============================================================================
// Pure C++20 FIPS 180-4 SHA-256 (zero external crypto dependencies)
// ============================================================================
class Sha256 {
	static constexpr std::array<uint32_t, 64> kRoundK = {
		0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
		0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
		0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
		0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
		0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
		0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
		0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
		0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
	};

	std::array<uint32_t, 8> state_ = {
		0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
		0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u,
	};
	std::array<uint8_t, 64> block_{};
	uint64_t totalBytes_ = 0;
	size_t fill_ = 0;

	static constexpr uint32_t rotr( uint32_t x, uint32_t n ) noexcept {
		return ( x >> n ) | ( x << ( 32u - n ) );
	}

	void transform( const uint8_t* p ) noexcept {
		uint32_t w[64];
		for ( int i = 0; i < 16; ++i ) {
			w[i] = ( static_cast<uint32_t>( p[i * 4] ) << 24u ) |
				   ( static_cast<uint32_t>( p[i * 4 + 1] ) << 16u ) |
				   ( static_cast<uint32_t>( p[i * 4 + 2] ) << 8u ) |
				   static_cast<uint32_t>( p[i * 4 + 3] );
		}
		for ( int i = 16; i < 64; ++i ) {
			uint32_t s0 = rotr( w[i - 15], 7u ) ^ rotr( w[i - 15], 18u ) ^ ( w[i - 15] >> 3u );
			uint32_t s1 = rotr( w[i - 2], 17u ) ^ rotr( w[i - 2], 19u ) ^ ( w[i - 2] >> 10u );
			w[i] = w[i - 16] + s0 + w[i - 7] + s1;
		}
		uint32_t a = state_[0], b = state_[1], c = state_[2], d = state_[3];
		uint32_t e = state_[4], f = state_[5], g = state_[6], h = state_[7];
		for ( int i = 0; i < 64; ++i ) {
			uint32_t S1 = rotr( e, 6u ) ^ rotr( e, 11u ) ^ rotr( e, 25u );
			uint32_t ch = ( e & f ) ^ ( ( ~e ) & g );
			uint32_t t1 = h + S1 + ch + kRoundK[static_cast<size_t>( i )] + w[i];
			uint32_t S0 = rotr( a, 2u ) ^ rotr( a, 13u ) ^ rotr( a, 22u );
			uint32_t maj = ( a & b ) ^ ( a & c ) ^ ( b & c );
			uint32_t t2 = S0 + maj;
			h = g;
			g = f;
			f = e;
			e = d + t1;
			d = c;
			c = b;
			b = a;
			a = t1 + t2;
		}
		state_[0] += a; state_[1] += b; state_[2] += c; state_[3] += d;
		state_[4] += e; state_[5] += f; state_[6] += g; state_[7] += h;
	}

public:
	void update( const uint8_t* data, size_t len ) noexcept {
		totalBytes_ += static_cast<uint64_t>( len );
		size_t offset = 0;
		if ( fill_ > 0 ) {
			size_t take = std::min( len, 64u - fill_ );
			std::memcpy( block_.data() + fill_, data, take );
			fill_ += take;
			offset += take;
			if ( fill_ == 64u ) {
				transform( block_.data() );
				fill_ = 0;
			}
		}
		while ( offset + 64u <= len ) {
			transform( data + offset );
			offset += 64u;
		}
		if ( offset < len ) {
			fill_ = len - offset;
			std::memcpy( block_.data(), data + offset, fill_ );
		}
	}

	[[nodiscard]] std::array<uint8_t, 32> finalize() noexcept {
		uint64_t totalBits = totalBytes_ * 8ull;
		uint8_t pad = 0x80u;
		update( &pad, 1u );
		uint8_t zero = 0x00u;
		while ( fill_ != 56u ) update( &zero, 1u );
		uint8_t lenBuf[8];
		for ( int i = 0; i < 8; ++i ) {
			lenBuf[i] = static_cast<uint8_t>( ( totalBits >> ( ( 7 - i ) * 8 ) ) & 0xFFu );
		}
		// Direct write without incrementing totalBytes_ further:
		std::memcpy( block_.data() + 56u, lenBuf, 8u );
		transform( block_.data() );
		std::array<uint8_t, 32> out{};
		for ( int i = 0; i < 8; ++i ) {
			out[static_cast<size_t>( i * 4 )] = static_cast<uint8_t>( ( state_[static_cast<size_t>( i )] >> 24u ) & 0xFFu );
			out[static_cast<size_t>( i * 4 + 1 )] = static_cast<uint8_t>( ( state_[static_cast<size_t>( i )] >> 16u ) & 0xFFu );
			out[static_cast<size_t>( i * 4 + 2 )] = static_cast<uint8_t>( ( state_[static_cast<size_t>( i )] >> 8u ) & 0xFFu );
			out[static_cast<size_t>( i * 4 + 3 )] = static_cast<uint8_t>( state_[static_cast<size_t>( i )] & 0xFFu );
		}
		return out;
	}

	[[nodiscard]] static std::string hex( const uint8_t* data, size_t len ) {
		Sha256 h;
		h.update( data, len );
		auto digest = h.finalize();
		static constexpr char kHex[] = "0123456789abcdef";
		std::string out;
		out.reserve( 64 );
		for ( uint8_t b : digest ) {
			out.push_back( kHex[( b >> 4u ) & 0x0Fu] );
			out.push_back( kHex[b & 0x0Fu] );
		}
		return out;
	}

	[[nodiscard]] static std::string hex( std::string_view s ) {
		return hex( reinterpret_cast<const uint8_t*>( s.data() ), s.size() );
	}

	[[nodiscard]] static std::string hex( const std::vector<uint8_t>& bytes ) {
		return hex( bytes.data(), bytes.size() );
	}
};

// ============================================================================
// Skill Library (100% parity with Sources/OrraMCP/Skills.swift)
// ============================================================================
struct SkillFile {
	std::string uri;
	std::string path;
	int64_t size = 0;
	std::string digest; // "sha256:<64 hex chars>"
};

struct Skill {
	std::string name;
	std::string description;
	JsonObject frontmatter;
	std::vector<SkillFile> files;

	[[nodiscard]] std::string uri() const { return "skill://" + name + "/SKILL.md"; }

	[[nodiscard]] Json toJson() const {
		std::vector<Json> resources;
		resources.reserve( files.size() );
		for ( const auto& f : files ) {
			resources.push_back( Json::pairs( {
				{ "uri", f.uri },
				{ "digest", f.digest },
				{ "size", Json::integer( f.size ) },
			} ) );
		}
		JsonObject out;
		out.set( "uri", uri() );
		out.set( "frontmatter", Json::object( frontmatter ) );
		out.set( "resources", Json::array( std::move( resources ) ) );
		return Json::object( std::move( out ) );
	}
};

class SkillLibrary {
public:
	static constexpr size_t kFileLimit = 512;
	static constexpr uint64_t kByteLimit = 16ull << 20;

	struct FrontmatterResult {
		std::optional<JsonObject> value;
		std::string error;
	};

	struct FileKind {
		std::string mime;
		std::optional<std::string> text;
	};

private:
	struct CachedDigest {
		int64_t size = 0;
		int64_t mtimeNs = 0;
		std::string digest;
	};

	std::vector<std::string> directories_;
	mutable std::mutex mutex_;
	mutable std::unordered_map<std::string, CachedDigest> digests_;
	mutable std::vector<Skill> found_;
	mutable std::vector<std::string> skipped_;
	mutable std::chrono::steady_clock::time_point scannedAt_{};
	mutable bool scannedOnce_ = false;

	static std::string trimSpaces( std::string_view sv ) {
		size_t s = 0;
		while ( s < sv.size() && ( sv[s] == ' ' || sv[s] == '\t' ) ) ++s;
		size_t e = sv.size();
		while ( e > s && ( sv[e - 1] == ' ' || sv[e - 1] == '\t' ) ) --e;
		return std::string( sv.substr( s, e - s ) );
	}

	static std::string toLowerAscii( std::string_view sv ) {
		std::string out;
		out.reserve( sv.size() );
		for ( unsigned char c : sv ) out.push_back( static_cast<char>( std::tolower( c ) ) );
		return out;
	}

	static bool isValidUtf8Bytes( const uint8_t* data, size_t n ) noexcept {
		size_t i = 0;
		while ( i < n ) {
			uint8_t b0 = data[i];
			if ( b0 < 0x80u ) {
				++i;
			} else if ( ( b0 & 0xE0u ) == 0xC0u ) {
				if ( i + 1 >= n || ( data[i + 1] & 0xC0u ) != 0x80u ) return false;
				uint32_t cp = ( static_cast<uint32_t>( b0 & 0x1Fu ) << 6u ) | ( data[i + 1] & 0x3Fu );
				if ( cp < 0x80u ) return false;
				i += 2;
			} else if ( ( b0 & 0xF0u ) == 0xE0u ) {
				if ( i + 2 >= n || ( data[i + 1] & 0xC0u ) != 0x80u || ( data[i + 2] & 0xC0u ) != 0x80u ) return false;
				uint32_t cp = ( static_cast<uint32_t>( b0 & 0x0Fu ) << 12u ) |
							  ( static_cast<uint32_t>( data[i + 1] & 0x3Fu ) << 6u ) |
							  ( data[i + 2] & 0x3Fu );
				if ( cp < 0x800u || ( cp >= 0xD800u && cp <= 0xDFFFu ) ) return false;
				i += 3;
			} else if ( ( b0 & 0xF8u ) == 0xF0u ) {
				if ( i + 3 >= n || ( data[i + 1] & 0xC0u ) != 0x80u || ( data[i + 2] & 0xC0u ) != 0x80u || ( data[i + 3] & 0xC0u ) != 0x80u ) return false;
				uint32_t cp = ( static_cast<uint32_t>( b0 & 0x07u ) << 18u ) |
							  ( static_cast<uint32_t>( data[i + 1] & 0x3Fu ) << 12u ) |
							  ( static_cast<uint32_t>( data[i + 2] & 0x3Fu ) << 6u ) |
							  ( data[i + 3] & 0x3Fu );
				if ( cp < 0x10000u || cp > 0x10FFFFu ) return false;
				i += 4;
			} else {
				return false;
			}
		}
		return true;
	}

	static size_t utf8CodePointCount( std::string_view s ) noexcept {
		size_t count = 0;
		for ( unsigned char c : s ) {
			if ( ( c & 0xC0u ) != 0x80u ) ++count;
		}
		return count;
	}

	static std::string percentEncodeSegment( std::string_view seg ) {
		static constexpr char kHex[] = "0123456789ABCDEF";
		std::string out;
		out.reserve( seg.size() );
		for ( unsigned char c : seg ) {
			bool unreserved = ( c >= 'A' && c <= 'Z' ) || ( c >= 'a' && c <= 'z' ) ||
							  ( c >= '0' && c <= '9' ) || c == '-' || c == '.' || c == '_' || c == '~';
			if ( unreserved ) {
				out.push_back( static_cast<char>( c ) );
			} else {
				out.push_back( '%' );
				out.push_back( kHex[( c >> 4u ) & 0x0Fu] );
				out.push_back( kHex[c & 0x0Fu] );
			}
		}
		return out;
	}

	static std::optional<std::vector<uint8_t>> readFileBytes( const std::string& path ) {
		std::ifstream ifs( path, std::ios::binary );
		if ( !ifs ) return std::nullopt;
		ifs.seekg( 0, std::ios::end );
		std::streamoff sz = ifs.tellg();
		if ( sz < 0 ) return std::nullopt;
		ifs.seekg( 0, std::ios::beg );
		std::vector<uint8_t> buf( static_cast<size_t>( sz ) );
		if ( sz > 0 && !ifs.read( reinterpret_cast<char*>( buf.data() ), sz ) ) return std::nullopt;
		return buf;
	}

	struct LoadResult {
		std::optional<Skill> skill;
		std::string error;
	};

	LoadResult loadLocked( const std::string& name, const std::string& home ) const {
		namespace fs = std::filesystem;
		if ( !isValidName( name ) ) {
			return { std::nullopt, "the directory name must be 1 to 64 characters of a-z, 0-9 and single hyphens" };
		}
		auto skillMdBytes = readFileBytes( home + "/SKILL.md" );
		if ( !skillMdBytes || !isValidUtf8Bytes( skillMdBytes->data(), skillMdBytes->size() ) ) {
			return { std::nullopt, "SKILL.md is not UTF-8 text" };
		}
		std::string text( reinterpret_cast<const char*>( skillMdBytes->data() ), skillMdBytes->size() );
		auto fm = frontmatter( text );
		if ( !fm.value ) {
			return { std::nullopt, fm.error };
		}
		auto fmName = fm.value->atOrNull( "name" ).stringValue();
		if ( !fmName || *fmName != name ) {
			return { std::nullopt, "frontmatter name must equal the directory name" };
		}
		auto fmDesc = fm.value->atOrNull( "description" ).stringValue();
		size_t descLen = fmDesc ? utf8CodePointCount( *fmDesc ) : 0;
		if ( !fmDesc || descLen < 1 || descLen > 1024 ) {
			return { std::nullopt, "frontmatter description must be 1 to 1024 characters" };
		}

		std::error_code ec;
		fs::path homePath( home );
		std::vector<std::string> relatives;
		for ( fs::recursive_directory_iterator it( homePath, ec ), end; !ec && it != end; it.increment( ec ) ) {
			fs::path rel = fs::relative( it->path(), homePath, ec );
			if ( ec ) continue;
			bool hidden = false;
			for ( const auto& part : rel ) {
				std::string ps = part.string();
				if ( !ps.empty() && ps[0] == '.' ) {
					hidden = true;
					break;
				}
			}
			if ( hidden ) {
				if ( it->is_directory( ec ) ) it.disable_recursion_pending();
				continue;
			}
			auto st = fs::symlink_status( it->path(), ec );
			if ( ec || !fs::is_regular_file( st ) ) continue;
			relatives.push_back( rel.generic_string() );
		}
		if ( relatives.size() > kFileLimit ) {
			return { std::nullopt, "it has more than " + std::to_string( kFileLimit ) + " files" };
		}
		std::sort( relatives.begin(), relatives.end() );

		std::vector<SkillFile> entries;
		entries.reserve( relatives.size() );
		uint64_t total = 0;
		for ( const auto& rel : relatives ) {
			std::string full = home + "/" + rel;
			auto fsize = fs::file_size( full, ec );
			if ( ec ) return { std::nullopt, rel + " cannot be read" };
			auto ftime = fs::last_write_time( full, ec );
			if ( ec ) return { std::nullopt, rel + " cannot be read" };
			int64_t mtimeNs = std::chrono::duration_cast<std::chrono::nanoseconds>( ftime.time_since_epoch() ).count();
			total += fsize;
			if ( total > kByteLimit ) {
				return { std::nullopt, "it is larger than 16 MiB" };
			}
			std::string digest;
			auto dit = digests_.find( full );
			if ( dit != digests_.end() && dit->second.size == static_cast<int64_t>( fsize ) && dit->second.mtimeNs == mtimeNs ) {
				digest = dit->second.digest;
			} else {
				auto bytes = readFileBytes( full );
				if ( !bytes ) return { std::nullopt, rel + " cannot be read" };
				digest = "sha256:" + Sha256::hex( *bytes );
				digests_[full] = CachedDigest{ static_cast<int64_t>( fsize ), mtimeNs, digest };
			}
			// Encode each path segment separately, keeping '/'.
			std::string encoded;
			size_t pos = 0;
			while ( pos <= rel.size() ) {
				size_t slash = rel.find( '/', pos );
				std::string_view seg = ( slash == std::string::npos )
					? std::string_view( rel ).substr( pos )
					: std::string_view( rel ).substr( pos, slash - pos );
				if ( !seg.empty() ) {
					if ( !encoded.empty() ) encoded.push_back( '/' );
					encoded += percentEncodeSegment( seg );
				}
				if ( slash == std::string::npos ) break;
				pos = slash + 1;
			}
			entries.push_back( SkillFile{
				"skill://" + name + "/" + encoded,
				full,
				static_cast<int64_t>( fsize ),
				std::move( digest ),
			} );
		}

		return { Skill{ name, *fmDesc, std::move( *fm.value ), std::move( entries ) }, {} };
	}

	void scanLocked() const {
		namespace fs = std::filesystem;
		std::vector<Skill> loaded;
		std::vector<std::string> problems;
		std::set<std::string> seen;

		for ( const auto& dir : directories_ ) {
			std::error_code ec;
			if ( !fs::is_directory( dir, ec ) ) continue;
			std::vector<std::string> names;
			for ( const auto& entry : fs::directory_iterator( dir, ec ) ) {
				if ( ec ) break;
				std::string n = entry.path().filename().string();
				if ( !n.empty() && n[0] != '.' ) names.push_back( std::move( n ) );
			}
			std::sort( names.begin(), names.end() );
			for ( const auto& name : names ) {
				std::string home = dir + "/" + name;
				if ( !fs::exists( home + "/SKILL.md", ec ) ) continue;
				if ( seen.count( name ) > 0 ) {
					problems.push_back( name + ": a skill of that name was already found in an earlier directory" );
					continue;
				}
				auto res = loadLocked( name, home );
				if ( res.skill ) {
					seen.insert( name );
					loaded.push_back( std::move( *res.skill ) );
				} else {
					problems.push_back( name + ": " + res.error );
				}
			}
		}
		std::sort( loaded.begin(), loaded.end(), []( const Skill& a, const Skill& b ) { return a.name < b.name; } );
		found_ = std::move( loaded );
		skipped_ = std::move( problems );
	}

	void ensureFreshLocked() const {
		auto now = std::chrono::steady_clock::now();
		if ( !scannedOnce_ || std::chrono::duration<double>( now - scannedAt_ ).count() > 1.0 ) {
			scanLocked();
			scannedAt_ = now;
			scannedOnce_ = true;
		}
	}

public:
	explicit SkillLibrary( std::vector<std::string> directories )
		: directories_( std::move( directories ) ) {}

	void invalidate() {
		std::lock_guard<std::mutex> lock( mutex_ );
		scannedOnce_ = false;
	}

	[[nodiscard]] std::vector<Skill> skills() const {
		std::lock_guard<std::mutex> lock( mutex_ );
		ensureFreshLocked();
		return found_;
	}

	[[nodiscard]] std::vector<std::string> problems() const {
		std::lock_guard<std::mutex> lock( mutex_ );
		ensureFreshLocked();
		return skipped_;
	}

	[[nodiscard]] std::optional<Skill> skill( std::string_view uri ) const {
		for ( const auto& s : skills() ) {
			if ( s.uri() == uri ) return s;
		}
		return std::nullopt;
	}

	[[nodiscard]] std::optional<SkillFile> file( std::string_view uri ) const {
		for ( const auto& s : skills() ) {
			for ( const auto& f : s.files ) {
				if ( f.uri == uri ) return f;
			}
		}
		return std::nullopt;
	}

	[[nodiscard]] std::string signature() const {
		auto list = skills();
		std::string out;
		for ( size_t i = 0; i < list.size(); ++i ) {
			if ( i > 0 ) out.push_back( ';' );
			out += list[i].name + ":";
			for ( size_t j = 0; j < list[i].files.size(); ++j ) {
				if ( j > 0 ) out.push_back( ',' );
				out += list[i].files[j].digest;
			}
		}
		return out;
	}

	[[nodiscard]] static bool isValidName( std::string_view name ) noexcept {
		if ( name.empty() || name.size() > 64 ) return false;
		if ( name.front() == '-' || name.back() == '-' ) return false;
		if ( name.find( "--" ) != std::string_view::npos ) return false;
		for ( unsigned char c : name ) {
			if ( !( ( c >= 'a' && c <= 'z' ) || ( c >= '0' && c <= '9' ) || c == '-' ) ) return false;
		}
		return true;
	}

	[[nodiscard]] static FrontmatterResult frontmatter( std::string_view rawText ) {
		std::string normalized;
		normalized.reserve( rawText.size() );
		for ( size_t i = 0; i < rawText.size(); ++i ) {
			if ( rawText[i] == '\r' && i + 1 < rawText.size() && rawText[i + 1] == '\n' ) continue;
			normalized.push_back( rawText[i] );
		}
		std::vector<std::string_view> lines;
		size_t pos = 0;
		while ( true ) {
			size_t nl = normalized.find( '\n', pos );
			if ( nl == std::string::npos ) {
				lines.push_back( std::string_view( normalized ).substr( pos ) );
				break;
			}
			lines.push_back( std::string_view( normalized ).substr( pos, nl - pos ) );
			pos = nl + 1;
		}
		if ( lines.empty() || lines[0] != "---" ) {
			return { std::nullopt, "SKILL.md must begin with a --- frontmatter block" };
		}
		size_t endIdx = 0;
		for ( size_t i = 1; i < lines.size(); ++i ) {
			if ( lines[i] == "---" ) {
				endIdx = i;
				break;
			}
		}
		if ( endIdx == 0 ) {
			return { std::nullopt, "the frontmatter block is not closed with ---" };
		}

		JsonObject out;
		for ( size_t i = 1; i < endIdx; ++i ) {
			std::string_view line = lines[i];
			if ( trimSpaces( line ).empty() || ( !line.empty() && line[0] == '#' ) ) continue;
			size_t colon = line.find( ':' );
			if ( colon == std::string_view::npos || line[0] == ' ' || line[0] == '\t' ) {
				return { std::nullopt, "frontmatter line is not a plain key: value pair: " + std::string( line.substr( 0, 60 ) ) };
			}
			std::string key( line.substr( 0, colon ) );
			bool validKey = !key.empty() && !out.contains( key );
			for ( unsigned char c : key ) {
				if ( !( std::isalnum( c ) || c == '-' || c == '_' ) ) {
					validKey = false;
					break;
				}
			}
			if ( !validKey ) {
				return { std::nullopt, "frontmatter key is not a plain unique name: " + key.substr( 0, 60 ) };
			}
			std::string_view rest = line.substr( colon + 1 );
			if ( !rest.empty() && rest[0] != ' ' ) {
				return { std::nullopt, "frontmatter key " + key + " needs a space after its colon" };
			}
			auto val = parseScalar( trimSpaces( rest ) );
			if ( !val ) {
				return { std::nullopt, "frontmatter value of " + key + " is not a plain or quoted scalar on one line" };
			}
			out.set( std::move( key ), std::move( *val ) );
		}
		return { std::move( out ), {} };
	}

	[[nodiscard]] static std::optional<Json> parseScalar( std::string_view text ) {
		if ( text.empty() ) return std::nullopt;
		char first = text.front();
		if ( first == '"' ) {
			if ( text.size() < 2 || text.back() != '"' ) return std::nullopt;
			if ( text.find( "\\x" ) != std::string_view::npos ||
				 text.find( "\\U" ) != std::string_view::npos ||
				 text.find( "\\ " ) != std::string_view::npos ) {
				return std::nullopt;
			}
			auto parsed = Json::tryParse( text );
			if ( !parsed || !parsed->isString() ) return std::nullopt;
			return parsed;
		}
		if ( first == '\'' ) {
			if ( text.size() < 2 || text.back() != '\'' ) return std::nullopt;
			std::string_view inner = text.substr( 1, text.size() - 2 );
			std::string unescaped;
			unescaped.reserve( inner.size() );
			for ( size_t i = 0; i < inner.size(); ++i ) {
				if ( inner[i] == '\'' ) {
					if ( i + 1 < inner.size() && inner[i + 1] == '\'' ) {
						unescaped.push_back( '\'' );
						++i;
					} else {
						return std::nullopt;
					}
				} else {
					unescaped.push_back( inner[i] );
				}
			}
			return Json::string( std::move( unescaped ) );
		}
		static constexpr std::string_view kIndicators = "[{|>&*!%@`#,?-";
		if ( kIndicators.find( first ) != std::string_view::npos ) {
			if ( first != '-' || text == "-" || ( text.size() >= 2 && text[0] == '-' && text[1] == ' ' ) ) {
				return std::nullopt;
			}
		}
		if ( text.find( ": " ) != std::string_view::npos || text.back() == ':' || text.find( " #" ) != std::string_view::npos ) {
			return std::nullopt;
		}
		if ( text == "true" || text == "True" || text == "TRUE" ) return Json::boolean( true );
		if ( text == "false" || text == "False" || text == "FALSE" ) return Json::boolean( false );
		if ( text == "null" || text == "Null" || text == "NULL" || text == "~" ) return Json::null();

		std::string lower = toLowerAscii( text );
		if ( lower == "yes" || lower == "no" || lower == "on" || lower == "off" || lower == "y" || lower == "n" ) {
			return std::nullopt;
		}

		// Plain signed integer or decimal number.
		size_t signCount = 0;
		while ( signCount < text.size() && ( text[signCount] == '-' || text[signCount] == '+' ) ) ++signCount;
		std::string_view digits = text.substr( signCount );
		bool allDigitOrDot = !digits.empty();
		for ( unsigned char c : digits ) {
			if ( !( ( c >= '0' && c <= '9' ) || c == '.' ) ) {
				allDigitOrDot = false;
				break;
			}
		}
		if ( allDigitOrDot && signCount <= 1 ) {
			size_t dotPos = digits.find( '.' );
			if ( dotPos == std::string_view::npos ) {
				bool leadingZero = digits.size() > 1 && digits[0] == '0';
				if ( leadingZero ) return std::nullopt;
				int64_t whole = 0;
				std::string_view numView = ( signCount == 1 && text[0] == '+' ) ? digits : text;
				auto [ptr, ec] = std::from_chars( numView.data(), numView.data() + numView.size(), whole );
				if ( ec == std::errc() && ptr == numView.data() + numView.size() ) return Json::integer( whole );
				return std::nullopt;
			}
			size_t secondDot = digits.find( '.', dotPos + 1 );
			if ( secondDot != std::string_view::npos ) return std::nullopt;
			std::string_view intPart = digits.substr( 0, dotPos );
			std::string_view fracPart = digits.substr( dotPos + 1 );
			bool leadingZero = intPart.size() > 1 && intPart[0] == '0';
			if ( intPart.empty() || fracPart.empty() || leadingZero ) return std::nullopt;
			std::string tmp( text );
			char* endPtr = nullptr;
			double real = std::strtod( tmp.c_str(), &endPtr );
			if ( endPtr == tmp.c_str() + tmp.size() && std::isfinite( real ) ) return Json::number( real );
			return std::nullopt;
		}

		// Reject scientific notation, hex, octal, leading-dot numbers that YAML parsers interpret as numbers.
		unsigned char lead = static_cast<unsigned char>( text.front() );
		if ( std::isdigit( lead ) || lead == '.' || lead == '-' || lead == '+' ) {
			if ( text.rfind( "0x", 0 ) == 0 || text.rfind( "0o", 0 ) == 0 ) return std::nullopt;
			std::string tmp( text );
			char* endPtr = nullptr;
			(void)std::strtod( tmp.c_str(), &endPtr );
			if ( endPtr == tmp.c_str() + tmp.size() ) return std::nullopt;
		}

		// Reject ISO dates (YYYY-MM-DD...) because YAML 1.1 parsers coerce them to timestamps.
		if ( text.size() >= 10 ) {
			bool isDate = true;
			for ( size_t i = 0; i < 10; ++i ) {
				if ( i == 4 || i == 7 ) {
					if ( text[i] != '-' ) { isDate = false; break; }
				} else {
					if ( !std::isdigit( static_cast<unsigned char>( text[i] ) ) ) { isDate = false; break; }
				}
			}
			if ( isDate ) return std::nullopt;
		}

		return Json::string( std::string( text ) );
	}

	[[nodiscard]] static FileKind fileKind( const std::string& path, const std::vector<uint8_t>& bytes ) {
		static const std::unordered_map<std::string, std::string> kKnown = {
			{ "md", "text/markdown" }, { "txt", "text/plain" }, { "json", "application/json" },
			{ "html", "text/html" }, { "css", "text/css" }, { "js", "text/javascript" },
			{ "mjs", "text/javascript" }, { "py", "text/x-python" }, { "sh", "text/x-shellscript" },
			{ "svg", "image/svg+xml" }, { "png", "image/png" }, { "jpg", "image/jpeg" },
			{ "jpeg", "image/jpeg" }, { "gif", "image/gif" }, { "webp", "image/webp" },
			{ "csv", "text/csv" }, { "yaml", "application/yaml" }, { "yml", "application/yaml" },
		};
		std::string ext;
		auto dot = path.rfind( '.' );
		if ( dot != std::string::npos && dot + 1 < path.size() ) {
			ext = toLowerAscii( std::string_view( path ).substr( dot + 1 ) );
		}
		bool hasNul = std::find( bytes.begin(), bytes.end(), static_cast<uint8_t>( 0 ) ) != bytes.end();
		std::optional<std::string> faithful;
		if ( !hasNul && isValidUtf8Bytes( bytes.data(), bytes.size() ) ) {
			faithful = std::string( reinterpret_cast<const char*>( bytes.data() ), bytes.size() );
		}
		auto it = kKnown.find( ext );
		std::string mime = ( it != kKnown.end() )
			? it->second
			: ( faithful.has_value() ? "text/plain" : "application/octet-stream" );
		return FileKind{ std::move( mime ), std::move( faithful ) };
	}
};

} // namespace orra::mcp
