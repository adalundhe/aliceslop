#pragma once
#include "Procession.hpp"
#include "ApplauseSurface.hpp"
#include "AshSurface.hpp"
#include "GallerySurface.hpp"
#include "PillarSurface.hpp"
#include "KilnSurface.hpp"
#include "FerrySurface.hpp"
#include "RookSurface.hpp"
#ifdef __OBJC__
#import <Foundation/Foundation.h>
#include <mach-o/dyld.h>
#include <limits.h>
#endif
#include <CoreFoundation/CFByteOrder.h>
#include <CommonCrypto/CommonDigest.h>
#include <array>
#include <bit>
#include <span>
#include <filesystem>
#include <vector>
#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <string>
#include <sys/stat.h>

namespace orra {
// ORTP keeps both signs of zero. Use the same words for replay equality
// and the take fingerprint, excluding all structure and SIMD padding.
inline uint32_t takeWord( float x ) {
	return std::bit_cast<uint32_t>( x );
}
inline bool sameTakeBits( float a, float b ) {
	return takeWord( a ) == takeWord( b );
}
inline bool sameTakeBits( V4 a, V4 b ) {
	for ( int i = 0; i < 4; ++i )
		if ( !sameTakeBits( a[i], b[i] ) )
			return false;
	return true;
}
inline auto encounterWords( const Procession::ReplayState& state ) {
	// A new field must have an explicit representation here.
	const auto& [campaign, reviewed, token, type, isolated, beat, eligible, victories, seconds, pause, pressure,
				 mark, previous] = state;
	const auto& [mx, my, mz] = mark;
	const auto& [px, py, pz] = previous;
	return std::to_array<uint64_t>(
		{ campaign, reviewed, uint64_t( token ), uint64_t( type ), uint64_t( isolated ), beat, eligible,
		  uint64_t( victories ), takeWord( seconds ), takeWord( pause ), takeWord( pressure ), takeWord( mx ),
		  takeWord( my ), takeWord( mz ), takeWord( px ), takeWord( py ), takeWord( pz ) } );
}
inline bool sameTakeBits( const Procession::ReplayState& a, const Procession::ReplayState& b ) {
	return encounterWords( a ) == encounterWords( b );
}

// Hash the exact encounter state compared at replay, including a rite
// already in progress when recording starts. A changed answer window can
// alter both the glow and the sound without awarding a victory.
using ShotDigest = std::array<unsigned char, CC_SHA256_DIGEST_LENGTH>;
inline ShotDigest takeDigest( uint64_t tick, uint64_t motor, uint64_t pose, uint64_t witness,
							  const Procession::ReplayState& initial, const auto& frames ) {
	CC_SHA256_CTX hash;
	CC_SHA256_Init( &hash );
	const auto add = [&]( uint64_t value ) {
		const uint64_t le = CFSwapInt64HostToLittle( value );
		CC_SHA256_Update( &hash, &le, sizeof( le ) );
	};
	const auto scalar = [&]( float value ) { add( takeWord( value ) ); };
	const auto encounter = [&]( const Procession::ReplayState& state ) {
		for ( uint64_t word : encounterWords( state ) )
			add( word );
	};
	add( tick );
	add( motor );
	add( pose );
	add( witness );
	encounter( initial );
	for ( const auto& frame : frames ) {
		add( frame.stamp );
		add( frame.motor );
		add( frame.pose );
		add( frame.witness );
		add( frame.dashing );
		add( frame.longJump );
		encounter( frame.encounter );
		scalar( frame.cameraLevelCm );
		for ( int i = 0; i < 4; ++i ) {
			scalar( frame.root[i] );
			scalar( frame.gait[i] );
		}
	}
	ShotDigest sum{};
	CC_SHA256_Final( sum.data(), &hash );
	return sum;
}

#ifdef __OBJC__
// Gather once at scene load. The take and the audio pass copy only the
// immutable receipt identifier. Never fingerprint files on a frame tick.
class Shot {
public:
	static constexpr std::array<const char*, 31> textures = {
		"NellPigment.png",		  "NellDetail.png",		  "NellOrbit.png",		"NellWindowTone.png",
		"NellWindowResponse.png", "NellWindowRelief.png", "NellWindowFilm.png", "NellFreckle.png",
		"NellWindowIris.png",	  "NellFanlight.png",	  "Cloth_diff.jpg",		"Cloth_nor_dx.jpg",
		"Hide_diff.jpg",		  "Hide_nor_dx.jpg",	  "Street_diff.jpg",	"Street_nor_dx.jpg",
		"Brick_diff.jpg",		  "Brick_nor_dx.jpg",	  "Wood_diff.jpg",		"NellSideDermis.png",
		"NellSideZones.png",	  "OrraStratum.png",	  "OrraLividity.png",	"OrraLamella.png",
		"OrraFracture.png",		  "NellOralResponse.png", "NellOralRelief.png", "Cloth_arm.jpg",
		"NellMicrorelief.png",	  "NellWeave.png",		  "NellDermalGrain.png" };
	Shot() : build( NSProcessInfo.processInfo.environment[@"ORRA_BUILD_ID"] ) {
		if ( build )
			verifyBuild();
		observe( "OrraMetal/ListeningCloth.orra" );
		observe( "Art/Foundry/Fittings.orra" );
		observe( "Art/Foundry/Quarry.orra" );
		observe( "AliceSlop/Content/Orra/nell_sash.orra" );
		observe( "AliceSlop/Content/Orra/nell_seams.orra" );
		observe( "AliceSlop/Content/Orra/nell_bias.orra" );
		observe( applause::headSource );
		observe( applause::handSource );
		observe( ashSource );
		observe( gallerySource );
		observe( pillar::source );
		observe( kiln::source );
		observe( ferrySource );
		observe( rook::source );
		for ( const char* file : textures )
			observe( std::string( "Art/Surfaces/" ) + file );
		for ( const char* file :
			  { "cast", "chorus", "lastcall", "vigil", "district", "nell_groom", "nell_lock_field",
				"nell_drape", "nell_cervical", "nell_neck", "nell_performance", "nell_tissue", "nell_yoke",
				"nell_labial",
				"nell_hands", "nell_glove_binding", "nell_glove_rest", "nell_hand_chart", "nell_digit_folds",
				"nell_hand_weather" } )
			observe( std::string( "AliceSlop/Content/Orra/" ) + file + ".orra" );
	}

