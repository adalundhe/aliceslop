#pragma once
#include "Section.hpp"
#include "Recipes.hpp"
#include "BenchGrain.hpp"
#include <optional>

// Dry interior material for the Maya press. Placement, amount, particle
// transport, coverage and moisture have other owners. All distances in mm.
namespace orra::section::street {
namespace smut {
struct Sieve {
    unsigned slot;
    Fabric support;
    float size, rough, smut, ash, coke, spar, clast, centres;
};
// 'size' and dry roughness are checked against the signed Fabric rows.
// Remaining columns are art decisions: depth of dark fines and grey dust,
// shares amongst visible fragments, span and centres per 100 cm².
inline constexpr Sieve lots[] = {
    {12u, Fabric::Dust, .053f, .82f, .84f, .25f, .53f, .18f, 1.92f, 570.f},
    {18u, Fabric::Granular, 1.67f, .76f, .32f, .08f, .19f, .65f, 3.41f, 254.f},
    {28u, Fabric::Dust, .19f, .83f, .24f, .19f, .13f, .49f, 1.83f, 421.f},
    {29u, Fabric::Dust, .084f, .87f, .48f, .73f, .43f, .21f, 2.64f, 352.f}
};

enum Mark : unsigned { Drift, Coal, Spar, Cinder, Flake };
struct Contact {
    float tide{}, shell{}, hollow{}, crystal{}, coal{}, cleavage{}, scale{};
};
class Dressing {
    Sieve lot;
    float width,height,pitch,clump;
    bench::Field spread, rag, meal, pollen;
    bench::Bed bed;

    void scatter( const Spec& spec, const Recipe& r ) {
        bench::Run draw( spec.seed ^ ( 0x5314a71du + lot.slot * 0x9e3779b9u ) );
        const float area = width * height;
        const int lobes = int( std::round( .56f * area / (r.spacing*r.spacing) ) );
        const int count = int( std::round( lot.centres * area * .0001f ) );
        const float drift = draw.value(-3.14f,3.14f);
        for ( int i=0; i<lobes; ++i ) {
            // Windrows inside a deposit, no explicit pavement edge.
            const float x = draw.value(0,width);
            const float y = draw.value(0,height);
            const float a = r.spacing * draw.value(.34f,1.41f);
            const float b = a * draw.value(.12f,.42f);
            const float theta = drift + draw.value(-.73f,.73f);
            const float weight = draw.value(.36f,1.f);
            const float kink = draw.value(-.41f,.41f);
            bed.strike( Drift, x, y, a, b, theta, weight, kink );
        }
        for ( int i=0; i<count; ++i ) {
            const float x = draw.value(0,width);
            const float y = draw.value(0,height);
            // Broadly clustered, graded coarse tail. These are fragments
            // and aggregates, never an enlarged individual soot particle.
            if ( draw.value(-1.f,1.f) > .39f + .94f*spread(x,y) ) continue;
            const float dice = draw.value(0,1);
            const Mark kind = dice<lot.coke ? Cinder : dice<lot.coke+lot.spar ? Spar : Coal;
            const float size = draw.value(.2f,1.f);
            const float a = lot.clast*(.24f+.79f*size*size);
            const float b = a*draw.value(.42f,.92f);
            const float theta = draw.value(-3.14f,3.14f);
            const float strength = draw.value(.46f,1.f);
            const float vein = draw.value(-1.f,1.f);
            bed.strike(kind,x,y,a,b,theta,strength,vein);
            // Crushed chips scatter in the vicinity of their own parent.
            const int pieces = draw.count(0,5);
            for ( int j=0; j<pieces; ++j ) {
                const float u = x+a*draw.value(-2.74f,2.74f);
                const float v = y+a*draw.value(-2.11f,2.11f);
                const float w = a*draw.value(.20f,.53f);
                const float t = w*draw.value(.48f,.94f);
                const float phi = theta+draw.value(-1.3f,1.3f);
                const float chip = draw.value(.44f,.93f);
                const Mark daughter = kind==Cinder && j%2 ? Flake : kind;
                bed.strike(daughter,u,v,w,t,phi,chip,vein);
            }
        }
    }

