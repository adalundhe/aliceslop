#pragma once
#include "Section.hpp"
#include "BenchGrain.hpp"
#include "Recipes.hpp"
#include <stdexcept>
#include <vector>

// Dry, intrinsic properties inside the registered deposit. Coordinates in
// millimetres. Never create a layer, change its mass, shade a shadow, change
// wetness, select a joint, or allocate a new material channel here.
namespace orra::section {
namespace chaff {

inline street::Recipe registered( const Spec& s, unsigned slot ) {
    bench::checked( s );
    const auto same = []( float a, float b ) { return std::abs( a - b ) < .00001f; };
    for ( const auto& r : street::records ) {
        if ( r.slot != slot ) continue;
        if ( ( slot != 15u && slot != 31u ) || r.fabric != street::Fabric::Husk ||
             !same( s.widthMm, 320.f ) || !same( s.heightMm, 320.f ) ||
             !same( s.reliefMm, r.depth ) || !same( s.spacingMm, r.spacing ) ||
             !same( s.inclusionMm, r.inclusion ) || !same( s.toothMm, r.particle ) ||
             !s.seed || s.pitchMmX != s.pitchMmY ||
             !( same( s.pitchMmX, 320.f / 2048.f ) || same( s.pitchMmX, 320.f / 4096.f ) ) )
            throw std::invalid_argument( "Unregistered organic section or print pitch" );
        return r;
    }
    throw std::invalid_argument( "Missing organic stock" );
}

enum class Form : unsigned { Fragment, Husk, Culm, Blade, Leaf };
struct Part {
    Form form;
    float half, radius, bow, scission, tear, tuck, phase, rib, hue, pitch;
};

// Rounded, continuous crease at an offset from each side of a torn rib.
// One local coordinate spans an integer count between ridges. Pitched
// subdivisions disappear before the parent remnant does.
inline float cords( float t, float interval, float pitch ) {
    const float x = bench::fract( t ) - .5f;
    const float v = 1.f - 4.f * x * x;
    return ( v * v - .5333333f ) * ( 1.f - bench::ramp( .31f, .66f, pitch / interval ) );
}
inline float square( float x ) { return x * x; }
inline float ridge( float x, float width, float pitch ) {
    return bench::band( x, width, .67f * pitch ) * std::min( 1.f, 2.f * width / pitch );
}

// Deposit fragments have separate elevations. A crossing fibre can
// disappear behind the rim of a husk and re-emerge on its far side.
struct Top {
    float pigment, height, scatter, base;
    float ceiling = -4.f;
    void lay( float weight, float exposure, float lift, float pigment0, float scatter0 ) {
        if ( weight <= 0.f ) return;
        const float rise = exposure + lift;
        const float show = weight * bench::ramp( -.022f, .032f, rise - ceiling );
        pigment = bench::mix( pigment, pigment0, show );
        height = bench::mix( height, base + rise, show );
        scatter = bench::mix( scatter, scatter0, show );
        ceiling = std::max( ceiling, rise - .31f * ( 1.f - weight ) );
    }
};

class Remnants {
    bench::Bed support;
    std::vector<Part> parts;

