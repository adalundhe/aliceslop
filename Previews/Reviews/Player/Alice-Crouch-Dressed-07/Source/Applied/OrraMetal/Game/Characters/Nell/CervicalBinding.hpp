#pragma once
#include "Game/Characters/Nell/SpineBinding.hpp"
#include "Game/Characters/Nell/SkeletonBind.hpp"
#include "Engine/Physics/Ragdoll/Frontier/AnatomicalRagdollConstraints.hpp"
#include <array>
#include <stdexcept>

namespace orra::spine {
namespace physical = ::engine::physics::ragdoll::frontier;
namespace rotations = physical::ragdoll_math;

// C7 to the occipital pivot. The sampled deformation pivots in SkeletonBind
// and the recorded Listening head origin are different points on the skull.
// Map the measured arc onto the fitted endpoints once. Keep every chord.
struct Cervical {
    using V3 = ::engine::core::V3;
    using V4 = ::engine::core::V4;
    using Constraints = physical::AnatomicalRagdollConstraintsConfig;
    static constexpr auto& joints = skeleton::centre<FVector>;
    static constexpr size_t n = std::size(OrraAxial::Neck);
    static constexpr std::array<uint32_t,n> links = []{
        std::array<uint32_t,n> result{};
        for (uint32_t i=0;i<n;++i) result[i]=i;
        return result;
    }();
    static constexpr auto mobility = []{
        static_assert(std::size(OrraAxial::Cervical[0])==n-1);
        std::array<V3,n-1> map{};
        for (size_t i=0;i+1<n;++i)
            map[i] = V3{float(OrraAxial::Cervical[1][i]),float(OrraAxial::Cervical[2][i]),
                        float(OrraAxial::Cervical[0][i])};
        return map;
    }();
    static motion::SkeletonData describe(){
        motion::SkeletonData rest;
        const auto& points=OrraAxial::Neck;
        const auto axis=points[n-1]-points[0];
        const auto chord=joints.head-joints.neck;
        if(!(axis.Size()>0. && chord.Size()>0.)) throw std::invalid_argument("Missing cervical bind");
        const double scale=chord.Size()/axis.Size();
        const auto orient=FQuat::FindBetweenVectors(axis,chord);
        for(uint32_t i:links){
            const auto d=i?orient.RotateVector(points[i]-points[i-1])*scale:FVector{};
            rest.parentIndex.push_back(int16_t(int(i)-1));
            rest.bindPos.push_back(V3{float(d.X),float(d.Y),float(d.Z)});
            rest.bindRot.push_back(motion::Quat::identity());
            rest.bindScale.push_back(V3{1.f,1.f,1.f});
        }
        rest.computeInverseBindPose();
        return rest;
    }
    const motion::SkeletonData rest=describe();
    const rigging::SpineCurve arc{rest,links,mobility};
    static const Cervical& measured(){static const Cervical fitted;return fitted;}
    static V4 vector(FQuat q){return {float(q.X),float(q.Y),float(q.Z),float(q.W)};}
    static V4 vector(motion::Quat q){return {q.x,q.y,q.z,q.w};}
    static motion::Quat rotation(V4 q){return motion::quatNormalize({q.x,q.y,q.z,q.w});}
    struct Frame {
        std::array<V3,n> origin{};
        std::array<motion::Quat,n> basis{};
        FVector displacement() const{
            const auto p=origin.back();
            return {p.x,p.y,p.z};
        }
        FQuat skull() const {return Solver::basis(basis.back());}
        // C3 is the middle skin influence for the current 3-link palette.
        FQuat bend() const {return Solver::basis(basis.at(4));}
    };

    Frame place(FQuat parent, FQuat request, double load, double liftDegrees,
                const Constraints& limits, const physical::AsymmetricJointEnvelope& boundary) const {
        const auto root=Solver::rotation(parent);
        const auto wish=Solver::rotation(request);
        const auto relative=motion::quatMul(motion::quatConj(root),wish);
        auto requested=vector(relative);
        if(load>0.){
            // Let the line of sight travel with the ribs. Change the
            // requested extension, preserving the independent axial turn.
            V4 swing{},twist{};
            float twistAngle=0.f;
            rotations::decomposeSwingTwist(requested,boundary.primaryAxisLocal,swing,twist,twistAngle);
            V3 tip=rotations::quatToRotVec(swing);
            tip.y=std::lerp(float(tip.y),-float(liftDegrees)*physical::kRagdollDegToRad,float(load));
            requested=rotations::quatMul(vector(motion::rotVecToQuat(tip)),twist);
        }
        const auto legal=physical::evaluateAsymmetricEnvelope(boundary,requested,V3{},limits);
        const auto head=motion::quatNormalize(motion::quatMul(root,rotation(legal.clampedRelRot)));
        const std::array<rigging::SpineAnchor,2> controls{
            rigging::SpineAnchor{0,root},rigging::SpineAnchor{uint32_t(n-1),head}};
        Frame frame{};
        float peak=0.f;
        if(!arc.sample(links,controls,peak,[&](uint32_t i,motion::Quat model,motion::Quat) noexcept {
            frame.basis[i]=model;
            if(i) frame.origin[i]=frame.origin[i-1]+motion::quatRotate(frame.basis[i-1],rest.bindPos[i]);
        })) throw std::logic_error("Cervical arc rejected fitted controls");
        return frame;
    }
};
} // namespace orra::spine
