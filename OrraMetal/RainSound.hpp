#pragma once
#include "City.hpp"
#include "Graph/Generated/Rainfall.hpp"
#include "RainTimbre.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>

namespace orra::ambience {
// Owner-thread projection. Water is the wetter of the two catchments,
// so a dry bank on one side never hides the quay on the other.
struct RainCue {
	uint8_t level = 0, rate = 0, tone = 0, water = 0, otherWater = 0;
	uint8_t leftLoss : 7 = 0, roof : 1 = 0, rightLoss : 7 = 0, rightWetter : 1 = 0;
	uint8_t leftGust : 4 = 0, rightGust : 4 = 0;
	bool operator==( const RainCue& ) const = default;
	static RainCue sample( float rain, float sleet, bool covered, bool below, float basin ) {
		if ( !( rain >= 0 && sleet >= 0 && rain + sleet <= 1.001f && basin >= 0 && basin <= 1 ) )
			throw std::invalid_argument( "Invalid precipitation at listener" );
		const auto r = graph::Rainfall::evaluate( { rain, sleet, covered, below, basin } );
		auto code = []( float u ) { return uint8_t( 255.f * u + .5f ); };
		if ( !code( r.density ) )
			return {};
		RainCue cue;
		cue.level = code( r.intensity );
		cue.rate = code( r.density );
		cue.tone = code( r.edge );
		cue.water = cue.otherWater = code( r.splash );
		cue.roof = covered;
		return cue;
	}
};
static_assert( sizeof( RainCue ) == 8 );

// World-locked bearings. Rotating the listener only remixes the same
// neighbourhood. An axis step is 1 cm, a diagonal step is sqrt(2) cm.
class RainRoom {
	static float firstWall( const City& city, V3 ear, int dx, int dy, float steps ) {
		auto tile = StaticTile::at( ear.xy );
		const auto low = tile.lowCm(), high = tile.highCm();
		float hit = steps + 1;
		float nextX = dx == 0 ? hit : dx < 0 ? ear.x - low.x : high.x - ear.x;
		float nextY = dy == 0 ? hit : dy < 0 ? ear.y - low.y : high.y - ear.y;
		// 380 cm axial or 270 cm on each diagonal axis. At most
		// 1 + 3 + 3 tiles, including a start on a negative seam.
		static_assert( StaticTile::centimetres == 100 );
		for ( int i = 0; i < 7; ++i ) {
			city.forEachBoundary( tile, [&]( const City::Parcel& p, uint32_t, const City::Boundary& b ) {
				// Open rail envelopes and narrow lamp posts pass the wash.
				if ( b.matter == City::Matter::Water || b.opticalCount ||
					 std::abs( b.centre.z - ear.z ) > b.half.z || std::max( b.half.x, b.half.y ) < 22.f )
					return;
				// Contact centres are parcel-local. The render origin can
				// be at the opposite corner for a negative parcel.
				const V2 c = b.centre.xy - ( ear.xy - V2{ p.x * City::block, p.y * City::block } );
				float enter = 0, leave = hit;
				auto crosses = [&]( float centre, float half, int direction ) {
					if ( !direction )
						return std::abs( centre ) <= half;
					enter = std::max( enter, direction * centre - half );
					leave = std::min( leave, direction * centre + half );
					return enter <= leave;
				};
				if ( crosses( c.x, b.half.x, dx ) && crosses( c.y, b.half.y, dy ) )
					hit = enter;
			} );
			const float step = std::min( nextX, nextY );
			if ( step >= hit )
				break;
			if ( step == nextX ) {
				tile.x += dx;
				nextX += StaticTile::centimetres;
			}
			if ( step == nextY ) {
				tile.y += dy;
				nextY += StaticTile::centimetres;
			}
		}
		return hit;
	}
	static bool openWater( const City& city, V3 p ) {
		const int x = int( std::floor( p.x / City::block ) ), y = int( std::floor( p.y / City::block ) );
		const auto reach = City::reach( x, y );
		const V2 local = p.xy - V2{ x * City::block, y * City::block };
		return reach.wet( local ) && !reach.bridge( local.x ) && !city.shelteredAt( { p.x, p.y, -57.f } );
	}

public:
	static RainCue hear( const City& city, V3 ear, V2 right, const weather::Climate& outside, bool covered ) {
		if ( ear.z < City::shelterFloorCm || ( outside.rain == 0 && outside.sleet == 0 ) )
			return {};
		if ( !( std::abs( simd_length_squared( right ) - 1.f ) < .0001f ) )
			throw std::invalid_argument( "Invalid rain listener orientation" );
		// XY pairs below are left and right speaker contributions.
		V2 loss{}, water{};
		const float waterGain = std::clamp( 1.f - std::abs( ear.z + 57.f ) / 900.f, 0.f, 1.f );
		for ( int dy = -1; dy <= 1; ++dy )
			for ( int dx = -1; dx <= 1; ++dx ) {
				if ( !dx && !dy )
					continue;
				const V2 ray{ float( dx ), float( dy ) };
				const float pan = simd_dot( ray, right ) * ( dx && dy ? .70710678f : 1.f );
				const V2 share = .125f * V2{ 1.f - pan, 1.f + pan };
				const float far = dx && dy ? 270.f : 380.f;
				const float wall = firstWall( city, ear, dx, dy, far );
				auto catchment = [&]( float steps, float weight ) {
					const V2 amount = share * weight;
					if ( steps >= wall ) {
						loss += amount * .68f;
						return;
					}
					const V3 p = ear + V3{ dx * steps, dy * steps, 0 };
					if ( !StaticTile::at( p.xy ).inside() || city.shelteredAt( p ) )
						loss += amount * .48f;
					else if ( waterGain > 0 && openWater( city, p ) )
						water += amount * waterGain;
				};
				catchment( far / 3.f, .38f );
				catchment( far, .62f );
			}
		const auto projected = [&]( float basin ) {
			return RainCue::sample( outside.rain, outside.sleet, covered, false,
									std::clamp( basin, 0.f, 1.f ) );
		};
		RainCue cue = projected( std::max( water.x, water.y ) );
		if ( !cue.level )
			return {};
		if ( water.x != water.y ) {
			cue.otherWater = projected( std::min( water.x, water.y ) ).water;
			cue.rightWetter = water.y > water.x && cue.otherWater != cue.water;
		}
		cue.leftLoss = uint8_t( 127.f * loss.x + .5f );
		cue.rightLoss = uint8_t( 127.f * loss.y + .5f );
		const float speed = simd_length( outside.windMps.xy );
		if ( speed > 0 && std::isfinite( speed ) ) {
			// Air moving to the right arrives from the left.
			const float cross = simd_dot( outside.windMps.xy, right ) / speed;
			const float scale = std::max( 1.f, resources::Storm::Estuary.data.gustMps );
			const float gust = std::min( 1.f, speed / scale );
			cue.leftGust = uint8_t( 15.f * gust * ( .70f + .30f * cross ) * ( 1.f - loss.x ) + .5f );
			cue.rightGust = uint8_t( 15.f * gust * ( .70f - .30f * cross ) * ( 1.f - loss.y ) + .5f );
		}
		return cue;
	}
};

// Channel tails belong to the audio processor. A silent cue neither
// reseeds the streams nor advances them after the release.
class RainVoice {
	struct Channel {
		RainTimbre timbre;
		float loss = 0, water = 0;
		float next( float rate, float edge, float roof, uint8_t obstruction, uint8_t basin,
					uint8_t gust ) noexcept {
			loss += ( float( obstruction ) / 127.f - loss ) * .00046f;
			water += ( float( basin ) / 255.f - water ) * .00057f;
			return timbre.next( rate, edge * ( 1.f - .58f * loss ), water, float( gust ) / 15.f, roof );
		}
		void reset() noexcept {
			timbre.resetTail();
			loss = water = 0;
		}
	};
	Channel left{ RainTimbre{ 0x18d3a469u } }, right{ RainTimbre{ 0x779abf15u } };
	float strength = 0, edge = 0;

public:
	bool active( const RainCue& cue ) const noexcept { return cue.level || strength > 0; }
	void add( const RainCue& cue, float& l, float& r ) noexcept {
		if ( !active( cue ) )
			return;
		const float gain = float( cue.level ) / 255.f;
		strength += ( gain - strength ) * .00063f;
		if ( !cue.level && strength < .00001f ) {
			strength = edge = 0;
			left.reset();
			right.reset();
			return;
		}
		edge += ( float( cue.tone ) / 255.f - edge ) * .00089f;
		const float rate = float( cue.rate ) / 255.f;
		const float a = left.next( rate, edge, cue.roof, cue.leftLoss,
								   cue.rightWetter ? cue.otherWater : cue.water, cue.leftGust );
		const float b = right.next( rate, edge, cue.roof, cue.rightLoss,
									cue.rightWetter ? cue.water : cue.otherWater, cue.rightGust );
		l += strength * ( 1.f - left.loss ) * ( a + .26f * b );
		r += strength * ( 1.f - right.loss ) * ( b + .26f * a );
	}
};
} // namespace orra::ambience
