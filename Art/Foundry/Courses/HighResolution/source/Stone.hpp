#pragma once
#include "Section.hpp"
#include "Recipes.hpp"
#include "BenchGrain.hpp"
#include "Smut.hpp"
#include <string>

// Interior of one course material. A point, settlement, missing corner,
// damaged end, wheel polish, trapped silt and rain all have owners outside
// this section. Nothing depends on the camera, district or environment.
namespace orra::section {
namespace street {
inline unsigned parse( const std::string& mode ) {
    if ( mode.size() < 8 || mode.size() > 9 || mode.compare( 0, 7, "street-" ) ||
         ( mode.size() > 8 && mode[7] == '0' ) )
        throw std::invalid_argument( "Missing street stock" );
    unsigned slot = 0;
    for ( size_t i = 7; i < mode.size(); ++i ) {
        if ( mode[i] < '0' || mode[i] > '9' ) throw std::invalid_argument( "Invalid stock address" );
        slot = slot * 10 + unsigned( mode[i] - '0' );
    }
    return slot;
}

inline Recipe registration( const Spec& s, unsigned slot ) {
    const auto known = []( float a, float b ) { return std::abs( a-b ) < 1.e-5f; };
    const auto pitch = [&]( float p ) {
        return known( p, 320.f / 2048.f ) || known( p, 320.f / 4096.f );
    };
    for ( const auto& r : records ) {
        if ( r.slot != slot ) continue;
        if ( !s.seed || !known( s.widthMm, 320.f ) || !known( s.heightMm, 320.f ) ||
             !pitch( s.pitchMmX ) || s.pitchMmX != s.pitchMmY || !known( s.reliefMm, r.depth ) ||
             !known( s.spacingMm, r.spacing ) || !known( s.inclusionMm, r.inclusion ) ||
             !known( s.toothMm, r.particle ) )
            throw std::invalid_argument( "Missing or changed street material measurements" );
        return r;
    }
    throw std::invalid_argument( "Not a registered street section" );
}

struct Fragment {
    float face, core, rim, tone, slope, angle;
};

// Staggered sites in a periodic domain. Scramble both coordinates before
// sampling. Closest two sites clip one anhedral fragment against a neighbour.
// The outer fraction is used only on the exposed grains, never as a drawn
// network of cracks through the stone.
class Fragments {
    int count;
    float scale;
    unsigned key;
public:
    Fragments( float widthMm, float pitchMm, unsigned seed )
        : count( std::max( 4, int( std::round( 320.f / widthMm ) ) ) ),
          scale( float( count ) / 320.f ), key( seed ) {
        (void)pitchMm;
    }

