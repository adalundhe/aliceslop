#pragma once
#include "OrraVaultContext.h"

namespace Orra
{
// Distances in the facing frame, angles in degrees. Separating the flight
// arcs from the support targets lets a foot pass above hip height without
// inventing a new hip socket, or fitting the shin through a straight knee.
struct FVaultMotion
{
    double Time=0, Side=1, Carry=0;
    bool Sweep=false, Tuck=false, Over=false;
    FVector Seat=FVector::ZeroVector;
    FRotator Chest=FRotator::ZeroRotator, Pelvis=FRotator::ZeroRotator;
    FRotator Lumbar=FRotator::ZeroRotator, Ribs=FRotator::ZeroRotator;
    double LookDown=0, LookAside=0;

    double Rise(double From,double To) const { return FMath::SmoothStep(From,To,Time); }
    double Arc(double From,double Peak,double To) const
    {
        return Rise(From,Peak)*(1.-Rise(Peak,To));
    }

    // Mirror the authored transfer only. Never reflect a captured postural
    // trim, breathing cycle, gaze or an unrelated terrain correction.
    FRotator Bend(double Pitch,double Twist,double Bank) const
    {
        return FRotator(Pitch,Side*Twist,Side*Bank);
    }
    void Sample(double Phase,const FVaultPlan& Plan,bool IsOver,double Drive)
    {
        Time=Phase;
        Side=Plan.LeftHand?-1.:1.;
        Carry=IsOver?Drive:0.;
        Sweep=IsOver && Plan.Move==EVaultMove::Sweep;
        Tuck=IsOver && Plan.Move==EVaultMove::Tuck;
        Over=IsOver;
        const double Receive=Over?Rise(.685,.985):0.;
        const double Settle=Over?Rise(.845,1.):0.;
        const double Takeoff=Arc(0.,.112,.247);
        const double Reach=Arc(.018,.202,.465);
        if(Sweep)
        {
            // The free knee leads. The pelvis opens while the loaded
            // shoulder lowers, followed by a late turn back into travel.
            const double Tip=Rise(.063,.363)*(1.-Rise(.524,.866));
            const double Cross=Rise(.12,.32)*(1.-Rise(.486,.713));
            const double DriveUp=Arc(.285,.506,.753);
            const double TurnBack=Arc(.434,.672,.913);
            Seat=FVector(4.+6.*Reach-8.*Tip,Side*(2.*Takeoff-15.*Tip+2.*TurnBack),
                -4.-10.*Takeoff-12.*Reach-15.*Cross-7.*Tip+4.*DriveUp);
            Chest=Bend(-15.-27.*Reach-19.*Tip+7.*TurnBack,
                -14.*Reach+10.*Tip+6.*DriveUp-9.*TurnBack,47.*Tip+11.*Cross-6.*TurnBack);
            Pelvis=Bend(6.*Cross+3.*DriveUp,-37.*Cross-6.*DriveUp+9.*TurnBack,31.*Tip-4.*TurnBack);
            Lumbar=Bend(-5.*Reach+5.*Tip,-9.*Cross+4.*TurnBack,8.*Tip);
            Ribs=Bend(-4.*Reach,6.*Cross-3.*TurnBack,6.*Tip);
            LookAside=-Side*7.*TurnBack;
        }
        else if(Tuck)
        {
            // Absorb the dive before gathering the knees. Return the ribs
            // to upright later than the seat, as the legs open for landing.
            const double Dive=Rise(.094,.315)*(1.-Rise(.42,.69));
            const double Compress=Arc(.162,.274,.406);
            const double Gather=Rise(.207,.407)*(1.-Rise(.552,.796));
            Seat=FVector(4.+7.*Takeoff-8.*Dive-3.*Compress,Side*(1.8*Takeoff-1.4*Reach),
                -5.-14.*Takeoff-11.*Reach-12.*Dive-5.*Compress+5.*Gather);
            Chest=Bend(-18.-28.*Reach-35.*Dive-19.*Gather,-4.*Takeoff,2.*Takeoff);
            Pelvis=Bend(-14.*Dive-6.*Gather,4.*Takeoff,-2.*Takeoff);
            Lumbar=Bend(-10.*Dive-9.*Gather,0.,0.);
            Ribs=Bend(-8.*Dive-4.*Gather,0.,0.);
        }
        else
        {
            // The diagonal between planted hand and opposite foot carries
            // the load. Draw the inside leg through that opening.
            const double Place=Arc(.063,.34,.568);
            const double Rock=Rise(.169,.409)*(1.-Rise(.55,.80));
            const double Push=Arc(.407,.551,.785);
            Seat=FVector(2.+7.*Reach-4.*Place,Side*(6.*Place-10.*Push),
                -4.-8.*Takeoff-10.*Reach-37.*Rock+4.*Push);
            Chest=Bend(-14.-21.*Reach-28.*Place-12.*Rock,-25.*Place+18.*Push,20.*Place-14.*Push);
            Pelvis=Bend(7.*Place,15.*Place-11.*Push,10.*Place-9.*Push);
            Lumbar=Bend(-6.*Rock,6.*Place-3.*Push,5.*Place-4.*Push);
            Ribs=Bend(-4.*Place,-6.*Place+5.*Push,3.*Place-4.*Push);
        }
        Seat+=FVector((2.+3.*Carry)*Receive,Side*2.*Settle,-3.*Receive-5.*Settle);
        Chest+=Bend(-(5.+6.*Carry)*Receive-3.*Settle,-11.*Receive,-4.*Receive);
        Pelvis+=Bend(3.*Settle,10.*Receive,-4.*Receive);
        Lumbar+=Bend(-4.*Settle,2.*Receive,-2.*Receive);
        Ribs+=Bend(-3.*Settle,-3.*Receive,0.);
        LookDown=5.+13.*Reach+10.*Arc(.535,.729,.942);
    }