    void add( bench::Run& roll, Form form, float x, float y, float a,
              float length, float width, float tuck, float curl ) {
        const float half = length * .5f, radius = width * .5f;
        const float bow = curl * ( radius + .046f * length );
        const float scission = roll.value( -.53f, .53f );
        const float tear = roll.value( -.95f, .95f );
        const float phase = roll.value( 0.f, 1.f );
        const float rib = roll.value( -.67f, .67f );
        const float hue = roll.value( 0.f, 1.f );
        const float pitch = roll.value( .18f, .38f );
        // The padded extent is fixed for every print size. Keep compact
        // support on both sides of a wrap, including the oblique tear.
        const float u = 1.43f * half + .22f, v = 1.39f * radius + std::abs( bow ) + .22f;
        const unsigned id = unsigned( parts.size() );
        parts.push_back( { form, half, radius, bow, scission, tear, tuck, phase, rib, hue, pitch } );
        support.strike( id, x, y, u, v, a, u, v );
    }

public:
    Remnants( const Spec& s, bool stable ) : support( s ) {
        // A rough fleck and a ground husk differ in anatomy, density,
        // footprint and direction. Pressing aligns nearby stems partway.
        bench::Run roll( s.seed ^ 0x44b5da91u );
        const float course = roll.value( -.23f, .23f );
        const float area = s.widthMm * s.heightMm;
        const float span = s.spacingMm, grain = s.toothMm, inclusion = s.inclusionMm;
        const int groups = int( std::round( area / square( span ) * ( stable ? 5.2f : 2.45f ) ) );
        parts.reserve( size_t( groups ) * 38 );
        for ( int i = 0; i < groups; ++i ) {
            const float x = roll.value( 0.f, s.widthMm );
            const float y = roll.value( 0.f, s.heightMm );
            const float angle = course + roll.value( -1.12f, 1.12f );
            const float c = std::cos( angle ), n = std::sin( angle );
            const float reach = roll.value( .12f, .65f ) * span;
            const float spread = roll.value( .12f, .66f );
            const float broad = roll.value( .59f, 1.72f );
            const int count = roll.count( 10, stable ? 55 : 43 );
            for ( int j = 0; j < count; ++j ) {
                const float forward = reach * roll.value( -1.f, 1.f );
                const float across = reach * spread * roll.value( -1.f, 1.f );
                const float u = x + c * forward - n * across;
                const float v = y + n * forward + c * across;
                const float coin = roll.value( 0.f, 1.f );
                const float deviation = roll.value( -1.f, 1.f );
                const float axis = angle + broad * deviation * std::abs( deviation ) +
                                   ( ( j & 1 ) ? 3.141592654f : 0.f );
                const float tuck = roll.value( -.114f, .158f );
                const float bend = roll.value( -.85f, .85f );
                const float size = roll.value( 0.f, 1.f );
                const float slim = roll.value( 0.f, 1.f );
                if ( !stable && coin < .62f ) {
                    const float length = inclusion * ( .44f + 1.22f * size );
                    add( roll, Form::Husk, u, v, axis, length,
                         std::min( .49f * length, grain * ( .69f + 2.06f * slim ) ), tuck, .59f * bend );
                } else if ( stable && coin < .013f ) {
                    // Torn fragments of blade or lamina, never a whole
                    // leaf, a street litter item, or a separate load.
                    const float length = inclusion * ( .66f + 1.86f * size );
                    add( roll, Form::Leaf, u, v, axis, length, length * ( .26f + .39f * slim ), tuck, bend * .38f );
                } else if ( stable && coin < .178f ) {
                    const float length = inclusion * ( .48f + 2.97f * size * size );
                    add( roll, Form::Culm, u, v, axis, length,
                         std::min( length * .28f, grain * ( .34f + 1.47f * slim ) ), tuck, bend * .52f );
                } else if ( stable && coin < .65f ) {
                    const float length = inclusion * ( .21f + 1.12f * size );
                    add( roll, Form::Blade, u, v, axis, length, grain * ( .14f + .42f * slim ), tuck, bend );
                } else {
                    const float length = grain * ( .60f + 2.52f * size );
                    add( roll, Form::Fragment, u, v, axis, length, length * ( .24f + .53f * slim ), tuck, .27f * bend );
                }
            }
        }
    }