	std::string assetDigest() const {
		NSData* data =
			[NSJSONSerialization dataWithJSONObject:hashes options:NSJSONWritingSortedKeys error:nil];
		if ( !data || data.length > 65536 )
			throw std::runtime_error( "Invalid asset manifest" );
		ShotDigest sum;
		CC_SHA256( data.bytes, CC_LONG( data.length ), sum.data() );
		return hex( sum ).UTF8String;
	}
	NSString* record( int argc, char** argv, NSString* gpu, bool scripted, const std::string& playback,
					  const std::string& atlas = {}, const char* rayMode = "off" ) const {
		auto settings = [NSMutableArray array];
		for ( int i = 1; i < argc; ++i ) {
			NSString* option = [NSString stringWithUTF8String:argv[i]];
			// The destination can be a private path. Reproduce to a new file.
			if ( [option isEqualToString:@"--movie"] || [option isEqualToString:@"--capture"] ||
				 [option isEqualToString:@"--write-tape"] ) {
				++i;
				continue;
			}
			[settings addObject:option];
			if ( [option isEqualToString:@"--bake"] ) {
				++i;
				if ( atlas.size() != 64 )
					throw std::runtime_error( "Missing light atlas digest" );
				[settings addObject:[NSString stringWithUTF8String:atlas.c_str()]];
			} else if ( [option isEqualToString:@"--play-tape"] ) {
				++i;
				[settings addObject:[NSString stringWithUTF8String:playback.c_str()]];
			}
		}
		const auto receipt = @{
			@"version" : @1,
			@"build" : build ?: @"untracked",
			@"options" : settings,
			@"scripted" : @( scripted ),
			@"gpu" : gpu,
			@"ray_mode" : [NSString stringWithUTF8String:rayMode],
			@"assets" : hashes
		};
		for ( const auto& asset : files )
			if ( !( asset.before == stamp( asset.name ) ) )
				throw std::runtime_error( "Asset changed during load: " + asset.name );
		NSString* identifier = save( receipt, @"Saved/OrraMetal/Shots" );
		NSString* result =
			[NSString stringWithFormat:@"Saint Orra build %@ shot %@", receipt[@"build"], identifier];
		fprintf( stderr, "%s\n", result.UTF8String );
		return result;
	}