    // The hand contact solver takes precedence while the palm bears
    // weight. This controls approach, the counterarm and the free swing.
    void Arm(bool Outside,double Sign,float Weight,FRotator& Upper,FQuat& Elbow,FQuat& Wrist) const
    {
        const double Spread=Arc(.043,Sweep?.397:.34,.762);
        const double Open=Arc(Tuck?.281:.427,Tuck?.557:.676,.94);
        const double Reach=Arc(.01,.156,.358);
        const double Recover=Over?Rise(.658,.952):0.;
        const double Free=Outside && !Tuck?Spread:0.;
        const double Forward=(Outside && !Tuck?13.:47.)*Reach+(Sweep?42.:20.)*Free;
        const double Trail=(Tuck?-24.:-14.)*Open;
        const FRotator Target(13.+Forward+Trail+(Outside?-18.:26.)*Recover,
            Sign*(-6.-11.*Free+7.*Open),Sign*(11.+(Sweep?48.:22.)*Free+19.*Open));
        Upper=FMath::Lerp(Upper,Target,double(Weight));
        Elbow=FQuat::Slerp(Elbow,FRotator(13.+8.*Free+11.*Recover,5.*Sign,0.).Quaternion(),Weight);
        Wrist=FQuat::Slerp(Wrist,FRotator(-7.+6.*Open,0.,-8.*Sign).Quaternion(),Weight);
    }

    struct FBoot
    {
        FVector Anchor=FVector::ZeroVector;
        double Pitch=0., Turn=9., Ground=0., Load=0.;
        double Flight=0., Flexion=0., Knee=0., Bank=0., Twist=0., Point=0.;
    };

