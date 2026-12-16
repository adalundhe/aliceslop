#pragma once
#include "Environment/BuildingSkin.hpp"
#include "Environment/Paviors.hpp"
#include "Facet.h"
#include "Physics/SurfaceHistory.hpp"
#include <cmath>
#include <stdexcept>

namespace orra::facet {
struct Contact {
    Frame frame;
    fabrication::Layer layer;
    V2 worldCm, offsetCm, spanCm;
    float bedCm,distCm,fracture,joint,polish;
};

inline bool aligned( Frame f, const fabrication::Layer& q, bool loose ) {
    const uint64_t id=uint64_t(f.owner.first)|(uint64_t(f.owner.second)<<32);
    if ( !id || id!=q.id || q.material==Uuid{} || q.variation!=f.variation ||
        f.stock>=resources::Fabric::all.size() || q.data.stockId!=f.stock ||
        bool(f.owner.second&0x40000000u)!=loose || q.thicknessM<=0.f ||
        !(q.ageSeconds>=0.f) || !(q.damageFraction>=0.f && q.damageFraction<=1.f) ||
        !std::isfinite(q.data.grainDiameterM) || q.data.grainDiameterM<=0.f ||
        q.material!=resources::Fabric::all[f.stock].uuid )
        return false;
    if (!f.compact && (q.orientation.x!=float(!f.swap) || q.orientation.y!=float(f.swap)))
        return false;
    return true;
}

inline Contact contact( V2 worldCm, bool loose ) {
    const auto stone=street::course::at(worldCm);
    const auto lot=fabrication::lot(worldCm,stone);
    const auto pair=fabrication::paving(worldCm);
    const auto f=map(worldCm,stone,lot,loose);
    const auto& layer=loose ? pair.deposit : pair.body;
    if(!aligned(f,layer,loose)) throw std::runtime_error("Mismatched material layer");
    return {f,layer,worldCm,stone.offsetCm,stone.spanCm,street::paviors::bed(worldCm),
            stone.distCm,stone.fracture,stone.joint,loose ? 0.f:lot.polishing};
}

// A placed dust layer describes its first available inventory only. Nothing
// in a chart proves how much of it remains or is moving. Ask physics for the
// exact patch and preserve the distinction between no observation and zero.
inline std::optional<double> joinedPore( const Contact& q,
        const std::optional<physics::SurfaceHistory>& history ) {
    const bool loose=(q.frame.owner.second&0x40000000u)!=0u;
    if(!history || !history->pore || !aligned(q.frame,q.layer,loose) ||
       history->layer!=q.layer.id || history->material!=q.layer.material ||
       history->pointCm.x!=q.worldCm.x || history->pointCm.y!=q.worldCm.y ||
       history->pointCm.z!=q.bedCm || !(q.layer.data.connectedFraction>0.f)) return {};
    const auto& p=*history->pore;
    if(!(p.capacityKgM2>0. && p.waterKgM2>=0.) ||
       !std::isfinite(p.waterKgM2) || !std::isfinite(p.capacityKgM2)) return {};
    return p.fraction();
}
template<class World>
inline std::optional<double> poreAt(const World& world, const Contact& q) {
    const V3 point={q.worldCm.x,q.worldCm.y,q.bedCm};
    return joinedPore(q,world.surfaceHistory(point,q.layer.id,q.layer.material));
}
} // namespace orra::facet
