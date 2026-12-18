// Independent geometry and replay tests for the engine's asymmetric joint envelope.
#include "Engine/Physics/Ragdoll/Frontier/AnatomicalRagdollConstraints.hpp"
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace {
using namespace engine::physics::ragdoll::frontier;
namespace math = engine::physics::ragdoll::frontier::ragdoll_math;
using Limit = AsymmetricJointEnvelope;
void require(bool ok,const char* text) { if(!ok) throw std::runtime_error(text); }

void projection(){
    unsigned samples=0,miss=0;
    double maxRadius=0, maxError=0, maxNormal=0;
    for(const float a : {0.0001f,.027f,.55f,.93f,1.57f,3.14159f})
        for(const float b: {.0001f,.14f,.48f,.61f,1.78f,3.14159f})
            for(int angle=-179;angle<=180;angle+=3)
                for(float reach:{1.001f,1.1f,1.39f,2.5f,18.f}){
                    const double theta=angle*3.141592653589793/180.;
                    const float y=float(std::clamp(a*reach*std::cos(theta),-3.14159,3.14159));
                    const float z=float(std::clamp(b*reach*std::sin(theta),-3.14159,3.14159));
                    if(std::hypot(double(y)/a,double(z)/b)<=1) continue;
                    // Bisection gives a scalar reference independent of the engine iteration.
                    const double aa=double(a)*a, bb=double(b)*b;
                    double lo=0,hi=std::hypot(double(y)*a,double(z)*b);
                    for(int i=0;i<85;++i){
                        const double mid=(lo+hi)*.5;
                        if(std::hypot(a*double(y)/(aa+mid), b*double(z)/(bb+mid))>1.)lo=mid;else hi=mid;
                    }
                    const double refY=y*aa/(aa+hi), refZ=z*bb/(bb+hi);
                    float py=0,pz=0,ny=0,nz=0;
                    projectOntoQuarterEllipse(y,z,a,b,py,pz,ny,nz);
                    const double err=std::hypot(py-refY,pz-refZ);
                    const double radius=std::hypot(double(py)/a,double(pz)/b);
                    const double norm=std::hypot(refY/aa,refZ/bb);
                    const double normal=std::hypot(ny-refY/(aa*norm),nz-refZ/(bb*norm));
                    maxRadius=std::max(maxRadius,std::abs(radius-1));
                    maxError=std::max(maxError,err);
                    maxNormal=std::max(maxNormal,normal);
                    if(!(err<8.e-7&&std::abs(radius-1)<4.e-7&&normal<2.e-6))++miss;
                    ++samples;
                }
    std::printf("Ellipses %u, outside strict tolerance %u, boundary residual %.9g, closest %.9g rad, normal %.9g\n",samples,miss,maxRadius,maxError,maxNormal);
    require(samples>17000&&miss==0,"Off-boundary projection or inaccurate normal");
}

void recovery(){
    const AnatomicalRagdollConstraintsConfig cfg{};
    size_t checked=0,failed=0,unchanged=0;
    double peak=0;
    for(auto envelope:{ Limit::makeNeckPreset(),Limit::makeSpinePreset(),Limit::makeHipPreset(true), Limit::makeHipPreset(false),
                        Limit::makeShoulderPreset(true),Limit::makeShoulderPreset(false) }){
        const auto x=envelope.primaryAxisLocal,y=envelope.secondaryAxisLocal,z=simd_cross(x,y);
        for(int i=-179;i<=180;i+=3)for(float a:{0.f,.07f,.46f,.87f,1.16f,1.92f,2.9f,3.12f,3.139f})
            for(float twist:{-2.1f,-.1f,0.f,.32f,1.5f}){
                const float angle=float(i)*kRagdollDegToRad;
                const auto input=math::quatMul(math::rotVecToQuat((y*std::cos(angle)+z*std::sin(angle))*a),
                    math::quatFromAxisAngle(x,twist));
                const auto first=evaluateAsymmetricEnvelope(envelope,input,V3{},cfg);
                const auto again=evaluateAsymmetricEnvelope(envelope,first.clampedRelRot,V3{},cfg);
                const auto mirror=evaluateAsymmetricEnvelope(envelope,-input,V3{},cfg);
                const auto error=[](V4 a,V4 b){return simd_length(math::quatToRotVec(math::quatMul(math::quatConj(a),b)));};
                const double distance=error(first.clampedRelRot,again.clampedRelRot);
                const bool ok=std::isfinite(distance)&&std::isfinite(again.violationRad)&&distance<5.e-5&&again.violationRad<5.e-5
                    &&error(first.clampedRelRot,mirror.clampedRelRot)<5.e-6;
                if(!first.violated){require(error(first.clampedRelRot,input)<1.e-6,"Unconstrained rotation changed");++unchanged;}
                if(!ok)++failed;
                if(std::max(distance,double(again.violationRad))>peak){
                    peak=std::max(distance,double(again.violationRad));
                    if(!ok)std::printf("worst %.7f for %.5f/%.5f, direction %d, demand %.5f, twist %.5f, next %.6f %.6f %.6f\n",
                        peak,envelope.swingPosYRad,envelope.swingNegYRad,i,a,twist,again.swingYRad,again.swingZRad,again.twistRad);
                }
                ++checked;
            }
    }
    std::printf("Neck, spine, both hips and shoulders %zu tests, %zu unconstrained, %zu repeated failures, worst %.9g rad\n",checked,unchanged,failed,peak);
    require(unchanged>5000&&failed==0,"Clamped orientation left asymmetric joint range");
}
}
int main(){
    int failures=0;
    for(auto fn:{projection,recovery})try{fn();}catch(const std::exception& e){++failures;std::fprintf(stderr,"%s\n",e.what());}
    return failures;
}
