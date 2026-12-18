#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Game/Physics/StreetFilm.h"
#include "tests/WetPath.inl"
#include <vector>
#include <cstdio>
#include <cmath>
#include <stdexcept>
using namespace orra;
namespace sf = orra::physics::street_film;
namespace {
void check( bool a, const char* m ) {
	if ( !a )
		throw std::runtime_error( m );
}
void ranges() {
	double worst = 0;
	float last = -1;
	for ( int i = 0; i <= 64000; ++i ) {
		const float r = i / 20000.f;
		const float wet = float( i % 1024 ) / 1023.f;
		const float sky = float( i % 17 ) / 16.f;
		const float record = sf::markCoating( wet, sky, r );
		const auto c = sf::coating( record );
		check( record <= -1 && std::isnormal( record ) && c.cover == wet && c.sky == sky && c.grainMm >= last,
			   "Nonmonotone layer packing" );
		last = c.grainMm;
		const double bound = std::abs( c.grainMm - r );
		worst = std::max( worst, bound );
	}
	check( worst < .007, "Millimetre scale lost" );
	printf( "64,001 measured film tags. Max grain error %.6g mm\n", worst );
}
void trial( id<MTLDevice> device, bool safe ) {
	constexpr int side = sf::width(), N = side * side, first = 2 * N + 1;
	std::vector<V4> words( 1 + first );
	std::vector<V4> probes;
	words[0] = { -4900.f, -1900.f, -73.f, -1.f / .14f };
	for ( int j : { 0, 1, 77, 78, 79, 154, 155 } )
		for ( int i : { 0, 1, 77, 78, 79, 154, 155 } ) {
			int idx = j * side + i, sub = 1 << ( ( i + 2 * j ) % 4 );
			words[1 + idx] = { 1, .1f, 0, 0 };
			words[1 + N + 1 + idx] = { float( words.size() - 1 ), float( sub ), 0, 0 };
			for ( int k = 0; k < sub * sub; k++ ) {
				float z = ( k % 3 - 1 ) * 1.116f - .627f;
				const float wet = k % 5 == 0 ? 0.f : ( k % 2 ? .5f : 1.f );
				words.push_back( V4{ z, wet, ( k & 1 ? .07f : -.215f ), .017f * k } );
				// Untagged pages used the original quarter-area sky code.
				const float sky = ( i + j ) % 3 ? float( k % 17 ) / 16.f : float( k % 5 ) / 4.f;
				const float scale = .013f + .035f * k;
				const float encoded = ( i + j ) % 3 ? sf::markCoating( .125f, sky, scale ) : .125f + 8.f * sky;
				const auto contact = sf::coating( encoded );
				check( std::abs( contact.cover - .125f ) <= .5f / 1023 && contact.sky == sky &&
						   ( ( i + j ) % 3 ? std::abs( scale - contact.grainMm ) <= .004f
										   : contact.grainMm == -1 ),
					   "Lost layer or sky fraction" );
				words.push_back( V4{ .134f, .027f, encoded, float( k ) / 64.f } );
				const V2 mid = words[0].xy + 50.f * V2{ float( i ), float( j ) } +
							   50.f / sub * V2{ float( k % sub ) + .5f, float( k / sub ) + .5f };
				for ( float d : { -.5f, -.4999f, 0.f, .4999f, .5f } )
					for ( float h : { -.02f, 0.f, .05f } ) {
						auto p = mid + 50.f / sub * V2{ d, -d };
						probes.push_back( V4{ p.x, p.y, words[0].z, z + h } );
					}
			}
		}
	words[N + 1] = { .07f, 0, float( words.size() - 1 ), sf::surveyTag() };
	auto probe = probes.size();
	probes.push_back( V4{ -4900.01f, -990.f, -73.f, -2.f } );
	probes.push_back( V4{ 2900.f, -805.f, -73.f, -1.f } );
	probes.push_back( V4{ -1000.f, 2000.f, -64.f, .35f } );
	probes.push_back( V4{ -1000.f, 2000.f, -73.f, -3.1f } );
	NSError* failure = nil;
	auto code = [NSString stringWithContentsOfFile:@"OrraMetal/Game/Physics/StreetFilm.h"
										  encoding:NSUTF8StringEncoding
											 error:&failure];
	check( code != nil, "Missing registered film sampler" );
	code = [code stringByReplacingOccurrencesOfString:@"#pragma once" withString:@""];
	code = [@"#include <metal_stdlib>\nusing namespace metal;\n" stringByAppendingString:code];
	code =
		[code stringByAppendingString:
				  @"\nkernel void checkSurvey(device const float4* field[[buffer(0)]],device const float4* "
				  @"xy[[buffer(1)]],"
				  @"device float4* out[[buffer(2)]],uint i[[thread_position_in_grid]]){float4 p=xy[i];"
				  @"auto a=street_film::sampleAt(field,p.xyz,p.w);"
				  @"out[5*i]=float4(float(a.valid),a.depthCm,a.floorCm,a.levelCm);"
				  @"out[5*i+1]=float4(a.velocityMps,a.coverage,a.skyFraction);"
				  @"out[5*i+2]=float4(a.retainedMm,a.exposedFraction,a.wetness,a.foam);"
				  @"p.z+=p.w;auto "
				  @"b=street_film::sample(field,p.xyz);out[5*i+3]=float4(float(b.valid),b.depthCm,b.levelCm,"
				  @"b.exposedMm);out[5*i+4]=float4(a.grainMm,b.grainMm,b.exposedFraction,b.skyFraction);}\n"];
	auto options = [MTLCompileOptions new];
	if ( @available( macOS 15.0, * ) )
		options.mathMode = safe ? MTLMathModeSafe : MTLMathModeFast;
	auto library = [device newLibraryWithSource:code options:options error:&failure];
	if ( !library )
		NSLog( @"%@", failure );
	check( library != nil, "Film pipeline source" );
	auto program = [device newComputePipelineStateWithFunction:[library newFunctionWithName:@"checkSurvey"]
														 error:&failure];
	auto a = [device newBufferWithBytes:words.data()
								 length:words.size() * sizeof( V4 )
								options:MTLResourceStorageModeShared];
	auto b = [device newBufferWithBytes:probes.data()
								 length:probes.size() * sizeof( V4 )
								options:MTLResourceStorageModeShared];
	auto c = [device newBufferWithLength:probes.size() * 5 * sizeof( V4 ) options:MTLResourceStorageModeShared];
	auto queue = [device newCommandQueue];
	auto command = [queue commandBuffer];
	auto pass = [command computeCommandEncoder];
	[pass setComputePipelineState:program];
	[pass setBuffer:a offset:0 atIndex:0];
	[pass setBuffer:b offset:0 atIndex:1];
	[pass setBuffer:c offset:0 atIndex:2];
	[pass dispatchThreads:MTLSizeMake( probes.size(), 1, 1 )
		threadsPerThreadgroup:MTLSizeMake( program.threadExecutionWidth, 1, 1 )];
	[pass endEncoding];
	[command commit];
	[command waitUntilCompleted];
	check( command.status == MTLCommandBufferStatusCompleted, "Metal did not complete" );
	auto* out = static_cast<const V4*>( c.contents );
	float largest = 0;
	unsigned misses = 0, valid = 0, wet = 0;
	for ( size_t i = 0; i < probes.size(); i++ ) {
		const auto p = probes[i];
		const auto v = sf::sampleAt( words.data(), p.xyz, p.w );
		const auto w = sf::sample( words.data(), p.xyz + V3{ 0, 0, p.w } );
		if ( i >= probe )
			check( !v.valid, "Coordinate crossed an absent support" );
		const V4 ref[] = { { float( v.valid ), v.depthCm, v.floorCm, v.levelCm },
						   { v.velocityMps.x, v.velocityMps.y, v.coverage, v.skyFraction },
						   { v.retainedMm, v.exposedFraction, v.wetness, v.foam },
						   { float( w.valid ), w.depthCm, w.levelCm, w.exposedMm },
						   { v.grainMm, w.grainMm, w.exposedFraction, w.skyFraction } };
		valid += v.valid;
		wet += v.depthCm > 0;
		for ( int j = 0; j < 5; j++ ) {
			float error = simd_reduce_max( simd_abs( out[5 * i + j] - ref[j] ) );
			largest = std::max( largest, error );
			misses += !( error <= 1.e-6f );
		}
	}
	printf( "Metal survey %s, %zu probes (%u surveyed %u wet), %u disagreements, largest %.9g\n",
			safe ? "safe" : "fast", probes.size(), valid, wet, misses, largest );
	fflush( stdout );
	check( !misses && valid > 3000 && wet > 100, "Metal and CPU disagree" );
}

void interfaces() {
	double largest = 0.;
	for ( int i = -3072; i <= 3072; i++ ) {
		const float z = float( i ) / 1024.f;
		const float high = sf::sillLevel( sf::sillCode( z ) );
		check( high >= z && high - z < .002f, "Sill opened during compression" );
	}
	int faces = 0, split = 0;
	// Every wet and open incidence at the common vertex, with all
	// rotations, the two mirrors, dry saddles and one-sided lips.
	for ( unsigned active = 1; active < 16; ++active )
		for ( unsigned barriers = 0; barriers < 16; ++barriers ) {
			sf::Station nodes[4];
			for ( int i = 0; i < 4; ++i ) {
				const bool wet = ( active >> i ) & 1;
				const unsigned x =
					( barriers & ( 1u << ( i & 2 ) ) ) ? sf::closedSill() : sf::sillCode( .125f );
				const unsigned y =
					( barriers & ( 2u << ( ( i & 1 ) * 2 ) ) ) ? sf::sillCode( 2.875f ) : sf::sillCode( .25f );
				nodes[i] = { wet ? .61f + .41f * i : -.07f, x | ( y << 12 ), true, wet };
			}
			auto point = [&]( int i, V2 f ) {
				return sf::reconstruct( nodes[i], nodes[i ^ 1], nodes[i ^ 2], nodes[i ^ 3], f, i & 1 ? -1 : 1,
										i & 2 ? -1 : 1, 8 );
			};
			for ( int i = 0; i < 4; ++i ) {
				auto a = point( i, V2{ 0.f, 0.f } );
				check( a.valid && a.levelCm == nodes[i].levelCm && a.wetPotential == float( nodes[i].wet ),
					   "Lost centre" );
				for ( int axis = 0; axis < 2; ++axis ) {
					int adjacent = i ^ ( 1 << axis );
					if ( adjacent < i || !nodes[i].wet )
						continue;
					const auto e = sf::crossing( nodes[i], nodes[adjacent], 1, axis );
					for ( int j = 0; j <= 16; ++j ) {
						V2 f = { 1.f, 1.f };
						f[1 - axis] = j / 16.f;
						const auto a = point( i, f ), b = point( adjacent, f );
						if ( e.shared ) {
							const double dh = std::abs( a.levelCm - b.levelCm );
							check( dh < 1.e-6 && a.wetPotential == b.wetPotential,
								   "Crack across submerged edge" );
							largest = std::max( largest, dh );
							++faces;
						} else if ( j == 0 ) {
							check( e.front ? ( a.wetPotential == 0.f && a.levelCm == e.sill )
										   : a.levelCm == nodes[i].levelCm,
								   "Wall, crest or dry front leaked" );
							++split;
						}
					}
				}
			}
		}
	printf( "Wet face probes %d closed and dry %d peak %.9g cm\n", faces, split, largest );
}
bool failed = false;
void surfaceTrial( id<MTLDevice> device, bool safe, int n ) {
	constexpr int side = sf::width(), N = side * side, first = 2 * N + 1;
	constexpr int pages = 16;
	const int base = first + pages * n * n * sf::localWords(),
			  end = base + pages * ( sf::wakeCount( n ) + sf::rimWords( n ) );
	std::vector<V4> words( end + 1 ), probes;
	words[0] = { -3900.f, -3900.f, 0, -1.f / .14f };
	words[N + 1] = { .07f, -float( end ), float( base ), sf::surveyTag() };
	const float pitch = 50.f / n;
	int ordinal = 0;
	for ( int j = -2; j < 2; ++j )
		for ( int i = -2; i < 2; ++i ) {
			const int tile = ( side / 2 + i ) + side * ( side / 2 + j ),
					  start = first + ordinal++ * n * n * sf::localWords();
			words[N + 2 + tile] = { float( start ), float( n ), 1.f, 72000.f };
			const int r = sf::rimOffset( base, n, start );
			for ( int y = 0; y < n; ++y )
				for ( int x = 0; x < n; ++x ) {
					const int k = x + n * y;
					const auto xy = ( V2{ float( n * i + x ), float( n * j + y ) } + .5f ) * pitch;
					const float h = 1.f + .00175f * xy.x - .003f * xy.y;
					words[start + 1 + sf::localWords() * k] = { h, 1.f, 0.f, 0.f };
					words[1 + r + k / 4][k % 4] = float( sf::sillCode( -2.4f ) * 4097u );
					for ( float s : { -.499f, -.21f, .0f, .39f, .499f } )
						for ( float t : { -.499f, -.25f, .125f, .498f } ) {
							const V2 p = xy + V2{ s, t } * pitch;
							probes.push_back( V4{ p.x, p.y, 0, 0 } );
						}
				}
		}
	// Exclude the one-sided stencils from the analytic plane check.
	for ( auto p : probes ) {
		auto s = sf::surfaceAt( words.data(), p.xyz );
		if ( simd_reduce_max( simd_abs( p.xy ) ) > 100.f - pitch )
			continue;
		check( s.valid && s.wetPotential == 1.f &&
				   std::abs( s.levelCm - ( 1.f + .00175f * p.x - .003f * p.y ) ) < 2.e-6f,
			   "Wrong level on surveyed plane" );
		check( simd_length( s.gradient - V2{ .00175f, -.003f } ) < 2.e-6f, "Lost slope at page seam" );
	}
	words[N + 1].y = 0.f;
	check( !sf::surfaceAt( words.data(), {} ).valid, "Legacy packet read trailing memory" );
	words[N + 1].y = 1.f - end;
	check( !sf::surfaceAt( words.data(), {} ).valid, "Truncated surface packet accepted" );
	words[N + 1].y = -float( end );
	// A fractional start rounded down used to attach a plausible looking
	// patch to the wrong packet. Fail before reading the sill table.
	const int centrePage = N + 2 + ( side / 2 ) * ( side + 1 );
	const auto sourcePage = words[centrePage];
	for ( float shift : { .25f, 1.f, -.5f } ) {
		words[centrePage].x = sourcePage.x + shift;
		check( !sf::quadrantAt( words.data(), {}, 1, 1 ).valid && !sf::surfaceAt( words.data(), {} ).valid,
			   "Misaligned owner accepted" );
	}
	words[centrePage] = sourcePage;
	// Mixed partial footprints, insulated sites and a steep drainage lip.
	for ( int i = 0; i < pages; ++i ) {
		int start = first + i * n * n * sf::localWords(), r = sf::rimOffset( base, n, start );
		for ( int k = 0; k < n * n; ++k ) {
			auto& h = words[start + 1 + sf::localWords() * k];
			if ( ( k + i ) % 7 == 0 )
				h.xy = V2{ -.25f, 0.f };
			else if ( ( k + 2 * i ) % 5 == 0 )
				h.y = .3f;
			if ( ( k + 3 * i ) % 6 == 0 )
				words[1 + r + k / 4][k % 4] = float( sf::closedSill() + ( sf::sillCode( .83f ) << 12 ) );
			const auto raw = unsigned( words[1 + r + k / 4][k % 4] );
			const unsigned age = ( i * n * n + k ) & 63u;
			const auto packed = raw | ( age << 24 );
			words[1 + r + k / 4][k % 4] = sf::rimLane( packed );
			check( sf::rimContents( words[1 + r + k / 4][k % 4] ) == packed, "Inexact step or crest" );
			const int stamp = 1 + sf::wakeOffset( base, n, start ) + k / 4;
			const float hit = std::bit_cast<float>( sf::positiveBase() + ( 7u << 22 ) + ( 6u << 15 ) + 23u );
			words[stamp][k % 4] = hit;
			words[stamp + sf::siteWords( n )][k % 4] = hit;
			probes.push_back( V4{ ( float( i % 4 - 2 ) * n + k % n + .5f ) * pitch,
								  ( float( i / 4 - 2 ) * n + k / n + .5f ) * pitch, 0.f, 5.f } );
		}
	}
	// Locate the home once. All limits at a sealed or dry edge come from
	// that owner even if a query at the endpoint would cross the edge.
	check( !sf::quadrantAt( words.data(), {}, 0, +1 ).valid &&
			   !sf::quadrantAt( words.data(), {}, +1, -2 ).valid,
		   "Invalid patch directions" );
	for ( int edge = -side * n; edge <= side * n; ++edge ) {
		const auto precise = float( 25. * double( edge ) / double( n ) );
		check( sf::halfSiteCm( edge, n ) == precise, "Displaced street boundary" );
	}
	int dry = 0, open = 0, stopped = 0;
	for ( int y = -2 * n; y < 2 * n; y++ )
		for ( int x = -2 * n; x < 2 * n; x++ ) {
			const V3 centre{ ( float( x ) + .5f ) * pitch, ( float( y ) + .5f ) * pitch, 0.f };
			for ( int sy : { -1, 1 } )
				for ( int sx : { -1, 1 } ) {
					const auto q = sf::quadrantAt( words.data(), centre, sx, sy );
					check( q.valid && q.sx == sx && q.sy == sy && q.halfCm == .5f * pitch &&
							   simd_length( q.centreCm - centre.xy ) < 2.e-5f,
						   "Wrong home site" );
					const auto inner = q.centreCm + .35f * ( q.farCm - q.centreCm );
					const V3 p{ inner.x, inner.y, 0.f };
					const auto inferred = sf::quadrantAt( words.data(), p );
					check( inferred.valid && inferred.sx == sx && inferred.sy == sy && inferred.wet == q.wet &&
							   simd_all( inferred.farCm == q.farCm ) &&
							   simd_all( inferred.centreCm == q.centreCm ),
						   "Reassigned quadrant" );
					for ( int k = 0; k < 4; k++ ) {
						const auto& a = q.corners[k];
						const auto& b = inferred.corners[k];
						check( a.valid && b.valid && a.levelCm == b.levelCm &&
								   a.wetPotential == b.wetPotential && simd_all( a.gradient == b.gradient ),
							   "Inconsistent limit" );
						if ( !q.wet ) {
							check( a.wetPotential == 0.f && simd_all( a.gradient == V2{} ),
								   "Dry site borrowed water" );
							++dry;
						}
					}
					// Use the actual float position that reached the solver. At
					// six sites per tile a 35% point is not representable.
					const double u = sx * ( double( p.x ) * n - ( 50 * x + 25 ) ) / 25.;
					const double v = sy * ( double( p.y ) * n - ( 50 * y + 25 ) ) / 25.;
					const auto& endpoints = q.corners;
					auto z = ( 1. - v ) * ( ( 1. - u ) * endpoints[0].levelCm + u * endpoints[1].levelCm ) +
							 v * ( ( 1. - u ) * endpoints[2].levelCm + u * endpoints[3].levelCm );
					const auto actual = sf::surfaceAt( words.data(), p );
					if ( std::abs( z - actual.levelCm ) >= 5.e-6 )
						fprintf( stderr,
								 "n%d x%d y%d sx%d sy%d p=(%.9g,%.9g) uv=(%.12g,%.12g) actual %.12g expected "
								 "%.12g\n",
								 n, x, y, sx, sy, p.x, p.y, u, v, actual.levelCm, z );
					check( std::abs( z - actual.levelCm ) < 5.e-6, "Local interpolation mismatch" );
					if ( x + sx >= -2 * n && x + sx < 2 * n ) {
						const auto other =
							sf::quadrantAt( words.data(), centre + V3{ sx * pitch, 0, 0 }, -sx, sy );
						check( other.valid && simd_all( q.farCm == other.farCm ), "Crack in X ownership" );
						const auto& a = q.corners[1];
						const auto& b = other.corners[1];
						if ( q.wet && other.wet && a.levelCm != b.levelCm ) {
							check( a.levelCm == q.corners[0].levelCm && b.levelCm == other.corners[0].levelCm,
								   "Sample leaked across a closed sill" );
							++stopped;
						} else if ( q.wet && other.wet ) {
							++open;
						}
					}
					if ( y + sy >= -2 * n && y + sy < 2 * n ) {
						const auto other =
							sf::quadrantAt( words.data(), centre + V3{ 0, sy * pitch, 0 }, sx, -sy );
						check( other.valid && simd_all( q.farCm == other.farCm ), "Crack in Y ownership" );
					}
					for ( int slot = 6; slot < 12; ++slot )
						probes.push_back( V4{ p.x, p.y, p.z, float( slot ) } );
				}
		}
	check( dry && open && stopped, "Insufficient patch controls" );
	printf( "Order %d dry endpoints %d open edges %d stopped %d\n", n, dry, open, stopped );
	probes.push_back( V4{ -200, 2, 0, 6 } );
	probes.push_back( V4{ -200, 7, 0, 0 } );
	probes.push_back( V4{ 0, 0, 3.5f, 0 } );
	probes.push_back( V4{ 0, 0, 0, 0 } );
	// Exercise two receivers under the same hydraulic plane. The first
	// also has the requested backing but a different cover. The site's
	// directory is independent of the current depth and camera origin.
	constexpr unsigned x = 0xf431abd3u, y = 0x16dba736u, stock = 51047u, fines = 40813u;
	auto read = [&]( V3 p, unsigned f ) { return sf::poresAt( words.data(), p, x, y, stock, f ); };
	auto old = read( {}, fines );
	check( !old.supportValid && !old.coverValid, "No pore table accepted" );
	const int sites = sf::siteCount( base, n ), lo = sf::poreFirst( base, n ), last = lo + 2 * sites;
	words.resize( last + 1 );
	words[N + 1].y = -float( last );
	words[1 + end + sites / 4][sites % 4] = float( last );
	auto lane = []( unsigned b ) { return std::bit_cast<float>( sf::positiveBase() + b ); };
	for ( int j = 0; j <= sites; ++j ) {
		words[1 + end + j / 4][j % 4] = float( lo + 2 * j );
		if ( j == sites )
			break;
		words[1 + end + ( j + 1 ) / 4][( j + 1 ) % 4] = float( lo + 2 * j + 2 );
		const unsigned h = ( j * 17u ) % 4096u, k = 4095u - h;
		for ( unsigned alternate : { 1u, 0u } ) {
			const unsigned f = fines - ( alternate << 10 );
			const unsigned z = alternate ? 0u : ( ( h << 6 ) | ( k << 18 ) );
			words[1 + lo + j * 2 + 1 - alternate] = {
				lane( x % 0x40000000u ), lane( ( x >> 30 ) | ( ( y % 0x10000000u ) << 2 ) ),
				lane( ( y >> 28 ) | ( stock << 4 ) | ( ( f % 1024u ) << 20 ) ), lane( ( f >> 10 ) | z ) };
		}
		const int tile = j / ( n * n ), k0 = j % ( n * n );
		V4 pos{ ( tile % 4 - 2 + ( k0 % n + .5f ) / n ) * 50.f, ( tile / 4 - 2 + ( k0 / n + .5f ) / n ) * 50.f,
				0, 1 };
		const auto a = read( pos.xyz, fines ), b = read( pos.xyz, fines - 1024u );
		check( a.supportValid == ( h > 0 ) && a.coverValid == ( k > 0 ) &&
				   std::abs( a.support - sf::poreFraction( h ) ) < 1.e-6f &&
				   std::abs( a.cover - sf::poreFraction( k ) ) < 1.e-6f && !b.supportValid && !b.coverValid,
			   "Pore alias" );
		probes.push_back( pos );
		pos.w = 2.f;
		probes.push_back( pos );
	}

	words[1 + end + sites / 4][sites % 4] -= 1.f;
	auto shortTable = read( {}, fines );
	check( !shortTable.supportValid && !shortTable.coverValid, "Short pore directory" );
	words[1 + end + sites / 4][sites % 4] += 1.f;

	words[1 + end].x += .25f;
	auto shifted = read( {}, fines );
	check( !shifted.supportValid && !shifted.coverValid, "Bad pore start" );
	words[1 + end].x -= .25f;
	probes.push_back( V4{ 0, 0, 7, 1 } );
	probes.push_back( V4{ -250, 2, 0, 1 } );
	// Oblique entry on a moving plane and two different signed paths
	// from each point, including dry, closed and missing neighbours.
	for ( int k = 0; k <= 88; ++k ) {
		const auto v = path_controls::view( k * path_controls::radians, .17 * k );
		probes.push_back( V4{ v.x, v.y, v.z, 3 } );
	}
	for ( int j = -2 * n; j < 2 * n; ++j )
		for ( int i = -2 * n; i < 2 * n; ++i )
			probes.push_back( V4{ ( i + .27f ) * pitch, ( j + .37f ) * pitch, pitch, 4 } );
	NSError* failure = nil;
	auto code = [NSString stringWithContentsOfFile:@"OrraMetal/Game/Physics/StreetFilm.h"
										  encoding:NSUTF8StringEncoding
											 error:&failure];
	check( code != nil, "Missing registered film sampler" );
	for ( NSString* file in @[
			  @"OrraMetal/Game/Lighting/Transport.h", @"OrraMetal/Game/Physics/WetPath.h",
			  @"OrraMetal/Game/Physics/StreetReach.h"
		  ] ) {
		auto header = [NSString stringWithContentsOfFile:file encoding:NSUTF8StringEncoding error:&failure];
		check( header != nil, "Missing wet path interface" );
		code = [[code stringByAppendingString:@"\n"] stringByAppendingString:header];
	}
	// Compile the same headers as the concatenated game shader.
	code = [code stringByReplacingOccurrencesOfString:@"#pragma once" withString:@""];
	code = [@"#include <metal_stdlib>\nusing namespace metal;\n" stringByAppendingString:code];
	code = [code
		stringByAppendingString:
			@"\nkernel void checkSurvey(device const float4* field[[buffer(0)]],device const float4* "
			@"xy[[buffer(1)]],device float4* out[[buffer(2)]],uint i[[thread_position_in_grid]]){auto "
			@"a=street_film::surfaceAt(field,xy[i].xyz);out[i]=float4(a.levelCm,a.wetPotential,a."
			@"gradient);if(!a.valid)out[i]=float4(-10.f);"
			@"if(xy[i].w>0.f){auto m=street_film::poresAt(field,xy[i].xyz,0xf431abd3u,0x16dba736u,51047u,"
			@"xy[i].w==1.f?40813u:39789u);out[i]=float4(float(m.supportValid),float(m.coverValid),m."
			@"support,m.cover);}"
			@"if(xy[i].w==3.f){auto r=wet_path::boundary(xy[i].xyz,float3(0.04f,-.013f,1.f),1.f,1.333f);"
			@"auto k=wet_path::toBed(r.transmitted,.3f,float2(.12f,-.16f));"
			@"out[i]=float4(r.reflectance,k.pathCm,k.offsetCm);}"
			@"if(xy[i].w==4.f){auto p=float3(xy[i].xy,0.f);"
			@"auto b=p+xy[i].z*float3(1.37f,-.82f,0.f),c=p+xy[i].z*float3(-2.f,1.f,0.f);"
			@"out[i]=float4(float(street_film::joinedSegment(field,p,b)),float(street_film::joinedSegment("
			@"field,b,p)),"
			@"float(street_film::joinedSegment(field,p,c)),float(street_film::joinedSegment(field,c,p)));}"
			@"if(xy[i].w==5.f){street_film::StrikeField r{};"
			@"auto a=street_film::placedSurface<true>(field,xy[i].xyz,r);"
			@"out[i]=float4(r.own.recentAgeSeconds,r.own.precedingAgeSeconds,a.levelCm,a.wetPotential);}"
			@"if(xy[i].w>=6.f){auto q=street_film::quadrantAt(field,xy[i].xyz);uint k=uint(xy[i].w)-6u;"
			@"if(!q.valid)out[i]=float4(-20.f);else if(k<4u){auto b=q.corners[k];"
			@"out[i]=float4(b.levelCm,b.wetPotential,b.gradient);}"
			@"else if(k==4)out[i]=float4(q.centreCm,q.farCm);"
			@"else out[i]=float4(float(q.sx),float(q.sy),q.halfCm,float(q.wet));}}\n"];
	auto options = [MTLCompileOptions new];
	if ( @available( macOS 15.0, * ) )
		options.mathMode = safe ? MTLMathModeSafe : MTLMathModeFast;
	auto library = [device newLibraryWithSource:code options:options error:&failure];
	if ( !library )
		NSLog( @"%@", failure );
	check( library != nil, "Film pipeline source" );
	auto program = [device newComputePipelineStateWithFunction:[library newFunctionWithName:@"checkSurvey"]
														 error:&failure];
	auto a = [device newBufferWithBytes:words.data()
								 length:words.size() * sizeof( V4 )
								options:MTLResourceStorageModeShared];
	auto b = [device newBufferWithBytes:probes.data()
								 length:probes.size() * sizeof( V4 )
								options:MTLResourceStorageModeShared];
	auto c = [device newBufferWithLength:probes.size() * sizeof( V4 ) options:MTLResourceStorageModeShared];
	auto queue = [device newCommandQueue];
	auto command = [queue commandBuffer];
	auto pass = [command computeCommandEncoder];
	[pass setComputePipelineState:program];
	[pass setBuffer:a offset:0 atIndex:0];
	[pass setBuffer:b offset:0 atIndex:1];
	[pass setBuffer:c offset:0 atIndex:2];
	[pass dispatchThreads:MTLSizeMake( probes.size(), 1, 1 )
		threadsPerThreadgroup:MTLSizeMake( program.threadExecutionWidth, 1, 1 )];
	[pass endEncoding];
	[command commit];
	[command waitUntilCompleted];
	check( command.status == MTLCommandBufferStatusCompleted, "Metal did not complete" );
	auto* out = static_cast<const V4*>( c.contents );
	float largest = 0;

	unsigned misses = 0;
	for ( size_t i = 0; i < probes.size(); ++i ) {
		auto s = sf::surfaceAt( words.data(), probes[i].xyz );
		V4 wanted =
			s.valid ? V4{ s.levelCm, s.wetPotential, s.gradient.x, s.gradient.y } : V4{ -10, -10, -10, -10 };
		if ( probes[i].w > 0.f ) {
			auto m = read( probes[i].xyz, probes[i].w == 1.f ? fines : fines - 1024u );
			wanted = V4{ float( m.supportValid ), float( m.coverValid ), m.support, m.cover };
		}
		if ( probes[i].w == 3.f ) {
			const auto r = physics::wet_path::boundary( probes[i].xyz, { .04f, -.013f, 1.f }, 1.f, 1.333f );
			const auto k = physics::wet_path::toBed( r.transmitted, .3f, { .12f, -.16f } );
			wanted = V4{ r.reflectance, k.pathCm, k.offsetCm.x, k.offsetCm.y };
		}
		if ( probes[i].w == 4.f ) {
			const V3 p{ probes[i].x, probes[i].y, 0.f };
			const auto b = p + pitch * V3{ 1.37f, -.82f, 0.f }, c = p + pitch * V3{ -2.f, 1.f, 0.f };
			auto reaches = [&]( V3 k, V3 j ) { return float( sf::joinedSegment( words.data(), k, j ) ); };
			wanted = V4{ reaches( p, b ), reaches( b, p ), reaches( p, c ), reaches( c, p ) };
			check( wanted.x == wanted.y && wanted.z == wanted.w, "One-sided wet connection" );
		}
		if ( probes[i].w == 5.f ) {
			sf::StrikeField t{};
			const auto a = sf::placedSurface<true>( words.data(), probes[i].xyz, t );
			wanted = V4{ t.own.recentAgeSeconds, t.own.precedingAgeSeconds, a.levelCm, a.wetPotential };
		}
		if ( probes[i].w >= 6.f ) {
			const auto q = sf::quadrantAt( words.data(), probes[i].xyz );
			const auto k = int( probes[i].w ) - 6;
			if ( !q.valid )
				wanted = { -20.f, -20.f, -20.f, -20.f };
			else if ( k < 4 ) {
				auto a = q.corners[k];
				wanted = V4{ a.levelCm, a.wetPotential, a.gradient.x, a.gradient.y };
			} else if ( k == 4 )
				wanted = V4{ q.centreCm.x, q.centreCm.y, q.farCm.x, q.farCm.y };
			else
				wanted = V4{ float( q.sx ), float( q.sy ), q.halfCm, float( q.wet ) };
		}
		auto error = simd_reduce_max( simd_abs( out[i] - wanted ) );
		if ( !( error <= 3.e-6f ) && misses < 3 )
			printf( "DETAIL n%d x%.8g y%.8g CPU %.9g %.9g %.9g %.9g MSL %.9g %.9g %.9g %.9g\n", n, probes[i].x,
					probes[i].y, wanted.x, wanted.y, wanted.z, wanted.w, out[i].x, out[i].y, out[i].z,
					out[i].w );
		misses += !( error <= 3.e-6f );
		largest = std::max( largest, error );
	}
	printf( "Continuous surface %s n%d %zu probes %u misses peak %.9g\n", safe ? "safe" : "fast", n,
			probes.size(), misses, largest );
	fflush( stdout );
	if ( misses )
		failed = true;
}
} // namespace
int main() {
	@autoreleasepool {
		auto d = MTLCreateSystemDefaultDevice();
		check( d != nil, "No native Metal device" );
		path_controls::verify();
		interfaces();
		for ( int n : { 2, 4, 6, 8 } )
			for ( bool safe : { true, false } )
				surfaceTrial( d, safe, n );
		ranges();
		trial( d, true );
		trial( d, false );
		check( !failed, "Wrong Metal pavement gradient" );
	}
}
