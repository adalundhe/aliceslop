#pragma once
// Shared native producer / installation check. No per-fragment accumulation.
// Byte k holds the one linear alpha copied beside sRGB, at +U / +V texel k.
#include <array>
#include <cstdint>
#include <cstddef>
#include <zlib.h>

namespace orra::stockroom::delivery {

enum class AreaMode : uint8_t {
    Unverified, OpaqueBacked, GradedOpacity, Cutout, ProjectedYarn, OpticalThickness
};

struct MaskMeasure {
    uint32_t n{},zero{},partial{},full{},aboveHalf{},checksum{};
    uint64_t sum{};
    bool operator==(const MaskMeasure&)const=default;
    double mean()const{return n ? double(sum)/(255.*n) : 0.;}
    // Measured opacity does not certify any supporting mass or passage.
    bool consistent(AreaMode mode,uint32_t side)const{
        if(side<2048 || side>8192 || n!=side*side || uint64_t(zero)+partial+full!=n ||
           aboveHalf<full || aboveHalf>n-zero)return false;
        const uint64_t base=uint64_t(full)*255, lo=n-zero-aboveHalf, hi=aboveHalf-full;
        if(sum<base+lo+128*hi || sum>base+127*lo+254*hi)return false;
        switch(mode){
            case AreaMode::OpaqueBacked:return full==n;
            case AreaMode::GradedOpacity:return partial!=0;
            case AreaMode::Cutout:return zero!=0 && full!=0;
            case AreaMode::ProjectedYarn:return zero!=0 && aboveHalf!=0 && aboveHalf<n;
            default:return true;
        }
    }
};

struct Coverage {
    AreaMode mode{AreaMode::Unverified};
    MaskMeasure measured;
    bool signedDrawing{};
    bool sampled()const{
        return mode==AreaMode::GradedOpacity || mode==AreaMode::Cutout || mode==AreaMode::ProjectedYarn;
    }
    bool geometric()const{return mode==AreaMode::Cutout || mode==AreaMode::ProjectedYarn;}
    bool certified()const{return mode!=AreaMode::Unverified && mode!=AreaMode::OpticalThickness;}
    bool supports(bool yarn)const{
        // Whole-chart contacts on an opaque backing make no claim about
        // which strand carries the charge. That requires a separate seat.
        return geometric() || mode==AreaMode::OpaqueBacked ||
               (!yarn && mode==AreaMode::Unverified && measured.n && measured.full==measured.n);
    }
};

// The caller establishes the span length. The row stride differs in PNT2
// and ORCK. Checksum input is exactly width bytes per row in native order.
inline MaskMeasure measureMask(const uint8_t* bytes,uint32_t side,size_t stride,size_t pitch) {
    MaskMeasure r{};
    if(!bytes || side<2048 || side>8192 || (stride!=1 && stride!=4) || pitch<size_t(side)*stride)
        return r;
    std::array<uint8_t,8192> row;
    r.n=side*side;
    for(uint32_t y=0;y<side;++y){
        const auto* p=bytes+size_t(y)*pitch;
        for(uint32_t x=0;x<side;++x){
            const auto a=p[size_t(x)*stride];
            row[x]=a;
            r.zero+=a==0;
            r.full+=a==255;
            r.aboveHalf+=a>127;
            r.sum+=a;
        }
        r.checksum=uint32_t(crc32(r.checksum,row.data(),side));
    }
    r.partial=r.n-r.full-r.zero;
    return r;
}

} // namespace orra::stockroom::delivery
