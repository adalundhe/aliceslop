#pragma once

// Narrow math adapter for shared engine compatibility headers. Their quaternions are
// XYZW and their rotators use degrees with reversed pitch and roll signs.
#include <simd/simd.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <vector>

using int32 = int32_t;
using uint32 = uint32_t;
using SIZE_T = std::size_t;
using FName = std::string_view;
#define TEXT( a ) a
inline constexpr float PI = 3.14159265358979323846f;
#define UE_ARRAY_COUNT( a ) int( std::size( a ) )

template <class T> struct TArray : std::vector<T> {
	bool IsEmpty() const { return this->empty(); }
	void SetNum( int n ) { this->resize( n ); }
	bool IsValidIndex( int i ) const { return i >= 0 && size_t( i ) < this->size(); }
};

struct FVector {
	double X, Y, Z;
	constexpr FVector( double x = 0, double y = 0, double z = 0 ) : X( x ), Y( y ), Z( z ) {}
	static const FVector ZeroVector, ForwardVector;
	simd_double3 xyz() const { return { X, Y, Z }; }
	double operator[]( int i ) const { return i == 0 ? X : i == 1 ? Y : Z; }
	FVector operator-() const { return { -X, -Y, -Z }; }
	FVector& operator+=( FVector b ) { return *this = *this + b; }
	FVector& operator-=( FVector b ) { return *this = *this - b; }
	static double Dist( FVector a, FVector b ) { return ( a - b ).Size(); }
	static double Distance( FVector a, FVector b ) { return Dist( a, b ); }
	FVector operator+( FVector b ) const { return { X + b.X, Y + b.Y, Z + b.Z }; }
	FVector operator-( FVector b ) const { return { X - b.X, Y - b.Y, Z - b.Z }; }
	FVector operator*( double t ) const { return { X * t, Y * t, Z * t }; }
	FVector operator/( double t ) const {
		return ( t == 0.0 || !std::isfinite( t ) ) ? ZeroVector : ( *this * ( 1.0 / t ) );
	}
	double operator|( FVector b ) const { return X * b.X + Y * b.Y + Z * b.Z; }
	double SizeSquared() const { return *this | *this; }
	double Size() const { return std::sqrt( SizeSquared() ); }
	double Size2D() const { return std::hypot( X, Y ); }
	bool IsNearlyZero() const { return std::max( { std::abs( X ), std::abs( Y ), std::abs( Z ) } ) <= .0001; }
	FVector GetSafeNormal( double tol = 1.e-8, FVector fallback = ZeroVector ) const {
		const double n = SizeSquared();
		return n < tol ? fallback : *this / std::sqrt( n );
	}
	FVector GetSafeNormal2D() const { return FVector( X, Y, 0 ).GetSafeNormal(); }
	FVector GetClampedToMaxSize( double limit ) const {
		return SizeSquared() > limit * limit ? GetSafeNormal() * limit : *this;
	}
};
inline constexpr FVector FVector::ZeroVector{ 0, 0, 0 };
inline constexpr FVector FVector::ForwardVector{ 1, 0, 0 };

struct FRotator;
struct FQuat {
	double X, Y, Z, W;
	static const FQuat Identity;
	constexpr FQuat( double x = 0, double y = 0, double z = 0, double w = 1 )
		: X( x ), Y( y ), Z( z ), W( w ) {}
	FQuat( simd_quatd q ) : FQuat( q.vector.x, q.vector.y, q.vector.z, q.vector.w ) {}
	FQuat( FVector axis, double angle ) : FQuat( simd_quaternion( angle, axis.xyz() ) ) {}
	simd_quatd q() const { return simd_quaternion( simd_double4{ X, Y, Z, W } ); }
	FQuat operator+( FQuat b ) const { return { X + b.X, Y + b.Y, Z + b.Z, W + b.W }; }
	FQuat operator-( FQuat b ) const { return { X - b.X, Y - b.Y, Z - b.Z, W - b.W }; }
	FQuat operator*( double t ) const { return { X * t, Y * t, Z * t, W * t }; }
	FQuat operator*( FQuat b ) const { return simd_mul( q(), b.q() ); }
	FQuat& operator*=( FQuat b ) { return *this = *this * b; }
	double operator|( FQuat b ) const { return X * b.X + Y * b.Y + Z * b.Z + W * b.W; }
	double SizeSquared() const { return *this | *this; }
	FQuat GetNormalized() const { return simd_normalize( q() ); }
	void Normalize() { *this = GetNormalized(); }
	FQuat Inverse() const { return simd_conjugate( q() ); }
	FVector RotateVector( FVector v ) const {
		const auto p = simd_act( q(), v.xyz() );
		return { p.x, p.y, p.z };
	}
	static FQuat Slerp( FQuat a, FQuat b, double t ) { return simd_slerp( a.q(), b.q(), t ); }
	static FQuat FastLerp( FQuat a, FQuat b, double t ) {
		return a * ( ( a | b ) < 0 ? t - 1 : 1 - t ) + b * t;
	}
	FRotator Rotator() const;
	FVector ToRotationVector() const {
		const FVector v( X, Y, Z );
		const double r = v.Size();
		return v * ( r < 1.e-12 ? 2. : 2. * std::atan2( r, W ) / r );
	}
	static FQuat MakeFromRotationVector( FVector v ) {
		const double angle = v.Size();
		return angle < 1.e-12 ? Identity : FQuat( v / angle, angle );
	}
	static FQuat FindBetweenNormals( FVector a, FVector b ) { return simd_quaternion( a.xyz(), b.xyz() ); }
	static FQuat FindBetweenVectors( FVector from, FVector to ) {
		if ( from.IsNearlyZero() || to.IsNearlyZero() )
			return Identity;
		return simd_quaternion( simd_normalize( from.xyz() ), simd_normalize( to.xyz() ) );
	}
};
inline constexpr FQuat FQuat::Identity{ 0, 0, 0, 1 };

