#pragma once
#include "Engine/Core/Config.hpp"
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <simd/simd.h>
#include <stdexcept>
#include <string_view>
#include <type_traits>

namespace engine::graph {

// Shared framerate-independent exponential smoothing and attenuation helpers.
inline float expAttenuate( float value, float ratePerSec, float dt ) noexcept {
	if ( dt <= 0.f || ratePerSec <= 0.f )
		return value;
	return value * std::exp( -ratePerSec * dt );
}

inline double expAttenuate( double value, double ratePerSec, double dt ) noexcept {
	if ( dt <= 0.0 || ratePerSec <= 0.0 )
		return value;
	return value * std::exp( -ratePerSec * dt );
}

inline float expDecay( float current, float target, float ratePerSec, float dt ) noexcept {
	if ( dt <= 0.f || ratePerSec <= 0.f )
		return current;
	const float factor = std::exp( -ratePerSec * dt );
	return target + ( current - target ) * factor;
}

struct SpringConfig {
	float defaultOmega = 12.0f;
	float defaultZeta = 1.0f;
	float settlePosEps = 1e-4f;
	float settleVelEps = 1e-4f;
	float defaultExpRatePerSec = 8.0f;

	[[nodiscard]] static engine::core::ConfigResult<SpringConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		SpringConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.defaultOmega = r.requireFloat( "default_omega", 0.01f, 500.f );
		cfg.defaultZeta = r.requireFloat( "default_zeta", 0.f, 20.f );
		cfg.settlePosEps = r.requireFloat( "settle_pos_eps", 1e-7f, 0.1f );
		cfg.settleVelEps = r.requireFloat( "settle_vel_eps", 1e-7f, 0.1f );
		cfg.defaultExpRatePerSec = r.requireFloat( "default_exp_rate_per_sec", 0.01f, 500.f );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<SpringConfig>( std::move( status ).error() );
		return engine::core::configOk<SpringConfig>( cfg );
	}
};

// Deterministic 64-bit FNV-1a hash shared across NodeGraph ABI schemas and
// state-preserving hot-reload snapshot keys.
inline constexpr uint64_t fnv1a64( std::string_view text ) noexcept {
	uint64_t h = 14695981039346656037ull;
	for ( char ch : text ) {
		h ^= static_cast<uint8_t>( ch );
		h *= 1099511628211ull;
	}
	return h;
}

// ============================================================================
// Versioned POD State Snapshot ABI (State-Preserving Live Reload Migration)
// ============================================================================

inline constexpr uint32_t kStateSnapshotMagic = 0x4F525354u; // 'ORST'
inline constexpr uint32_t kStateSnapshotVersion = 1u;
inline constexpr size_t kMaxSnapshotPorts = 64u;

struct BlendLayerSnapshot {
	uint64_t idHash = 0;
	float from = 0.f;
	float target = 0.f;
	float value = 0.f;
	float elapsed = 0.f;
	float duration = 0.f;
};

struct SpringSnapshot {
	uint64_t idHash = 0;
	float position = 0.f;
	float velocity = 0.f;
	float target = 0.f;
};

struct StateSnapshot {
	uint32_t magic = kStateSnapshotMagic;
	uint32_t version = kStateSnapshotVersion;
	uint32_t blendCount = 0;
	uint32_t springCount = 0;
	std::array<BlendLayerSnapshot, kMaxSnapshotPorts> blends{};
	std::array<SpringSnapshot, kMaxSnapshotPorts> springs{};

	constexpr bool valid() const noexcept {
		return magic == kStateSnapshotMagic && version == kStateSnapshotVersion &&
			   blendCount <= kMaxSnapshotPorts && springCount <= kMaxSnapshotPorts;
	}
};
static_assert( std::is_trivially_copyable_v<StateSnapshot> );

// ============================================================================
// Exact Closed-Form Matrix-Exponential Second-Order Spring-Damper
// ============================================================================

