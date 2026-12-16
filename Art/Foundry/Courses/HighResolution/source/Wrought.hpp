#pragma once
#include "Section.hpp"
#include "BenchGrain.hpp"

// Dry, planished puddled iron. U runs across the stock. V runs along the
// drawn fibres. The section describes only the surface that survived
// dressing. All hot-work and service choices here are authored, not dates
// or measurements of corrosion speed. The stock supplies its own palette,
// metalness, specular anisotropy, coating and roughness intervals in Maya.
namespace orra::section {
class Wrought {
	enum Action : unsigned { Set, Stringer, Tear, Polishing, Chisel, Pit };
	Spec spec;
	bench::Field skin, crust, islands, scale, fine, fibre, abrasion;
	bench::Bed tools;
	float start, lead, shoulder, pass;

	void blows() {
		using namespace bench;
		Run face( spec.seed ^ 0xa9123be7u );
		const float d = spec.spacingMm;
		// Stagger the passes. Tipping one end of the hammer or forging
		// across older work leaves unequal ends and a low compression lip.
		const int lanes = std::max( 2, int( std::round( spec.widthMm / ( d * .93f ) ) ) );
		for ( int lane = 0; lane < lanes; ++lane ) {
			const float cx = ( float( lane ) + face.value( .33f, .67f ) ) * spec.widthMm / float( lanes );
			const float hand = face.value( -.39f, .29f );
			float y = face.value( .05f, .86f ) * d;
			while ( y < spec.heightMm ) {
				const float x = cx + d * face.value( -.31f, .31f );
				const float a = d * face.value( .54f, 1.04f );
				const float b = d * face.value( .31f, .66f );
				const float angle = hand + face.value( -.45f, .43f );
				const float depth = face.value( .31f, .96f );
				const float tip = face.value( -1.f, 1.f );
				tools.strike( Set, x, y, a, b, angle, depth, tip );
				if ( face.count( 0, 5 ) == 1 )
					tools.strike( Set, x + a * .37f, y + .61f * b, a * .84f, b * .56f, angle - .27f,
								  depth * .82f, -tip * .79f );
				y += d * face.value( .54f, 1.13f );
			}
		}
	}

