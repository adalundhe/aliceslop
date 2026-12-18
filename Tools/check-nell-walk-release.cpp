// Offline check of the production foot curve against measured hip motion.
// It doesn't simulate the final IK, toe deformation or cloth.
#include "../AliceSlop/Source/AliceSlop/OrraWalkRelease.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
using Orra::FWalkRelease;
void Require(bool Ok,const char* Why)
{
    if(!Ok)throw std::runtime_error(Why);
}

// Station 3 follows the straight dry lane. The walking half-step, stance
// angle and speed come from FYardStride. Verify live poses separately.
constexpr double Pi=3.141592653589793;
constexpr double Step=.585*118.;
constexpr double Span=Step*1.728/Pi;
constexpr double Sweep=2*(Step-Span);
double Progress(double U)
{
    return FWalkRelease::Reach(float(U),float(Span),float(Sweep))+Span+Sweep*U;
}

struct FFrame
{
    double Root=0;
    std::array<double,37> Rest{};
    bool View=false,Pose=false;
};

double Flex(const FFrame& F,int Hip,double X)
{
    const auto& P=F.Rest;
    double A=0,B=0,D=X*X;
    for(int I=Hip;I<Hip+3;++I)
    {
        A+=std::pow(P[I+3]-P[I],2);
        B+=std::pow(P[I+6]-P[I+3],2);
        if(I!=Hip)D+=std::pow(P[I+6]-P[I],2);
    }
    Require(A>0 && B>0,"Missing segments");
    return std::acos(std::clamp((D-A-B)/(2*std::sqrt(A*B)),-1.,1.))*180/Pi;
}

void Inspect(const char* Log)
{
    std::ifstream In(Log);
    Require(In.good(),"Missing Station 3 review log");
    std::vector<FFrame> Frames(480);
    bool Station=false;
    for(std::string Line;std::getline(In,Line);)
    {
        if(Line.find("YARD_REVIEW_STATION 3 480")!=std::string::npos)Station=true;
        const auto Start=Line.find("YARD_");
        if(Start==std::string::npos)continue;
        std::istringstream Row(Line.substr(Start));
        std::string Kind;
        int N;
        if(!(Row>>Kind>>N) || N<0 || N>=480)continue;
        auto& F=Frames[N];
        if(Kind=="YARD_VIEW")F.View=bool(Row>>F.Root);
        if(Kind=="YARD_REST")
        {
            for(double& V:F.Rest)Require(bool(Row>>V) && std::isfinite(V),"Invalid pose");
            F.Pose=true;
        }
    }
    Require(Station,"Expected Station 3");
    for(const auto& F:Frames)Require(F.Pose && F.View && std::isfinite(F.Root),"Incomplete log");

    // Hold the recorded pelvis, lane and ankle height fixed. Substitute
    // only the forward movement of the tread from each departing footprint.
    for(int StepIndex=0;StepIndex<7;++StepIndex)
    {
        const double Off=Frames.front().Root+Span+Step*StepIndex;
        const int H=StepIndex%2?28:19;
        const int N=int(std::find_if(Frames.begin(),Frames.end(),
            [Off](const FFrame& F){return F.Root>=Off;})-Frames.begin());
        Require(N>=8 && N+12<480,"Missing release");
        const auto& Last=Frames[N-1];
        const double Foot=Last.Root+Last.Rest[H+6];
        double Before=0,Recorded=180,Estimate=180;
        for(int I=N-4;I<N+10;++I)
        {
            const auto& F=Frames[I];
            const double X=F.Rest[H+6]-F.Rest[H];
            if(I<N)Before=std::max(Before,Flex(F,H,X));
            else
            {
                const double U=(F.Root-Off)/Sweep;
                const double Predicted=Foot+Progress(U)-F.Root-F.Rest[H];
                Recorded=std::min(Recorded,Flex(F,H,X));
                Estimate=std::min(Estimate,Flex(F,H,Predicted));
            }
        }
        std::printf("f%d %c  recorded extension %.2f deg  curve estimate %.2f deg\n",
            N,H==19?'L':'R',Before-Recorded,Before-Estimate);
        Require(Before-Estimate<=12,"Projected release still extends the rear knee too far");
    }
}
}

int main(int argc,char** argv)
try
{
    Require(argc==2,"Supply NellReviewStation3.log");
    Require(std::abs(Progress(0))<.001 && std::abs(Progress(1)-2*Step)<.001,"Bad contact");
    double Peak=0;
    for(int I=1;I<=1000;++I)
    {
        const double Speed=(Progress(.001*I)-Progress(.001*(I-1)))*118000/Sweep;
        Require(Speed>=-.05 && Speed<=411,"Non-monotonic or over-speed swing");
        Peak=std::max(Peak,Speed);
    }
    for(double U:{0.,.125,.5,1.})
    {
        const double Left=U>0?Progress(U)-Progress(U-.001):0;
        const double Right=U<1?Progress(U+.001)-Progress(U):0;
        Require(std::abs(Left-Right)*118000/Sweep<5,"Velocity jump");
    }
    std::printf("Footprint speed peaks at %.1f cm/s\n",Peak);
    Inspect(argv[1]);
    return 0;
}
catch(const std::exception& E)
{
    std::fprintf(stderr,"%s\n",E.what());
    return 1;
}