// Exact closed-form state transition matrix for the second-order spring-damper:
//   y'' + 2 * zeta * omega * y' + omega^2 * y = 0,   y(t) = x(t) - target.
// Computed via exact matrix exponential exp(A * dt) in double precision so all
// damping regimes (undamped, underdamped, critically damped, overdamped) remain
// unconditionally stable and time-step invariant for any finite dt >= 0.
struct SpringCoeffs {
	float p0 = 1.f; // y(t + dt) = p0 * y(t) + p1 * v(t)
	float p1 = 0.f;
	float v0 = 0.f; // v(t + dt) = v0 * y(t) + v1 * v(t)
	float v1 = 1.f;
};

inline SpringCoeffs springMatrixExp( float dt, float omega, float zeta ) {
	if ( !std::isfinite( dt ) || dt < 0.f )
		throw std::invalid_argument( "invalid spring interval" );
	if ( !std::isfinite( omega ) || omega <= 0.f )
		throw std::invalid_argument( "invalid spring angular frequency" );
	if ( !std::isfinite( zeta ) || zeta < 0.f )
		throw std::invalid_argument( "invalid spring damping ratio" );
	if ( dt == 0.f )
		return { 1.f, 0.f, 0.f, 1.f };

	const double h = double( dt );
	const double w = double( omega );
	const double z = double( zeta );
	constexpr double kDecayCutoff = 80.0;
	constexpr double kCriticalBand = 1e-5;

	if ( std::abs( z - 1.0 ) <= kCriticalBand ) {
		// Critically damped: repeated real eigenvalue r = -omega.
		const double lambda = w * h;
		if ( lambda > kDecayCutoff )
			return { 0.f, 0.f, 0.f, 0.f };
		const double e = std::exp( -lambda );
		return {
			float( e * ( 1.0 + lambda ) ),
			float( e * h ),
			float( -e * w * lambda ),
			float( e * ( 1.0 - lambda ) ),
		};
	}

	if ( z < 1.0 ) {
		// Underdamped (includes exact undamped harmonic case z == 0):
		// eigenvalues r = -zeta * omega +/- i * omega * sqrt(1 - zeta^2).
		const double decay = z * w * h;
		if ( decay > kDecayCutoff )
			return { 0.f, 0.f, 0.f, 0.f };
		const double beta = std::sqrt( 1.0 - z * z );
		const double wd = w * beta;
		const double theta = wd * h;
		const double e = std::exp( -decay );
		const double c = std::cos( theta );
		const double s = std::sin( theta );
		const double gamma = z / beta;
		return {
			float( e * ( c + gamma * s ) ),
			float( e * ( s / wd ) ),
			float( -e * ( w / beta ) * s ),
			float( e * ( c - gamma * s ) ),
		};
	}

	// Overdamped: two distinct negative real eigenvalues r1 < 0, r2 < 0.
	// Using decaying exponentials exp(r1*h) and exp(r2*h) avoids cosh/sinh overflow
	// for arbitrarily large dt.
	const double beta = std::sqrt( z * z - 1.0 );
	const double r1 = -w * ( z - beta ); // slower negative root
	const double r2 = -w * ( z + beta ); // faster negative root
	const double invDiff = 1.0 / ( r1 - r2 );
	const double e1 = ( -r1 * h > kDecayCutoff ) ? 0.0 : std::exp( r1 * h );
	const double e2 = ( -r2 * h > kDecayCutoff ) ? 0.0 : std::exp( r2 * h );
	const double p1 = ( e1 - e2 ) * invDiff;
	return {
		float( ( r1 * e2 - r2 * e1 ) * invDiff ),
		float( p1 ),
		float( -( w * w ) * p1 ),
		float( ( r1 * e1 - r2 * e2 ) * invDiff ),
	};
}

namespace detail {
inline bool springFinite( float v ) noexcept {
	return std::isfinite( v );
}
inline bool springFinite( simd_float3 v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
}
inline float springMaxAbs( float v ) noexcept {
	return std::fabs( v );
}
inline float springMaxAbs( simd_float3 v ) noexcept {
	return simd_reduce_max( simd_abs( v ) );
}
} // namespace detail