	void folds() {
		using namespace bench;
		constexpr float along = 1.57079632679f;
		Run run( spec.seed ^ 0x15c1bd12u );
		const float w = spec.widthMm, h = spec.heightMm;
		const float k = spec.inclusionMm, t = spec.toothMm;
		const int strands = std::clamp( int( 2.3f * w / spec.spacingMm ), 5, 45 );
		for ( int i = 0; i < strands; ++i ) {
			const float x = w * run.value( .01f, .99f );
			const float y = h * run.value( 0.f, 1.f );
			const float reach = run.value( .077f, .445f ) * h;
			const float angle = along + run.value( -.072f, .055f );
			const int n = run.count( 3, 13 );
			for ( int j = 0; j < n; ++j ) {
				const float dx = j == 0 ? 0.f : k * run.value( -3.7f, 3.7f );
				const float dy = j == 0 ? 0.f : reach * run.value( -.7f, .7f );
				const float a = j == 0 ? reach : run.value( .055f, .84f ) * reach;
				const float b = j == 0 ? run.value( .31f, .89f ) * k : run.value( .61f, 2.1f ) * t;
				const float rake = angle + run.value( -.021f, .024f );
				const float dose = run.value( .36f, .96f );
				const float bend = run.value( -.93f, .93f );
				tools.strike( Stringer, x + dx, y + dy, a, b, rake, dose, bend );
			}
			// A few sections split while wrought. Short dark laminations
			// cluster at their ends rather than mottling the entire bar.
			for ( int j = 0; j < 16; ++j ) {
				const float dx = k * run.value( -1.55f, 1.71f );
				const float dy = reach * run.value( .32f, .9f );
				const float a = k * run.value( .51f, 3.81f );
				const float b = k * run.value( .081f, .48f );
				const float depth = run.value( .39f, 1.f );
				const float skew = run.value( -.4f, .4f );
				tools.strike( Tear, x + dx, y + dy, a, b, angle + skew, depth, skew );
			}
		}
		// Shallow wiped lands and the occasional tooth crossing the draw.
		for ( int i = 0; i < 8; ++i ) {
			const float x = w * run.value( .02f, .98f );
			const float y = h * run.value( .03f, .97f );
			const float angle = along + run.value( -.32f, .31f );
			const float a = spec.spacingMm * run.value( .79f, 2.13f );
			const float b = k * run.value( 1.4f, 6.4f );
			const float dose = run.value( .18f, .78f );
			tools.strike( Polishing, x, y, a, b, angle, dose, 0.f );
			const int n = run.count( 4, 15 );
			for ( int j = 0; j < n; ++j ) {
				const float ox = x + run.value( -.86f, .86f ) * b;
				const float oy = y + run.value( -.61f, .61f ) * a;
				const float extent = a * run.value( .057f, .43f );
				const float half = t * run.value( .55f, 1.92f );
				const float skew = run.value( -.052f, .073f );
				const float wear = run.value( .22f, .9f );
				tools.strike( Chisel, ox, oy, extent, half, angle + skew, wear, skew );
			}
		}
		const int holes = std::clamp( int( .025f * w * h / ( k * k ) ), 128, 4100 );
		for ( int i = 0; i < holes; ++i ) {
			const float x = w * run.value( 0.f, 1.f );
			const float y = h * run.value( 0.f, 1.f );
			const float q = run.value( 0.f, 1.f );
			const float a = t + k * q * q * run.value( .2f, 1.02f );
			const float b = a * run.value( .38f, 1.03f );
			const float angle = along + run.value( -.86f, .76f );
			const float depth = run.value( .35f, 1.f );
			tools.strike( Pit, x, y, a, b, angle, depth, q );
		}
	}

public:
	explicit Wrought( const Spec& s )
		: spec( bench::checked( s ) ), skin( spec, 101, spec.spacingMm * 1.37f, spec.spacingMm * 3.26f ),
		  crust( spec, 103, spec.spacingMm * .71f, spec.spacingMm * 1.13f ),
		  islands( spec, 107, spec.inclusionMm * 5.83f, spec.inclusionMm * 6.13f ),
		  scale( spec, 109, spec.inclusionMm, spec.inclusionMm * 1.38f ),
		  fine( spec, 113, spec.toothMm * 1.66f, spec.toothMm * 1.97f ),
		  fibre( spec, 127, spec.inclusionMm * .58f, spec.spacingMm * .57f ),
		  abrasion( spec, 131, spec.toothMm, spec.toothMm * 7.f ), tools( spec ), start( .31f ), lead( .22f ),
		  shoulder( .66f ), pass( .42f ) {
		bench::Run r( spec.seed ^ 0x5b88edbbu );
		start = r.value( .281f, .71f );
		lead = r.value( .31f, .57f ) * ( r.count( 0, 1 ) ? 1.f : -1.f );
		shoulder = r.value( .54f, .96f );
		pass = r.value( .2f, .8f );
		blows();
		folds();
	}

