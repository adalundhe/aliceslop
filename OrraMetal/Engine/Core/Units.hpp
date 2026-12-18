#pragma once

#include <algorithm>
#include <bit>
#include <cmath>
#include <compare>
#include <cstdint>
#include <limits>
#include <simd/simd.h>
#include <type_traits>

namespace engine::units {

// ============================================================================
// Immutable Physical & Mathematical Constants (SI / IEEE-754 Exact)
// ============================================================================
inline constexpr double kPiDouble = 3.14159265358979323846;
inline constexpr double kTwoPiDouble = 6.28318530717958647692;
inline constexpr double kHalfPiDouble = 1.57079632679489661923;
inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float kTwoPi = 6.28318530717958647692f;
inline constexpr float kHalfPi = 1.57079632679489661923f;

inline constexpr double kCmPerM = 100.0;
inline constexpr double kMmPerM = 1000.0;
inline constexpr double kMPerKm = 1000.0;
inline constexpr double kMsPerSec = 1000.0;
inline constexpr double kUsPerSec = 1000000.0;
inline constexpr double kNsPerSec = 1000000000.0;
inline constexpr double kStandardGravityMps2 = 9.80665;
inline constexpr double kStandardGravityCmPerSec2 = 980.665;
inline constexpr double kEngineGravityMps2 = 9.81;
inline constexpr double kEngineGravityCmPerSec2 = 981.0;

namespace detail {

// IEEE-754 total-order key for deterministic std::strong_ordering on FP32/FP64.
[[nodiscard]] constexpr uint32_t totalOrderKey( float v ) noexcept {
	const uint32_t bits = std::bit_cast<uint32_t>( v );
	const uint32_t signMask = static_cast<uint32_t>( -static_cast<int32_t>( bits >> 31u ) ) | 0x80000000u;
	return bits ^ signMask;
}

[[nodiscard]] constexpr uint64_t totalOrderKey( double v ) noexcept {
	const uint64_t bits = std::bit_cast<uint64_t>( v );
	const uint64_t signMask =
		static_cast<uint64_t>( -static_cast<int64_t>( bits >> 63u ) ) | 0x8000000000000000ull;
	return bits ^ signMask;
}

[[nodiscard]] constexpr float absConstexpr( float x ) noexcept {
	return x < 0.0f ? -x : x;
}

[[nodiscard]] constexpr double absConstexpr( double x ) noexcept {
	return x < 0.0 ? -x : x;
}

[[nodiscard]] constexpr float wrapRangeConstexpr( float value, float lo, float hi ) noexcept {
	const double dVal = static_cast<double>( value );
	const double dLo = static_cast<double>( lo );
	const double dHi = static_cast<double>( hi );
	const double span = dHi - dLo;
	if ( !( dVal == dVal ) || !( dVal - dVal == 0.0 ) || !( dLo == dLo ) || !( dLo - dLo == 0.0 ) ||
		 !( span > 0.0 ) || !( span - span == 0.0 ) ) {
		return lo;
	}
	double shifted = dVal - dLo;
	if ( !std::is_constant_evaluated() ) {
		shifted = std::fmod( shifted, span );
	} else {
		constexpr double kSafeInt64QuotientLimit = 4.5e15;
		const double absShifted = absConstexpr( shifted );
		if ( absShifted <= span * kSafeInt64QuotientLimit ) {
			const double quot = static_cast<double>( static_cast<int64_t>( shifted / span ) );
			shifted -= quot * span;
		} else {
			const bool neg = shifted < 0.0;
			double rem = absShifted;
			double step = span;
			while ( step <= rem * 0.5 && step <= std::numeric_limits<double>::max() * 0.5 ) {
				step *= 2.0;
			}
			while ( rem >= span && step >= span ) {
				if ( rem >= step ) {
					rem -= step;
				}
				step *= 0.5;
			}
			shifted = neg ? -rem : rem;
		}
	}
	if ( shifted < 0.0 ) {
		shifted += span;
	}
	if ( shifted >= span ) {
		shifted -= span;
	}
	float wrapped = static_cast<float>( dLo + shifted );
	if ( wrapped >= hi || wrapped < lo ) {
		wrapped = lo;
	}
	return wrapped;
}

[[nodiscard]] constexpr uint64_t scaledDurationToNanoseconds( float value, double scale ) noexcept {
	if ( !( value > 0.0f ) ) {
		return 0ull;
	}
	const double d = static_cast<double>( value );
	if ( !( d - d == 0.0 ) ) {
		return std::numeric_limits<uint64_t>::max();
	}
	constexpr double kTwoPow64 = 18446744073709551616.0;
	const double scaled = d * scale + 0.5;
	if ( !( scaled == scaled ) || scaled >= kTwoPow64 ) {
		return std::numeric_limits<uint64_t>::max();
	}
	return static_cast<uint64_t>( scaled );
}

} // namespace detail

// ============================================================================
// Zero-Overhead Strongly Typed Physical Quantity Core (sizeof == sizeof(Rep))
// ============================================================================
template <class Derived, class Rep = float> class QuantityBase {
protected:
	Rep value_{ Rep( 0 ) };

public:
	using ValueType = Rep;

	constexpr QuantityBase() noexcept = default;
	constexpr explicit QuantityBase( Rep v ) noexcept : value_( v ) {}

	[[nodiscard]] constexpr Rep raw() const noexcept { return value_; }
	[[nodiscard]] constexpr Rep value() const noexcept { return value_; }

	[[nodiscard]] constexpr Derived operator+() const noexcept { return Derived( value_ ); }
	[[nodiscard]] constexpr Derived operator-() const noexcept { return Derived( -value_ ); }

	[[nodiscard]] constexpr Derived operator+( Derived rhs ) const noexcept {
		return Derived( value_ + rhs.value_ );
	}
	[[nodiscard]] constexpr Derived operator-( Derived rhs ) const noexcept {
		return Derived( value_ - rhs.value_ );
	}
	constexpr Derived& operator+=( Derived rhs ) noexcept {
		value_ += rhs.value_;
		return static_cast<Derived&>( *this );
	}
	constexpr Derived& operator-=( Derived rhs ) noexcept {
		value_ -= rhs.value_;
		return static_cast<Derived&>( *this );
	}

	[[nodiscard]] constexpr Derived operator*( Rep scalar ) const noexcept {
		return Derived( value_ * scalar );
	}
	[[nodiscard]] constexpr Derived operator/( Rep scalar ) const noexcept {
		return Derived( value_ / scalar );
	}
	constexpr Derived& operator*=( Rep scalar ) noexcept {
		value_ *= scalar;
		return static_cast<Derived&>( *this );
	}
	constexpr Derived& operator/=( Rep scalar ) noexcept {
		value_ /= scalar;
		return static_cast<Derived&>( *this );
	}

	[[nodiscard]] constexpr Rep operator/( Derived rhs ) const noexcept { return value_ / rhs.value_; }

	[[nodiscard]] friend constexpr Derived operator*( Rep scalar, Derived rhs ) noexcept {
		return Derived( scalar * rhs.value_ );
	}

	[[nodiscard]] constexpr bool operator==( const QuantityBase& rhs ) const noexcept {
		return value_ == rhs.value_;
	}
	[[nodiscard]] constexpr auto operator<=>( const QuantityBase& rhs ) const noexcept {
		return value_ <=> rhs.value_;
	}

	[[nodiscard]] constexpr std::strong_ordering strongOrder( Derived rhs ) const noexcept {
		return detail::totalOrderKey( value_ ) <=> detail::totalOrderKey( rhs.value_ );
	}

	[[nodiscard]] constexpr bool approxEqual( Derived rhs, Rep eps = Rep( 1e-5 ) ) const noexcept {
		return detail::absConstexpr( value_ - rhs.value_ ) <= eps;
	}

	[[nodiscard]] constexpr Derived abs() const noexcept { return Derived( detail::absConstexpr( value_ ) ); }
	[[nodiscard]] constexpr Derived clamped( Derived lo, Derived hi ) const noexcept {
		return Derived( value_ < lo.value_ ? lo.value_ : ( value_ > hi.value_ ? hi.value_ : value_ ) );
	}
};

template <class Q>
	requires std::is_base_of_v<QuantityBase<Q, typename Q::ValueType>, Q>
[[nodiscard]] constexpr std::strong_ordering strongCompare( Q a, Q b ) noexcept {
	return a.strongOrder( b );
}

template <class Q>
	requires std::is_base_of_v<QuantityBase<Q, typename Q::ValueType>, Q>
[[nodiscard]] constexpr bool approxEqual( Q a, Q b,
										  typename Q::ValueType eps = typename Q::ValueType( 1e-5 ) ) noexcept {
	return a.approxEqual( b, eps );
}

template <class Q>
	requires std::is_base_of_v<QuantityBase<Q, typename Q::ValueType>, Q>
[[nodiscard]] constexpr Q lerp( Q a, Q b, typename Q::ValueType t ) noexcept {
	return Q( a.raw() + ( b.raw() - a.raw() ) * t );
}

// ============================================================================
// Length Types (Meters, Centimeters, Millimeters, Kilometers)
// ============================================================================
class Meters;
class Centimeters;
class Millimeters;
class Kilometers;

class Meters final : public QuantityBase<Meters, float> {
public:
	using QuantityBase::QuantityBase;
	[[nodiscard]] constexpr Meters toMeters() const noexcept { return *this; }
	[[nodiscard]] constexpr Centimeters toCentimeters() const noexcept;
	[[nodiscard]] constexpr Millimeters toMillimeters() const noexcept;
	[[nodiscard]] constexpr Kilometers toKilometers() const noexcept;
};

class Centimeters final : public QuantityBase<Centimeters, float> {
public:
	using QuantityBase::QuantityBase;
	[[nodiscard]] constexpr Meters toMeters() const noexcept;
	[[nodiscard]] constexpr Centimeters toCentimeters() const noexcept { return *this; }
	[[nodiscard]] constexpr Millimeters toMillimeters() const noexcept;
	[[nodiscard]] constexpr Kilometers toKilometers() const noexcept;
};

class Millimeters final : public QuantityBase<Millimeters, float> {
public:
	using QuantityBase::QuantityBase;
	[[nodiscard]] constexpr Meters toMeters() const noexcept;
	[[nodiscard]] constexpr Centimeters toCentimeters() const noexcept;
	[[nodiscard]] constexpr Millimeters toMillimeters() const noexcept { return *this; }
	[[nodiscard]] constexpr Kilometers toKilometers() const noexcept;
};

class Kilometers final : public QuantityBase<Kilometers, float> {
public:
	using QuantityBase::QuantityBase;
	[[nodiscard]] constexpr Meters toMeters() const noexcept;
	[[nodiscard]] constexpr Centimeters toCentimeters() const noexcept;
	[[nodiscard]] constexpr Millimeters toMillimeters() const noexcept;
	[[nodiscard]] constexpr Kilometers toKilometers() const noexcept { return *this; }
};

constexpr Centimeters Meters::toCentimeters() const noexcept {
	return Centimeters( static_cast<float>( static_cast<double>( value_ ) * kCmPerM ) );
}
constexpr Millimeters Meters::toMillimeters() const noexcept {
	return Millimeters( static_cast<float>( static_cast<double>( value_ ) * kMmPerM ) );
}
constexpr Kilometers Meters::toKilometers() const noexcept {
	return Kilometers( static_cast<float>( static_cast<double>( value_ ) / kMPerKm ) );
}

constexpr Meters Centimeters::toMeters() const noexcept {
	return Meters( static_cast<float>( static_cast<double>( value_ ) / kCmPerM ) );
}
constexpr Millimeters Centimeters::toMillimeters() const noexcept {
	return Millimeters( static_cast<float>( static_cast<double>( value_ ) * 10.0 ) );
}
constexpr Kilometers Centimeters::toKilometers() const noexcept {
	return Kilometers( static_cast<float>( static_cast<double>( value_ ) / ( kCmPerM * kMPerKm ) ) );
}

constexpr Meters Millimeters::toMeters() const noexcept {
	return Meters( static_cast<float>( static_cast<double>( value_ ) / kMmPerM ) );
}
constexpr Centimeters Millimeters::toCentimeters() const noexcept {
	return Centimeters( static_cast<float>( static_cast<double>( value_ ) / 10.0 ) );
}
constexpr Kilometers Millimeters::toKilometers() const noexcept {
	return Kilometers( static_cast<float>( static_cast<double>( value_ ) / ( kMmPerM * kMPerKm ) ) );
}

constexpr Meters Kilometers::toMeters() const noexcept {
	return Meters( static_cast<float>( static_cast<double>( value_ ) * kMPerKm ) );
}
constexpr Centimeters Kilometers::toCentimeters() const noexcept {
	return Centimeters( static_cast<float>( static_cast<double>( value_ ) * ( kMPerKm * kCmPerM ) ) );
}
constexpr Millimeters Kilometers::toMillimeters() const noexcept {
	return Millimeters( static_cast<float>( static_cast<double>( value_ ) * ( kMPerKm * kMmPerM ) ) );
}

// Explicit cross-unit comparisons in the Length dimension (types remain non-convertible!).
[[nodiscard]] constexpr bool operator==( Meters a, Centimeters b ) noexcept {
	return a.toCentimeters().raw() == b.raw();
}
[[nodiscard]] constexpr auto operator<=>( Meters a, Centimeters b ) noexcept {
	return a.toCentimeters().raw() <=> b.raw();
}
[[nodiscard]] constexpr bool operator==( Meters a, Millimeters b ) noexcept {
	return a.toMillimeters().raw() == b.raw();
}
[[nodiscard]] constexpr auto operator<=>( Meters a, Millimeters b ) noexcept {
	return a.toMillimeters().raw() <=> b.raw();
}
[[nodiscard]] constexpr bool operator==( Meters a, Kilometers b ) noexcept {
	return a.raw() == b.toMeters().raw();
}
[[nodiscard]] constexpr auto operator<=>( Meters a, Kilometers b ) noexcept {
	return a.raw() <=> b.toMeters().raw();
}
[[nodiscard]] constexpr bool operator==( Centimeters a, Millimeters b ) noexcept {
	return a.toMillimeters().raw() == b.raw();
}
[[nodiscard]] constexpr auto operator<=>( Centimeters a, Millimeters b ) noexcept {
	return a.toMillimeters().raw() <=> b.raw();
}
[[nodiscard]] constexpr bool operator==( Kilometers a, Centimeters b ) noexcept {
	return a.toCentimeters().raw() == b.raw();
}
[[nodiscard]] constexpr auto operator<=>( Kilometers a, Centimeters b ) noexcept {
	return a.toCentimeters().raw() <=> b.raw();
}
[[nodiscard]] constexpr bool operator==( Kilometers a, Millimeters b ) noexcept {
	return a.toMillimeters().raw() == b.raw();
}
[[nodiscard]] constexpr auto operator<=>( Kilometers a, Millimeters b ) noexcept {
	return a.toMillimeters().raw() <=> b.raw();
}

// ============================================================================
// Angle Types (Degrees, Radians)
// ============================================================================
class Degrees;
class Radians;

class Degrees final : public QuantityBase<Degrees, float> {
public:
	using QuantityBase::QuantityBase;
	[[nodiscard]] constexpr Degrees toDegrees() const noexcept { return *this; }
	[[nodiscard]] constexpr Radians toRadians() const noexcept;
	[[nodiscard]] constexpr Degrees wrap180() const noexcept {
		return Degrees( detail::wrapRangeConstexpr( value_, -180.0f, 180.0f ) );
	}
	[[nodiscard]] constexpr Degrees wrap360() const noexcept {
		return Degrees( detail::wrapRangeConstexpr( value_, 0.0f, 360.0f ) );
	}
};

class Radians final : public QuantityBase<Radians, float> {
public:
	using QuantityBase::QuantityBase;
	[[nodiscard]] constexpr Radians toRadians() const noexcept { return *this; }
	[[nodiscard]] constexpr Degrees toDegrees() const noexcept;
	[[nodiscard]] constexpr Radians wrapPi() const noexcept {
		return Radians( detail::wrapRangeConstexpr( value_, -kPi, kPi ) );
	}
	[[nodiscard]] constexpr Radians wrapTwoPi() const noexcept {
		return Radians( detail::wrapRangeConstexpr( value_, 0.0f, kTwoPi ) );
	}
	[[nodiscard]] float sin() const noexcept { return std::sin( value_ ); }
	[[nodiscard]] float cos() const noexcept { return std::cos( value_ ); }
	[[nodiscard]] float tan() const noexcept { return std::tan( value_ ); }
};

constexpr Radians Degrees::toRadians() const noexcept {
	return Radians( static_cast<float>( ( static_cast<double>( value_ ) * kPiDouble ) / 180.0 ) );
}
constexpr Degrees Radians::toDegrees() const noexcept {
	return Degrees( static_cast<float>( ( static_cast<double>( value_ ) * 180.0 ) / kPiDouble ) );
}

inline constexpr Radians pi_rad{ kPi };
inline constexpr Radians kPiRad{ kPi };
inline constexpr Radians kTwoPiRad{ kTwoPi };
inline constexpr Radians kHalfPiRad{ kHalfPi };

[[nodiscard]] constexpr bool operator==( Degrees a, Radians b ) noexcept {
	return a.toRadians().raw() == b.raw();
}
[[nodiscard]] constexpr auto operator<=>( Degrees a, Radians b ) noexcept {
	return a.toRadians().raw() <=> b.raw();
}

// ============================================================================
// Time & Frequency Types (Seconds, Milliseconds, Microseconds, Hertz)
// ============================================================================
class Seconds;
class Milliseconds;
class Microseconds;
class Hertz;

class Seconds final : public QuantityBase<Seconds, float> {
public:
	using QuantityBase::QuantityBase;
	[[nodiscard]] constexpr Seconds toSeconds() const noexcept { return *this; }
	[[nodiscard]] constexpr Milliseconds toMilliseconds() const noexcept;
	[[nodiscard]] constexpr Microseconds toMicroseconds() const noexcept;
	[[nodiscard]] constexpr uint64_t toNanoseconds() const noexcept {
		return detail::scaledDurationToNanoseconds( value_, kNsPerSec );
	}
	[[nodiscard]] constexpr Hertz toHz() const noexcept;
};

class Milliseconds final : public QuantityBase<Milliseconds, float> {
public:
	using QuantityBase::QuantityBase;
	[[nodiscard]] constexpr Seconds toSeconds() const noexcept;
	[[nodiscard]] constexpr Milliseconds toMilliseconds() const noexcept { return *this; }
	[[nodiscard]] constexpr Microseconds toMicroseconds() const noexcept;
	[[nodiscard]] constexpr uint64_t toNanoseconds() const noexcept {
		return detail::scaledDurationToNanoseconds( value_, 1000000.0 );
	}
};

class Microseconds final : public QuantityBase<Microseconds, float> {
public:
	using QuantityBase::QuantityBase;
	[[nodiscard]] constexpr Seconds toSeconds() const noexcept;
	[[nodiscard]] constexpr Milliseconds toMilliseconds() const noexcept;
	[[nodiscard]] constexpr Microseconds toMicroseconds() const noexcept { return *this; }
	[[nodiscard]] constexpr uint64_t toNanoseconds() const noexcept {
		return detail::scaledDurationToNanoseconds( value_, 1000.0 );
	}
};

class Hertz final : public QuantityBase<Hertz, float> {
public:
	using QuantityBase::QuantityBase;
	[[nodiscard]] constexpr Seconds dt() const noexcept {
		return value_ > 0.0f ? Seconds( static_cast<float>( 1.0 / static_cast<double>( value_ ) ) )
							 : Seconds( 0.0f );
	}
	[[nodiscard]] constexpr Seconds toSeconds() const noexcept { return dt(); }
	[[nodiscard]] constexpr Seconds period() const noexcept { return dt(); }
	[[nodiscard]] constexpr Milliseconds periodMs() const noexcept {
		return value_ > 0.0f ? Milliseconds( static_cast<float>( kMsPerSec / static_cast<double>( value_ ) ) )
							 : Milliseconds( 0.0f );
	}
};

constexpr Milliseconds Seconds::toMilliseconds() const noexcept {
	return Milliseconds( static_cast<float>( static_cast<double>( value_ ) * kMsPerSec ) );
}
constexpr Microseconds Seconds::toMicroseconds() const noexcept {
	return Microseconds( static_cast<float>( static_cast<double>( value_ ) * kUsPerSec ) );
}
constexpr Hertz Seconds::toHz() const noexcept {
	return value_ > 0.0f ? Hertz( static_cast<float>( 1.0 / static_cast<double>( value_ ) ) ) : Hertz( 0.0f );
}
constexpr Seconds Milliseconds::toSeconds() const noexcept {
	return Seconds( static_cast<float>( static_cast<double>( value_ ) / kMsPerSec ) );
}
constexpr Microseconds Milliseconds::toMicroseconds() const noexcept {
	return Microseconds( static_cast<float>( static_cast<double>( value_ ) * 1000.0 ) );
}
constexpr Seconds Microseconds::toSeconds() const noexcept {
	return Seconds( static_cast<float>( static_cast<double>( value_ ) / kUsPerSec ) );
}
constexpr Milliseconds Microseconds::toMilliseconds() const noexcept {
	return Milliseconds( static_cast<float>( static_cast<double>( value_ ) / 1000.0 ) );
}

[[nodiscard]] constexpr bool operator==( Seconds a, Milliseconds b ) noexcept {
	return a.toMilliseconds().raw() == b.raw();
}
[[nodiscard]] constexpr auto operator<=>( Seconds a, Milliseconds b ) noexcept {
	return a.toMilliseconds().raw() <=> b.raw();
}
[[nodiscard]] constexpr bool operator==( Seconds a, Microseconds b ) noexcept {
	return a.toMicroseconds().raw() == b.raw();
}
[[nodiscard]] constexpr auto operator<=>( Seconds a, Microseconds b ) noexcept {
	return a.toMicroseconds().raw() <=> b.raw();
}
[[nodiscard]] constexpr bool operator==( Milliseconds a, Microseconds b ) noexcept {
	return a.toMicroseconds().raw() == b.raw();
}
[[nodiscard]] constexpr auto operator<=>( Milliseconds a, Microseconds b ) noexcept {
	return a.toMicroseconds().raw() <=> b.raw();
}

// ============================================================================
// Mechanics Types (Mass, Force, Torque, Energy, Velocity, Pressure)
// ============================================================================
class Kilograms;
class Newtons;
class NewtonMeters;
class Joules;
class MetersPerSecond;
class CentimetersPerSecond;
class Pascals;

class Kilograms final : public QuantityBase<Kilograms, float> {
public:
	using QuantityBase::QuantityBase;
	[[nodiscard]] constexpr Newtons weightOnEarth() const noexcept;
};

class Newtons final : public QuantityBase<Newtons, float> {
public:
	using QuantityBase::QuantityBase;
};

class NewtonMeters final : public QuantityBase<NewtonMeters, float> {
public:
	using QuantityBase::QuantityBase;
};

class Joules final : public QuantityBase<Joules, float> {
public:
	using QuantityBase::QuantityBase;
};

class MetersPerSecond final : public QuantityBase<MetersPerSecond, float> {
public:
	using QuantityBase::QuantityBase;
	[[nodiscard]] constexpr MetersPerSecond toMetersPerSecond() const noexcept { return *this; }
	[[nodiscard]] constexpr CentimetersPerSecond toCentimetersPerSecond() const noexcept;
};

class CentimetersPerSecond final : public QuantityBase<CentimetersPerSecond, float> {
public:
	using QuantityBase::QuantityBase;
	[[nodiscard]] constexpr MetersPerSecond toMetersPerSecond() const noexcept;
	[[nodiscard]] constexpr CentimetersPerSecond toCentimetersPerSecond() const noexcept { return *this; }
};

class Pascals final : public QuantityBase<Pascals, float> {
public:
	using QuantityBase::QuantityBase;
	[[nodiscard]] constexpr float kilopascals() const noexcept { return value_ * 0.001f; }
	[[nodiscard]] constexpr float megapascals() const noexcept { return value_ * 1.0e-6f; }
};

constexpr Newtons Kilograms::weightOnEarth() const noexcept {
	return Newtons( static_cast<float>( static_cast<double>( value_ ) * kStandardGravityMps2 ) );
}
constexpr CentimetersPerSecond MetersPerSecond::toCentimetersPerSecond() const noexcept {
	return CentimetersPerSecond( static_cast<float>( static_cast<double>( value_ ) * kCmPerM ) );
}
constexpr MetersPerSecond CentimetersPerSecond::toMetersPerSecond() const noexcept {
	return MetersPerSecond( static_cast<float>( static_cast<double>( value_ ) / kCmPerM ) );
}

[[nodiscard]] constexpr bool operator==( MetersPerSecond a, CentimetersPerSecond b ) noexcept {
	return a.toCentimetersPerSecond().raw() == b.raw();
}
[[nodiscard]] constexpr auto operator<=>( MetersPerSecond a, CentimetersPerSecond b ) noexcept {
	return a.toCentimetersPerSecond().raw() <=> b.raw();
}

// Dimensional Mechanics Algebra
[[nodiscard]] constexpr MetersPerSecond operator/( Meters d, Seconds t ) noexcept {
	return MetersPerSecond( d.raw() / t.raw() );
}
[[nodiscard]] constexpr Meters operator*( MetersPerSecond v, Seconds t ) noexcept {
	return Meters( v.raw() * t.raw() );
}
[[nodiscard]] constexpr Meters operator*( Seconds t, MetersPerSecond v ) noexcept {
	return Meters( t.raw() * v.raw() );
}
[[nodiscard]] constexpr CentimetersPerSecond operator/( Centimeters d, Seconds t ) noexcept {
	return CentimetersPerSecond( d.raw() / t.raw() );
}
[[nodiscard]] constexpr Centimeters operator*( CentimetersPerSecond v, Seconds t ) noexcept {
	return Centimeters( v.raw() * t.raw() );
}
[[nodiscard]] constexpr Centimeters operator*( Seconds t, CentimetersPerSecond v ) noexcept {
	return Centimeters( t.raw() * v.raw() );
}
[[nodiscard]] constexpr Joules operator*( Newtons f, Meters d ) noexcept {
	return Joules( f.raw() * d.raw() );
}
[[nodiscard]] constexpr Joules operator*( Meters d, Newtons f ) noexcept {
	return Joules( d.raw() * f.raw() );
}
[[nodiscard]] constexpr NewtonMeters torqueAt( Newtons force, Meters leverArm ) noexcept {
	return NewtonMeters( force.raw() * leverArm.raw() );
}

// ============================================================================
// Light, Color & Audio Types (Kelvin, Lux, Candelas, Lumens, Nits, Ev100, dB, Gain)
// ============================================================================
class Kelvin final : public QuantityBase<Kelvin, float> {
public:
	using QuantityBase::QuantityBase;
	[[nodiscard]] constexpr float celsius() const noexcept { return value_ - 273.15f; }
	[[nodiscard]] static constexpr Kelvin fromCelsius( float c ) noexcept { return Kelvin( c + 273.15f ); }
};

class Lux final : public QuantityBase<Lux, float> {
public:
	using QuantityBase::QuantityBase;
};

class Candelas final : public QuantityBase<Candelas, float> {
public:
	using QuantityBase::QuantityBase;
};

class Lumens final : public QuantityBase<Lumens, float> {
public:
	using QuantityBase::QuantityBase;
};

class Nits final : public QuantityBase<Nits, float> {
public:
	using QuantityBase::QuantityBase;
};

class Ev100 final : public QuantityBase<Ev100, float> {
public:
	using QuantityBase::QuantityBase;
	[[nodiscard]] float exposureScale() const noexcept { return std::exp2( value_ ); }
	[[nodiscard]] float maxLuminanceNits() const noexcept { return 1.2f * std::exp2( value_ ); }
};

class Decibels;
class LinearGain;

class Decibels final : public QuantityBase<Decibels, float> {
public:
	using QuantityBase::QuantityBase;
	[[nodiscard]] LinearGain toLinearGain() const noexcept;
};

class LinearGain final : public QuantityBase<LinearGain, float> {
public:
	using QuantityBase::QuantityBase;
	[[nodiscard]] Decibels toDecibels( float floorDb = -144.0f ) const noexcept;
};

inline LinearGain Decibels::toLinearGain() const noexcept {
	return LinearGain( std::pow( 10.0f, value_ * 0.05f ) );
}

inline Decibels LinearGain::toDecibels( float floorDb ) const noexcept {
	if ( value_ <= 0.0f ) {
		return Decibels( floorDb );
	}
	return Decibels( std::max( floorDb, 20.0f * std::log10( value_ ) ) );
}

// ============================================================================
// Unit-Safe 3D Position & Velocity Helpers (Pos3Meters <-> Pos3Cm)
// Eliminates metre-vs-centimetre mixups at compile time!
// ============================================================================
struct Pos3Cm;

struct Pos3Meters {
	simd_float3 rawVec{ 0.0f, 0.0f, 0.0f };

