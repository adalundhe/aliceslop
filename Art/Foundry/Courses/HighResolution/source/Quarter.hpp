#pragma once
#include "Field.hpp"
namespace orra::section {
// Radial cut through oak. Annual rings run with U and bend around the
// branch scar. Broad rays cross them in short lenticular exposures.
// No colour is assigned by the sampler, the source ramp owns the dye.
class Quarter {
	Spec s;
	field::Bank rays;
	field::Noise crown, year, bend, vessel, figure, fibre, raylets, fleck, torn, dress;
	float cx, cy, radius, px;
	int periods;

public:
	explicit Quarter( const Spec& input )
		: s( input ), rays( s, 4.6f ), crown( s, 96, 54, 0xd7 ), year( s, 114, 8, 33 ), bend( s, 37, 19, 1371 ),
		  vessel( s, 5.3f, .143f, 741 ), figure( s, 18, 4.2f, 81 ), fibre( s, 9.4f, .312f, 23 ),
		  raylets( s, .29f, 4.3f, 35 ), fleck( s, .41f, 1.7f, 127 ), torn( s, 1.43f, .194f, 83 ),
		  dress( s, s.toothMm, .108f, 109 ), px( field::pixel( s ) ),
		  periods( std::max( 2, int( std::round( s.heightMm / s.spacingMm ) ) ) ) {
		using namespace field;
		Draw d{ hash( s.seed ^ 0xb921f45u ) };
		cx = d.range( .18f, .86f ) * s.widthMm;
		cy = d.range( .09f, .92f ) * s.heightMm;
		radius = d.one() < .61f ? d.range( .8f, 2.36f ) * s.spacingMm : 0.f;
		const int count = int( s.widthMm * s.heightMm / ( sq( s.spacingMm ) * 2.61f ) );
		for ( int i = 0; i < count; ++i ) {
			float x = d.range( 0, s.widthMm ), y = d.range( 0, s.heightMm );
			float gateValue = year( x, y ) * .65f + .34f * figure( x, y ) + .18f * crown( x, y );
			float half =
				s.spacingMm * ( .19f + 3.f * std::pow( d.one(), 3.f ) ) * sat( .71f + .62f * gateValue );
			if ( half < .39f )
				continue;
			float aspect = d.range( .061f, .26f ), girth = std::min( .94f, half * aspect );
			float angle = 1.48f + .31f * bend( x, y ) + d.range( -.15f, .15f );
			float colour = d.range( .27f, .97f ), curve = d.range( -.58f, .58f ), shine = d.one();
			rays.place( x, y, half, girth, angle, colour, curve, shine, 0 );
		}
	}
	Signal sample( float x, float y ) const {
		using namespace field;
		float base = crown( x, y ), root = bend( x, y ), w = year( x, y );
		// Wrap the defect itself. Its strain falls to zero before the
		// edge of its periodic support so independent adjoining cuts join.
		float dx = x - cx, dy = y - cy;
		dx -= s.widthMm * std::round( dx / s.widthMm );
		dy -= s.heightMm * std::round( dy / s.heightMm );
		float knot = 0, split = 0, offset = 0;
		if ( radius > 0 ) {
			const float a = dx / ( radius * 1.73f ), b = dy / radius;
			float r = std::sqrt( a * a + b * b );
			float rough = .16f * figure( x, y ) + .073f * torn( x, y ) + .05f * dress( x, y );
			knot = 1.f - gate( .68f, .874f, r + rough );
			split = band( b + .13f * root + .091f * torn( x, y ), .034f, .041f ) * gate( 2.46f, 0.f, r );
			offset = dy * 1.89f * std::exp( -.49f * r * r ) * gate( 4.4f, 2.7f, r );
		}
		float v = y + s.spacingMm * ( .84f * base + .243f * w + .166f * root ) + offset;
		float z = figure( x, v ), micro = dress( x, v ), u = v + .117f * z + .014f * micro;
		float phase = u * periods / s.heightMm;
		int ring = int( std::floor( phase ) );
		float tooth = frac( phase );
		float early = gate( .0f, .06f, tooth ) * gate( .325f, .088f, tooth );
		float toneA = random( s.seed + 112u + uint32_t( mod( ring - 1, periods ) ) );
		float toneB = random( s.seed + 112u + uint32_t( mod( ring, periods ) ) );
		float cycle = mix( toneA, toneB, ease( tooth ) ) - .5f;
		float needle = band( tooth - .065f, .016f, .015f + px / s.spacingMm );
		float grain = fibre( x, u ), longPore = vessel( x, u ), tear = torn( x, u );
		float pore = gate( .17f, .94f, longPore + .39f * grain + .24f * tear ) * ( .19f + .81f * early );
		float ray = 0, shade = 0;
		float rax = x + .64f * root + .11f * z + .032f * tear;
		float stripes = raylets( rax, v );
		rays.visit( rax, v, [&]( const Feature& f, float a, float b ) {
			const float profile = b + f.bend * ( 1.f - a * a ) + .045f * stripes;
			const float bound = std::abs( profile ) + .85f * a * a + .12f * std::abs( a );
			const float t = gate( .84f, .58f - std::min( .23f, px / f.halfY ), bound ) * f.fill;
			if ( t > ray ) {
				ray = t;
				shade = f.phase;
			}
		} );
		ray *= 1 - knot;
		const float rayBody = .112f + .081f * stripes + .055f * fleck( rax, v ) + .124f * shade;
		const float wood = .61f + .079f * base + .037f * root + .062f * z + .073f * cycle + .055f * grain +
						   .047f * longPore - .058f * early - .085f * needle - .16f * pore + .027f * micro -
						   .22f * knot - .29f * split;
		return result( mix( wood, .583f + .04f * base + rayBody, ray ),
					   .693f + .042f * base + .045f * grain + .018f * tear + .019f * micro - .266f * pore -
						   .079f * early - .196f * knot - .34f * split + .028f * ray * stripes,
					   .568f + .065f * grain + .09f * micro + .22f * pore + .17f * split - .205f * ray +
						   .074f * early );
	}
};
} // namespace orra::section
