#pragma once
// Compare the actual clustered and material shaders against the CPU light.
// Distinguish a narrow lobe from an emitter footprint and from underflow.
#import <Metal/Metal.h>
#include "SurfaceHeader.hpp"
#include "Engine/Color/SpectralOptics.h"
#include "Engine/Render/PBR/ClusteredPBR.hpp"
#include "Engine/Render/Visuals/AaaShadingModels.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace surface_width {
using namespace engine::render;
using namespace engine::render::visuals;
constexpr const char* kernel = R"msl(
kernel void measureWidth(device const float4* args [[buffer(0)]],
                         constant engine::render::visuals::AaaShadingUniforms& u [[buffer(1)]],
                         device float4* results [[buffer(2)]],
                         device float4* rays [[buffer(3)]],
                         device float4* layers [[buffer(4)]],
device float4* films [[buffer(5)]],
 constant engine::render::visuals::AaaShadingUniforms& dry [[buffer(6)]],device float4* disabled [[buffer(7)]],
                         uint k [[thread_position_in_grid]]) {
    using namespace engine::render::visuals;
    const float4 a=args[k];
const float r0[]={0.f,.00001f,.04f,.2f,.45f,.56f,.92f,.975f,.9999f,1.f};
const float f0Test=r0[k%10];
const float conductor=float(k/10%5)*.25f;
const auto substrate=engine::color::optics::optics_detail::filmSubstrate(f0Test,conductor);
const auto thin=engine::color::optics::evalBelcourBarlaThinFilmRgb(a.y,420.f,1.95f,float3(f0Test),conductor);
films[k]=float4(substrate.re,substrate.im,min(thin.x,min(thin.y,thin.z)),max(thin.x,max(thin.y,thin.z)));
    const float3 n=float3(0,0,1), t=float3(1,0,0);
    const float3 v=float3(sqrt(max(0.f,1.f-a.y*a.y)),0,a.y);
    const float3 l=float3(-v.x,0,a.y);
    const float weight=a.w>0?0.5f:0.f;
    const float r=weight>0?0.32f:a.x;
    const auto m=pbr_detail::prepareMaterial(half3(0),0.h,r,float4(weight,a.x,0,1),a.y);
    const float cluster=pbr_detail::evaluatePbrBrdf(m,n,v,l,a.y,a.y,a.z).x;
    const auto coated=aaa_detail::evaluateUnifiedAaaBrdf(
        float3(0),0.f,r,n,t,0.f,v,l,0.f,1.5f,weight,a.x,0.f,0.f,
        kAaaLobeBasePbr|kAaaLobeClearcoat,u);
    const auto stretched=aaa_detail::evaluateUnifiedAaaBrdf(
        float3(0),0.f,a.x,n,t,-0.55f,v,l,0.f,1.5f,0.f,0.f,0.f,0.f,
        kAaaLobeBasePbr|kAaaLobeAnisotropic,u);
    const float2 xi=float2(a.w>0.f?.4f:.125f, a.z>0.f?.25f:0.f);
    const float3 sampled=::engine::render::microfacet::reflectionDirection(v,n,a.x,xi);
    const float3 delta=::engine::render::microfacet::reflectionDirection(v,n,0.f,xi);
    const float3 supplied=::engine::render::microfacet::reflectionDirection(v,n,a.x,xi,true);
    // A real wet stack, a neutral relay, signed wear and crystalline grains use separate widths.
    auto surf = makeNeutralAaaLiquidDecayState();
    const auto water = engine::physics::thermo::makeBuiltinLiquidSpecies(engine::physics::thermo::kLiquidSpeciesFreshWater);
    const auto neutral=aaa_detail::evaluateWetStainedDecayedAaaBrdf(
        float3(0),0.f,r,n,t,0.f,v,l,0.f,1.5f,weight,a.x,0.f,0.f,
        kAaaLobeBasePbr|kAaaLobeClearcoat,surf,water,false,u,a.x);
    surf.decayRoughDelta = a.w>0.f? .01f:-.01f;
    const float before=a.x-surf.decayRoughDelta;
    const auto worn=aaa_detail::evaluateWetStainedDecayedAaaBrdf(
        float3(0),0.f,before,n,t,0.f,v,l,0.f,1.5f,0.f,0.f,0.f,0.f,
        kAaaLobeBasePbr,surf,water,false,u,a.x);
    surf.decayGlintBoost=1.f;
    const auto crystals=aaa_detail::evaluateWetStainedDecayedAaaBrdf(
        float3(0),0.f,before,n,t,0.f,v,l,0.f,1.5f,0.f,0.f,0.f,0.f,
        kAaaLobeBasePbr,surf,water,false,u,a.x);
    const auto inactiveWear=aaa_detail::evaluateWetStainedDecayedAaaBrdf(
 float3(0),0.f,before,n,t,0.f,v,l,0.f,1.5f,0.f,0.f,0.f,0.f,
 kAaaLobeBasePbr,surf,water,false,dry,a.x);
 const auto plain=aaa_detail::evaluateUnifiedAaaBrdf(
 float3(0),0.f,before,n,t,0.f,v,l,0.f,1.5f,0.f,0.f,0.f,0.f,kAaaLobeBasePbr,dry);
 surf=makeNeutralAaaLiquidDecayState();
    surf.filmThicknessMm=1.f;
    const auto pool=aaa_detail::evaluateWetStainedDecayedAaaBrdf(
        float3(0),1.f,.52f,n,t,0.f,v,l,0.f,1.5f,0.f,.16f,0.f,0.f,
        kAaaLobeBasePbr|kAaaLobeLiquidFilm,surf,water,true,u,a.x);
    const auto inactivePool=aaa_detail::evaluateWetStainedDecayedAaaBrdf(
 float3(0),1.f,.52f,n,t,0.f,v,l,0.f,1.5f,0.f,.16f,0.f,0.f,
 kAaaLobeBasePbr|kAaaLobeLiquidFilm,surf,water,true,dry,a.x);
 const auto noPool=aaa_detail::evaluateUnifiedAaaBrdf(
 float3(0),1.f,.52f,n,t,0.f,v,l,0.f,1.5f,0.f,.16f,0.f,0.f,kAaaLobeBasePbr,dry);
 disabled[k]=float4(inactiveWear.specCos.x,plain.specCos.x,inactivePool.specCos.x,noPool.specCos.x);
 layers[k]=float4(neutral.specCos.x,worn.specCos.x,crystals.specCos.x,pool.specCos.x);
    rays[k]=float4(sampled, distance(delta,l)+distance(supplied,l));
    results[k]=float4(cluster,coated.specCos.x,stretched.specCos.x,
                      aaa_detail::distributionGGX(::engine::render::microfacet::angle(n,n,1.f),a.x*a.x));
}
)msl";

