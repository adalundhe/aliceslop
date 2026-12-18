#pragma once
#include "Game/Lighting/Daylight.hpp"
#include "Engine/Core/Entity.hpp"
#include "Game/Core/EngineBindings.hpp"

namespace orra::lighting {
enum class LightError : uint8_t { InvalidSky, InvalidExposure, InvalidPosition, InvalidCalibration };
struct Conditions {
	const weather::Climate& exterior;
	V3 renderOrigin;
};
struct MeterState {
	Daylight light;
	float gain = 0;
	uint64_t changes = 0;
};
struct ProbeState {
	V3 localCm{};
	uint64_t changes = 0;
};
struct CameraMeter;
struct LightProbe;

struct SampleSky {
	using Receivers = Components<CameraMeter>;
	using Reply = MeterState;
	using Error = LightError;
	using Services = Conditions;
	float gain;
	Reply initial() const { return {}; }
};
struct LocateProbe {
	using Receivers = Components<LightProbe>;
	using Reply = ProbeState;
	using Error = LightError;
	using Services = Conditions;
	V3 worldCm;
	Reply initial() const { return {}; }
};

struct CameraMeter {
	Instance<Calibration, MeterState> meter;
	bool current( SampleSky request, const Conditions& env ) const {
		const auto& s = meter.state;
		return !env.exterior.sheltered && s.changes && s.gain == request.gain &&
			   s.light.matches( env.exterior );
	}
	auto receive( SampleSky request, const MeterState& ) const {
		return fx::defer<MeterState, LightError, Conditions>( [self = *this, request]( const Conditions& env ) {
			using R = fx::Result<MeterState, LightError>;
			if ( self.current( request, env ) )
				return R::success( self.meter.state );
			const auto& air = env.exterior;
			auto unit = []( float f ) { return f >= 0.f && f <= 1.000001f; };
			if ( !Discharge::valid( air ) || air.sheltered || !unit( air.daylight ) || !unit( air.fog ) ||
				 !unit( air.wetness ) || !unit( air.snowCover ) || !unit( air.rain ) || !unit( air.snow ) ||
				 !unit( air.sleet ) || !unit( air.precipitation() ) ||
				 !( std::abs( simd_length_squared( air.lightDirection ) - 1.f ) < .00005f ) ||
				 !std::isfinite( simd_length_squared( air.windMps.xy ) ) )
				return R::failure( LightError::InvalidSky );
			if ( !( request.gain > 0.f && std::isfinite( request.gain ) ) )
				return R::failure( LightError::InvalidExposure );
			const Daylight light( air, self.meter.base->data );
			if ( !( light.exposure > 0.f && std::isfinite( light.exposure * request.gain ) &&
					simd_all( light.direct >= 0.f ) && light.direct.w <= 1.000001f &&
					std::isfinite( simd_reduce_add( light.direct ) ) ) )
				return R::failure( LightError::InvalidCalibration );
			return R::success( { light, request.gain, self.meter.state.changes + 1 } );
		} );
	}
};
struct LightProbe {
	Instance<Calibration, ProbeState> probe;
	V3 position( LocateProbe request, const Conditions& env ) const {
		return request.worldCm - env.renderOrigin + V3{ 0, 0, probe.base->data.sampleHeightCm };
	}
	bool current( LocateProbe request, const Conditions& env ) const {
		return probe.state.changes && simd_equal( probe.state.localCm, position( request, env ) );
	}
	auto receive( LocateProbe request, const ProbeState& ) const {
		return fx::defer<ProbeState, LightError, Conditions>( [self = *this, request]( const Conditions& env ) {
			using R = fx::Result<ProbeState, LightError>;
			if ( self.current( request, env ) )
				return R::success( self.probe.state );
			const V3 local = self.position( request, env );
			if ( !std::isfinite( simd_length_squared( local ) ) )
				return R::failure( LightError::InvalidPosition );
			return R::success( { local, self.probe.state.changes + 1 } );
		} );
	}
};

inline void attachLight( Registry& world, Entity camera, Entity subject,
						 const Resource<Calibration>& base = resources::SkyResponse::Exterior ) {
	if ( !world.alive( camera ) || !world.alive( subject ) || world.get<CameraMeter>( camera ) ||
		 world.get<LightProbe>( subject ) )
		throw std::logic_error( "Invalid or duplicate lighting attachment" );
	if ( !world.attach( camera, CameraMeter{ Instance<Calibration, MeterState>( &base ) } ) ||
		 !world.attach( subject, LightProbe{ Instance<Calibration, ProbeState>( &base ) } ) )
		throw std::logic_error( "Missing lighting attachment" );
}
void attachLight( Registry&, Entity, Entity, const Resource<Calibration>&& ) = delete;

struct Reading {
	MeterState sensor;
	ProbeState receiver;
};
using ReadError = std::variant<Delivery, LightError>;
using ReadResult = fx::Result<Reading, ReadError>;

// Read effects are immutable and may be evaluated on a copied registry.
// Only the owning renderer commits the resulting state at the barrier.
inline auto survey( Entity camera, Entity subject, SampleSky sky, LocateProbe position ) {
	return camera.send( sky ).zip( subject.send( position ) ).map( []( const auto& pair ) {
		return Reading{ pair.first, pair.second };
	} );
}
inline ReadResult resolveLight( Registry& world, Entity camera, Entity subject, SampleSky sky,
								LocateProbe position, const Conditions& env ) {
	const auto* sensor = world.get<CameraMeter>( camera );
	const auto* receiver = world.get<LightProbe>( subject );
	// No work is scheduled from time alone, including across a held jitter cycle.
	if ( sensor && receiver && sensor->current( sky, env ) && receiver->current( position, env ) )
		return ReadResult::success( { sensor->meter.state, receiver->probe.state } );
	auto r = survey( camera, subject, sky, position ).run( { world, env } );
	if ( !r )
		return r;
	if ( !sensor || !receiver )
		throw std::logic_error( "Missing lighting delivery" );
	const auto& sample = r.value();
	const bool newMeter = sample.sensor.changes != sensor->meter.state.changes;
	const bool newProbe = sample.receiver.changes != receiver->probe.state.changes;
	const CameraMeter nextMeter{ { sensor->meter.base, sample.sensor } };
	const LightProbe nextProbe{ { receiver->probe.base, sample.receiver } };
	if ( ( newMeter && !world.replace( camera, nextMeter ) ) ||
		 ( newProbe && !world.replace( subject, nextProbe ) ) )
		throw std::logic_error( "Lighting changed during publication" );
	return r;
}
} // namespace orra::lighting
