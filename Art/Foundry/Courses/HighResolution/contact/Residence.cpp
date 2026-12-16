// Join the immutable stock address to the real n8 pavement ledger. The
// control uses a small offered slab at each absolute district station.
// Nothing in these checks can select a different wet surface at draw time.
#include "City.hpp"
#include "Physics/StreetFilm.hpp"
#include "Contact.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <vector>

namespace {
using namespace orra;
using namespace orra::physics;
namespace sf=street_film;
void check(bool ok,const char* why) { if(!ok) throw std::runtime_error(why); }

struct Slab {
    using Matter=City::Matter;
    using Source=City::Source;
    City::Parcel parcel{};
    City::Boundary piece{};
    explicit Slab(V3 centre) {
        piece.centre=centre-V3{0,0,10};
        piece.half={175,175,10};
        piece.matter=Matter::Stone;
        piece.streetReceiver=true;
    }
    std::span<const City::Parcel> parcels() const { return {&parcel,1}; }
    std::span<const City::Outlet> outlets(const City::Parcel&) const { return {}; }
    template<class F> void forEachBoundary(StaticTile tile,const F& fn) const {
        if(simd_all(simd_abs(tile.lowCm()+50.f-piece.centre.xy)<300.f))
            fn(parcel,0u,piece);
    }
};
struct Cover {
    V3 origin;
    float limit;
    bool blocked(V3 local) const { return local.x+origin.x>=limit; }
};
struct Sequential {
    template<class F> void operator()(size_t n,F fn) const {
        for(size_t i=0;i<n;++i)fn(i);
    }
};
struct Totals {
    unsigned read=0,missing=0,positive=0,empty=0,retained=0,inactive=0;
};
struct Observation {
    facet::Contact placed;
    std::optional<double> dry;
    std::optional<double> after;
    bool roof;
};
using Counts=std::array<Totals,32>;

void exercise(V3 origin,V3 sector,Counts& results) {
    auto centre=origin+sector;
    Slab city(centre);
    Cover cover{origin,centre.x};
    StreetFilm film(&resources::StreetFlow::Setts,liquids::Placement{resources::LiquidFill::Temperate});
    film.setPavedDomain(city,cover,origin,0.f,Sequential{},8);
    std::vector<Observation> list;
    unsigned missing=0,observed=0;
    for(int j=0;j<39;++j)
        for(int i=0;i<39;++i) {
            auto xy=centre.xy+V2{float(i-19)*6.25f+1.4375f,float(j-19)*6.25f+2.125f};
            auto stone=facet::contact(xy,false);
            auto loose=facet::contact(xy,true);
            check((stone.layer.id^(uint64_t(1)<<62))==loose.layer.id,"Layer lineage");
            check(stone.layer.material!=loose.layer.material,"Swapped UUID");
            for (const auto& q:{stone,loose}) {
                const auto& f=q.frame;
                auto truth=facet::poreAt(film,q);
                check(!truth || *truth==0.,"New solid precharged");
                auto& t=results.at(f.stock);
                ++t.read;
                if(!truth) {++t.missing; ++missing;}
                else ++observed;
                const V3 p{xy.x,xy.y,q.bedCm};
                auto wrong=q;
                wrong.layer.material={};
                check(!facet::poreAt(film,wrong),"Missing material accepted");
                check(!film.surfaceHistory(p,q.layer.id,stone.layer.material==q.layer.material?
                                            loose.layer.material:stone.layer.material),"Other layer entered");
                check(!film.surfaceHistory(p,stone.layer.id^(uint64_t(1)<<61),stone.layer.material),
                      "Lost joint key");
                list.push_back({q,truth,{},xy.x>=centre.x+75});
            }
        }
    check(observed>0,"Absent survey");
    weather::Exposure e{};
    e.airC=18;
    e.rain=1;
    e.relativeHumidity=.96f;
    e.windMps={0,0,0};
    field::Column column;
    column.condition({e.windMps,{0,0,-9.80665f},e.rain,0,0,e.airC,e.relativeHumidity,.5f});
    // Explicit laboratory flux. No injected saturation or sky history.
    film.setWeather(e,{0,0,-9.80665f},291.15,surface_flux::Rain{50.8},&column);
    for(int i=0;i<5*StreetFilm::intervals;++i) film.step();
    auto stamp=film.digest();
    auto inventory=film.balance();
    check(inventory.incidentM3>0 && std::abs(inventory.errorM3())<2.e-11,"Atmospheric balance");
    std::vector<V4> packet(film.words());
    check(film.pack(packet)==packet.size(),"Short active packet");
    unsigned wet=0,sheltered=0;
    for(auto& a:list) {
        const auto& q=a.placed;
        auto& t=results.at(q.frame.stock);
        auto rec=film.surfaceHistory(V3{q.worldCm.x,q.worldCm.y,q.bedCm},q.layer.id,q.layer.material);
        a.after=facet::joinedPore(q,rec);
        check(a.after.has_value()==a.dry.has_value(),"Contact gained or lost by rain");
        if (a.after) {
            ++t.retained;
            check(rec && rec->pore && *a.after==rec->pore->fraction() &&
                  *a.after>=0. && *a.after<=1.,"Wrong charge basis");
            if (*a.after>0.) { ++t.positive; ++wet; }
            else ++t.empty;
            if(a.roof) {
                ++sheltered;
                check(*a.after==0.,"Sheltered charge");
            }
        } else ++t.inactive;
        auto p=V3{q.worldCm.x,q.worldCm.y,0}-origin;
        const auto raw=sf::sampleAt(packet.data(),p,q.bedCm);
        const auto sample=film.sample(p);
        check(raw.valid && sample.valid && raw.floorCm==q.bedCm && sample.floorCm==q.bedCm &&
              raw.levelCm==sample.levelCm && sample.depthCm==raw.depthCm &&
              raw.grainMm==sample.grainMm && raw.retainedMm==sample.retainedMm,
              "Receiver and triangle grade diverged");
    }
    check(stamp==film.digest(),"Reading pavement spent water");
    check(wet>0 && sheltered>0,"Missing exposed or protected witness");
    cover.origin+=V3{200,-100,0};
    film.setPavedDomain(city,cover,cover.origin,0.f,Sequential{},8);
    for(const auto& a:list)
        check(facet::poreAt(film,a.placed)==a.after,"Rebase changed paid history");
    std::printf("station %g,%g samples %zu missing %u initially eligible %u charged %u sheltered %u rain %.9g L pore %.9g L\n",
                centre.x,centre.y,list.size(),missing,observed,wet,sheltered,
                1000.*inventory.incidentM3,1000.*inventory.poreM3);
}
// Search the immutable placement before consulting any hydraulic result.
// Require the chosen stock on both sides of the existing shelter line.
// Test exactly one such slab per signed extension, with no fallback for
// missing receipts, missing lower weather flux or an unsuccessful check.
void extend(int sign,unsigned slot,Counts& results) {
    const auto id=resources::Fabric::all.at(slot).uuid;
    V3 origin{},sector{};
    unsigned best=0;
    for(int parcel=2;parcel<=7;++parcel) {
        const V3 base{5000.f*sign,5000.f*(slot==fabrication::Flint ? parcel : -parcel),0};
        for(int site=0;site<9;++site) {
            const V3 local{825.f+350.f*site,175.f,0};
            unsigned left=0,right=0;
            for(int y=-18;y<=18;y+=3) {
                for(int x:{-18,-15,-12,12,15,18}) {
                    const V2 q=(base+local).xy+V2{x*6.25f+1.4375f,y*6.25f+2.125f};
                    const auto body=fabrication::paving(q).body;
                    if(body.data.stockId!=slot || body.material!=id) continue;
                    if(x<0) ++left;
                    else ++right;
                }
            }
            const auto both=std::min(left,right);
            if(both>best) {best=both;origin=base;sector=local;}
        }
    }
    check(best>0,"No matching signed open and sheltered placement");
    const auto before=results.at(slot);
    exercise(origin,sector,results);
    const auto& after=results.at(slot);
    check(after.retained>before.retained && after.empty>before.empty,"Signed stock absent from ledger");
    std::printf("extended stock %u sign %d centre %.3f %.3f candidate pairs %u retained %u positive %u dry %u\n",
                slot,sign,origin.x+sector.x,origin.y+sector.y,best,after.retained-before.retained,
                after.positive-before.positive,after.empty-before.empty);
}
void run() {
    Counts totals{};
    for(V3 origin:{V3{0,0,0},V3{10000,0,0},V3{-10000,-10000,0},V3{0,5000,0},V3{0,-10000,0}}) {
        exercise(origin,V3{825,175,0},totals);
        if(origin.x>=0 && origin.y==0) exercise(origin,V3{725,425,0},totals);
    }
    std::printf("Original seven stations TarBlock retained %u\n",totals.at(fabrication::TarBlock).retained);
    extend(-1,fabrication::TarBlock,totals);
    extend(1,fabrication::TarBlock,totals);
    extend(-1,fabrication::Flint,totals);
    unsigned read=0,missing=0;
    for(unsigned i=0;i<totals.size();++i){
        const auto& t=totals[i];
        if(t.read) std::printf("stock %u addressed %u unavailable %u pore %u wet %u zero %u\n",
                               i,t.read,t.missing,t.retained,t.positive,t.empty);
        check(t.read==t.missing+t.retained && t.retained==t.positive+t.empty &&
              t.inactive==t.missing,"Invalid count");
        read+=t.read;missing+=t.missing;
    }
    for(unsigned slot:{fabrication::Pointing,fabrication::Sand,fabrication::Asphalt,
                       fabrication::TarBlock,fabrication::Macadam})
        check(totals.at(slot).retained>0,"Missing registered joint or bound stock");
    std::printf("%u points unavailable of %u. No filling by a neighbour.\n",missing,read);
}
}
int main(){
    if(!std::getenv("ORRA_JOB_FD"))return 1;
    try { run(); }
    catch(const std::exception& e){std::fprintf(stderr,"Pore support failed %s\n",e.what());return 2;}
}