    Fragment at( float x, float y, float ecc, float cleavage ) const {
        using namespace bench;
        const float u = x*scale + .371f, v = y*scale + .547f;
        const int i = int( std::floor( u ) ), j = int( std::floor( v ) );
        const float fx = u-float(i), fy = v-float(j);
        auto foldback = [&]( int a ) { return unsigned( a < 0 ? a+count : a >= count ? a-count : a ); };
        float d = 99.f, d2 = 99.f, sx = 0.f, sy = 0.f;
        unsigned chosen = 0;
        for ( int b = -1; b <= 1; ++b ) {
            const unsigned tag = key + 0x9e3779b9U*foldback( j+b );
            for ( int a = -1; a <= 1; ++a ) {
                const unsigned k = fold( 0x8da6b343u*foldback( i+a ) ^ tag );
                const float dx = fx - float( a ) - (.086f + .828f*float( k & 2047u )/2047.f);
                const float dy = fy - float( b ) - (.086f + .828f*float((k>>11)&2047u)/2047.f);
                const float z = dx*dx + dy*dy;
                if ( z < d ) { d2 = d; d = z; chosen = k; sx = dx; sy = dy; }
                else d2 = std::min( d2, z );
            }
        }
        const float tone = fraction(chosen^0x411ca131u);
        const float angle = fraction(chosen^0x5871866fu) - .5f;
        const float size = .16f + .43f*fraction(chosen+0x1d6491d9u);
        const float ox = sx + 1.36f*angle*sy, oy = sy - 1.36f*angle*sx;
        const float boundary = std::max( std::abs(ox)+.36f*std::abs(oy),
                                         (1.f + ecc) * std::abs(oy) + .24f*std::abs(ox) );
        const float span = mix( std::sqrt(d), boundary, cleavage );
        const float reach = std::min( size-span, .79f*(d2-d) );
        const float face = ramp( .00f, .083f, reach );
        return { face, ramp( .065f, .18f, reach ), band( reach-.066f, .029f, .027f ),
                 tone, unit( .5f + .66f*ox - .31f*oy ), angle };
    }
};

struct Cut {
    float spall=0, step=0, pick=0, rub=0, flaw=0, pin=0, clast=0, ghost=0;
};
enum MarkKind : unsigned { Bruise, Hollow, Pick, Drag, Tear, Lath, Inclusion };

inline void dressing( bench::Bed& surface, const Spec& s, const Recipe& r ) {
    using namespace bench;
    Run ran( s.seed ^ 0xbad73f21u );
    const float block = s.spacingMm, k = s.inclusionMm;
    const auto pos = [&]() { return ran.value( 0.f, 320.f ); };
    const auto pi = [&]() { return ran.value( -3.14159f, 3.14159f ); };
    auto mark = [&]( MarkKind type, float x, float y, float span, float width, float theta, float pressure ) {
        surface.strike( type, x, y, span, width, theta, pressure, ran.value(-1.f,1.f) );
    };
    // Marks left within the dressed face by a run of the cutting iron.
    // The tool occasionally skids or strikes an existing loss.
    const float swing = ran.value( -.62f, .62f );
    const unsigned runs = unsigned( 1800.f * r.tools / block );
    for ( unsigned i=0; i<runs; ++i ) {
        const float x=pos(), y=pos(), theta=swing+ran.value(-.72f,.72f);
        const float ex=std::cos(theta), ey=std::sin(theta);
        const float length=ran.value( .13f,.43f )*block;
        const float force=ran.value( .37f,1.f );
        const float width=ran.value( .24f,1.22f );
        mark( Drag, x, y, length, ran.value(1.18f,4.4f), theta, force );
        const int repeats=ran.count( 2, 7 );
        float along=-length, transverse=0;
        for ( int n=0; n<repeats; ++n ) {
            const float a=x+along*ex-transverse*ey, b=y+along*ey+transverse*ex;
            mark( Pick, a, b, width*ran.value(.63f,1.4f), width*ran.value(.48f,.87f),
                  theta+ran.value(-.61f,.61f), force*ran.value(.49f,1.08f) );
            along+=length*ran.value(.7f,1.4f)/float(repeats);
            transverse+=width*ran.value(-.72f,.82f);
        }
    }
    // A pock is made from conjoined angular losses, occasional feather
    // fractures, and the shallower flakes at the lip of the break.
    const unsigned breaks=unsigned( 13.f + r.tools*29.f + 31.f*r.pore );
    for ( unsigned i=0; i<breaks; ++i ) {
        const float x=pos(), y=pos(), theta=pi();
        const float a=ran.value(1.8f,.16f*block+3.27f), b=ran.value(.32f,.93f)*a;
        const float impact=ran.value(.31f,.92f);
        mark( Bruise,x,y,a,b,theta,impact );
        const int count=ran.count( 1, 6 );
        for ( int t=0;t<count;++t ) {
            const float angle=theta+ran.value(-1.91f,1.91f);
            const float d=ran.value(.27f,.92f)*b;
            mark( Hollow,x+std::cos(angle)*d,y+std::sin(angle)*d,a*ran.value(.11f,.47f),
                  b*ran.value(.26f,.76f),angle,impact*ran.value(.46f,.94f) );
        }
        if ( i%3u==1u )
            mark( Tear,x,y,a*ran.value(1.12f,3.42f),ran.value(.24f,1.11f),theta+.23f,impact );
    }
    const unsigned count=unsigned( std::clamp( 3700.f / k, 210.f, 2700.f ) );
    for ( unsigned i=0;i<count;++i ) {
        const float x=pos(), y=pos(), theta=pi(), pressure=ran.value(.36f,.97f);
        const float a=std::clamp(k*ran.value(.29f,.78f),.36f,4.27f), b=ran.value(.19f,.73f)*a;
        if ( i&1u ) mark(Inclusion,x,y,a,b,theta,pressure);
        else {
            mark(Lath,x,y,a*.86f,b*.37f,theta,pressure);
            if ( i%6u==0u )
                mark(Lath,x+.63f*a,y-.24f*b,a*.52f,b*.4f,theta-.31f,pressure);
        }
    }
}

inline Cut scribed( const bench::Bed& marks, float x, float y, float p, float grain,
                    float dust, float fines, float cleavage ) {
    using namespace bench;
    Cut c;
    marks.visit( x, y, [&]( const Mark& m, float u, float v ) {
        const float a=std::abs(u), b=std::abs(v);
        const float taper=1.f-ramp(.68f,.99f,std::max(a,b));
        const float device=p*std::sqrt(m.vx*m.vx + m.vy*m.vy);
        const float pressure=taper*m.strength*(1.f-ramp(.73f,2.2f,device));
        const float d=std::max(.55f*a+.83f*b, a+.13f*b) + .24f*m.trait*v +
                      .159f*grain + .099f*dust + .071f*fines;
        const float inside=pressure*(1.f-ramp(.43f,.819f,d));
        switch ( m.kind ) {
        case Bruise:
        case Hollow: {
            const float shell=d+.056f*cleavage;
            const float flank=.68f+.28f*u*m.trait+.176f*grain;
            c.spall=std::max(c.spall,flank*inside);
            c.step=std::max(c.step,pressure*band(shell-.713f,.095f,.073f));
            break;
        }
        case Pick:
            c.pick=std::max(c.pick,inside*( .74f + .31f*u ));
            break;
        case Drag:
            c.rub=std::max(c.rub,pressure*(1.f-ramp(.03f,.91f,u*u+v*v+.11f*dust)));
            break;
        case Tear: {
            const float bias=v+.47f*dust+.32f*grain+.23f*fines+.39f*m.trait*(a-.5f);
            c.flaw=std::max(c.flaw,pressure*band(bias,.16f,.16f+.292f*device));
            break;
        }
        case Lath:
            c.pin=std::max(c.pin,inside*(.79f+.24f*cleavage));
            break;
        case Inclusion:
            if (m.trait<-.12f) c.ghost=std::max(c.ghost,inside);
            else c.clast=std::max(c.clast,inside);
            break;
        }
    });
    return c;
}
} // namespace street

class Stone {
    using Grains = street::Fragments;
    using Recipe = street::Recipe;
    using Grain = bench::Field;
    const Recipe r;
    street::Smut smut;
    const float pitch, fineGain, faceGain, direction, season, bend, growth;
    Grain rock, banding, clay, glass, speck, pores, dust, lode, comb, rut;
    Grains cover, grains;
    bench::Bed marks;
    static float variation( const Spec& s, unsigned tag, float lo, float hi ) {
        return bench::mix(lo,hi,bench::fraction(s.seed ^ tag));
    }

public:
    Stone( const Spec& s, unsigned slot )
        : r( street::registration(s,slot) ), smut(s,r), pitch(s.pitchMmX),
          fineGain(bench::ramp(.71f,2.05f,r.particle/pitch)),
          faceGain(bench::ramp(.64f,2.18f,r.inclusion/pitch)),
          direction(variation(s,8209,-1.f,1.f)), season(variation(s,8213,-.08f,.08f)),
          bend(variation(s,8221,-1.f,1.f)), growth(variation(s,8231,.948f,1.067f)),
          rock(s,431,1.91f*r.spacing,1.28f*r.spacing),
          banding(s,433,1.87f*r.spacing,.61f*r.spacing),
          clay(s,439,.42f*r.spacing,.46f*r.spacing),
          glass(s,443,r.inclusion*2.13f,r.inclusion*1.72f),
          speck(s,449,r.inclusion*.78f,r.inclusion*.64f),
          pores(s,457,std::max(.19f,r.particle),std::max(.191f,r.particle*1.09f)),
          dust(s,461,std::max(.13f,r.particle*.51f),std::max(.142f,r.particle*.54f)),
          lode(s,463,1.43f*r.spacing,r.spacing*.163f),
          comb(s,467,r.inclusion*4.1f,std::max(.49f,r.particle*1.71f)),
          rut(s,479,r.spacing*.78f,r.inclusion*.73f),
          cover(r.inclusion,pitch,s.seed^0x22907a13u),
          grains(std::max(.183f,r.particle),pitch,s.seed^0x5bd1437fu),
          marks(s) {
        if (r.fabric==street::Fabric::Husk)
            throw std::invalid_argument("Organic material routed to the stone press");
        street::dressing(marks,s,r);
    }