	constexpr Pos3Meters() noexcept = default;
	constexpr explicit Pos3Meters( simd_float3 m ) noexcept : rawVec( m ) {}
	constexpr Pos3Meters( float xM, float yM, float zM ) noexcept : rawVec{ xM, yM, zM } {}
	constexpr Pos3Meters( Meters x, Meters y, Meters z ) noexcept : rawVec{ x.raw(), y.raw(), z.raw() } {}

	[[nodiscard]] constexpr simd_float3 raw() const noexcept { return rawVec; }
	[[nodiscard]] constexpr Meters x() const noexcept { return Meters( rawVec.x ); }
	[[nodiscard]] constexpr Meters y() const noexcept { return Meters( rawVec.y ); }
	[[nodiscard]] constexpr Meters z() const noexcept { return Meters( rawVec.z ); }

	[[nodiscard]] constexpr Pos3Cm toCm() const noexcept;
	[[nodiscard]] static constexpr Pos3Meters fromCm( simd_float3 cm ) noexcept {
		return Pos3Meters( cm.x * 0.01f, cm.y * 0.01f, cm.z * 0.01f );
	}
	[[nodiscard]] static constexpr Pos3Meters origin() noexcept { return Pos3Meters( 0.0f, 0.0f, 0.0f ); }

	[[nodiscard]] constexpr Pos3Meters operator+( Pos3Meters rhs ) const noexcept {
		return Pos3Meters( rawVec + rhs.rawVec );
	}
	[[nodiscard]] constexpr Pos3Meters operator-( Pos3Meters rhs ) const noexcept {
		return Pos3Meters( rawVec - rhs.rawVec );
	}
	[[nodiscard]] constexpr bool operator==( Pos3Meters rhs ) const noexcept {
		return rawVec.x == rhs.rawVec.x && rawVec.y == rhs.rawVec.y && rawVec.z == rhs.rawVec.z;
	}
};

struct Pos3Cm {
	simd_float3 rawVec{ 0.0f, 0.0f, 0.0f };

