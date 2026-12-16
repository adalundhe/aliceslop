#pragma once
#include "Section.hpp"
#include "BenchGrain.hpp"

// A single gauged clay face. The bed is parallel to U. Keep its four edges
// independent of the mason's joint or the profile of a wall behind it.
// Dimensions and relief come from the issued clay. All ageing is dry, with
// no wet edge, occlusion term, direct light or colour baked here.
namespace orra::section {
class Fired {
	enum Action : unsigned { Float, Tooth, Scuff, Chip, Split, Clay, Nodule, Blow, HardSpot };
	Spec spec;
	bench::Bed tools;
	bench::Field kiln, dust, fire, temper, crumb, grit, torn, fibres, stria;
	float stackX, stackY, stackSign;

	void truing() {
		using namespace bench;
		Run hand( spec.seed ^ 0xc06bef04u );
		const float w = spec.widthMm, h = spec.heightMm;
		const float pitch = spec.spacingMm, edge = spec.toothMm;
		const int passes = std::clamp( int( 1.91f * h / pitch ), 6, 30 );
		for ( int j = 0; j < passes; ++j ) {
			const float u = w * hand.value( .25f, .75f );
			const float v = h * ( float( j ) + hand.value( .29f, .74f ) ) / float( passes );
			const float yaw = hand.value( -.014f, .017f );
			const float a = hand.value( .21f, .48f ) * w;
			const float b = hand.value( .22f, .81f ) * pitch;
			const float wear = hand.value( .35f, .91f );
			const float rail = hand.value( -.92f, .9f );
			tools.strike( Float, u, v, a, b, yaw, wear, rail );
			// A packet of drag lines follows one truing pass. Pressure,
			// tooth and reach vary independently. Lines end on the clay.
			const int count = hand.count( 13, 34 );
			const float spine = v + hand.value( -.42f, .44f ) * b;
			for ( int i = 0; i < count; ++i ) {
				const float dx = a * hand.value( -.68f, .68f );
				const float x = std::clamp( u + dx, .045f * w, .955f * w );
				const float y = spine + dx * yaw + hand.value( -.46f, .46f ) * b;
				const float half = std::min( hand.value( .094f, .794f ) * a, .982f * std::min( x, w - x ) );
				const float breadth = edge * hand.value( .42f, 1.94f );
				const float skew = yaw + hand.value( -.0037f, .0033f );
				const float penetration = hand.value( .22f, .98f );
				const float turn = hand.value( -.83f, .76f );
				tools.strike( Tooth, x, y, half, breadth, skew, penetration, turn );
			}
		}
		// Small dragged inclusions at the end of the rubbing stone. They
		// disturb the profile and leave a pale burr on both sides.
		const int n = std::clamp( int( 2.3f * w / pitch ), 15, 145 );
		for ( int i = 0; i < n; ++i ) {
			const float x = w * hand.value( .02f, .98f );
			const float y = h * hand.value( .01f, .99f );
			const float a = pitch * hand.value( .17f, 1.14f );
			const float b = edge * hand.value( 1.1f, 3.45f );
			const float tilt = hand.value( -.29f, .32f );
			const float drift = hand.value( -.81f, .53f );
			const float pressure = hand.value( .51f, .99f );
			tools.strike( Scuff, x, y, a, b, tilt, pressure, drift );
		}
	}

	void edges() {
		using namespace bench;
		constexpr float quarter = 1.57079632679f;
		Run blade( spec.seed ^ 0x672bc91au );
		const float w = spec.widthMm, h = spec.heightMm;
		const float p = spec.spacingMm, k = spec.inclusionMm;
		for ( int edge = 0; edge < 4; ++edge ) {
			const bool shortEnd = ( edge & 1 ) != 0;
			const float length = shortEnd ? h : w;
			const float angle = shortEnd ? quarter : 0.f;
			const int count = std::clamp( int( 1.14f * length / p ), 4, 53 );
			const float flake = blade.value( .17f, .89f ) * length;
			for ( int j = 0; j < count; ++j ) {
				const bool major = j < 2;
				const float a = major ? p * blade.value( .29f, .87f ) : k * blade.value( .75f, 4.63f );
				const float b = major ? k * blade.value( 2.8f, 6.4f ) : k * blade.value( .43f, 2.47f );
				const float base = j == 0 ? flake : blade.value( .012f, .988f ) * length;
				const float offset = ( edge < 2 ? 1.f : -1.f ) * blade.value( .11f, .42f ) * b;
				const float x = shortEnd ? offset : base;
				const float y = shortEnd ? base : offset;
				const float cant = blade.value( -.193f, .162f );
				const float crush = blade.value( .61f, 1.f );
				const float split = blade.value( -.83f, .82f );
				tools.strike( Chip, x, y, a, b, angle + cant, crush, split );
				if ( major ) {
					const float reach = std::min( .14f * std::min( w, h ), 2.77f * b );
					const float opening = spec.toothMm * blade.value( .88f, 2.38f );
					const float skew = angle + ( edge < 2 ? 1.f : -1.f ) * blade.value( .76f, 1.28f );
					tools.strike( Split, x, y, reach, opening, skew, crush, split );
				}
			}
		}
	}