inline std::string source( const std::string& root ) {
	auto read = []( const std::string& path ) {
		std::ifstream file( path );
		if ( !file )
			throw std::runtime_error( path );
		std::string contents;
		for ( std::string line; std::getline( file, line ); )
			if ( line != "#pragma once" )
				contents += line + "\n";
		return contents;
	};
	std::string text;
	for ( auto part : { "Rays/SceneRay.metal", "PBR/ClusteredPBR.h", "PBR/ClusteredPBR.metal",
						"Visuals/AaaShadingModels.h", "Visuals/AaaShadingModels.metal" } ) {
		const std::string path = root + "/Engine/Render/" + part;
		text += render_test::surfaceHeader( path, read( path ), read );
	}
	return text + kernel;
}

inline int run( id<MTLDevice> gpu, id<MTLCommandQueue> queue, const std::string& root, bool fast ) {
	NSError* error = nil;
	auto options = [MTLCompileOptions new];
	options.mathMode = fast ? MTLMathModeFast : MTLMathModeSafe;
	options.mathFloatingPointFunctions =
		fast ? MTLMathFloatingPointFunctionsFast : MTLMathFloatingPointFunctionsPrecise;
	const auto src = source( root );
	id<MTLLibrary> lib =
		[gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()] options:options error:&error];
	if ( !lib )
		throw std::runtime_error( error.localizedDescription.UTF8String );
	auto fn = [lib newFunctionWithName:@"measureWidth"];
	if ( !fn )
		throw std::runtime_error( "Width kernel unavailable" );
	auto pipe = [gpu newComputePipelineStateWithFunction:fn error:&error];
	if ( !pipe )
		throw std::runtime_error( error.localizedDescription.UTF8String );
	constexpr std::array widths = { .02f, .032f, .04f, .045f, .05f, .1f, .32f, .7f, 1.f };
	std::vector<simd_float4> args;
	for ( float cc : { 0.f, 1.f } )
		for ( float boost : { 0.f, .013f } )
			for ( float cosine : { 1.f, .8f, .6f, .25f, .125f } )
				for ( float r : widths )
					args.push_back( simd_make_float4( r, cosine, boost, cc ) );
	auto in = [gpu newBufferWithBytes:args.data()
							   length:args.size() * sizeof( simd_float4 )
							  options:MTLResourceStorageModeShared];
	auto out = [gpu newBufferWithLength:in.length options:MTLResourceStorageModeShared];
	auto rays = [gpu newBufferWithLength:in.length options:MTLResourceStorageModeShared];
	auto layers = [gpu newBufferWithLength:in.length options:MTLResourceStorageModeShared];
	auto films = [gpu newBufferWithLength:in.length options:MTLResourceStorageModeShared];
	if ( !rays || !layers )
		throw std::runtime_error( "Ray buffer unavailable" );
	AaaShadingUniforms u{};
	u.enabledLobeMask =
		kAaaLobeBasePbr | kAaaLobeAnisotropic | kAaaLobeClearcoat | kAaaLobeLiquidFilm | kAaaLobeDecayCoupling;
	u.thinFilmDefaults.w = 1.5f;
	auto buf = [queue commandBuffer];
	auto enc = [buf computeCommandEncoder];
	if ( !enc || !in || !out || !films )
		throw std::runtime_error( "Width probe allocation failed" );
	[enc setComputePipelineState:pipe];
	[enc setBuffer:in offset:0 atIndex:0];
	[enc setBytes:&u length:sizeof u atIndex:1];
	[enc setBuffer:out offset:0 atIndex:2];
	[enc setBuffer:rays offset:0 atIndex:3];
	[enc setBuffer:layers offset:0 atIndex:4];
	[enc setBuffer:films offset:0 atIndex:5];
	auto dry = u;
	dry.enabledLobeMask &= ~( kAaaLobeDecayCoupling | kAaaLobeLiquidFilm );
	auto disabled = [gpu newBufferWithLength:in.length options:MTLResourceStorageModeShared];
	if ( !disabled )
		throw std::runtime_error( "Disabled lobe buffer" );
	[enc setBytes:&dry length:sizeof dry atIndex:6];
	[enc setBuffer:disabled offset:0 atIndex:7];
	[enc dispatchThreads:MTLSizeMake( args.size(), 1, 1 )
		threadsPerThreadgroup:MTLSizeMake( pipe.threadExecutionWidth, 1, 1 )];
	[enc endEncoding];
	[buf commit];
	[buf waitUntilCompleted];
	if ( buf.status != MTLCommandBufferStatusCompleted )
		throw std::runtime_error( "GPU failed" );
	const auto* got = static_cast<const simd_float4*>( out.contents );
	const auto* r = static_cast<const simd_float4*>( rays.contents );
	const auto* stack = static_cast<const simd_float4*>( layers.contents );
	const auto water =
		engine::physics::thermo::makeBuiltinLiquidSpecies( engine::physics::thermo::kLiquidSpeciesFreshWater );
	const auto optics = engine::physics::thermo::evalSpeciesAgeOptics( water, 0, 20, .55f, 1 );
	const double f0 = std::pow( ( optics.effectiveIor - 1. ) / ( optics.effectiveIor + 1. ), 2. );
	double maxStackError = 0;
	int misses = 0;
	double maxRayError = 0;
	double worst = 0;
	for ( size_t i = 0; i < args.size(); i++ ) {
		const auto a = args[i], q = got[i];
		const auto ray = r[i];
		constexpr std::array normalIncidence = { 0.f,  .00001f, .04f,  .2f,	   .45f,
												 .56f, .92f,	.975f, .9999f, 1.f };
		const float f = normalIncidence[i % normalIncidence.size()];
		const float absorption = float( i / 10 % 5 ) * .25f;
		const auto index = engine::color::optics::optics_detail::filmSubstrate( f, absorption );
		const auto g = static_cast<const simd_float4*>( films.contents )[i];
		const auto checkSubstrate = [&]( double n, double k ) {
			const double actual = ( ( n - 1. ) * ( n - 1. ) + k * k ) / ( ( n + 1. ) * ( n + 1. ) + k * k );
			if ( !( std::abs( actual - f ) < 2.e-6 && n >= 0. && k >= 0. && ( absorption != 0 || k == 0. ) &&
					( absorption == 0 || f == 0 || f == 1 || k > 0. ) ) )
				throw std::runtime_error( "Reconstructed thin-film substrate changed F0" );
		};
		checkSubstrate( index.re, index.im );
		checkSubstrate( g.x, g.y );
		if ( !( g.z >= 0 && g.w <= 1 && g.z <= g.w && ( f != 1.f || g.z == 1.f ) ) )
			throw std::runtime_error( "Unbounded thin-film response" );
		if ( !( std::abs( simd_length( ray.xyz ) - 1.f ) < 1.e-5f && ray.z >= 0.f && ray.w < 1.e-6f ) )
			throw std::runtime_error( "Invalid visible reflection or changed delta ray" );
		if ( a.y == 1.f ) {
			// At normal incidence tan(theta_H)=alpha sqrt(xi/(1-xi)).
			// Check the direction, not the value passed to the sampler.
			const double uRadius = a.w > 0.f ? .4 : .125;
			const double slope = a.x * a.x * std::sqrt( uRadius / ( 1. - uRadius ) );
			const double s = 2. * slope / ( 1. + slope * slope );
			const double radial = a.z > 0 ? ray.y : ray.x;
			const double transverse = a.z > 0 ? ray.x : ray.y;
			const double err = std::hypot( radial - s, transverse ) / s;
			maxRayError = std::max( maxRayError, err );
			if ( !( err < 2.e-5 ) )
				throw std::runtime_error( "GGX reflection angle ignores material slope" );
		}
		const float cc = a.w * .5f;
		const simd_float3 n{ 0, 0, 1 }, v{ std::sqrt( 1 - a.y * a.y ), 0, a.y }, l{ -v.x, 0, v.z };
		const auto cpu =
			pbr::pbr_ref::evaluateBrdf( { 0, 0, 0 }, 0, cc > 0 ? .32f : a.x, cc, a.x, 0, n, v, l, a.z ).x;
		const double d = 1.0 / ( M_PI * std::pow( double( a.x ), 4 ) );
		const double err = std::abs( q.x - cpu ) / std::max( double( cpu ), 1.e-6 );
		worst = std::max( worst, err );
		const bool value = std::isfinite( err ) && err < .006 && std::abs( q.w / d - 1 ) < 3.e-6 && q.y > 0 &&
						   q.z > 0 && std::isfinite( q.y + q.z );
		const bool axial = a.y != 1 || a.x > .1f || std::abs( q.z / ( .01 * d ) - 1 ) < .001;
		const bool order =
			i % widths.size() == 0 || a.x > .1f ||
			( q.y < got[i - 1].y && q.z < got[i - 1].z && ( ( a.z > 0 && a.w == 0 ) || q.x < got[i - 1].x ) );
		const auto bypass = static_cast<const simd_float4*>( disabled.contents )[i];
		if ( !( std::abs( bypass.x - bypass.y ) <= .00001 * std::abs( bypass.y ) &&
				std::abs( bypass.z - bypass.w ) <= .00001 * std::abs( bypass.w ) ) )
			throw std::runtime_error( "Inactive layer affected substrate" );
		const auto sample = stack[i];
		bool stackOk = std::abs( sample.x / q.y - 1. ) < .001 && sample.y > 0 && sample.z > 0 && sample.w > 0 &&
					   std::isfinite( sample.x + sample.y + sample.z + sample.w );
		if ( a.y == 1.f && a.x <= .1f ) {
			const double e =
				std::max( { std::abs( sample.y / ( .01 * d ) - 1. ),
							std::abs( sample.z / ( .01 * d * ( .82 + .18 / std::pow( .35, 4 ) ) ) - 1. ),
							std::abs( sample.w / ( .25 * f0 * d ) - 1. ) } );
			maxStackError = std::max( maxStackError, e );
			stackOk &= e < .001;
		}
		if ( i % widths.size() && a.x <= .1f ) {
			const auto prev = stack[i - 1];
			stackOk &= sample.y < prev.y && sample.z < prev.z && sample.w < prev.w;
		}
		if ( !stackOk && misses < 4 )
			std::fprintf( stderr, "relay/decay/crystal/film %zu %.8g %.8g %.8g %.8g, max er %.8g\n", i,
						  sample.x, sample.y, sample.z, sample.w, maxStackError );
		if ( !( stackOk && value && axial && order ) && ++misses <= 4 )
			std::fprintf( stderr,
						  "sample %zu r %.4f view %.2f extent %.3f coat %.2f CPU %.7g GPU %.7g material %.7g "
						  "stretched %.7g D %.7g expected %.7g\n",
						  i, a.x, a.y, a.z, cc, cpu, q.x, q.y, q.z, q.w, d );
	}
	std::printf( "math %s n %zu failed %d peak-relative %.6g at [.020 .032 .040 .045 .050] clustered %.6g %.6g "
				 "%.6g %.6g %.6g material %.6g %.6g %.6g %.6g %.6g\n",
				 fast ? "fast" : "safe", args.size(), misses, worst, got[0].x, got[1].x, got[2].x, got[3].x,
				 got[4].x, got[0].y, got[1].y, got[2].y, got[3].y, got[4].y );
	std::printf( "GGX VNDF %zu visible, delta and prefiltered controls. Normal max rel %.8g\n", args.size(),
				 maxRayError );
	std::printf( "Wet stack %zu max axial rel %.8g. 1 mm fresh film [.020 .032 .050] %.8g %.8g %.8g\n",
				 args.size(), maxStackError, stack[0].w, stack[1].w, stack[4].w );
	const auto base = 4 * widths.size();
	std::printf( "grazing 1/8 after incident scale 1e-4 (linear RGB) %.8g %.8g %.8g\n", got[base].x * 1.e-4,
				 got[base + 1].x * 1.e-4, got[base + 4].x * 1.e-4 );
	return misses != 0;
}
} // namespace surface_width
