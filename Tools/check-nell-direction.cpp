// Standalone input and target checks. Run from the project root:
// c++ -std=c++17 Tools/check-nell-direction.cpp -o /tmp/check-nell-direction && /tmp/check-nell-direction
#include "../AliceSlop/Source/AliceSlop/OrraDirectionInput.h"
#include "../AliceSlop/Source/AliceSlop/OrraEvasionTransfer.h"
#include <cstdio>
#include <cstdlib>

namespace
{
// Supply the two vector operations and the camera basis normally supplied
// by Unreal. Input mixing, boot choice and arc selection are production code.
struct XY
{
    double X,Y;
    XY operator*(double K) const {return {X*K,Y*K};}
    XY& operator*=(double K) {return *this=*this*K;}
    XY operator+(XY V) const {return {X+V.X,Y+V.Y};}
    double operator|(XY V) const {return X*V.X+Y*V.Y;}
    XY GetClampedToMaxSize(double Cap) const
    {
        const double Size=std::hypot(X,Y);
        return Size>Cap?*this*(Cap/Size):*this;
    }
    bool Near(XY V) const {return std::hypot(X-V.X,Y-V.Y)<1.e-6;}
};
XY View(float Degrees)
{
    const double Angle=Degrees*std::acos(-1.)/180.;
    return {std::cos(Angle),std::sin(Angle)};
}
struct Input
{
    XY Dir{};
    float Yaw=0,ForwardAxis=0,RightAxis=0;
    bool Sprint=false,Sneak=false;
};

void Require(bool Good,const char* Check,int Line)
{
    if(Good)return;
    std::fprintf(stderr,"Directional regression failed at line %d: %s\n",Line,Check);
    std::exit(1);
}
#define CHECK(C) Require((C),#C,__LINE__)

void CheckControls()
{
    using Orra::FMoveAxes;
    Input Move;
    auto Dead=FMoveAxes::Read(true,true,true,true,.09,-.1);
    Dead.Apply(Move,37,View,true);
    CHECK(!Dead.StickActive && Move.Dir.Near({0,0}));
    auto Barely=FMoveAxes::Read(false,false,false,false,.10,-.10);
    Barely.Apply(Move,0,View,true);
    CHECK(Barely.StickActive && Move.Dir.Near({.1,-.1}));
    // Combine keyboard and analog before the radial cap. Traverse uses
    // independent saturated axes even when the world heading is diagonal.
    auto Mixed=FMoveAxes::Read(true,false,false,true,.5,.5);
    Mixed.Apply(Move,0,View,true);
    CHECK(Move.Dir.Near({3/std::sqrt(10.),-1/std::sqrt(10.)}));
    CHECK(Move.ForwardAxis==1 && Move.RightAxis==-.5f);
    auto Half=FMoveAxes::Read(false,false,false,false,-.3,.4);
    Half.Apply(Move,90,View,true);
    CHECK(Move.Dir.Near({-.4,-.3}));
    for(int Mode=0;Mode<4;++Mode)
    {
        auto Test=Move;
        Test.Sneak=Mode==1;
        Test.Sprint=Mode==2;
        FMoveAxes::ApplyJog(Test,true,Mode==3);
        CHECK(Test.Dir.Near(Move.Dir*(Mode==0?.55:1.)));
        CHECK(Test.Sprint==(Mode==0 || Mode==2));
        CHECK(Test.ForwardAxis==Move.ForwardAxis && Test.RightAxis==Move.RightAxis);
    }
    Input Outside;
    Mixed.Apply(Outside,0,View,false);
    CHECK(Outside.ForwardAxis==0 && Outside.RightAxis==0);
}

void CheckBound()
{
    using Bound=Orra::FShortBound;
    CHECK(Bound::Travel(0.)==0. && Bound::Travel(1.)==1.);
    for(int Tick=1;Tick<=1000;++Tick)
    {
        const float U=Tick/1000.f, P=(Tick-1)/1000.f;
        const double Distance=Bound::Travel(U)-Bound::Travel(P);
        CHECK(Distance>=0.);
        if(P>=Bound::Release && U<=Bound::Catch)
            CHECK(std::abs(Distance-(U-P)/.604)<1.e-7);
        for(bool Lead:{false,true})
            CHECK(Bound::Sweep(U,Lead)>=Bound::Sweep(P,Lead));
    }
    // On the vertical axis a switch from leg extension to a moving
    // root must preserve velocity on both sides of the join.
    for(float Wet:{0.f,1.f})
    {
        auto Hip=[&](float U){
            const double Air=(U-Bound::Release)*.80;
            const double Height=U>Bound::Release && U<Bound::Catch?
                680.*Air*(.300-Air):0.;
            return Height+Bound::Compression(U,.80f,1360.f,Wet);
        };
        // The step ends in a shallow crouch and the settle that follows
        // stands her up. See the evasion record in Nell-Movement.md.
        CHECK(std::abs(Hip(0.f))<.001 && std::abs(Hip(1.f)+Bound::Stand)<.001);
        CHECK(Hip(Bound::Low)<-12. && Hip(Bound::Absorb)<-16.5);
        // The drop before the push and the arrest of the final rise stay
        // within Yard gravity, or 12% over it in a soaked dress. Sample
        // well inside each phase.
        for(float At:{.03f,.10f,.20f,.87f,.93f,.985f})
        {
            const double Span=.0025;
            const double Curve=(Hip(At+Span)-2.*Hip(At)+Hip(At-Span))/(Span*Span*.80*.80);
            CHECK(Curve>-1360.*(1.02+.12*Wet));
        }
        CHECK(std::abs(Hip(.5f)-Hip(Bound::Release)-15.07968)<.001);
        for(float Gate:{Bound::Release,Bound::Catch})
        {
            const double Before=(Hip(Gate)-Hip(Gate-.0005f))/.0004;
            const double After=(Hip(Gate+.0005f)-Hip(Gate))/.0004;
            CHECK(std::abs(Before-After)<1.);
        }
    }
}

// Expected transfers in thousandths of the action, with lift in cm.
// Each foot must hold its current target through support, switch at
// liftoff and end with a planted target at the full travel distance.
struct Window { int Off,Down,Fraction,Lift; };
void CheckFoot(const Orra::FEvasionLane& Lane,bool Rolling,bool Burst,bool Left,
               Window Initial,Window Next={})
{
    const bool First=Lane.Lead()==(Left?1.f:-1.f);
    for(int Tick=0;Tick<=1000;++Tick)
    {
        const auto Arc=Lane.Transfer(Rolling,Burst,First,Tick/1000.f);
        const Window Want=Next.Off && Tick>=Next.Off?Next:Initial;
        CHECK(Arc.Off==Want.Off/1000.f && Arc.Down==Want.Down/1000.f);
        CHECK(Arc.Fraction==Want.Fraction/1000.f && Arc.Lift==Want.Lift);
        CHECK(0<Arc.Off && Arc.Off<Arc.Down && Arc.Down<1);
        if(Tick==1000)CHECK(Arc.Fraction==1);
    }
}
}

