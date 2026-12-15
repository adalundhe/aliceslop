#include "OrraSim.h"
#include "OrraFanlight.h"
#include "OrraLeg.h"
#include "OrraFabricAir.h"
#include "OrraEvasionTransfer.h"

namespace OrraTraversal
{
using Mode=FOrraSim::ETraverse;
constexpr float Radius=28.f;
constexpr float Height=176.f;
constexpr float Rung=30.f;
constexpr float RailOffset=33.f;
constexpr float EdgeOffset=31.f;
constexpr float StepIn=46.f;
constexpr float MovingKg=float(OrraTissue::BodyKg+OrraTissue::CarriedKg);
const FVector Up(0,0,1);

FVector RightOf(const FVector& In) {return FVector(-In.Y,In.X,0);}
float Ease(float A,float B,float U) {return FMath::SmoothStep(A,B,U);}

// Share the drive response between the playable step and the takeoff
// forecast. A runner can reach full speed during the last support step.
// An unhurried walk builds through its first step and takes one to stop.
FVector GroundVelocity(FVector Before,FVector Wish,FVector& Drive,bool Sprint,bool Strolling,float Load,float Water,float Dt,
                       Orra::FGroundRecruitment& Support)
{
    const bool Brake=Wish.IsNearlyZero() || (Wish|Before)<0;
    const double Accel=Strolling?Orra::WalkDrive(Before.Size2D(),Wish.Size2D(),Brake):
        Brake?FMath::Clamp(Before.Size2D()*5.8,770.,1710.):Sprint?1230.:686.;
    const float Scale=Wish.IsNearlyZero()?1.f:(1.f-.22f*Load);
    const FVector Error=Wish-Before;
    const double Mass=MovingKg+Water;
    const double Target=FMath::Min(Accel,Error.Size()*16.);
    const double Available=100.*Support.Capacity(Target*MovingKg*.01,Before.Size2D(),Brake,Dt)/Mass;
    // Unload the contact as velocity converges. Residual tendon tension
    // cannot push the body past its goal after the support is withdrawn.
    const FVector Requested=Error.GetSafeNormal()*(FMath::Min(Available,Target)*Scale);
    Drive=FMath::Lerp(Drive,Requested,1.-FMath::Exp(-Dt*(Brake?48.:35.)));
    const FVector V=Before+Drive*Dt;
    if(((Wish-V)|Error)<=0 || (Error.SizeSquared()<.25 && Drive.SizeSquared()<9.))
    {
        Drive=FVector::ZeroVector;
        return Wish;
    }
    return V;
}

// Critical spring in a translating (or rotating) frame. Preserve world
// velocity over a reversal, including the instant a boot meets a wall.
template<typename T>
void FollowSpring(T& Offset,T& Velocity,T BaseRate,float Frequency,float Dt)
{
    const T Relative=Velocity-BaseRate;
    const T C=Relative+Offset*Frequency;
    const float Decay=FMath::Exp(-Frequency*Dt);
    Offset=(Offset+C*Dt)*Decay;
    Velocity=BaseRate+(Relative-C*(Frequency*Dt))*Decay;
}

void FoldHem(float& Amount,float& Rate,float Goal,float Frequency,float Dt)
{
    float Offset=Amount-Goal;
    FollowSpring(Offset,Rate,0.f,Frequency,Dt);
    Amount=FMath::Clamp(Goal+Offset,0.f,1.f);
}

// Four reduced modes: trailing mass, torsion about the hips, radial pleat
// opening and vertical gathering. Drive them from achieved travel, including
// vaults and impacts, so pushing on a wall cannot keep the skirt flared.
void IntegrateHem(FOrraSim& S,FVector Start,float StartYaw,float Dt)
{
    const auto& N=S.Nell;
    float Lift=0;
    switch(S.Traverse)
    {
        case Mode::Vault: case Mode::Climb: case Mode::Descend: Lift=1; break;
        case Mode::Mount: case Mode::Dismount: case Mode::Ladder: Lift=.74f; break;
        case Mode::Catch: case Mode::Hang: Lift=.45f; break;
        default:
            if(S.Dash>0 && S.DodgeStyle==FOrraSim::EDodge::Roll) Lift=1;
            else if(!N.Grounded) Lift=.42f;
            else if(N.Sneak) Lift=.24f;
            break;
    }
    const float PatchResponse=S.Fabric.AirScale(.86f);
    const float SwingRate=.62f+.38f*FMath::Sqrt(PatchResponse);
    FoldHem(S.HemGather,S.HemGatherRate,Lift,(Lift>S.HemGather?27.f:13.f)*SwingRate,Dt);
    FVector TravelRate=(N.Pos-Start)/Dt;
    TravelRate.Z=0;
    const float TurnRate=FMath::FindDeltaAngleDegrees(StartYaw,N.Yaw)/Dt;
    // Gathering shortens the suspended section. Under the same acceleration
    // a gathered hem therefore moves less and takes up less slack.
    const float Frequency=(14.f+12.f*S.HemGather)*SwingRate;
    // Project the panel load onto the suspended mass mode for belt feedback.
    // The pressure solver in OrraDrape supplies the full spatial distribution.
    const FVector Flow=S.Breeze(N.Pos+Up*50.)-S.HemVelocity;
    const double Exposure=(.17+.075*S.HemOpen)*(1.-.6*S.HemGather);
    S.HemVelocity+=FOrraFabricAir::Pressure(Flow,-Flow.GetSafeNormal(),Exposure)*(PatchResponse*Dt);
    FollowSpring(S.HemOffset,S.HemVelocity,TravelRate,Frequency,Dt);
    FollowSpring(S.HemYawLag,S.HemAngularRate,TurnRate,Frequency+2.f,Dt);
    const float SideLag=float(S.HemOffset|Orra::Forward(N.Yaw+90.f));
    S.HemTwist=FMath::Clamp(S.HemYawLag/43.f+SideLag/40.f,-1.f,1.f);

    const float Pace=FMath::Min(1.f,float(TravelRate.Size()/540.));
    const float Spread=FMath::Abs(FMath::Sin(S.Gait));
    const float Need=Pace*(.76f+.24f*Spread);
    // Wet panels cling together, especially where the hem first dipped.
    // Retained mass continues to resist opening after leaving the water.
    const float Damp=S.Fabric.Skirt(.86f);
    const float Width=FMath::Max(Pace*(.86f+.14f*Spread)*(1-.16f*Damp),.58f*S.HemGather);
    FoldHem(S.HemOpen,S.HemOpenRate,Width,Width>S.HemOpen?17.f*SwingRate:10.f,Dt);
    // Allow free motion in the folds before applying a tensile load. At a
    // sustained pace the folds stay open and there is no permanent drag.
    const float Draw=FMath::Max(0.f,Need-S.HemOpen-.075f);
    const float Pull=FMath::Max(0.f,float(S.HemOffset.Size())-4.f)/22.f;
    const float Wind=FMath::Max(0.f,FMath::Abs(S.HemTwist)-.14f)*.56f;
    S.HemTension=FMath::Min(1.f,Draw+Pull+Wind+.20f*Pace*Damp)*(1-.78f*S.HemGather);
}

// Distance between the vertical capsule axis segment and the closest point on
// the box. A horizontal or vertical tangency is a valid resting contact.
bool Intersects(const FBox& Box,FVector Foot,float R,float H)
{
    if(Foot.Z>=Box.Max.Z || Foot.Z+H<=Box.Min.Z) return false;
    const FVector Nearest=Box.GetClosestPointTo(Foot);
    const double Dz=FMath::Max3(0.,Foot.Z+R-Box.Max.Z,Box.Min.Z-(Foot.Z+H-R));
    return FVector::DistSquared2D(Foot,Nearest)+Dz*Dz < double(R)*R-.00001;
}

FVector Hanger(const FOrraSim& S)
{
    return S.Grip-S.Inward*(S.RailIndex>=0?RailOffset:EdgeOffset)-Up*S.HangHeight;
}

// Cubic interpolation with shared velocities across the reach, pull and press.
double Curve(double A,double B,double Da,double Db,float T,float Low,float High)
{
    const double T01=FMath::Clamp(double((T-Low)/(High-Low)),0.,1.);
    return A+(B-A)*T01*T01*(3-2*T01)
        +(High-Low)*T01*(1-T01)*((1-T01)*Da-T01*Db);
}
FVector Transfer(const FOrraSim& S,float T)
{
    const double Off=S.RailIndex>=0?RailOffset:EdgeOffset;
    double X,Z;
    if(T<.33f)
    {
        X=-Off;
        Z=T<.071f?Curve(-S.HangHeight,-S.HangHeight-1.8,0,0,T,0,.071f):
            Curve(-S.HangHeight-1.8,-85,0,260,T,.071f,.33f);
    }
    else if(T<.56f)
    {
        X=Curve(-Off,-21,0,96,T,.33f,.56f);
        Z=Curve(-85,-35,260,220,T,.33f,.56f);
    }
    else if(T<.75f)
    {
        X=Curve(-21,8,96,176,T,.56f,.75f);
        Z=Curve(-35,0,220,0,T,.56f,.75f);
    }
    else
    {
        X=Curve(8,StepIn,176,S.TransferExit,T,.75f,1);
        Z=0;
    }
    return S.Grip+X*S.Inward+Z*Up;
}
FVector Path(const FOrraSim& S,float T)
{
    const FVector Start=S.TraverseStart,End=S.TraverseEnd;
    switch(S.Traverse)
    {
        case Mode::Vault:
        {
            if(S.FastVault())
            {
                // Carry the seat past a single support. The capsule proxy
                // stays lower than the rail while the legs fold sideways.
                const double In=(Start-S.Grip)|S.Inward;
                const double Out=(End-S.Grip)|S.Inward;
                const double Set=FMath::Max(In,-45.);
                const double Approach=FMath::Min((Set-In)*9.,S.TransferEntry|S.Inward);
                const double Turn=FMath::Min(55.,(Set-In)*3.);
                const double Speed=.94*Out+29.;
                const double X=T<.24f?Curve(In,Set,Approach,Turn,T,0,.24f):
                    T<.54f?Curve(Set,13.,Turn,Speed,T,.24f,.54f):
                    Curve(13.,Out,Speed,S.TransferExit,T,.54f,1);
                const double Peak=S.Grip.Z-25.;
                const double Arc=FMath::Max(0.,(double(T)-.5)*2.);
                FVector P=S.Grip+S.Inward*X;
                P.Z=T<.31f?Curve(Start.Z,Peak-14.,0,150.,T,.072f,.31f):
                    T<.50f?Curve(Peak-14.,Peak,150.,0.,T,.31f,.5f):
                    Peak-(Peak-End.Z)*Arc*Arc;
                return P;
            }
            // From the rail the step down and the running release share
            // a contact but different exit velocity, reach and flight.
            if(S.VaultOver && T>.346f)
            {
                const double Drive=S.VaultDrive;
                const double Across=(End-S.Grip)|S.Inward;
                const double AtToe=27.+11.*Drive;
                const double PushSpeed=211.+215.*Drive;
                const double X=T<.57f?Curve(-32.,AtToe,0,PushSpeed,T,.346f,.57f):
                    Curve(AtToe,Across,PushSpeed,S.TransferExit,T,.57f,1.f);
                const FVector Near=Start+S.Inward*FMath::Max(0.,((S.Grip-Start)|S.Inward)-32.);
                const double Depth=(Near-S.Grip)|S.Inward;
                FVector P=Near+S.Inward*(X-Depth+(Depth+32.)*(1.-Ease(.346f,.57f,T)));
                const double Peak=S.Grip.Z+10.;
                const float Crest=.62f+.073f*Drive;
                const double Apex=Peak+11.*Drive;
                // Non-zero downward velocity at contact. Absorption belongs
                // to the leg on the floor, not the last frames in the air.
                const double Fall=FMath::Clamp(double((T-Crest)/(1.f-Crest)),0.,1.);
                P.Z=T<.49f?Start.Z+(Peak-Start.Z)*Ease(.126f,.49f,T):
                    Apex-11.*Drive*(1.-Ease(.49f,Crest,T))-(Apex-End.Z)*Fall*Fall;
                return P;
            }
            const float Rise=Ease(.126f,.49f,T), Lower=Ease(.718f,1.f,T);
            const float Across=Ease(.346f,S.VaultOver?.792f:.92f,T);
            const double Room=FMath::Max(0.,((S.Grip-Start)|S.Inward)-32.);
            const double Approach=Curve(0,Room,FMath::Clamp(S.TransferEntry|S.Inward,0.,Room*10.),0,T,0,.27f);
            // Reserve the last part of the landing for the step that follows.
            const double Reserve=.16*S.TransferExit;
            FVector P=FMath::Lerp(Start+S.Inward*Approach,End-S.Inward*Reserve,Across)
                +S.Inward*Curve(0,Reserve,0,S.TransferExit,T,.68f,1);
            const double Peak=S.Grip.Z+10.;
            P.Z=Start.Z+(Peak-Start.Z)*Rise-(Peak-End.Z)*Lower;
            return P;
        }
        case Mode::Catch:
            return FMath::Lerp(Start,End,Ease(0,.83f,T))+S.TransferEntry*(T*(1-T)*(1-T)*(1-T))
                -Up*(3.5*Ease(.10f,.64f,T)*(1-Ease(.64f,1,T)));
        case Mode::Climb: return Transfer(S,S.PressPhase(T));
        case Mode::Descend:
            if(T<.22f) return FMath::Lerp(Start,S.Grip+S.Inward*StepIn,Ease(0,.22f,T));
            return Transfer(S,1-(T-.22f)/.78f);
        default: return FMath::Lerp(Start,End,Ease(0,1,T));
    }
}

// A move is committed only after testing the whole transfer, including its
// landing. The tucked leg belongs to the pose solver during a pull-over.
// For these frames test pelvis-to-head, keeping the full radius and headroom.
bool Begin(FOrraSim& S,Mode State,FVector End,float Duration)
{
    const Mode Last=S.Traverse;
    S.TraverseStart=S.Nell.Pos;
    if(State==Mode::Catch || State==Mode::Descend || State==Mode::Mount)
        S.HangLook=S.HangLag=S.HangVelocity=0;
    S.TraverseEnd=End;
    S.Traverse=State;
    S.TransferEntry=S.Nell.Vel*Duration;
    S.TransferExit=State==Mode::Climb?65.f:State==Mode::Vault?(S.VaultOver?(78.f+244.f*S.VaultDrive)*Duration:42.f):0.f;
    if(State==Mode::Catch)
    {
        const double Room=FMath::Max(0.,(End-S.TraverseStart)|S.Inward);
        S.TransferEntry=S.Inward*FMath::Clamp(S.TransferEntry|S.Inward,0.,Room*3.)
            +Up*FMath::Clamp(S.TransferEntry.Z,-64.,72.);
    }
    for(int K=0;K<=40;++K)
    {
        const FVector P=Path(S,K/40.f);
        float Tuck=0;
        if(State==Mode::Climb || State==Mode::Descend || State==Mode::Vault)
            Tuck=FMath::Clamp(float(P.Z-S.Grip.Z)+102.f,0.f,52.f);
        if(S.YardBlocked(P+Up*Tuck,Radius,Height-Tuck))
        {
            S.Traverse=Last;
            return false;
        }
    }
    if(S.YardBlocked(End)) {S.Traverse=Last;return false;}
    S.TraverseT=0;
    S.TraverseDuration=Duration;
    if(State==Mode::Climb || State==Mode::Mount)
        S.TraverseDuration*=1.f+.70f*(1.f-FMath::SmoothStep(.30f,.94f,S.GripCapacity()));
    S.StandFromLedge=0;
    if((State==Mode::Climb || State==Mode::Vault) && S.Fabric.WaterKg()>0)
    {
        // Additional work lifting carried water. Only charge accepted
        // transfers, never a failed reach or a descent.
        const float Rise=float(S.Grip.Z-S.TraverseStart.Z)*.01f;
        const float Work=S.Fabric.WaterKg()*9.81f*Rise;
        S.TraverseDuration*=1.f+.065f*S.Fabric.Load();
        S.Effort.Carry(.00105f*Work);
    }
    S.TraverseYaw=S.Nell.Yaw;
    S.GroundDrive=FVector::ZeroVector;
    S.FacingRate=0;
    S.Nell.Grounded=false;
    S.Nell.Block=false;
    S.Nell.Sneak=false;
    S.Parry=S.JumpRequest=S.GraceLeft=S.RailSpeed=S.SlideSpeed=0;
    S.AirTime=S.Landing=0;
    if(S.DashJump)
    {
        S.SpringTime=S.SpringLeft=S.RunningLead=0.f;
        S.LaunchPlanar=FVector::ZeroVector;
    }
    S.DashJump=S.DashRun=false;
    S.DashRollTime=-1.f;
    S.DashDrive=FVector::ZeroVector;
    S.Recoil=FVector::ZeroVector;
    S.Target=-1;
    S.ClimbArmed=false;
    return true;
}

bool HasFloor(const FOrraSim& S,FVector P)
{
    return FMath::Abs(P.Z-S.Ground(P,1))<1 && !S.YardBlocked(P);
}

// Ladders have explicit rung registration. Both ends resolve against the
// actual walkable surfaces before an interaction is accepted.
bool RailEntry(FOrraSim& S)
{
    for(int Id=0;Id<S.Ladders.Num();++Id)
    {
        const auto& L=S.Ladders[Id];
        const FVector Base=L.Bottom-L.Inward*RailOffset;
        const FVector Lip=L.Bottom+Up*L.Height;
        const FVector Stand=Lip+L.Inward*StepIn;
        const bool Above=FMath::Abs(S.Nell.Pos.Z-Lip.Z)<3;
        const FVector D=S.Nell.Pos-(Above?Lip:L.Bottom);
        const double Depth=(D|L.Inward)*(Above?1.:-1.);
        if(FMath::Abs(D.Z)>3 || Depth<0 || Depth>95 || FMath::Abs(D|RightOf(L.Inward))>55) continue;
        if(!HasFloor(S,Base) || !HasFloor(S,Stand) || L.Height<S.HangHeight) continue;
        const double Travel=L.Height-S.HangHeight;
        // A ladder cannot carry the body through an eave part-way up.
        if(S.YardBlocked(Base,Radius,Height+Travel)) continue;
        S.RailIndex=Id;
        S.Grip=Lip;
        S.Inward=L.Inward;
        S.RailStep=Above?float(Travel/Rung):0;
        S.GripWall=-1;
        if(Above?Begin(S,Mode::Descend,Hanger(S),1.65f):Begin(S,Mode::Mount,Base,.40f)) return true;
        S.RailIndex=-1;
    }
    return false;
}

#include "OrraYardProbe.inl"
using SupportNode=FOrraSim::ESupport;
enum class Request : uint8 { Vault, Reach, Lower, Assess };

bool FindLip(FOrraSim& S,FVector Approach,Request Want)
{
    const FVector Sole=S.Nell.Pos;
    const bool Lower=Want==Request::Lower;
    const bool Reaching=Want==Request::Reach;
    double Best=1e6;
    int BestId=-1;
    FVector Face{}, Lip{}, Stop{};
    bool Over=false;
    for(int Id=0;Id<S.Walls.Num();++Id)
    {
        const auto& W=S.Walls[Id];
        if(!S.On(W.Gate)) continue;
        const auto& B=W.Bounds;
        const double Rise=B.Max.Z-Sole.Z;
        if(Lower ? FMath::Abs(Rise)>1 : Reaching ? (Rise<144 || Rise>S.HangHeight+1) : (Rise<45 || Rise>130)) continue;
        for(int Axis=0;Axis<2;++Axis)
        for(int Sign : {-1,1})
        {
            FVector In(0,0,0);
            In[Axis]=Sign;
            if(!Lower && (Approach|In)<.61) continue;
            if(Reaching && (Orra::Forward(S.Nell.Yaw)|In)<.64)continue;
            const double Plane=Sign>0?B.Min[Axis]:B.Max[Axis];
            const double D=(Plane-Sole[Axis])*Sign*(Lower?-1.:1.);
            // A running reach brings the shoulder ahead of the pelvis.
            // Take the grip when the hand arrives, before the body overtakes
            // it. Fade the extra reach out near maximum vertical extension.
            const double ReachAhead=Reaching && S.WallSpring?
                6.*FMath::SmoothStep(165.,495.,S.Nell.Vel|In)*(1.-FMath::SmoothStep(168.,180.,Rise)):0.;
            if(D<0 || D>(Lower?78.:Reaching?51.+ReachAhead:85.*S.Effort.VaultScale())) continue;
            const int Side=1-Axis;
            if(Sole[Side]<B.Min[Side]+Radius || Sole[Side]>B.Max[Side]-Radius) continue;
            FVector P=Sole;
            P.Z=B.Max.Z;
            P[Axis]=Plane;
            const double Thickness=B.Max[Axis]-B.Min[Axis];
            const bool ClearAcross=!Lower && !Reaching && Thickness<=76.;
            FVector Land=P+In*(ClearAcross?Thickness+45.:StepIn);
            if(ClearAcross)Land.Z=S.Ground(Land,3);
            if(ClearAcross && FMath::Abs(Land.Z-Sole.Z)>36.) continue;
            if(!HasFloor(S,Land)) continue;
            if(Lower || Reaching)
            {
                const FVector Hang=P-In*EdgeOffset-Up*S.HangHeight;
                if(S.YardBlocked(Hang) || S.Ground(Hang,0)>Hang.Z-5.) continue;
            }
            const double Score=D+(Lower?14.*(Approach|In):0.);
            if(Score>=Best) continue;
            Best=Score;BestId=Id;Face=In;Lip=P;Stop=Land;Over=ClearAcross;
        }
    }
    if(BestId<0)return false;
    if(!Lower && !Reaching)
    {
        S.VaultSample=Probe(S,BestId,Lip,Face,Stop,Approach);
        S.PreviewWall=BestId;
        S.VaultPlan=Orra::PlanVault(S.VaultSample);
        S.PlanAge=0;
        S.SupportPhase=S.VaultPlan.Move==Orra::EVaultMove::Refuse?SupportNode::Blocked:SupportNode::Assess;
        if(Want==Request::Assess || S.SupportPhase==SupportNode::Blocked)return false;
    }
    S.Inward=Face;
    S.Grip=Lip;
    S.GripWall=BestId;
    S.RailIndex=-1;
    S.ShimmyDistance=0;
    S.VaultOver=Over;
    if(Lower) return Begin(S,Mode::Descend,Hanger(S),1.97f);
    if(Reaching)
    {
        S.ReachLead=S.WallSpring?Ease(.0f,.153f,S.AirTime)*(1-Ease(.26f,.47f,S.AirTime)):0.f;
        return Begin(S,Mode::Catch,Hanger(S),.36f);
    }
    bool Accepted=false;
    for(int Trial=0;Trial<3;++Trial)
    {
        if(S.VaultPlan.Move==Orra::EVaultMove::Refuse)break;
        S.VaultDrive=S.VaultPlan.Drive;
        FVector Aim=Stop+Face*(105.*S.VaultDrive);
        const float Seconds=!Over?1.26f:S.FastVault()?.93f-.21f*S.VaultDrive:
            1.475f-.115f*S.VaultDrive;
        if(HasFloor(S,Aim) && !Occupied(S,Aim,31) &&
            Begin(S,Mode::Vault,Aim,Seconds*S.VaultPlan.DurationScale))
        {
            S.Effort.Vault();
            Accepted=true;
            S.SupportPhase=SupportNode::Load;
            S.ExitBrake=0;
            break;
        }
        // A failed arc can invalidate the preferred edge. Re-score the
        // remaining contacts before changing any pose or spending effort.
        if(S.TuckVault())S.VaultSample.AllowTuck=false;
        else if(S.SideVault())S.VaultSample.AllowSweep=false;
        else break;
        S.VaultPlan=Orra::PlanVault(S.VaultSample);
    }
    if(!Accepted){S.SupportPhase=SupportNode::Blocked;S.GripWall=-1;}
    if(Accepted)S.Remember(EMove::Jump,Face);
    return Accepted;
}

void Land(FOrraSim& S,float Speed)
{
    // The receiving step responds to the last flight velocity even if
    // the player releases or reverses input on contact.
    S.JumpArrival=S.SpringTime>0 && !S.Attached() && !S.WallSpring?
        FVector(S.Nell.Vel.X,S.Nell.Vel.Y,0):FVector::ZeroVector;
    S.StrideArrival=S.SpringTime>0 && S.AirTime>.11f && !S.WallSpring && !S.Attached()?
        Orra::ReceivingStride(float(S.Nell.Vel.Size2D())):0.f;
    S.VaultArrival=S.Traverse==Mode::Vault && S.VaultOver;
    // Count landings, never proximity checks, cancelled entries or retries.
    if(S.VaultArrival && S.TuckVault())S.FreeSweeps=0;
    else if(S.VaultArrival && S.SideVault() && S.VaultSample.LeftFree && S.VaultSample.RightFree)
        S.FreeSweeps=FMath::Min(S.FreeSweeps+1,Orra::SinglePassesBeforeTuck);
    if(S.Traverse==Mode::Vault)S.SupportPhase=SupportNode::Recover;
    S.WallSpring=false;
    S.StandFromLedge=S.Traverse==Mode::Climb && S.RailIndex<0?.67f:0.f;
    if(S.VaultArrival)S.Gait=(S.VaultPlan.LeftHand?2.f:1.f)*PI-.455f;
    // The short bound has its own receiving leg and follow-through. A
    // real drop below the take-off deck still uses ordinary fall recovery.
    const bool BoundCatch=S.Dash>0 && S.DodgeStyle==FOrraSim::EDodge::Step &&
        !S.Attached() && Speed<240.f;
    if(BoundCatch)
    {
        S.Landing=0.f;
        S.LandingSpeed=Speed;
    }
    else if(S.AirTime>.09f || S.Attached())
    {
        S.Landing=FOrraSim::YardLanding;
        if(Speed>200)S.Settle=FMath::Max(S.Settle,.125f);
        S.LandingSpeed=Speed;
        if(S.AirTime>.35f)S.Noise(S.Nell.Pos,630);
    }
    // Reserve a level runout before committing to the hand transfer.
    // A near wall or a second drop keeps the feet-first catch instead.
    const FVector ForwardArc=S.VaultArrival?S.Inward.GetSafeNormal2D():S.JumpArrival.GetSafeNormal2D();
    const float Align=FMath::Clamp(float(ForwardArc|S.LastTravel),0.f,1.f);
    bool CanRoll=S.DashJump && (ForwardArc|S.DodgeFacing)>.92388 && S.JumpArrival.Size2D()>380. &&
        S.Stun<=0 && !S.YardShieldHeld && !S.Attached();
    for(int Cm=10;CanRoll && Cm<=275;Cm+=5)
    {
        const FVector Point=S.Nell.Pos+ForwardArc*Cm;
        if(FMath::Abs(S.Ground(Point,2)-S.Nell.Pos.Z)>3. || S.YardBlocked(Point))CanRoll=false;
    }
    if(CanRoll)
    {
        S.DashRollStart=S.Nell.Pos;
        S.DashRollTime=0.f;
        S.GroundDrive=FVector::ZeroVector;
        S.Settle=FOrraSim::RollDuration;
        S.FacingRate=0;
    }
    if(S.AirTime>.09f || S.VaultArrival)
        S.Effort.Land(Speed,S.VaultArrival?float(S.TransferExit/S.TraverseDuration):float(S.Nell.Vel.Size2D()),Align,CanRoll);
    S.Traverse=Mode::Free;
    S.RailIndex=S.GripWall=-1;
    S.Nell.Grounded=true;
    S.AirTime=0;
    S.SpringTime=0;
    S.LandingBoot=0.f;
    S.LaunchPlanar=S.JumpIntent=FVector::ZeroVector;
    S.Nell.Vel.Z=0;
}

void Cling(FOrraSim& S,const FOrraInput& I,float Dt)
{
    auto& N=S.Nell;
    const FVector Prior=N.Pos;
    const FVector Across=RightOf(S.Inward);
    if(S.Traverse==Mode::Hang || S.Traverse==Mode::Ladder)
    {
        const bool Ladder=S.Traverse==Mode::Ladder;
        const bool Failed=S.GripCapacity()<S.GripDemand(Ladder);
        if(Failed || I.Use || S.Stun>0 || (Ladder && I.Jump))
        {
            S.Traverse=Mode::Free;
            S.ReleaseTime=.36f;
            S.RailIndex=S.GripWall=-1;
            N.Vel=-S.Inward*(I.Jump && !Failed?265.:82.)+Up*(I.Jump && !Failed?325.:-36.);
            return;
        }
        if(Ladder)
        {
            const auto& L=S.Ladders[S.RailIndex];
            const float Top=(L.Height-S.HangHeight)/Rung;
            const float Drive=FMath::Abs(I.ForwardAxis)>.13f?I.ForwardAxis:0;
            if(Drive==0)
            {
                // Hands and boots both make contact at integer phases. Finish
                // the pending step on release. For a critically damped spring
                // x+v/w approaches the selected rung monotonically.
                constexpr float Settle=20.f;
                const float Predicted=S.RailStep+S.RailSpeed/(Rung*Settle);
                const float Goal=FMath::Clamp(float(FMath::RoundToInt(Predicted)),0.f,Top);
                float Error=(S.RailStep-Goal)*Rung;
                FollowSpring(Error,S.RailSpeed,0.f,Settle,Dt);
                if(FMath::Abs(Error)<.015f && FMath::Abs(S.RailSpeed)<.18f)Error=S.RailSpeed=0;
                S.RailStep=Goal+Error/Rung;
            }
            else
            {
                const float LiftPower=FMath::SmoothStep(.16f,.94f,S.GripCapacity())*S.LegDrive();
                const float Pace=Drive>0 ? 86.f*LiftPower/(1+.08f*S.Fabric.Load()) : 86.f;
                const float Room=(Drive>0?Top-S.RailStep:S.RailStep)*Rung;
                const float Brake=FMath::Sqrt(750.f*Room);
                S.RailSpeed=FMath::Lerp(S.RailSpeed,Drive*Pace,1-FMath::Exp(-10.f*Dt));
                if(S.RailSpeed*Drive>0)S.RailSpeed=FMath::Clamp(S.RailSpeed,-Brake,Brake);
                S.RailStep+=Dt*S.RailSpeed/Rung;
            }
            S.RailStep=FMath::Clamp(S.RailStep,0.f,Top);
            if((S.RailStep>=Top && S.RailSpeed>0) || (S.RailStep<=0 && S.RailSpeed<0))S.RailSpeed=0;
            N.Pos=L.Bottom-S.Inward*RailOffset+Up*(S.RailStep*Rung);
            if(S.RailStep>=Top && Drive>0)
            {
                if(HasFloor(S,S.Grip+S.Inward*StepIn))Begin(S,Mode::Climb,S.Grip+S.Inward*StepIn,1.56f);
            }
            else if(S.RailStep<=0 && Drive<0)
            {
                FVector Back=L.Bottom-S.Inward*62.f;
                if(!HasFloor(S,Back))Back=N.Pos;
                Begin(S,Mode::Dismount,Back,.35f);
            }
        }
        else
        {
            if(I.ForwardAxis<.2f) S.ClimbArmed=true;
            const FVector Stand=S.Grip+S.Inward*StepIn;
            if((I.Jump || (S.ClimbArmed && I.ForwardAxis>.5f)) && HasFloor(S,Stand))
            {
                Begin(S,Mode::Climb,Stand,FOrraSim::FootSearch+FOrraSim::WallPress);
            }
            else
            {
                const auto& Box=S.Walls[S.GripWall].Bounds;
                const int Axis=FMath::Abs(S.Inward.X)>.5?1:0;
                S.SlideSpeed=FMath::Lerp(S.SlideSpeed,I.RightAxis*72.f*(1.f-.24f*S.Effort.Imbalance())*FMath::SmoothStep(.38f,.94f,S.GripCapacity()),1-FMath::Exp(-10.5f*Dt));
                FVector Next=S.Grip+Across*(Dt*S.SlideSpeed);
                Next[Axis]=FMath::Clamp(Next[Axis],Box.Min[Axis]+Radius,Box.Max[Axis]-Radius);
                // The hanging mass and grip cycle must both brake at the
                // last reachable handhold, even while input stays held.
                S.SlideSpeed=float(((Next-S.Grip)|Across)/FMath::Max(Dt,1.e-6f));
                if(S.YardBlocked(Hanger(S)+Next-S.Grip))S.SlideSpeed=0;
                else
                {
                    S.ShimmyDistance+=float((Next-S.Grip)|Across);
                    S.Grip=Next;
                    N.Pos=Hanger(S);
                }
            }
        }
    }
    else
    {
        if(S.Traverse==Mode::Vault)
        {
            // Before the support takes weight the action can be abandoned.
            // Beyond this point the occupied side and target stay committed.
            const float P=S.TraverseT;
            const bool Stable=S.Walls.IsValidIndex(S.GripWall) &&
                S.Walls[S.GripWall].Stability>=.45f && S.On(S.Walls[S.GripWall].Gate);
            const bool Lost= !Stable || Occupied(S,S.TraverseEnd,31) || !HasFloor(S,S.TraverseEnd);
            const bool Reverse=(I.Dir|S.Inward)<-.5;
            if(P<.075f && (Lost || Reverse))
            {
                S.Traverse=Mode::Free; S.GripWall=-1; S.SupportPhase=SupportNode::Blocked;
                S.Settle=.16f; N.Vel=FVector::ZeroVector; N.Grounded=true;
                return;
            }
            if(Lost || Reverse)S.ExitBrake=1;
            S.SupportPhase=P<.16f?SupportNode::Load:P<.52f?SupportNode::Plant:
                P<.76f?SupportNode::Clear:SupportNode::Receive;
        }
        S.TraverseT=FMath::Min(1.f,S.TraverseT+Dt/S.TraverseDuration);
        N.Pos=Path(S,S.TraverseT);
        const float TimeToFace=S.Traverse==Mode::Catch?.20f:S.Traverse==Mode::Descend?.22f*S.TraverseDuration:.34f;
        N.Yaw=Orra::Turn(S.TraverseYaw,float(S.Inward.Rotation().Yaw),Ease(0,TimeToFace,S.TraverseT*S.TraverseDuration));
        if(S.TraverseT>=1)
        {
            N.Pos=S.TraverseEnd;
            if(S.Traverse==Mode::Catch || S.Traverse==Mode::Mount || S.Traverse==Mode::Descend)
                S.Traverse=S.RailIndex>=0 ? Mode::Ladder : Mode::Hang;
            else if(S.Traverse==Mode::Vault && S.VaultOver)
            {
                const double Drop=S.Grip.Z+10.+11.*S.VaultDrive-N.Pos.Z;
                Land(S,S.FastVault()?float(4.*(S.Grip.Z-25.-N.Pos.Z)/S.TraverseDuration):
                    float(2.*Drop/((.38-.073*S.VaultDrive)*S.TraverseDuration)));
            }
            else Land(S,S.Traverse==Mode::Vault?225.f:115.f);
        }
    }
    N.Vel=S.Attached()?(N.Pos-Prior)/Dt:S.Inward*(S.TransferExit/S.TraverseDuration);
    if(!S.Attached() && S.VaultArrival)
    {
        S.Settle+=.12f*S.ExitBrake+.12f*(1.f-S.VaultSample.LandingGrip);
        if(S.VaultSample.Load>0)S.Effort.Carry(.03f*S.VaultSample.Load);
    }
    S.MoveDrive*=FMath::Exp(-Dt*14);
    S.TurnDrive*=FMath::Exp(-Dt*14);
}

// Integrate a smooth acceleration, a short drive and a longer arrest. The
// distance over each fixed update is the difference of two integrals.
float Push(float T)
{
    const float U=FMath::Clamp(T,0.f,1.f);
    constexpr float Rise=.22f, Brake=.51f;
    auto Area=[](float X){return X*X*X*(1-.5f*X);};
    constexpr float Total=1-.5f*(Rise+Brake);
    if(U<Rise)return Rise*Area(U/Rise)/Total;
    if(U>1-Brake)return 1-Brake*Area((1-U)/Brake)/Total;
    return (U-Rise*.5f)/Total;
}

void SideMove(FOrraSim& S,const FVector& Displacement)
{
    auto& N=S.Nell;
    const int Steps=FMath::Max(1,FMath::CeilToInt(Displacement.Size2D()/8.));
    for(int J=0;J<Steps;++J)
    for(int Axis=0;Axis<2;++Axis)
    {
        const double Step=Displacement[Axis]/Steps;
        if(FMath::Abs(Step)<1.e-8) continue;
        FVector End=N.Pos;
        End[Axis]+=Step;
        if(!S.YardBlocked(End)){N.Pos=End;continue;}
        // Stop at the first tangent, preserving tangential travel.
        double A=0,B=1;
        for(int K=0;K<13;++K)
        {
            const double U=.5*(A+B);
            if(S.YardBlocked(FMath::Lerp(N.Pos,End,U)))B=U;
            else A=U;
        }
        N.Pos[Axis]+=Step*A;
        N.Vel[Axis]=0;
        S.GroundDrive[Axis]=0;
        S.Recoil[Axis]=0;
    }
}

void Vertical(FOrraSim& S,float Dt)
{
    auto& N=S.Nell;
    const float Floor=S.Ground(N.Pos,.25f);
    if(N.Grounded && FMath::Abs(Floor-N.Pos.Z)<.5f)
    {
        N.Pos.Z=Floor;
        N.Vel.Z=0;
        return;
    }
    N.Grounded=false;
    S.AirTime+=Dt;
    constexpr float Gravity=FOrraSim::YardGravity;
    const double Desired=N.Pos.Z+Dt*(N.Vel.Z-.5*Gravity*Dt);
    N.Vel.Z-=Gravity*Dt;
    if(N.Vel.Z<=0 && Desired<=Floor)
    {
        N.Pos.Z=Floor;
        Land(S,float(-N.Vel.Z));
        return;
    }
    if(N.Vel.Z<=0)
    {
        N.Pos.Z=Desired;
        // As the planted centre leaves a deck, gravity rolls the lower
        // hemisphere clear of the edge instead of suspending it in space.
        for(const auto& W:S.Walls)
        {
            const auto& Box=W.Bounds;
            if(!S.On(W.Gate) || !Intersects(Box,N.Pos,Radius,Height))continue;
            const FVector Out=(N.Pos-Box.GetClosestPointTo(N.Pos)).GetSafeNormal2D();
            const double Offset=FMath::Max(0.,N.Pos.Z+Radius-Box.Max.Z);
            const double Required=FMath::Sqrt(FMath::Max(0.,Radius*Radius-Offset*Offset));
            const double Gap=FVector::Dist2D(N.Pos,Box.GetClosestPointTo(N.Pos));
            N.Pos+=Out*(Required-Gap+.001);
        }
        return;
    }
    FVector End=N.Pos;
    End.Z=Desired;
    if(!S.YardBlocked(End)){N.Pos=End;return;}
    double A=0,B=1;
    for(int I=0;I<12;++I)
    {
        const double U=.5*(A+B);
        if(S.YardBlocked(FMath::Lerp(N.Pos,End,U)))B=U;
        else A=U;
    }
    N.Pos=FMath::Lerp(N.Pos,End,A);
    N.Vel.Z=0;
}
}

