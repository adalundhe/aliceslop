#pragma once
#include "Field.hpp"
namespace orra::section {
// Negative casts cut by a quarry saw. Spires have a tapered succession of
// whorls. Sections through valves leave crescents or the two lips of a mould.
// The interior gets its shadow from the mesh or shader, never a lit texture.
class Mould {
	Spec s;
	field::Bank fossils;
	field::Noise bed, wash, grit, dust, chip, skew, saw;
	float px;

public:
	explicit Mould( const Spec& input )
		: s( input ), fossils( s, s.spacingMm * .29f ), bed( s, s.spacingMm * 1.8f, s.spacingMm * .63f, 51 ),
		  wash( s, 5.2f, 3.8f, 71 ), grit( s, s.inclusionMm * .57f, s.inclusionMm * .53f, 96 ),
		  dust( s, s.toothMm * .52f, s.toothMm * .49f, 311 ),
		  chip( s, s.inclusionMm * 1.6f, s.inclusionMm * 1.25f, 1031 ), skew( s, 2.7f, 3.8f, 5651 ),
		  saw( s, s.toothMm * .8f, 7.1f, 671 ), px( field::pixel( s ) ) {
		using namespace field;
		Draw d{ hash( s.seed ) };
		const int count = int( 6.55f * s.widthMm * s.heightMm / sq( s.spacingMm ) );
		for ( int i = 0; i < count; ++i ) {
			float x = d.range( 0, s.widthMm ), y = d.range( 0, s.heightMm );
			float choice = d.one();
			const bool tower = choice < .114f, large = tower || choice < .27f;
			float length = s.spacingMm * ( tower   ? d.range( .37f, 1.94f )
										   : large ? d.range( .28f, 1.08f )
												   : .065f + .45f * sq( d.one() ) );
			float aspect = tower ? d.range( .13f, .30f ) : d.range( .34f, .91f );
			float angle = d.range( 0.f, 6.283185f );
			float section = d.range( -.92f, .96f ), phase = d.one();
			float strength = d.range( .38f, .97f ) * sat( length / ( s.spacingMm * .52f ) );
			fossils.place( x, y, length * .5f, length * aspect * .5f, angle, strength, section, phase,
						   tower ? 0u : 1u );
		}
	}
	Signal sample( float x, float y ) const {
		using namespace field;
		float tide = bed( x, y ), tone = wash( x, y ), o = grit( x, y ), p = dust( x, y );
		float dx = .17f * chip( x, y ) + .046f * o + .024f * p;
		float dy = .31f * skew( x, y ) + .08f * grit( x + 1.4f, y - 2.f ) + .025f * p;
		float loss = 0, lip = 0, fragment = 0, etched = 0;
		fossils.visit( x + dx, y + dy, [&]( const Feature& f, float a, float b ) {
			float t = ( a + 1 ) * .5f, d = 0, ribs = 0;
			float edge = std::clamp( px / f.halfY, .022f, .33f );
			if ( f.kind == 0u ) {
				if ( t < 0 || t > 1 )
					return;
				const float spin = frac( ( 4.1f + 8.f * f.phase ) * std::log1p( t * 1.74f ) );
				float neck = 1.f - .25f * std::pow( 2.f * std::abs( spin - .5f ), 3.f );
				const float centre = f.bend * .23f * ( 1.f - a * a );
				float R = ( .045f + .83f * t ) * neck * std::sqrt( sat( ( 1.f - t ) * 11.f ) );
				const float opening = std::abs( b - centre );
				d = opening - R;
				ribs = .53f * band( spin - .5f, .032f, .099f ) + .25f * std::abs( f.bend );
				if ( t > .71f && f.phase > .44f ) {
					const float mouth = std::sqrt( sq( ( t - .866f ) * 5.6f ) + sq( ( b - .13f ) * 1.67f ) );
					d = std::min( d, ( mouth - 1.f ) * .61f );
				}
			} else {
				const float X = a + .16f * f.bend * ( b * b - .42f );
				const float Y = b + .27f * f.bend * ( 1.f - a * a ) + .042f * a;
				const float radius = std::sqrt( sq( X ) + sq( Y ) );
				const float width = .085f + .52f * sq( f.phase );
				const float shell = radius - .71f - .047f * f.bend * X;
				const float cut = Y - f.bend * .69f - .039f;
				const float inside = std::max( std::abs( shell ) - width * sat( 1.04f - .66f * std::abs( X ) ),
											   cut - .44f * std::abs( X ) );
				d = inside;
				if ( f.phase > .89f )
					d = std::min( d, radius - .58f );
				ribs = band( shell + .045f, .03f, edge ) * .51f;
				if ( f.phase < .24f )
					ribs += .24f * std::cos( 26.f * X + 3.f * Y );
			}
			if ( d > .18f + edge )
				return;
			const float v = 1.f - gate( -edge, edge, d );
			const float depth = f.fill * v * ( .56f + .44f * ease( -d * 2.8f ) ) * ( 1.f - .34f * ribs );
			const float r = band( d - .043f, .048f, edge );
			fragment = std::max( fragment, v );
			lip = std::max( lip, r );
			loss = std::max( loss, depth );
			etched = std::max( etched, v * ribs );
		} );
		const float scoria = gate( .47f, .87f, -o - .31f * p + .051f * tone );
		const float tooth = saw( x, y );
		const float matrix = .73f + .037f * tide + .034f * tone + .036f * o + .034f * p + .013f * tooth;
		const float colour =
			matrix - .293f * loss - .051f * fragment + .083f * lip + .059f * etched - .13f * scoria;
		const float relief = .926f + .016f * o + .008f * p + .013f * tide + .003f * tooth - .866f * loss -
							 .06f * scoria + .032f * lip;
		return result( colour, relief,
					   .413f + .103f * o + .108f * p + .045f * tone + .286f * fragment + .154f * scoria -
						   .17f * lip );
	}
};
} // namespace orra::section