int main()
{
    CheckControls();
    CheckBound();
    // W, W+D, D, S+D, S, S+A, A, W+A. Actor initially faces the view.
    constexpr int Along[]={1,1,0,-1,-1,-1,0,1};
    constexpr int Across[]={0,1,1,1,0,-1,-1,-1};
    int Cases=0;
    for(float Yaw:{0.f,37.f,-90.f,179.f,395.f})
    for(bool Stick:{false,true})
    for(int K=0;K<8;++K)
    {
        const int F=Along[K],R=Across[K];
        const double Length=std::hypot(F,R);
        const auto Raw=Orra::FMoveAxes::Read(!Stick && F>0,!Stick && F<0,!Stick && R>0,!Stick && R<0,
            Stick?F/Length:0.,Stick?R/Length:0.);
        Input Cmd;
        Raw.Apply(Cmd,Yaw,View,true);
        CHECK(Cmd.Dir.Near(View(Yaw+45*K)) && Cmd.Yaw==Yaw);
        CHECK(Cmd.ForwardAxis==float(Stick?F/Length:F) && Cmd.RightAxis==float(Stick?R/Length:R));
        const auto Lane=Orra::FEvasionLane::Project(Cmd.Dir,View(Yaw),View(Yaw+90));
        const bool Left=K==0 || K>=5;
        CHECK(Lane.Lead()==(Left?1.f:-1.f) && Lane.Lateral()==(R!=0));
        CheckFoot(Lane,false,false,Left,{90,710,1000,9});
        CheckFoot(Lane,false,false,!Left,{335,890,1000,12});
        CheckFoot(Lane,true,false,Left,{90,758,1000,7});
        CheckFoot(Lane,true,false,!Left,{170,826,1000,10});
        if(R)
        {
            CheckFoot(Lane,false,true,Left,{48,390,435,9},{515,802,1000,7});
            CheckFoot(Lane,false,true,!Left,{190,493,490,7},{628,944,1000,9});
        }
        else
        {
            CheckFoot(Lane,false,true,Left,{43,389,450,11},{475,930,1000,8});
            CheckFoot(Lane,false,true,!Left,{197,766,1000,14});
        }
        ++Cases;
    }
    // A rotated camera can turn a straight key into a side transfer.
    for(float Degrees:{-12.f,-11.f,11.f,12.f})
    {
        Input Cmd;
        Orra::FMoveAxes::Read(true,false,false,false,0,0).Apply(Cmd,Degrees,View,true);
        const auto Lane=Orra::FEvasionLane::Project(Cmd.Dir,View(0),View(90));
        CHECK(Lane.Lateral()==(std::abs(Degrees)==12));
        CHECK(Lane.Lead()==(Degrees==12?-1.f:1.f));
    }
    std::printf("PASS %d directional cases, %d boot target samples and input edge cases\n",Cases,Cases*6*1001);
}