	constexpr Pos3Cm() noexcept = default;
	constexpr explicit Pos3Cm( simd_float3 cm ) noexcept : rawVec( cm ) {}
	constexpr Pos3Cm( float xCm, float yCm, float zCm ) noexcept : rawVec{ xCm, yCm, zCm } {}
	constexpr Pos3Cm( Centimeters x, Centimeters y, Centimeters z ) noexcept
		: rawVec{ x.raw(), y.raw(), z.raw() } {}

	[[nodiscard]] constexpr simd_float3 raw() const noexcept { return rawVec; }
	[[nodiscard]] constexpr Centimeters x() const noexcept { return Centimeters( rawVec.x ); }
	[[nodiscard]] constexpr Centimeters y() const noexcept { return Centimeters( rawVec.y ); }
	[[nodiscard]] constexpr Centimeters z() const noexcept { return Centimeters( rawVec.z ); }

	[[nodiscard]] constexpr Pos3Meters toMeters() const noexcept {
		return Pos3Meters( static_cast<float>( static_cast<double>( rawVec.x ) / kCmPerM ),
						   static_cast<float>( static_cast<double>( rawVec.y ) / kCmPerM ),
						   static_cast<float>( static_cast<double>( rawVec.z ) / kCmPerM ) );
	}
	[[nodiscard]] static constexpr Pos3Cm fromMeters( simd_float3 m ) noexcept {
		return Pos3Cm( static_cast<float>( static_cast<double>( m.x ) * kCmPerM ),
					   static_cast<float>( static_cast<double>( m.y ) * kCmPerM ),
					   static_cast<float>( static_cast<double>( m.z ) * kCmPerM ) );
	}
	[[nodiscard]] static constexpr Pos3Cm origin() noexcept { return Pos3Cm( 0.0f, 0.0f, 0.0f ); }

