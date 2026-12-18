// The production MSL response is tested against independent cap quadrature.
// See Lighting/Research/AreaAndTraversal.md for the two ellipse derivations.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <simd/simd.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <numbers>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {
using D = simd_double3;
using V = simd_float4;
constexpr double pi = std::numbers::pi;
struct Query {
	V normal, eye, light, interface;
};
struct Reading {
	V direction, finite, point;
};
struct Case {
	const char* label;
	Query q;
	bool horizon = false;
};

void require( bool ok, const char* text, NSError* error = nil ) {
	if ( !ok )
		throw std::runtime_error( std::string( text ) +
								  ( error ? error.localizedDescription.UTF8String : "" ) );
}

std::string read( const char* path ) {
	std::ifstream file( path );
	require( file.good(), path );
	return { std::istreambuf_iterator<char>( file ), {} };
}

// Compile the actual production helpers, without loading any world assets.
std::string body( const std::string& shader, const char* signature ) {
	auto start = shader.find( signature );
	require( start != std::string::npos && shader.find( signature, start + 1 ) == std::string::npos,
			 signature );
	auto open = shader.find( '{', start );
	int braces = 0;
	for ( size_t i = open; i < shader.size(); ++i ) {
		if ( shader[i] == '{' )
			++braces;
		if ( shader[i] == '}' && --braces == 0 )
			return shader.substr( start, i + 1 - start ) + "\n";
	}
	throw std::runtime_error( signature );
}