template <class T> class Spring {
	static_assert( std::is_same_v<T, float> || std::is_same_v<T, simd_float3>,
				   "Spring supports float and simd_float3" );

	float cachedDt_ = -1.f;
	float cachedOmega_ = -1.f;
	float cachedZeta_ = -1.f;
	SpringCoeffs cachedCoeffs_{};

public:
	T position{};
	T velocity{};
	T target{};
	float omega = 10.f;
	float zeta = 1.f;

	constexpr Spring() = default;
	Spring( float angularFrequency, float dampingRatio, T initial = T{} )
		: position( initial ), velocity( T{} ), target( initial ), omega( angularFrequency ),
		  zeta( dampingRatio ) {
		configure( angularFrequency, dampingRatio );
		if ( !detail::springFinite( initial ) )
			throw std::invalid_argument( "invalid spring initial value" );
	}

	void configure( float angularFrequency, float dampingRatio ) {
		if ( !std::isfinite( angularFrequency ) || angularFrequency <= 0.f )
			throw std::invalid_argument( "invalid spring angular frequency" );
		if ( !std::isfinite( dampingRatio ) || dampingRatio < 0.f )
			throw std::invalid_argument( "invalid spring damping ratio" );
		omega = angularFrequency;
		zeta = dampingRatio;
		cachedDt_ = -1.f;
		cachedOmega_ = -1.f;
		cachedZeta_ = -1.f;
	}

	void snap( T value ) {
		if ( !detail::springFinite( value ) )
			throw std::invalid_argument( "invalid spring snap value" );
		position = value;
		target = value;
		velocity = T{};
	}

	void setTarget( T newTarget ) {
		if ( !detail::springFinite( newTarget ) )
			throw std::invalid_argument( "invalid spring target" );
		target = newTarget;
	}

	void impulse( T deltaVelocity ) {
		if ( !detail::springFinite( deltaVelocity ) )
			throw std::invalid_argument( "invalid spring impulse" );
		velocity = velocity + deltaVelocity;
	}

	T advance( float dt ) {
		if ( cachedDt_ < 0.f || dt != cachedDt_ || omega != cachedOmega_ || zeta != cachedZeta_ ) [[unlikely]] {
			cachedCoeffs_ = springMatrixExp( dt, omega, zeta );
			cachedDt_ = dt;
			cachedOmega_ = omega;
			cachedZeta_ = zeta;
		}
		const SpringCoeffs c = cachedCoeffs_;
		const T disp = position - target;
		const T nextDisp = disp * c.p0 + velocity * c.p1;
		const T nextVel = disp * c.v0 + velocity * c.v1;
		position = target + nextDisp;
		velocity = nextVel;
		return position;
	}

	T step( T newTarget, float dt ) {
		setTarget( newTarget );
		return advance( dt );
	}

	bool settled( float posEps = 1e-4f, float velEps = 1e-4f ) const noexcept {
		return detail::springMaxAbs( position - target ) <= posEps &&
			   detail::springMaxAbs( velocity ) <= velEps;
	}

	T value() const noexcept { return position; }
	T vel() const noexcept { return velocity; }
	T goal() const noexcept { return target; }
};

