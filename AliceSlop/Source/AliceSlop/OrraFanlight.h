#pragma once
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

// One set of fixtures for every camera and for a player walking into or
// away from the arcade. Centimetres, fixed in the Yard's world coordinates.
namespace OrraFanlight
{
inline bool Enabled()
{
    static const bool On=FParse::Param(FCommandLine::Get(),TEXT("YardFanlight"));
    return On;
}
inline float Option(const TCHAR* Key,float Default=0.f)
{
    FParse::Value(FCommandLine::Get(),Key,Default);
    return FMath::Clamp(Default,0.f,1.f);
}
inline float Rain(){static const float Rate=Option(TEXT("YardRain=")); return Rate;}
inline float Wind(){static const float Rate=Option(TEXT("YardWind=")); return Rate;}
inline float Damp(){static const float Rate=Option(TEXT("YardDamp=")); return Rate;}
inline const FVector Mark(-660,-810,0);

struct FLamp
{
    FVector At,Aim;
    float Width,Height,Power,Reach;
    FLinearColor Colour;
    float Diffuse;
    bool Glazed;
};
inline const FLamp Lights[]={
    // Open court beyond the west arcade, west wing bay 2, reflected
    // brick and worn paving. Leave the sheltered south cheek in shadow.
    {{-398,-657,318},{-650,-807,137},194,236,10900,657,{.66,.80,1},.66f,true},
    {{-1031,-486,312},{-614,-819,164},155,255,13600,872,{1,.403,.158},.51f,true},
    {{-579,-920,40},{-657,-802,144},171,111,131,239,{.67,.39,.32},1.f,false},
    // Return from the upper clerestory and the edge of the flight of steps.
    {{-240,-237,510},{-315,-764,108},268,224,4380,803,{.46,.64,1},.83f,false},
    {{-409,-1664,332},{-245,-1130,95},165,267,10740,944,{1,.515,.237},.8f,true},
    {{890,-1664,340},{538,-797,245},171,263,15600,1250,{1,.59,.28},.85f,true},
    {{1751,-1664,339},{1340,-817,240},161,244,14300,1180,{1,.5,.24},.83f,true},
    {{-1030,484,315},{-425,239,170},166,246,12900,1100,{1,.475,.226},.79f,true},
    {{176,1660,335},{250,912,110},172,264,16800,1190,{1,.514,.233},.8f,true},
    {{1659,1660,335},{1278,941,175},170,260,15200,1150,{1,.532,.248},.8f,true},
    {{2370,-850,311},{1870,-393,351},178,264,14050,1030,{1,.496,.216},.8f,true},
    {{2290,663,685},{1490,94,192},215,260,11900,1280,{.46,.65,1},.83f,false},
    {{341,228,457},{-105,-80,120},227,292,11600,1020,{.71,.81,1},.75f,false},
    // Reflect the bright lower pane within the opening. Specular subdivision only.
    {{-385,-751,215},{-657,-804,154},25,32,313,573,{.89,.94,1},0.f,false},
    // West reading lamp and the cool return over the opposite pier.
    {{-1037,-909,192},{-617,-814,147},75,97,5100,674,{1,.393,.12},.38f,false},
    {{-873,-1018,314},{-568,-739,137},94,163,3340,704,{.38,.53,.82},.57f,false}
};

// The projected aperture, smooth reach and three sight lines approximate
// light at the eye independently of camera exposure and temporal history.
template<class World>
inline void ReadLight(const World& S,FVector Sight,FVector Facing,float& Lux,FVector& Incident)
{
    Lux=.032f;
    Incident=FVector(0,0,.008);
    for(const auto& L:Lights)
    {
        const FVector D=L.At-Sight;
        const double R2=D.SizeSquared(), Limit=L.Reach*L.Reach;
        if(R2>=Limit)continue;
        const FVector Unit=D.GetSafeNormal();
        const double Angle=FMath::Max(0.,Unit|(L.At-L.Aim).GetSafeNormal());
        if(Angle<=0.)continue;
        const double Face=FMath::SmoothStep(-.28,.66,Facing|Unit);
        const double Brow=1.-.84*FMath::SmoothStep(.54,.93,Unit.Z);
        const FVector Half=FVector::CrossProduct(Unit,FVector::UpVector).GetSafeNormal()*(L.Width*.34);
        const double Open=(S.Clear(Sight,L.At)?.5:0.)+(S.Clear(Sight,L.At+Half)?.25:0.)+(S.Clear(Sight,L.At-Half)?.25:0.);
        const double Power=L.Power*L.Diffuse*Open*Angle*FMath::Square(1.-R2/Limit)/(3200.+R2);
        Lux+=float(10.*Power*(.025+.975*Face)*Brow);
        Incident+=Unit*(7.*Power*(.35+.65*Face));
    }
}

// 36 mm horizontal gate. Blend optical length and focus independently of
// the wall-constrained boom. Wheel stops are available during ordinary play.
struct FLens
{
    float Mm,Stop,Face,Framing;
    double AimDrop;
    explicit FLens(float Z)
    {
        auto Band=[=](float A,float B){return 1.f-FMath::SmoothStep(A,B,Z);};
        float Close=Band(230,348),Talk=Band(120,230),Head=Band(70,120),Detail=Band(56,70);
        Mm=36+14*Close+25*Talk+21*Head+24*Detail;
        Stop=8-2.4f*Close-1.6f*Talk-.8f*Head+.9f*Detail;
        Face=Band(133,233);
        Framing=Band(113,301);
        AimDrop=1.6+7.5*(1.-Head)-1.*Detail;
    }
};
}