	// Identify an individual export independently of launch options.
	// Use explicit stamps only. Never persist InputFrame padding or pointers.
	static NSString* take( NSString* launch, int width, int height, int pictures, uint64_t tick, uint64_t motor,
						   uint64_t pose, uint64_t witness, const Procession::ReplayState& initial,
						   const auto& frames ) {
		const auto sum = takeDigest( tick, motor, pose, witness, initial, frames );
		const auto receipt = @{
			@"version" : @1,
			@"launch" : launch,
			@"width" : @( width ),
			@"height" : @( height ),
			@"pictures" : @( pictures ),
			@"start_tick" : @( tick ),
			@"input_ticks" : @( frames.size() ),
			@"stamps" : hex( sum )
		};
		NSString* identifier = save( receipt, @"Saved/OrraMetal/Takes" );
		NSString* result = [NSString stringWithFormat:@"%@ take %@", launch, identifier];
		fprintf( stderr, "%s\n", result.UTF8String );
		return result;
	}

	// Hash exactly the encoded bytes handed to the atomic write. Retain only
	// one digest per picture. Never walk the output directory to infer a take.
	static void appendStill( NSMutableArray* rows, int index, NSString* name, NSData* png ) {
		if ( !png.length || png.length > UINT32_MAX )
			throw std::runtime_error( "Invalid PNG size" );
		ShotDigest sum;
		CC_SHA256( png.bytes, CC_LONG( png.length ), sum.data() );
		[rows addObject:@[ @( index ), name, hex( sum ) ]];
	}
	static void finishStills( NSString* receipt, const std::string& folder, bool sparse, NSArray* rows,
							  int count ) {
		if ( rows.count != size_t( sparse ? ( count + 5 ) / 6 : count ) )
			throw std::runtime_error( "Unexpected still count" );
		NSDictionary* manifest =
			@{@"version" : @1,
			  @"receipt" : receipt,
			  @"sparse" : @( sparse ),
			  @"frames" : rows};
		NSData* data =
			[NSJSONSerialization dataWithJSONObject:manifest options:NSJSONWritingSortedKeys error:nil];
		if ( !data || data.length > ( 1 << 20 ) )
			throw std::runtime_error( "Invalid still description" );
		ShotDigest sum;
		CC_SHA256( data.bytes, CC_LONG( data.length ), sum.data() );
		writeRecord( [NSString stringWithUTF8String:folder.c_str()], @"frames", data, @".json" );
		fprintf( stderr, "Stills SHA-256 %s\n", hex( sum ).UTF8String );
	}