// Bitmask-scheduled bank of scalar springs for stateful NodeGraphs.
// Settled springs clear their active bit and consume zero work on advance().
template <size_t N> class SpringBank {
	static_assert( N > 0 && N <= kMaxSnapshotPorts );

public:
	struct Config {
		float omega = 10.f;
		float zeta = 1.f;
		float initial = 0.f;
	};

private:
	std::array<Spring<float>, N> springs{};
	uint64_t active = 0;
	static constexpr uint64_t bit( size_t i ) noexcept { return uint64_t{ 1 } << i; }
	static constexpr float kSettlePosEps = 1e-5f;
	static constexpr float kSettleVelEps = 1e-5f;

public:
	explicit SpringBank( const std::array<Config, N>& profile ) {
		for ( size_t i = 0; i < N; ++i ) {
			const auto& cfg = profile[i];
			springs[i] = Spring<float>( cfg.omega, cfg.zeta, cfg.initial );
		}
	}

	template <size_t I> auto value() const noexcept {
		static_assert( I < N );
		return springs[I].position;
	}
	template <size_t I> auto velocity() const noexcept {
		static_assert( I < N );
		return springs[I].velocity;
	}
	template <size_t I> auto target() const noexcept {
		static_assert( I < N );
		return springs[I].target;
	}
	float value( size_t i ) const { return springs.at( i ).position; }
	float velocity( size_t i ) const { return springs.at( i ).velocity; }
	float target( size_t i ) const { return springs.at( i ).target; }
	bool moving() const noexcept { return active != 0; }
	uint64_t activeMask() const noexcept { return active; }

	template <class Visitor> void visit( Visitor&& f ) const {
		for ( const auto& s : springs ) {
			f( s.position );
			f( s.velocity );
			f( s.target );
		}
	}

	bool set( size_t i, float goal ) {
		auto& s = springs.at( i );
		if ( !std::isfinite( goal ) )
			throw std::invalid_argument( "invalid spring target" );
		if ( s.target == goal && s.settled( kSettlePosEps, kSettleVelEps ) )
			return false;
		s.target = goal;
		if ( s.settled( kSettlePosEps, kSettleVelEps ) ) {
			s.position = goal;
			s.velocity = 0.f;
			active &= ~bit( i );
		} else {
			active |= bit( i );
		}
		return true;
	}

	void impulse( size_t i, float deltaVel ) {
		auto& s = springs.at( i );
		s.impulse( deltaVel );
		if ( deltaVel != 0.f )
			active |= bit( i );
	}

	void snap( size_t i, float val ) {
		springs.at( i ).snap( val );
		active &= ~bit( i );
	}

	// Restore exact position, velocity, and target for live hot-reload migration.
	void restore( size_t i, float pos, float vel, float goal ) {
		auto& s = springs.at( i );
		if ( !std::isfinite( pos ) || !std::isfinite( vel ) || !std::isfinite( goal ) )
			throw std::invalid_argument( "invalid spring snapshot state" );
		s.position = pos;
		s.velocity = vel;
		s.target = goal;
		if ( s.zeta > 0.f && s.settled( kSettlePosEps, kSettleVelEps ) ) {
			s.position = goal;
			s.velocity = 0.f;
			active &= ~bit( i );
		} else {
			active |= bit( i );
		}
	}

	void exportSnapshot( const std::array<uint64_t, N>& idHashes, StateSnapshot& out ) const noexcept {
		out.springCount = static_cast<uint32_t>( N );
		for ( size_t i = 0; i < N; ++i ) {
			out.springs[i] =
				SpringSnapshot{ idHashes[i], springs[i].position, springs[i].velocity, springs[i].target };
		}
	}

	size_t importSnapshot( const std::array<uint64_t, N>& idHashes, const StateSnapshot& in ) noexcept {
		if ( !in.valid() )
			return 0;
		size_t migrated = 0;
		for ( size_t i = 0; i < N; ++i ) {
			const uint64_t key = idHashes[i];
			for ( uint32_t j = 0; j < in.springCount; ++j ) {
				if ( in.springs[j].idHash == key ) {
					const auto& rec = in.springs[j];
					if ( std::isfinite( rec.position ) && std::isfinite( rec.velocity ) &&
						 std::isfinite( rec.target ) ) {
						restore( i, rec.position, rec.velocity, rec.target );
						++migrated;
					}
					break;
				}
			}
		}
		return migrated;
	}

	bool advance( float dt ) {
		if ( !std::isfinite( dt ) || dt < 0.f )
			throw std::invalid_argument( "invalid spring interval" );
		if ( dt == 0.f || !active )
			return false;
		for ( uint64_t open = active; open; open &= open - 1 ) {
			const auto i = static_cast<size_t>( std::countr_zero( open ) );
			auto& s = springs[i];
			s.advance( dt );
			if ( s.zeta > 0.f && s.settled( kSettlePosEps, kSettleVelEps ) ) {
				s.position = s.target;
				s.velocity = 0.f;
				active &= ~bit( i );
			}
		}
		return true;
	}
};

