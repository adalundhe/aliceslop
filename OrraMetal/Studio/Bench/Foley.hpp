#pragma once

// Sound made from what happens and not from a recording: something dragged, something swung, rain.

#include "Bench.hpp"
#include "Engine/Audio/ProceduralFoley.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>

namespace orra::bench {

class FoleyLab final : public Lab {
public:
	[[nodiscard]] Card card() const override {
		return {
			"foley", "Made sound",
			"the procedural sound synthesizers: a drag across stone or wood, a blade through air, and rain.",
			"OrraMetal/Engine/Audio/ProceduralFoley.hpp" };
	}

protected:
	void describe( Knobs& knobs ) override {
		std::vector<std::string> surfaces;
		for ( const Surface& surface : surfaceTable )
			surfaces.push_back( surface.name );
		knobs.choice( "sound", sound_, { "drag", "swing", "rain" }, "What happens." );
		knobs.choice( "dragSurface", surface_, surfaces, "What it is dragged across." );
		knobs.number( "dragForceN", force_, 1., 600., "How hard it presses." );
		knobs.number( "dragSpeedMps", slip_, .02, 8., "How fast it slides." );
		knobs.number( "dragWetness", wet_, 0., 1., "How wet the surface is." );
		knobs.number( "swingSpeedMps", swing_, 2., 90., "How fast the edge moves through the air." );
		knobs.number( "swingWidthMm", width_, 1., 80., "How thick the edge is. A thin one whistles higher." );
		knobs.choice( "rainSurface", rainOn_, { "puddle", "slate", "wet cloth", "iron grate" },
					  "What it falls on." );
		knobs.number( "rainDropMm", drop_, .8, 6., "How large the drops are." );
		knobs.number( "rainPerSecond", rate_, 1., 400., "How many fall in a second." );
	}

	void changed() override {
		namespace audio = ::engine::audio;
		const audio::ProceduralFoleyConfig settings;
		const uint32_t rate = settings.sampleRateHz, total = uint32_t( seconds * rate );
		wave_.assign( total, 0.f );
		constexpr uint32_t block = 256;
		expectedHz_ = 0.;
		if ( sound_ == "drag" ) {
			audio::ScrapeRollSynthesizer drag( settings );
			const auto found = std::find_if( surfaceTable.begin(), surfaceTable.end(),
											 [this]( const Surface& each ) { return each.name == surface_; } );
			drag.configureFromStock( ::engine::materials::StockKind( found->stock ), .4f, float( wet_ ) );
			for ( uint32_t at = 0; at < total; at += block ) {
				// It starts, holds and stops, as a hand does.
				const double along = double( at ) / total;
				const double pace = std::min( { 1., along * 8., ( 1. - along ) * 6. } );
				audio::ScrapeContactInput contact;
				contact.normalForceN = float( force_ );
				contact.slipVelocityMps = float( slip_ * pace );
				contact.wetness01 = float( wet_ );
				drag.renderBlock( contact, wave_.data() + at, std::min( block, total - at ) );
			}
		} else if ( sound_ == "swing" ) {
			audio::AeroacousticWhooshSynth air( settings );
			expectedHz_ = air.computeStrouhalFreqHz( float( swing_ ), float( width_ / 1000. ) );
			for ( uint32_t at = 0; at < total; at += block ) {
				const double along = double( at ) / total;
				audio::AeroacousticInput edge;
				edge.relativeSpeedMps = float( swing_ * std::pow( std::sin( M_PI * along ), 2. ) );
				edge.characteristicDimM = float( width_ / 1000. );
				air.renderBlock( edge, wave_.data() + at, std::min( block, total - at ) );
			}
		} else {
			audio::RaindropSurfaceSynth rain( settings );
			const auto on = rainOn_ == "slate"		  ? audio::RainSurfaceKind::SlateRoof
							: rainOn_ == "wet cloth"  ? audio::RainSurfaceKind::WetCloth
							: rainOn_ == "iron grate" ? audio::RainSurfaceKind::IronGrate
													  : audio::RainSurfaceKind::Puddle;
			double due = 0.;
			uint32_t count = 0;
			for ( uint32_t at = 0; at < total; at += block ) {
				for ( ; due <= double( at ) / rate; ++count ) {
					rain.triggerDrop( on, float( drop_ ), 6.5f, count * 2654435761u + 1u );
					// Spaced unevenly, each gap by the drop's own number, so it never ticks like a clock.
					due += ( .35 + 1.3 * double( ( count * 7919u ) % 1000u ) / 1000. ) / rate_;
				}
				rain.renderBlock( wave_.data() + at, std::min( block, total - at ) );
			}
		}
		save( rate );
	}