struct FRotator {
	double Pitch, Yaw, Roll;
	static const FRotator ZeroRotator;
	static double NormalizeAxis( double x ) { return std::remainder( x, 360. ); }
	constexpr FRotator( double p = 0, double y = 0, double r = 0 ) : Pitch( p ), Yaw( y ), Roll( r ) {}
	FRotator operator*( double t ) const { return { Pitch * t, Yaw * t, Roll * t }; }
	FRotator& operator+=( FRotator b ) {
		Pitch += b.Pitch;
		Yaw += b.Yaw;
		Roll += b.Roll;
		return *this;
	}
	FQuat Quaternion() const {
		constexpr double rad = M_PI / 180.;
		return FQuat( { 0, 0, 1 }, Yaw * rad ) * FQuat( { 0, 1, 0 }, -Pitch * rad ) *
			   FQuat( { 1, 0, 0 }, -Roll * rad );
	}
};
inline constexpr FRotator FRotator::ZeroRotator{};
inline FRotator FQuat::Rotator() const {
	const double k = 180. / M_PI;
	return { k * std::asin( std::clamp( 2 * ( X * Z - W * Y ), -1., 1. ) ),
			 k * std::atan2( 2 * ( W * Z + X * Y ), 1 - 2 * ( Y * Y + Z * Z ) ),
			 -k * std::atan2( 2 * ( W * X + Y * Z ), 1 - 2 * ( X * X + Y * Y ) ) };
}
struct FTransform {
	FQuat rotation;
	FVector position;
	static const FTransform Identity;
};
inline constexpr FTransform FTransform::Identity{};

namespace FMath {
template <class T> T Min( T a, T b ) {
	return std::min( a, b );
}
template <class T> T Max( T a, T b ) {
	return std::max( a, b );
}
template <class T> T Max3( T a, T b, T c ) {
	return std::max( { a, b, c } );
}
template <class T> T Abs( T x ) {
	return std::abs( x );
}
template <class T> T Sin( T x ) {
	return std::sin( x );
}
template <class T> T Cos( T x ) {
	return std::cos( x );
}
template <class T> T Acos( T x ) {
	return std::acos( x );
}
template <class T> T Atan2( T y, T x ) {
	return std::atan2( y, x );
}
template <class T> T Exp( T x ) {
	return std::exp( x );
}
template <class T> T Square( T x ) {
	return x * x;
}
template <class T> T Sign( T x ) {
	return ( x > 0 ) - ( x < 0 );
}
template <class T> T Sqrt( T x ) {
	return std::sqrt( x );
}
template <class T> T Tanh( T x ) {
	return std::tanh( x );
}
template <class T> T Fmod( T x, T m ) {
	return std::fmod( x, m );
}
template <class T> T Clamp( T x, T a, T b ) {
	return std::clamp( x, a, b );
}
template <class T, class U> T Lerp( T a, T b, U t ) {
	return a + ( b - a ) * t;
}
template <class T> T SmoothStep( T a, T b, T x ) {
	const T t = std::clamp( ( x - a ) / ( b - a ), T( 0 ), T( 1 ) );
	return t * t * ( 3 - 2 * t );
}
inline float UnwindRadians( float v ) {
	return std::remainder( v, 2 * PI );
}
inline int FloorToInt( float v ) {
	return int( std::floor( v ) );
}
inline int CeilToInt( float v ) {
	return int( std::ceil( v ) );
}
inline float FloorToFloat( float v ) {
	return std::floor( v );
}
inline float CubicInterp( float p, float dp, float q, float dq, float u ) {
	return p + u * ( dp + u * ( 3 * ( q - p ) - 2 * dp - dq + u * ( 2 * ( p - q ) + dp + dq ) ) );
}
} // namespace FMath