// Migrate spring states between two differently sized/ordered banks by port ID hash.
template <size_t N, size_t M>
inline size_t migrateSpringBank( const SpringBank<N>& src, const std::array<uint64_t, N>& srcHashes,
								 SpringBank<M>& dst, const std::array<uint64_t, M>& dstHashes ) noexcept {
	StateSnapshot snap{};
	src.exportSnapshot( srcHashes, snap );
	return dst.importSnapshot( dstHashes, snap );
}

// ============================================================================
// Forward-Mode Automatic Differentiation (Dual<float> & Vectorized Dual3)
// Enables single-pass analytical Jacobian computation for IK / animation / optics.
// ============================================================================

template <class T = float> struct Dual {
	static_assert( std::is_floating_point_v<T>, "Dual requires floating-point scalar" );
	T v = T( 0 ); // Primal value
	T d = T( 0 ); // Tangent (directional derivative)

	constexpr Dual() = default;
	constexpr Dual( T primal, T tangent = T( 0 ) ) noexcept : v( primal ), d( tangent ) {}

	static constexpr Dual variable( T primal, T seed = T( 1 ) ) noexcept { return { primal, seed }; }
	static constexpr Dual constant( T primal ) noexcept { return { primal, T( 0 ) }; }

	constexpr Dual operator-() const noexcept { return { -v, -d }; }
	constexpr Dual operator+( Dual o ) const noexcept { return { v + o.v, d + o.d }; }
	constexpr Dual operator-( Dual o ) const noexcept { return { v - o.v, d - o.d }; }
	constexpr Dual operator*( Dual o ) const noexcept { return { v * o.v, d * o.v + v * o.d }; }
	constexpr Dual operator/( Dual o ) const noexcept {
		return { v / o.v, ( d * o.v - v * o.d ) / ( o.v * o.v ) };
	}

	constexpr Dual operator+( T s ) const noexcept { return { v + s, d }; }
	constexpr Dual operator-( T s ) const noexcept { return { v - s, d }; }
	constexpr Dual operator*( T s ) const noexcept { return { v * s, d * s }; }
	constexpr Dual operator/( T s ) const noexcept { return { v / s, d / s }; }

	friend constexpr Dual operator+( T s, Dual a ) noexcept { return { s + a.v, a.d }; }
	friend constexpr Dual operator-( T s, Dual a ) noexcept { return { s - a.v, -a.d }; }
	friend constexpr Dual operator*( T s, Dual a ) noexcept { return { s * a.v, s * a.d }; }
	friend constexpr Dual operator/( T s, Dual a ) noexcept {
		return { s / a.v, ( -s * a.d ) / ( a.v * a.v ) };
	}

	friend constexpr bool operator<( Dual a, Dual b ) noexcept { return a.v < b.v; }
	friend constexpr bool operator<=( Dual a, Dual b ) noexcept { return a.v <= b.v; }
	friend constexpr bool operator>( Dual a, Dual b ) noexcept { return a.v > b.v; }
	friend constexpr bool operator>=( Dual a, Dual b ) noexcept { return a.v >= b.v; }
	friend constexpr bool operator==( Dual a, Dual b ) noexcept { return a.v == b.v; }
	friend constexpr bool operator!=( Dual a, Dual b ) noexcept { return a.v != b.v; }
};

struct Dual3 {
	simd_float3 v{ 0.f, 0.f, 0.f };
	simd_float3 d{ 0.f, 0.f, 0.f };

