#pragma once
#include "Procession.hpp"
#include "AshSound.hpp"
#include "ThunderSound.hpp"
#include "Combat/ImpactAudio.hpp"
#include "RainSound.hpp"
#include "FilterSound.hpp"
#include "Graph/Generated/ReplyBell.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <string_view>

#ifdef __OBJC__
#import <AVFAudio/AVFAudio.h>
#include "City.hpp"
#include "Resources/Generated/Storm.hpp"
#include <cstdio>
#include <memory>
#endif

namespace orra {
// The play view publishes one complete listener state. Only the render
// callback touches oscillator phases, noise, filters and delay memory.
struct SoundMix {
	uint16_t stroke = 0;
	uint8_t room : 4 = 0, windMps : 4 = 0;
	uint8_t lampLeft = 0, lampRight = 0;
	int8_t bellPan = 0;
	// Two environment flags and four equal-power wing gains share
	// the final 16 bits of the original room descriptor.
	uint16_t sheltered : 1 = 0, live : 1 = 0, lowLeft : 4 = 0, lowRight : 4 = 0, highLeft : 3 = 0,
						 highRight : 3 = 0;
	ambience::ThunderCue thunder{};
	combat::ImpactMix impacts{};
	ambience::RainCue rain{};
	ambience::FilterMix filter{};
	// One metre per second per code. Keep calm at zero and smooth the
	// resulting gain in the existing two-band district wind filter.
	void air( V3 velocityMps ) {
		const float speed = simd_length( velocityMps );
		windMps = std::isfinite( speed ) ? uint8_t( std::min( 15.f, speed + .5f ) ) : 0;
	}
	void flight( AshLevels levels ) {
		lowLeft = levels[0];
		lowRight = levels[1];
		highLeft = levels[2];
		highRight = levels[3];
	}
	AshLevels flight() const {
		return { uint8_t( lowLeft ), uint8_t( lowRight ), uint8_t( highLeft ), uint8_t( highRight ) };
	}
	bool operator==( const SoundMix& ) const = default;
};
static_assert( sizeof( SoundMix ) == 40 + sizeof( combat::ImpactMix ) + sizeof( ambience::FilterMix ) &&
			   std::atomic<unsigned>::is_always_lock_free );

// One view writer, one source callback. Each owns a different slot. An
// exchange transfers ownership through the third slot, without a retry
// loop, a wide atomic load or a lock in the audio callback.
class ListenerSnapshots {
	static constexpr unsigned pending = 4;
	std::array<SoundMix, 3> slot{};
	unsigned writeSlot = 0, readSlot = 1;
	std::atomic<unsigned> spare{ 2 };

public:
	void publish( SoundMix value ) noexcept {
		slot[writeSlot] = value;
		writeSlot = spare.exchange( writeSlot | pending, std::memory_order_acq_rel ) & ~pending;
	}
	SoundMix read() noexcept {
		if ( spare.load( std::memory_order_acquire ) & pending )
			readSlot = spare.exchange( readSlot, std::memory_order_acq_rel ) & ~pending;
		return slot[readSlot];
	}
};

namespace ambience {
struct Room {
	std::string_view name;
	float wind, resonanceHz, reflection;
};
inline constexpr Room rooms[] = { { "Bell Street", 1.f, 147, .32f },
								  { "Lily Quay", 1.23f, 98, .18f },
								  { "Winter Gardens", .61f, 233, .43f },
								  { "Vale's Mortuary", .46f, 123, .58f },
								  { "Flower Station", .91f, 165, .45f },
								  { "Vesper's Opera", .37f, 196, .66f },
								  { "The Provost's Carillon", .85f, 110, .39f },
								  { "Chapel of Lost Hours", .26f, 174, .70f },
								  { "Choir Gallery", .32f, 220, .64f },
								  { "Blind Cistern", .23f, 131, .59f },
								  { "The Black Conduit", .18f, 82, .67f } };
constexpr float rate = 48000.f;
static_assert( rate == ThunderCue::sampleRate );
static_assert( rate == combat::ImpactMix::rate );
static_assert( std::size( rooms ) <= 16 );
constexpr float angular = 6.28318530718f / rate;
inline float smooth( float& x, float target, float amount ) {
	x += ( target - x ) * amount;
	return x;
}
// A damped oscillator. A stroke changes velocity, leaving displacement
// continuous even if the previous chime has not died away.
struct Mode {
	float velocity = 0, displacement = 0;
	float Next( float step, float decay, float impulse ) noexcept {
		velocity = ( velocity - step * displacement ) * decay + impulse;
		displacement = ( displacement + step * velocity ) * decay;
		return displacement;
	}
};
} // namespace ambience

// Tick state copied with the simulation. Latch the first eligible moment
// even when the reply closes or is accepted before the next frame.
class ReplyChime {
public:
	void Step( V3 player, float yaw, const Cast& cast, const Procession& procession ) {
		Observe( player, yaw, cast.replyCue(), procession.replyCue() );
		AshAcoustics image;
		for ( const auto& actor : procession.visible )
			image.gather( player, yaw, actor );
		if ( const auto* ghost = procession.afterimage() )
			image.gather( player, yaw, ghost->actor, ghost->elapsed );
		levels = image.levels();
	}
	void Observe( V3 player, float yaw, ReplyCue witness, ReplyCue apparition ) {
		if ( !witness.open || witness.instance != heardWitness )
			heardWitness = 0;
		if ( !apparition.open || apparition.instance != heardApparition )
			heardApparition = 0;
		// Engine::answer gives a selected apparition priority over a witness.
		const auto& owner = apparition.instance ? apparition : witness;
		auto& heard = apparition.instance ? heardApparition : heardWitness;
		if ( !owner.instance || !owner.open || heard )
			return;
		const V2 delta = owner.sourceCm - player.xy;
		const V2 right{ -sinf( yaw ), cosf( yaw ) };
		const auto cue =
			graph::ReplyBell::evaluate( { owner.instance != 0, owner.open, owner.eligible, heard != 0,
										  simd_dot( delta, right ), simd_length( delta ) } );
		if ( !cue.strike )
			return;
		heard = owner.instance;
		++serial;
		pan = int8_t( cue.panCode );
	}
	uint64_t digest() const {
		const auto owners = ( uint64_t( heardWitness ) << 32 ) | heardApparition;
		const auto bell = ( owners * 1099511628211ull ^ serial ) * 1099511628211ull ^ uint8_t( pan );
		const uint64_t flight = levels[0] | ( levels[1] << 4 ) | ( levels[2] << 8 ) | ( levels[3] << 11 );
		return bell ^ ( flight * 0xd6e8feb86659fd93ull );
	}

private:
	friend class SoundListener;
	AshLevels levels{};
	uint32_t heardWitness = 0, heardApparition = 0, serial = 0;
	int8_t pan = 0;
};

class SoundListener {
public:
	SoundListener() = default;
	// A fresh take must not re-strike a note that preceded its first tick.
	explicit SoundListener( const ReplyChime& opening ) : firstStroke( opening.serial ) {}
	SoundListener( const ReplyChime& opening, const combat::ImpactTrack& track,
				   const ambience::FilterTrack& filter )
		: firstStroke( opening.serial ), reader( track.opening() ), firstDrop( filter.opening() ) {}
	static float LampGain( float distanceCm, float energy ) noexcept {
		if ( !std::isfinite( distanceCm ) || !std::isfinite( energy ) || distanceCm < 0 )
			return 0;
		float reach = std::max( 0.f, 1 - distanceCm / 1050.f );
		return std::clamp( energy * reach * reach, 0.f, 1.f );
	}
	SoundMix Listen( std::string_view district, bool covered, float gas, float lampPan,
					 const ReplyChime& chime ) const {
		auto pan = []( float x ) { return std::isfinite( x ) ? std::clamp( x, -1.f, 1.f ) : 0.f; };
		SoundMix mix;
		mix.live = true;
		mix.sheltered = covered;
		mix.room = 0;
		for ( size_t i = 0; i < std::size( ambience::rooms ); ++i )
			if ( ambience::rooms[i].name == district ) {
				mix.room = uint8_t( i );
				break;
			}
		float amount = std::max( 0.f, pan( gas ) ) * 255.f;
		mix.lampLeft = uint8_t( amount * std::sqrt( .5f - .44f * pan( lampPan ) ) );
		mix.lampRight = uint8_t( amount * std::sqrt( .5f + .44f * pan( lampPan ) ) );
		mix.stroke = uint16_t( chime.serial - firstStroke );
		mix.bellPan = chime.serial == firstStroke ? 0 : chime.pan;
		mix.flight( chime.levels );
		return mix;
	}

#ifdef __OBJC__
	SoundMix Scene( const City& city, V3 player, float yaw, const ReplyChime& chime,
					const combat::ImpactTrack& track, const ambience::FilterTrack& filter ) {
		V3 ear = player + V3{ 0, 0, 152 };
		V2 side = { -sinf( yaw ), cosf( yaw ) };
		auto pan = [&]( V3 delta ) {
			return simd_dot( delta.xy, side ) / std::max( 50.f, simd_length( delta.xy ) );
		};
		float level = 0, lampPan = 0;
		for ( auto l : city.lights ) {
			auto delta = l.xyz - ear;
			if ( std::abs( delta.z ) > 390 )
				continue;
			float gain = SoundListener::LampGain( simd_length( delta ), l.w );
			if ( gain > level ) {
				level = gain;
				lampPan = pan( delta );
			}
		}
		bool covered = city.ceiling( player ) - player.z < 800;
		auto mix = Listen( City::district( player ), covered, level, lampPan, chime );
		mix.impacts = track.snapshot( reader );
		mix.filter = filter.snapshot( firstDrop, reader.origin, mix.impacts.origin() );
		const auto air = city.climate( ear );
		mix.air( air.windMps );
		if ( player.z >= City::shelterFloorCm ) {
			const auto exterior = air.sheltered ? city.climate( ear, false ) : air;
			mix.rain = ambience::RainRoom::hear( city, ear, side, exterior, air.sheltered );
		}
		const auto thunder = city.thunder( ear );
		if ( thunder.id )
			mix.thunder =
				ambience::ThunderCue::project( thunder.id, thunder.ageSeconds, thunder.distanceM,
											   thunder.strength, simd_dot( thunder.direction.xy, side ),
											   air.sheltered, resources::Storm::Estuary.data.rumbleSeconds );
		return mix;
	}
#endif

private:
	uint32_t firstStroke = 0;
	combat::ImpactTrack::Reader reader{};
	uint64_t firstDrop = 0;
};

class SoundDSP {
public:
	// Stereo planar floats at 48 kHz. No allocation or game-state reads.
	void Render( SoundMix mix, float* left, float* right, size_t count ) noexcept {
		using namespace ambience;
		if ( !count )
			return;
		if ( !mix.live ) {
			std::fill_n( left, count, 0.f );
			std::fill_n( right, count, 0.f );
			return;
		}
		auto& room = rooms[mix.room < std::size( rooms ) ? mix.room : 0];
		float exposure = room.wind * ( mix.sheltered ? .24f : 1.f ) * ( 1.f + .055f * mix.windMps );
		float bounce = room.reflection + ( mix.sheltered ? .07f : 0.f );
		bool strike = mix.stroke != lastStroke;
		lastStroke = mix.stroke;
		const auto wings = mix.flight();
		const bool rolling = thunder.begin( mix.thunder );
		const bool sounding = impacts.begin( mix.impacts, count );
		const bool raining = rain.active( mix.rain );
		const bool tapping =
			filter.begin( mix.filter, mix.impacts.origin(), mix.impacts.from, mix.impacts.through, count );
		for ( size_t i = 0; i < count; i++ ) {
			smooth( wind, exposure, .00016f );
			smooth( resonance, room.resonanceHz * angular, .00008f );
			smooth( reflection, bounce, .00013f );
			smooth( gasLeft, mix.lampLeft / 255.f, .00045f );
			smooth( gasRight, mix.lampRight / 255.f, .00045f );
			smooth( bellSide, mix.bellPan / 127.f, .004f );
			// Gusts move two bands of air together. The second, quieter
			// band wanders across the image on its own.
			if ( !untilGust ) {
				gustTarget = .88f + .38f * Noise();
				untilGust = 36000 + int( ( Noise() + 1 ) * 48000 );
			}
			--untilGust;
			smooth( gust, gustTarget, .00004f );
			float air = Noise(), side = Noise(), gas = Noise();
			float draft = smooth( warm, air, .056f ) - smooth( rumble, air, .007f );
			float width = smooth( wide, side, .095f ) - smooth( edge, side, .034f );
			float tone = pipe.Next( resonance, .9988f, .009f * air );
			float centre = ( draft * .066f + tone * .017f ) * gust * wind;
			float spread = width * .031f * wind;
			float hiss = ( smooth( flame, gas, .49f ) - smooth( hum, gas, .12f ) ) * .044f;
			float bell = Chime( strike );
			strike = false;
			float a = centre - spread + hiss * gasLeft + bell * ( 1 - .64f * bellSide );
			float b = centre + spread + hiss * gasRight + bell * ( 1 + .64f * bellSide );
			buzz.mix( angular, wings, a, b );
			if ( rolling )
				thunder.add( mix.thunder, a, b );
			if ( sounding )
				impacts.add( a, b );
			if ( raining )
				rain.add( mix.rain, a, b );
			// Cross-feed two unequal, damped early reflections. Both
			// feedback gains stay below unity even in the covered chapel.
			float l = smooth( returnLeft, delayRight[( cursor + 4096 - 2609 ) % 4096], .19f );
			float r = smooth( returnRight, delayLeft[( cursor + 4096 - 3389 ) % 4096], .19f );
			delayLeft[cursor] = a + reflection * l;
			delayRight[cursor] = b + reflection * r;
			float localL = delayLeft[cursor], localR = delayRight[cursor];
			if ( tapping )
				filter.add( localL, localR );
			left[i] = Limit( localL );
			right[i] = Limit( localR );
			cursor = ( cursor + 1 ) % 4096;
		}
	}

private:
	static float Limit( float x ) noexcept { return x / ( 1 + 4 * std::abs( x ) ); }
	float Noise() noexcept {
		seed ^= seed << 13;
		seed ^= seed >> 17;
		seed ^= seed << 5;
		return float( seed >> 8 ) * ( 1.f / 8388608 ) - 1;
	}
	float Chime( bool strike ) noexcept {
		using namespace ambience;
		struct Partial {
			float hz, decay, level;
		};
		constexpr Partial spectrum[] = { { 146.83f, .999982f, .024f }, { 293.97f, .999976f, .031f },
										 { 351.1f, .999952f, .013f },  { 591.8f, .999932f, .014f },
										 { 814.2f, .99986f, .009f },   { 1230.6f, .99973f, .007f } };
		static_assert( std::size( spectrum ) == std::tuple_size_v<decltype( bellModes )> );
		float sample = 0;
		for ( size_t j = 0; j < std::size( spectrum ); j++ ) {
			auto& mode = bellModes[j];
			auto part = spectrum[j];
			float kick = strike ? std::clamp( part.level - mode.velocity, 0.f, part.level ) : 0.f;
			sample += mode.Next( part.hz * angular, part.decay, kick );
		}
		return sample;
	}
	uint32_t seed = 0x1f46b92du;
	uint16_t lastStroke = 0;
	int untilGust = 0;
	float wind = 0, resonance = 147 * ambience::angular, reflection = 0;
	float gasLeft = 0, gasRight = 0, bellSide = 0, gust = .9f, gustTarget = .9f;
	float warm = 0, rumble = 0, wide = 0, edge = 0, flame = 0, hum = 0;
	ambience::Mode pipe;
	AshBuzz buzz;
	ambience::ThunderVoice thunder;
	combat::ImpactVoices<ambience::Mode> impacts;
	ambience::RainVoice rain;
	ambience::FilterVoices<ambience::Mode> filter;
	std::array<ambience::Mode, 6> bellModes{};
	std::array<float, 4096> delayLeft{}, delayRight{};
	size_t cursor = 0;
	float returnLeft = 0, returnRight = 0;
};

#ifdef __OBJC__
// The owning view starts this endpoint for live play only. No playback
// or device setup occurs when the view is constructed.
class Sound {
public:
	Sound() = default;
	Sound( const Sound& ) = delete;
	Sound& operator=( const Sound& ) = delete;
	~Sound() { Stop(); }
	bool Start() {
		if ( engine )
			return true;
		@try {
			auto channel = std::make_shared<Channel>();
			AVAudioEngine* candidate = [AVAudioEngine new];
			AVAudioFormat* device = [candidate.outputNode outputFormatForBus:0];
			if ( !device.channelCount || !( device.sampleRate > 0 ) ) {
				fprintf( stderr, "Saint Orra audio unavailable, no active output format\n" );
				return false;
			}
			AVAudioFormat* format =
				[[AVAudioFormat alloc] initStandardFormatWithSampleRate:ambience::rate channels:2];
			AVAudioSourceNodeRenderBlock render = ^OSStatus(
				BOOL* silent, const AudioTimeStamp*, AVAudioFrameCount frames, AudioBufferList* output ) {
			  if ( output->mNumberBuffers != 2 )
				  return kAudio_ParamError;
			  for ( int i = 0; i < 2; ++i ) {
				  const auto& b = output->mBuffers[i];
				  if ( !b.mData || b.mNumberChannels != 1 || b.mDataByteSize < frames * sizeof( float ) )
					  return kAudio_ParamError;
			  }
			  SoundMix mix = channel->target.read();
			  *silent = !mix.live;
			  channel->dsp.Render( mix, static_cast<float*>( output->mBuffers[0].mData ),
								   static_cast<float*>( output->mBuffers[1].mData ), frames );
			  return 0;
			};
			AVAudioSourceNode* source = [[AVAudioSourceNode alloc] initWithFormat:format renderBlock:render];
			if ( !source || !format ) {
				fprintf( stderr, "Saint Orra audio unavailable, could not create generator\n" );
				return false;
			}
			[candidate attachNode:source];
			[candidate connect:source to:candidate.mainMixerNode format:format];
			NSError* error = nil;
			if ( ![candidate startAndReturnError:&error] ) {
				fprintf( stderr, "Saint Orra audio could not start: %s\n",
						 error ? error.localizedDescription.UTF8String : "unknown error" );
				return false;
			}
			engine = candidate;
			output = channel;
			return true;
		} @catch ( NSException* exception ) {
			fprintf( stderr, "Saint Orra audio setup failed: %s\n", exception.description.UTF8String );
			return false;
		}
	}
	void Update( const City& city, V3 player, float yaw, const ReplyChime& chime,
				 const combat::ImpactTrack& track, const ambience::FilterTrack& filter ) {
		if ( !output )
			return;
		auto mix = listener.Scene( city, player, yaw, chime, track, filter );
		output->target.publish( mix );
	}
	void Stop() {
		[engine stop];
		engine = nil;
		output.reset();
		listener = {};
	}

private:
	struct Channel {
		ListenerSnapshots target;
		SoundDSP dsp;
	};
	AVAudioEngine* engine = nil;
	SoundListener listener;
	std::shared_ptr<Channel> output;
};
#endif
} // namespace orra
