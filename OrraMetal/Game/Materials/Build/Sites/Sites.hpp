#pragma once
#include "Vocabulary.hpp"
#include "Game/Environment/StockBook.hpp"
#include "Engine/Persistence/Frontier/Sha256.hpp"
#include <simd/simd.h>

namespace orra::biotic {
using Hash = ::engine::persistence::frontier::Sha256;
using Digest = stockroom::Digest;
using Bytes = std::span<const uint8_t>;

struct Authored {
    Uuid view{}, component{}, layer{}, object{}, seat{};
    constexpr bool operator==(const Authored&) const = default;
};
struct Rule {
    Authored id;
    Uuid host, relative, plannedContact;
    Digest scene, registration, hostScene, hostRegistration;
    std::array<float,4> position; // marks within the authored chart, never an address in the city
    uint64_t required;
    int8_t side;
    Kind kind;
    uint8_t cutout;
    Driver driver;
    Anchor anchor;
    Exposure exposure;
    uint8_t families, fabricGroup;
    bool anatomical() const { return kind>=Kind::unverifiedplane; }
    bool changesOriginal() const { return kind==Kind::originalstock; }
    bool needsFabric() const { return fabricGroup!=0; }
};
struct Header {
    std::array<char,4> magic;
    uint32_t version, stride, count;
    Digest stock, collection, payload;
};
static_assert(sizeof(Header)==112 && sizeof(Rule)==288 && std::is_trivially_copyable_v<Rule>);
static_assert(offsetof(Rule,scene)==128 && offsetof(Rule,required)==272 && offsetof(Rule,side)==280);

// Placement is a real instance of an approved view and signed chart frame.
// U and V are never flipped to select an opposing face.
struct Address {
    uint64_t owner{},patch{},generation{},installedLayer{};
    constexpr bool operator==(const Address&) const = default;
    constexpr explicit operator bool() const {return owner && patch && installedLayer;}
};
struct Mount {
    Address at;
    Authored authored;
    Uuid substrate{};       // exact placed stock when one exists
    simd_float3 u{},v{};    // unit axes at the rest-space hit
    int side{};             // normal of incident geometry relative to U cross V
};
struct Hit {
    Address at;
    Uuid visibleView{};     // owner commits ONE side or alternate per patch
    Uuid material{};        // substrate or actual specimen material
    simd_float3 normal{};
    simd_float2 localCm{};  // developed intrinsic position from this chart's lower left
    bool surfaceExposed{};
};
struct Context {
    Address at;
    uint64_t signs{};
    Family family{};
    Anchor anchor{};
    Exposure exposure{};
    Driver driver{};
    bool attached{};             // actual support or anchored growth, not ambient humidity
    bool areaPresent{};          // current locally occupied support, not whole chart mean alpha
    bool tissueFitted{};         // independent mapping to a real component; does not commission a backing
    bool originalChanged{};      // physical evidence of change at this substrate
    bool upperRemoved{};         // explicit exposure at a nail bed
    Uuid pairedLayer{};           // fitted adjacent layer identity, not an assumed backing
};
enum class Refusal : unsigned {
    none, unknown, stale, component, frame, hidden, outside, material,
    evidence, growth, competing, anatomical, partner, unregistered, empty
};
struct Binding {
    Address at;
    Authored id{};
    Uuid substrate{};
    Digest scene{}, registration{};
    simd_float2 uv{};
    Kind kind{};
    bool cutout{};
};
struct Decision {
    Refusal reason;
    Binding binding{};
    explicit operator bool() const {return reason==Refusal::none;}
};
inline bool unit(simd_float3 p) {
    return std::isfinite(simd_dot(p,p)) && std::abs(simd_dot(p,p)-1.f)<1.e-4f;
}
inline bool frame(const Mount& m, const Hit& hit) {
    return unit(m.u)&&unit(m.v)&&unit(hit.normal)&&
        std::abs(simd_dot(m.u,m.v))<1.e-4f &&
        (m.side==1 || m.side==-1) &&
        std::abs(simd_dot(simd_cross(m.u,m.v),hit.normal)-float(m.side))<1.e-4f;
}

// An installed host can be looked up by an actual MaterialLibrary +
// fabrication::Layer or an independent stockroom::Record. The former must
// be used for registered Fabric. Never treat a selected chart as a host.
class Host {
    friend class Catalogue;
    friend struct Placement;
    Host() = default;
    Address at{};
    Uuid id{};
    Digest scene{},registration{};
    uint32_t fabricGroup{};
    Family family{};
    bool fabricMatched{},attachedParent{};
public:
    Host(const Host&) = default;
    Host& operator=(const Host&) = default;
};
struct Observation;
class Catalogue {
    stockroom::Book book_;
    std::vector<Rule> rules_;
    void check(const Rule& r) const {
        const auto& stock=book_.at(r.id.view);
        const bool category=r.kind==Kind::hostcategory;
        const bool supported=r.kind==Kind::registeredhost || r.kind==Kind::selectside || r.changesOriginal();
        const bool paired=r.kind==Kind::selectside || r.kind==Kind::selectstate || r.kind==Kind::plate || r.kind==Kind::bed;
        if (r.kind==Kind::unknown || r.kind>Kind::bed || r.cutout>1 ||
            stock.chart.section!=stockroom::Section::SurfaceHeight ||
            stock.scene!=r.scene || stock.registration!=r.registration ||
            !r.required || (r.required&~allSigns) || supported!=bool(r.host) || paired!=bool(r.relative) ||
            r.anatomical()!=has(r.required,Sign::commissioned) ||
            (r.kind==Kind::unverifiedplane)!=bool(r.plannedContact) ||
            r.id.layer==r.id.view || !r.id.view ||
            (category ? (r.side || r.id.seat || r.id.layer || r.id.object || r.id.component ||
                !r.families || (r.families&~0x3fu) || r.driver==Driver::unknown || r.driver>Driver::attachedMarine ||
                r.exposure==Exposure::unknown || r.exposure>Exposure::tide || r.anchor==Anchor::unknown ||
                r.anchor>Anchor::frond || !r.cutout) :
                ((r.families && (!supported || r.needsFabric() ||
                  (r.families!=familyFlag(Family::earth) && r.families!=familyFlag(Family::wood)))) ||
                 r.driver!=Driver::unknown || r.anchor!=Anchor::unknown || r.exposure!=Exposure::unknown ||
                 !r.id.seat || !r.id.layer || !r.id.object || !r.id.component ||
                 (r.side!=1 && r.side!=-1)))) throw std::invalid_argument("Unbound biotic view");
        if (supported) {
            const auto& host=book_.at(r.host);
            if (host.scene!=r.hostScene || host.registration!=r.hostRegistration ||
                host.chart.section!=stockroom::Section::SurfaceHeight || r.host==r.id.view)
                throw std::invalid_argument("Unregistered supporting stock");
        } else if (r.hostScene!=Digest{} || r.hostRegistration!=Digest{} || r.fabricGroup)
            throw std::invalid_argument("Unissued substrate");
        for (auto v : r.position) if (!std::isfinite(v)) throw std::invalid_argument("Nonfinite marker");
        if (paired) {
            const Rule* other=find(r.relative);
            if (!other || other==&r || other->relative!=r.id.view || r.host!=other->host ||
                other->id.object!=r.id.object || other->id.component!=r.id.component ||
                other->id.seat!=r.id.seat || other->id.layer==r.id.layer ||
                other->side!=(r.kind==Kind::selectside?-r.side:r.side) ||
                other->kind!=(r.kind==Kind::plate?Kind::bed:r.kind==Kind::bed?Kind::plate:r.kind))
                throw std::invalid_argument("Detached face");
        }
    }
public:
    // Bytes are obtained from the verified package. Reject cross-package table substitution.
    Catalogue(Bytes bytes,Bytes stk,Bytes collection) : book_(stk) {
        Header h{};
        if(bytes.size()<sizeof(h))throw std::invalid_argument("Missing site table");
        std::memcpy(&h,bytes.data(),sizeof(h));
        const auto body=bytes.subspan(sizeof(h));
        if (h.magic!=std::array<char,4>{'B','I','O','1'} || h.version!=1 || h.stride!=sizeof(Rule) ||
            !h.count || h.count>book_.all().size() || body.size()!=sizeof(Rule)*h.count ||
            h.stock!=Hash::hash(stk) || h.collection!=Hash::hash(collection) || h.payload!=Hash::hash(body))
            throw std::invalid_argument("Stale site table");
        rules_.resize(h.count);
        std::memcpy(rules_.data(),body.data(),body.size());
        Uuid last{};
        for (const auto& r:rules_) {
            if (!(last<r.id.view))throw std::invalid_argument("Unsound ordering");
            last=r.id.view;
        }
        for (const auto& r:rules_)check(r);
    }
    const stockroom::Book& stock() const {return book_;}
    std::span<const Rule> all() const {return rules_;}
    const Rule* find(Uuid id) const {
        auto i=std::lower_bound(rules_.begin(),rules_.end(),id,[](const Rule& r,Uuid u){return r.id.view<u;});
        return i!=rules_.end() && i->id.view==id?&*i:nullptr;
    }
    bool independent(Uuid id,Family f) const {
        for(const Rule& r:rules_)if(r.host==id && (r.families&familyFlag(f)))return true;
        return false;
    }
    Decision resolve(const Mount&,const Hit&,Context,const Observation&,const Host* host=nullptr) const;
private:
    Decision address(const Mount& m,const Hit& hit,const Context& ctx,const Host* host) const {
        const auto* rule=find(m.authored.view);
        if(!rule)return {Refusal::unknown};
        const Rule& r=*rule;
        if(!m.at || m.at!=hit.at || m.at!=ctx.at || (host && m.at!=host->at))return {Refusal::stale};
        if(m.authored!=r.id || hit.visibleView!=r.id.view)return {Refusal::component};
        if(!frame(m,hit) || m.side!=(r.side?r.side:1))return {Refusal::frame};
        if(!hit.surfaceExposed || !ctx.areaPresent)return {Refusal::hidden};
        const auto& s=book_.at(r.id.view);
        const simd_float2 xy=hit.localCm;
        if(!(xy.x>=0.f && xy.y>=0.f && xy.x<s.chart.widthCm && xy.y<s.chart.heightCm))return {Refusal::outside};
        const auto f=ctx.signs;
        if((f&r.required)!=r.required || (f&~allSigns) || (has(f,Sign::damp)&&has(f,Sign::dry)) ||
           (has(f,Sign::sun)&&has(f,Sign::shade)))return {Refusal::evidence};
        if(r.anatomical()) {
            if(!ctx.tissueFitted || host || m.substrate || hit.material!=r.id.view)
                return {Refusal::anatomical};
            if(r.kind==Kind::plate || r.kind==Kind::bed) {
                const Rule* mate=find(r.relative);
                if (!mate || ctx.pairedLayer!=mate->id.layer || ctx.upperRemoved!=(r.kind==Kind::bed))
                    return {Refusal::partner};
            }
        } else {
            if(!host || !host->id || m.substrate!=host->id || hit.material!=host->id ||
               host->id==r.id.view || !ctx.attached)return {Refusal::material};
            const auto* registered=book_.find(host->id);
            if(!registered || registered->scene!=host->scene || registered->registration!=host->registration ||
               registered->chart.section!=stockroom::Section::SurfaceHeight)
                return {Refusal::unregistered};
            if (r.host && (r.host!=host->id || host->scene!=r.hostScene || host->registration!=r.hostRegistration ||
                           host->fabricGroup!=r.fabricGroup || host->fabricMatched!=r.needsFabric()))
                return {Refusal::material};
            if(r.changesOriginal() && !ctx.originalChanged)return {Refusal::evidence};
            if(r.kind==Kind::hostcategory && !host->fabricMatched) {
                if(ctx.family==Family::plant) {
                    if(!host->attachedParent || r.anchor!=Anchor::frond)return {Refusal::growth};
                } else if(!independent(host->id,ctx.family))return {Refusal::material};
            }
            if(r.kind==Kind::hostcategory && host->fabricMatched && has(r.required,Sign::bark))
                return {Refusal::material};
            if(r.kind==Kind::hostcategory &&
               (ctx.driver!=r.driver || ctx.anchor!=r.anchor || ctx.exposure!=r.exposure ||
                !(familyFlag(ctx.family)&r.families) || ctx.family!=host->family))
                return {Refusal::growth};
        }
        const simd_float2 uv{xy.x/s.chart.widthCm,xy.y/s.chart.heightCm};
        return {Refusal::none,Binding{m.at,r.id,m.substrate,s.scene,s.registration,uv,r.kind,bool(r.cutout)}};
    }
};
} // namespace orra::biotic
