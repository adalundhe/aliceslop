#pragma once
#include "Game/Materials/Delivery/ChartData.hpp"
namespace game::orra::foundry::plates {
// Each coarser texel is the box over original samples, with pigment
// averaged as linear light. Empty apertures contribute no material.
// 24-bit linear primaries * 8-bit coverage * 8192^2 fit in uint64_t.
struct Transfer {
    std::array<uint32_t,256> linear{};
    std::array<double,255> thresholds{};
    static double energy(double code) {
        const double c=code/255.;
        return 16777215.*(c<=.04045 ? c/12.92 : std::pow((c+.055)/1.055,2.4));
    }
    Transfer() {
        for(size_t i=0; i<linear.size(); ++i) linear[i]=uint32_t(std::round(energy(i)));
        for(size_t i=0; i<thresholds.size(); ++i) thresholds[i]=energy(i+.5);
    }
    uint8_t code(uint64_t sum, uint64_t den) const {
        return uint8_t(std::upper_bound(thresholds.begin(), thresholds.end(), double(sum)/double(den))
                       - thresholds.begin());
    }
};
struct Area {
    uint64_t red{},green{},blue{},section{},rough{},cover{};
    void add(const Area& rhs) {
        red+=rhs.red;green+=rhs.green;blue+=rhs.blue;
        section+=rhs.section;rough+=rhs.rough;cover+=rhs.cover;
    }
    void write(Buffers& out, size_t i, uint64_t count, const Transfer& lut) const {
        if (!cover) return;
        auto* a=out[0].data()+i*4;
        auto* b=out[1].data()+i*4;
        a[0]=lut.code(red,cover); a[1]=lut.code(green,cover); a[2]=lut.code(blue,cover);
        a[3]=uint8_t((cover+count/2)/count);
        const auto word=(section+cover/2)/cover;
        b[0]=uint8_t(word);b[1]=uint8_t(word>>8);
        b[2]=b[3]=uint8_t((rough+cover/2)/cover);
    }
};
inline Pyramid levels(Master original) {
    const unsigned side=original.info.width;
    need(side==original.info.height && std::has_single_bit(side), "Unexpected master dimensions");
    Pyramid result;
    result.push_back({std::move(original.colour),std::move(original.detail)});
    std::vector<std::vector<Area>> pending;
    for(unsigned span=side/2;span;span/=2){
        result.push_back({Plane(size_t(span)*span*4),Plane(size_t(span)*span*4)});
        pending.emplace_back(span);
    }
    const Transfer lut{};
    for(unsigned y=0; y<side; ++y) for(unsigned x=0; x<side; ++x) {
        size_t i=(size_t(y)*side+x)*4;
        const auto* c=result[0][0].data()+i;
        const auto* s=result[0][1].data()+i;
        const uint64_t weight=c[3];
        Area sum{lut.linear[c[0]]*weight,lut.linear[c[1]]*weight,lut.linear[c[2]]*weight,
                 uint64_t(s[0]+256u*s[1])*weight,s[2]*weight,weight};
        unsigned a=x,b=y;
        uint64_t count=1;
        for(size_t level=0;level<pending.size();++level) {
            auto& row=pending[level];
            auto& q=row[a>>1];
            q.add(sum);
            if(!(a&b&1u)) break;
            sum=q;q={};
            a>>=1;b>>=1;count*=4;
            sum.write(result[level+1],size_t(b)*row.size()+a,count,lut);
        }
    }
    return result;
}
inline Plane cook(const ck::NativeGpuAssetCookerConfig& rules, const Record& row,
                  std::span<const uint8_t> encoded, unsigned side) {
    Master master(row,encoded);
    need(master.info.width==side && master.info.height==side,"Wrong production gauge");
    return shared::issue(labels(row.id),side,levels(std::move(master)),rules,{});
}
} // namespace game::orra::foundry::plates
