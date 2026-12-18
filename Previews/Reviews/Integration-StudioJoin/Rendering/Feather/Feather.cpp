#include "Game/Environment/StreetTriangles.hpp"
#include "Game/Environment/WaterSkin.hpp"
#include <cstdio>
#include <cmath>
#include <cassert>
using namespace orra;
using namespace orra::street::screen;
int main() {
    for (auto w : { Window{{0,0}}, Window{{-1187,251},950,133} }) {
        Mesh m;
        Usage usage{};
        Vertex material{};
        material.p.w=41.f;
        material.uv.w=-3.f;
        material.c={.25f,.26f,.27f,0.f};
        material.n.w=.69f;
        dressing::Fan fan;
        Lift lift{m,{8500,-3500},w,usage,material,{},fan};
        unsigned wrong=0, matched=0;
        float peak=0;
        for(int i=-1; i<=101; ++i) {
            V2 xy=w.centre+V2{w.radius-float(i)*w.fade/100.f,0};
            const auto point=lift.fitted({xy.x,xy.y,1.f});
            assert(point.p.z==w.weight(xy));
            auto index=lift.add(point.p,{0,0,1},point.tag);
            const auto& v=m.vertices[index];
            assert(WaterSkin::mapped(v) && simd_all(v.c==material.c) && v.n.w==material.n.w && v.uv.w==-3.f);
#ifdef SURVEY_BLEND
            float factor=orra::survey::weight(v.uv.z);
#else
            float factor=float(WaterSkin::mapped(v));
#endif
            const float delta=std::abs(factor-w.weight(xy));
            peak=std::max(peak,delta);
            if(delta>5.e-7f)++wrong;
            else ++matched;
            auto flat=lift.add({xy.x,xy.y,0},{0,0,1});
            assert(!WaterSkin::mapped(m.vertices[flat]));
        }
        std::printf("radius %.0f cm fade %.0f cm, %u matched, %u wrong, peak %.8g\n",w.radius,w.fade,matched,wrong,peak);
        std::fflush(stdout);
#ifdef SURVEY_BLEND
        assert(wrong==0);
#else
        assert(wrong>90 && peak==1.f);
#endif
    }
#ifdef SURVEY_BLEND
    assert(!orra::survey::marked(-5.01f) && !orra::survey::marked(-3.99f) && !orra::survey::marked(NAN));
    return 0;
#else
    return 1;
#endif
}
