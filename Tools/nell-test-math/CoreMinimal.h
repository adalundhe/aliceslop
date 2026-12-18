#pragma once
// Scalar test adapter for check-nell-ground.cpp, outside the Unreal build.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>

constexpr float PI=3.14159265358979323846f;
using int32=int;
using SIZE_T=std::size_t;
struct FVector
{
    double X,Y,Z;
    FVector(double A=0,double B=0,double C=0):X(A),Y(B),Z(C){}
    double Size2D() const {return std::hypot(X,Y);}
    FVector GetSafeNormal2D() const {return Size2D()>0?FVector(X/Size2D(),Y/Size2D(),0):FVector();}
    double operator|(FVector V) const {return X*V.X+Y*V.Y+Z*V.Z;}
};
using FRotator=FVector;
namespace FMath
{
float Min(float A,float B){return std::min(A,B);}
float Max(float A,float B){return std::max(A,B);}
float Abs(float V){return std::abs(V);}
float Sin(float V){return std::sin(V);}
float Exp(float V){return std::exp(V);}
float UnwindRadians(float V)
{
    while(V>PI)V-=2.f*PI;
    while(V<-PI)V+=2.f*PI;
    return V;
}
float Sign(float V){return (V>0)-(V<0);}
float Square(float V){return V*V;}
float Tanh(float V){return std::tanh(V);}
float Fmod(float V,float M){return std::fmod(V,M);}
int FloorToInt(float V){return int(std::floor(V));}
float FloorToFloat(float V){return std::floor(V);}
// Hermite segment, as in Unreal: end values P0 and P1 with tangents T0 and T1.
float CubicInterp(float P0,float T0,float P1,float T1,float A)
{
    const float A2=A*A,A3=A2*A;
    return (2*A3-3*A2+1)*P0+(A3-2*A2+A)*T0+(A3-A2)*T1+(-2*A3+3*A2)*P1;
}
float Clamp(float V,float A,float B){return std::clamp(V,A,B);}
float Lerp(float A,float B,float T){return A+T*(B-A);}
float SmoothStep(float A,float B,float V)
{
    const float T=Clamp((V-A)/(B-A),0,1);
    return T*T*(3-2*T);
}
}