    // Each shape is evaluated only within its spatial bin. Split ends
    // taper individually and expose the interior rather than overlaying
    // an outline along the whole strand.
    void place( float x, float y, float pixel, float crush, float chaff, Top& top ) const {
        using namespace bench;
        support.visit( x, y, [&]( const Mark& mark, float a, float b ) {
            const Part& p = parts[mark.kind];
            const float X = a * mark.strength, Y = b * mark.trait;
            const float w = p.radius, h = p.half;
            const float q = X / h, t = std::clamp( q, -1.f, 1.f );
            const float arch = 1.f - t*t;
            const float u = Y - p.bow * arch * ( 1.f + .41f * t ) - .051f * w * chaff;
            const float v = u / w;
            const float cross = std::abs( v );
            const float light = p.hue;
            const float load = p.tuck + .075f * crush;
            const float smudge = .047f * chaff + .037f * crush;
            // Opposite ends break on different planes. Fibre boundaries
            // follow length, never the coordinate grid of the source plate.
            const float straw = cords( u / p.pitch + p.phase + .21f * arch, p.pitch, pixel );
            const float torn = .12f * h * ( q > 0.f ? p.scission : p.tear ) * v +
                               .083f * std::min( w, h ) * ( straw + chaff );
            float reach = h - std::abs( X ) + torn;
            float side = w - std::abs( u );
            float body = .43f, rise = 0.f, rough = .51f;
            switch ( p.form ) {
            case Form::Leaf: {
                // The lamina has one persistent midrib, two staggered
                // branching systems and missing margins. A fragment can
                // be torn off before the first complete pair of veins.
                const float rib = ridge( u - .088f * w * t, .104f, pixel );
                const float lobe = cords( X / 1.74f + p.phase + .33f * v, 1.74f, pixel );
                const float bite = ramp( .02f, .86f, 1.f - std::abs( t - p.rib ) * 3.2f );
                const float loss = ( v * p.tear > 0.f ? .68f : .12f ) * bite;
                side = w * ( .77f + .20f * arch - .26f * t + .15f * p.scission * v +
                             .17f * lobe + .082f * chaff - loss ) - std::abs( u );
                reach -= h * ( .055f + .24f * cross * cross + .21f * std::abs( p.tear ) * bite );
                const float interval = 1.42f + 1.86f * p.phase;
                const float station = X - ( .62f + .23f * p.scission ) * std::abs( u ) +
                                      .44f * ( v > 0.f ? interval : 0.f );
                const float branch = interval * ( fract( station / interval + p.rib ) - .5f );
                const float vein = ridge( branch, .057f, pixel ) * ( 1.f - ramp( .45f, .97f, cross ) );
                const float fold = unit( 1.f - std::abs( v - p.scission ) );
                const float bleached = unit( .39f + .43f * t + .32f * chaff );
                body = .25f + .32f * light + .14f * rib + .084f * vein + .109f * bleached + smudge;
                rise = .058f * fold + .056f * rib + .023f * vein + .038f * lobe;
                rough = .31f + .28f * bleached - .085f * vein + .046f * chaff;
                break;
            }
            case Form::Culm: {
                // Split hollow straw. Striae carry through both the
                // oblique break and the raised sheath at occasional nodes.
                const float split = ridge( u - p.rib * w + .061f * X * arch, .067f, pixel );
                reach -= h * ( .04f + .16f * ( straw + .54f ) + .32f * split * ramp( .36f, .72f, t ) );
                side -= w * ( .044f + .065f * t + .062f * chaff );
                const float node = p.phase < .218f ? ridge( X - p.rib * h - .16f * u, .27f, pixel ) : 0.f;
                const float wall = ridge( std::abs( u ) - .76f * w, .081f, pixel );
                const float face = unit( 1.f - cross * cross );
                body = .50f + .32f * light + .139f * straw + .066f * wall - .103f * split -
                       .111f * node + smudge;
                rise = .038f + .091f * wall - .068f * split + .075f * node +
                       .036f * face + .022f * straw + .033f * p.tear * v;
                rough = .26f + .18f * light + .113f * split - .081f * wall + .06f * node;
                break;
            }
            case Form::Blade: {
                const float spine = ridge( u, .059f, pixel );
                const float shave = unit( .42f + .44f * t );
                side = w * ( 1.19f - .76f * shave + .11f * chaff ) - std::abs( u );
                reach -= h * ( .06f + .16f * cross * shave );
                body = .46f + .35f * light + .084f * spine - .116f * shave + smudge;
                rise = .055f + .059f * spine + .034f * arch;
                rough = .37f + .17f * p.phase - .05f * spine + .026f * chaff;
                break;
            }
            case Form::Husk: {
                // Flattened hull. The fractured kernel can remain on
                // only one end. The two rolled lips are asymmetric.
                const float cheek = std::abs( v - .14f * t );
                const float edge = .54f + .46f * arch + .26f * p.scission * t;
                const float mouth = ramp( .30f, .86f, t ) * std::abs( p.tear );
                reach -= h * ( .017f + .16f * cross + .27f * mouth * ( v * p.tear > 0.f ) );
                side = w * ( edge - cheek + .092f * chaff );
                const float flange = ridge( ( cheek - .71f * edge ) * w, .075f, pixel );
                const float scar = ridge( u - p.rib * .48f * w, .055f, pixel );
                const float starch = ramp( .24f, .66f, t - .35f * cross + .3f * p.rib );
                body = .37f + .30f * light + .109f * flange - .151f * scar +
                       .127f * straw + .138f * starch + smudge;
                rise = .026f + .137f * flange - .074f * scar + .094f * starch +
                       .023f * straw + .029f * arch;
                rough = .32f + .18f * light - .096f * flange + .125f * starch + .072f * chaff;
                break;
            }
            case Form::Fragment: {
                const float corner = .39f * t + v;
                side = w * ( .67f + .26f * arch + .152f * chaff - std::abs( corner ) );
                reach -= h * ( .16f * cross + .154f * std::abs( p.rib - t * .42f ) );
                body = .31f + .43f * light + smudge + .074f * straw;
                rise = .135f * arch - .053f * cross + .043f * chaff;
                rough = .44f + .25f * p.phase + .056f * chaff;
                break;
            }
            }
            const float edge = std::min( reach, side );
            if ( edge <= -.72f * pixel ) return;
            // A subpixel blade pays only the projected width it covers.
            const float weight = ramp( -.72f * pixel, .72f * pixel, edge ) *
                                 unit( 2.f * w / pixel ) * ramp( -.158f, .038f, load + rise );
            top.lay( weight, load, rise, body, rough );
        } );
    }
};
} // namespace chaff

class Organic {
    using Field = bench::Field;
    const street::Recipe recipe;
    const float pixel;
    const bool stable;
    Field compress, binding, wheel, wad, grit, dry;
    chaff::Remnants remnants;
public:
    Organic( const Spec& s, unsigned slot )
      : recipe( chaff::registered( s, slot ) ), pixel( s.pitchMmX ), stable( slot == 31u ),
        compress( s, 0x4a71u, 1.24f * recipe.spacing, .78f * recipe.spacing ),
        binding( s, 0x2bd3u, .81f * recipe.spacing, .19f * recipe.spacing ),
        wheel( s, 0xaf11u, 3.2f * recipe.inclusion, .66f * recipe.inclusion ),
        wad( s, 0xc2cdu, .94f * recipe.inclusion, .76f * recipe.inclusion ),
        grit( s, 0x5f47u, 1.09f * recipe.particle, .87f * recipe.particle ),
        dry( s, 0xeb89u, .52f * recipe.particle, .41f * recipe.particle ),
        remnants( s, stable ) {}

