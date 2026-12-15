#pragma once

#include <algorithm>
#include <cmath>

namespace Orra
{
// Preserve the individual controls for traversal. Only travel in world
// space has a radial speed cap. Dead zone applies to the stick alone.
struct FMoveAxes
{
    double Along, Across;
    bool StickActive;

    static FMoveAxes Read(bool W,bool S,bool D,bool A,double StickY,double StickX)
    {
        const bool Active=std::sqrt(StickY*StickY+StickX*StickX)>=.14;
        return {W-S+(Active?StickY:0.),D-A+(Active?StickX:0.),Active};
    }

    template<class TInput,class TBasis>
    void Apply(TInput& Input,float CameraYaw,TBasis Basis,bool Yard) const
    {
        Input.Yaw=CameraYaw;
        Input.Dir=(Basis(CameraYaw)*Along+Basis(CameraYaw+90)*Across).GetClampedToMaxSize(1);
        if(Yard)
        {
            Input.ForwardAxis=std::clamp(float(Along),-1.f,1.f);
            Input.RightAxis=std::clamp(float(Across),-1.f,1.f);
        }
    }

    template<class TInput>
    static void ApplyJog(TInput& Input,bool Jog,bool Attached)
    {
        if(Jog && !Input.Sprint && !Input.Sneak && !Attached)
        {
            Input.Sprint=true;
            Input.Dir*=.55;
        }
    }
};
}
