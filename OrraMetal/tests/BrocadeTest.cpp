#include "Game/Graphs/Generated/Brocade.hpp"
#include "Game/Graphs/Generated/SeamLight.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace authored {
using std::max;
using std::min;
struct float2 {
	float x, y;
	float2( float u, float v ) : x( u ), y( v ) {}
};
struct float4 {
	float x, y, z, w;
	float4( float a, float b, float c, float d ) : x( a ), y( b ), z( c ), w( d ) {}
};
#include "NellLoomOptics.ush"
} // namespace authored

// Recompute from the physical terms, independent of generated node order.
// Explicitly remove the seating, the worn edge and the load on the rib.
static bool measureSeams() {
	namespace loom = orra::graph::SeamLight;
	float error = 0;
	unsigned count = 0, masked = 0, flattened = 0, uniform = 0;
	for ( const float seat : { 0.f, .38f, 1.f } )
		for ( const float crown : { 0.f, .8f } )
			for ( const float cord : { 0.f, 1.f } )
				for ( const float rub : { 0.f, .65f } )
					for ( const float tape : { 0.f, 1.f } )
						for ( const float water : { 0.f, .45f, 1.f } )
							for ( const float press : { -.25f, 0.f, .25f } ) {
								const loom::Inputs sample{ seat, crown, cord, rub, tape, press, water };
								const auto a = loom::evaluate( sample );
								const auto b =
									authored::SeamLight( seat, crown, cord, rub, tape, press, water );
								const float z =
									( .023f * crown - .042f * seat ) * ( 1 + .46f * press - .18f * water );
								const float open = 1 - seat * ( .42f + .245f * press );
								const float dryRub = rub * ( 1 - water );
								const float light = ( 1 - seat ) * ( .125f * crown + .215f * cord +
																	 .09f * tape + .36f * dryRub );
								const float width = .048f * seat + .082f * dryRub -
													( 1 - seat ) * ( .042f * cord + .029f * tape );
								for ( float d :
									  { a.offsetCm - z, b.x - z, a.access - open, b.y - open, a.lift - light,
										b.z - light, a.width - width, b.w - width } ) {
									if ( !std::isfinite( d ) )
										return false;
									error = std::max( error, std::abs( d ) );
								}
								auto cut = sample;
								cut.seat = 0;
								masked += std::abs( loom::evaluate( cut ).access - a.access ) > .03f;
								cut = sample;
								cut.press = 0;
								flattened += std::abs( loom::evaluate( cut ).offsetCm - a.offsetCm ) > .0004f;
								cut = sample;
								cut.rub = 0;
								uniform += std::abs( loom::evaluate( cut ).width - a.width ) > .02f;
								++count;
							}
	std::printf( "Seams %u samples, max %.8g, removed seat/load/wear %u/%u/%u\n", count, error, masked,
				 flattened, uniform );
	return error <= .000002f && masked > count / 2 && flattened > count / 3 && uniform > count / 4;
}

// Native graph and shader must still agree with Studio at both ends of
// the Map Range. A shared coefficient bug should fail both comparisons.
int main() {
	namespace weave = orra::graph::Brocade;
	float maximum = 0;
	unsigned samples = 0, altered = 0;
	for ( int green = 0; green <= 255; ++green )
		for ( const float light : { .056f, .064f, .072f } )
			for ( const float noise : { 0.f, .5f, 1.f } )
				for ( const float jacquard : { 0.f, 1.f } ) {
					const float g = green / 255.f;
					const auto sample = weave::evaluate( { g, light, noise, jacquard } );
					const auto shader = authored::Brocade( g, light, noise, jacquard );
					const float bed = .57f + ( .96f / .27f ) * std::clamp( g - .62f, 0.f, .27f );
					const float w = std::clamp( ( bed + .46f * noise - .8f ) / .96f, 0.f, 1.f );
					const float dye = jacquard > 0 ? ( .2f + .8f * bed ) * ( .28f + 8.64f * light )
												   : ( .58f + .42f * bed ) * ( .58f + 4.2f * light );
					for ( float d :
						  { sample.ground - w, sample.pigmentGain - dye, shader.x - w, shader.y - dye } ) {
						if ( !std::isfinite( d ) )
							return 1;
						maximum = std::max( maximum, std::abs( d ) );
					}
					const float wrong = std::clamp( g + .19f * ( noise - .5f ), 0.f, 1.f );
					altered += std::abs( w - wrong ) > .04f;
					++samples;
				}
	std::printf( "Brocade %u samples, max %.8g, negative %u\n", samples, maximum, altered );
	return measureSeams() && maximum <= .000002f && altered > samples / 2 ? 0 : 1;
}
