#pragma once
#import <Foundation/Foundation.h>
#include <CommonCrypto/CommonDigest.h>
#include <filesystem>
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Runtime/Shared.h"
#include "Game/Lighting/Bake/Bounce.h"

// Export the resident static world from a finished, receipted capture.
// This has no entry point in play, profiling, or a movie. No DCC content
// is ever read back by the game. Each mesh is the original indexed upload.
namespace orra::lighting {
class Survey {
	static NSArray* xyz( V3 p ) { return @[ @( p.x ), @( p.y ), @( p.z ) ]; }
	static NSArray* xyzw( V4 p ) { return @[ @( p.x ), @( p.y ), @( p.z ), @( p.w ) ]; }
	static NSString* store( NSString* path, NSData* data ) {
		if ( !data.length || data.length > UINT32_MAX )
			throw std::runtime_error( "Invalid study data size" );
		unsigned char hash[CC_SHA256_DIGEST_LENGTH];
		CC_SHA256( data.bytes, CC_LONG( data.length ), hash );
		NSMutableString* text = [NSMutableString stringWithCapacity:64];
		for ( auto byte : hash )
			[text appendFormat:@"%02x", unsigned( byte )];
		NSError* err = nil;
		if ( ![data writeToFile:path options:NSDataWritingWithoutOverwriting error:&err] )
			throw std::runtime_error( err.localizedDescription.UTF8String );
		return text;
	}

public:
	template <class Game>
	static void capture( const Game& game, NSString* receipt, int number, const std::string& folder ) {
		const auto& v = game.view;
		if ( !receipt || folder.empty() || number < 0 ||
			 !std::filesystem::create_directory( folder + ".survey" ) )
			throw std::runtime_error( "Expected a new static lighting study beside the capture" );
		NSString* path = [NSString stringWithUTF8String:( folder + ".survey" ).c_str()];
		NSMutableArray* lamps = [NSMutableArray array];
		for ( auto light : game.city.lights ) {
			const V3 p = light.xyz - game.origin;
			[lamps addObject:xyzw( simd_make_float4( p, light.w ) )];
		}
		NSMutableArray* parcels = [NSMutableArray array];
		NSMutableData* geometry = [NSMutableData data];
		NSUInteger count = 0;
		for ( const auto& p : game.city.parcels() ) {
			const auto& b = game.streets.at( p.slot );
			if ( !b.count )
				continue;
			const size_t bytes = b.vertices.length;
			const size_t indices = sizeof( uint32_t ) * b.count;
			if ( !b.vertices.contents || !b.indices.contents || bytes % sizeof( Vertex ) || b.count % 3 ||
				 b.indices.length < indices || !bytes || geometry.length + bytes + indices > ( 1u << 30 ) )
				throw std::runtime_error( "Unreadable static lighting page" );
			[parcels addObject:@{
				@"lod" : @( p.lod ),
				@"relativeCm" : xyz( p.origin - game.origin ),
				@"vertices" : @( bytes / sizeof( Vertex ) ),
				@"indices" : @( b.count ),
				@"offset" : @( geometry.length )
			}];
			[geometry appendBytes:b.vertices.contents length:bytes];
			[geometry appendBytes:b.indices.contents length:indices];
			count += b.count / 3;
		}
		NSString* digest = store( [path stringByAppendingPathComponent:@"mesh.bin"], geometry );
		const auto rows = simd_transpose( v.now.clip );
		NSDictionary* spec = @{
			@"version" : @1,
			@"receipt" : receipt,
			@"frame" : @( number ),
			@"meshSha256" : digest,
			@"parcels" : parcels,
			@"originCm" : xyz( game.origin ),
			@"lamps" : lamps,
			@"gasRGB" : xyz( bake::GasColour ),
			@"gasPower" : @( bake::GasPower ),
			@"direct" : xyzw( v.direct ),
			@"moon" : xyzw( v.moonDirection ),
			@"weather" : xyzw( game.localShadows.weather ),
			@"rainSigma" : xyzw( v.rainSigma ),
			@"climate" : xyzw( v.climate ),
			@"flash" : xyzw( v.bolt ),
			@"window" : xyzw( v.windowSource ),
			@"windowTint" : xyzw( v.windowTint ),
			@"eye" : xyzw( v.now.eyes ),
			@"focus" : xyzw( v.focus ),
			@"viewport" : xyzw( v.viewport ),
			@"clip" : @[
				xyzw( rows.columns[0] ), xyzw( rows.columns[1] ), xyzw( rows.columns[2] ),
				xyzw( rows.columns[3] )
			]
		};
		auto json = [NSJSONSerialization dataWithJSONObject:spec options:NSJSONWritingSortedKeys error:nil];
		NSString* key = store( [path stringByAppendingPathComponent:@"survey.json"], json );
		fprintf( stderr, "Static light study %lu parcels, %lu triangles, %lu lamps, SHA-256 %s\n",
				 (unsigned long)parcels.count, (unsigned long)count, (unsigned long)lamps.count,
				 key.UTF8String );
	}
};
} // namespace orra::lighting