	constexpr Dual3() = default;
	constexpr Dual3( simd_float3 primal, simd_float3 tangent = simd_float3{ 0.f, 0.f, 0.f } ) noexcept
		: v( primal ), d( tangent ) {}
	constexpr Dual3( Dual<float> x, Dual<float> y, Dual<float> z ) noexcept
		: v{ x.v, y.v, z.v }, d{ x.d, y.d, z.d } {}

	static constexpr Dual3 splat( Dual<float> s ) noexcept {
		return { simd_float3{ s.v, s.v, s.v }, simd_float3{ s.d, s.d, s.d } };
	}
	static constexpr Dual3 constant( simd_float3 primal ) noexcept {
		return { primal, simd_float3{ 0.f, 0.f, 0.f } };
	}

	constexpr Dual<float> x() const noexcept { return { v.x, d.x }; }
	constexpr Dual<float> y() const noexcept { return { v.y, d.y }; }
	constexpr Dual<float> z() const noexcept { return { v.z, d.z }; }

	constexpr Dual3 operator-() const noexcept { return { -v, -d }; }
	constexpr Dual3 operator+( Dual3 o ) const noexcept { return { v + o.v, d + o.d }; }
	constexpr Dual3 operator-( Dual3 o ) const noexcept { return { v - o.v, d - o.d }; }
	constexpr Dual3 operator*( Dual3 o ) const noexcept { return { v * o.v, d * o.v + v * o.d }; }
	constexpr Dual3 operator/( Dual3 o ) const noexcept {
		return { v / o.v, ( d * o.v - v * o.d ) / ( o.v * o.v ) };
	}

	constexpr Dual3 operator+( Dual<float> s ) const noexcept { return *this + splat( s ); }
	constexpr Dual3 operator-( Dual<float> s ) const noexcept { return *this - splat( s ); }
	constexpr Dual3 operator*( Dual<float> s ) const noexcept { return *this * splat( s ); }
	constexpr Dual3 operator/( Dual<float> s ) const noexcept { return *this / splat( s ); }
	friend constexpr Dual3 operator+( Dual<float> s, Dual3 a ) noexcept { return splat( s ) + a; }
	friend constexpr Dual3 operator-( Dual<float> s, Dual3 a ) noexcept { return splat( s ) - a; }
	friend constexpr Dual3 operator*( Dual<float> s, Dual3 a ) noexcept { return splat( s ) * a; }
	friend constexpr Dual3 operator/( Dual<float> s, Dual3 a ) noexcept { return splat( s ) / a; }

	constexpr Dual3 operator+( float s ) const noexcept { return { v + s, d }; }
	constexpr Dual3 operator-( float s ) const noexcept { return { v - s, d }; }
	constexpr Dual3 operator*( float s ) const noexcept { return { v * s, d * s }; }
	constexpr Dual3 operator/( float s ) const noexcept { return { v / s, d / s }; }
	friend constexpr Dual3 operator+( float s, Dual3 a ) noexcept { return { s + a.v, a.d }; }
	friend constexpr Dual3 operator-( float s, Dual3 a ) noexcept { return { s - a.v, -a.d }; }
	friend constexpr Dual3 operator*( float s, Dual3 a ) noexcept { return { s * a.v, s * a.d }; }
	friend constexpr Dual3 operator/( float s, Dual3 a ) noexcept {
		return { s / a.v, ( -s * a.d ) / ( a.v * a.v ) };
	}

	constexpr Dual3 operator+( simd_float3 s ) const noexcept { return { v + s, d }; }
	constexpr Dual3 operator-( simd_float3 s ) const noexcept { return { v - s, d }; }
	constexpr Dual3 operator*( simd_float3 s ) const noexcept { return { v * s, d * s }; }
	constexpr Dual3 operator/( simd_float3 s ) const noexcept { return { v / s, d / s }; }
	friend constexpr Dual3 operator+( simd_float3 s, Dual3 a ) noexcept { return { s + a.v, a.d }; }
	friend constexpr Dual3 operator-( simd_float3 s, Dual3 a ) noexcept { return { s - a.v, -a.d }; }
	friend constexpr Dual3 operator*( simd_float3 s, Dual3 a ) noexcept { return { s * a.v, s * a.d }; }
	friend constexpr Dual3 operator/( simd_float3 s, Dual3 a ) noexcept {
		return { s / a.v, ( -s * a.d ) / ( a.v * a.v ) };
	}
};

