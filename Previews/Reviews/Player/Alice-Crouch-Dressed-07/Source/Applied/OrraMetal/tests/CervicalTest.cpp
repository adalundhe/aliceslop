// Check the anatomical chain itself, independently of game timing and camera.
// Final palettes and fitted face/garment contacts have separate controls.
#include "Game/Characters/Nell/CervicalBinding.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <span>
using namespace orra::spine;
namespace {
using Link = Cervical;
using V3 = Link::V3;
using Quat = motion::Quat;
constexpr double deg = 180. / 3.14159265358979323846;
void check(bool v,const char *m) { if (!v) throw std::runtime_error(m); }
template<class F>void rejects(F fn) {
    try { fn(); } catch(const std::invalid_argument&) {return;}
    throw std::runtime_error("Incomplete spine data accepted");
}
Quat between(Quat a,Quat b){return motion::quatNormalize(motion::quatMul(motion::quatConj(a),b));}
float error(Quat a,Quat b){return simd_length(motion::quatToRotVec(between(a,b)));}
void verify() {
    const auto& c=Link::measured();
    const Link::Constraints limits{};
    const auto joint=physical::AsymmetricJointEnvelope::makeNeckPreset();
    const auto zero=FQuat::Identity;
    auto upright=c.place(zero,zero,0.,0.,limits,joint);
    check((upright.displacement()-(Link::joints.head-Link::joints.neck)).Size()<.00002,"Neck bind frame changed");
    // A look below the limit must not be consumed by the limiter.
    const auto mild=FRotator(-8.,17.,3.).Quaternion();
    auto neutral=c.place(zero,mild,0.,43.,limits,joint);
    check(error(neutral.basis.back(),Solver::rotation(mild))<2.e-5,"Free orientation was clamped");
    double worst=0., peak=0., unbounded=0.;
    size_t trials=0;
    for(double pitch:{-92.,-80.,-54.,-23.,0.,17.}) {
        for(double yaw:{-130.,-47.,0.,48.,137.}) for(double roll:{-24.,0.,31.}) {
            const auto parent=FRotator(pitch,yaw,roll).Quaternion();
            for(double demand:{-100.,-36.,0.,18.,31.,36.,40.,72.,90.}){
                auto rotation=(parent*FRotator(demand,0.,0.).Quaternion());
                auto frame=c.place(parent,rotation,1.,demand,limits,joint);
                check(error(frame.basis.front(),Solver::rotation(parent))<1.e-5,"C7 lost rib support");
                const auto q=between(frame.basis.front(),frame.basis.back());
                const auto axis=motion::quatToRotVec(q);
                const double actual=-axis.y*deg;
                const double allowed=std::clamp(demand,-joint.swingPosYRad*deg,joint.swingNegYRad*deg);
                worst=std::max(worst,std::abs(allowed-actual));
                check(std::abs(actual-allowed)<.002 && std::abs(axis.x)+std::abs(axis.z)<.00005,"Sagittal swing misapplied");
                double sum=0.;
                for(size_t i=1;i<Link::n;i++) {
                    const auto delta=frame.origin[i]-frame.origin[i-1];
                    check(std::abs(simd_length(delta)-simd_length(c.rest.bindPos[i]))<.00001f,"Cervical segment changed length");
                    const auto local=motion::quatToRotVec(between(frame.basis[i-1],frame.basis[i]));
                    const double part=-local.y*deg;
                    check(std::abs(actual*OrraAxial::Cervical[2][i-1]-part)<.001,"Pitch delivered to wrong neck station");
                    sum+=part;
                    peak=std::max(peak,std::abs(part));
                }
                check(std::abs(sum-actual)<.002,"Segments missed skull target");
                // The very same out-of-range request at zero crouch load
                // must be constrained before reaching the renderer too.
                if (demand>70.) {
                    auto free=c.place(parent,rotation,0.,0.,limits,joint);
                    const auto delta=between(free.basis.front(),free.basis.back());
                    unbounded=std::max(unbounded,-motion::quatToRotVec(delta).y*deg);
                    check(std::abs(-motion::quatToRotVec(delta).y*deg-allowed)<.002,"Side-stepped by idle or release");
                }
                ++trials;
            }
        }
    }
    size_t mixed=0, escaped=0;
    double maxResidual=0;
    for (double tilt:{-78.,-12.,0.}) for (int a=-75;a<=75;a+=15) for (int b=-90;b<=90;b+=15)
        for(double t:{0.,.2,.5,.8,1.}){
            const auto parent=FRotator(tilt,17.,4.).Quaternion();
            auto frame=c.place(parent,parent*FRotator(double(a),double(b),.6*a).Quaternion(),t,35.,limits,joint);
            const auto rel=between(frame.basis.front(),frame.basis.back());
            const auto result=physical::evaluateAsymmetricEnvelope(joint,Link::vector(rel),V3{},limits);
            check(std::isfinite(result.violationRad),"Nonfinite combined envelope");
            if(result.violationRad>=.00005f) {
                ++escaped;
                if(result.violationRad>maxResidual) {
                    maxResidual=result.violationRad;
                    std::printf("Combined residual %.8f rad (%.5f degrees) for trunk %g°, pitch %d°, yaw %d°, roll %g°, drive %g, swing (%.6f,%.6f) ratio %.8f, twist %.6f\n",
                        maxResidual,maxResidual*deg,tilt,a,b,.6*a,t,result.swingYRad,result.swingZRad,result.swingRatio,result.twistRad);
                }
            }
            ++mixed;
        }
    std::printf("Reprojected joints outside their boundary %zu of %zu\n",escaped,mixed);
    auto shortRows=std::span<const V3>(Link::mobility).first(Link::n-2);
    rejects([&]{rigging::SpineCurve invalid(c.rest,Link::links,shortRows);});
    for(float bad:{0.f,-.1f,std::numeric_limits<float>::quiet_NaN()}){
        auto broken=Link::mobility;
        broken[2].y=bad;
        rejects([&]{rigging::SpineCurve invalid(c.rest,Link::links,broken);});
    }
    // A second rig with four stations and a different division of the bend.
    constexpr std::array<uint32_t,4> ids{0,1,2,3};
    const std::array<V3,3> blend{V3{1.f,3.f,6.f},V3{2.f,1.f,1.f},V3{1.f,1.f,3.f}};
    const rigging::SpineCurve arc(c.rest,ids,blend);
    const auto part=arc.share(0,2,3);
    check(simd_length(part-V3{.75f,.8f,.7f})<.00001f,"Second chain assumed same mobility");
    const std::array<rigging::SpineAnchor,2> pose{rigging::SpineAnchor{0,Quat::identity()},rigging::SpineAnchor{3,Solver::rotation(mild)}};
    unsigned seen=0;
    float maxTwist=0;
    auto emit=[&](uint32_t,Quat,Quat) noexcept{++seen;};
    auto altered=ids;
    altered[1]=2;
    check(!arc.sample(altered,pose,maxTwist,emit)&&seen==0,"Accepted missing vertebra");
    check(arc.sample(ids,pose,maxTwist,emit)&&seen==4,"Independent chain rejected");
    std::printf("Cervical %zu pitch / %zu combined, max error %.7f deg, max station %.5f deg, peak release %.5f deg\n",trials,mixed,worst,peak,unbounded);
    check(escaped==0,"Combined pitch, tilt and turn escaped joint envelope");
}
}
int main(){
    try { verify();return 0;}
    catch(const std::exception& e){std::fprintf(stderr,"Cervical test failed %s\n",e.what());return 1;}
}