	[[nodiscard]] constexpr Pos3Cm operator+( Pos3Cm rhs ) const noexcept {
		return Pos3Cm( rawVec + rhs.rawVec );
	}
	[[nodiscard]] constexpr Pos3Cm operator-( Pos3Cm rhs ) const noexcept {
		return Pos3Cm( rawVec - rhs.rawVec );
	}
	[[nodiscard]] constexpr bool operator==( Pos3Cm rhs ) const noexcept {
		return rawVec.x == rhs.rawVec.x && rawVec.y == rhs.rawVec.y && rawVec.z == rhs.rawVec.z;
	}
};

constexpr Pos3Cm Pos3Meters::toCm() const noexcept {
	return Pos3Cm( static_cast<float>( static_cast<double>( rawVec.x ) * kCmPerM ),
				   static_cast<float>( static_cast<double>( rawVec.y ) * kCmPerM ),
				   static_cast<float>( static_cast<double>( rawVec.z ) * kCmPerM ) );
}

[[nodiscard]] inline Meters distance( Pos3Meters a, Pos3Meters b ) noexcept {
	return Meters( simd_length( a.raw() - b.raw() ) );
}

[[nodiscard]] inline Centimeters distance( Pos3Cm a, Pos3Cm b ) noexcept {
	return Centimeters( simd_length( a.raw() - b.raw() ) );
}

struct Vel3Cmps;

struct Vel3Mps {
	simd_float3 rawVec{ 0.0f, 0.0f, 0.0f };