float FOrraSim::DodgeFraction(float U) const
{
    // Analytic displacement shared with the contact targets. The shorter
    // step opens low, crosses, then decelerates into its supporting foot.
    const float T=FMath::Clamp(U,0.f,1.f);
    if(DodgeStyle==EDodge::Roll)return OrraTraversal::Push(T);
    if(DodgeStyle==EDodge::Burst)
        return .47f*FMath::SmoothStep(0.f,.61f,T)+.53f*FMath::SmoothStep(.39f,1.f,T);
    return float(Orra::FShortBound::Travel(T));
}

bool FOrraSim::YardBlocked(FVector Foot,float R,float H) const
{
    for(const auto& W:Walls)
        if(On(W.Gate) && OrraTraversal::Intersects(W.Bounds,Foot,R,H))return true;
    return false;
}

void FOrraSim::YardMove(const FOrraInput& I,float Dt)
{
    if(Dt<=0)return;
    const FVector From=Nell.Pos;
    const float PreviousSlide=SlideSpeed;
    PlanAge+=Dt;
    SinceTurn+=Dt;
    LastTravel=I.Dir.GetSafeNormal2D();
    if(!LastTravel.IsNearlyZero() && (TurnBasis.IsNearlyZero() || (TurnBasis|LastTravel)<.76))
    {
        if(!TurnBasis.IsNearlyZero())SinceTurn=0;
        TurnBasis=LastTravel;
    }
    const bool InWater=Yard && Nell.Pos.Y< -1360 && Nell.Pos.X>=-800 && Nell.Pos.X<=300 && Nell.Pos.Z<6;
    const bool Gallery=Yard && OrraFanlight::Enabled();
    const float Rain=Gallery && Wet(Nell.Pos+FVector(0,0,145))?RainStrength():0.f;
    const float Damp=Gallery?OrraFanlight::Damp():0.f;
    const float Exposure=I.Soak?1.f:Rain;
    SurfaceFilm=FMath::Clamp(SurfaceFilm+Dt*(Exposure>0?.9f*Exposure:-.045f),0.f,1.f);
    BootWater=FMath::Clamp(BootWater+Dt*((InWater || I.Soak)?1.7f:Rain>0?.74f*Rain:-.09f),0.f,1.f);
    BootWater=FMath::Max(BootWater,Damp);
    if(!Attached() && PlanAge>.25f && Landing<=0)SupportPhase=ESupport::None;
    StandFromLedge=FMath::Max(0.f,StandFromLedge-Dt*(I.Dir.IsNearlyZero()?1.f:1.46f));
    const float Heading=Nell.Yaw;
    YardTravel(I,Dt);
    if(Traverse==ETraverse::Hang || (Traverse==ETraverse::Climb && RailIndex<0))
    {
        // Suspended mass lags a change in grip velocity. Keep the swing
        // through the stop or reversal and damp it as the feet brace.
        const bool Sliding=Traverse==ETraverse::Hang;
        const float Intent=Sliding && !FMath::IsNearlyZero(SlideSpeed)?FMath::Clamp(I.RightAxis,-1.f,1.f):0;
        HangLook+=(Intent-HangLook)*(1-FMath::Exp(-Dt*(Intent!=0?15.f:7.f)));
        const float Delta=Sliding?SlideSpeed-PreviousSlide:-PreviousSlide;
        HangVelocity-=.87f*Delta;
        HangVelocity-=Dt*(77.f*HangLag+(Sliding?6.8f:13.f)*HangVelocity);
        HangLag=FMath::Clamp(HangLag+Dt*HangVelocity,-11.f,11.f);
    }
    // Predict the next supporting deck before the feet pass the edge.
    // Only count a candidate if the descending arc actually crosses it.
    LandingIn=1;
    if(!Nell.Grounded && !Attached() && Nell.Vel.Z<0)
    {
        const FVector V(Nell.Vel.X,Nell.Vel.Y,0);
        for(int Probe=0;Probe<=6;Probe++)
        {
            const float Z=Ground(Nell.Pos+V*(Probe*.04f),.25f);
            const double Speed=-Nell.Vel.Z;
            const float Until=float((FMath::Sqrt(Speed*Speed+2*YardGravity*FMath::Max(0.,Nell.Pos.Z-Z))-Speed)/YardGravity);
            if(Until<=.24f && FMath::Abs(Ground(Nell.Pos+V*Until,.25f)-Z)<.5f)
                LandingIn=FMath::Min(LandingIn,Until);
        }
    }
    // Bring the lead leg forward during flight. Start the next stride
    // with that boot accepting weight, even if the rear boot launched.
    if(Nell.Grounded || Attached() || SpringTime<=0.f)LandingBoot=0.f;
    if(!Nell.Grounded && !Attached() && AirTime>.11f && SpringTime>0 && Nell.Vel.Size2D()>65.)
    {
        const FVector Direction=Orra::Forward(Nell.Yaw);
        const float Side=float(Nell.Vel.GetSafeNormal2D()|OrraTraversal::RightOf(Direction));
        const Orra::FYardStride Cycle(Nell.Vel,Direction,StrideCrouch);
        // The free knee is already on its way through on a running
        // takeoff. Carry it to the predicted first plant on the far side.
        if(RunningLead!=0.f && LandingIn<=Orra::ReceiveStart)LandingBoot=RunningLead;
        const float Lead=RunningLead!=0.f?Orra::ContactPhase(Side,Cycle,RunningLead):
            Orra::TrackContact(Side,Cycle,LandingIn,LandingBoot);
        Gait=Orra::AdvanceLandingPhase(Gait,Lead,LandingIn,Dt);
    }
    const bool Apron=Yard && Nell.Pos.Y< -1360 && Nell.Pos.X>=-800 && Nell.Pos.X<=300 && Nell.Pos.Z<6;
    const FVector Actual=(Nell.Pos-From)/Dt;
    const float Air=float((Breeze(Nell.Pos+FVector(0,0,50))-Actual).Size());
    const float FabricMotion=FMath::Min(1.f,float(Actual.Size2D()/540.+FMath::Max(0.,Actual.Z)/140.));
    Fabric.Step(Dt,Exposure,Apron?1.f:Damp,Air,FabricMotion);
    OrraTraversal::IntegrateHem(*this,From,Heading,Dt);
    if(Nell.Pos.Z< -950){if(Yard)YardReset();else Return();}
}

