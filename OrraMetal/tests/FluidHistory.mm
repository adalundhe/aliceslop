#include "OrraPrecipitation.h"
// Compare the actual hydraulic submission to signed CPU observations.
// Use the same local origin for geometry. Expose both history slots.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Game/Physics/District.hpp"
#include "Game/Physics/Air.hpp"
#include <cmath>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <chrono>
#include <string>
using namespace orra;
using namespace orra::physics;
namespace {
void require( bool ok, const char* what, NSError* error = nil ) {
	if ( !ok )
		throw std::runtime_error( std::string( what ) +
								  ( error ? error.localizedDescription.UTF8String : "" ) );
}
std::string source( const std::string& path ) {
	std::ifstream x( path );
	require( bool( x ), "Missing surface input" );
	return std::string{ std::istreambuf_iterator<char>( x ), std::istreambuf_iterator<char>() } + "\n";
}
struct Read {
	V4 grid, prior, variance, wind, margin, contact;
};
struct LongWaveProbe {
	id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
	id<MTLComputePipelineState> pipe;
	id<MTLCommandQueue> queue;
	LongWaveProbe( const std::string& dir ) {
		require( gpu != nil, "Missing Metal" );
		std::string program =
			"#include <metal_stdlib>\nusing namespace metal;\n" +
			source( dir + "/Game/Physics/FluidFilter.h" ) + source( dir + "/Game/Physics/FluidGravity.h" ) +
			source( dir + "/Game/Physics/FluidMargin.h" ) + source( dir + "/Game/Physics/Fluid.metal" ) +
			R"MSL(
   struct Read{float4 grid,prior,variance,wind,margin,contact;};
   struct TideTestVarying{float4 p [[position]];float4 grid,prior;};
   vertex TideTestVarying tideVertex(uint id[[vertex_id]],const device float4* q[[buffer(0)]],
                          const device float4* water[[buffer(12)]],const device float4* history[[buffer(13)]]){
     float3 p=q[id].xyz;
     return {float4(p,1.f),fluidGridAt(water,p),fluidGridAt(history,p)};
   }
   kernel void tideProbe(uint i[[thread_position_in_grid]],const device float4* q[[buffer(0)]],
     const device float4* water[[buffer(1)]], const device float4* history[[buffer(2)]],
     constant float4& delta[[buffer(3)]],device Read* dst[[buffer(4)]]){
      float3 p=q[i].xyz;
      dst[i].grid=fluidGridAt(water,p);
      dst[i].prior=fluidGridAt(history,p+delta.xyz);
      dst[i].wind=0;
      dst[i].variance=0;
      uint count=uint(water[0].x);
      uint wind=uint(water[0].y);
      dst[i].margin=0;
      dst[i].contact=0;
      auto extra=fluidExtension(water);
      if(extra.z>0.f)for(uint j=0;j<count;++j){
          float4 b=water[1+3*j],grid=water[2+3*j];
          float2 x=p.xy-b.xy,u=x*grid.xy;
          if(abs(p.z-b.z)>.25f||any(u<0.f)||any(u>grid.zw+.0001f))continue;
          auto info=water[uint(extra.z)+j];
          auto wall=fluid_margin::nearest(water,info,x,u,uint(grid.z),uint(grid.w),dst[i].grid.z);
          float2 slope=fluid_margin::contact(wall,float2(.32,.05),float2(.14,.69),info.w);
          float height=extra.y>0?fluid_gravity::sample(water,water[uint(extra.y)+j],x,grid,0,0,true).heightCm:0;
          dst[i].margin=float4(wall.inward,wall.extinctionCm>0.f?wall.gapCm:0.f,wall.tangentU);
          dst[i].contact=float4(slope,wall.extinctionCm,height);
          break;
      }
      for(uint j=0;j<count&&wind;++j){
         float4 box=water[1+3*j],cells=water[2+3*j];
         float2 d=p.xy-box.xy,uv=d*cells.xy;
         if(abs(p.z-box.z)>.25f||any(uv<0.f)||any(uv>cells.zw+.0001f))continue;
         float2 n=0,m=0;
         float a=fluidWind(water,wind+j,d,uv,cells.zw,float2(0),float2(0),n);
         float b=fluidWind(water,wind+j,d,uv,cells.zw,float2(.65f,.45f),float2(-.8f,1.4f),m);
         dst[i].variance=float4(a,b,0,0);dst[i].wind=float4(n,m);break;
      }
   })MSL";
		NSError* e = nil;
		auto lib = [gpu newLibraryWithSource:@( program.c_str() ) options:nil error:&e];
		require( lib != nil, "Hydraulic MSL ", e );
		require( [lib newFunctionWithName:@"tideVertex"] != nil, "Grid sampler is unavailable to geometry" );
		pipe = [gpu newComputePipelineStateWithFunction:[lib newFunctionWithName:@"tideProbe"] error:&e];
		require( pipe != nil, "Missing test pipeline", e );
		queue = [gpu newCommandQueue];
	}
	std::vector<Read> run( const std::vector<V4>& q, const std::vector<V4>& w, const std::vector<V4>& prior,
						   V3 shift ) {
		auto command = [queue commandBuffer];
		auto e = [command computeCommandEncoder];
		[e setComputePipelineState:pipe];
		const std::vector<V4>* values[]{ &q, &w, &prior };
		for ( int i = 0; i < 3; ++i ) {
			auto b = [gpu newBufferWithBytes:values[i]->data()
									  length:values[i]->size() * sizeof( V4 )
									 options:MTLResourceStorageModeShared];
			require( b != nil, "Invalid water test buffer" );
			[e setBuffer:b offset:0 atIndex:i];
		}
		V4 delta = simd_make_float4( shift, 0 );
		[e setBytes:&delta length:sizeof( V4 ) atIndex:3];
		auto output = [gpu newBufferWithLength:q.size() * sizeof( Read ) options:MTLResourceStorageModeShared];
		[e setBuffer:output offset:0 atIndex:4];
		[e dispatchThreads:MTLSizeMake( q.size(), 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];
		[e endEncoding];
		[command commit];
		[command waitUntilCompleted];
		require( !command.error, "Water test compute ", command.error );
		const auto* a = static_cast<const Read*>( output.contents );
		return std::vector<Read>( a, a + q.size() );
	}
};
std::vector<V4> pack( FluidWorld& f, V3 d, WaterHistory* history = nullptr, bool cut = false ) {
	std::vector<V4> w( f.maxWords );
	size_t size = f.pack( w, d, history, cut );
	require( size && size <= w.size(), "Water pack" );
	w.resize( size );
	return w;
}

void waterline( LongWaveProbe& probe ) {
	auto sea = std::make_unique<FluidWorld>();
	const FluidBox reach{ 41, { -1540, -760, -220 }, { 2760, 1060, -20 }, 1002.f };
	require( sea->setWater( std::span( &reach, 1 ) ), "Empty margin" );
	// Two vertical skins and one raked wall, preloaded origin not
	// centered on the water. The test pier is narrower than a cell.
	const water::Skin faces[] = { { 41,
									2,
									{ -1540, -610, -220 },
									{ 2760, -610, -220 },
									{ -1540, -590, 180 },
									{ 2760, -590, 180 },
									&resources::Waterline::Timber },
								  { 41,
									3,
									{ -100, -100, -120 },
									{ -62, -100, -120 },
									{ -100, -100, 80 },
									{ -62, -100, 80 },
									&resources::Waterline::Metal },
								  { 41,
									3,
									{ -62, -100, -120 },
									{ -62, -55, -120 },
									{ -62, -100, 80 },
									{ -62, -55, 80 },
									&resources::Waterline::Metal },
								  { 41,
									3,
									{ -62, -55, -120 },
									{ -100, -55, -120 },
									{ -62, -55, 80 },
									{ -100, -55, 80 },
									&resources::Waterline::Metal },
								  { 41,
									3,
									{ -100, -55, -120 },
									{ -100, -100, -120 },
									{ -100, -55, 80 },
									{ -100, -100, 80 },
									&resources::Waterline::Metal },
								  { 41,
									4,
									{ 410, -90, -120 },
									{ 410, 260, -120 },
									{ 460, -90, 80 },
									{ 460, 260, 80 },
									&resources::Waterline::Masonry } };
	sea->setMargins( faces );
	require( !sea->needsStep( earth ), "Static water requested integration" );
	float gap = 0, normalError = 0, derivative = 0, levelError = 0, meshError = 0, high = 0;
	unsigned visits = 0, reject = 0, walls = 0, masked = 0, bad = 0;
	for ( int phase = 0; phase < 4; ++phase )
		@autoreleasepool {
			if ( phase == 1 )
				sea->conditionWind( V3{ 12, 2, 0 }, earth );
			if ( phase == 2 )
				require( sea->disturb( V3{ 439, 30, -20 }, V3{ 0, 0, -22 }, 26 ), "Wake at rake" );
			for ( int k = 0; k < 5; ++k )
				if ( sea->needsStep( earth ) )
					sea->step( earth );
			const V3 off = phase == 3 ? V3{ -1875, 398, 57 } : V3{};
			const auto w = pack( *sea, off );
			const auto more = w[size_t( -w[0].w )];
			const V4 shore = w[size_t( more.z )], cells = w[2];
			require( more.z > 0 && shore.x > 0 && shore.w > 0, "Absent wetted face" );
			std::vector<V4> q;
			for ( int y = 0; y < 48; ++y )
				for ( int j = -36; j < 250; ++j ) {
					const float edge = .0097f * j;
					const V3 p[] = { { 435.f + edge, -70 + 3.f * y, -20 },
									 { -100.f - edge, -100.f + y, -20 },
									 { -80.f - edge, -55.f + edge, -20 },
									 { 500.f + 10 * y, -600.f - edge, -20 } };
					for ( auto v : p )
						q.push_back( simd_make_float4( v + off, 0 ) );
				}
			auto result = probe.run( q, w, w, V3{} );
			for ( size_t j = 0; j < q.size(); ++j ) {
				const V3 p = q[j].xyz - off;
				const auto& r = result[j];
				const V2 delta = q[j].xy - w[1].xy;
				auto resolved = more.y > 0 ? fluid_gravity::sample( w.data(), w[size_t( more.y )], delta, cells,
																	{}, {}, true )
										   : fluid_gravity::Sample{};
				const auto actual = sea->sample( p );
				// The closed pier and points on an actual surveyed segment
				// are solid. The visible side of each still measures displacement.
				const bool inside = ( p.x >= -100.f && p.x <= -62.f && p.y >= -100.f && p.y <= -55.f ) ||
									( p.x == 435.f && p.y >= -90.f && p.y <= 260.f ) || p.y == -600.f;
				if ( inside == actual.valid ) {
					if ( ++bad < 8 )
						std::fprintf( stderr, "phase %d mismatch %.9g %.9g v%d\n", phase, p.x, p.y,
									  actual.valid );
				}
				if ( actual.valid ) {
					const float expected = ( actual.surfaceCm - reach.highCm.z ) + resolved.heightCm;
					const float e = std::abs( r.grid.z - expected );
					if ( e > .002f && e > levelError )
						std::fprintf( stderr, "phase %d mismatch height %.9g %.9g e%.9g\n", phase, p.x, p.y,
									  e );
					levelError = std::max( levelError, e );
				} else
					++masked;
				meshError = std::max( meshError, std::abs( r.contact.w - resolved.heightCm ) );
				high = std::max( high, std::abs( r.grid.z ) );
				require( std::abs( r.grid.z ) <= sea->gridBoundCm() + .0001f,
						 "Wave rose past its visibility bound" );
				auto witness = fluid_margin::nearest( w.data(), shore, delta, delta * cells.xy,
													  unsigned( cells.z ), unsigned( cells.w ), r.grid.z );
				if ( witness.extinctionCm <= 0 ) {
					require( r.contact.z == 0 && r.margin.z == 0, "Unexpected waterline response" );
					++reject;
				} else {
					require( r.contact.z == witness.extinctionCm, "Wrong waterline material" );
					gap = std::max( gap, std::abs( witness.gapCm - r.margin.z ) );
					normalError = std::max( normalError, simd_length( witness.inward - r.margin.xy ) );
					auto slope = fluid_margin::contact( witness, V2{ .32f, .05f }, V2{ .14f, .69f }, shore.w );
					derivative = std::max( derivative, simd_length( slope - r.contact.xy ) );
					walls += simd_length_squared( slope ) > .025f;
				}
				++visits;
			}
		}
	std::printf( "Wet perimeter %u samples, %u excluded, %u resolved. Gap %.6g cm, normal %.6g, slope %.6g, "
				 "wave %.6g, level %.6g cm, peak %.6g cm\n",
				 visits, reject, walls, gap, normalError, derivative, meshError, levelError, high );
	std::fflush( stdout );
	std::fprintf( stderr, "Probe solids=%d, wrong-side=%d\n", masked, bad );
	require( !bad && masked && visits > masked && reject && walls && gap < .001f && normalError < .001f &&
				 derivative < .002f && meshError < .001f && levelError < .002f,
			 "Contact registration or wave height mismatch" );
}

void history( LongWaveProbe& g ) {
	auto owner = std::make_unique<FluidWorld>();
	auto& f = *owner;
	constexpr FluidBox boxes[]{ { 1, { -820, -190, -260 }, { 0, 220, -60 }, 1000.f },
								{ 2, { 0, -190, -260 }, { 830, 220, -60 }, 1000.f } };
	require( f.setWater( boxes ), "Linked water reaches" );
	const auto empty = pack( f, {} );
	const V3 gravity{ 0, 0, -9.81f };
	V3 previousOrigin{};
	std::vector<V4> prior = empty;
	std::vector<float> heights;
	float maxHeight = 0, error = 0, priorError = 0;
	size_t checked = 0, touched = 0;
	for ( int frame = 0; frame < 22; ++frame )
		@autoreleasepool {
			if ( frame == 2 || frame == 8 )
				require( f.disturb( V3{ -18, 37, -60 }, V3{ 17, 32, -11 }, 54 ), "Impulse at outlet" );
			for ( int j = 0; j < frame % 5; ++j )
				f.step( gravity );
			const V3 origin = frame < 5 ? V3{} : frame < 14 ? V3{ 2500, -2500, 0 } : V3{ -2500, 2500, 0 };
			const bool cut = frame == 0 || frame == 12;
			auto w = pack( f, -origin );
			std::vector<V4> p;
			std::vector<float> expected;
			for ( int y = -189; y < 220; y += 6 )
				for ( int x = -819; x < 830; x += 9 ) {
					V3 v{ float( x ), float( y ), -60.f };
					const auto z = f.sample( v );
					require( z.valid, "Lost outlet probe" );
					expected.push_back( z.surfaceCm - v.z );
					p.push_back( simd_make_float4( v - origin, 0 ) );
				}
			const auto data = g.run( p, w, cut ? w : prior, cut ? V3{} : origin - previousOrigin );
			for ( size_t i = 0; i < p.size(); ++i ) {
				const auto& pixel = data[i];
				require( simd_all( simd_abs( pixel.grid ) < 1.e5f ), "Invalid grid texel" );
				const float z = std::abs( pixel.grid.z );
				require( z <= f.gridBoundCm() + 1.e-5f, "Exceeded published elevation bound" );
				maxHeight = std::max( maxHeight, z );
				error = std::max( error, std::abs( expected[i] - pixel.grid.z ) );
				priorError =
					std::max( priorError, std::abs( ( cut ? expected : heights )[i] - pixel.prior.z ) );
				++checked;
				touched += z > .01f;
			}
			prior = std::move( w );
			heights = std::move( expected );
			previousOrigin = origin;
		}
	printf( "Heights %zu probes %zu displaced >0.1 mm peak %.7f cm. Current and prior max error %.9g %.9g cm\n",
			checked, touched, maxHeight, error, priorError );
	require( touched && error < .002f && priorError < .002f, "Height or prior mismatch" );
}
struct Stats {
	double x = 0, y = 0, wind = 0, resolved = 0, missing = 0, sign = 0, rain = 0;
	unsigned n = 0, blank = 0;
	void take( const Read& a, const water::WindSample& b, float c ) {
		++n;
		blank += b.variance <= 0;
		x += a.grid.z * a.grid.z;
		y += simd_length_squared( a.grid.xy );
		wind += b.variance;
		resolved += simd_length_squared( a.wind.zw );
		missing += a.variance.y;
		sign += b.heightCm * b.heightCm;
		rain += c;
	}
	void print( const char* name ) const {
		if ( !n )
			return;
		printf( "  %s n=%u dormant=%u height mm %.6g grid slope %.5g wind mm %.5g wind RMS %.5g filtered %.5g "
				"missing %.5g rain %.5g\n",
				name, n, blank, 10 * sqrt( x / n ), sqrt( y / n ), 10 * sqrt( sign / n ), sqrt( wind / n ),
				sqrt( resolved / n ), sqrt( missing / n ), sqrt( rain / n ) );
	}
};
void dock( LongWaveProbe& gpu, int climate ) {
	auto city = std::make_unique<City>();
	auto area = std::make_unique<District>();
	auto water = std::make_unique<FluidWorld>();
	constexpr V3 eye{ 10545, 2470, 0 };
	const V3 origin = districtOrigin( eye );
	city->startWeather( climate );
	city->stream( eye );
	area->load( *city, origin, *water );
	water->setShelter( area->shelter );
	auto air = city->climate( eye, false );
	water->conditionWind( air.windMps, earth, airDensityKgM3( air.airC, air.relativeHumidity ) );
	WaterHistory hist{};
	std::vector<V4> q;
	for ( int y = 1751; y < 3320; y += 8 )
		for ( int x = 10806; x < 12961; x += 8 )
			q.push_back( simd_make_float4( V3{ float( x ), float( y ), -57 } - origin, 0 ) );
	std::vector<V4> w;
	for ( int step = 0; step <= 192; ++step )
		@autoreleasepool {
			if ( step ) {
				city->weatherFor( 1. / SimulationHz );
				air = city->climate( eye, false );
				water->setWind( air.windMps, airDensityKgM3( air.airC, air.relativeHumidity ) );
				water->setRain( FOrraPrecipitation::LiquidKgM2S( air.liquid() ) );
				if ( water->needsStep( earth ) )
					water->step( earth );
			}
			if ( step & 1 )
				continue;
			w = pack( *water, V3{}, &hist, !step );
			if ( step != 0 && step != 76 && step != 134 && step != 192 )
				continue;
			const auto samples = gpu.run( q, w, w, V3{} );
			Stats all, near, pile, hull, intake;
			float worst = 0;
			size_t active = 0, quiet = 0;
			double rms = 0;
			for ( size_t j = 0; j < q.size(); ++j ) {
				const auto p = q[j].xyz;
				auto b = water->windSample( p );
				const float rain = water->rainSample( p ).variance;
				const auto point = p + origin;
				all.take( samples[j], b, rain );
				if ( !step ) {
					const float d = simd_length( b.slope - samples[j].wind.xy );
					require( std::isfinite( d ), "invalid directional power" );
					worst = std::max( worst, d );
					rms += double( d ) * d;
					if ( simd_length( b.slope ) > 0 )
						++active;
					else
						++quiet;
				}
				if ( point.x < 10885 || point.y < 1830 || point.y > 3240 )
					near.take( samples[j], b, rain );
				float h = simd_length( point.xy - V2{ 11467, 2766 } );
				if ( h > 18 && h < 70 )
					pile.take( samples[j], b, rain );
				if ( point.x > 11431 && point.x < 12035 && point.y > 2690 && point.y < 2795 )
					hull.take( samples[j], b, rain );
				if ( point.x > 11040 && point.x < 11700 && point.y > 2320 && point.y < 2620 )
					intake.take( samples[j], b, rain );
			}
			printf( "Climate %d f%d, wind %.5g %.5g %.5g m/s rain %.5g, %zu words, %d descriptors, %d wind, %d "
					"rain. Max %.8g cm\n",
					climate, step / 2, air.windMps.x, air.windMps.y, air.windMps.z, air.liquid(), w.size(),
					int( w[0].x ), int( w[0].y ), int( w[0].z ), water->gridBoundCm() );
			if ( !step ) {
				std::fprintf( stderr, "Clim %d wet %zu quiet %zu CPU Metal %.9g rms %.9g\n", climate, active,
							  quiet, worst, std::sqrt( rms / q.size() ) );
				require( worst < .0001f, "directional boundary diverged" );
			}
			all.print( "whole" );
			near.print( "near bank" );
			pile.print( "pile outer" );
			hull.print( "hull edge" );
			intake.print( "approach" );
		}
}
} // namespace
int main( int argc, const char** argv ) {
	@autoreleasepool {
		require( argc == 2, "Expected water shader directory" );
		auto g = std::make_unique<LongWaveProbe>( argv[1] );
		history( *g );
		waterline( *g );
		for ( int climate : { 2180, 2375, 104 } )
			dock( *g, climate );
	}
}
