#pragma once
#include "Sites.hpp"
#include "Engine/Materials/MaterialTraits.hpp"
#include "Engine/Materials/WeatheringField.h"
#include "Game/Environment/BuildingSkin.hpp"
#include "Game/Physics/SurfaceHistory.hpp"

namespace orra::biotic {
namespace em = ::engine::materials;

// A host entitlement is minted from either the commissioned catalogue record
// or a placed Fabric layer checked against the actual material library.
struct Placement {
    static std::optional<Host> registered(Address at,const stockroom::Record& record,Family family) {
        if(!at || !record.id || resources::Fabric::find(record.id) ||
           record.chart.section!=stockroom::Section::SurfaceHeight)return {};
        Host h;
        h.at=at; h.id=record.id; h.scene=record.scene; h.registration=record.registration; h.family=family;
        return h;
    }
    // A frond can carry its own mature structure. A bank chart in the
    // catalogue alone is not a placement and cannot commission a second one.
    static std::optional<Host> frond(const Catalogue& cat,const Binding& parent,bool occupied) {
        const Rule* r=cat.find(parent.id.view);
        if(!occupied || !parent.at || !r || r->id!=parent.id || !parent.substrate ||
           r->driver!=Driver::attachedMarine || r->anchor!=Anchor::bank ||
           r->exposure!=Exposure::upperTide || r->scene!=parent.scene ||
           r->registration!=parent.registration || !parent.cutout || !cat.stock().find(parent.substrate))return {};
        auto h=registered(parent.at,cat.stock().at(r->id.view),Family::plant);
        if(h)h->attachedParent=true;
        return h;
    }
    static std::optional<Host> installed(Address at,const stockroom::Record& record,
           const fabrication::Layer& layer,const em::MaterialLibrary& library,Family family) {
        if(!at || at.installedLayer!=layer.id || layer.material!=record.id ||
           !(std::isfinite(layer.thicknessM)&&layer.thicknessM>0) ||
           !(std::abs(simd_dot(layer.orientation,layer.orientation)-1.f)<1.e-4f))return {};
        const auto* authored=resources::Fabric::find(layer.material);
        const auto id=library.findByUuid(layer.material);
        if(!authored || authored->data.substance!=layer.data.substance ||
           authored->data.stockId!=layer.data.stockId || authored->data.groupId!=layer.data.groupId ||
           id==em::InvalidMaterialId || library.findByFabricStockId(layer.data.stockId)!=id ||
           library.uuidOf(id)!=record.id)return {};
        const auto& a=library.archetype(id);
        if(a.fabricStockId!=layer.data.stockId || a.groupId!=layer.data.groupId)return {};
        // Authored groups in Game/Environment/Materials.md. An assembly can
        // expose a more specific layer through its own registered receiver.
        if(family!=Family::unknown &&
           !((family==Family::mineral && a.groupId==1) ||
             (family==Family::masonry && a.groupId==2) ||
             (family==Family::wood && a.groupId==3 && a.fabricStockId!=em::StockTarBlock) ||
             (family==Family::lime && (a.fabricStockId==em::StockLime || a.fabricStockId==em::StockPointing))))
            return {};
        Host h;
        h.at=at;h.id=layer.material;h.scene=record.scene;h.registration=record.registration;
        h.fabricGroup=a.groupId;h.fabricMatched=true;h.family=family;
        return h;
    }
    // The exposed face and the explicit removal of any overburden are the
    // placement owner's decision. Never fall through to a concealed body.
    static std::optional<Host> street(const Catalogue& cat,Address at,simd_float2 worldCm,
                  const em::MaterialLibrary& library,Family family) {
        if(!std::isfinite(worldCm.x) || !std::isfinite(worldCm.y))return {};
        const auto land=fabrication::paving(worldCm);
        const auto* record=cat.stock().find(land.body.material);
        if(!record || at.installedLayer!=land.body.id)return {};
        return installed(at,*record,land.body,library,family);
    }
};

struct Observation {
    Address at;
    simd_float3 absoluteCm{};
    const physics::SurfaceHistory* history{};    // optional paired pore history at this exact location
    const em::DepositSlab* surface{};            // post-competition WeatheringField result, if active
    bool committedGrowth{};                      // independent occupancy of this patch
    bool continuingSeep{};                       // distinct from a brief rain event
    bool intermittentHistory{};                 // observed cycling, not elapsed time
    bool aboveSplash{};                          // clear of active splash, unlike an intertidal placement
    bool tidalWitness{};                         // actual separated tidal placement
    bool dryWitness{};                           // known surface phase, distinct from empty pores
    bool dampWitness{};                          // known local wet exposure, never a site-wide climate code
    bool withdrawn{};                            // current matching patch explicitly removed
};
inline bool fraction(float x){return x>=0.f && x<=1.f;}

// This checks upstream evidence; it does not simulate wetness, weather, a
// growth rate or inventory. Geometry already represents the claimed patch.
// The growth slab is not paid a second time by the mask below.
inline Decision Catalogue::resolve(const Mount& m,const Hit& hit,Context ctx,
                                   const Observation& x,const Host* host) const {
    const auto* r=find(m.authored.view);
    if (!r)return {Refusal::unknown};
    if (x.at!=m.at || x.withdrawn || !std::isfinite(x.absoluteCm.x) ||
        !std::isfinite(x.absoluteCm.y) || !std::isfinite(x.absoluteCm.z))return {Refusal::stale};
    const auto* h=x.history;
    if(h && (h->layer!=m.at.installedLayer || h->material!=hit.material ||
       h->pointCm.x!=x.absoluteCm.x || h->pointCm.y!=x.absoluteCm.y || h->pointCm.z!=x.absoluteCm.z ||
       !(std::isfinite(h->cycles)&&h->cycles>=0)))return {Refusal::stale};
    if(h && h->pore) {
        const auto& p=*h->pore;
        if(!(p.waterKgM2>=0 && std::isfinite(p.capacityKgM2) && p.capacityKgM2>0 &&
             p.waterKgM2<=p.capacityKgM2 && std::isfinite(p.densityKgM3) && p.densityKgM3>0))
            return {Refusal::evidence};
    }
    if(h && h->stock) {
        const auto& s=*h->stock;
        if(!(s.areaFraction>0. && s.areaFraction<=1. && std::isfinite(s.initialKgM2) &&
             s.remainingKgM2>0. && s.remainingKgM2<=s.initialKgM2))return {Refusal::hidden};
    }
    const auto* d=x.surface;
    const bool moss=d && d->kind==em::kDepositMossLichen;
    if(d && (!(std::isfinite(d->thicknessMm)&&d->thicknessMm>=0) ||
        d->kind>em::kDepositSootChar || !fraction(d->coverage01) || !fraction(d->moisture01) ||
        (d->kind==em::kDepositNone && (d->thicknessMm>0 || d->coverage01>0))))return {Refusal::evidence};
    if(!r->anatomical() && d && d->kind!=em::kDepositNone && (!moss || r->driver!=Driver::mossLichen) &&
       d->coverage01>0 && d->thicknessMm>0)return {Refusal::competing};
    if(r->kind==Kind::hostcategory) {
        if(!x.committedGrowth)return {Refusal::growth};
        if(r->exposure==Exposure::damp && !(x.dampWitness || (moss && d->moisture01>0)))
            return {Refusal::evidence};
        if(r->driver==Driver::mossLichen && d && (!moss || d->coverage01<=0 || d->thicknessMm<=0))
            return {Refusal::growth};
        if((r->exposure==Exposure::intermittent && !x.intermittentHistory) ||
           (r->exposure==Exposure::seeping && !x.continuingSeep) ||
           (r->exposure==Exposure::aboveSplash && !x.aboveSplash) ||
           ((r->exposure==Exposure::tide || r->exposure==Exposure::upperTide) && !x.tidalWitness))
            return {Refusal::evidence};
    }
    // The owner supplies these observations, not admission flags. Reject conflicting reports.
    ctx.signs &= ~(bit(Sign::damp)|bit(Sign::dry));
    if(x.dampWitness || (moss && d->moisture01>0))ctx.signs|=bit(Sign::damp);
    if(x.dryWitness)ctx.signs|=bit(Sign::dry);
    return address(m,hit,ctx,host);
}

// Convenience for an ordinary planar attachment. Fitted curved faces must
// pass their intrinsic chart coordinates instead of projecting this way.
inline simd_float2 projection(const Mount& m,simd_float3 originCm,simd_float3 restCm) {
    const auto d=restCm-originCm;
    return simd_float2{simd_dot(m.u,d),simd_dot(m.v,d)};
}
} // namespace orra::biotic