	constexpr Vel3Mps() noexcept = default;
	constexpr explicit Vel3Mps( simd_float3 mps ) noexcept : rawVec( mps ) {}
	constexpr Vel3Mps( float vx, float vy, float vz ) noexcept : rawVec{ vx, vy, vz } {}
	constexpr Vel3Mps( MetersPerSecond vx, MetersPerSecond vy, MetersPerSecond vz ) noexcept
		: rawVec{ vx.raw(), vy.raw(), vz.raw() } {}

	[[nodiscard]] constexpr simd_float3 raw() const noexcept { return rawVec; }
	[[nodiscard]] constexpr Vel3Cmps toCmPerSec() const noexcept;
	[[nodiscard]] MetersPerSecond speed() const noexcept { return MetersPerSecond( simd_length( rawVec ) ); }
	[[nodiscard]] static constexpr Vel3Mps zero() noexcept { return Vel3Mps( 0.0f, 0.0f, 0.0f ); }
};

struct Vel3Cmps {
	simd_float3 rawVec{ 0.0f, 0.0f, 0.0f };

	constexpr Vel3Cmps() noexcept = default;
	constexpr explicit Vel3Cmps( simd_float3 cmps ) noexcept : rawVec( cmps ) {}
	constexpr Vel3Cmps( float vx, float vy, float vz ) noexcept : rawVec{ vx, vy, vz } {}
	constexpr Vel3Cmps( CentimetersPerSecond vx, CentimetersPerSecond vy, CentimetersPerSecond vz ) noexcept
		: rawVec{ vx.raw(), vy.raw(), vz.raw() } {}

