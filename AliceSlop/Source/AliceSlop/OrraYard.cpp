#include "OrraSim.h"
#include "OrraYardGallery.inl"

using namespace Orra;

void FOrraSim::LayoutYard()
{
    Yard=true;
    FParse::Value(FCommandLine::Get(),TEXT("YardAmbientC="),YardAmbientC);
    Night=238.f;
    Area=TEXT("Rehearsal Yard");
    Nell.Pos=Checkpoint=FVector::ZeroVector;
    const FLinearColor Slate(.235,.257,.288), Oak(.265,.13,.061), Iron(.089,.099,.125),
        Lime(.52,.455,.356), Brass(.80,.407,.112), Teal(.082,.262,.23), Red(.36,.048,.035);
    auto Piece=[&](FVector P,FVector Size,FLinearColor C,uint8 Finish=5,double Angle=0.)
    {
        Set.Add({TEXT("box"),P,Size,FRotator(0,Angle,0),C,0,Finish});
    };
    // One definition owns render bounds, the vertical faces and walkable top.
    auto Block=[&](double X,double Y,double DX,double DY,double Top,FLinearColor C,uint8 Finish=5)
    {
        const FVector Size(DX,DY,Top);
        const FVector Mid(X+DX*.5,Y,Top*.5);
        Piece(Mid,Size,C,Finish);
        Walls.Add({FBox(Mid-Size*.5,Mid+Size*.5),0,Finish==2?EOrraBody::Wood:EOrraBody::Stone});
        Decks.Add({Mid+FVector(0,0,Top*.5),Size});
        Piece({Mid.X,Y,Top-4.5},{DX+.6,DY+.6,8},Iron,8);
        Piece({Mid.X,Y,Top-1.6},{DX+.95,DY+.95,2.5},Brass,8);
        for(int k:{-1,1})
        {
            Piece({Mid.X,Y+k*(DY*.5-5.),Top+.09},{DX-2,6,.16},Brass,8);
            Piece({Mid.X+k*(DX*.5-5.),Y,Top+.09},{6,DY-2,.16},Brass,8);
            Piece({Mid.X,Y+k*(DY*.5-10),Top*.5},{DX+.7,8,Top-12},Iron,8);
        }
    };
    auto Arrow=[&](double X,double Y,double Z,double Angle,FLinearColor C)
    {
        for(int S:{-1,1})
            Piece(FVector(X,Y,Z+.35)+Forward(Angle+90)*(S*10.),{32,4,.18},C,8,Angle-S*36.);
    };
    Piece({650,0,-19},{3500,3400,38},Slate,1);
    Decks.Add({{650,0,0},{3500,3400,38}});
    // Contrasting metre marks expose drift under a planted boot.
    for(int j=-16;j<=16;j++)Piece({650,j*100.,.04},{3500,1.55,.08},Iron,8);
    for(int j=-10;j<=23;j++)Piece({j*100.,0,.04},{1.55,3400,.08},Iron,8);
    for(double Y:{-620.,0.})
    {
        for(int Side:{-1,1})Piece({172,Y+Side*106,.17},{688,3.2,.14},Y==0?Brass:Teal,8);
        for(int k=0;k<3;++k)Arrow(315.+44*k,Y,0,0,Y==0?Brass:Lime);
    }
    // Beyond the starting lanes, a running gap connects two walkable decks.
    Block(540,0,64,350,95,Oak,2);
    Block(1270,0,510,518,222,Slate);
    Block(540,-620,472,422,300,Slate);
    Block(1330,-620,450,422,300,Slate);
    Block(1970,-350,322,962,208,Oak,2);
    Block(1400,650,380,340,110,Oak,2);
    for(double X:{843.,896.,949.})Arrow(X,-620,300,0,Brass);
    Arrow(1360,-620,300,180,Brass);
    Arrow(1350,0,222,180,Brass);
    for(double X:{540.,1330.})
    {
        Ladders.Add({{X,-620,0},{1,0,0},300.f});
        for(int Side:{-1,1})
        {
            Piece({X-7,-620.+Side*30.,150},{8,7,300},Iron,8);
            Piece({X-11,-620.+Side*30.,150},{1,4,300},Brass,8);
        }
        for(int k=1;k<=10;k++)Piece({X-7,-620,30.*k},{6,60,5},Lime,8);
    }
    // A thin wet surface with a brass rim. Crossing it wets the lower layers first.
    Piece({-250,-1530,.20},{1100,340,.18},FLinearColor(.074,.237,.315),8);
    for(int Side:{-1,1})
    {
        Piece({-250,-1530.+Side*166,.36},{1100,6,.16},Teal,8);
        Piece({-250.+Side*547,-1530,.36},{6,340,.16},Brass,8);
    }
    OrraYardGallery::Build(*this);
    const FVector Centre(320,954,0);
    for(int k=0;k<64;++k)
    {
        const double A=k*360./64.;
        Piece(Centre+Forward(A)*493.+FVector(0,0,.23),{8,48,.16},k%4?Red:Brass,8,A);
        Piece(Centre+Forward(A)*474.+FVector(0,0,.23),{2.5,47,.16},Brass,8,A);
    }
    auto& Partner=Enemies.AddDefaulted_GetRef();
    Partner.Pos=Partner.Home=Centre+FVector(124,0,0);
    Partner.Kind=EKind::Watch;
    Partner.Active=Partner.Visible=Partner.Alert=Partner.Vulnerable=true;
    Partner.HP=Partner.MaxHP=99999.f;
    Partner.Width=62.f;
    Partner.Reach=193.f;
    Partner.Yaw=180;
    Partner.Move=0;
}