	void batch() {
		using namespace bench;
		Run earth( spec.seed ^ 0x81ca06cfu );
		const float w = spec.widthMm, h = spec.heightMm;
		const float k = spec.inclusionMm, p = spec.spacingMm, t = spec.toothMm;
		// One clamp face was sheltered. The kiln leaves broad, offset
		// tongues of firing, not a new mortar or paving pattern.
		for ( int j = 0; j < 7; ++j ) {
			const float x = earth.value( .02f, .98f ) * w;
			const float y = earth.value( .01f, .99f ) * h;
			const float a = p * earth.value( 1.48f, 4.7f );
			const float b = p * earth.value( .28f, 1.89f );
			const float angle = earth.value( -.58f, .54f );
			const float dose = earth.value( .43f, 1.f );
			const float clay = earth.value( -1.f, .86f );
			tools.strike( Clay, x, y, a, b, angle, dose, clay );
		}
		const int count = std::clamp( int( .066f * w * h / ( k * k ) ), 512, 6550 );
		for ( int i = 0; i < count; ++i ) {
			const float x = earth.value( 0.f, 1.f ) * w;
			const float y = earth.value( 0.f, 1.f ) * h;
			const float size = earth.value( 0.f, 1.f );
			const float a = .84f * t + k * size * size * earth.value( .28f, 1.33f );
			const float b = a * earth.value( .29f, .98f );
			const float angle = earth.value( -.94f, .96f );
			const float intensity = earth.value( .45f, .99f );
			const float mineral = earth.value( -.65f, .89f );
			const int type = earth.count( 1, 10 );
			tools.strike( type < 6 ? Blow : ( type < 9 ? HardSpot : Nodule ), x, y, a, b, angle, intensity,
						  mineral );
		}
	}

public:
	explicit Fired( const Spec& s )
		: spec( bench::checked( s ) ), tools( spec ),
		  kiln( spec, 211, spec.spacingMm * 4.15f, spec.spacingMm * 2.71f ),
		  dust( spec, 223, spec.spacingMm * 1.13f, spec.spacingMm * .72f ),
		  fire( spec, 227, spec.inclusionMm * 5.31f, spec.inclusionMm * 4.61f ),
		  temper( spec, 229, spec.inclusionMm * 1.92f, spec.inclusionMm * 1.36f ),
		  crumb( spec, 233, spec.inclusionMm * .58f, spec.inclusionMm * .49f ),
		  grit( spec, 239, spec.toothMm * 1.1f, spec.toothMm ),
		  torn( spec, 241, spec.spacingMm * .68f, spec.inclusionMm * .58f ),
		  fibres( spec, 251, spec.spacingMm * .19f, spec.toothMm * 1.53f ),
		  stria( spec, 257, spec.spacingMm * .71f, spec.toothMm * .93f ), stackX( .25f ), stackY( .64f ),
		  stackSign( 1.f ) {
		bench::Run bin( spec.seed ^ 0x3151dc08u );
		stackX = bin.value( .16f, .81f );
		stackY = bin.value( .17f, .86f );
		stackSign = bin.count( 0, 1 ) == 0 ? -1.f : 1.f;
		truing();
		edges();
		batch();
	}

