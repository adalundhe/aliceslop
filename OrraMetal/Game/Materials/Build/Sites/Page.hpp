#pragma once
#include "Sites.hpp"
#include "Coverage.h"

namespace orra::biotic {
// After the package owner validates both inventory leaves, copy these
// fields from the delivered shard's .stamp. Registration.stk is cook-only.
struct Delivered {
    Uuid material{};
    Digest scene{},registration{};
    std::array<float,3> cm{};
    uint32_t side{};
    stockroom::Section section{};
    bool cutout{};
};

// Retain alongside a live engine texture lease. No CPU texture reads
// are required to resolve a fragment or to select its texture addresses.
struct Ticket {
    Uuid chart{};
    std::array<Uuid,2> planes{};
    Digest scene{},registration{};
    stockroom::Chart descriptor{};
    uint32_t side{};
    bool cutout{};
    template<class Labels>
    static std::optional<Ticket> admit(const Catalogue& cat,const Delivered& d,const Labels& ids) {
        const auto* rule=cat.find(d.material);
        if(!rule || d.material!=ids.owner || rule->scene!=d.scene ||
           rule->registration!=d.registration || bool(rule->cutout)!=d.cutout ||
           d.section!=stockroom::Section::SurfaceHeight ||
           (d.side!=2048 && d.side!=4096 && d.side!=8192) ||
           !ids.bundle || ids.seal || ids.bundle==ids.owner || ids.bundle==ids.images[0] ||
           ids.bundle==ids.images[1] || !ids.images[0] || !ids.images[1] || ids.images[0]==ids.images[1] ||
           ids.images[0]==d.material || ids.images[1]==d.material)return {};
        const auto& s=cat.stock().at(d.material);
        if(!(std::abs(s.chart.widthCm-d.cm[0])<=1.e-4f &&
             std::abs(s.chart.heightCm-d.cm[1])<=1.e-4f &&
             std::abs(s.chart.spanCm-d.cm[2])<=1.e-4f))return {};
        return Ticket{s.id,ids.images,s.scene,s.registration,s.chart,d.side,d.cutout};
    }
    bool accepts(const Binding& b) const {
        return b.at && chart==b.id.view && b.scene==scene && b.registration==registration &&
               b.cutout==cutout && b.uv.x>=0.f && b.uv.x<1.f && b.uv.y>=0.f && b.uv.y<1.f;
    }
};

// The optional CPU view borrows the two base planes from a checked ORCK
// while its mapping is pinned. It never requests an asset or a readback.
struct Texel { Sample face{}; std::array<uint8_t,3> srgb{}; };
struct Page {
    Ticket ticket;
    std::array<Bytes,2> bytes{};
    template<class Bundle,class Labels>
    static std::optional<Page> from(const Catalogue& cat,const Delivered& d,
                                    const Bundle& image,const Labels& ids) {
        const auto pass=Ticket::admit(cat,d,ids);
        if(!pass || image.textures().size()!=2 || image.material()!=d.material || image.bundle()!=ids.bundle)return {};
        const auto size=d.side;
        Page out{*pass,{}};
        for(unsigned i=0;i<2;++i) {
            const auto& t=image.textures()[i];
            if(t.assetUuid!=ids.images[i] || t.width!=size || t.height!=size)return {};
            const auto& mips=image.mipsOf(i);
            if(mips.size()!=size_t(std::bit_width(size)) || mips.front().width!=size || mips.front().height!=size ||
               mips.front().rowPitchBytes!=4u*size)return {};
            const auto raw=image.mipPixels(mips.front());
            if(raw.size()!=4ull*size*size)return {};
            out.bytes[i]=raw;
        }
        return out;
    }
    // Empty and invalid are distinct. Never use the colour of a void.
    std::optional<Texel> nearest(const Binding& b) const {
        const auto side=ticket.side;
        if (!ticket.accepts(b) || side==0 || bytes[0].size()!=size_t(side)*side*4 ||
            bytes[0].size()!=bytes[1].size())return {};
        const size_t offset=4*(size_t(b.uv.y*side)*side+size_t(b.uv.x*side));
        const auto* c=bytes[0].data()+offset;
        const auto* s=bytes[1].data()+offset;
        auto a=decode(ticket.descriptor,b.cutout,float(c[3])/255.f,
                      float(s[0]+256u*s[1])/65535.f,float(s[2]+256u*s[3])/65535.f);
        if(!a.valid)return {};
        return Texel{a,a.present()?std::array<uint8_t,3>{c[0],c[1],c[2]}:std::array<uint8_t,3>{}};
    }
};
} // namespace orra::biotic