	[[nodiscard]] constexpr simd_float3 raw() const noexcept { return rawVec; }
	[[nodiscard]] constexpr Vel3Mps toMps() const noexcept {
		return Vel3Mps( static_cast<float>( static_cast<double>( rawVec.x ) / kCmPerM ),
						static_cast<float>( static_cast<double>( rawVec.y ) / kCmPerM ),
						static_cast<float>( static_cast<double>( rawVec.z ) / kCmPerM ) );
	}
	[[nodiscard]] CentimetersPerSecond speed() const noexcept {
		return CentimetersPerSecond( simd_length( rawVec ) );
	}
	[[nodiscard]] static constexpr Vel3Cmps zero() noexcept { return Vel3Cmps( 0.0f, 0.0f, 0.0f ); }
};

constexpr Vel3Cmps Vel3Mps::toCmPerSec() const noexcept {
	return Vel3Cmps( static_cast<float>( static_cast<double>( rawVec.x ) * kCmPerM ),
					 static_cast<float>( static_cast<double>( rawVec.y ) * kCmPerM ),
					 static_cast<float>( static_cast<double>( rawVec.z ) * kCmPerM ) );
}

// ============================================================================
// Explicit GravityVector Helper (Eliminates Signed-vs-Magnitude Gravity Bugs!)
// Right-handed Z-up coordinate convention (+Z zenith, gravity points along -Z).
// ============================================================================
struct GravityVector {
	double magnitudeMps2_ = kStandardGravityMps2;
	simd_float3 downDir_{ 0.0f, 0.0f, -1.0f };

