#include "OrraSim.h"
#include "OrraLeg.h"
using namespace Orra;

bool FOrraSim::Clear(FVector A,FVector B) const
{
    FVector V=B-A;
    for (const auto& W:Walls)
        if (On(W.Gate) && FMath::LineBoxIntersection(W.Bounds,A,B,V)) return false;
    // A suspended walkway can occlude a target vertically.
    for(const auto& D:Decks) if(On(D.Gate))
    {
        const double S=V.Z-V.X*D.Slope-V.Y*D.CrossSlope;
        if (FMath::Abs(S)<.01) continue;
        const FVector C=D.Center-A;
        const double T=(C.Z-C.X*D.Slope-C.Y*D.CrossSlope)/S;
        if(T>.01 && T<.99 && FMath::Abs(V.X*T-C.X)<D.Size.X*.5 && FMath::Abs(V.Y*T-C.Y)<D.Size.Y*.5) return false;
    }
    return true;
}
float FOrraSim::Ground(FVector P,float StepHeight) const
{
    float Z=-5000;
    for(const auto& D:Decks) if(On(D.Gate))
    {
        const FVector A=P-D.Center;
        if(FMath::Abs(A.X)>D.Size.X*.5 || FMath::Abs(A.Y)>D.Size.Y*.5) continue;
        const float Floor=D.Center.Z+A.X*D.Slope+A.Y*D.CrossSlope;
        if(Floor<=P.Z+StepHeight && Floor>Z) Z=Floor;
    }
    return Z;
}
bool FOrraSim::Solid(FVector P,float R) const
{
    if(Yard)return YardBlocked(P,R);
    for(const auto& W:Walls)
        if(On(W.Gate) && P.Z+10<W.Bounds.Max.Z && P.Z+142>W.Bounds.Min.Z &&
            P.X>=W.Bounds.Min.X-R && P.X<=W.Bounds.Max.X+R && P.Y>=W.Bounds.Min.Y-R && P.Y<=W.Bounds.Max.Y+R) return true;
    return false;
}
void FOrraSim::Notice(FString M,float Seconds){ Message=MoveTemp(M); MessageTime=Seconds; }
void FOrraSim::Noise(FVector P,float Range){Noises.Add({P,Range,Time,++LastSound});}
void FOrraSim::Remember(EMove Type,FVector Dir){History.Add({Type,Nell.Pos,Dir,Time});}
void FOrraSim::Burst(FVector P,FLinearColor C,const TCHAR* T){Events.Add({P,C,Time+.7f,T});}
void FOrraSim::Check(FVector P)
{
    Checkpoint=P; Nell.HP=MaxHealth(); TonicCount=4;
}
void FOrraSim::Return()
{
    ++Deaths;
    Effort={}; MuscleWork.Reset(); SupportForce={}; SkinFlush=0;
    DashRun=DashJump=false; DashRollTime=-1.f;
    DodgeTime=Settle=FootBuffer=SpringTime=SpringLeft=JumpRequest=AirTime=0;
    GroundDrive=LaunchPlanar=DashDrive=FVector::ZeroVector;
    FacingRate=0;
    Check(Checkpoint);
    Nell.Pos=Checkpoint;
    Nell.Vel=FVector::ZeroVector;
    Nell.Swimming=false; Nell.Block=false;
    Recoil=FVector::ZeroVector; Landing=LandingSpeed=MoveDrive=TurnDrive=ImpactLeft=HitPause=EvadeQueue=0;
    Buffered={};
    Nell.Yaw=0; Breath=12; Target=-1;
    IFrames=2; HookLeft=Dash=Death=Strike=Stun=0; Mantle=false;
    for(auto& E:Enemies)
    {
        if(E.HP<=0) continue;
        E.Recoil=E.Approach=FVector::ZeroVector; E.LastWalk=-1;
        E.Pos=E.Home; E.Suspicion=0; E.Alert=false;
        E.HP=E.MaxHP; E.State=EAct::Idle;
        E.SearchUntil=0; E.Timer=0; E.LastSight=-100;
    }
    Notice(TEXT("The rain remembers you.   /   Returned to shelter"));
}
int32 FOrraSim::Nearest(EKind K) const
{
    int32 Best=-1; double R=1.e12;
    for(int i=0;i<Enemies.Num();++i)
    {
        const auto& E=Enemies[i];
        const double D=FVector::DistSquared(E.Pos,Nell.Pos);
        if(E.Kind==K && E.HP>0 && D<R){R=D; Best=i;}
    }
    return Best;
}
bool FOrraSim::Done(EKind K) const {return Nearest(K)<0;}
FMark FOrraSim::Objective() const
{
    auto Boss=[&](EKind K,const TCHAR* T)->FMark{int Id=Nearest(K);return {Id>=0?Enemies[Id].Pos:Nell.Pos,T};};
    if(!Reel) return Boss(EKind::Vale,TEXT("Confront Mrs. Vale in the cutting room"));
    if(Nell.Pos.X<2640 && !GardenWon) return {{2880,65,0},TEXT("Use the reel to cross to Lily Quay")};
    if(!Filled && Pall!=0) return {{3440,-340,0},TEXT("Bring the Pall to the quay to feed the gardens")};
    if(!GardenWon) return Boss(EKind::Widow,TEXT("Follow the wet stairs to the Winter Gardens"));
    if(!Filled) return {{5660,-5390,900},TEXT("Reach the cistern in the garden rafters")};
    if(!Valve) return {{4270,1600,-590},TEXT("Dive below the quay to restore the sprinklers")};
    if(!Arrived())
    {
        if(Pall==0) return {{3440,-340,0},TEXT("Send the Pall north to reveal the rails")};
        return {{3490,3250,475},TEXT("Follow the rain stair to the platform winch")};
    }
    if(!TrainWon) return Boss(EKind::Hearse,TEXT("Board the Late Hearse at Necropolis Station"));
    if(Nell.Pos.X<8450)
    {
        if(Nell.Pos.Y>2200 && Nell.Pos.X<6800) return {{7240,4500,475},TEXT("Climb the upper viaduct to the opera")};
        return {{8740,0,1060},TEXT("Enter the Royal Opera")};
    }
    if(!Done(EKind::Paper)) return Boss(EKind::Paper,TEXT("Break the Understudy's rehearsal"));
    if(!Victory) return Boss(EKind::Vesper,TEXT("End Vesper's performance"));
    return {Nell.Pos,TEXT("The testimony is yours")};
}
int FOrraSim::Destination() const
{
    // The quay and glasshouse share a return cable. Only the drum on the
    // surviving station island can catch the hook from the garden run.
    if(Props[At].Pos.Y>3000) return Pall==1?2:1;
    return Pall==0?1:0;
}
FString FOrraSim::UseLabel() const
{
    if(At<0) return TEXT("");
    if(Props[At].Kind==EProp::Rest && AdvanceWatch) return TEXT("Wait until the next half-hour");
    if(Props[At].Kind!=EProp::Winch) return Props[At].Label;
    const TCHAR* Dest[]={TEXT("Lily Quay"),TEXT("Winter Gardens"),TEXT("Necropolis Station")};
    return FString(TEXT("Send Pall to ")) + Dest[Destination()];
}
void FOrraSim::Interact()
{
    if(At<0) return;
    auto& P=Props[At];
    switch(P.Kind)
    {
    case EProp::Winch:
        Pall=Destination();
        MarkEvidence(P.Pos); Noise(P.Pos,2600);
        if(Pall==0) Notice(TEXT("Runoff feeds the glasshouse. Its stair returns."));
        if(Pall==1) Notice(TEXT("The Pall moves north. Rain traces the vanished station."));
        if(Pall==2) Notice(Irrigated()?TEXT("Rain beneath the Pall. The last train is arriving."):TEXT("The station fades under cover. Can you make it rain indoors?"),5);
        break;
    case EProp::Valve:
        Valve=true; P.Used=true; MarkEvidence(P.Pos);
        Notice(Filled?TEXT("Sprinklers connected. Call the train from a winch."):TEXT("The main is open. The garden cistern is empty."));break;
    case EProp::Tank:
        if(!GardenWon) { Notice(TEXT("The Widow has wound her roots around the valve.")); break; }
        if(Pall!=0){ Notice(TEXT("No water. Return the Pall to Lily Quay."));break; }
        P.Used=Filled=true;
        Notice(TEXT("The cistern fills. Its pipes run beneath the canal."));break;
    case EProp::Rest:
        if(Enemies.ContainsByPredicate([&](const auto& E){return E.Alert && E.HP>0 && FVector::Dist(E.Pos,Nell.Pos)<800;}))
        { Notice(TEXT("Lose your pursuers first."));break; }
        if(AdvanceWatch)
        {
            Night=((Watch()+1)%4)*90.f;
            Notice(Watch()==2?TEXT("Midnight. The Sexton has come to Bell Street."):Storm()?TEXT("A downpour. Something on the eaves begins to breathe."):TEXT("The downpour passes."),5);
            break;
        }
        Check(P.Pos); Notice(TEXT("Shelter   /   Progress held here, tonics restored"));break;
    case EProp::Cache:
        P.Used=true; ++Caches; Nell.HP=MaxHealth(); Notice(TEXT("A familiar face   /   Health increased"));break;
    case EProp::Trap:
        P.Used=true;
        for(int i=0;i<Enemies.Num();i++)
            if(Enemies[i].Active && Enemies[i].HP>0 && FVector::Dist(Enemies[i].Pos,P.Pos)<1250)
                Hurt(i,68,2);
        MarkEvidence(P.Pos); Noise(P.Pos,2800); Notice(TEXT("Mechanism released   /   Nearby enemies stagger"));break;
    case EProp::Letter:
        Letter=P.Used=true;
        Notice(TEXT("Evelyn, on the lining of her coat    /    Nell, if I wake in the van, I'll knock our knock."),9);
        break;
    case EProp::Note:
        Notice(P.Pos.X< -2000? TEXT("Mrs. Vale    /    Your sister's coat is still upstairs. I had her name out of it before the burial.")
            :P.Pos.X<1450?TEXT("Order book    /    E. Vale, one mourning dress. Charged twice. Once to each daughter.")
            :P.Pos.Y< -2800?TEXT("Miss Bell    /    I ran a pipe from my beds to the flower trains. The stopcock is under the old market.")
            :P.Pos.Y>2800?TEXT("Rule IX    /    The funeral train will take no coffin until the black canopy is over the track.")
            :P.Pos.X<5000?TEXT("Survey    /    The station used to be a flower market. Sprinklers still hang above its platforms.")
            :TEXT("Inquest    /    Mr. Vesper seated me at his piano and had me repeat the noise I said I had not heard."),8);break;
    default: break;
    }
}
void FOrraSim::Refresh(const FOrraInput& I)
{
    At=Hook=-1; float Best=216, Score=-100;
    for(int j=0;j<Props.Num();j++)
    {
        const auto& P=Props[j]; float D=FVector::Dist(Nell.Pos,P.Pos);
        if(!P.Used && D<Best){At=j; Best=D;}
    }
    if(!Reel) return;
    const FVector View=FRotator(I.Pitch,I.Yaw,0).Vector();
    for(int j=0;j<Anchors.Num();j++)
    {
        const auto& A=Anchors[j];
        FVector V=A.Pos-Nell.Pos;
        if(!On(A.Gate) || V.Size()>1820 || V.Size()<185)continue;
        float Dot=FVector::DotProduct(View,V.GetSafeNormal());
        if(Dot<.22f && (V.Size2D()>410 || V.Z<100))continue;
        const FVector Start=Nell.Pos+FVector(0,0,115), End=A.Pos+FVector(0,0,175);
        if(!Clear(Start,End))
        {
            // The reel can pull over a lip but never through a building.
            if(V.Z<220)continue;
            bool Blocked=false;
            for(const auto& W:Walls)
                if(On(W.Gate) && FMath::LineBoxIntersection(W.Bounds,Start,End,End-Start)){Blocked=true;break;}
            if(Blocked)continue;
        }
        float Rank=Dot-V.Size()/5400+(V.Z>200?.23:0);
        if(I.Pitch>30 && V.Z>630)Rank+=.12f;
        if(Rank>Score){Hook=j; Score=Rank;}
    }
}
void FOrraSim::Grapple(FVector Where)
{
    Mantle=false;
    HookStart=Nell.Pos; HookEnd=Where;
    HookLeft=HookTime=FMath::Clamp(float(FVector::Dist(Where,Nell.Pos))/2020,.21f,.9f);
    Remember(EMove::Reel,(Where-Nell.Pos).GetSafeNormal());
    Nell.Vel=FVector::ZeroVector; Nell.Grounded=false; Nell.Swimming=false;
    Noise(Nell.Pos,640);
}
void FOrraSim::MoveHero(const FOrraInput& I,float Dt)
{
    auto& N=Nell;
    if(I.Grapple && Reel && Hook>=0 && HookLeft<=0 && Stun<=0 && GripCapacity()>.32f)
    {Grapple(Anchors[Hook].Pos);Effort.Action(.12f);}
    if(HookLeft<=0 && N.Grounded && I.Jump && Stun<=0)
    {
        const FVector Edge=N.Pos+I.Dir*135;
        const float Top=Ground(Edge,146);
        if(Top>N.Pos.Z+64 && !Solid({Edge.X,Edge.Y,Top},27))
        {
            // Measure the approach at ground level, including the capsule.
            // Starting flush against a box requires a later transfer across it.
            float Free=0, Blocked=1;
            for(int It=0;It<9;++It)
            {
                const float U=(Free+Blocked)*.5f;
                if(Solid(FMath::Lerp(N.Pos,Edge,U),27)) Blocked=U;
                else Free=U;
            }
            MantleRoom=FMath::Min(1.f,Free*float(FVector::Dist2D(N.Pos,Edge))/55.f);
            Mantle=true; HookStart=N.Pos; HookEnd=FVector(Edge.X,Edge.Y,Top);
            HookLeft=HookTime=.76f+.002f*(Top-float(N.Pos.Z))+.15f*(1-MantleRoom);
            MantleEntryVelocity=FVector(N.Vel.X,N.Vel.Y,0);
            Effort.Vault();
            MantleEntryYaw=N.Yaw; MantleEntryMove=MoveDrive; MantleEntryTurn=TurnDrive;
            N.Grounded=false; AirTime=0;
            Remember(EMove::Jump,I.Dir);
            Noise(N.Pos,320);
        }
    }
    if(HookLeft>0)
    {
        HookLeft=FMath::Max(0.f,HookLeft-Dt);
        const float T=1-HookLeft/HookTime;
        if(Mantle)
        {
            // Overlap the approach and transfer so the hips do not stop
            // between them. Each component enters and leaves at rest.
            auto Ease=[T](float Begin,float End)
            {
                const float U=FMath::Clamp((T-Begin)/(End-Begin),0.f,1.f);
                return U*U*U*(10+U*(6*U-15));
            };
            const float Reach=Ease(0,.605f);
            const float Cross=Ease(.60f-.22f*MantleRoom,1);
            const float Rise=Ease(.15f,.73f);
            const float MantleSettle=Ease(.73f,1);
            const float Approach=.26f*MantleRoom;
            FVector Next=FMath::Lerp(HookStart,HookEnd,Approach*Reach+(1-Approach)*Cross);
            // Integrate a decaying approach velocity, then consume the
            // displacement as the hands take the load. No frozen entry frame.
            const double Brake=FMath::Clamp(56.*MantleRoom/FMath::Max(1.,MantleEntryVelocity.Size2D()),.012,.24);
            const double Remaining=FMath::Max(0.,1.-T*HookTime/Brake);
            Next+=MantleEntryVelocity*((1-Remaining*Remaining*Remaining)*Brake/3.*(1-Reach));
            Next.Z=HookStart.Z+(HookEnd.Z-HookStart.Z+7)*Rise-7*MantleSettle;
            if(Solid(Next,27)){Next.X=N.Pos.X; Next.Y=N.Pos.Y;}
            N.Vel=(Next-N.Pos)/FMath::Max(.0001f,Dt);
            N.Pos=Next;
            const float Heading=(HookEnd-HookStart).Rotation().Yaw;
            N.Yaw=MantleEntryYaw+FMath::FindDeltaAngleDegrees(MantleEntryYaw,Heading)*Ease(0,.42f);
            const float Carry=1-Ease(0,.28f);
            MoveDrive=MantleEntryMove*Carry+.32f*(Reach-Cross);
            TurnDrive=MantleEntryTurn*Carry;
            Recoil=FVector::ZeroVector;
            if(HookLeft<=0)
            {
                Mantle=false;
                N.Vel=FVector::ZeroVector;
                const float Deck=Ground(N.Pos,8);
                N.Grounded=FMath::Abs(Deck-N.Pos.Z)<8;
                if(N.Grounded){N.Pos.Z=Deck; LandingSpeed=115; Landing=.25f;}
            }
            return;
        }
        const float ReelT=T*T*(3-2*T);
        const float Lift=FMath::Clamp(float((HookEnd-HookStart).Size2D())*.14f,39.f,182.f);
        N.Pos=FMath::Lerp(HookStart,HookEnd,ReelT)+FVector(0,0,Lift*FMath::Sin(T*PI));
        if(HookLeft<=0){ LandingSpeed=Lift*PI/HookTime; Landing=.25f; }
        MoveDrive=FMath::Cos(PI*T)*.65f; TurnDrive=0;
        Recoil=FVector::ZeroVector;
        N.Yaw=(HookEnd-HookStart).Rotation().Yaw;
        return;
    }
    N.Sneak=I.Sneak && !N.Swimming;
    const bool Sprint=I.Sprint && !N.Block && !N.Sneak && I.Dir.SizeSquared()>.01;
    const float Speed=N.Swimming?345.f:N.Sneak?161.f:N.Block?235.f:Sprint?454.f+231.f*SprintFraction():454.f;
    float Rate=Stun>0?0:Strike>0?.35f:1.f;
    const FVector Desired=I.Dir*Speed*Rate;
    if(N.Swimming && (I.Ascend || !I.Dive))
    {
        // Automatically mantle the nearest quay when swimming into the step.
        const FVector Shore=N.Pos+I.Dir*104;
        float Z=Ground(Shore,275);
        if(N.Pos.Z>-202 && Ground(N.Pos,245)<-130 && Z>=-100 && Z<70 && !Solid({Shore.X,Shore.Y,Z}))
        { Grapple({Shore.X,Shore.Y,Z});return; }
    }
    if(N.Grounded && I.Jump && Stun<=0)
    {
        N.Vel.Z=595*JumpFraction(); Effort.Jump(false); N.Grounded=false; Noise(N.Pos,320); Remember(EMove::Jump,I.Dir);
    }
    // A bounded change of velocity preserves the push off, the plant on
    // reversal and some lateral control in free fall. Dash has its own gait.
    const FVector Planar(N.Vel.X,N.Vel.Y,0);
    const bool Brake=Desired.IsNearlyZero() || (!Planar.IsNearlyZero() && (Planar|Desired)<0);
    // Keep the stopping impulse proportional to the speed at release.
    // A feathered walk takes time to settle even at low stick pressure.
    if(!Brake || Planar.IsZero())StopRate=0;
    else if(!StopRate)StopRate=FMath::Clamp(float(Planar.Size2D())*
        FMath::Lerp(6.15f,10.1f,FMath::SmoothStep(135.f,440.f,float(Planar.Size2D()))),365.f,6850.f);
    const double Accel=N.Swimming?(Brake?2420:1780):!N.Grounded?2130:
        Brake?StopRate:
        Sprint?3400.:FMath::Clamp(Desired.Size2D()*4.6+680.,940.,2860.);
    FVector V=(Desired-Planar).SizeSquared()<=FMath::Square(Accel*Dt) ?
        Desired : Planar+(Desired-Planar).GetClampedToMaxSize(Accel*Dt);
    FVector Momentum=(V-Planar)/FMath::Max(.0001f,Dt);
    auto Drive=[&](float Current,float Facing){
        float Goal=FMath::Clamp(float((Momentum|Forward(Facing))*.0005),-1.f,1.f);
        return FMath::Lerp(Current,Goal,1-FMath::Exp(-Dt*12));
    };
    MoveDrive=Drive(MoveDrive,N.Yaw);
    TurnDrive=Drive(TurnDrive,N.Yaw+90);
    N.Vel.X=V.X; N.Vel.Y=V.Y;
    // Integrate recoil separately. It decays even when the wall arrests it.
    FVector Delta=V*Dt+Recoil*((1-FMath::Exp(-Dt*10.f))*.1f);
    Recoil*=FMath::Exp(-Dt*10.f);
    if(Strike>0 && StrikeTime>0 && !StrikeDone && !N.Swimming && N.Grounded)
    {
        const float U=1-Strike/StrikeTime;
        auto Push=[&](float Stage){
            return StrikeHeavy?58*FMath::SmoothStep(.18f,.53f,Stage):
                (Combo==2?36:22)*FMath::SmoothStep(.04f,.34f,Stage);
        };
        FVector Shift=TargetDir*(Push(U)-Push(U-Dt/StrikeTime));
        if(FMath::Abs(Ground(N.Pos+Delta+Shift)-N.Pos.Z)<46) Delta+=Shift;
    }
    FVector From=N.Pos;
    for(int Axis=0;Axis<2;Axis++)
    {
        FVector P=N.Pos; P[Axis]+=Delta[Axis];
        if(!Solid(P,27)) N.Pos=P;
        else{ N.Vel[Axis]=0; Recoil[Axis]=0; }
    }
    float Floor=Ground(N.Pos,N.Grounded?48:8);
    if(N.Swimming && !Water(N.Pos)) N.Swimming=false;
    if(Water(N.Pos) && N.Pos.Z<-117 && Floor< -156 && N.Vel.Z<=0) N.Swimming=true;
    if(N.Swimming)
    {
        N.Grounded=false;
        const double WantZ=I.Dive?-350.:I.Ascend?440.:N.Pos.Z< -194?38.:0.;
        N.Vel.Z=FMath::Lerp(N.Vel.Z,WantZ,1-FMath::Exp(-Dt*9.5f));
        N.Pos.Z=FMath::Clamp(N.Pos.Z+N.Vel.Z*Dt,-662.,-185.);
        if(N.Pos.Z<=-662 || N.Pos.Z>=-185)N.Vel.Z=0;
        if(!I.Dive && Ground(N.Pos,244)>-132)
        {
            float Shelf=Ground(N.Pos,244);
            if(!Solid({N.Pos.X,N.Pos.Y,Shelf})) {N.Pos.Z=Shelf; N.Swimming=false; N.Grounded=true; N.Vel.Z=0;}
        }
    }
    else
    {
        N.Vel.Z-=1510*Dt;
        N.Pos.Z+=N.Vel.Z*Dt;
        if(N.Vel.Z<=0 && N.Pos.Z<Floor+(N.Grounded?35:0))
        {
            if(!N.Grounded && AirTime>.09f)
            {
                Landing=.25f;
                LandingSpeed=FMath::Max(0.f,float(-N.Vel.Z));
                Effort.Land(LandingSpeed,float(N.Vel.Size2D()),float(N.Vel.GetSafeNormal2D()|LastTravel),false);
            }
            if(!N.Grounded && AirTime>.35f)
            {
                Noise(N.Pos,630);
                if(Wet(N.Pos)){SplashUntil=Time+1.85f;SplashAt=N.Pos;}
            }
            N.Pos.Z=Floor; N.Vel.Z=0; N.Grounded=true; AirTime=0;
        }
        else{ N.Grounded=false; AirTime+=Dt; }
    }
    if(N.Pos.Z<-950){Return();return;}
    if(N.Swimming && N.Pos.Z< -240){ Breath-=Dt; if(Breath<=0) Nell.HP=FMath::Max(0.f,Nell.HP-10*Dt); }
    else Breath=FMath::Min(12.f,Breath+Dt*6);
    Gait+=float((N.Pos-From).Size2D())*StrideRate(float(N.Vel.Size2D()),N.Sneak?1.f:0.f);
    if((N.Pos-From).SizeSquared2D()>Dt*Dt*1600 && StepTime<=0 && (N.Grounded || N.Swimming))
    {
        StepTime=N.Swimming?.48f:N.Sneak?.51f:Sprint?.24f:N.Block?.43f:.36f;
        Noise(N.Pos,N.Sneak?87:N.Swimming?550:Sprint?960:388);
    }
    if(Stun<=0 && Strike<=0)
    {
        const FVector D=Target>=0?Enemies[Target].Pos-N.Pos:N.Block?Forward(I.Yaw):Desired;
        if(D.SizeSquared2D()>.1) N.Yaw=Turn(N.Yaw,D.Rotation().Yaw,Dt*19);
    }
}