	Signal sample( float xMm, float yMm ) const {
		using namespace bench;
		if ( !std::isfinite( xMm ) || !std::isfinite( yMm ) )
			throw std::invalid_argument( "Invalid bed coordinate" );
		const float w = spec.widthMm, h = spec.heightMm, k = spec.inclusionMm;
		const float x = cycle( xMm, w ), y = cycle( yMm, h );
		const float mass = kiln( x, y );
		const float cloud = dust( x + mass * 3.8f * k, y + mass * 1.61f * k );
		const float flash = fire( x + cloud * k, y + .37f * k * mass );
		const float fines = grit( x, y );
		const float sand = crumb( x + flash * k * .21f, y + cloud * k * .09f );
		const float grain = temper( x + sand * k * .135f, y + flash * k * .12f );
		const float drag = torn( x, y + .23f * k * cloud );
		const float stroke = fibres( x, y + .13f * k * flash );
		const float striae = stria( x, y + .16f * k * cloud );
		float cut = 0.f, ridge = 0.f, contact = 0.f, shift = 0.f;
		float nodule = 0.f, pit = 0.f, temperRing = 0.f, seed = 0.f;
		float crush = 0.f, split = 0.f, rim = 0.f, body = 0.f;
		tools.visit( x, y, [&]( const Mark& m, float u, float v ) {
			const float a = std::abs( u ), b = std::abs( v );
			const float edge = 1.f - ramp( .785f, .999f, std::max( a, b ) );
			const float dose = edge * m.strength;
			switch ( m.kind ) {
				case Float: {
					const float s = dose * ( 1.f - ramp( .04f, .92f, u * u + v * v ) );
					contact = std::max( contact, s );
					shift = mix( shift, .036f * m.trait - .02f * v, s );
					break;
				}
				case Tooth:
				case Scuff: {
					const float d = std::abs( v + m.trait * ( .12f - .23f * u * u ) + .093f * sand );
					const float extent = dose * ( 1.f - .71f * u * u );
					const float use = unit( .74f + .36f * drag + .32f * striae + .17f * stroke );
					const float reach = m.kind == Scuff ? .49f : .31f;
					cut = std::max( cut, use * extent * band( d, reach, .28f ) );
					ridge = std::max( ridge, extent * band( d - reach - .21f, .13f, .11f ) );
					break;
				}
				case Chip: {
					// The arris fractures in facets. The exposed clinker and
					// the ragged fracture rim stay distinct from the trued skin.
					const float q = std::max( a + .36f * b, b + .52f * a ) + m.trait * ( .19f * u + .14f * v ) +
									.17f * grain + .117f * sand + .046f * fines;
					crush = std::max( crush, dose * ( 1.f - ramp( .47f, .856f, q ) ) );
					rim = std::max( rim, dose * band( q - .809f, .066f, .063f ) );
					break;
				}
				case Split: {
					const float d = v + .44f * grain + .18f * sand + .41f * u * m.trait;
					split = std::max( split, dose * band( d, .21f, .16f ) * ( 1.f - a * a ) );
					break;
				}
				case Clay: {
					const float d = u * u + v * v + .22f * cloud + .18f * flash + .066f * grain;
					body += dose * m.trait * ( 1.f - ramp( .04f, .97f, d ) );
					break;
				}
				default: {
					const float q = u * u + v * v + v * m.trait * .41f + .17f * sand + .11f * fines;
					const float inner = dose * ( 1.f - ramp( .23f, .564f, q ) );
					if ( m.kind == Blow )
						pit = std::max( pit, inner );
					if ( m.kind == Nodule )
						nodule = std::max( nodule, inner );
					if ( m.kind == HardSpot )
						seed = std::max( seed, inner );
					temperRing = std::max( temperRing, dose * band( q - .66f, .13f, .091f ) );
					break;
				}
			}
		} );

		const float da = std::min( x, w - x ), db = std::min( y, h - y );
		const float distance = std::min( da, db ) / k + .23f * grain + .133f * sand + .061f * fines;
		const float edge = 1.f - ramp( -.045f, 1.64f, distance );
		const float lip = band( distance - 1.68f, .45f, .41f );
		// One face receives a diffuse uneven firing blush, including a
		// pale rim around darker inclusions. It is not a vignette.
		const float X = delta( x - stackX * w, w ) / ( .44f * w );
		const float Y = delta( y - stackY * h, h ) / ( .47f * h );
		const float fireline = ( 1.f - ramp( .03f, .94f,
											 X * X + Y * Y +
												 ( .177f * cloud + .081f * flash ) *
													 ( 1.f - ramp( .56f, 1.f, X * X + Y * Y ) ) ) );
		const float meal = ramp( .49f, .812f, .81f * sand + .56f * fines - .086f * grain );
		const float pin = ramp( .57f, .81f, .71f * fines - .67f * sand + .16f * grain );
		const float compact = unit( .47f * contact + .14f * lip + .42f - .37f * crush - .28f * pit );
		const float dragTint = .041f * drag + .036f * striae + .027f * stroke;
		const float trued = ( 1.f - edge ) * ( 1.f - .87f * crush );
		const float pigment = .413f + .139f * mass + .068f * cloud + .047f * flash + .037f * grain +
							  .049f * sand + .041f * fines + .12f * stackSign * fireline + .118f * body +
							  trued * ( dragTint - .152f * cut + .104f * ridge ) - .058f * edge + .075f * lip +
							  .226f * meal - .18f * pin + .362f * nodule - .271f * seed - .332f * pit +
							  .096f * temperRing - .249f * split + .122f * rim +
							  crush * ( -.104f + .193f * grain + .149f * sand + .103f * fines );
		const float height =
			.666f + .044f * cloud + .038f * grain + .039f * sand + .026f * fines - .33f * edge + .064f * lip +
			.041f * meal - .11f * pin +
			trued * ( shift + .022f * drag + .032f * stroke + .021f * striae - .069f * cut + .036f * ridge ) +
			.082f * nodule + .037f * seed - .278f * pit + .052f * temperRing - .159f * split -
			crush * ( .305f + .128f * grain - .088f * sand ) + .069f * rim;
		const float scatter = .756f - .472f * compact + .071f * grain + .156f * fines + .087f * sand -
							  .117f * striae + .119f * cut - .087f * ridge + .136f * pin + .204f * pit -
							  .187f * nodule + .182f * crush + .109f * split;
		return { unit( pigment ), unit( height ), unit( scatter ) };
	}
};
} // namespace orra::section
