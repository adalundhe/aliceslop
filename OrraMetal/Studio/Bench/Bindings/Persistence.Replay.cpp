// Persistence: an hour of play in a small archive, and the tick at which two runs of it part.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Persistence/Frontier/LongReplayDesyncBisector.hpp"

#include <cmath>
#include <cstdint>
#include <vector>

using namespace engine::persistence::frontier;
namespace fx = engine::fx;

namespace {

// --- The archive --------------------------------------------------------------------------------------

// What is played: how often the stick is moved and a button pressed, and how much state a keyframe holds.
struct Session {
	uint32_t minutes = 3;
	uint32_t steerEveryTicks = 8, pressEveryTicks = 45;
	uint32_t keyframeBytes = 512;
	uint64_t worldSeed = 0xCAFEBABE;
};

// A LongReplayBuildStats without the time it took, and what a reader then finds in the archive.
struct Built {
	uint32_t totalTicks = 0, inputChunkCount = 0, keyframeCount = 0;
	uint64_t rawInputBytes = 0, planarInputBytes = 0, compressedInputBytes = 0;
	uint64_t rawKeyframeBytes = 0, compressedKeyframeBytes = 0, totalArchiveBytes = 0;
	double bytesPerTick = 0.;
	uint32_t readerTotalTicks = 0, readerChunks = 0, readerKeyframes = 0;
};

// --- Two runs -----------------------------------------------------------------------------------------

struct Run {
	uint32_t minutes = 6;
};

// Where the second run goes wrong: at one tick only, or from that tick on.
struct Fault {
	uint32_t divergentTick = 14285;
	ReplaySubsystem subsystem = ReplaySubsystem::Physics;
	bool diverges = true, staysDiverged = true;
};

// A DesyncBisectReport without the time it took.
struct Found {
	bool diverged = false;
	uint32_t firstDivergentTick = 0;
	ReplaySubsystem offendingSubsystem = ReplaySubsystem::Physics;
	uint32_t divergentSubsystemMask = 0, expectedSubsystemCrc = 0, actualSubsystemCrc = 0;
	uint32_t probeCount = 0;
	std::vector<BisectProbe> probes;
};

const orra::bench::Bound replay{ []( orra::bench::Bindings& bind ) {
	constexpr std::string_view header = "OrraMetal/Engine/Persistence/Frontier/LongReplayDesyncBisector.hpp";

	bind.at( header, "Replay archive size by input activity" )
		.config<LongReplayDesyncBisectorConfig>()
		.input<Session>()
		.limit( "minutes", 1, 60 )
		.limit( "steerEveryTicks", 1, 600 )
		.limit( "pressEveryTicks", 1, 600 )
		.limit( "keyframeBytes", 0, 65536 )
		.answer( []( const Session& in, const LongReplayDesyncBisectorConfig& config ) -> fx::Result<Built, ReplayArchiveError> {
			using Answer = fx::Result<Built, ReplayArchiveError>;
			const uint32_t ticks = in.minutes * 60u * config.tickRateHz;
			LongReplayRecorder recorder( config, in.worldSeed, 0xB01D2026ull );
			recorder.reserveTicks( ticks );
			std::vector<uint8_t> state( in.keyframeBytes );
			ReplayInputFrame frame{};
			for ( uint32_t tick = 0; tick < ticks; ++tick ) {
				// The stick goes slowly round and the camera follows it, as in the engine test's exploration.
				if ( tick % in.steerEveryTicks == 0 ) {
					const float angle = float( tick ) * .002f;
					frame.moveX = ReplayInputFrame::quantizeAxis( std::cos( angle ) * .85f );
					frame.moveY = ReplayInputFrame::quantizeAxis( std::sin( angle ) * .85f );
					frame.lookX = ReplayInputFrame::quantizeAxis( std::sin( angle * .5f ) * .2f );
				}
				frame.actionMask = tick % in.pressEveryTicks < 6u ? 1u << 2u : 0u;
				recorder.recordInput( frame );
				if ( tick % config.keyframeIntervalTicks == 0 ) {
					for ( size_t at = 0; at < state.size(); ++at )
						state[at] = uint8_t( ( at >> 4u ) + tick / config.keyframeIntervalTicks );
					if ( const auto kept = recorder.recordKeyframe( tick, state, uint64_t( tick ) + 1ull ); !kept )
						return Answer::failure( kept.error() );
				}
			}
			LongReplayBuildStats stats{};
			const auto archive = recorder.finalizeArchive( &stats );
			if ( !archive )
				return Answer::failure( archive.error() );
			const auto reader = LongReplayArchiveReader::open( archive.value() );
			if ( !reader )
				return Answer::failure( reader.error() );
			return Answer::success( { stats.totalTicks, stats.inputChunkCount, stats.keyframeCount, stats.rawInputBytes,
									  stats.planarInputBytes, stats.compressedInputBytes, stats.rawKeyframeBytes,
									  stats.compressedKeyframeBytes, stats.totalArchiveBytes, stats.bytesPerTick,
									  reader.value().totalTicks(), uint32_t( reader.value().chunks().size() ),
									  uint32_t( reader.value().keyframes().size() ) } );
		} )
		.sweep( "steerEveryTicks", 1, 60 );

	bind.at( header, "First divergent tick and subsystem by bisection", "Bisector" )
		.config<LongReplayDesyncBisectorConfig>()
		.input<Fault>()
		.input<Run>( "run" )
		.limit( "divergentTick", 0, 216000 )
		.limit( "run.minutes", 1, 60 )
		// The digests of a run that went right. They are the game's own; these are the engine test's accumulators.
		.make( []( const Run& in, const LongReplayDesyncBisectorConfig& config ) {
			const uint32_t ticks = in.minutes * 60u * config.tickRateHz;
			SubsystemDigestTrace reference;
			reference.reserve( ticks );
			uint32_t physics = 0x10203040u, ai = 0x20304050u, combat = 0x30405060u, weather = 0x40506070u, economy = 0x50607080u;
			for ( uint32_t tick = 0; tick < ticks; ++tick ) {
				physics = physics * 1664525u + 1013904223u;
				ai = ai * 1103515245u + ( tick >> 2u ) + 12345u;
				combat = combat * 22695477u + ( physics & 0xFFu );
				weather += 2654435761u + ( tick >> 5u );
				economy ^= ( tick >> 6u ) * 0x45d9f3bu;
				reference.recordTick( tick, physics, ai, combat, weather, economy );
			}
			return reference;
		} )
		.answer( []( const SubsystemDigestTrace& reference, const Fault& in,
					 const LongReplayDesyncBisectorConfig& config ) -> fx::Result<Found, ReplayArchiveError> {
			using Answer = fx::Result<Found, ReplayArchiveError>;
			SubsystemDigestTrace candidate;
			candidate.reserve( reference.size() );
			for ( size_t at = 0; at < reference.size(); ++at ) {
				const TickSubsystemDigest& was = reference[at];
				std::array<uint32_t, 5> crc{ was.physicsCrc, was.aiCrc, was.combatCrc, was.weatherCrc, was.economyCrc };
				const bool wrong = in.diverges && ( in.staysDiverged ? was.tick >= in.divergentTick : was.tick == in.divergentTick );
				if ( wrong && in.subsystem < ReplaySubsystem::Count )
					crc[size_t( in.subsystem )] ^= 1u;
				candidate.recordTick( was.tick, crc[0], crc[1], crc[2], crc[3], crc[4] );
			}
			const auto found = DesyncBisector::bisectTraces( reference, candidate, config.bisectorMaxProbes );
			if ( !found )
				return Answer::failure( found.error() );
			const DesyncBisectReport& report = found.value();
			return Answer::success( { report.diverged, report.firstDivergentTick, report.offendingSubsystem,
									  report.divergentSubsystemMask, report.expectedSubsystemCrc, report.actualSubsystemCrc,
									  report.probeCount, report.probes } );
		} )
		.sweep( "divergentTick", 0, 21599 );
} };

} // namespace