void FOrraSim::YardTravel(const FOrraInput& I,float Dt)
{
    using namespace OrraTraversal;
    // These transfers bypass GroundVelocity. Let the stance springs unload
    // on the simulation clock. An airborne catch below has already stepped.
    auto AttachedStep=[&]()
    {
        if(!SupportForce.Stance.IsEmpty())SupportForce.Capacity(0.,0.,false,Dt);
        Cling(*this,I,Dt);
    };
    if(Attached()){AttachedStep();return;}
    auto& N=Nell;
    ReleaseTime=FMath::Max(0.f,ReleaseTime-Dt);
    if(DashRollTime>=0.f)
    {
        DashRollTime+=Dt;
        if(DashRollTime<RollDuration-1.e-5f && Stun<=0 && N.Grounded)
        {
            const FVector Arc=JumpArrival.GetSafeNormal2D();
            const float Exit=(I.Dir|Arc)>.5?430.f:100.f;
            const float Enter=FMath::Lerp(float(JumpArrival.Size2D()),290.f,Ease(0,.16f,DashRollTime));
            N.Vel=Arc*FMath::Lerp(Enter,Exit,Ease(.48f,RollDuration,DashRollTime));
            SideMove(*this,N.Vel*Dt);
            Vertical(*this,Dt);
            EvadeQueue=JumpRequest=FootBuffer=0;
            if(!SupportForce.Stance.IsEmpty())SupportForce.Capacity(0.,N.Vel.Size2D(),true,Dt);
            if(N.Grounded && (N.Vel|Arc)>5.)return;
        }
        DashRollTime=-1.f;
        DashJump=false;
        DashDrive=FVector::ZeroVector;
    }
    JumpRequest=(I.Jump && SpringLeft<=0)?.145f:FMath::Max(0.f,JumpRequest-Dt);
    GraceLeft=N.Grounded?.09f:FMath::Max(0.f,GraceLeft-Dt);
    if(DashJump && ((SpringTime<=0 && Landing<=0) || Dash>0 || Strike>0 || Stun>0 || Drink>0))
    {
        DashJump=false;
        DashDrive=FVector::ZeroVector;
    }
    // Battle has already checked effort, selected the dodge and latched
    // its heading. A tap can coincide with commitment or arrive mid-burst.
    // Consume the remaining travel once, without granting another evade.
    const bool LinkDash=I.Jump && N.Grounded && DashRun && Dash>0 && DodgeTime>0 &&
        DodgeStyle==EDodge::Burst && (SlipDir|DodgeFacing)>.92388 &&
        Strike<=0 && Stun<=0 && Drink<=0 && SpringLeft<=0;
    if(LinkDash)
    {
        Dash=Settle=EvadeQueue=FootBuffer=0;
        DashRun=false;
        IFrames=0;
        JumpRequest=.145f;
    }
    const FVector Travel=(LinkDash || (DashJump && SpringTime>0))?SlipDir:I.Dir.IsNearlyZero()?Orra::Forward(N.Yaw):I.Dir.GetSafeNormal2D();
    const bool Able=Dash<=0 && Settle<=0 && Strike<=0 && Stun<=0 && Drink<=0;
    if(!Able && SpringLeft>0)
    {
        SpringLeft=SpringTime=0;
        JumpIntent=FVector::ZeroVector;
    }
    if(Yard && Able && SpringLeft<=0 && N.Grounded && I.Use && (RailEntry(*this) || FindLip(*this,Travel,Request::Lower)))
    {
        AttachedStep();
        return;
    }
    if(Yard && Able && N.Grounded && JumpRequest<=0 && SpringLeft<=0 && Landing<=0 && !LastTravel.IsNearlyZero())
        FindLip(*this,Travel,Request::Assess);
    if(Able && JumpRequest>0 && GraceLeft>0)
    {
        if(Yard && N.Grounded && FindLip(*this,Travel,Request::Vault))
        {
            AttachedStep();
            return;
        }
        if(PlanAge==0 && SupportPhase==SupportNode::Blocked)
        {
            JumpRequest=0;
            Settle=FMath::Max(Settle,.10f);
            N.Vel*=.5;
            return;
        }
        // The last support step of a run starts with momentum already
        // available. A standing jump must build it from a quiet stance.
        const float ApproachSpeed=float(N.Vel.Size2D());
        RestLaunch=N.Grounded?1.f-Ease(12.f,100.f,ApproachSpeed):0.f;
        JumpIntent=ApproachSpeed<12 && N.Grounded ? I.Dir.GetClampedToMaxSize(1) : FVector::ZeroVector;
        // A rising wall gives room for a longer loading step. Probe
        // above the low timber so a running gap keeps its own timing.
        WallSpring=false;
        double Nearest=398.;
        if(Yard)for(const auto& W:Walls)
        {
            if(!On(W.Gate))continue;
            const FBox& B=W.Bounds;
            const double High=B.Max.Z-N.Pos.Z;
            if(High<145. || High>250.)continue;
            for(int Axis=0;Axis<2;Axis++)
            {
                if(FMath::Abs(Travel[Axis])<.67)continue;
                const double Plane=Travel[Axis]>0?B.Min[Axis]:B.Max[Axis];
                const double Distance=(Plane-N.Pos[Axis])/Travel[Axis];
                if(Distance<0. || Distance>Nearest)continue;
                FVector Aim=N.Pos+Travel*Distance;
                if(Aim[1-Axis]<B.Min[1-Axis]+Radius || Aim[1-Axis]>B.Max[1-Axis]-Radius)continue;
                WallFace=FVector::ZeroVector;
                WallFace[Axis]=Travel[Axis]>0?1.:-1.;
                Aim.Z=B.Max.Z;
                WallSight=Aim;
                WallSpring=true;
                Nearest=Distance;
            }
        }
        DashJump=LinkDash && !WallSpring;
        // Ground recruitment builds the horizontal impulse. Preserve the
        // burden sampled at dash commitment, including wet costume load.
        DashDrive=DashJump?SlipDir*BurstSpeed():FVector::ZeroVector;
        if(DashJump)
        {
            RestLaunch=0;
            JumpIntent=FVector::ZeroVector;
        }
        // Budget support for the velocity change, including braking a
        // sideways or reverse entry. A short edge can still cut it off.
        const float Support=DashJump?FMath::Max(.245f,.1f+float((DashDrive-N.Vel).Size2D())/1230.f):
            FMath::Lerp(YardGather,.48f,Ease(0,180,ApproachSpeed))
            -(.48f-(WallSpring?.396f:YardRunningSupport))*Ease(180,490,ApproachSpeed);
        SpringTime=N.Grounded?Support:Dt;
        // Reserve only real ground. Check the takeoff line up front so
        // the whole gather can still be played when close to a drop.
        if(N.Grounded && (DashJump || ApproachSpeed>90))
        {
            FVector Ahead=N.Pos,ForecastDrive=GroundDrive,ForecastVelocity(N.Vel.X,N.Vel.Y,0);
            auto ForecastSupport=SupportForce;
            const bool Running=DashJump || (I.Sprint && !N.Block && !I.Sneak && I.Dir.SizeSquared2D()>.01);
            const FVector Goal=DashJump?DashDrive:I.Dir*(N.Block?128.f:I.Sneak?100.f:Running?FMath::Lerp(Orra::YardWalkSpeed,540.f,SprintFraction()):Orra::YardWalkSpeed);
            for(int Step=1;Step*Dt<Support;++Step)
            {
                ForecastVelocity=GroundVelocity(ForecastVelocity,Goal,ForecastDrive,Running,false,HemTension,Fabric.WaterKg(),Dt,ForecastSupport);
                Ahead+=ForecastVelocity*Dt;
                if(Ground(Ahead,2)<N.Pos.Z-4){SpringTime=Step*Dt;break;}
            }
        }
        RunningLead=0.f;
        const FVector HeadingForward=Orra::Forward(N.Yaw);
        if(DashJump || (N.Grounded && !WallSpring && ApproachSpeed>205.f && (N.Vel.GetSafeNormal2D()|HeadingForward)>.89))
        {
            // Push with the boot that is coming forward or newly down near
            // maximum load. The other has just pushed and swings through as
            // the leading knee. A boot past the middle of its support has
            // left the floor behind her by the release and would have to be
            // put back under the hip for a second push. The remaining
            // interval may have been shortened by an edge.
            const Orra::FYardStride ApproachCycle(N.Vel,HeadingForward,StrideCrouch);
            const float LoadedAt=FMath::Max(0.f,SpringTime-.105f);
            const float Advance=ApproachSpeed*LoadedAt*ApproachCycle.Rate/(1.f-.08f*HemTension);
            RunningLead=FMath::Sin(Gait+Advance)<=0.f?-1.f:1.f;
        }
        SpringLeft=SpringTime;
        JumpRequest=0;
    }
    // Gather during the last support step. Let momentum carry a jump
    // through the edge instead of hovering to finish the bend.
    if(SpringLeft>0)
    {
        if(!I.Dir.IsNearlyZero() && !JumpIntent.IsNearlyZero())JumpIntent=I.Dir;
        SpringLeft=FMath::Max(0.f,SpringLeft-Dt);
        if(!N.Grounded || Ground(N.Pos+N.Vel*Dt,2)<N.Pos.Z-4)SpringLeft=0;
        if(SpringLeft==0)
        {
            N.Grounded=false;
            LaunchPlanar=FVector(N.Vel.X,N.Vel.Y,0);
            if(DashJump && ((LaunchPlanar|SlipDir)<380. || (LaunchPlanar.GetSafeNormal2D()|DodgeFacing)<=.92388))
            {
                // Off an early edge there may be too little runway to
                // redirect. Present the takeoff that actually happened.
                DashJump=false;
                DashDrive=FVector::ZeroVector;
                RunningLead=0.f;
            }
            LandingBoot=0.f;
            JumpIntent=FVector::ZeroVector;
            // A long running jump has a larger game clearance envelope.
            const double Launch=FMath::Lerp(355.,515.,FMath::SmoothStep(135.,490.,N.Vel.Size2D()));
            // Project the actual impulse onto Nell's facing at release.
            // Retain forward gap clearance. Bank and retreat use a lower arc.
            const double FacingDot=FMath::Clamp(LaunchPlanar.GetSafeNormal2D()|Orra::Forward(N.Yaw),-1.,1.);
            const double RearLoad=FMath::Max(0.,-FacingDot);
            const double TravelBias=WallSpring?0.:FMath::SmoothStep(12.,180.,LaunchPlanar.Size2D())*
                (.082*RearLoad*RearLoad+.048*(1.-FacingDot*FacingDot));
            N.Vel.Z=Launch*JumpFraction()*(1.-TravelBias)/FMath::Sqrt(1.f+Fabric.WaterKg()/MovingKg);
            Effort.Jump(DashJump);
            GraceLeft=JumpRequest=Landing=0;
            Noise(N.Pos,320);
            Remember(EMove::Jump,Travel);
        }
    }
    const FVector Old=N.Pos;
    const FVector Before(N.Vel.X,N.Vel.Y,0);
    const bool LongPush=DashJump && SpringTime>0;
    N.Sneak=I.Sneak && N.Grounded && !LongPush && !DashRun;
    const bool Sprint=DashRun || LongPush || (I.Sprint && !N.Block && !N.Sneak && I.Dir.SizeSquared2D()>.01);
    const float Speed=N.Block?128.f:N.Sneak?100.f:Sprint?FMath::Lerp(Orra::YardWalkSpeed,540.f,SprintFraction()):Orra::YardWalkSpeed;
    const bool Arrest=VaultArrival && Landing>0 && ExitBrake>0;
    // A flick from stillness releases through the last support interval.
    // With no continuing input it has walking range, never sprint range.
    const bool Flick=SpringLeft>0 && SpringLeft<.24f && I.Dir.IsNearlyZero();
    // Keep a two-foot gather supported even when the stick stays down.
    // GroundVelocity builds momentum during extension, as on a tap.
    const float Stance=SpringLeft>0 && !WallSpring?RestLaunch*Ease(.23f,.28f,SpringLeft):0.f;
    const FVector RequestDir=(Flick?JumpIntent:I.Dir)*(1.f-Stance);
    const FVector Wish=DashRun?SlipDir*BurstSpeed():LongPush?(N.Grounded?DashDrive:Before):
        Arrest?FVector::ZeroVector:RequestDir*(Speed*(Stun>0?0.f:Strike>0?.28f:1.f));
    const bool Brake=Wish.IsNearlyZero() || (Wish|Before)<0;
    // Reaction is bounded by available traction. Never shorten a committed
    // transfer, extend the stop on input release or change airborne momentum.
    const float Load=N.Grounded && (Dash<=0 || DashRun) ? HemTension : 0.f;
    // Build propulsive force over the first support interval. On reversal,
    // shed the old drive before the opposite foot carries the new direction.
    FVector V=Before;
    // Sprint, dash, a jump, guard and a marked opponent keep their quick
    // response. Releasing a sprint must also stop as hard as before, so
    // only a walk that is already unhurried may brake gently.
    const bool Marked=Enemies.IsValidIndex(Target) && Enemies[Target].HP>0;
    const bool OnFoot=N.Grounded && (Dash<=0 || DashRun);
    const bool Calm=OnFoot && !Sprint && !N.Block && !I.Guard && Parry<=0 && !Marked && Strike<=0 && Stun<=0 &&
        !Arrest && SpringLeft<=0;
    if(!Calm || Before.Size2D()>Orra::YardWalkSpeed+32.)
    {
        Strolling=false;
        StartBoot=0.f;
    }
    else if(!Brake || Before.Size2D()<3.)Strolling=true;
    const bool Resting=N.Grounded && Wish.IsNearlyZero() && Before.Size2D()<2.;
    if(Strolling && !Brake && Before.Size2D()<3. && StillFor>=.3f)
    {
        // The stride has finished. Stand on one boot and take the first
        // step with the other. The right boot leads only a clear step to
        // the right. The captured stance already rests on the right hip.
        const FVector Local=Orra::Forward(N.Yaw+90.f);
        StartBoot=(Wish.GetSafeNormal2D()|Local)>.5?-1.f:1.f;
        Gait=StartGait=(StartBoot>0?PI:0.f)+Orra::StartStance;
        GaitDebt=0.f;
    }
    StillFor=Resting?StillFor+Dt:0.f;
    if(OnFoot)
    {
        V=GroundVelocity(Before,Wish,GroundDrive,Sprint,Strolling,Load,Fabric.WaterKg(),Dt,SupportForce);
    }
    else
    {
        const double Accel=!LaunchPlanar.IsNearlyZero()?(Wish.IsNearlyZero()?48.:Brake?290.:395.):(Brake?370.:1090.);
        GroundDrive=FVector::ZeroVector;
        SupportForce.Capacity(0.,Before.Size2D(),false,Dt);
        V+=(Wish-Before).GetClampedToMaxSize(Accel*Dt);
    }
    float VerticalDt=Dt;
    if(Dash>0 && DodgeTime>0 && !DashRun)
    {
        const float T=1-Dash/DodgeTime;
        if(DodgeStyle==EDodge::Step)
        {
            // Step() has already decremented Dash. Integrate up to the pose
            // being displayed and split the simulation tick at toe-off.
            const float Previous=T-Dt/DodgeTime;
            V=SlipDir*(DodgeRange*(DodgeFraction(T)-DodgeFraction(Previous))/Dt);
            constexpr float Release=Orra::FShortBound::Release;
            if(N.Grounded && Previous<Release && T>=Release)
            {
                const double Flight=DodgeTime*(Orra::FShortBound::Catch-Release);
                N.Grounded=false;
                N.Vel.Z=.5*YardGravity*Flight;
                VerticalDt=FMath::Clamp((T-Release)*DodgeTime,0.f,Dt);
                AirTime=Landing=GraceLeft=JumpRequest=LandingBoot=0.f;
                SpringTime=0.f;
                LaunchPlanar=JumpIntent=FVector::ZeroVector;
            }
        }
        else V=SlipDir*(DodgeRange*(DodgeFraction(T+Dt/DodgeTime)-DodgeFraction(T))/Dt);
    }
    if(Stun<=0 && Strike<=0)
    {
        const bool Locked=Enemies.IsValidIndex(Target) && Enemies[Target].HP>0;
        const FVector Face=Dash>0 || LongPush?DodgeFacing:Locked?(Enemies[Target].Pos-N.Pos):N.Block||I.Strafe?Orra::Forward(I.Yaw):Wish;
        if(Face.SizeSquared2D()>.1)
        {
            const float Error=FMath::FindDeltaAngleDegrees(N.Yaw,float(Face.Rotation().Yaw));
            const float Limit=Dash>0?780.f:Sprint?412.f:472.f;
            const float Rate=FMath::Clamp(Error*9.f,-Limit,Limit)*(1-.16f*Load);
            FacingRate=FMath::Lerp(FacingRate,Rate,1-FMath::Exp(-Dt*19.f));
            if(FMath::Abs(Error)<=FMath::Abs(FacingRate*Dt) && FacingRate*Error>=0)
            {
                N.Yaw=FRotator::NormalizeAxis(N.Yaw+Error);
                FacingRate=0;
            }
            else N.Yaw=FRotator::NormalizeAxis(N.Yaw+FacingRate*Dt);
        }
        else
        {
            FacingRate*=FMath::Exp(-Dt*23.f);
            N.Yaw=FRotator::NormalizeAxis(N.Yaw+FacingRate*Dt);
        }
    }
    else FacingRate=0;
    N.Vel.X=V.X;
    N.Vel.Y=V.Y;
    FVector Shift=V*Dt+Recoil*((1-FMath::Exp(-Dt*10.f))*.1f);
    Recoil*=FMath::Exp(-Dt*10.f);
    if(Strike>0 && StrikeTime>0 && !StrikeDone && N.Grounded)
    {
        const float U=1-Strike/StrikeTime;
        auto Lunge=[&](float Stage){
            return StrikeHeavy ? 58.f*Ease(.18f,.53f,Stage):(Combo==2?36.f:22.f)*Ease(.04f,.34f,Stage);
        };
        const FVector Advance=TargetDir*(AttackTravel*(Lunge(U)-Lunge(U-Dt/StrikeTime)));
        if(FMath::Abs(Ground(N.Pos+Shift+Advance,4)-N.Pos.Z)<5)Shift+=Advance;
    }
    SideMove(*this,Shift);
    Vertical(*this,VerticalDt);
    if(Yard && !N.Grounded && Able && ReleaseTime<=0 && !I.Dir.IsNearlyZero() &&
       FindLip(*this,Travel,Request::Reach))
    {
        // SideMove and Vertical have consumed this tick. FindLip records
        // that endpoint and the incoming velocity. Start loading the grip
        // on the next tick, without a second advance of the body here.
        return;
    }
    const FVector Momentum=(FVector(N.Vel.X,N.Vel.Y,0)-Before)/Dt;
    const auto Drive=[&](float Current,float Heading){
        const float Value=FMath::Clamp(float((Momentum|Orra::Forward(Heading))*.0005),-1.f,1.f);
        return FMath::Lerp(Current,Value,1-FMath::Exp(-12.f*Dt));
    };
    MoveDrive=Drive(MoveDrive,N.Yaw);
    TurnDrive=Drive(TurnDrive,N.Yaw+90.f);
    if(N.Grounded)
    {
        const float Distance=float(FVector::Dist2D(Old,N.Pos));
        StrideCrouch+=((N.Sneak?1.f:0.f)-StrideCrouch)*(1.f-FMath::Exp(-Dt*14.f));
        const Orra::FYardStride Cycle(N.Vel,Orra::Forward(N.Yaw),StrideCrouch);
        const float Rate=Cycle.Rate/(1-.08f*Load);
        // Do not drive a ghost run cycle under a committed action.
        if((Dash<=0 || DashRun) && Strike<=0)
        {
            Gait+=Distance*Rate;
            // A short first step is made up a little faster than the ground
            // passes, with no jump in the stride.
            const float Repaid=FMath::Min(GaitDebt,Orra::FFirstStep::Repay*Distance*Rate);
            Gait+=Repaid;
            GaitDebt-=Repaid;
        }
        // The first step from rest ends when its boot lands.
        if(StartBoot!=0.f && Gait-StartGait>=PI-Cycle.Span*Cycle.Rate-Orra::StartStance)
        {
            StartBoot=0.f;
            GaitDebt=(1.f-Orra::FFirstStep::Reach)*Cycle.Span*Cycle.Rate;
        }
        if(Distance>Dt*40.f && StepTime<=0)
        {
            StepTime=FMath::Clamp(float(PI/(Rate*FMath::Max(N.Vel.Size2D(),double(Orra::YardWalkSpeed)))),.23f,.61f);
            Noise(N.Pos,N.Sneak?87:Sprint?960:388);
        }
    }
}
