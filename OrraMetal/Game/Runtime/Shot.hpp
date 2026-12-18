#pragma once
#include "Game/Runtime/ProjectConfig.hpp"
#include "Game/Enemies/Procession.hpp"
#include "Game/Enemies/ApplauseSurface.hpp"
#include "Game/Enemies/CourtSurface.hpp"
#include "Game/Enemies/AshSurface.hpp"
#include "Game/Enemies/GallerySurface.hpp"
#include "Game/Enemies/PillarSurface.hpp"
#include "Game/Enemies/KilnSurface.hpp"
#include "Game/Enemies/FerrySurface.hpp"
#include "Game/Enemies/RookSurface.hpp"
#ifdef __OBJC__
#include "Engine/Persistence/Frontier/AtomicFile.hpp"
#include "Engine/Persistence/Frontier/Sha256.hpp"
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
	using Storage = ::engine::persistence::frontier::AtomicSaveJournalConfig;
	static constexpr std::array<const char*, 31> textures = {
		"NellPigment.png",		  "NellDetail.png",		  "NellOrbit.png",		"NellWindowTone.png",
		"NellWindowResponse.png", "NellWindowRelief.png", "NellWindowFilm.png", "NellFreckle.png",
		"NellWindowIris.png",	  "NellFanlight.png",	  "Cloth_diff.jpg",		"Cloth_nor_dx.jpg",
		"Hide_diff.jpg",		  "Hide_nor_dx.jpg",	  "Street_diff.jpg",	"Street_nor_dx.jpg",
		"Brick_diff.jpg",		  "Brick_nor_dx.jpg",	  "Wood_diff.jpg",		"NellSideDermis.png",
		"NellSideZones.png",	  "OrraStratum.png",	  "OrraLividity.png",	"OrraLamella.png",
		"OrraFracture.png",		  "NellOralResponse.png", "NellOralRelief.png", "Cloth_arm.jpg",
		"NellMicrorelief.png",	  "NellWeave.png",		  "NellDermalGrain.png" };
	static std::string identify( std::string_view bytes ) {
		ShotDigest sum;
		CC_SHA256_CTX hash;
		CC_SHA256_Init( &hash );
		while ( !bytes.empty() ) {
			const auto n = std::min<size_t>( bytes.size(), std::numeric_limits<CC_LONG>::max() );
			CC_SHA256_Update( &hash, bytes.data(), CC_LONG( n ) );
			bytes.remove_prefix( n );
		}
		CC_SHA256_Final( sum.data(), &hash );
		return hex( sum ).UTF8String;
	}
	explicit Shot( const ::engine::core::ConfigRegistry& registry, NSDictionary* settings )
		: initial( settings ), profiles( registry ), loaded( registry.generation() ),
		  build( NSProcessInfo.processInfo.environment[@"ORRA_BUILD_ID"] ) {
		if ( build )
			verifyBuild();
		if ( verifiedGlass.empty() ) {
			const std::string glassPath = "Saved/OrraMetal/Glass.metallib";
			const auto glassStamp = stamp( glassPath );
			verifiedGlass = [fileHash( glassPath, glassStamp.size ) UTF8String];
		}
		// Hash the bytes selected by the same registry that constructed
		// the rig. No second module list and no private paths in receipts.
		const auto modules = registry.sourceSnapshot();
		if ( modules.empty() || modules.size() != registry.size() )
			throw std::runtime_error( "Missing configuration evidence" );
		for ( const auto& module : modules ) {
			if ( module.module.empty() || module.inputs.empty() )
				throw std::runtime_error( "Unidentified configuration " + module.key );
			auto name = ( std::filesystem::path( "OrraMetal" ) / module.module ).generic_string();
			for ( size_t i = 0; i < module.inputs.size(); ++i ) {
				const auto& layer = module.inputs[i];
				const auto key = i ? name + "#layer/" + std::to_string( i ) : name;
				NSString* tag = [NSString stringWithUTF8String:key.c_str()];
				if ( hashes[tag] || layer.fingerprint.size() != 64u )
					throw std::runtime_error( "Invalid configuration source " + key );
				if ( layer.file.empty() )
					hashes[tag] = [NSString stringWithUTF8String:layer.fingerprint.c_str()];
				else {
					observe( layer.file.string(), key );
					if ( layer.fingerprint != [[hashes objectForKey:tag] UTF8String] )
						throw std::runtime_error( "Configuration changed before capture " + key );
				}
			}
		}
		const auto& presets = registry.get<::game::orra::runtime::StudioProfiles>().presets;
		const auto selected = registry.presetLayers();
		if ( !selected || selected->size() != presets.size() )
			throw std::runtime_error( "Preset selection changed before capture" );
		for ( size_t i = 0; i < presets.size(); ++i ) {
			const auto& layer = selected->at( i );
			const auto key =
				"OrraMetal/Game/Config/Runtime/studio_profiles_config.json#preset/" + std::to_string( i + 1 );
			if ( layer.id != presets[i] || layer.manifest.fingerprint.size() != 64u )
				throw std::runtime_error( "Invalid preset layer " + key );
			observe( layer.manifest.file.string(), key );
			auto tag = [NSString stringWithUTF8String:key.c_str()];
			if ( layer.manifest.fingerprint != [[hashes objectForKey:tag] UTF8String] )
				throw std::runtime_error( "Preset changed before capture " + key );
		}
		observe( "OrraMetal/Game/Characters/Garments/ListeningCloth.orra" );
		observe( "Art/Foundry/Fittings.orra" );
		observe( "Art/Foundry/Quarry.orra" );
		observe( "AliceSlop/Content/Orra/nell_sash.orra" );
		observe( "AliceSlop/Content/Orra/nell_seams.orra" );
		observe( "AliceSlop/Content/Orra/nell_bias.orra" );
		observe( applause::headSource );
		observe( applause::handSource );
		observe( court::source );
		observe( ashSource );
		observe( gallerySource );
		observe( pillar::source );
		observe( kiln::source );
		observe( ferrySource );
		observe( rook::source );
		// Validate the full input set before starting Metal. Defer each texture
		// digest until the loader consumes the encoded image.
		firstTexture = files.size();
		for ( const char* file : textures ) {
			const std::string name = std::string( "Art/Surfaces/" ) + file;
			files.push_back( { name, stamp( name ) } );
		}
		for ( const char* file :
			  { "cast", "chorus", "lastcall", "vigil", "district", "nell_groom", "nell_lock_field",
				"nell_drape", "nell_cervical", "nell_neck", "nell_performance", "nell_tissue", "nell_yoke",
				"nell_labial",
				"nell_hands", "nell_glove_binding", "nell_glove_rest", "nell_hand_chart", "nell_digit_folds",
				"nell_hand_weather" } )
			observe( std::string( "AliceSlop/Content/Orra/" ) + file + ".orra" );
	}

	struct EncodedTexture {
		NSString* name;
		NSData* data;
	};
	struct StagedTexture {
		NSString* name = nil;
		NSData* data = nil;
		NSString* digest = nil;
	};
	StagedTexture stageTexture( size_t slot, const Storage& storage ) const {
		if ( slot >= textures.size() )
			throw std::out_of_range( "Invalid texture slot" );
		const auto& asset = files.at( firstTexture + slot );
		NSString* name = [NSString stringWithUTF8String:asset.name.c_str()];
		NSData* data = [NSData dataWithContentsOfFile:name options:0 error:nil];
		if ( !data || data.length != size_t( asset.before.size ) || !( stamp( asset.name ) == asset.before ) )
			throw std::runtime_error( "Missing or changed texture input " + asset.name );
		const std::span<const uint8_t> bytes( static_cast<const uint8_t*>( data.bytes ), size_t( data.length ) );
		NSString* digest = hex( ::engine::persistence::frontier::Sha256::hash( bytes, storage.enableHardwareSha256 ) );
		return { name, data, digest };
	}
	void commitStagedTexture( const StagedTexture& staged ) {
		if ( hashes[staged.name] )
			throw std::runtime_error( std::string( "Duplicate texture input " ) + staged.name.UTF8String );
		hashes[staged.name] = staged.digest;
		++textureCount;
	}
	EncodedTexture readTexture( size_t slot, const Storage& storage ) {
		const auto staged = stageTexture( slot, storage );
		commitStagedTexture( staged );
		return { staged.name, staged.data };
	}
	const std::string& glassDigest() const { return verifiedGlass; }
	std::string assetDigest() const {
		requireTextures();
		NSData* data =
			[NSJSONSerialization dataWithJSONObject:hashes options:NSJSONWritingSortedKeys error:nil];
		if ( !data || data.length > 65536 )
			throw std::runtime_error( "Invalid asset manifest" );
		ShotDigest sum;
		CC_SHA256( data.bytes, CC_LONG( data.length ), sum.data() );
		return hex( sum ).UTF8String;
	}
	NSString* record( const Storage& storage, int argc, char** argv, NSString* gpu, bool scripted,
					  const std::string& playback, const std::string& atlas = {},
					  const char* rayMode = "off" ) const {
		requireTextures();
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
			@"defaults" : initial,
			@"assets" : hashes
		};
		if ( profiles.generation() != loaded )
			throw std::runtime_error( "Configuration changed during scene setup" );
		for ( const auto& asset : files )
			if ( !( asset.before == stamp( asset.name ) ) )
				throw std::runtime_error( "Asset changed during load: " + asset.name );
		NSString* identifier = save( receipt, @"Saved/OrraMetal/Shots", storage );
		NSString* result =
			[NSString stringWithFormat:@"Saint Orra build %@ shot %@", receipt[@"build"], identifier];
		fprintf( stderr, "%s\n", result.UTF8String );
		return result;
	}

	// Identify an individual export independently of launch options.
	// Use explicit stamps only. Never persist InputFrame padding or pointers.
	static NSString* take( NSString* launch, int width, int height, int pictures, uint64_t tick, uint64_t motor,
						   uint64_t pose, uint64_t witness, const Procession::ReplayState& initial,
						   const auto& frames, const Storage& storage, NSDictionary* render ) {
		const auto sum = takeDigest( tick, motor, pose, witness, initial, frames );
		const auto receipt = @{
			@"version" : @2,
			@"render" : render,
			@"launch" : launch,
			@"width" : @( width ),
			@"height" : @( height ),
			@"pictures" : @( pictures ),
			@"start_tick" : @( tick ),
			@"input_ticks" : @( frames.size() ),
			@"stamps" : hex( sum )
		};
		NSString* identifier = save( receipt, @"Saved/OrraMetal/Takes", storage );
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
							  int count, const Storage& storage ) {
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
		writeRecord( [NSString stringWithUTF8String:folder.c_str()], @"frames", data, @".json", storage );
		fprintf( stderr, "Stills SHA-256 %s\n", hex( sum ).UTF8String );
	}

	// Hash the finalized container before publication. No hashing or
	// filesystem work runs in the live render or simulation tick.
	static void seal( NSString* receipt, const char* path, const Storage& storage ) {
		const auto before = stamp( path, INT64_MAX );
		NSString* digest = fileHash( path, before.size );
		if ( !( before == stamp( path, INT64_MAX ) ) )
			throw std::runtime_error( "Movie changed during verification" );
		writeRecord( @"Saved/OrraMetal/Movies", digest, [receipt dataUsingEncoding:NSUTF8StringEncoding],
					 @".txt", storage );
		fprintf( stderr, "Movie SHA-256 %s\n", digest.UTF8String );
	}

