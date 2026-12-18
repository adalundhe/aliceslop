#pragma once
// A dimensionless, linearly sampled Maya colour curve evaluated at the same
// section as the printed material. Layer thickness and optical travel have
// different units and neither contributes to the other.
#ifdef __METAL_VERSION__
#define ORRA_CURVE_READ device
#else
#define ORRA_CURVE_READ
#endif

namespace orra::material {
struct alignas(16) ScatterRGB {
    float red, green, blue, reserved;
    float channel(unsigned c) const {return c==0 ? red : c==1 ? green : blue;}
};
struct SectionTransfer {
    unsigned intervals;
    float sectionCm;
    float referenceCm;
    float weight;
    float ior;
};
static_assert(sizeof(ScatterRGB)==16 && sizeof(SectionTransfer)==20);

inline ScatterRGB sampleSection(const ORRA_CURVE_READ ScatterRGB* knots, unsigned intervals,
                                float section01) {
    if(!intervals || !(section01 >= 0.f && section01 <= 1.f)) return {-1.f,-1.f,-1.f,0.f};
    const float t = section01*float(intervals);
    const auto i = unsigned(t)<intervals ? unsigned(t) : intervals-1;
    const float f = t-float(i);
    const auto a=knots[i], b=knots[i+1];
    return {a.red+f*(b.red-a.red),a.green+f*(b.green-a.green),a.blue+f*(b.blue-a.blue),0.f};
}
} // namespace orra::material
#undef ORRA_CURVE_READ
