#pragma once
#include "Field.hpp"
namespace orra::section {
// A cut through a folded set of cleavage planes. The basal grain crosses
// the leading step. Only flake terminations have a sharp change of level.
class Cleave {
	Spec s;
	field::Noise basal, fault, strata, small, shear, grit, silky, ash, quartz, dust;
	field::Bank plates;
	float px;

public:
	explicit Cleave( const Spec& input )
		: s( input ), basal( s, 113, 65, 5 ), fault( s, 53, 17, 19 ), strata( s, 23, 11, 91 ),
		  small( s, 7.8f, 3.2f, 92 ), shear( s, 4.6f, .405f, 207 ), grit( s, s.inclusionMm, .39f, 210 ),
		  silky( s, 1.9f, .163f, 3782 ), ash( s, .73f, .52f, 390 ), quartz( s, .35f, .325f, 391 ),
		  dust( s, s.toothMm * .69f, s.toothMm * .74f, 1905 ), plates( s, 6.4f ), px( field::pixel( s ) ) {
		using namespace field;
		Draw d{ hash( s.seed ^ 0x123bc89au ) };
		const unsigned count = unsigned( 1.28f * s.widthMm * s.heightMm / sq( s.spacingMm ) );
		for ( unsigned i = 0; i < count; ++i ) {
			float x = d.range( 0, s.widthMm ), y = d.range( 0, s.heightMm );
			float L = s.spacingMm * ( .094f + 1.5f * std::pow( d.one(), 3.f ) );
			float depth = d.range( .017f, .17f ) * sat( L / 10.f );
			float angle = d.range( -.22f, .18f ), aspect = d.range( .056f, .31f );
			float lead = d.range( -.51f, .53f ), r = d.one();
			plates.place( x, y, L, L * aspect, angle, depth, lead, r, 0u );
		}
	}
	Signal sample( float x, float y ) const {
		using namespace field;
		float a = basal( x, y ), t = fault( x, y ), b = strata( x, y ), q = small( x, y );
		float granules = ash( x, y ), mica = quartz( x, y ), powder = dust( x, y );
		float deflect = .96f * a + .39f * t + .21f * b + .067f * q + .016f * granules;
		float g = grit( x, y + deflect ), line = shear( x, y + deflect ), hair = silky( x, y + deflect );
		float cut = .98f * a + .39f * t + .095f * b + .035f * q + .008f * g + .003f * powder;
		float steps = 0, breaks = 0;
		for ( int i = -2; i <= 2; ++i ) {
			const float level = .495f * i + .063f;
			const float diff = cut - level;
			steps += gate( -.006f, .006f, diff ) - .5f;
			breaks = std::max( breaks, band( diff, .005f, .0055f ) );
		}
		float cleft = 0, cleftColour = 0;
		plates.visit( x + .23f * b + .09f * q, y + deflect + .048f * g + .014f * powder,
					  [&]( const Feature& f, float u, float v ) {
						  const float side = v + .19f * u * u + .23f * f.bend * u;
						  const float residual =
							  std::max( std::abs( u ) - .97f, std::abs( side ) +
																  ( .51f + f.bend * .58f ) * std::abs( u ) +
																  .28f * u * u - .81f );
						  const float edge = std::min( .34f, .031f + px / f.halfY );
						  const float cover = 1 - gate( -edge, edge, residual );
						  const float rise = sat( .52f - side * .67f + .24f * u );
						  cleft += cover * rise * f.fill * ( f.phase > .52f ? 1.f : -1.f );
						  cleftColour += cover * f.fill * ( f.phase - .46f ) * .59f;
						  breaks = std::max( breaks, band( residual, edge * .38f, edge ) * rise );
					  } );
		const float pyrite = gate( .82f, 1.22f, mica + .53f * powder + .36f * granules );
		const float specks = .028f * granules + .02f * mica + .022f * g + .023f * hair + .038f * powder;
		const float height = .50f + .035f * cut + .093f * steps + cleft + .014f * line + .011f * hair +
							 .007f * g + .005f * granules + .011f * pyrite - .021f * breaks + .003f * powder;
		const float tint = .579f + .047f * a - .027f * t + .018f * b + .012f * q + .015f * line +
						   .014f * steps - .062f * breaks + .23f * pyrite + cleftColour + specks;
		return result( tint, height,
					   .56f - .47f * cleft - .23f * pyrite + .11f * breaks + .069f * g + .085f * hair +
						   .09f * powder - .04f * a );
	}
};
} // namespace orra::section
