#include "OrraSim.h"
using namespace Orra;
namespace
{
const FLinearColor Gold(1,.57,.12), Red(1,.095,.07), Mint(.26,1,.8);
}

#include "OrraForce.inl"

float FOrraSim::BodyRadius(const FOrraEnemy& E) const
{
    switch(E.Kind)
    {
        case EKind::Warden: return 71;
        case EKind::Vale: return 159;
        case EKind::Widow: return 108;
        case EKind::Hearse: return 239;
        default: return 48;
    }
}
void FOrraSim::Pick(float Yaw,int Direction)
{
    int Next=-1;
    float Best=-1e6f;
    for(int i=0;i<Enemies.Num();++i)
    {
        const auto& E=Enemies[i];
        if(!E.Active || E.HP<=0 || !E.Visible || i==Target)continue;
        FVector D=E.Pos-Nell.Pos;
        if(D.Size()>2150 || !Clear(Nell.Pos+FVector(0,0,115),E.Pos+FVector(0,0,95)))continue;
        float DA=FMath::FindDeltaAngleDegrees(Yaw,float(D.Rotation().Yaw));
        float Score=1650-DA*DA*.14f-float(D.Size())*.6f;
        if(Direction!=0) Score= -FMath::Fmod(DA*Direction+360,360.f)-float(D.Size())*.025f;
        if(Score>Best){Next=i; Best=Score;}
    }
    if(Next>=0 || !Direction) Target=Next;
}
void FOrraSim::Hurt(int32 Id,float Damage,float StunTime)
{
    auto& E=Enemies[Id];
    if(E.HP<=0) return;
    E.HP=FMath::Max(0.f,E.HP-Damage); E.HitFlash=.18f; E.RevealUntil=Time+1.15f;
    E.Alert=true; E.Seen=Nell.Pos; E.Suspicion=1; E.SearchUntil=Time+4;
    Burst(E.Pos+FVector(0,0,115),Gold,*FString::FromInt(FMath::RoundToInt(Damage)));
    if(StunTime>0)
    {
        E.State=EAct::Stun; E.Timer=E.Duration=StunTime; E.Vulnerable=true; E.Guarding=false;
    }
    if(E.HP>0)return;
    E.State=EAct::Dead;
    if(Target==Id)Target=-1;
    if(E.Kind==EKind::Knell || E.Kind==EKind::Moth || E.Kind==EKind::Gutter)
    {
        ++TonicCount;
        Burst(E.Pos+FVector(0,0,206),Mint,TEXT("+1 TONIC"));
    }
    if(E.Kind==EKind::Vale)
    {
        Reel=true; Check({1280,0,0});
        Notice(TEXT("The Flyman's Reel   /   Aim toward a brass ring and grapple."),6);
    }
    if(E.Kind==EKind::Widow)
    {
        GardenWon=true; Check({3080,-3080,320});
        Notice(TEXT("The roots loosen. Follow the pipes up to the tank."),5);
    }
    if(E.Kind==EKind::Hearse)
    {
        TrainWon=true; Check({6620,4530,475});
        Notice(TEXT("Three knocks. A pause. Two more.    /    The upper viaduct opens."),6);
    }
    if(E.Kind==EKind::Paper || E.Kind==EKind::Vesper)
    {
        Victory=Done(EKind::Paper) && Done(EKind::Vesper);
        Notice(Victory?TEXT("The testimony is yours."):TEXT("One voice remains."),6);
    }
}
void FOrraSim::HitNell(int32 Source,float Damage,float GuardDamage,bool Parryable)
{
    if(Nell.HP<=0 || IFrames>0 || Victory)return;
    auto& E=Enemies[Source];
    const bool Facing=FVector::DotProduct(Forward(Nell.Yaw),(E.Pos-Nell.Pos).GetSafeNormal2D())>.08;
    if(Facing && Parry>0 && (!Yard || Parry<=YardGuardActive) && Parryable && Stun<=0)
    {
        IFrames=.28; Effort.Action(.05f);
        const bool More=Yard && BeatsLeft>0;
        Hurt(Source,12,More?0.f:1.32f);
        Impact(Source,3,More?.45f:.87f+.06f*E.Resistance());
        if(Yard)
        {
            ++YardParries;
            Settle=.10f; GuardDelay=.115f; FollowBeat=.47f;
            Parry=0;
            LinkBeat(.36f);
        }
        Burst(Nell.Pos+FVector(0,0,160),Mint,TEXT("PARRY")); Remember(EMove::Parry,Forward(Nell.Yaw)); return;
    }
    const float Weight=FMath::Clamp(.17f+.014f*Damage+.06f*FMath::Sqrt(E.Resistance())+.0045f*GuardDamage,.28f,1.f);
    bool Broken=false;
    if(Facing && Nell.Block && Parryable && Stun<=0)
    {
        Effort.Action(FMath::Clamp(GuardDamage*.01f,0.f,1.f));
        if(Effort.Form>.06f){if(Yard){++YardBlocks; Settle=.14f; FollowBeat=0;}Impact(Source,2,Weight);Burst(Nell.Pos+FVector(0,0,135),Mint,TEXT("GUARD")); return;}
        Broken=true; Stun=.88; Burst(Nell.Pos+FVector(0,0,145),Red,TEXT("GUARD BROKEN"));
    }
    if(Yard){Chain=0; FollowBeat=StringTime=GuardBuffer=AttackBuffer=FootBuffer=0;}
    Impact(Source,Broken?5:4,Broken?1.f:Weight);
    Stun=FMath::Max(.21f,Stun); Strike=0; HurtFlash=.42f; IFrames=.47f;
    Nell.HP=FMath::Max(0.f,Nell.HP-Damage);
    Burst(Nell.Pos+FVector(0,0,105),Red,*FString::Printf(TEXT("-%d"),FMath::RoundToInt(Damage)));
}
void FOrraSim::Battle(const FOrraInput& I,float Dt)
{
    auto& N=Nell;
    const bool Free=Stun<=0 && Dash<=0 && HookLeft<=0 && Drink<=0;
    const bool Ready=Free && Settle<=0;
    const bool Cancel=Strike<=0 || (!Yard && !StrikeHeavy && StrikeDone);
    N.Block=I.Guard && Free && Cancel;
    if(Yard && I.Guard && !PrevGuard && GuardDelay<=0)
        GuardBuffer=LinkOpen()?FMath::Max3(Settle,Strike,Dash)+.045f:.035f;
    if(Yard?GuardBuffer>0 && Ready && Cancel && GuardDelay<=0:N.Block && !PrevGuard)
    {
        if(Yard){GuardDelay=.35f+.085f*Effort.Imbalance(); GuardBuffer=0;}
        Parry=Yard?YardGuardLift+YardGuardActive+.044f*Effort.Imbalance():.21f;
        Remember(EMove::Block,Forward(N.Yaw));
    }
    if(Yard && Parry>YardGuardActive)N.Block=false;
    PrevGuard=I.Guard;
    if(I.Evade && Ready && Cancel && N.Grounded && !N.Swimming)
    {
        const bool Long=QueuedStyle==EDodge::Roll, Fast=QueuedStyle==EDodge::Burst;
        const float Water=Fabric.Load();
        if(Fast?Effort.Dash():!Long || Effort.Roll())
        {
            if(!Long && !Fast)Effort.StepTransfer();
            DodgeStyle=QueuedStyle;
            DodgeFacing=Forward(N.Yaw);
            // Sample load on commitment. Drying or a splash cannot re-time a foot in midstep.
            const float Load=FMath::Min(1.f,Water+.28f*HemTension);
            // The short step is a bound with three tenths of a second in the air.
            DodgeRange=(Long?185.f:Fast?238.f:145.f)*(1-Load*(Long?.135f:Fast?.085f:.06f));
            Dash=DodgeTime=(Long?.89f:Fast?.62f:.80f)*(1+Load*(Long?.115f:Fast?.066f:0.f));
            Settle=Dash+(Long?.165f:Fast?.095f:.060f)*(1+.39f*Load);
            if(FootBuffer>0)LinkBeat(0);
            FootBuffer=FollowBeat=GuardBuffer=AttackBuffer=0;
            N.Block=false; Strike=Held=Parry=EvadeQueue=0;
            IFrames=Long?.325f:Fast?.112f:.185f;
            SlipDir=StepIntent.IsNearlyZero()?Forward(N.Yaw)*(Fast||Long?1.:-1.):StepIntent.GetSafeNormal2D();
            // A forward burst with an established run carries the current
            // stride. Keep the directional sidestep for the other lanes.
            DashRun=Fast && (SlipDir|DodgeFacing)>.92388 && (N.Vel|SlipDir)>260.;
            if(DashRun)
            {
                Dash=DodgeTime=.96f;
                Settle=Dash+.095f;
            }
            Remember(EMove::Dodge,SlipDir);
            Noise(N.Pos,Long?530:320);
            return;
        }
    }
    if(I.Tonic && TonicCount>0 && Ready && Cancel && N.HP<MaxHealth())
    {
        --TonicCount; Drink=.52; N.HP=FMath::Min(MaxHealth(),N.HP+48); Burst(N.Pos+FVector(0,0,160),Mint,TEXT("TONIC"));
    }
    if(I.Distract && Ready && Distraction<=0)
    {
        Distraction=2;
        FVector P=N.Pos+Forward(I.Yaw)*930;
        P.Z=FMath::Max(-80.f,Ground(P,450));
        Noise(P,2100); MarkEvidence(P); Burst(P+FVector(0,0,60),Gold,TEXT("CLINK"));
    }
    if(I.Attack || I.Heavy)
    {
        AttackBuffer=LinkOpen()?FMath::Max3(Strike,Settle,Dash)+.06f:0.f;
        Held=Yard?FMath::Max(.115f,AttackBuffer):I.Heavy?.28f:.17f;
        LastHit=I.Heavy?1:0;
    }
    const float ActionCost=(LastHit?26.f:11.f)*(Yard?1+.085f*Fabric.Load():1);
    if(Held>0 && Ready && Strike<=0 && Effort.Form>.05f && (!LastHit || Effort.Lunge()))
    {
        BindForce=0;
        StrikeHeavy=LastHit>0; Held=0;
        Plunge=(!N.Grounded && !N.Swimming && AirTime>.13f);
        Combo=ComboLeft>0 && !(Yard && StrikeHeavy)?(Combo+1)%3:0;
        ComboLeft=Yard?(StrikeHeavy?0.f:1.15f):1.f;
        Strike=StrikeTime=Yard?(StrikeHeavy?.94f:Combo==0?.54f:Combo==1?.56f:.68f):(StrikeHeavy?.76f:.38f);
        StrikeDone=false;
        if(Yard)
        {
            // Count a linked cut at contact, never twice for a single beat.
            Parry=AttackBuffer=FollowBeat=GuardBuffer=EvadeQueue=FootBuffer=0;
        }
        if(Yard)
        {
            const float Instability=Effort.Imbalance();
            AttackTravel=(1-.06f*Fabric.Load())*(1-.12f*Instability);
            Strike=StrikeTime=StrikeTime*(1+.115f*Instability+.04f*Effort.Cold());
        }
        if(!StrikeHeavy)Effort.Action(ActionCost*.01f);
        N.Block=false;
        int Best=-1;
        double Score=-1;
        for(int i=0;i<Enemies.Num();i++)
        {
            const auto& E=Enemies[i]; FVector Diff=E.Pos-N.Pos;
            if(!E.Active || E.HP<=0 || Diff.Size2D()>330+BodyRadius(E))continue;
            if(Yard && (FMath::Abs(Diff.Z)>106 || !Clear(N.Pos+FVector(0,0,108),E.Pos+FVector(0,0,108))))continue;
            double Test=FVector::DotProduct(Forward(I.Yaw),Diff.GetSafeNormal2D())-Diff.Size2D()*.001+(i==Target?5:0);
            if(Test>Score && (!Yard || Test>-.12)){Best=i;Score=Test;}
        }
        if(Best>=0)N.Yaw=(Enemies[Best].Pos-N.Pos).Rotation().Yaw; else N.Yaw=I.Yaw;
        TargetDir=Forward(N.Yaw);
        Remember(StrikeHeavy?EMove::Heavy:EMove::Light,TargetDir);
    }
    if(Strike>0 && !StrikeDone && Strike<StrikeTime*(StrikeHeavy?.47f:.66f))
    {
        StrikeDone=true; Noise(N.Pos,760);
        bool Hit=false;
        for(int i=0;i<Enemies.Num();i++)
        {
            auto& E=Enemies[i];
            if(!E.Active || E.HP<=0)continue;
            const FVector D=E.Pos-N.Pos;
            const float R=BodyRadius(E);
            if(D.Size2D()>(StrikeHeavy?229:191)+R || FMath::Abs(D.Z)>(Plunge?595:225)+R ||
                (D.Size2D()>R && FVector::DotProduct(TargetDir,D.GetSafeNormal2D())<(StrikeHeavy?.04:.19)) ||
                !Clear(N.Pos+FVector(0,0,100),E.Pos+FVector(0,0,112)))continue;
            if(Yard && (FMath::Abs(D.Z)>(Plunge?166.:106.) || D.Size2D()>R+(StrikeHeavy?135.:113.))) continue;
            if(Yard)++YardHits;
            const bool Surprise=!E.Alert && !E.Boss();
            const bool Counter=E.State==EAct::Stun || E.State==EAct::Recover;
            const bool Back=FVector::DotProduct(Forward(E.Yaw),D.GetSafeNormal2D())>.3;
            float Factor=Surprise?3.3f:Plunge?2.3f:Counter?1.4f:!E.Vulnerable && !Back?.26f:Back?1.3f:1.f;
            float Damage=(StrikeHeavy?42.f:Combo==2?27.f:19.f)*Factor;
            Hurt(i,Damage,(!E.Boss() && (StrikeHeavy || Surprise))?FMath::Max(.54f,Opening):0);
            if(Yard)LinkBeat(StrikeHeavy?.25f:Combo==2?.18f:.125f);
            // Contact strength controls recoil, sound and the short hit pause.
            // Keep a definite accent on the finish without a giant's follow-through.
            const float Accent=Plunge?.77f:StrikeHeavy?.70f:Combo==2?.585f:Combo==1?.43f:.47f;
            Impact(i,1,Yard?Accent:Plunge?1.f:StrikeHeavy?.84f:Combo==2?.63f:.37f);
            Hit=true;
        }
        if(!Hit)
        {
            // An empty arc only makes air noise. For a glance against
            // scenery choose the nearest actual solid in the swept plane.
            double Best=1.e8;
            const FOrraWall* Surface=nullptr;
            FVector Point{};
            for(const auto& Wall:Walls)if(On(Wall.Gate))
            {
                const FVector Root=N.Pos+FVector(0,0,StrikeHeavy?79:93);
                const FVector Near=Wall.Bounds.GetClosestPointTo(Root);
                const FVector Gap=Near-Root;
                if(Gap.SizeSquared()<Best && Gap.Size2D()<(StrikeHeavy?152:129) &&
                    FMath::Abs(Gap.Z)<28 && (Gap.GetSafeNormal2D()|TargetDir)>.41)
                {Best=Gap.SizeSquared();Surface=&Wall;Point=Near;}
            }
            if(Surface)Touch(Surface->Finish,StrikeHeavy?EOrraBlow::Hew:EOrraBlow::Slice,Point,StrikeHeavy?.79f:.41f,6);
        }
    }
    (void)Dt;
}
void FOrraSim::Step(FOrraInput I,float Dt)
{
    BeginFrame(I,Dt);
    if(Dt<=0)return;
    Time+=Dt;
    Events.RemoveAll([&](const auto& E){return E.End<Time;});
    Noises.RemoveAll([&](const auto& E){return E.Time<Time-.75f;});
    History.RemoveAll([&](const auto& E){return E.Time<Time-3;});
    for(float* P:{&Strike,&Held,&Dash,&IFrames,&Stun,&Parry,&StepTime,&Drink,&Distraction,&MessageTime,&ComboLeft,&HurtFlash})
        *P=FMath::Max(0.f,*P-Dt);
    if(DashRun && (Dash<=0 || Stun>0 || Attached() || !Nell.Grounded))
    {
        DashRun=false;
        Dash=0;
        if(!Nell.Grounded)Settle=0;
    }
    if(Yard){YardStep(I,Dt);return;}
    Settle=FMath::Max(0.f,Settle-Dt);
    FootBuffer=FMath::Max(0.f,FootBuffer-Dt);
    if(Victory)return;
    if(Nell.HP<=0){Death+=Dt;if(Death>1.8f)Return();return;}
    Night=FMath::Fmod(Night+Dt,360.f);
    AdvanceWatch=I.Sneak;
    Refresh(I);
    if(I.Use)Interact();
    for(auto& E:Enemies)
    {
        const auto P=Nell.Pos;
        bool InRange=FVector::Dist2D(P,E.Home)<2850;
        if(E.Kind==EKind::Hearse || E.Home.Y>=5000) InRange=Arrived() && P.Y>2450;
        if(E.Kind==EKind::Vale) InRange=P.X>-1520;
        if(E.Kind==EKind::Widow) InRange=P.Y< -2800;
        if(E.Kind==EKind::Vesper || E.Kind==EKind::Paper) InRange=TrainWon && P.X>=8590;
        if(E.Home.X>7000 && !TrainWon)InRange=false;
        E.Present=Manifest(E);
        if(!E.Present && E.HP>0)
        {
            E.Pos=E.Home; E.Alert=false; E.Suspicion=0; E.State=EAct::Idle;
            E.SearchUntil=0; E.LastSight=-100; E.Timer=0;
        }
        E.Active=InRange && E.Present;
    }
    if(Target>=0)
    {
        auto& E=Enemies[Target];
        if(!E.Active || E.HP<=0 || !E.Visible || FVector::Dist(E.Pos,Nell.Pos)>2350 ||
            !Clear(Nell.Pos+FVector(0,0,126),E.Pos+FVector(0,0,92))) Target=-1;
    }
    if(Time>LastNotice){ Remember(EMove::Walk,I.Dir); LastNotice=Time+.18f; }
    if(DashRollTime>=0.f || DashJump)
    {
        Strike=Held=Parry=Dash=EvadeQueue=0;
        Nell.Block=false;
    }
    else Battle(I,Dt);
    LastTravel=I.Dir.GetSafeNormal2D();
    // A paid step, roll or dash uses the same support and flight solver
    // in either level. City swimming and grapple traversal resume on exit.
    if(SharedMotion())
    {
        YardMove(I,Dt);
        if(Water(Nell.Pos) && Nell.Pos.Z<-117 && Ground(Nell.Pos,8)<-156 && Nell.Vel.Z<=0)
        {
            Nell.Swimming=true;
            Nell.Grounded=DashRun=DashJump=false;
            Dash=Settle=SpringTime=SpringLeft=0;
            DashRollTime=-1.f;
        }
    }
    else
    {
        if(!SupportForce.Stance.IsEmpty())SupportForce.Capacity(0.,Nell.Vel.Size2D(),false,Dt);
        MoveHero(I,Dt);
    }
    UpdateEffort(Dt);
    TickAI(Dt);
    if(HookLeft<=0 && Dash<=0 && Nell.Grounded)
    {
        for(const auto& E:Enemies)
        {
            if(!E.Active || E.HP<=0 || !E.Visible || FMath::Abs(E.Pos.Z-Nell.Pos.Z)>130) continue;
            FVector D=Nell.Pos-E.Pos;
            const float Need=BodyRadius(E)+21;
            if(D.SizeSquared2D()>=Need*Need) continue;
            FVector Normal=D.IsNearlyZero()? -Forward(Nell.Yaw) : D.GetSafeNormal2D();
            FVector P=Nell.Pos+Normal*FMath::Min(Need-D.Size2D(),720.*Dt);
            if(!Solid(P,27) && FMath::Abs(Ground(P)-P.Z)<43) Nell.Pos=P;
        }
    }
    Area=District(Nell.Pos);
    Testimony();
}