    Signal sample( float xMm, float yMm ) const {
        using namespace bench;
        if ( !std::isfinite( xMm ) || !std::isfinite( yMm ) ||
             std::abs( xMm ) > 320000.f || std::abs( yMm ) > 320000.f )
            throw std::invalid_argument( "Invalid organic chart sample" );
        const float x = cycle( xMm, 320.f ), y = cycle( yMm, 320.f );
        // Longitudinal is chart X. All bends are periodic displacements
        // of the material coordinates. Never rotate a wrapped square.
        const float press = compress( x, y );
        const float band0 = binding( x, y + .091f * recipe.spacing * press );
        const float u = x + .37f * recipe.inclusion * band0;
        const float v = y + recipe.inclusion * ( .78f * press + .29f * band0 );
        const float smear = wheel( u, v );
        const float grit0 = grit( x, y );
        const float fibre = dry( x + .23f * recipe.particle * band0, y + .33f * recipe.particle * grit0 );
        const float meal = wad( u + .18f * recipe.inclusion * smear, v + .27f * recipe.inclusion * grit0 );
        const float lump = ramp( -.32f, .49f, .61f * meal + .43f * smear + .51f * press + .16f * grit0 );
        const float flake = unit( .61f + .63f * meal - .28f * smear );
        const float groove = band( meal - .43f * smear + .16f * band0, .051f, .088f ) * flake;
        const float pore = ramp( .34f, .73f, -.64f * grit0 - .53f * fibre + .13f * band0 );
        const float hull = ramp( .18f, .76f, .22f * smear + .81f * grit0 + .58f * fibre );
        const float body = ( stable ? .296f : .322f ) + .133f * band0 + .145f * grit0 +
                           .073f * fibre + .063f * smear + .084f * lump + .148f * hull;
        const float bed = .444f + recipe.relief * ( .129f * press + .184f * ( lump - .5f ) +
                          .073f * grit0 + .052f * fibre + .057f * smear - .083f * groove -
                          .129f * pore + .057f * hull );
        const float scatter = .371f + .36f * recipe.bias + .18f * pore + .085f * grit0 -
                              .068f * band0 + .085f * fibre + .088f * flake;
        chaff::Top surface{ body, bed, scatter, bed };
        remnants.place( x, y, pixel, .54f * press + .46f * smear, fibre, surface );
        return { unit( surface.pigment ), unit( surface.height ), unit( surface.scatter ) };
    }
};
} // namespace orra::section