	constexpr GravityVector() noexcept = default;
	constexpr GravityVector( double positiveMagMps2, simd_float3 unitDownDir ) noexcept
		: magnitudeMps2_( positiveMagMps2 >= 0.0 ? positiveMagMps2 : -positiveMagMps2 ),
		  downDir_( unitDownDir ) {}

	[[nodiscard]] static constexpr GravityVector earthStandard() noexcept {
		return GravityVector( kStandardGravityMps2, simd_float3{ 0.0f, 0.0f, -1.0f } );
	}
	[[nodiscard]] static constexpr GravityVector engineStandard() noexcept {
		return GravityVector( kEngineGravityMps2, simd_float3{ 0.0f, 0.0f, -1.0f } );
	}
	[[nodiscard]] static constexpr GravityVector zero() noexcept {
		return GravityVector( 0.0, simd_float3{ 0.0f, 0.0f, -1.0f } );
	}
	[[nodiscard]] static constexpr GravityVector fromMagnitudeMps2( float positiveMagMps2 ) noexcept {
		return GravityVector( static_cast<double>( detail::absConstexpr( positiveMagMps2 ) ),
							  simd_float3{ 0.0f, 0.0f, -1.0f } );
	}
	[[nodiscard]] static constexpr GravityVector fromSignedZAccelMps2( float signedZMps2 ) noexcept {
		return GravityVector( static_cast<double>( detail::absConstexpr( signedZMps2 ) ),
							  simd_float3{ 0.0f, 0.0f, signedZMps2 <= 0.0f ? -1.0f : 1.0f } );
	}

	// Signed Z-axis scalar acceleration (negative for downward -Z gravity).
	[[nodiscard]] constexpr float signedMps2() const noexcept {
		return static_cast<float>( magnitudeMps2_ * static_cast<double>( downDir_.z ) );
	}
	[[nodiscard]] constexpr float signedCmPerSec2() const noexcept {
		return static_cast<float>( magnitudeMps2_ * kCmPerM * static_cast<double>( downDir_.z ) );
	}
	[[nodiscard]] constexpr double signedMps2Double() const noexcept {
		return magnitudeMps2_ * static_cast<double>( downDir_.z );
	}
	[[nodiscard]] constexpr double signedCmPerSec2Double() const noexcept {
		return magnitudeMps2_ * kCmPerM * static_cast<double>( downDir_.z );
	}

	// Strictly non-negative scalar magnitude (+9.80665 m/s^2 for Earth standard).
	[[nodiscard]] constexpr float positiveMagnitudeMps2() const noexcept {
		return static_cast<float>( magnitudeMps2_ );
	}
	[[nodiscard]] constexpr float positiveMagnitudeCmPerSec2() const noexcept {
		return static_cast<float>( magnitudeMps2_ * kCmPerM );
	}