	// Hash the finalized container before publication. No hashing or
	// filesystem work runs in the live render or simulation tick.
	static void seal( NSString* receipt, const char* path ) {
		const auto before = stamp( path, INT64_MAX );
		NSString* digest = fileHash( path, before.size );
		if ( !( before == stamp( path, INT64_MAX ) ) )
			throw std::runtime_error( "Movie changed during verification" );
		writeRecord( @"Saved/OrraMetal/Movies", digest, [receipt dataUsingEncoding:NSUTF8StringEncoding],
					 @".txt" );
		fprintf( stderr, "Movie SHA-256 %s\n", digest.UTF8String );
	}

private:
	static NSString* save( NSDictionary* receipt, NSString* folder ) {
		NSData* data =
			[NSJSONSerialization dataWithJSONObject:receipt options:NSJSONWritingSortedKeys error:nil];
		if ( !data || data.length > 65536 )
			throw std::runtime_error( "Invalid shot description" );
		unsigned char sum[CC_SHA256_DIGEST_LENGTH];
		CC_SHA256( data.bytes, CC_LONG( data.length ), sum );
		NSString* identifier = hex( sum );

		writeRecord( folder, identifier, data, @".json" );
		return identifier;
	}
	static void writeRecord( NSString* folder, NSString* identifier, NSData* data, NSString* suffix ) {
		NSString* path = [folder stringByAppendingPathComponent:[identifier stringByAppendingString:suffix]];
		std::filesystem::create_directories( folder.UTF8String );
		if ( std::filesystem::exists( path.UTF8String ) ) {
			if ( std::filesystem::file_size( path.UTF8String ) != data.length ||
				 ![[NSData dataWithContentsOfFile:path] isEqualToData:data] )
				throw std::runtime_error( "Mismatched capture record" );
		} else if ( ![data writeToFile:path options:NSDataWritingAtomic error:nil] )
			throw std::runtime_error( "Cannot write capture record" );
	}
	struct Stamp {
		uint64_t inode;
		int64_t size, seconds, nanos, changed, changeNanos;
		bool operator==( const Stamp& ) const = default;
	};
	struct Input {
		std::string name;
		Stamp before;
	};
	NSString* build;
	NSMutableDictionary* hashes = [NSMutableDictionary dictionary];
	std::vector<Input> files;
	static Stamp stamp( const std::string& name, int64_t limit = 512 * 1024 * 1024 ) {
		struct stat s{};
		if ( stat( name.c_str(), &s ) || !S_ISREG( s.st_mode ) || s.st_size <= 0 || s.st_size > limit )
			throw std::runtime_error( "Missing or oversized shot asset " + name );
		return { s.st_ino,
				 s.st_size,
				 s.st_mtimespec.tv_sec,
				 s.st_mtimespec.tv_nsec,
				 s.st_ctimespec.tv_sec,
				 s.st_ctimespec.tv_nsec };
	}
	static NSString* hex( std::span<const unsigned char, CC_SHA256_DIGEST_LENGTH> sum ) {
		const char* digits = "0123456789abcdef";
		char text[CC_SHA256_DIGEST_LENGTH * 2 + 1]{};
		int i = 0;
		for ( auto x : sum ) {
			text[i++] = digits[x >> 4];
			text[i++] = digits[x & 15];
		}
		return [NSString stringWithUTF8String:text];
	}
	// Match both loaded products to the archive claimed by the launcher.
	// All paths are fixed by the engine. The archive supplies digests only.
	static bool digestString( id value ) {
		return [value isKindOfClass:[NSString class]] && [value length] == 64 &&
			   [value rangeOfCharacterFromSet:[NSCharacterSet
												  characterSetWithCharactersInString:@"0123456789abcdef"]
												  .invertedSet]
					   .location == NSNotFound;
	}
	void verifyBuild() {
		if ( !digestString( build ) )
			throw std::runtime_error( "Build receipt identifier must be a lowercase SHA-256" );
		const auto manifest = std::string( "Saved/OrraMetal/Builds/" ) + build.UTF8String + ".json";
		const auto record = stamp( manifest, 1 << 20 );
		files.push_back( { manifest, record } );
		std::ifstream stream( manifest, std::ios::binary );
		std::vector<char> bytes( size_t( record.size ) );
		if ( !stream.read( bytes.data(), record.size ) )
			throw std::runtime_error( "Build receipt truncated" );
		unsigned char sum[CC_SHA256_DIGEST_LENGTH];
		CC_SHA256( bytes.data(), CC_LONG( bytes.size() ), sum );
		if ( ![hex( sum ) isEqualToString:build] )
			throw std::runtime_error( "Build receipt differs from its identifier" );
		NSData* data = [NSData dataWithBytes:bytes.data() length:bytes.size()];
		NSDictionary* table = [NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
		if ( ![table isKindOfClass:[NSDictionary class]] || ![table[@"version"] isEqual:@2] ||
			 !digestString( table[@"compile_sha256"] ) ||
			 ![table[@"sha256"] isKindOfClass:[NSDictionary class]] )
			throw std::runtime_error( "Build receipt schema mismatch" );
		NSDictionary* sources = table[@"sha256"];
		for ( NSString* key in sources )
			if ( !key.length || !digestString( sources[key] ) )
				throw std::runtime_error( "Build receipt contains invalid digest" );
		char executing[PATH_MAX];
		uint32_t size = sizeof( executing );
		if ( _NSGetExecutablePath( executing, &size ) ||
			 !std::filesystem::equivalent( executing, "Saved/OrraMetal/SaintOrra" ) )
			throw std::runtime_error( "Build receipt for wrong engine path" );
		for ( NSString* product in @[ @"Saved/OrraMetal/SaintOrra", @"Saved/OrraMetal/Glass.metallib" ] ) {
			const std::string path = product.UTF8String;
			const auto current = stamp( path );
			files.push_back( { path, current } );
			if ( ![fileHash( path, current.size ) isEqualToString:sources[product]] )
				throw std::runtime_error( "Build receipt mismatch for " + path );
		}
	}
	void observe( const std::string& name ) {
		files.push_back( { name, stamp( name ) } );
		hashes[[NSString stringWithUTF8String:name.c_str()]] = fileHash( name, files.back().before.size );
	}
	static NSString* fileHash( const std::string& name, int64_t remaining ) {
		std::ifstream input( name, std::ios::binary );
		CC_SHA256_CTX hash;
		CC_SHA256_Init( &hash );
		char buffer[65536];

		while ( remaining ) {
			const auto count = std::min<int64_t>( remaining, sizeof( buffer ) );
			if ( !input.read( buffer, count ) )
				throw std::runtime_error( "Truncated capture input " + name );
			CC_SHA256_Update( &hash, buffer, CC_LONG( count ) );
			remaining -= count;
		}
		unsigned char sum[CC_SHA256_DIGEST_LENGTH];
		CC_SHA256_Final( sum, &hash );
		return hex( sum );
	}
};
#endif
} // namespace orra