	Signal sample( float xMm, float yMm ) const {
		using namespace bench;
		if ( !std::isfinite( xMm ) || !std::isfinite( yMm ) )
			throw std::invalid_argument( "Invalid bar coordinate" );
		const float w = spec.widthMm, h = spec.heightMm, k = spec.inclusionMm;
		const float x = cycle( xMm, w ), y = cycle( yMm, h );
		const float body = skin( x, y );
		const float smut = crust( x + 3.92f * k * body, y );
		const float rag = islands( x + body * k * 1.3f, y + smut * k * .86f );
		const float grit = fine( x, y );
		const float slag = scale( x + smut * .43f * k, y + rag * .61f * k );
		const float flow = fibre( x + body * k * 2.03f + .045f * k * rag, y );
		const float rub = abrasion( x + k * ( body * 1.91f + .071f * flow ), y );
		float flat = 0.f, scab = 0.f, struck = 0.f, bruise = 0.f;
		float groove = 0.f, hole = 0.f, score = 0.f, wiped = 0.f, burr = 0.f;
		tools.visit( x, y, [&]( const Mark& m, float u, float v ) {
			const float a = std::abs( u ), b = std::abs( v );
			const float fade = 1.f - ramp( .78f, .999f, std::max( a, b ) );
			const float depth = fade * m.strength;
			switch ( m.kind ) {
				case Set: {
					// A shallow, slightly crowned rectangular tool. Later blows
					// compress the earlier rims and leave a discrete planar field.
					const float slope = m.trait * ( .16f * u - .11f * v );
					const float ux = u * u, vy = v * v;
					const float d = ux * ux + vy * vy + ( .46f + .2f * m.trait ) * ux * vy + slope +
									.074f * slag + .063f * rag;
					const float hit = depth * ( 1.f - ramp( .235f, .531f, d ) );
					const float lip = depth * band( d - .572f, .124f, .09f );
					flat = mix( flat, .89f, hit );
					struck = mix( struck, -.09f - .15f * m.strength + .51f * slope + .044f * d, hit );
					bruise = bruise * ( 1.f - hit ) + .081f * lip;
					scab = std::max( scab * ( 1.f - hit ), lip );
					break;
				}
				case Stringer: {
					const float drift = m.trait * ( .16f * ( 1.f - u * u ) - .08f * u );
					const float width =
						( 1.f - .87f * u * u ) * std::max( .06f, .51f + .31f * rag + .18f * slag );
					const float d = std::abs( v + drift + .063f * grit );
					const float pit = depth * band( d, width, .18f );
					groove = std::max( groove, pit * ( .79f + .21f * flow ) );
					burr = std::max( burr, depth * band( d - width - .12f, .089f, .067f ) );
					break;
				}
				case Polishing:
					wiped = std::max( wiped, depth * ( 1.f - ramp( .035f, .88f, u * u + v * v ) ) );
					break;
				case Chisel:
					score = std::max( score, depth * ( 1.f - a * a ) * band( v, .39f, .32f ) );
					break;
				default: {
					const float radius = u * u + v * v + .14f * grit + .093f * slag;
					const float size = m.kind == Tear ? .66f : .43f;
					hole = std::max( hole, depth * ( 1.f - ramp( .093f, size, radius ) ) );
					burr = std::max( burr, depth * band( radius - size, .147f, .086f ) );
					break;
				}
			}
		} );

		// A local scarf feathering out at both ends, crossed by real
		// planishing passes. No line is continued throughout the tile.
		const float t = ( x / w - .5f ) * 2.f;
		const float seam = start * h + lead * ( x - .5f * w ) +
						   k * ( 1.91f * body + .68f * smut + .197f * slag + .054f * grit );
		const float distance = delta( y - seam, h );
		const float d = distance / ( k * shoulder );
		const float run = ( 1.f - ramp( .38f, .925f, std::abs( t ) ) ) * ( .71f + .2f * rag );
		const float hollow = band( d, .32f, .19f ) * run;
		const float lap = ( 1.f - ramp( .24f, 1.21f, std::abs( d ) ) ) * run;
		const float wash = band( d - 1.3f, 1.14f, .65f ) * run;
		const float arm = delta( y - pass * h + body * spec.spacingMm * .7f, h );
		const float high = 1.f - ramp( .04f, .28f, std::abs( arm ) / h );
		const float edge = std::min( x, w - x ) / k;
		const float rolled = 1.f - ramp( .14f, 1.67f, edge + .21f * rag + .115f * grit );
		const float shoulderWear = band( edge - 2.28f - .41f * smut, 1.21f, .74f );
		const float polish = unit( .84f * flat + .85f * wiped + .22f * high + .27f * shoulderWear );
		const float rest = .21f * body + .29f * smut + .31f * rag + .18f * slag + .09f * grit + .18f * flow +
						   .41f * scab + .46f * lap + .51f * groove - .44f * polish;
		const float oxide = ramp( -.154f, .136f, rest - .016f );
		const float glass = ramp( .196f, .339f, rest + .071f * rub );
		const float pit = unit( hole + .71f * groove + .95f * hollow + .39f * score );
		const float exposed = unit( polish * ( 1.f - oxide ) + .27f * burr + .32f * score );
		// Film, compact skin, rolled burr and exposed fibre have independent
		// contributions. No view-dependent highlight is written to pigment.
		const float pigment = .482f + .091f * body + .073f * smut + .038f * rag + .041f * grit + .038f * flow +
							  .032f * rub + exposed * .219f - .191f * oxide - .139f * glass - .29f * pit +
							  .103f * burr + .098f * wash - .088f * rolled;
		const float h0 = .6f + .064f * body + .03f * smut + struck + bruise - .264f * rolled +
						 ( .034f * flow + .027f * slag + .017f * rub ) * ( 1.f - .65f * flat ) + .019f * grit +
						 .074f * burr + .072f * glass + .054f * wash - .21f * pit - .08f * lap;
		const float scatter = .47f + .211f * oxide + .122f * glass + .24f * pit - .318f * exposed +
							  .096f * grit - .065f * rub + .039f * slag + .073f * scab;
		return { unit( pigment ), unit( h0 ), unit( scatter ) };
	}
};
} // namespace orra::section
