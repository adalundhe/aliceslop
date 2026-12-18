#pragma once

// Sound in a room with a wall across it: how it gets round, and how long it rings.

#include "Bench.hpp"
#include "Engine/Audio/AcousticPropagation.hpp"

#include <algorithm>
#include <cmath>

namespace orra::bench {

class RoomsLab final : public Lab {
public:
	[[nodiscard]] Card card() const override {
		return { "room", "Sound in a room",
				 "the sound propagation engine: two rooms, a wall, a doorway, a sound and a listener.",
				 "OrraMetal/Engine/Audio/AcousticPropagation.hpp" };
	}

protected:
	void describe( Knobs& knobs ) override {
		std::vector<std::string> surfaces;
		for ( const Surface& surface : surfaceTable )
			surfaces.push_back( surface.name );
		knobs.number( "lengthM", length_, 4., 40., "From end to end, across the dividing wall." );
		knobs.number( "widthM", width_, 4., 40., "From side to side." );
		knobs.number( "heightM", height_, 2.5, 14., "From floor to ceiling." );
		knobs.choice( "walls", walls_, surfaces, "What the walls and ceiling are made of." );
		knobs.choice( "floor", floor_, surfaces, "What the floor is made of." );
		knobs.flag( "divided", divided_, "Whether a wall with a doorway crosses the middle." );
		knobs.number( "doorOpen", open_, 0., 1., "How far the door is open." );
		knobs.number( "doorAt", door_, 0., 1., "Where the doorway is along the wall." );
		knobs.number( "sourceX", sourceX_, .05, .95, "The sound, along the room." );
		knobs.number( "sourceY", sourceY_, .05, .95, "The sound, across the room." );
		knobs.number( "listenerX", listenerX_, .05, .95, "The listener, along the room." );
		knobs.number( "listenerY", listenerY_, .05, .95, "The listener, across the room." );
		knobs.number( "levelDb", level_, 40., 130., "How loud the sound is a metre away." );
	}

	void changed() override {
		using ::engine::audio::AcousticPortal;
		engine_.init( ::engine::audio::AcousticPropagationConfig{} );
		const uint32_t wall = engine_.registerMaterial( surface( walls_ ) );
		const uint32_t ground = engine_.registerMaterial( surface( floor_ ) );
		const float l = cm( length_ ) / 2.f, w = cm( width_ ) / 2.f, h = cm( height_ );
		constexpr float thick = 25.f;
		engine_.addBox( { -l, -w, -thick }, { l, w, 0.f }, ground );
		engine_.addBox( { -l, -w, h }, { l, w, h + thick }, wall );
		engine_.addBox( { -l - thick, -w, 0.f }, { -l, w, h }, wall );
		engine_.addBox( { l, -w, 0.f }, { l + thick, w, h }, wall );
		engine_.addBox( { -l, -w - thick, 0.f }, { l, -w, h }, wall );
		engine_.addBox( { -l, w, 0.f }, { l, w + thick, h }, wall );
		if ( divided_ ) {
			const float at = doorY(), top = std::min( 2.f * doorHalfHigh, h );
			engine_.addBox( { -half, -w, 0.f }, { half, at - doorHalfWide, h }, wall );
			engine_.addBox( { -half, at + doorHalfWide, 0.f }, { half, w, h }, wall );
			if ( h > top )
				engine_.addBox( { -half, at - doorHalfWide, top }, { half, at + doorHalfWide, h }, wall );
			// The leaf covers what is not open, so a shut door stops sound as a door does.
			const float gap = at - doorHalfWide + 2.f * doorHalfWide * float( 1. - open_ );
			if ( open_ < .999 ) {
				const uint32_t leaf = engine_.registerMaterial( surface( "oak" ) );
				engine_.addBox( { -2.f, at - doorHalfWide, 0.f }, { 2.f, gap, top }, leaf );
			}
			if ( open_ > .02 ) {
				AcousticPortal door;
				door.portalId = 1u;
				door.centerCm = { 0.f, ( gap + at + doorHalfWide ) / 2.f, top / 2.f };
				door.halfWidthCm = ( at + doorHalfWide - gap ) / 2.f;
				door.halfHeightCm = top / 2.f;
				(void)engine_.addPortal( door );
			}
		}
		engine_.rebuildBvh();
		::engine::audio::AcousticSourceQuery sound;
		sound.sourceId = 1u;
		sound.posCm = place( sourceX_, sourceY_ );
		sound.sourcePowerDbSpl = float( level_ );
		heard_ = engine_.evaluateSource( sound, place( listenerX_, listenerY_ ) );
		room_ = engine_.estimateRoomAcoustics( place( listenerX_, listenerY_ ) );
	}

