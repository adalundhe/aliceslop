#pragma once
#include "Field.hpp"
namespace orra::section {
// Compressed vegetable-tanned bend. The fibre network is biased along
// the local stretch direction. Cuts and the flesh side have other charts.
class Bend {
	Spec s;
	field::Noise ground, liquor, flow, flex, fine, broken, poreWall, mark;
	field::Bank grain, neck;
	float px;

public:
	explicit Bend( const Spec& input )
		: s( input ), ground( s, 17, 14, 163 ), liquor( s, 6, 5.4f, 273 ), flow( s, 2.27f, 1.36f, 107 ),
		  flex( s, 1.03f, .69f, 575 ), fine( s, .077f, .054f, 821 ), broken( s, .33f, .21f, 35 ),
		  poreWall( s, .04f, .051f, 77 ), mark( s, .61f, .407f, 72 ), grain( s, .54f ), neck( s, 1.67f ),
		  px( field::pixel( s ) ) {
		using namespace field;
		Draw d{ hash( s.seed ) };
		const int count = int( s.widthMm * s.heightMm / sq( s.spacingMm ) );
		for ( int i = 0; i < count; ++i ) {
			float x = d.range( 0, s.widthMm ), y = d.range( 0, s.heightMm );
			float angle = 1.26f + .72f * liquor( x, y ) + .21f * flow( x, y ) + d.range( -.17f, .17f );
			float h = d.range( .52f, 1.34f ) * s.inclusionMm;
			float width = h * d.range( .44f, .87f ), press = d.range( .47f, 1.f );
			float lean = d.range( -.38f, .31f ), tilt = d.one();
			grain.place( x, y, h, width, angle, press, lean, tilt, 0u );
			if ( d.one() < .29f ) {
				float r = d.range( .32f, .64f );
				grain.place( x + .19f * std::sin( angle ), y - .19f * std::cos( angle ), r * h, width * r,
							 angle + .13f, .75f * press, lean, tilt, 1u );
			}
		}
		// Delicate scars follow the deformation of the network. Occupying
		// only a fraction of the cut avoids a tiled pebble on smooth hide.
		const int bends = int( s.widthMm * s.heightMm / 115.f );
		for ( int i = 0; i < bends; ++i ) {
			float x = d.range( 0, s.widthMm ), y = d.range( 0, s.heightMm );
			float half = d.range( .57f, 4.25f ), w = d.range( .046f, .17f ), angle = d.range( -1.f, .49f );
			float heat = d.range( .14f, .91f ), pole = d.range( -.54f, .54f ), tilt = d.one();
			neck.place( x, y, half, w, angle, heat, pole, tilt, 0 );
		}
	}
	Signal sample( float x, float y ) const {
		using namespace field;
		float t = ground( x, y ), u = liquor( x, y ), v = flow( x, y ), f = flex( x, y ), w = broken( x, y ),
			  o = fine( x, y ), g = poreWall( x, y );
		float crease = 0, pore = 0, edge = 0;
		float q = mark( x, y ), ax = x + .063f * f + .015f * w, ay = y + .037f * q + .004f * g;
		grain.visit( ax, ay, [&]( const Feature& a, float U, float V ) {
			float e = std::min( .39f, .067f + px / a.halfY );
			const float dx = U + .16f * V * V;
			const float dy = V + .35f * a.bend * ( 1.f - U * U );
			const float dist = std::sqrt( dx * dx + dy * dy ) - .64f - .13f * U;
			float core = 1.f - gate( -e, e, dist );
			pore = std::max( pore, core * a.fill * sat( .8f - .48f * U ) );
			edge = std::max( edge, band( dist - .096f, .122f, e ) * a.fill );
		} );
		neck.visit( x + .021f * q, y + .14f * v + .033f * f + .01f * w,
					[&]( const Feature& a, float U, float V ) {
						const float lip = V + a.bend * ( 1.f - U * U );
						const float fade = sat( 1 - U * U );
						const float bridge = band( lip, .204f, .12f + std::min( px / a.halfY, .32f ) );
						crease = std::max( crease, bridge * a.fill * fade );
					} );
		float boundary =
			band( f + .25f * v + .161f * w + .038f * o, .05f, .112f ) * sat( .48f + .54f * q - .28f * t );
		const float hue = .667f + .105f * t + .051f * u + .025f * v + .021f * f + .012f * q + .014f * w;
		return result( hue + .018f * o + .023f * g - .123f * pore + .042f * edge - .026f * boundary -
						   .092f * crease,
					   .664f + .085f * t + .044f * u + .05f * v + .042f * f + .026f * w + .016f * o +
						   .014f * g - .25f * pore + .027f * edge - .076f * boundary - .164f * crease,
					   .385f - .053f * t + .066f * v + .06f * w + .041f * o + .041f * g + .123f * pore +
						   .065f * boundary + .19f * crease - .065f * edge );
	}
};
} // namespace orra::section