void FOrraSim::YardReset()
{
    *this=FOrraSim{};
    LayoutYard();
}

// The practice partner waits in the ring. It cannot chase a climber or
// interrupt a traversal experiment on the other side of the room.
void FOrraSim::YardPartner(float Dt)
{
    if(Enemies.IsEmpty())return;
    auto& E=Enemies[0];
    E.Timer=FMath::Max(0.f,E.Timer-Dt);
    E.HitFlash=FMath::Max(0.f,E.HitFlash-Dt);
    E.HP=E.MaxHP;
    const FVector Ring(320,954,0), To=Nell.Pos-E.Pos;
    const float Range=To.Size2D();
    const bool Spar=FVector::Dist2D(Nell.Pos,Ring)<508 && FMath::Abs(Nell.Pos.Z)<155 && !Attached();
    auto State=[&](EAct Act,float Seconds){E.State=Act; E.Timer=E.Duration=Seconds;};
    auto Drive=[&](FVector Delta)
    {
        const FVector Next=E.Pos+Delta;
        if(FVector::Dist2D(Next,Ring)<390 && !YardBlocked(Next,45))E.Pos=Next;
    };
    Drive(E.Recoil*Dt);
    E.Recoil*=FMath::Exp(-Dt*9);
    const bool Paused=E.State==EAct::Stun && E.Timer>0;
    if(!Spar)
    {
        State(EAct::Idle,0);
        BeatsLeft=Measure=0;
        Drive((E.Home-E.Pos).GetClampedToMaxSize(190.*Dt));
        E.Yaw=Turn(E.Yaw,180.f,Dt*4);
        return;
    }
    if(Paused) { /* Maintain separation through the opening. */ }
    else if(E.State==EAct::Wind)
    {
        if(E.Timer<=0){State(EAct::Swing,.285f);E.Connected=false;}
    }
    else if(E.State==EAct::Swing)
    {
        if(!E.Connected)
        {
            E.Connected=true;
            const bool InRange=Range<=E.Reach && FMath::Abs(To.Z)<110 && (Forward(E.Yaw)|To.GetSafeNormal2D())>.47;
            const float Elapsed=DodgeTime-Dash;
            if(Dash>0 && IFrames>0 && Elapsed>=.035f && Range<E.Reach+32 &&
               FMath::Abs(To.Z)<100 && FVector::Dist2D(E.Aim,E.Pos)<E.Reach)
            {
                ++YardAvoids; LinkBeat(.17f);
                FollowBeat=Dash+.24f;
            }
            else if(InRange)HitNell(0,12,19,true);
        }
        if(E.State==EAct::Swing && E.Timer<=0)
        {
            if(BeatsLeft>0 && Range<=E.Reach+14)
            {
                --BeatsLeft;
                E.Move=E.Move==0?2:0;
                E.Aim=Nell.Pos;
                E.Yaw=To.Rotation().Yaw;
                State(EAct::Wind,BeatsLeft?.31f:.45f);
            }
            else State(EAct::Recover,1.06f);
        }
    }
    else if(E.State!=EAct::Recover || E.Timer<=0)
    {
        E.Yaw=Turn(E.Yaw,To.Rotation().Yaw,Dt*9);
        if(Range>149)
        {
            State(EAct::Seek,0);
            Drive(To.GetSafeNormal2D()*(134*Dt));
        }
        else if((Forward(E.Yaw)|To.GetSafeNormal2D())>.87)
        {
            E.Aim=Nell.Pos;
            E.Parryable=true;
            E.Move=(++E.Pattern%2)?0:2;
            BeatsLeft=Measure++%3;
            State(EAct::Wind,E.Move==0?.87f:.64f);
        }
    }
    if(Range<78 && FMath::Abs(To.Z)<125 && Dash<=0)
    {
        FVector D=To.GetSafeNormal2D();
        if(D.IsNearlyZero())D=Forward(E.Yaw);
        const FVector Next=Nell.Pos+D*FMath::Min(78.f-Range,620.f*Dt);
        if(!YardBlocked(Next))Nell.Pos=Next;
    }
}