	// Full 3D signed acceleration vectors.
	[[nodiscard]] constexpr simd_float3 downDirection() const noexcept { return downDir_; }
	[[nodiscard]] constexpr simd_float3 vectorMps2() const noexcept {
		const float g = static_cast<float>( magnitudeMps2_ );
		return simd_float3{ downDir_.x * g, downDir_.y * g, downDir_.z * g };
	}
	[[nodiscard]] constexpr simd_float3 vectorCmPerSec2() const noexcept {
		const float gCm = static_cast<float>( magnitudeMps2_ * kCmPerM );
		return simd_float3{ downDir_.x * gCm, downDir_.y * gCm, downDir_.z * gCm };
	}
};

// ============================================================================
// C++20 User-Defined Literals (`using namespace engine::units::literals;`)
// ============================================================================
namespace literals {

using engine::units::pi_rad;

// Length
[[nodiscard]] constexpr Meters operator""_m( long double v ) noexcept {
	return Meters( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Meters operator""_m( unsigned long long v ) noexcept {
	return Meters( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Centimeters operator""_cm( long double v ) noexcept {
	return Centimeters( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Centimeters operator""_cm( unsigned long long v ) noexcept {
	return Centimeters( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Millimeters operator""_mm( long double v ) noexcept {
	return Millimeters( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Millimeters operator""_mm( unsigned long long v ) noexcept {
	return Millimeters( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Kilometers operator""_km( long double v ) noexcept {
	return Kilometers( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Kilometers operator""_km( unsigned long long v ) noexcept {
	return Kilometers( static_cast<float>( v ) );
}

// Angle
[[nodiscard]] constexpr Degrees operator""_deg( long double v ) noexcept {
	return Degrees( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Degrees operator""_deg( unsigned long long v ) noexcept {
	return Degrees( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Radians operator""_rad( long double v ) noexcept {
	return Radians( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Radians operator""_rad( unsigned long long v ) noexcept {
	return Radians( static_cast<float>( v ) );
}

// Time & Rate
[[nodiscard]] constexpr Seconds operator""_s( long double v ) noexcept {
	return Seconds( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Seconds operator""_s( unsigned long long v ) noexcept {
	return Seconds( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Milliseconds operator""_ms( long double v ) noexcept {
	return Milliseconds( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Milliseconds operator""_ms( unsigned long long v ) noexcept {
	return Milliseconds( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Microseconds operator""_us( long double v ) noexcept {
	return Microseconds( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Microseconds operator""_us( unsigned long long v ) noexcept {
	return Microseconds( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Hertz operator""_Hz( long double v ) noexcept {
	return Hertz( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Hertz operator""_Hz( unsigned long long v ) noexcept {
	return Hertz( static_cast<float>( v ) );
}

// Mechanics
[[nodiscard]] constexpr Kilograms operator""_kg( long double v ) noexcept {
	return Kilograms( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Kilograms operator""_kg( unsigned long long v ) noexcept {
	return Kilograms( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Newtons operator""_N( long double v ) noexcept {
	return Newtons( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Newtons operator""_N( unsigned long long v ) noexcept {
	return Newtons( static_cast<float>( v ) );
}
[[nodiscard]] constexpr NewtonMeters operator""_Nm( long double v ) noexcept {
	return NewtonMeters( static_cast<float>( v ) );
}
[[nodiscard]] constexpr NewtonMeters operator""_Nm( unsigned long long v ) noexcept {
	return NewtonMeters( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Joules operator""_J( long double v ) noexcept {
	return Joules( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Joules operator""_J( unsigned long long v ) noexcept {
	return Joules( static_cast<float>( v ) );
}
[[nodiscard]] constexpr MetersPerSecond operator""_mps( long double v ) noexcept {
	return MetersPerSecond( static_cast<float>( v ) );
}
[[nodiscard]] constexpr MetersPerSecond operator""_mps( unsigned long long v ) noexcept {
	return MetersPerSecond( static_cast<float>( v ) );
}
[[nodiscard]] constexpr CentimetersPerSecond operator""_cmps( long double v ) noexcept {
	return CentimetersPerSecond( static_cast<float>( v ) );
}
[[nodiscard]] constexpr CentimetersPerSecond operator""_cmps( unsigned long long v ) noexcept {
	return CentimetersPerSecond( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Pascals operator""_Pa( long double v ) noexcept {
	return Pascals( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Pascals operator""_Pa( unsigned long long v ) noexcept {
	return Pascals( static_cast<float>( v ) );
}

// Light, Color & Audio
[[nodiscard]] constexpr Kelvin operator""_K( long double v ) noexcept {
	return Kelvin( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Kelvin operator""_K( unsigned long long v ) noexcept {
	return Kelvin( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Lux operator""_lx( long double v ) noexcept {
	return Lux( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Lux operator""_lx( unsigned long long v ) noexcept {
	return Lux( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Candelas operator""_cd( long double v ) noexcept {
	return Candelas( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Candelas operator""_cd( unsigned long long v ) noexcept {
	return Candelas( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Lumens operator""_lm( long double v ) noexcept {
	return Lumens( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Lumens operator""_lm( unsigned long long v ) noexcept {
	return Lumens( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Nits operator""_nit( long double v ) noexcept {
	return Nits( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Nits operator""_nit( unsigned long long v ) noexcept {
	return Nits( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Nits operator""_nits( long double v ) noexcept {
	return Nits( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Nits operator""_nits( unsigned long long v ) noexcept {
	return Nits( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Ev100 operator""_EV( long double v ) noexcept {
	return Ev100( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Ev100 operator""_EV( unsigned long long v ) noexcept {
	return Ev100( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Decibels operator""_dB( long double v ) noexcept {
	return Decibels( static_cast<float>( v ) );
}
[[nodiscard]] constexpr Decibels operator""_dB( unsigned long long v ) noexcept {
	return Decibels( static_cast<float>( v ) );
}
[[nodiscard]] constexpr LinearGain operator""_gain( long double v ) noexcept {
	return LinearGain( static_cast<float>( v ) );
}
[[nodiscard]] constexpr LinearGain operator""_gain( unsigned long long v ) noexcept {
	return LinearGain( static_cast<float>( v ) );
}

} // namespace literals

// ============================================================================
// Compile-Time Zero-Overhead & Type-Safety Guarantees
// ============================================================================
static_assert( sizeof( Meters ) == sizeof( float ) );
static_assert( sizeof( Centimeters ) == sizeof( float ) );
static_assert( sizeof( Millimeters ) == sizeof( float ) );
static_assert( sizeof( Kilometers ) == sizeof( float ) );
static_assert( sizeof( Degrees ) == sizeof( float ) );
static_assert( sizeof( Radians ) == sizeof( float ) );
static_assert( sizeof( Seconds ) == sizeof( float ) );
static_assert( sizeof( Milliseconds ) == sizeof( float ) );
static_assert( sizeof( Microseconds ) == sizeof( float ) );
static_assert( sizeof( Hertz ) == sizeof( float ) );
static_assert( sizeof( Kilograms ) == sizeof( float ) );
static_assert( sizeof( Newtons ) == sizeof( float ) );
static_assert( sizeof( NewtonMeters ) == sizeof( float ) );
static_assert( sizeof( Joules ) == sizeof( float ) );
static_assert( sizeof( MetersPerSecond ) == sizeof( float ) );
static_assert( sizeof( CentimetersPerSecond ) == sizeof( float ) );
static_assert( sizeof( Pascals ) == sizeof( float ) );
static_assert( sizeof( Kelvin ) == sizeof( float ) );
static_assert( sizeof( Lux ) == sizeof( float ) );
static_assert( sizeof( Candelas ) == sizeof( float ) );
static_assert( sizeof( Lumens ) == sizeof( float ) );
static_assert( sizeof( Nits ) == sizeof( float ) );
static_assert( sizeof( Ev100 ) == sizeof( float ) );
static_assert( sizeof( Decibels ) == sizeof( float ) );
static_assert( sizeof( LinearGain ) == sizeof( float ) );

static_assert( std::is_trivially_copyable_v<Meters> );
static_assert( std::is_trivially_copyable_v<Centimeters> );
static_assert( std::is_trivially_copyable_v<Pos3Meters> );
static_assert( std::is_trivially_copyable_v<Pos3Cm> );
static_assert( std::is_trivially_copyable_v<GravityVector> );

static_assert( !std::is_convertible_v<Meters, Centimeters> );
static_assert( !std::is_convertible_v<Centimeters, Meters> );
static_assert( !std::is_convertible_v<Meters, float> );
static_assert( !std::is_convertible_v<float, Meters> );
static_assert( !std::is_convertible_v<Degrees, Radians> );
static_assert( !std::is_convertible_v<Seconds, Milliseconds> );
static_assert( !std::is_convertible_v<Pos3Meters, Pos3Cm> );
static_assert( !std::is_convertible_v<Pos3Cm, Pos3Meters> );
static_assert( !std::is_convertible_v<Decibels, LinearGain> );

} // namespace engine::units