	void results( Json& out ) const override {
		const uint32_t rate = ::engine::audio::ProceduralFoleyConfig{}.sampleRateHz;
		Curve high{ "Highest", {}, "first" }, low{ "Lowest", {}, "first" }, bands{ "Level", {} };
		constexpr size_t parts = 240;
		float peak = 0.f;
		double power = 0.;
		for ( size_t i = 0; i < parts; ++i ) {
			const auto from = wave_.begin() + std::ptrdiff_t( i * wave_.size() / parts );
			const auto to = wave_.begin() + std::ptrdiff_t( ( i + 1 ) * wave_.size() / parts );
			const auto [least, most] = std::minmax_element( from, to );
			const double at = seconds * double( i ) / parts;
			high.points.push_back( { at, *most } );
			low.points.push_back( { at, *least } );
			peak = std::max( { peak, *most, -*least } );
		}
		for ( const float sample : wave_ )
			power += double( sample ) * sample;
		// The middle of it, through a window, measured band by band.
		constexpr size_t span = 8192;
		const size_t from = ( wave_.size() - span ) / 2;
		double loudest = 1.e-12, loudestHz = 0.;
		std::vector<std::pair<double, double>> levels;
		for ( double octave = -4.; octave <= 4.; octave += .125 ) {
			const double hz = 1000. * std::exp2( octave ), turn = 2. * std::cos( 2. * M_PI * hz / rate );
			double one = 0., two = 0.;
			for ( size_t i = 0; i < span; ++i ) {
				const double window = .5 - .5 * std::cos( 2. * M_PI * double( i ) / ( span - 1 ) );
				const double next = window * wave_[from + i] + turn * one - two;
				two = one;
				one = next;
			}
			const double level = std::sqrt( std::max( one * one + two * two - turn * one * two, 0. ) );
			levels.push_back( { octave, level } );
			if ( level > loudest ) {
				loudest = level;
				loudestHz = hz;
			}
		}
		for ( const auto& [octave, level] : levels )
			bands.points.push_back( { octave, std::max( 20. * std::log10( level / loudest + 1.e-9 ), -90. ) } );
		out.set( "seconds", seconds )
			.set( "peak", rounded( peak ) )
			.set( "loudness", rounded( std::sqrt( power / double( wave_.size() ) ) ) )
			.set( "loudestHz", rounded( loudestHz, 1. ) );
		if ( expectedHz_ > 0. )
			out.set( "expectedHz", rounded( expectedHz_, 1. ) );
		if ( !file_.empty() )
			out.set( "soundFile", file_ );
		out.set( "charts",
				 Json::array()
					 .push( bandChart( "The wave", "Seconds", "Level", high, low ) )
					 .push( pitchChart( "Pitch", "Decibels under the loudest", { bands } ) ) );
	}

private:
	struct Surface {
		const char* name;
		int stock;
	};
	static constexpr std::array<Surface, 8> surfaceTable{ {
		{ "stone", ::engine::materials::StockWhin },
		{ "setts", ::engine::materials::StockSett },
		{ "brick", ::engine::materials::StockStockBrick },
		{ "pine", ::engine::materials::StockPine },
		{ "oak", ::engine::materials::StockOak },
		{ "slate", ::engine::materials::StockSlateRoof },
		{ "grit", ::engine::materials::StockGrit },
		{ "asphalt", ::engine::materials::StockAsphalt },
	} };
	static constexpr double seconds = 1.2;

	// Written as a file so that a client can play it. One file, written over each time.
	void save( uint32_t rate ) {
		file_.clear();
		std::error_code missing;
		const std::filesystem::path folder =
			std::filesystem::current_path( missing ) / "Saved/OrraMetal/Studio";
		if ( missing || !std::filesystem::is_directory( folder, missing ) )
			return;
		const std::string path = ( folder / "bench-sound.wav" ).string(), next = path + ".writing";
		std::FILE* file = std::fopen( next.c_str(), "wb" );
		if ( !file )
			return;
		const auto word = [file]( uint32_t value, int bytes ) {
			for ( int i = 0; i < bytes; ++i )
				std::fputc( int( value >> ( 8 * i ) & 0xff ), file );
		};
		const uint32_t bytes = uint32_t( wave_.size() ) * 2;
		std::fputs( "RIFF", file );
		word( 36 + bytes, 4 );
		std::fputs( "WAVEfmt ", file );
		word( 16, 4 );
		word( 1, 2 );
		word( 1, 2 );
		word( rate, 4 );
		word( rate * 2, 4 );
		word( 2, 2 );
		word( 16, 2 );
		std::fputs( "data", file );
		word( bytes, 4 );
		for ( const float sample : wave_ )
			word( uint32_t( uint16_t( int16_t( std::lround( 32767. * std::clamp( sample, -1.f, 1.f ) ) ) ) ),
				  2 );
		const bool whole = std::fclose( file ) == 0;
		std::filesystem::rename( next, path, missing );
		if ( whole && !missing )
			file_ = path;
	}

	std::string sound_ = "drag", surface_ = "stone", rainOn_ = "puddle", file_;
	double force_ = 60., slip_ = 1.2, wet_ = 0., swing_ = 35., width_ = 6., drop_ = 2.4, rate_ = 24.;
	double expectedHz_ = 0.;
	std::vector<float> wave_;
};

} // namespace orra::bench