#include "OrraWork.inl"

void FOrraSim::YardStep(const FOrraInput& I,float Dt)
{
    YardRhythm(Dt);
    if(!Enemies.IsValidIndex(Target) || FVector::Dist(Nell.Pos,Enemies[Target].Pos)>1050 ||
        !Clear(Nell.Pos+FVector(0,0,126),Enemies[Target].Pos+FVector(0,0,93)))Target=-1;
    if(HurtFlash<=0)Nell.HP=FMath::Min(100.f,Nell.HP+Dt*9.f);
    if(Attached() || DashRollTime>=0.f)
    {
        Strike=Held=Parry=Dash=EvadeQueue=0;
        FootBuffer=GuardBuffer=AttackBuffer=FollowBeat=0;
        Nell.Block=PrevGuard=false;
        Target=-1;
    }
    else Battle(I,Dt);
    YardMove(I,Dt);
    UpdateEffort(Dt);
    YardPartner(Dt);
    if(Nell.HP<=0 || Nell.Pos.Z< -350)YardReset();
}


// A link is permission to reserve the next movement through the feet's
// recovery. The reservation does not cut the current pose short.
bool FOrraSim::LinkOpen() const
{
    if(!Yard || Stun>0 || Attached())return false;
    if(Strike>0)return StrikeDone && Strike<=.155f;
    if(Dash>0)return Dash<=.14f;
    return FollowBeat>0 && Settle<=.13f;
}

void FOrraSim::YardRhythm(float Dt)
{
    for(float* Clock:{&GuardDelay,&Settle,&BeatGlow,&StringTime,&PoiseTime,&FollowBeat,
                      &GuardBuffer,&AttackBuffer,&FootBuffer,&Opening})
        *Clock=FMath::Max(0.f,*Clock-Dt);
    if(StringTime<=0)Chain=0;
    if(PoiseTime<=0)Pressure=FMath::Max(0.f,Pressure-.154f*Dt);
}

void FOrraSim::LinkBeat(float Amount)
{
    // Only an actual interaction can add pressure. Empty steps can keep
    // time, but never refund effort or break the partner's balance.
    ++Chain;
    BeatGlow=.26f;
    StringTime=1.26f;
    if(Amount<=0 || Opening>0 || Enemies.IsEmpty())return;
    PoiseTime=1.25f;
    Pressure+=Amount+FMath::Min(3,Chain-1)*.024f;
    if(Pressure<1.f)return;
    FOrraEnemy& Partner=Enemies[0];
    Partner.State=EAct::Stun;
    Partner.Duration=Partner.Timer=Opening=1.55f;
    Partner.Vulnerable=true;
    BeatsLeft=0;
    Pressure=0;
}