std::vector<Reading> run( const std::vector<Case>& scenes ) {
	const auto shader = read( "OrraMetal/Game/Characters/Nell/Glass.metal" );
	const auto emitter = read( "OrraMetal/Game/Lighting/Emitter.metal" );
	auto transport = read( "OrraMetal/Game/Lighting/Transport.h" );
	if ( transport.starts_with( "#pragma once" ) )
		transport.erase( 0, transport.find( '\n' ) );
	std::string source = "#include <metal_stdlib>\nusing namespace metal;\n" + transport + "\n" +
						 body( shader, "float3 unit(float3 " ) + emitter + "\n" +
						 body( shader, "float3 distribution(" ) + R"MSL(
// A separate angular diagnostic. Solve for the direction maximizing N.H on
// the cap. It is intentionally absent from the production fragment path.
inline float3 angularOptimum(float3 n,float3 V,float3 center,float s){
    if(s<=0.f||dot(n,V)<0.f||dot(n,center)<0.f)return center;
    float3 reflected=reflect(-V,n);
    float c=sqrt(max(0.f,1.f-s*s));
    if(dot(reflected,center)>=c) {
        if(dot(n,V)>.0001f)return reflected;
        float3 limit=unit(reflected+min(.0002f,.5f*s)*n);
        return dot(limit,center)>=c?limit:reflected;
    }
    float k=.25f*dot(V+center,V+center);
    float radius2=.5f*s*s/(1.f+c);
    float3 p=unit(V+center),q=unit(V-center);
    float np=max(0.f,dot(n,p));
    float3 Q=dot(n,q)*q,R=n-np*p-Q;
    float X=(1.f-radius2)*dot(Q,Q);
    float Y=max(0.f,k-radius2)*dot(R,R);
    float offset=(1.f-k)*sqrt(radius2)*np;
    float t=max(sqrt(X+Y),(sqrt(Y)-offset)/max(1.e-12f,k));
    for(uint i=0;i<2;++i){
        float2 r=1.f/max(float2(1.e-12f),float2(t,k*t+offset));
        float2 parts=float2(X,Y)*r*r;
        float f=parts.x+parts.y;
        t+=(sqrt(f)-1.f)*f/max(1.e-14f,dot(parts,r*float2(1.f,k)));
    }
    float3 a=(k*t+offset)*Q,b=t*R;
    float m=sqrt(radius2/max(1.e-14f,dot(a,a)+k*dot(b,b)));
    float3 d=m*(a+b);
    float3 h=p*sqrt(saturate(1.f-dot(d,d)))+d;
    return reflect(-V,h);
}

struct Query { float4 normal,eye,light,medium; };
struct Reading { float4 direction,finite,point; };
kernel void areaRead(const device Query* input[[buffer(0)]],device Reading* output[[buffer(1)]],
                     uint index[[thread_position_in_grid]]){
    Query q=input[index];
    float3 n=q.normal.xyz,v=q.eye.xyz,l=q.light.xyz;
    float3 f0=float3(.04f,.19f,.76f);
    auto film=transport::dielectric(q.medium.x,q.medium.y);
    float nl=dot(n,l),nv=dot(n,v);
    float s2=emitter::sineSquared(q.light.w,196.f);
    float3 direct=0.f;
    float diffuse=0.f;
    if(!emitter::hidden(nl,s2)){
        auto frame=emitter::project(n,l,v,nv,nl,s2);
        direct=emitter::direct(frame,emitter::ggx(q.eye.w),f0);
        diffuse=frame.diffuse;
    }
    output[index]={float4(angularOptimum(n,v,l,q.normal.w),film.cosT),
        float4(direct,film.reflection),
        float4(distribution(n,l,v,q.eye.w,f0)*saturate(nl),diffuse)};
}
)MSL";
	auto gpu = MTLCreateSystemDefaultDevice();
	require( gpu != nil, "Missing Metal device" );
	auto options = [MTLCompileOptions new];
	options.mathMode = MTLMathModeSafe;
	options.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* error = nil;
	auto library = [gpu newLibraryWithSource:[NSString stringWithUTF8String:source.c_str()]
									 options:options
									   error:&error];
	require( library != nil, "Emitter shader ", error );
	auto kernel = [gpu newComputePipelineStateWithFunction:[library newFunctionWithName:@"areaRead"]
													 error:&error];
	require( kernel != nil, "Emitter pipeline ", error );
	std::vector<Query> q;
	for ( const auto& scene : scenes )
		q.push_back( scene.q );
	auto args = [gpu newBufferWithBytes:q.data()
								 length:sizeof( Query ) * q.size()
								options:MTLResourceStorageModeShared];
	auto result = [gpu newBufferWithLength:sizeof( Reading ) * q.size() options:MTLResourceStorageModeShared];
	require( args != nil && result != nil, "Area test buffers" );
	auto queue = [gpu newCommandQueue];
	auto cmd = [queue commandBuffer];
	auto pass = [cmd computeCommandEncoder];
	require( pass != nil, "Area test encoder" );
	[pass setComputePipelineState:kernel];
	[pass setBuffer:args offset:0 atIndex:0];
	[pass setBuffer:result offset:0 atIndex:1];
	[pass dispatchThreads:MTLSizeMake( q.size(), 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
	[pass endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	require( cmd.status == MTLCommandBufferStatusCompleted, "Area command ", cmd.error );
	auto* rows = static_cast<const Reading*>( result.contents );
	std::printf( "%s, %zu independent finite-light configurations\n", gpu.name.UTF8String, q.size() );
	return { rows, rows + q.size() };
}

double sat( double x ) {
	return std::clamp( x, 0., 1. );
}
double sq( double x ) {
	return x * x;
}
D direction( double polar, double azimuth = 0 ) {
	double a = polar * pi / 180., b = azimuth * pi / 180.;
	return { std::sin( a ) * std::cos( b ), std::sin( a ) * std::sin( b ), std::cos( a ) };
}
D unit( V p ) {
	return simd_normalize( D{ p.x, p.y, p.z } );
}
V pack( D p, float w ) {
	return { float( p.x ), float( p.y ), float( p.z ), w };
}

double score( D n, D v, D l ) {
	D h = v + l;
	return simd_length_squared( h ) < 1e-18 ? 0. : sat( simd_dot( n, simd_normalize( h ) ) );
}

struct Cone {
	D n, v, l, x, y;
	double sine, cosine;
	explicit Cone( const Query& q )
		: n( unit( q.normal ) ), v( unit( q.eye ) ), l( unit( q.light ) ), sine( q.normal.w ),
		  cosine( std::sqrt( 1. - sine * sine ) ) {
		x = simd_normalize( simd_cross( l, std::abs( l.x ) < .75 ? D{ 1, 0, 0 } : D{ 0, 1, 0 } ) );
		y = simd_cross( l, x );
	}
	D radial( double angle ) const { return x * std::cos( angle ) + y * std::sin( angle ); }

	double maximum() const {
		// Interior optimum H=N. Otherwise sample the entire circumference
		// using an orthonormal basis independent of the shader's tangent.
		D ideal = 2. * simd_dot( n, v ) * n - v;
		if ( simd_dot( ideal, l ) >= cosine && ( simd_dot( n, v ) > 0. || simd_dot( ideal, l ) > cosine ) )
			return 1.;
		double peak = score( n, v, l );
		constexpr int steps = 8192;
		for ( int i = 0; i < steps; ++i )
			peak = std::max( peak, score( n, v, l * cosine + sine * radial( i * 2. * pi / steps ) ) );
		return peak;
	}

	double irradiance() const {
		// Project the visible cap onto the receiving plane. The boundary
		// consists of a projected emitter arc and a unit horizon arc.
		double z = simd_dot( n, l );
		if ( std::abs( z ) >= sine )
			return std::max( 0., z );
		double r = std::sqrt( sine * sine - z * z );
		double angle = std::acos( std::clamp( -cosine * z / ( sine * std::sqrt( 1. - z * z ) ), -1., 1. ) );
		return ( std::atan2( r, cosine ) - cosine * r + z * sine * sine * angle ) / ( pi * sine * sine );
	}

	// Unity radiance integrated over the visible cap. Normalize by pi s²,
	// its projected solid angle along the centre ray. The integrand uses
	// the same point GGX conventions as the material for a fair reference.
	D integrated( double rough, int radialSteps = 256, int turns = 1024 ) const {
		double a = std::clamp( rough * rough, .022, 1. ), k = .5 * a;
		double gv = std::lerp( std::max( .04, simd_dot( n, v ) ), 1., k );

		double base = 0., edge = 0.;
		for ( int i = 0; i < turns; ++i ) {
			D u = radial( ( i + .5 ) * 2. * pi / turns );
			for ( int j = 0; j < radialSteps; ++j ) {
				double r = ( j + .5 ) / radialSteps;
				double c = std::lerp( 1., cosine, r * r );
				D ray = c * l + std::sqrt( 1. - c * c ) * u;
				double nl = simd_dot( n, ray );
				if ( nl <= 0. )
					continue;
				D h = simd_normalize( ray + v );
				double d = 1. + sq( sat( simd_dot( n, h ) ) ) * ( a * a - 1. );
				double gl = std::lerp( std::max( .002, nl ), 1., k );
				double t = 1. - sat( simd_dot( v, h ) );
				double f = sq( sq( t ) ) * t;
				double weight = 2. * r * nl * a * a / ( 4. * pi * ( d * d ) * gl * gv );
				base += weight * ( 1. - f );
				edge += weight * f;
			}
		}
		return ( D{ .04, .19, .76 } * base + edge ) * 2. / ( ( 1. + cosine ) * turns * radialSteps );
	}
};

// Verify the local planar identity independently of the shader and the
// spherical approximation. Bisect the secular root, then integrate both
// the scalar and first moments on the physical ellipse in double precision.
void checkPlanarIntegral() {
	struct Footprint {
		double alpha, p, q, x, y;
	};
	constexpr Footprint footprints[] = { { .05, .004, .004, 0., 0. },		 { .21, .12, .17, .15, .14 },
										 { .13, .001, .45, .07, .18 },		 { .09, .018, .24, -.061, .131 },
										 { .022, .0002, .002, .015, -.012 }, { .22, .012, 1.3, .08, .79 } };
	double meanError = 0., centroidError = 0.;
	for ( auto [alpha, p, q, x, y] : footprints ) {
		const double w = alpha * alpha;
		double lo = w, hi = w + x * x + y * y;
		for ( int i = 0; i < 60; ++i ) {
			double u = .5 * ( lo + hi );
			if ( w / u + x * x / ( u + p ) + y * y / ( u + q ) > 1. )
				lo = u;
			else
				hi = u;
		}
		double u = .5 * ( lo + hi );
		double mean = w / ( std::sqrt( ( u + p ) * ( u + q ) ) *
							( w + sq( x * u / ( u + p ) ) + sq( y * u / ( u + q ) ) ) );
		double cx = x * p / ( u + p ), cy = y * q / ( u + q );
		constexpr int steps = 256, turns = 1024;
		double sum = 0., sumX = 0., sumY = 0.;
		for ( int i = 0; i < turns; ++i ) {
			double angle = 2. * pi * ( i + .5 ) / turns;
			double a = std::sqrt( p ) * std::cos( angle ), b = std::sqrt( q ) * std::sin( angle );
			for ( int j = 0; j < steps; ++j ) {
				double r = ( j + .5 ) / steps, ax = r * a, by = r * b;
				double k = 2. * r * w / sq( w + sq( ax - x ) + sq( by - y ) );
				sum += k;
				sumX += k * ax;
				sumY += k * by;
			}
		}
		meanError = std::max( meanError, std::abs( sum / ( steps * turns * mean ) - 1. ) );
		centroidError = std::max( centroidError, std::hypot( sumX / sum - cx, sumY / sum - cy ) );
	}
	std::printf( "Planar relative mean %.7g, centroid distance %.7g\n", meanError, centroidError );
	require( meanError < .0001 && centroidError < .0001, "Planar area formula disagreement" );
}

// Independent angle form of Fresnel, including the equal-index boundary
// and total internal reflection. The shader uses the cosine formulation.
std::pair<double, double> fresnel( double incident, double ratio ) {
	if ( ratio == 1. )
		return { incident, 0. };
	double i = std::acos( incident ), s = std::sin( i ) * ratio;
	if ( s >= 1. )
		return { 0., 1. };
	double t = std::asin( s );
	if ( incident == 1. )
		return { 1., sq( ( 1. - ratio ) / ( 1. + ratio ) ) };
	double rs = std::sin( i - t ) / std::sin( i + t );
	double rp = std::tan( i - t ) / std::tan( i + t );
	return { std::cos( t ), .5 * ( rs * rs + rp * rp ) };
}

std::vector<Case> cases() {
	std::vector<Case> scenes;
	auto add = [&]( const char* label, D view, D centre, float s, float rough ) {
		float d2 = s > 0.f ? 196.f / ( s * s ) : 1.e20f;
		size_t count = scenes.size();
		constexpr float ratios[] = { 1.f, 1.f / 1.333f, 1.333f, 1.f / 1.52f, 1.52f };
		float ratio = ratios[count % 5];
		float cosI = float( ( count * 31 ) % 107 ) / 106.f;
		Query q{ V{ 0, 0, 1, s }, pack( view, rough ), pack( centre, d2 ), V{ cosI, ratio, 0, 0 } };
		switch ( count % 3 ) {
			case 1:
				q.normal.xyz = q.normal.yzx;
				q.eye.xyz = q.eye.yzx;
				q.light.xyz = q.light.yzx;
				break;
			case 2:
				q.normal.xyz = q.normal.zxy;
				q.eye.xyz = q.eye.zxy;
				q.light.xyz = q.light.zxy;
				break;
			default:
				break;
		}
		scenes.push_back( { label, q } );
	};
	add( "sharp mirror", direction( 32 ), direction( 32, 180 ), .027f, .17f );
	add( "sharp rim", direction( 32 ), direction( 35, 180 ), .040f, .17f );
	add( "centred", direction( 0 ), direction( 0 ), .24f, .34f );
	add( "off-axis", direction( 63 ), direction( 59, 165 ), .15f, .24f );
	add( "broad", direction( 65 ), direction( 54, 29 ), .44f, .46f );
	add( "grazing", direction( 88 ), direction( 87, 171 ), .06f, .29f );
	add( "low horizon", direction( 83 ), direction( 89, 198 ), .19f, .42f );
	add( "opposite horizon", D{ 1, 0, 0 }, D{ -1, 0, 0 }, .19f, .25f );
	add( "parallel horizon", D{ 1, 0, 0 }, D{ 1, 0, 0 }, .35f, .20f );
	add( "degenerate axis", direction( 0 ), D{ 0, 0, -1 }, .35f, .20f );
	add( "point", direction( 44 ), direction( 49, 165 ), 0.f, .28f );
	add( "point mirror", direction( 28 ), direction( 28, 180 ), 0.f, .16f );
	add( "roughness floor", direction( 41 ), direction( 41, 180 ), .09f, .11f );
	add( "floor small", direction( 32 ), direction( 32, 180 ), .015f, .14f );
	add( "floor rim", direction( 32 ), direction( 35, 180 ), .05f, .14f );
	add( "floor outside", direction( 45 ), direction( 51, 181 ), .066f, .11f );
	add( "floor grazing", direction( 81 ), direction( 80, 180 ), .092f, .12f );
	add( "rough surface", direction( 47 ), direction( 50, 160 ), .37f, .475f );
	add( "small cone", direction( 19 ), direction( 23, 131 ), .000001f, .23f );
	add( "near tangent", direction( 89 ), direction( 89, 176 ), .23f, .27f );
	// Check both sides of the critical angle with the same light.
	for ( float side : { -1.f, 1.f } ) {
		add( "critical angle", direction( 23 ), direction( 15, 129 ), .03f, .33f );
		float eta = 1.52f;
		scenes.back().q.interface = { std::sqrt( 1.f - 1.f / ( eta * eta ) ) + side * .0001f, eta, 0, 0 };
	}
	add( "normal mirror floor", direction( 0 ), direction( 0 ), 0.f, .04f );
	add( "broad point", direction( 35 ), direction( 74, 120 ), 0.f, 1.f );
	add( "partly hidden", direction( 61 ), direction( 94, 165 ), .24f, .4f );
	add( "fully hidden", direction( 30 ), direction( 123, 20 ), .39f, .16f );
	// Multiple axes and frequencies. The group check depends on view and
	// light cosines, independent of any asset or camera.
	for ( double v : { 0., 26., 52., 68., 78., 86., 89. } )
		for ( double l : { 1., 31., 57., 78., 89. } )
			for ( double phi : { 0., 12., 63., 124., 141., 165., 176., 180. } )
				for ( float s : { .012f, .07f, .23f, .44f } )
					add( nullptr, direction( v ), direction( l, phi ), s, .27f );
	// A diffuse centre gate loses the visible cap when N.L is negative.
	// Include each side of the horizon at multiple material widths.
	for ( double v : { 0., 45., 75., 87., 89. } )
		for ( float rough : { .14f, .27f, .44f, .81f } )
			for ( double phi : { 15., 167., 180. } )
				for ( float s : { .014f, .105f, .39f } )
					for ( double t : { -.95, -.6, -.2, 0., .2, .6, .95 } ) {
						double z = t * s;
						D axis = direction( std::acos( z ) * 180. / pi, phi );
						axis.z = z;
						add( nullptr, direction( v ), axis, s, rough );
						scenes.back().horizon = true;
					}
	return scenes;
}

// The old centre gate and a below-view point fallback both introduced
// steps. Exercise the emitter boundary and the viewer tangent separately.
void addEdges( std::vector<Case>& scenes ) {
	for ( float rough : { .12f, .27f, .73f } )
		for ( float s : { .015f, .16f, .4f } )
			for ( double phi : { 40., 165., 176., 180. } )
				for ( double v : { 0., 55., 84., 89. } ) {
					auto append = [&]( double view, double z ) {
						D axis = direction( std::acos( z ) * 180. / pi, phi );
						axis.z = z;
						D eye = direction( view );
						if ( view == 90. )
							eye.z = 0.;
						scenes.push_back(
							{ nullptr, Query{ V{ 0, 0, 1, s }, pack( eye, rough ),
											  pack( axis, 196.f / ( s * s ) ), V{ .4f, 1.f, 0, 0 } } } );
					};
					for ( double boundary : { -1., 0., 1. } )
						for ( double dx : { -.0001, 0., .0001 } )
							append( v, ( boundary + dx ) * s );
					for ( double side : { -.00001, 0., .00001 } )
						append( 90. + side, std::cos( v * pi / 180. ) );
					for ( double side : { -.00001, 0., .00001 } )
						append( 90. + side, -.6 * s );
				}
}

void checkEdges( const std::vector<Reading>& readings, size_t begin, size_t end ) {
	double step = 0., cosine = 0.;
	for ( size_t i = begin; i < end; i += 3 ) {
		const auto& a = readings[i];
		const auto& b = readings[i + 2];
		for ( size_t j = i; j < i + 3; ++j ) {
			auto y = readings[j].finite;
			require( std::isfinite( simd_length_squared( y ) ) && simd_all( y.xyz >= 0.f ) &&
						 std::isfinite( readings[j].point.w ),
					 "Invalid horizon sample" );
		}
		cosine = std::max( cosine, std::abs( double( a.point.w ) - b.point.w ) );
		for ( int channel = 0; channel < 3; ++channel ) {
			double x = a.finite[channel], y = b.finite[channel];
			step = std::max( step, std::abs( x - y ) / std::max( { .01, x, y } ) );
		}
	}
	std::printf( "Max RGB step %.6g, diffuse %.6g across %zu boundary triplets\n", step, cosine,
				 ( end - begin ) / 3 );
	require( step < .01 && cosine < .0002, "Horizon discontinuity" );
}

// Place the incident and viewing ray along the same microfacet normal.
// Fresnel is then F0, so we can undo the visibility factor and integrate
// D(H) N.H over the hemisphere. The old second width clamp loses energy.
constexpr int projectedSteps = 512;
constexpr double widths[] = { .03, .14, .17, .19, .27, .47, .7, 1. };
void addProjection( std::vector<Case>& scenes ) {
	for ( double r : widths ) {
		double w = sq( std::max( .022, r * r ) );
		for ( int i = 0; i < projectedSteps; ++i ) {
			double x = ( i + .5 ) / projectedSteps;
			double sin2 = w * x / ( 1. - ( 1. - w ) * x );
			D h = { std::sqrt( sin2 ), 0., std::sqrt( 1. - sin2 ) };
			scenes.push_back(
				{ nullptr, Query{ V{ 0, 0, 1, 0 }, pack( h, r ), pack( h, 1.e20f ), V{ .5f, 1, 0, 0 } } } );
		}
	}
}
void checkProjection( const std::vector<Reading>& readings, size_t begin ) {
	double error = 0., control = 0.;
	for ( double r : widths ) {
		double alpha = std::max( .022, r * r ), w = alpha * alpha;
		double energy = 0., clipped = 0.;
		for ( int i = 0; i < projectedSteps; ++i ) {
			double x = ( i + .5 ) / projectedSteps;
			double z = 1. - ( 1. - w ) * x;
			double nh = std::sqrt( 1. - w * x / z );
			double gl = std::lerp( std::max( .002, nh ), 1., .5 * alpha );
			double gv = std::lerp( std::max( .04, nh ), 1., .5 * alpha );
			double projected = readings[begin++].point.x;
			require( std::isfinite( projected ) && projected >= 0., "Invalid projected density" );
			energy += projected * ( 4. * pi * gl * gv / ( .04 * nh ) ) * ( w / ( z * z ) );
			clipped += std::min( 1., sq( w / ( .001 * z ) ) );
		}
		error = std::max( error, std::abs( energy / projectedSteps - 1. ) );
		control = std::max( control, 1. - clipped / projectedSteps );
	}
	std::printf( "Projected GGX mass max absolute %.7g, old clipping control %.7g\n", error, control );
	require( control > .25 && error < .0001, "Projected GGX did not retain unit mass" );
}

// Fixed single-precision inputs, continuous angles, no world assets.
// Keep this direction sample distinct from the earlier regular polar grid.
constexpr int obliqueGroups = 6, obliqueCount = 192 * obliqueGroups;
void addOblique( std::vector<Case>& scenes ) {
	uint32_t state = 1632577311u;
	auto draw = [&]() {
		state = 1664525u * state + 1013904223u;
		return ( state + .5 ) / 4294967296.;
	};
	for ( int i = 0; i < obliqueCount; ++i ) {
		int group = i % obliqueGroups;
		double s = .0075 * std::pow( .44 / .0075, draw() );
		double r = group % 3 == 0	? .03 + .14 * draw()
				   : group % 3 == 1 ? .18 + .23 * draw()
									: .41 + .55 * draw();
		double nv = .008 + .892 * std::pow( draw(), 2.3 );
		double nl =
			group < 3 ? s * ( 2. * draw() - 1. ) : std::clamp( nv + s * ( 2.4 * draw() - 1.2 ), s, .999 );
		double phi = i % 7 == 0 ? 180. * draw() : 180. + std::asin( s ) * 180. / pi * ( 3. * draw() - 1.5 );
		D eye = direction( std::acos( nv ) * 180. / pi ),
		  source = direction( std::acos( nl ) * 180. / pi, phi );
		scenes.push_back( { nullptr, Query{ V{ 0, 0, 1, float( s ) }, pack( eye, r ),
											pack( source, 196. / ( s * s ) ), V{ .5f, 1, 0, 0 } } } );
	}
}
void checkOblique( const std::vector<Case>& scenes, const std::vector<Reading>& readings, size_t begin ) {
	D error[obliqueGroups]{}, mass[obliqueGroups]{};
	double refinement = 0., reference = 0.;
	for ( int i = 0; i < obliqueCount; ++i ) {
		const auto& sample = scenes[begin + i].q;
		Cone c( sample );
		auto response = readings[begin + i].finite;
		require( std::isfinite( simd_length_squared( response ) ) && simd_all( response.xyz >= 0.f ),
				 "Invalid oblique sample" );
		D y = { response.x, response.y, response.z };
		D expected = c.integrated( sample.eye.w, 96, 320 );
		int group = i % obliqueGroups;
		error[group] += simd_abs( y - expected );
		mass[group] += expected;
		if ( i % 29 == 3 ) {
			D dense = c.integrated( sample.eye.w, 192, 640 );
			refinement += simd_length( expected - dense );
			reference += simd_length( dense );
		}
	}
	bool valid = true;
	for ( int j = 0; j < obliqueGroups; ++j ) {
		D e = error[j] / mass[j];
		std::printf( "Oblique %s band %d RGB L1 %.6f %.6f %.6f\n", j < 3 ? "partial" : "full", j % 3, e.x, e.y,
					 e.z );
		valid &= simd_reduce_max( e ) < ( j < 3 ? .16 : .08 );
	}
	std::printf( "Oblique quadrature change %.7g\n", refinement / reference );
	require( refinement < .005 * reference, "Unresolved oblique quadrature" );
	require( valid, "Oblique response outside error budget" );
}

void verify( const std::vector<Case>& scenes, const std::vector<Reading>& readings ) {
	double lengthError = 0., capError = 0., loss = 0., centreLoss = 0., fresnelError = 0., pointError = 0.;
	size_t worst = 0;
	D absErr[7]{}, mass[7]{};
	double diffuseError = 0., hiddenControl = 0.;
	double largest[7]{}, pointControl = 0., surveyError = 0., convergence = 0.;
	bool withinBounds = true;
	size_t bad[7]{};
	for ( size_t i = 0; i < scenes.size(); ++i ) {
		const auto& [label, q, horizon] = scenes[i];
		const auto& r = readings[i];
		require( std::isfinite( simd_length_squared( r.direction ) + simd_length_squared( r.finite ) +
								simd_length_squared( r.point ) ),
				 "Nonfinite MSL result" );
		require( simd_all( r.finite.xyz >= 0.f ), "Negative radiance" );
		Cone c( q );
		double len = simd_length( r.direction.xyz );
		require( len > .5, "Missing angular direction" );
		double cap = c.cosine - simd_dot( unit( r.direction ), c.l );
		double optimum = c.maximum();
		double actual = score( c.n, c.v, unit( r.direction ) );
		const auto [transmitted, reflected] = fresnel( q.interface.x, q.interface.y );
		fresnelError = std::max(
			{ fresnelError, std::abs( transmitted - r.direction.w ), std::abs( reflected - r.finite.w ) } );
		lengthError = std::max( lengthError, std::abs( len - 1. ) );
		capError = std::max( capError, cap );
		double z = simd_dot( c.n, c.l ), ndotl = sat( z );
		diffuseError = std::max( diffuseError, std::abs( c.irradiance() - r.point.w ) );
		if ( z <= -c.sine )
			require( simd_length( r.finite.xyz ) == 0.f && r.point.w == 0.f, "Hidden source leaked" );
		if ( z <= 0. && z > -c.sine )
			hiddenControl = std::max( hiddenControl, double( r.finite.x ) );
		if ( !horizon && ndotl > 0. && simd_dot( c.n, c.v ) > 0. ) {
			double regret = optimum - actual;
			if ( regret > loss ) {
				worst = i;
				loss = regret;
			}
			centreLoss = std::max( centreLoss, optimum - score( c.n, c.v, c.l ) );
		}
		if ( c.sine == 0. ) {
			double w = sq( std::max( .022, sq( q.eye.w ) ) );
			if ( w < .001 && ndotl == 1. && simd_dot( c.n, c.v ) == 1. ) {
				double normalized = .04 / ( 4. * pi * w );
				double clipped = .04 * w / ( 4. * pi * 1.e-6 );
				require( std::abs( r.point.x / normalized - 1. ) < .001 && r.point.x > 2. * clipped,
						 "Sharp GGX core clipped" );
			}
			double scale = std::max( 1.e-5, double( simd_length( r.point.xyz ) ) );
			pointError = std::max( pointError, simd_distance( r.finite.xyz, r.point.xyz ) / scale );
		}
		const double cosine = std::min( ndotl, simd_dot( c.n, c.v ) );
		D response = D{ r.finite.x, r.finite.y, r.finite.z };
		if ( label ) {
			D ref = c.integrated( q.eye.w );
			double relative =
				simd_reduce_max( simd_abs( response - ref ) / simd_max( ref, D{ 1.e-6, 1.e-6, 1.e-6 } ) );
			if ( z > -c.sine ) {
				D check = c.integrated( q.eye.w, 128, 512 );
				convergence =
					std::max( convergence, simd_length( check - ref ) / std::max( 1.e-6, simd_length( ref ) ) );
				// Common budgets for regular, clipped and singular charts.
				bool singular = .25 * simd_length_squared( c.v + c.l ) < .5 * ( 1. - c.cosine );
				bool clipped = cosine < .15 || sq( sq( q.eye.w ) ) < .001;
				withinBounds &= relative < ( singular ? .35 : clipped ? .18 : .08 );
			} else {
				require( simd_length( response ) == 0. && simd_length( ref ) == 0., "Hidden cap disagreement" );
			}
			std::printf( "%-18s direct %.8g dense %.8g worst RGB relative %.6f%s\n", label, response.x, ref.x,
						 relative, ndotl == 0. ? " (centre at or below horizon)" : "" );
			continue;
		}
		unsigned group = horizon ? ( z < 0.	   ? 4
									 : z == 0. ? 5
											   : 6 )
								 : ( cosine < .12	? 3
									 : cosine < .45 ? 2
									 : cosine < .7	? 1
													: 0 );
		D ref = c.integrated( q.eye.w, 80, 256 ), err = simd_abs( response - ref );
		absErr[group] += err;
		mass[group] += ref;
		pointControl += std::abs( ref.x - r.point.x );
		surveyError += err.x;
		if ( err.x > largest[group] ) {
			largest[group] = err.x;
			bad[group] = i;
		}
	}
	// L1 over the group, normalized independently per channel. Report the
	// biggest red outlier too. A bright case must not mask a poor grazing fit.
	constexpr double limits[] = { .005, .02, .04, .08, .16, .10, .09 };
	for ( int j = 0; j < 7; ++j ) {
		const auto& scene = scenes[bad[j]];
		Cone c( scene.q );
		const auto& r = readings[bad[j]];
		D error = absErr[j] / mass[j];
		std::printf(
			"Group %d L1 %.6f %.6f %.6f, red worst dense %.6f vs %.6f at nv %.5f nl %.5f vl %.5f s %.4f\n", j,
			error.x, error.y, error.z, c.integrated( scene.q.eye.w ).x, r.finite.x, simd_dot( c.n, c.v ),
			simd_dot( c.n, c.l ), simd_dot( c.v, c.l ), c.sine );
		withinBounds &= simd_reduce_max( error ) < limits[j];
	}
	std::printf( "Red point control L1 sum %.8g vs finite %.8g, dense relative change %.7g\n", pointControl,
				 surveyError, convergence );
	Cone c( scenes[worst].q );
	std::printf( "Worst N.H loss %.8g for nv %.6f nl %.6f vl %.6f s %.6f, centre control %.7g\n", loss,
				 simd_dot( c.n, c.v ), simd_dot( c.n, c.l ), simd_dot( c.v, c.l ), c.sine, centreLoss );
	std::printf( "Unit error %.7g, cone violation %.7g, point relative %.7g, Fresnel %.7g\n", lengthError,
				 capError, pointError, fresnelError );
	std::printf( "Diffuse max absolute %.7g, unlit-centre control %.7g\n", diffuseError, hiddenControl );
	require( diffuseError < .00006, "Projected diffuse error" );
	require( hiddenControl > .01, "Lost partially visible source" );
	require( centreLoss > .01, "Insensitive angular reference" );
	require( surveyError < .5 * pointControl, "Finite light failed to improve on point control" );
	require( convergence < .005, "Unresolved quadrature" );
	require( withinBounds, "Finite response outside error budget" );
	require( fresnelError < .0001, "Fresnel disagreement" );
	require( pointError < .001, "Failed point limit" );
	require( lengthError < .00003 && capError < .00003, "Invalid representative direction" );
	require( loss < .001, "Poor angular optimum" );
}
} // namespace

int main() {
	@autoreleasepool {
		try {
			checkPlanarIntegral();
			auto scenes = cases();
			size_t count = scenes.size();
			addEdges( scenes );
			size_t projection = scenes.size();
			addProjection( scenes );
			size_t oblique = scenes.size();
			addOblique( scenes );
			auto readings = run( scenes );
			checkEdges( readings, count, projection );
			checkProjection( readings, projection );
			checkOblique( scenes, readings, oblique );
			scenes.resize( count );
			verify( scenes, readings );
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "Area light verification failed: %s\n", e.what() );
			return 1;
		}
	}
}