void FOrraSim::Testimony()
{
    // One caption at the threshold of each encounter, before the first commitment.
    auto Line=[&](int Mask,bool Here,const TCHAR* Text)
    {
        if(Here && !(Arrivals&Mask) && MessageTime<=0)
        {
            Arrivals|=Mask;
            Notice(Text,4.6f);
        }
    };
    const auto P=Nell.Pos;
    Line(1,!Reel && P.X> -1490,TEXT("Mother pinned my cuffs to the table. She said I kept reaching for the bell."));
    Line(2,Reel && P.X>2460 && !Filled,TEXT("The day they brought Evelyn down, the steps appeared one by one in the rain."));
    Line(4,!GardenWon && P.Y< -2740,TEXT("Miss Bell watered the empty beds for six years. I can still see her feet in the puddles."));
    Line(8,!TrainWon && P.Y>2630,TEXT("The last train had no wheels. Every man who signed the certificate put a hand under it."));
    Line(16,P.X>8110 && !Victory,TEXT("Vesper played the first three notes. He always waited for me to play the last two."));
    Line(32,P.X>9300 && !Victory,TEXT("He made her left-handed. I was left-handed, before the lessons."));
    Line(64,P.X< -1510 && P.Z>785,TEXT("I can still make out the holes where Mother took the stitches out."));
}
