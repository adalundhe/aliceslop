#include "Engine/Camera/CinemaFrontier/CinemaSensorAndPrint.hpp"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <stdexcept>

namespace {
using namespace engine::camera::cinema_frontier;
int fails=0;
void need(bool ok,const char *why){if(!ok){std::fprintf(stderr,"FAIL %s\n",why);++fails;}}
void survey(){
    MultiElementLensOpticsConfig settings;
    auto cooke=LensPrescriptionLibrary::fromPresetId(settings.defaultPrescription);
    const auto pan=LensPrescriptionLibrary::panavisionCSeries_40mm_Anamorphic();
    const auto arri=LensPrescriptionLibrary::arriSignaturePrime_47mm_T1_8();
    const auto hassel=LensPrescriptionLibrary::hasselbladHC_80mm_F2_8_Apodized();
    const auto imax=LensPrescriptionLibrary::imax15Perf_40mm_65mmFormat();
    unsigned changed=0,samples=0;
    for(const auto* p:std::array<const LensPrescription*,5>{&cooke,&pan,&arri,&hassel,&imax}){
        auto prev=fitOpticalTransfer4D(*p,64);
        const auto pairs=tracePairwiseCoatingGhosts(*p,settings.maxGhostPairs);
        need(!pairs.empty()&&pairs.size()<=settings.maxGhostPairs,"coating pair budget");
        for(unsigned n:{2u,3u,10u,64u,65u,96u,256u}){
            auto fit=fitOpticalTransfer4D(*p,n);
            need(fit.paraxial.valid,"invalid paraxial fit");
            need(fit.fieldRings==n,"registered ray count lost");
            if(n>64&&std::memcmp(&fit.gpuFit,&prev.gpuFit,sizeof(fit.gpuFit)))++changed;
            ++samples;
        }
        std::printf("%s %.5f mm, %zu surfaces, %zu pairs, 64 rings shape %.6f %.6f %.6f\n",p->name.c_str(),
                    prev.paraxial.eflY_Mm,p->surfaces.size(),pairs.size(),prev.gpuFit.radialDistPolyG.x,
                    prev.gpuFit.radialDistPolyG.y,prev.gpuFit.radialDistPolyG.z);
    }
    std::printf("Fitted %u prescriptions, changed post 64 = %u/15\n",samples,changed);
    need(changed==15,"64+ ring collapse");
    auto fit=fitOpticalTransfer4D(cooke);
    // Explicit non-degenerate dispersion to test the basis independent of glass type.
    fit.gpuFit.radialDistPolyG=simd_make_float4(1.01f,-.04f,.025f,1.f);
    fit.gpuFit.radialDistPolyR=simd_make_float4(1.02f,-.041f,.024f,1.f);
    fit.gpuFit.radialDistPolyB=simd_make_float4(1.00f,-.038f,.022f,1.f);
    auto u=[&](const auto& ctx){return buildMultiElementLensGpuPacket(cooke,fit,1,1920,1080,ctx).uniforms;};
    MultiElementLensSceneContext ctx{};
    ctx.nearPlaneCm=.2f;ctx.farPlaneCm=100.f;
    const auto at=u(ctx);
    need(std::abs(at.depthDof0.x-4.99f)<1.e-5f,"near clipping plane raised");
    ctx.nearPlaneCm=99.f;
    need(std::abs(u(ctx).depthDof0.y-.01f)<1.e-6f,"finite depth range changed");
    ctx.distortionStrength=0.f;
    const auto lateral=u(ctx);
    need(simd_distance(lateral.fit4d.radialDistPolyG,simd_make_float4(1.f,0.f,0.f,1.f))<1.e-6f,
         "zero distortion not neutral");
    need(std::abs(lateral.fit4d.radialDistPolyR.y+.001f)<1.e-6f,"chromatic term lost with distortion off");
    ctx.lateralCaStrength=0.f;
    ctx.distortionStrength=1.f;
    const auto geometric=u(ctx);
    need(simd_distance(geometric.fit4d.radialDistPolyB,geometric.fit4d.radialDistPolyG)<1.e-6f,
         "zero chromatic aberration leaked");
    settings.irisRotationRad=.157f;
    auto rotated=MultiElementLensSceneContext::fromConfig(settings);
    const auto iris=u(rotated);
    const float delta=simd_distance(at.irisRingWeights0,iris.irisRingWeights0);
    need(delta>.005f,"registered iris rotation ignored");
    rotated.signedDepthUnitCm=8.f;
    const auto signedUnit=u(rotated);
    need((signedUnit.activeFlags&kLensFlagSignedDepthAlpha)&&signedUnit.depthDof0.x==.125f,"depth unit lost");
    std::printf("iris change %.6f clip %.6f signed %.3f\n",delta,at.depthDof0.x,signedUnit.depthDof0.x);
}
}
int main(){survey();return !!fails;}