private:
	static NSString* save( NSDictionary* receipt, NSString* folder, const Storage& storage ) {
		NSData* data =
			[NSJSONSerialization dataWithJSONObject:receipt options:NSJSONWritingSortedKeys error:nil];
		if ( !data || data.length > 65536 )
			throw std::runtime_error( "Invalid shot description" );
		unsigned char sum[CC_SHA256_DIGEST_LENGTH];
		CC_SHA256( data.bytes, CC_LONG( data.length ), sum );
		NSString* identifier = hex( sum );

		writeRecord( folder, identifier, data, @".json", storage );
		return identifier;
	}
	static void writeRecord( NSString* folder, NSString* identifier, NSData* data, NSString* suffix,
							 const Storage& storage ) {
		using namespace ::engine::persistence::frontier;
		NSString* path = [folder stringByAppendingPathComponent:[identifier stringByAppendingString:suffix]];
		if ( !path || !data.length )
			throw std::runtime_error( "Invalid capture record" );
		const std::span<const uint8_t> bytes( static_cast<const uint8_t*>( data.bytes ), size_t( data.length ) );
		publishAtomicFile( path.fileSystemRepresentation, bytes, FileDisposition::CreateOrMatch, storage );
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
	NSDictionary* initial;
	const ::engine::core::ConfigRegistry& profiles;
	uint64_t loaded;
	NSString* build;
	std::string verifiedGlass;
	NSMutableDictionary* hashes = [NSMutableDictionary dictionary];
	std::vector<Input> files;
	size_t firstTexture = 0, textureCount = 0;
	void requireTextures() const {
		if ( textureCount != textures.size() )
			throw std::runtime_error( "Incomplete surface texture manifest" );
	}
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
		verifiedGlass = [sources[@"Saved/OrraMetal/Glass.metallib"] UTF8String];
	}
	void observe( const std::string& name ) { observe( name, name ); }
	void observe( const std::string& name, const std::string& key ) {
		files.push_back( { name, stamp( name ) } );
		hashes[[NSString stringWithUTF8String:key.c_str()]] = fileHash( name, files.back().before.size );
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