    Signal sample( float xMm, float yMm ) const {
        using namespace bench;
        using street::Fabric;
        if ( !std::isfinite(xMm) || !std::isfinite(yMm) || std::abs(xMm)>320000.f ||
             std::abs(yMm)>320000.f ) throw std::invalid_argument("Street chart outside address space");
        const float x=cycle(xMm,320.f), y=cycle(yMm,320.f);
        const float slab=rock(x,y);
        const float weave=banding( x, y+.17f*r.spacing*slab );
        const float cloud=clay( x+.27f*r.spacing*weave, y+.17f*r.spacing*slab );
        const float drift=r.spacing*(.081f*weave + .071f*slab + .023f*cloud);
        const float mineral=glass( x+drift, y+.16f*r.inclusion*cloud );
        const float grit=speck( x+.31f*r.inclusion*mineral, y+.21f*r.inclusion*cloud );
        const float grain=pores( x+.47f*r.particle*grit, y+.61f*r.particle*mineral );
        const float fines=dust( x+.26f*r.particle*grain, y+.34f*r.particle*grit );
        const float stratum=lode( x, y+drift+.31f*r.inclusion*mineral );
        const float scales=comb( x, y+drift+.381f*r.inclusion*mineral+.11f*r.inclusion*grain );
        const float score=rut( x,y+drift+.39f*r.inclusion*grit );
        const float worn=unit( .49f+.44f*cloud+.59f*weave+.16f*mineral );
        const float paper=ramp(.361f,.779f,.57f*fines+.71f*grain+.114f*grit);
        const float cavity=ramp(.375f,.713f,-.54f*fines-.69f*grain+.216f*grit);
        const float gritSize=std::max(r.particle,.183f);
        const auto crystal=cover.at( x+r.inclusion*(.47f*cloud+.149f*grit+.045f*grain),
                                   y+r.inclusion*(.35f*mineral+.17f*grit+.051f*fines),
                                   .51f*std::abs(bend), .85f );
        const auto fine=grains.at( x+gritSize*(.51f*grit+.22f*fines),
                                  y+gritSize*(.55f*mineral+.18f*grain), .39f, .71f );
        const auto cut=street::scribed(marks,x,y,pitch,grit,mineral,fines,score);
        const float face=crystal.face*faceGain;
        const float bed=unit(.75f*crystal.core+.24f*crystal.face);
        const float gritTone=(fine.tone-.5f)*fine.face*fineGain;
        const float mica=face*(1.f-ramp(.04f,.215f,crystal.tone));
        const float pale=face*ramp(.59f,.96f,crystal.tone);
        const float facet=face*(crystal.slope-.5f);
        const float rub=unit(.4f*worn+.38f*cut.rub+.12f*slab+.16f*face);
        const float nick=unit(.89f*cut.spall+.74f*cut.pick+.57f*cut.flaw);
        const float fragment=cut.pin+cut.clast-cut.ghost;
        const float edges=crystal.rim*faceGain;
        const float mass=.116f*slab+.087f*weave+.081f*cloud;
        const float surface=.033f*cloud+.038f*mineral+.045f*grit;
        const float powder=.081f*grain+.059f*fines+.23f*gritTone;
        float pigment=.441f + .36f*season + mass;
        float depth=.516f + surface;
        float scatter=.449f+r.bias-.25f*rub;
        float stiffness=.8f;
        switch ( r.fabric ) {
        case Fabric::Dyke: {
            // Short pale laths break the skin of the dark, compact mass.
            // Larger inclusions remain isolated, with small empty casts.
            const float spar=unit( .39f*pale+.85f*cut.pin+.39f*cut.clast+.41f*paper );
            const float loss=unit(.61f*cut.ghost+.39f*mica+.55f*cavity);
            pigment += .046f*mineral+.061f*grit+.81f*powder+.392f*spar-.23f*loss;
            depth += .021f*score+.12f*powder+.036f*spar-.187f*loss+.095f*facet;
            scatter += .121f*grit+.069f*fines+.141f*loss-.261f*spar;
            break;
        }
        case Fabric::Granite: {
            // Mixed light feldspar and quartz, sharp dark flakes, matrix
            // abrasion and pockets left by plucked-out accessory grains.
            const float quartz=face*(.51f*crystal.tone+.49f*bed);
            const float pluck=unit(.91f*cut.ghost+.36f*cavity+.27f*mica);
            pigment += .115f*mineral+.08f*grit+powder+.17f*quartz+.234f*pale-
                       .31f*mica+.17f*fragment-.23f*pluck+.123f*paper;
            depth += .09f*bed+.211f*facet+.044f*edges+.16f*powder-.046f*mica-
                     .169f*pluck+.056f*fragment;
            scatter += .137f*grit+.099f*grain-.213f*quartz-.145f*pale+.13f*pluck+.141f*edges;
            break;
        }
        case Fabric::Bedding:
        case Fabric::Shale: {
            // Local cross-bedding and chips follow a common bedding axis.
            const float raw=.72f*stratum+.21f*score+.084f*grit+.183f*scales;
            const float slabby=r.fabric==Fabric::Shale ? 1.f : .54f;
            const float cleft=ramp(.019f,.193f,raw)-.5f;
            const float scale=ramp(.37f,.82f,-.64f*scales-.31f*grit-.46f*stratum);
            const float lip=band(raw-.054f,.028f,.037f);
            const float flock=.47f*fragment+.28f*pale+.33f*paper-.31f*mica;
            pigment += .115f*raw+.067f*scales+.076f*grit+.71f*powder+.294f*flock-
                       .114f*scale+.071f*lip+.059f*cleft;
            depth += slabby*(.15f*cleft+.053f*lip-.17f*scale+.081f*score)+.045f*scales+
                     .23f*powder+.041f*flock-.116f*cavity;
            scatter += .157f*grit+.117f*grain+.207f*scale-.116f*cleft+.05f*lip;
            break;
        }
        case Fabric::Ragstone:
        case Fabric::Lime: {
            const float shell=face*band( crystal.slope-.42f-.16f*crystal.angle,.115f,.081f );
            const float crystalite=unit(.61f*cut.clast+.39f*cut.pin+.36f*pale+.73f*shell);
            const float voids=unit(.82f*cut.ghost+.39f*cavity+.31f*mica+.4f*nick+.17f*edges);
            pigment += .144f*mineral+.055f*stratum+.119f*grit+powder+.312f*crystalite-.22f*voids;
            depth += .059f*stratum+.103f*mineral+.15f*crystalite+.36f*powder-.259f*voids;
            scatter += .121f*fines+.16f*grit+.24f*voids-.269f*crystalite;
            break;
        }
        case Fabric::PavingTar:
        case Fabric::BrokenRock:
        case Fabric::Granular: {
            const bool bituminous=r.fabric==Fabric::PavingTar;
            const bool broken=r.fabric==Fabric::BrokenRock;
            const float mixStock=bituminous?.51f:1.f;
            const float large=unit(.14f*crystal.core+.86f*face);
            const float small=fineGain*fine.face*(1.f-large);
            const float exposed=unit(.92f*large+.91f*small+.12f*paper);
            const float pebble=large*(crystal.tone-.5f)+small*(fine.tone-.5f);
            const float tops=.46f*facet+small*(fine.slope-.5f);
            const float valley=1.f-exposed;
            const float diversity=broken?.49f:.369f;
            pigment += mixStock*(diversity*pebble+.102f*exposed+.173f*tops-.194f*valley)+
                       .072f*grit+.054f*mineral+.88f*powder+.082f*fragment;
            depth += mixStock*(.263f*(exposed-.5f)+.236f*tops-.114f*cavity-.041f*edges)+
                     .11f*facet+.136f*powder;
            scatter += .187f*valley-.144f*exposed+.117f*grain+.107f*edges-.221f*pebble;
            stiffness=bituminous?.52f:.71f;
            break;
        }
        case Fabric::Chert: {
            // Conchoidal scars are centred on a small subset of broken
            // fragments. The outer pale skin survives in broad remnants.
            const float shell=face*band( crystal.slope+.137f*grit-.51f,.144f,.118f );
            const float cortex=ramp(.229f,.55f,.52f*cloud+.273f*mineral+.48f*weave+.083f*fines);
            const float flake=unit(.721f*cut.spall+.69f*shell*mica+.33f*cut.flaw);
            pigment += .318f*cortex+.097f*facet+.056f*grit+.27f*powder+.134f*flake+
                       .16f*fragment-.148f*mica;
            depth += .053f*cortex+.187f*facet-.261f*flake+.03f*edges+.16f*powder;
            scatter += .29f*cortex-.224f*flake+.118f*mineral+.041f*grit;
            break;
        }
        case Fabric::Paver: {
            const float firing=.17f*mineral+.17f*stratum+.43f*cloud+.48f*weave;
            const float seal=ramp(.016f,.51f,firing);
            const float grog=unit(.58f*cut.clast+.49f*pale+.55f*paper);
            const float hole=unit(.76f*cut.ghost+.58f*cavity+.31f*mica);
            pigment += .087f*firing+.079f*scales+.061f*grit+.72f*powder+.224f*grog-.222f*hole;
            depth += .039f*scales+.144f*grog-.176f*hole+.24f*powder;
            scatter += .136f*fines+.114f*grit-.216f*seal+.158f*hole;
            break;
        }
        case Fabric::Endgrain:
        case Fabric::PitchWood: {
            // A cross-cut block has open end pores and unequal annual
            // rings. The pith normally lies outside one actual block.
            const bool sealed=r.fabric==Fabric::PitchWood;
            const float phase=6.2831853072f/320.f;
            const float sx=std::sin(phase*(x+.17f*drift))*.5f;
            const float sy=std::sin(phase*(y+.17f*drift)+bend*.74f);
            const float cosine=std::cos(phase*(y+.17f*drift)+bend*.74f);
            const float turns=std::round(320.f/r.inclusion);
            const float roll=(.082f*sy+.093f*cosine)*direction+.015f*sx+.0017f*grain+.0026f*grit;
            const float rings=turns*(x/320.f+roll)+1.24f*weave+.187f*mineral;
            const float freq=fract(rings);
            const float late=band(.5f-freq,.092f*growth,.044f+pitch*.27f/r.inclusion);
            const float ray=band(score-.21f,.05f,.042f)*unit(.61f+.55f*mineral);
            const float pores0=cavity*(1.f-.69f*late);
            const float film=sealed?unit(.43f+.78f*cloud+.18f*score):0.f;
            pigment += (1.f-film)*(.084f*score+.077f*grain+.046f*fines-.216f*late+
                                    .069f*ray-.126f*pores0)-.093f*film;
            depth += (1.f-.67f*film)*(.081f*late+.07f*score+.017f*grain-.109f*pores0+
                                     .033f*ray-.19f*cut.flaw);
            scatter += .132f*grit-.087f*late+.171f*pores0-.233f*film;
            stiffness=.59f;
            break;
        }
        case Fabric::Husk: throw std::logic_error("Unregistered organic sampler");
        case Fabric::Dust:
        case Fabric::Clay: {
            const bool sift=r.fabric==Fabric::Dust;
            const bool clayey=r.fabric==Fabric::Clay;
            const float clump=ramp(.078f,.42f,cloud+.62f*grit+.19f*grain);
            const float drifted=.063f*score+.097f*scales+.17f*stratum;
            const float heap=.19f*(clump-.5f)+.123f*mineral+.091f*grit;
            const float body=clayey? .76f*drifted+.39f*heap : heap;
            const float tangle=unit(.32f*paper);
            pigment += body+(sift?.92f:.66f)*powder+.193f*tangle+.101f*fragment;
            depth += .64f*body+.149f*tangle+.031f*fines-.149f*cavity;
            scatter += .161f*grit+.127f*fines-.116f*clump+.071f*scales;
            stiffness=.18f;
            break;
        }
        }
        const float blister=unit(cavity*(.23f+1.31f*r.pore)+.29f*cut.ghost);
        pigment += stiffness*(.072f*cut.step-.227f*nick+.069f*cut.rub-.077f*blister);
        depth = .5f + r.relief*(depth-.5f) +
                stiffness*(.061f*cut.step-.336f*nick+.018f*cut.rub-.103f*blister);
        scatter += stiffness*(.238f*nick-.163f*cut.rub+.119f*blister+.044f*cut.step);

        // Scalar ramp inputs. Maya uses its original pigment and scatter
        // palettes. Depth goes through the registered Section response.
        const auto out = smut.apply(x,y,{pigment,depth,scatter},cloud,rub);
        return { unit(out.pigment), unit(out.height), unit(out.scatter) };
    }
};
} // namespace orra::section