    Contact local( float x, float y, float fragment, float powder ) const {
        using bench::unit;
        using bench::ramp;
        Contact c;
        bed.visit(x,y,[&]( const bench::Mark& spot, float u, float v ) {
            const float du = std::abs(u), dv = std::abs(v);
            const float footprint = pitch*std::sqrt(spot.vx*spot.vx + spot.vy*spot.vy);
            const float fade = ramp(.38f,1.41f,.99f/std::max(footprint,.001f));
            if ( fade<=0.f ) return;
            const float support = (1.f-ramp(.79f,.996f,std::max(du,dv)))*spot.strength*fade;
            if ( spot.kind==Drift ) {
                const float axis = v + spot.trait*(.28f-u*u) + .178f*fragment;
                const float thickness = .39f-.22f*u+.093f*fragment+.10f*powder;
                const float lobed = u*u+.91f*std::abs(axis)-thickness;
                const float deposit = support*(1.f-ramp(-.16f,.19f+footprint,lobed));
                c.tide = std::max(c.tide,deposit);
                return;
            }
            const float nose = du+.21f*v*spot.trait;
            const float back = dv+.18f*u;
            const float split = .78f*std::abs(u+.71f*v*spot.trait)+.46f*dv;
            const float contour = std::max({nose,back,split})+.097f*fragment+.087f*powder;
            const float band = .054f+.34f*footprint;
            const float body = support*(1.f-ramp(.65f-band,.65f+band,contour));
            const float facet = unit(1.1f-contour-.25f*std::abs(u-v*spot.trait));
            if ( spot.kind==Cinder ) {
                // Irregular clinker wall around a vesicle. The depression
                // alters physical relief and dry scatter independently.
                const float hole = body*(1.f-ramp(.06f,.33f+band,
                    std::abs(u+.28f*spot.trait)+.81f*dv+.189f*powder));
                c.shell = std::max(c.shell,body);
                c.hollow = std::max(c.hollow,hole);
            } else if ( spot.kind==Spar ) {
                c.crystal = std::max(c.crystal,body);
                c.cleavage = std::max(c.cleavage,body*facet);
            } else if ( spot.kind==Flake ) {
                c.scale = std::max(c.scale,body);
            } else {
                c.coal = std::max(c.coal,body*(.69f+.31f*facet));
            }
        });
        return c;
    }

public:
    Dressing( const Spec& s, const Recipe& r, Sieve p )
        : lot(p), width(s.widthMm), height(s.heightMm), pitch(std::max(s.pitchMmX,s.pitchMmY)),
          clump(r.inclusion),
          spread(s,0x4371a23du,1.64f*r.spacing,.94f*r.spacing),
          rag(s,0x45808f7bu,2.17f*r.inclusion,1.51f*r.inclusion),
          meal(s,0x39cb7f15u,.39f*r.inclusion,.26f*r.inclusion),
          pollen(s,0xcaf7bd41u,std::max(.134f,2.42f*r.particle),std::max(.129f,2.19f*r.particle)),
          bed(s) { scatter(s,r); }

    Signal apply( float x, float y, Signal stock, float cloud, float rub ) const {
        using bench::unit;
        using bench::ramp;
        x=bench::cycle(x,width);
        y=bench::cycle(y,height);
        const float bank=spread(x,y);
        const float ragged=rag(x+.68f*clump*cloud,y+.37f*clump*bank);
        const float crumble=meal(x+.17f*clump*ragged,y-.16f*clump*cloud);
        const float dust=pollen(x,y);
        const auto c=local(x,y,ragged,crumble);
        // A swept veil catches in the underlying low spots. Abrasion
        // leaves the troughs, breaking the edges around exposed crystals.
        const float burden=.36f*bank+.23f*cloud+.16f*ragged+.11f*crumble+.077f*dust+
                           .56f*c.tide+.25f*(.5f-unit(stock.height))-.29f*rub;
        const float veil=ramp(-.018f,.34f,burden);
        const float grey=lot.ash*ramp(.21f,.58f,.53f*crumble+.58f*ragged-.24f*bank+.21f*dust);
        const float heap=veil*lot.smut;
        const float clinker=c.shell-.68f*c.hollow;
        const float quartz=c.crystal-.29f*c.cleavage;
        const float chip=c.coal+c.shell;
        const float body=stock.pigment-.286f*heap+.24f*grey+.071f*crumble+.044f*dust+
                         .49f*quartz+.29f*c.scale-.271f*chip+.071f*clinker-.12f*c.hollow;
        const float relief=stock.height+.149f*veil+.048f*grey+.039f*crumble+
                           .262f*c.cleavage+.068f*c.crystal+.084f*c.coal+.278f*c.shell-
                           .365f*c.hollow+.052f*c.scale;
        const float finish=stock.scatter+.19f*heap+.13f*grey+.033f*dust-.14f*c.coal+
                           .096f*c.shell+.183f*c.hollow-.338f*c.cleavage-.061f*c.crystal+
                           .12f*c.scale-.034f*rub;
        return {unit(body),unit(relief),unit(finish)};
    }
};
} // namespace smut

class Smut {
    std::optional<smut::Dressing> dry;
public:
    Smut( const Spec& s, const Recipe& r ) {
        for ( const auto& row : smut::lots ) if ( row.slot==r.slot ) {
            if ( r.fabric!=row.support || !(std::abs(r.particle-row.size)<1.e-5f) ||
                 !s.seed || !(std::abs(s.toothMm-r.particle)<1.e-5f) ||
                 !(std::abs(s.inclusionMm-r.inclusion)<1.e-5f && std::abs(s.spacingMm-r.spacing)<1.e-5f) )
                throw std::invalid_argument("Changed deposited material");
            dry.emplace(bench::checked(s),r,row);
            break;
        }
    }
    Signal apply( float xMm, float yMm, Signal stock, float cloud, float rub ) const {
        return dry ? dry->apply(xMm,yMm,stock,cloud,rub) : stock;
    }
};
} // namespace orra::section::street