    FBoot Boot(bool Outside,const FVector& Hip,const FVector& Floor,const FVector& Lip,
        const FVector& Landing,const FVector& In,const FVector& Across,double Depth) const
    {
        FBoot B;
        const double Sign=Outside?-Side:Side;
        const double Leave=Outside?Rise(.016,.121):Rise(.086,.18);
        const double RiseKnee=Outside?Rise(.032,.258):Rise(.105,.325);
        const FVector Plant=Floor+In*(Outside?-6.:14.)+Across*(Sign*11.)+FVector(0.,0.,10.);
        B.Anchor=FMath::Lerp(Plant,Hip+FVector(-29.,Sign*3.,-54.),RiseKnee);
        B.Pitch=-23.*Leave;
        B.Ground=Floor.Z+.1;
        B.Load=1.-Leave;
        if(Sweep)
        {
            // Rotate the entire scissor about the hip. The leading thigh
            // opens wide, the other heel follows with a shorter radius.
            const double Cast=Rise(.246,.501);
            const double Extend=Rise(.522,.738);
            const double Fan=Arc(.229,.426,.673);
            // Keep the supporting-side knee out beside the near face until
            // the hip rises. Carry that heel over the far edge before the
            // thigh descends, even as the shin starts to open for contact.
            const double AcrossLip=Arc(.112,.278,.507);
            const double Lower=Rise(.622,.853);
            B.Flight=Outside?Rise(.046,.302)*(1.-Rise(.642,.93)):
                Rise(.134,.335)*(1.-Rise(.59,.897));
            B.Flexion=(Outside?117.-22.*Extend:114.+5.*Rise(.28,.394)-27.*Lower)+10.*Cast+5.*Fan;
            B.Knee=(Outside?117.:109.)+7.*Fan-(Outside?4.:21.)*Extend;
            B.Bank=Side*((Outside?54.:49.)+9.*Fan-10.*Extend);
            B.Twist=Side*((Outside?-79.:-69.-17.*AcrossLip)+24.*Cast+14.*Extend);
            B.Point=-13.-10.*Fan+9.*Extend;
        }
        else if(Tuck)
        {
            // Dorsiflex to clear the near edge. Draw the heels underneath
            // together and allow only the receiving shin to open early.
            const double Draw=Rise(.188,.361);
            const double Present=Rise(.54,.749);
            B.Flight=Rise(Outside?.086:.127,.31)*(1.-Rise(Outside?.643:.598,Outside?.948:.917));
            B.Flexion=87.+55.*Draw+4.*Arc(.354,.474,.61)-(Outside?32.:17.)*Present;
            B.Knee=116.+11.*Arc(.176,.306,.483)+5.*Draw-(Outside?6.:30.)*Present;
            B.Twist=Sign*(5.+2.*Present);
            B.Point=26.*Arc(.15,.327,.518)-19.*Rise(.358,.584);
        }
        else if(Outside)
        {
            const double Set=Rise(.256,.433);
            const double Push=Rise(.568,.782);
            const FVector OnTop=Lip+In*FMath::Min(15.,Depth*.48)+Across*(Sign*21.)+FVector(0.,0.,10.);
            B.Anchor=FMath::Lerp(B.Anchor,Hip+FVector(-12.,Sign*14.,-35.),Rise(.036,.274));
            B.Anchor=FMath::Lerp(B.Anchor,OnTop,Set);
            B.Anchor.Z+=17.*Arc(.219,.355,.433);
            B.Anchor=FMath::Lerp(B.Anchor,FVector(-15.,Sign*12.,14.),Push);
            B.Anchor.Z+=14.*Arc(.568,.675,.81);
            B.Pitch=-17.*Arc(.03,.256,.436)-20.*Arc(.553,.67,.853);
            B.Turn+=32.*Arc(.048,.315,.51)+8.*Arc(.422,.58,.767);
            if(Time>.22)
            {
                B.Ground=Lip.Z+.1;
                B.Load=Rise(.394,.435)*(1.-Rise(.552,.61));
            }
        }
        else
        {
            const double Thread=Rise(.203,.535);
            const double Pass=Rise(.527,.775);
            B.Anchor=FMath::Lerp(B.Anchor,Hip+FVector(-8.,Sign*2.,-36.),Thread);
            B.Anchor=FMath::Lerp(B.Anchor,FVector(21.,Sign*11.,14.),Pass);
            B.Anchor.Z+=15.*Arc(.347,.536,.767);
            B.Turn+=17.*Arc(.234,.515,.728);
            B.Pitch=-26.*Arc(.085,.364,.784);
        }
        const double Exit=Rise(.588,.801);
        const double Land=Rise(.819,1.);
        // Project the horizontal contact toward the planted heel. Retain
        // the vertical travel of the root until the sole reaches the deck.
        FVector Heel=Landing+In*(14.8+6.*Carry)+Across*(12.*Side);
        Heel.Z=10.;
        const FVector Swing=FVector(-17.-12.*Carry,Sign*12.,24.+11.*Carry);
        const FVector Ahead(26.+5.*Carry,Sign*12.,29.);
        const FVector AheadFoot=FMath::Lerp(Ahead,Heel,Land);
        if(Over)
        {
            B.Anchor=FMath::Lerp(B.Anchor,Outside?Swing:AheadFoot,Exit);
            B.Pitch=FMath::Lerp(B.Pitch,Outside?-24.:-16.+13.*Land,Exit);
            if(!Outside && Time>.819)
            {
                B.Load=Land;
                B.Ground=.1;
            }
        }
        else
        {
            // The broad deck is the destination. Set the passing boot
            // down first and gather the other on the same walking plane.
            const double Join=Outside?Rise(.698,.889):Rise(.609,.795);
            B.Anchor=FMath::Lerp(B.Anchor,FVector(Outside?-6.:12.,Sign*11.,Lip.Z+10.),Join);
            B.Pitch*=1.-Join;
            if(Time>.625){ B.Load=Join; B.Ground=Lip.Z+.1; }
        }
        return B;
    }
};
}