	void results( Json& out ) const override {
		namespace flags = ::engine::audio::propagation_flags;
		Json ways = Json::array();
		const auto way = [this, &ways]( uint32_t flag, const char* name ) {
			if ( heard_.pathFlags & flag )
				ways.push( name );
		};
		way( flags::kDirectClear, "straight" );
		way( flags::kPortalDiffracted, "through the doorway" );
		way( flags::kEdgeDiffracted, "round an edge" );
		way( flags::kWallTransmitted, "through the wall" );
		Curve ring{ "Seconds to fade by 60 dB", {} }, arrives{ "Level heard", {} }, echoes{ "Echo", {} };
		for ( uint32_t band = 0; band < ::engine::audio::kAcousticOctaveBands; ++band ) {
			const double octave = std::log2( double( ::engine::audio::kOctaveBandCenterHz[band] ) / 1000. );
			ring.points.push_back( { octave, room_.rt60ByBandSec[band] } );
			// Energy is against the sound's own level a metre away, which is how the level heard is made up.
			const double energy = std::max( double( heard_.totalBandEnergy[band] ), 1.e-12 );
			arrives.points.push_back( { octave, std::max( level_ + 10. * std::log10( energy ), 0. ) } );
		}
		for ( uint32_t i = 0; i < heard_.earlyTapCount; ++i ) {
			const auto& tap = heard_.tapAt( i );
			const double loud = *std::max_element( tap.bandGain.begin(), tap.bandGain.end() );
			echoes.points.push_back( { tap.delaySec * 1000., loud } );
		}
		std::sort( echoes.points.begin(), echoes.points.end() );
		Json charts =
			Json::array()
				.push( pitchChart( "How long it rings", "Seconds", { ring } ) )
				.push( pitchChart( "What is heard", "Decibels", { arrives } ) );
		if ( echoes.points.size() > 1 )
			charts.push( chart( "The first echoes", "Milliseconds", "Gain", { echoes } ) );
		out.set( "ways", std::move( ways ) )
			.set( "levelHeardDb", rounded( heard_.receivedBroadbandDbSpl, 10. ) )
			.set( "ringsSeconds", rounded( room_.meanRt60Sec, 100. ) )
			.set( "clarityDb", rounded( heard_.clarityC50Db, 10. ) )
			.set( "distanceM", rounded( heard_.directDistanceM, 100. ) )
			.set( "seemsM", rounded( heard_.apparentDistanceM, 100. ) )
			.set( "volumeM3", rounded( room_.estimatedVolumeM3, 1. ) )
			.set( "echoes", heard_.earlyTapCount )
			.set( "charts", std::move( charts ) )
			.set( "figure", plan() );
	}

private:
	struct Surface {
		const char* name;
		int stock; // Less than zero is drapery, which is not a paving or building stock.
	};
	static constexpr std::array<Surface, 8> surfaceTable{ {
		{ "stone", ::engine::materials::StockWhin },
		{ "brick", ::engine::materials::StockStockBrick },
		{ "pine", ::engine::materials::StockPine },
		{ "oak", ::engine::materials::StockOak },
		{ "slate", ::engine::materials::StockSlateRoof },
		{ "lime plaster", ::engine::materials::StockLime },
		{ "earth", ::engine::materials::StockDust },
		{ "wool drapery", -1 },
	} };
	static constexpr float half = 15.f, doorHalfWide = 55.f, doorHalfHigh = 110.f;

	[[nodiscard]] static ::engine::audio::AcousticSurfaceMaterial surface( std::string_view name ) {
		for ( const Surface& each : surfaceTable )
			if ( each.name == name && each.stock >= 0 )
				return ::engine::audio::acousticSurfaceFromStock( ::engine::materials::StockKind( each.stock ),
																  0.f );
		return ::engine::audio::acousticSurfaceWoolDrapery( 0.f );
	}
	[[nodiscard]] static float cm( double metres ) { return float( metres * 100. ); }
	[[nodiscard]] float doorY() const {
		const float w = cm( width_ ) / 2.f - doorHalfWide - 10.f;
		return std::clamp( cm( width_ ) * float( door_ - .5 ), -w, w );
	}
	[[nodiscard]] simd_float3 place( double x, double y ) const {
		simd_float3 at{ cm( length_ * ( x - .5 ) ), cm( width_ * ( y - .5 ) ), 150.f };
		// Nothing stands inside the dividing wall.
		if ( divided_ && std::abs( at.x ) < half + 5.f )
			at.x = std::copysign( half + 5.f, at.x );
		return at;
	}

	[[nodiscard]] Json plan() const {
		Figure out( "m" );
		const double l = length_ / 2., w = width_ / 2.;
		out.box( "ground", { -l, -w }, { l, w } );
		const double at = doorY() / 100., wide = doorHalfWide / 100., thin = half / 100.;
		if ( divided_ ) {
			out.box( "solid", { -thin, -w }, { thin, at - wide } )
				.box( "solid", { -thin, at + wide }, { thin, w } );
			if ( open_ < .999 )
				out.box( "fourth", { -.05, at - wide }, { .05, at - wide + 2. * wide * ( 1. - open_ ) } );
		}
		const simd_float3 source = place( sourceX_, sourceY_ ) / 100.f,
						  ear = place( listenerX_, listenerY_ ) / 100.f;
		for ( uint32_t i = 0; i < std::min( heard_.earlyTapCount, 12u ); ++i ) {
			const simd_float3 from = heard_.tapAt( i ).arrivalDir;
			out.line( "quiet", { { ear.x, ear.y }, { ear.x + from.x * 1.4, ear.y + from.y * 1.4 } } );
		}
		const bool bent = ( heard_.pathFlags & ::engine::audio::propagation_flags::kDirectClear ) == 0;
		const simd_float3 way = bent ? heard_.diffractedDir : heard_.directDir;
		const double away = std::min( double( heard_.apparentDistanceM ), length_ );
		out.line( "first", { { ear.x, ear.y }, { ear.x + way.x * away, ear.y + way.y * away } },
				  "Seems to come from" );
		out.dot( "second", { source.x, source.y }, "Sound" ).dot( "third", { ear.x, ear.y }, "Listener" );
		return std::move( out ).json();
	}

	double length_ = 12., width_ = 8., height_ = 3.5, open_ = 1., door_ = .75, level_ = 80.;
	double sourceX_ = .8, sourceY_ = .4, listenerX_ = .2, listenerY_ = .4;
	std::string walls_ = "stone", floor_ = "oak";
	bool divided_ = true;
	::engine::audio::AcousticPropagationEngine engine_;
	::engine::audio::AcousticPropagationResult heard_;
	::engine::audio::DynamicRoomEstimate room_;
};

} // namespace orra::bench
