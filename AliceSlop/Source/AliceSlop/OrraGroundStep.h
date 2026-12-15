#pragma once
#include "CoreMinimal.h"
#include "OrraWalkRelease.h"

namespace Orra
{
// Angular distance per cm. Half a rotation advances one step. Cadence
// landmarks are the split intervals in Gamma/Rapa, scaled to Nell's pace.
inline constexpr float YardWalkSpeed=118.f;
inline float YardStrideRate(float Speed)
{
    constexpr float Walk=PI/.585f;
    constexpr float Jog=PI/.42f;
    constexpr float Run=PI/.354f;
    if(Speed<=YardWalkSpeed)return Walk/YardWalkSpeed;
    const float Omega=Speed<304.f?FMath::Lerp(Walk,Jog,(Speed-YardWalkSpeed)/(304.f-YardWalkSpeed)):
        FMath::Lerp(Jog,Run,FMath::Min(1.f,(Speed-304.f)/236.f));
    return Omega/Speed;
}

// Largest change of ground speed for an unhurried walk, in cm/s². A walk
// from rest gains about a quarter of gravity, so the first boot lands before
// full pace. Steering at pace keeps the earlier authority. On release the
// leading boot brakes at up to a third of gravity and the body settles over
// it inside one step. Sprint, dash, guard and a marked opponent do not use
// this. Sources and the measured walker are in Nell-Movement.md.
inline double WalkDrive(double Speed,double Wanted,bool Brake)
{
    if(Brake)return FMath::Clamp(Speed*5.8,210.,340.);
    const double Short=Wanted>1.?(Wanted-Speed)/Wanted:0.;
    return FMath::Lerp(686.,230.,FMath::SmoothStep(.03,.15,Short));
}

// Ground an unhurried walk still covers once the stick is released, in cm,
// from the braking limits above and the closing rate of 16 per second that
// the ground response applies near its goal. The last step is placed from
// this before the root has stopped.
inline double WalkHalt(double Speed)
{
    constexpr double Hard=340.,Soft=210.,Gain=5.8,Close=16.;
    constexpr double Knee=Hard/Gain,Floor=Soft/Gain,Tail=Soft/Close;
    double Distance=(Speed<Tail?Speed:Tail)/Close;
    if(Speed>Tail)Distance+=((Speed<Floor?Speed*Speed:Floor*Floor)-Tail*Tail)/(2.*Soft);
    if(Speed>Floor)Distance+=((Speed<Knee?Speed:Knee)-Floor)/Gain;
    if(Speed>Knee)Distance+=(Speed*Speed-Knee*Knee)/(2.*Hard);
    return Distance;
}

// Stride phase at which a walk from rest begins, for the boot that stays
// down. Its heel is already a little behind the hip, which shortens the
// first step to about five sixths of the ones that follow.
inline constexpr float StartStance=.41f;

struct FYardStride
{
    float Rate,Span,Side,Retreat,Jog,Run,Low,TransferFraction;
    FYardStride(const FVector& Velocity,const FVector& Facing,float Crouch)
    {
        const float Speed=float(Velocity.Size2D());
        const FVector V=Velocity.GetSafeNormal2D();
        Low=FMath::Clamp(Crouch,0.f,1.f);
        const float Angle=FMath::Abs(float(V|FVector(-Facing.Y,Facing.X,0)));
        Side=FMath::SmoothStep(.15f,1.f,Angle);
        Retreat=FMath::SmoothStep(.03f,.95f,-float(V|Facing));
        Jog=FMath::SmoothStep(145.f,284.f,Speed);
        Run=FMath::SmoothStep(304.f,518.f,Speed);
        // A short closing step is quicker. Preserve each rate landmark in
        // each direction so crossing the jog range cannot reverse cadence.
        const float Gather=FMath::Lerp(1.f+.225f*Retreat+.31f*Low,1.98f+.1f*Low,Side);
        const float Fast=FMath::Lerp(1.f+.15f*Retreat+.13f*Low,1.43f+.14f*Low,Side);
        const float Entry=YardWalkSpeed*YardStrideRate(YardWalkSpeed);
        const float Omega=Speed*YardStrideRate(Speed);
        const float End=540.f*YardStrideRate(540.f);
        Rate=Speed<=YardWalkSpeed?YardStrideRate(Speed)*Gather:
            FMath::Lerp(Entry*Gather,End*Fast,(Omega-Entry)/(End-Entry))/Speed;
        // Distance each supporting foot can travel to either side of its
        // centre. At low speed share the ground through a heel/toe overlap.
        const float HalfAngle=1.728f+.10f*Low+.045f*Retreat;
        const float Forward=FMath::Lerp(39.f,29.f,Jog)-3.f*Run-6.f*Low-5.5f*Retreat;
        const float Lateral=19.75f-3.f*Run-1.4f*Low;
        Span=FMath::Min(HalfAngle/Rate,FMath::Lerp(Forward,Lateral,Side));
        // A normalized fraction alone can compress a lateral support
        // into a single sample. Give the pad time to deform, bounded
        // by the midpoint of even the shortest running contact.
        TransferFraction=FMath::Min(.5f,.055f*Speed/(2.f*Span));
    }
    float Profile(float Walk,float Trot,float Sprint,float Crouched) const
    {
        return FMath::Lerp(FMath::Lerp(FMath::Lerp(Walk,Trot,Jog),Sprint,Run),Crouched,Low);
    }
};

// +1 is the left boot, -1 the right. Pick the outside boot on a lateral
// jump, with a soft handover as the path veers from forward to the right.
inline float JumpLead(float Side)
{
    return 1.f-2.f*FMath::SmoothStep(.24f,.61f,Side);
}

inline float ReceivingStride(float Speed)
{
    return FMath::SmoothStep(105.f,240.f,Speed);
}

inline constexpr float ReceiveStart=.166f;

inline float ContactPhase(float Side,const FYardStride& Cycle,float Boot=0.f)
{
    // Start just inside stance. Leave room to track the planted foot
    // through impact without sending the shin past full extension.
    const float Lead=Boot==0.f?JumpLead(Side):Boot;
    return (Lead<0.f?PI:0.f)-.88f*Cycle.Span*Cycle.Rate;
}

// Keep steering the trajectory and adapting the span. Once the incoming
// foot starts to reach, turning across the lead threshold must not swap
// the two boots halfway through the final step.
inline float TrackContact(float Side,const FYardStride& Cycle,float Until,float& Boot)
{
    if(Boot==0.f && Until<=ReceiveStart)
        Boot=JumpLead(Side)<0.f?-1.f:1.f;
    return ContactPhase(Side,Cycle,Boot);
}

inline float AdvanceLandingPhase(float Phase,float Target,float Until,float Dt)
{
    if(Dt<=0.f)return Phase;
    const float Error=FMath::UnwindRadians(Target-Phase);
    const float Follow=1.f-FMath::Exp(-Dt*13.f);
    if(Until>ReceiveStart)return Phase+Error*Follow;
    // After commitment consume the remaining phase error in proportion
    // to time squared. The correction slows to zero at contact. Retain
    // the existing maximum rate even for a newly visible deck below us.
    const float Remaining=FMath::Max(0.f,Until);
    const float Close=1.f-FMath::Square(Remaining/(Remaining+Dt));
    const float Limit=PI*Follow;
    return Phase+FMath::Clamp(Error*FMath::Max(Follow,Close),-Limit,Limit);
}

inline float RunSupport(float SpringLeft,float Landing)
{
    const float Release=SpringLeft>0.f?FMath::SmoothStep(0.f,.16f,SpringLeft):1.f;
    return Release*(1.f-FMath::SmoothStep(.17f,.38f,Landing));
}

// At the end of the approach the last push replaces the ordinary
// unsupported interval between running steps. Use the same blend for
// pressure sensing and for the final world-space sole correction.
inline float StrideFlightWeight(float SpringLeft,float Landing)
{
    const float Handoff=SpringLeft>0.f?FMath::SmoothStep(.084f,.18f,SpringLeft):1.f;
    return RunSupport(SpringLeft,Landing)*Handoff;
}

// Relative to anatomical mid-stance. Keep a signed phase through zero.
// The swing segment runs from rear release to the next leading plant.
struct FGroundPhase
{
    float At,Support,Swing;
    bool Free;
    FGroundPhase(const FYardStride& G,float Phase)
    {
        const float Arc=G.Span*G.Rate;
        At=FMath::Fmod(Phase,2.f*PI);
        if(At<0)At+=2.f*PI;
        if(At>PI)At-=2.f*PI;
        Free=FMath::Abs(At)>Arc;
        Support=FMath::Clamp(.5f+.5f*At/Arc,0.f,1.f);
        Swing=Free?((At<0?At+2.f*PI:At)-Arc)/(2.f*PI-2.f*Arc):0.f;
    }
};

inline float RunClearance(float Phase,float Speed,const FYardStride& G)
{
    // Both feet leave the ground only inside the gap between support
    // intervals. Move the whole figure through a single flight parabola.
    const float HalfGap=.5f*PI-G.Rate*G.Span;
    if(Speed<1.f || HalfGap<=0.f)return 0.f;
    const float FromCentre=FMath::Abs(FMath::Fmod(FMath::Abs(Phase),PI)-.5f*PI);
    if(FromCentre>=HalfGap)return 0.f;
    const float HalfTime=HalfGap/(G.Rate*Speed);
    return FMath::Min(5.5f,490.f*HalfTime*HalfTime)*(1.f-FMath::Square(FromCentre/HalfGap))*(1.f-G.Low);
}

struct FGroundFoot
{
    float X=0,Y=0,Clearance=0,Pitch=0,Yaw=0,Roll=0,Toe=0,Load=0;
    float SwingWalk=0;
    bool Free=false;
    FGroundFoot(const FYardStride& G,float Phase,float Boot,float Along,float Across,float Drive,float Hem)
    {
        const FGroundPhase Clock(G,Phase);
        Free=Clock.Free;
        const float U=Clock.Swing, T=Clock.Support;
        const float Leading=FMath::Clamp(.5f-.5f*Boot*Across,0.f,1.f);
        const float Side=G.Side,Back=G.Retreat;
        // The planted track has unit world cancellation. The two ends of
        // swing inherit that same tangent. Clear the other ankle during pass.
        float Reach=-Clock.At/G.Rate;
        const float Centre=G.Profile(-2.4f,-4.f,-6.f,.8f)*(1.f-Back)*(1.f-Side);
        if(Free)
        {
            const float Distance=2.f*PI/G.Rate-2.f*G.Span;
            const float Gather=G.Profile(.108f,.16f,.16f,.12f);
            const float Brake=G.Profile(.17f,.134f,.106f,.14f);
            // Shorter overrun on the closing foot. C1 at reversal and
            // contact, including when a turn changes the length of stance.
            const float BackReach=G.Span+FMath::Min(8.f,Distance*Gather*.34f);
            const float FrontReach=G.Span+FMath::Min(6.f,Distance*Brake*.28f);
            if(U<Gather)
            {
                const float V=U/Gather;
                Reach=-FMath::Lerp(G.Span,BackReach,FMath::SmoothStep(0.f,1.f,V))-
                    Distance*Gather*V*FMath::Square(1.f-V);
            }
            else if(U>1.f-Brake)
            {
                const float V=(1.f-U)/Brake;
                Reach=FMath::Lerp(G.Span,FrontReach,FMath::SmoothStep(0.f,1.f,V))+
                    Distance*Brake*V*FMath::Square(1.f-V);
            }
            else Reach=FMath::Lerp(-BackReach,FrontReach,FMath::SmoothStep(Gather,1.f-Brake,U));
            // A walking heel moves with the pelvis as it leaves the floor.
            // Preserve the longer trailing arc for running and retreat.
            SwingWalk=FMath::SmoothStep(.82f,.99f,Along)*(1.f-G.Jog)*(1.f-G.Low);
            Reach=FMath::Lerp(Reach,FWalkRelease::Reach(U,G.Span,Distance),SwingWalk);
            // Two distinct accents. Fold the trailing shin, then clear
            // the ground as the knee opens into the next step.
            const float High=G.Profile(.36f,.30f,.275f,.48f);
            const float LowHeel=G.Profile(4.3f,13.f,24.f,3.8f);
            const float Peak=FMath::Lerp(LowHeel*(1.f-.43f*Back),
                G.Profile(4.2f,8.2f,12.f,3.4f)+Leading*1.9f,Side);
            const float Later=Peak*G.Profile(.63f,.42f,.38f,.69f);
            Clearance=Drive*(U<High?Peak*FMath::SmoothStep(0.f,High,U):
                U<.76f?FMath::Lerp(Peak,Later,FMath::SmoothStep(High,.76f,U)):
                Later*(1.f-FMath::SmoothStep(.76f,1.f,U)));
        }
        // Toe-first retreat, quieter loaded ankle under a crouched leg.
        const float Arrive=FMath::Lerp(FMath::Lerp(G.Profile(10.8f,5.f,-3.6f,4.f),
            G.Profile(-13.f,-16.f,-19.f,-7.f),Back),-4.f-5.f*Leading,Side);
        const float Depart=FMath::Lerp(FMath::Lerp(G.Profile(-27.5f,-28.f,-32.f,-14.f),
            G.Profile(5.f,-6.f,-13.f,2.8f),Back),-14.f+5.f*Leading,Side);
        const float Settled=FMath::Max(G.TransferFraction,G.Profile(.117f,.235f,.27f,.23f)+.16f*Back);
        const float Fold=G.Profile(-15.f,-26.f,-34.f,-9.f)*(1.f-.8f*Back-.18f*Side);
        const auto EdgeAt=[&](float Stance,float Ball)
        {
            return Boot*(-1.9f*(1.f-FMath::SmoothStep(0.f,FMath::Max(.24f,G.TransferFraction),Stance))+2.1f*Ball)-
                Across*Side*(1.6f-2.8f*FMath::SmoothStep(0.f,1.f,Stance));
        };
        if(Free)
        {
            Pitch=U<.24f?FMath::Lerp(Depart,Fold,FMath::SmoothStep(0.f,.24f,U)):
                 U<.52f?Fold*(1.f-FMath::SmoothStep(.24f,.52f,U)):
                 Arrive*FMath::SmoothStep(.54f,.94f,U);
            Toe=(1.f-FMath::SmoothStep(0.f,.25f,U))*(1.f-Back)+Back*FMath::SmoothStep(.76f,1.f,U);
            // Carry the departing edge clear, then present the receiving
            // edge before contact. The ball leads when travelling backward.
            Roll=EdgeAt(1.f,1.f-Back)*(1.f-FMath::SmoothStep(0.f,.25f,U))+
                EdgeAt(0.f,Back)*FMath::SmoothStep(.76f,1.f,U);
        }
        else
        {
            Pitch=Arrive*(1.f-FMath::SmoothStep(0.f,Settled,T))+
                Depart*FMath::SmoothStep(G.Profile(.47f,.34f,.29f,.57f),1.f,T);
            Toe=FMath::Lerp(FMath::SmoothStep(.46f,.94f,T),1.f-FMath::SmoothStep(.02f,.56f,T),Back);
            // Pad compression builds through double support. Walking has
            // two load peaks, running one shorter support interval. These
            // are normalized deformations, not measured forces.
            const float Handoff=FMath::Max(G.TransferFraction,FMath::Clamp(1.f-PI/(2.f*G.Span*G.Rate),.10f,.19f));
            const float Accept=FMath::SmoothStep(0.f,Handoff,T);
            const float Release=1.f-FMath::SmoothStep(1.f-Handoff,1.f,T);
            const float Mid=FMath::SmoothStep(.20f,.49f,T)*(1.f-FMath::SmoothStep(.49f,.80f,T));
            const float Running=FMath::SmoothStep(0.f,FMath::Max(.32f,Handoff),T)*
                (1.f-FMath::SmoothStep(FMath::Min(.55f,1.f-Handoff),1.f,T));
            const float Dip=.18f*(1.f-FMath::SmoothStep(.19f,.40f,Handoff));
            Load=FMath::Lerp(Accept*Release*(1.f-Dip*Mid),Running,G.Jog*(1.f-G.Low));
            Roll=EdgeAt(T,Toe);
        }
        const float Round=Free?FMath::Square(FMath::Sin(PI*U)):0.f;
        // The leading leg opens and the trailing one gathers. Keep each
        // boot on its own side, even through the fastest returning sweep.
        const float Track=G.Profile(5.35f,6.1f,6.9f,10.4f)+Side*3.9f+1.2f*Back;
        const float Delta=Across*Reach;
        const float Span=FMath::Abs(Across)*G.Span;
        const float Extra=FMath::Max(0.f,FMath::Abs(Delta)-Span);
        const float Sweep=Delta-FMath::Sign(Delta)*(Extra-1.3f*FMath::Tanh(Extra/1.3f));
        const float Width=Track+Hem*Span+Round*(1.1f+1.3f*Side);
        X=Drive*(Along*Hem*(Reach+Centre)-Boot*Across*Side*(3.f+3.5f*Round));
        Y=FMath::Lerp(-Boot*9.6f,-Boot*Width+Hem*Sweep,Drive);
        Yaw=-Boot*(3.6f+4.f*G.Low+1.8f*Back)+Drive*Across*(7.f+6.f*Leading+3.f*Round);
        Pitch*=Drive;
        Roll*=Drive;
    }
};

// The first step of a walk from rest. One boot stays down. The other
// peels from heel to toe where it stands, then travels in a single arc to
// its first contact. U is the completed fraction of that step and advances
// with distance, like the stride itself.
struct FFirstStep
{
    // Reach of the first contact ahead of the hip, against an ordinary one.
    // From standing the hips are still high and the leg cannot reach a full
    // stride. The stride repays the difference in phase, at the share
    // Repay of the ground covered, over the support that follows, so that
    // boot still leaves from an ordinary distance behind her.
    static constexpr float Reach=.76f;
    static constexpr float Repay=.18f;
    // Phase of an ordinary swing at the same fraction, for its lift and roll.
    static float Phase(const FYardStride& G,float U)
    {
        const float Arc=G.Span*G.Rate;
        return Arc+FMath::Clamp(U,.0001f,.9999f)*(2.f*PI-2.f*Arc);
    }
    // Share of the distance between the two footprints covered so far.
    static float Travel(float U){return FWalkRelease::Travel(U);}
    // The heel comes up before the toe leaves the floor.
    static float Peel(float U){return FMath::SmoothStep(0.f,.09f,U);}
    // Distance the body covers during the step, in cm.
    static float Advance(const FYardStride& G)
    {
        return FMath::Max(1.f,(PI-G.Span*G.Rate-StartStance)/G.Rate);
    }
};

// One stride of eight keys. The supporting foot passes the pelvis on
// keys 0 and 4. Key 2 opens into right support, key 6 into left. Use
// a periodic cubic so the transfer keeps its tangent across both joins.
inline float GroundKeys(float Phase,float A,float B,float C,float D,float E,float F,float G,float H)
{
    const float Key[8]={A,B,C,D,E,F,G,H};
    const float Cursor=Phase*(4.f/PI);
    const int32 Whole=FMath::FloorToInt(Cursor);
    const float U=Cursor-float(Whole);
    const float P=Key[(Whole-1)&7],Q=Key[Whole&7],R=Key[(Whole+1)&7],S=Key[(Whole+2)&7];
    return Q+.5f*U*((R-P)+U*((2*P-5*Q+4*R-S)+U*(3*(Q-R)+S-P)));
}

struct FGroundBody
{
    FVector Centre;
    FRotator Pelvis,Sternum,Lumbar,Ribs;
    float Support,Turn,Compression;
    FGroundBody(const FYardStride& G,float Phase,float Along,float Across,float Weight,float Crouch,
                float Push,float SideForce,float Brake,float Steer,float Launch)
    {
        const float SupportL=GroundKeys(Phase,1.f,.52f,-.24f,-.86f,-1.f,-.52f,.24f,.86f);
        const float Passing=GroundKeys(Phase,.23f,.86f,.97f,.57f,-.23f,-.86f,-.97f,-.57f);
        const float Rise=GroundKeys(Phase,.98f,.77f,.04f,.51f,.98f,.77f,.04f,.51f);
        const float Yield=GroundKeys(Phase,1.f,.46f,.02f,.59f,1.f,.46f,.02f,.59f);
        const float Switch=GroundKeys(Phase,.06f,-1.f,-.12f,1.f,.06f,-1.f,-.12f,1.f);
        const float Lateral=G.Side;
        const float SideDip=Lateral*(.5f-.5f*Across*Passing);
        const float Fall=G.Profile(5.4f-2.26f*Rise,5.8f+3.85f*Yield,6.f+5.2f*Yield,2.8f+1.65f*Yield);
        const float Forward=FMath::Max(0.f,Along);
        const float Reach=G.Profile(.54f,1.35f,2.6f,.25f);
        // A runner's hips cross far less ground side to side than a walker's.
        const float Swing=G.Profile(6.2f,2.6f,1.3f,4.6f);
        Support=Weight*SupportL;
        Compression=Weight*Yield;
        Turn=Weight*(Along*Passing+.48f*Across*SupportL);
        // Keep the crest of the unloaded hip behind the travelling heel,
        // opening the socket before the ribs follow. Lower the pelvis
        // throughout crouch, including holds with no distance advance.
        Centre=FVector(-5.6f*Crouch+2.8f*Push+Weight*(Reach*Along+.91f*Switch),
            -Support*(Swing+1.9f*Lateral)+2.8f*SideForce+2.15f*Steer,
            -24.6f*Crouch-Weight*(Fall+4.2f*SideDip)-4.15f*Brake-2.85f*Launch);
        Pelvis=FRotator(-7.5f*Crouch-Weight*G.Profile(2.8f*(1.f-Rise),5.f+2.f*Yield,8.f+3.f*Yield,2.f)
            -4.f*Push-3.2f*Launch,-G.Profile(12.7f,10.4f,9.6f,8.f)*Turn-7.4f*Steer,
            Support*G.Profile(8.6f,6.5f,5.f,5.f)-3.1f*SideForce);
        const float ReachBack=GroundKeys(Phase,-.12f,.63f,.99f,.79f,.12f,-.63f,-.99f,-.79f);
        const float Counter=Weight*(ReachBack*Along-.44f*Across*SupportL);
        // The reference walk is carried upright. Lean belongs to the faster gaits.
        // Lean at a steady pace. Acceleration adds its own through Launch,
        // so she tips into a start and comes up as she reaches her speed.
        const float Lean=G.Profile(2.f,8.f+3.f*Forward,9.f+5.f*Forward,4.1f);
        const float ForwardLoad=Weight*G.Profile(.58f,2.f,3.2f,.9f)*Yield;
        // At a walk the hips swing under a quiet upper body. The lumbar
        // spine keeps most of the pelvic list and the ribs return it by the
        // sternum, which carries the rib cage back over the middle and
        // leaves the shoulders level. The jog, sprint and crouch do the same
        // with less list to return. See the sway record in Nell-Movement.md.
        Sternum=FRotator(-21.f*Crouch-Lean*Weight-ForwardLoad-6.5f*Push-12.8f*Launch-6.f*Brake,
            G.Profile(4.f,7.1f,9.3f,4.2f)*Counter+8.6f*Steer+4.4f*Across*Weight,
            8.8f*SideForce+Weight*Across*G.Profile(2.f,4.4f,7.f,2.f)-Support*G.Profile(0.f,.8f,1.f,.5f));
        // The waist answers a little ahead of the keyed support. The spine
        // follows the pelvis about 50 ms late and the ribs later still, and
        // a bend that arrives late leaves the chest out over the old hip.
        const float Strolling=(1.f-G.Jog)*(1.f-G.Low);
        const auto SupportAt=[&](float Lead)
        {
            return Weight*GroundKeys(Phase+Lead,1.f,.52f,-.24f,-.86f,-1.f,-.52f,.24f,.86f);
        };
        Lumbar=FRotator(-ForwardLoad-3.f*Launch-2.8f*Crouch,-2.4f*Turn,
            3.25f*Strolling*SupportAt(.76f)+G.Profile(0.f,1.2f,.4f,3.f)*(1.f-Strolling)*SupportAt(.9f)+1.3f*SideForce);
        Ribs=FRotator(-.5f*ForwardLoad-1.6f*Launch,2.3f*Counter,
            1.6f*Strolling*SupportAt(.4f)+G.Profile(0.f,.9f,.5f,1.2f)*(1.f-Strolling)*SupportAt(.5f));
    }
};
}