inline constexpr Dual3 operator+( Dual<float> s, simd_float3 v ) noexcept {
	return { s.v + v, simd_float3{ s.d, s.d, s.d } };
}
inline constexpr Dual3 operator+( simd_float3 v, Dual<float> s ) noexcept {
	return { v + s.v, simd_float3{ s.d, s.d, s.d } };
}
inline constexpr Dual3 operator-( Dual<float> s, simd_float3 v ) noexcept {
	return { s.v - v, simd_float3{ s.d, s.d, s.d } };
}
inline constexpr Dual3 operator-( simd_float3 v, Dual<float> s ) noexcept {
	return { v - s.v, simd_float3{ -s.d, -s.d, -s.d } };
}
inline constexpr Dual3 operator*( Dual<float> s, simd_float3 v ) noexcept {
	return { s.v * v, s.d * v };
}
inline constexpr Dual3 operator*( simd_float3 v, Dual<float> s ) noexcept {
	return { v * s.v, v * s.d };
}
inline constexpr Dual3 operator/( Dual<float> s, simd_float3 v ) noexcept {
	return { s.v / v, s.d / v };
}
inline constexpr Dual3 operator/( simd_float3 v, Dual<float> s ) noexcept {
	return { v / s.v, ( -v * s.d ) / ( s.v * s.v ) };
}

