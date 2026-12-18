// Finite planes. A lateral slide changes the scale of the boom. The measured
// clearance applies to the final ray in centimetres, even during recovery.
#include "Engine/Camera/TracksAndFollow/SmartFollowAndFraming.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace engine::camera;
using namespace engine::camera::tracks;
namespace {
struct Panel {
    float nearCm,lowCm,highCm;
    static bool cast(const void *context,simd_float3 p,simd_float3 d,float max,float& distance) noexcept{
        const auto& face=*static_cast<const Panel*>(context);
        if(!(d.x>0.f))return false;
        const float t=(face.nearCm-p.x)/d.x;
        const float y=p.y+t*d.y;
        if(!(t>=0.f&&t<=max&&y>=face.lowCm&&y<=face.highCm))return false;
        distance=t;
        return true;
    }
};
}
int main() {
    constexpr auto origin=simd_float3{0.f,0.f,0.f},right=simd_float3{0.f,1.f,0.f},up=simd_float3{0.f,0.f,1.f};
    unsigned trials=0,cuts=0,slid=0,thin=0,clear=0;
    float breach=0.f,axisError=0.f;
    using Config=SmartFollowAndFramingConfig::MultiWhiskerOcclusionConfig;
    for(float probe:{6.f,15.f,24.f})for(float span:{125.f,310.f,620.f})for(float side:{-1.f,1.f})
    for(float dt:{1.f/30.f,1.f/60.f,1.f/120.f}) {
        Config cfg{};
        cfg.probeRadiusCm=probe;
        MultiWhiskerOcclusionSolver arm(cfg);
        for(float extent:{6.f,12.f,18.f,32.f,54.f}) {
            arm.reset(span);
            for(int i=0;i<104;++i){
                const float end=i<30?extent:(i<64?extent*.75f:extent*1.5f);
                Panel panel{i<34?span*.72f:(i<65?span*.56f:span*.81f),side>0.f?-1000.f:-end,side>0.f?end:1000.f};
                const CameraCollisionQuery query{Panel::cast,&panel};
                const auto result=arm.solve(origin,simd_make_float3(span,0,0),right,up,15.f,dt,query);
                if(!std::isfinite(result.effectiveArmLengthCm))return 2;
                ++trials;
                if(result.thinObstacleRejected)continue;
                float impact=0.f;
                const auto direction=simd_normalize(result.resolvedEyeCm);
                if(!query.raycast(origin,direction,span*2,impact)||impact<15.f+probe)continue;
                ++cuts;
                if(std::abs(result.resolvedEyeCm.y)>.2f)++slid;
                breach=std::max(breach,result.effectiveArmLengthCm+probe-impact);
            }
        }
        for(float length:{.012f,2.f,4.999f,8.f,span}) {
            arm.reset(length);
            const auto eye=simd_make_float3(length,0,0);
            const auto open=arm.solve(origin,eye,right,up,38.f,dt,{});
            axisError=std::max(axisError,simd_distance(open.resolvedEyeCm,eye));
            ++clear;
        }
        Panel post{span*.6f,-1.f,1.f};
        arm.reset(span);
        if(arm.solve(origin,simd_make_float3(span,0,0),right,up,38.f,dt,{Panel::cast,&post}).thinObstacleRejected)++thin;
    }
    std::printf("Camera boom %u steps, %u hard contacts (%u slid), %u thin exemptions, %u open max error %.8f cm, worst missed clearance %.8f cm\n",
                trials,cuts,slid,thin,clear,axisError,breach);
    return cuts&&slid&&thin==54&&clear==270&&axisError<.00025f&&breach<.00025f?EXIT_SUCCESS:EXIT_FAILURE;
}