namespace ad {

inline Dual<float> abs( Dual<float> x ) noexcept {
	return { std::fabs( x.v ), x.v > 0.f ? x.d : ( x.v < 0.f ? -x.d : 0.f ) };
}
inline Dual<float> min( Dual<float> a, Dual<float> b ) noexcept {
	return a.v <= b.v ? a : b;
}
inline Dual<float> max( Dual<float> a, Dual<float> b ) noexcept {
	return a.v >= b.v ? a : b;
}
inline Dual<float> clamp( Dual<float> x, Dual<float> lo, Dual<float> hi ) noexcept {
	return min( max( x, lo ), hi );
}
inline Dual<float> sat( Dual<float> x ) noexcept {
	return clamp( x, Dual<float>{ 0.f, 0.f }, Dual<float>{ 1.f, 0.f } );
}
inline Dual<float> mix( Dual<float> a, Dual<float> b, Dual<float> t ) noexcept {
	return a + ( b - a ) * t;
}
inline Dual<float> curve( Dual<float> u ) noexcept {
	if ( u.v <= 0.f )
		return { 0.f, 0.f };
	if ( u.v >= 1.f )
		return { 1.f, 0.f };
	const float val = u.v * u.v * ( 3.f - 2.f * u.v );
	const float deriv = 6.f * u.v * ( 1.f - u.v ) * u.d;
	return { val, deriv };
}
inline Dual<float> sqrt( Dual<float> x ) noexcept {
	const float s = std::sqrt( x.v );
	return { s, s > 0.f ? ( 0.5f * x.d / s ) : 0.f };
}
inline Dual<float> exp( Dual<float> x ) noexcept {
	const float e = std::exp( x.v );
	return { e, e * x.d };
}
inline Dual<float> log( Dual<float> x ) noexcept {
	return { std::log( x.v ), x.d / x.v };
}
inline Dual<float> sin( Dual<float> x ) noexcept {
	return { std::sin( x.v ), std::cos( x.v ) * x.d };
}
inline Dual<float> cos( Dual<float> x ) noexcept {
	return { std::cos( x.v ), -std::sin( x.v ) * x.d };
}
inline Dual<float> floor( Dual<float> x ) noexcept {
	return { std::floor( x.v ), 0.f };
}
inline Dual<float> ceil( Dual<float> x ) noexcept {
	return { std::ceil( x.v ), 0.f };
}
inline Dual<float> round( Dual<float> x ) noexcept {
	return { std::round( x.v ), 0.f };
}
inline Dual<float> pow( Dual<float> a, Dual<float> b ) noexcept {
	const float val = std::pow( a.v, b.v );
	if ( b.d == 0.f ) {
		if ( b.v == 0.f || a.d == 0.f )
			return { val, 0.f };
		return { val, b.v * std::pow( a.v, b.v - 1.f ) * a.d };
	}
	const float termA = ( a.v != 0.f ) ? ( b.v * a.d / a.v ) : 0.f;
	const float termB = ( a.v > 0.f ) ? ( std::log( a.v ) * b.d ) : 0.f;
	return { val, val * ( termA + termB ) };
}
inline Dual<float> dot( Dual3 a, Dual3 b ) noexcept {
	return { simd_dot( a.v, b.v ), simd_dot( a.d, b.v ) + simd_dot( a.v, b.d ) };
}
inline Dual<float> dot( Dual3 a, simd_float3 b ) noexcept {
	return { simd_dot( a.v, b ), simd_dot( a.d, b ) };
}
inline Dual<float> dot( simd_float3 a, Dual3 b ) noexcept {
	return { simd_dot( a, b.v ), simd_dot( a, b.d ) };
}
inline Dual3 abs( Dual3 a ) noexcept {
	return { abs( a.x() ), abs( a.y() ), abs( a.z() ) };
}
inline Dual3 min( Dual3 a, Dual3 b ) noexcept {
	return { min( a.x(), b.x() ), min( a.y(), b.y() ), min( a.z(), b.z() ) };
}
inline Dual3 max( Dual3 a, Dual3 b ) noexcept {
	return { max( a.x(), b.x() ), max( a.y(), b.y() ), max( a.z(), b.z() ) };
}
inline Dual3 clamp( Dual3 x, Dual3 lo, Dual3 hi ) noexcept {
	return { clamp( x.x(), lo.x(), hi.x() ), clamp( x.y(), lo.y(), hi.y() ), clamp( x.z(), lo.z(), hi.z() ) };
}
inline Dual3 sat( Dual3 x ) noexcept {
	return { sat( x.x() ), sat( x.y() ), sat( x.z() ) };
}
inline Dual3 mix( Dual3 a, Dual3 b, Dual3 t ) noexcept {
	return a + ( b - a ) * t;
}
inline Dual3 curve3( Dual3 u ) noexcept {
	return { curve( u.x() ), curve( u.y() ), curve( u.z() ) };
}
inline Dual3 sqrt( Dual3 a ) noexcept {
	return { sqrt( a.x() ), sqrt( a.y() ), sqrt( a.z() ) };
}
inline Dual3 exp( Dual3 a ) noexcept {
	return { exp( a.x() ), exp( a.y() ), exp( a.z() ) };
}
inline Dual3 log( Dual3 a ) noexcept {
	return { log( a.x() ), log( a.y() ), log( a.z() ) };
}
inline Dual3 sin( Dual3 a ) noexcept {
	return { sin( a.x() ), sin( a.y() ), sin( a.z() ) };
}
inline Dual3 cos( Dual3 a ) noexcept {
	return { cos( a.x() ), cos( a.y() ), cos( a.z() ) };
}
inline Dual3 floor( Dual3 a ) noexcept {
	return { floor( a.x() ), floor( a.y() ), floor( a.z() ) };
}
inline Dual3 ceil( Dual3 a ) noexcept {
	return { ceil( a.x() ), ceil( a.y() ), ceil( a.z() ) };
}
inline Dual3 round( Dual3 a ) noexcept {
	return { round( a.x() ), round( a.y() ), round( a.z() ) };
}
inline Dual3 pow( Dual3 a, Dual3 b ) noexcept {
	return { pow( a.x(), b.x() ), pow( a.y(), b.y() ), pow( a.z(), b.z() ) };
}

} // namespace ad
} // namespace engine::graph
