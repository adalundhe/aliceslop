#pragma once
#ifdef __OBJC__
#import <Metal/Metal.h>
#endif
#include "Engine/Telemetry/Profiler.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>

// What each pass of a frame costs the GPU while the game is being played.
//
// A frame takes a flight: a small set of counter slots of its own, which it keeps until the GPU has finished
// its commands and Metal has called back. Nothing here waits for the GPU, so a frame that finds every flight
// still out is simply not timed, and is counted as passed over. A render pass is timed as two stages, vertex
// and fragment, which is how a tile-based GPU runs it; a compute pass is one stage. Submitted passes can
// overlap on the GPU, so stage times do not sum to the frame's.
//
// A stage with no timestamp is one the frame never reached. It is never read as zero.
//
// No lock is taken anywhere. Flights are claimed by compare-and-swap, completion handlers on any thread publish
// into rings of atomics by a fetched cursor, and the report reads those rings as they stand. All storage is
// allocated once in setup: taking a flight, timing a pass, landing a frame and reporting allocate nothing of
// their own. What Metal allocates is Metal's: the descriptor a compute pass is made from, the block it copies
// for a completion handler, and the data it returns when counters are resolved.
namespace engine::telemetry::frontier {

enum class PassStageKind : uint8_t { Compute = 0, Vertex = 1, Fragment = 2 };

struct PassStage {
	const char* name = nullptr;
	PassStageKind kind = PassStageKind::Compute;
};

struct PassStageTime {
	const char* name = nullptr;
	PassStageKind kind = PassStageKind::Compute;
	uint32_t frames = 0;
	double medianMs = 0, p95Ms = 0, maxMs = 0;
};

template <unsigned N> struct LivePassReport {
	bool available = false;
	// Why no times are to be had, when there are none; empty otherwise. Always a string that outlives the
	// clock.
	const char* unavailable = "";
	std::array<PassStageTime, N> stages{};
	// Frames whose stages were read, frames that found no flight free, and frames whose commands failed or
	// whose counters Metal could not give.
	uint64_t timed = 0, passedOver = 0, refused = 0;
	// The whole command buffer of the frames that were timed, as Metal reports it.
	double submissionMedianMs = 0, submissionP95Ms = 0;
};

#ifdef __OBJC__
template <unsigned N> class LivePassClock {
	static_assert( N > 0 && N <= 32,
				   "Stages are kept as bits of half a word, under the taking they belong to" );
	static constexpr unsigned kStride = 2u * N;

	// The last `capacity` values written, by any number of writers at once. A writer takes the next place with
	// one fetch-and-add and stores into it; a reader loads whatever is there. A value is one word, so it is
	// never seen half written. A place that has been taken and not yet stored into still holds what it held:
	// the value from one lap earlier, or on the first lap the mark of an empty place, which a reader leaves
	// out.
	struct Ring {
		std::atomic<float>* values = nullptr;
		std::atomic<uint64_t> written{ 0 };

		void keep( uint32_t capacity, float value ) noexcept {
			const uint64_t at = written.fetch_add( 1u, std::memory_order_relaxed );
			values[at % capacity].store( value, std::memory_order_relaxed );
		}
		[[nodiscard]] uint32_t read( uint32_t capacity, float* into ) const noexcept {
			const uint64_t total = written.load( std::memory_order_acquire );
			const uint32_t held = uint32_t( std::min<uint64_t>( total, capacity ) );
			uint32_t found = 0;
			for ( uint32_t i = 0; i < held; ++i ) {
				const float value = values[i].load( std::memory_order_relaxed );
				if ( std::isfinite( value ) )
					into[found++] = value;
			}
			return found;
		}
	};

	// A flight is free, out with a frame that is still encoding, or committed to a command buffer. Its whole
	// state is one word, the taking in the high bits and the phase in the low two, and every change of it is a
	// single compare-and-swap or a store by the one party entitled to make it:
	//
	//   free -> out          begin(), by compare-and-swap, so one frame gets it
	//   out -> committed     commit(), by compare-and-swap against the ticket's own taking, so once per taking
	//   committed -> free    comeBack(), by whoever won that commit: the completion handler, or commit() itself
	//                        when there is no command buffer. The taking moves on.
	//
	// A ticket carries the taking it was given for. Once that taking is over the ticket matches nothing,
	// whoever has the flight by then, so a ticket kept too long or committed twice cannot disturb another
	// frame.
	struct Flight {
		static constexpr uint64_t kFree = 0, kOut = 1, kCommitted = 2;
		id<MTLCounterSampleBuffer> samples = nil;
		std::atomic<uint64_t> state{ uint64_t( 1 ) << 2 | kFree };
		// The stages this taking bound, in the low word, under the low word of the taking in the high one. A
		// binder adds a stage by compare-and-swap and only under its own taking, so a late binder cannot mark a
		// stage in a frame that never ran it.
		std::atomic<uint64_t> bound{ uint64_t( 1 ) << 32 };

		[[nodiscard]] static constexpr uint64_t word( uint64_t taking, uint64_t phase ) noexcept {
			return taking << 2 | phase;
		}
		[[nodiscard]] static constexpr uint64_t tag( uint64_t taking ) noexcept {
			return ( taking & 0xffffffffull ) << 32;
		}

		// Adds `stages` to what this taking has bound, unless the taking is over or one of them is bound
		// already.
		[[nodiscard]] bool bind( uint64_t taking, uint64_t stages ) noexcept {
			uint64_t seen = bound.load( std::memory_order_relaxed );
			do {
				if ( ( seen & ~0xffffffffull ) != tag( taking ) || ( seen & stages ) != 0 )
					return false;
			} while ( !bound.compare_exchange_weak( seen, seen | stages, std::memory_order_acq_rel,
													std::memory_order_relaxed ) );
			return true;
		}

		// Ends the taking. Called once a taking, by the party that committed it.
		void comeBack( uint64_t taking ) noexcept {
			bound.store( tag( taking + 1u ), std::memory_order_release );
			state.store( word( taking + 1u, kFree ), std::memory_order_release );
		}
	};

	// Shared with the completion handlers, which may outlive the clock.
	struct State {
		std::array<PassStage, N> stages{};
		std::unique_ptr<Flight[]> flights;
		uint32_t flightCount = 0;
		id<MTLDevice> device = nil;
		MTLTimestamp cpuOrigin = 0, gpuOrigin = 0;
		std::shared_ptr<Profiler> sink;

		uint32_t history = 0;
		// One block for every ring: N stage rings, then the submission ring.
		std::unique_ptr<std::atomic<float>[]> storage;
		std::array<Ring, N> stageMs{};
		Ring submissionMs{};
		std::atomic<uint64_t> timed{ 0 }, refused{ 0 }, passedOver{ 0 };

		void land( uint32_t index, uint64_t taking, id<MTLCommandBuffer> done ) noexcept {
			Flight& flight = flights[index];
			const uint64_t active = flight.bound.load( std::memory_order_acquire ) & 0xffffffffull;
			bool read = active != 0 && done.status == MTLCommandBufferStatusCompleted;
			uint64_t good = 0;
			if ( read ) {
				MTLTimestamp cpuNow = 0, gpuNow = 0;
				[device sampleTimestamps:&cpuNow gpuTimestamp:&gpuNow];
				NSData* values = [flight.samples resolveCounterRange:NSMakeRange( 0, kStride )];
				if ( values != nil && values.length == kStride * sizeof( MTLCounterResultTimestamp ) &&
					 cpuNow > cpuOrigin && gpuNow > gpuOrigin ) {
					// The device gives its CPU reading in nanoseconds; the GPU's unit is found against it.
					const double step = double( cpuNow - cpuOrigin ) / double( gpuNow - gpuOrigin );
					const auto* counter = static_cast<const MTLCounterResultTimestamp*>( values.bytes );
					for ( unsigned stage = 0; stage < N; ++stage ) {
						if ( ( active >> stage & 1u ) == 0 )
							continue;
						const uint64_t a = counter[2u * stage].timestamp,
									   b = counter[2u * stage + 1u].timestamp;
						if ( a == 0 || b == 0 || a == MTLCounterErrorValue || b == MTLCounterErrorValue ||
							 b < a || a < gpuOrigin || b > gpuNow )
							continue;
						good |= uint64_t( 1 ) << stage;
						stageMs[stage].keep( history, float( double( b - a ) * step * 1.e-6 ) );
						if ( sink )
							sink->recordGpuPass( stages[stage].name, uint64_t( double( a - gpuOrigin ) * step ),
												 uint64_t( double( b - gpuOrigin ) * step ),
												 uint32_t( stages[stage].kind ) );
					}
				}
				read = good != 0;
			}
			if ( read ) {
				const double span = ( done.GPUEndTime - done.GPUStartTime ) * 1.e3;
				if ( std::isfinite( span ) && span > 0 )
					submissionMs.keep( history, float( span ) );
				timed.fetch_add( 1u, std::memory_order_relaxed );
			} else {
				refused.fetch_add( 1u, std::memory_order_relaxed );
			}
			flight.comeBack( taking );
		}
	};

	std::shared_ptr<State> state_;
	// Where the report sorts a ring's values. The report is asked for from one thread.
	std::unique_ptr<float[]> scratch_;
	const char* unavailable_ = "The pass clock was not set up.";

	[[nodiscard]] static double quantile( const float* sorted, uint32_t count, double q ) noexcept {
		if ( count == 0 )
			return 0;
		const double rank = std::ceil( q * double( count ) );
		return double( sorted[std::min<uint32_t>( count - 1u, rank < 1 ? 0u : uint32_t( rank ) - 1u )] );
	}

	// A ticket is the flight's place plus one in the low sixteen bits and its taking above them. Zero is no
	// flight.
	static constexpr uint64_t kPlaceBits = 16, kPlaceMask = ( uint64_t( 1 ) << kPlaceBits ) - 1u;

	struct Held {
		Flight* flight = nullptr;
		uint64_t taking = 0;
	};

	// The flight a ticket names and the taking it was given for. Whether that taking is still out is for the
	// compare-and-swap that acts on it to say.
	[[nodiscard]] Held named( uint64_t ticket ) const noexcept {
		const uint64_t place = ticket & kPlaceMask;
		if ( !state_ || place == 0 || place > state_->flightCount )
			return {};
		return { &state_->flights[place - 1u], ticket >> kPlaceBits };
	}

public:
	LivePassClock() = default;
	LivePassClock( const LivePassClock& ) = delete;
	LivePassClock& operator=( const LivePassClock& ) = delete;

	// Stages are named in the order their slots are kept, by strings that outlive the clock. A vertex stage is
	// followed at once by its fragment stage. `flights` is how many frames may be with the GPU at once and
	// `history` how many frames of each stage are remembered for the report. Returns whether stages can be
	// timed here; when not, every call below still works and times nothing, and the report says why. This is
	// the only call that allocates.
	bool setup( id<MTLDevice> device, const std::array<PassStage, N>& stages, uint32_t flights,
				uint32_t history, std::shared_ptr<Profiler> sink = nullptr ) {
		state_.reset();
		scratch_.reset();
		auto refuse = [this]( const char* why ) {
			unavailable_ = why;
			return false;
		};
		if ( device == nil )
			return refuse( "No Metal device." );
		if ( flights > kPlaceMask )
			return refuse( "More flights than a ticket can name." );
		if ( flights == 0 || history == 0 )
			return refuse( "The pass clock needs at least one flight and one frame of history." );
		for ( unsigned i = 0; i < N; ++i ) {
			const PassStage& stage = stages[i];
			if ( stage.name == nullptr || *stage.name == '\0' )
				return refuse( "A stage has no name." );
			for ( unsigned j = 0; j < i; ++j )
				if ( std::strcmp( stage.name, stages[j].name ) == 0 )
					return refuse( "Two stages share a name." );
			if ( stage.kind == PassStageKind::Vertex &&
				 ( i + 1u >= N || stages[i + 1u].kind != PassStageKind::Fragment ) )
				return refuse( "A vertex stage is not followed by its fragment stage." );
			if ( stage.kind == PassStageKind::Fragment &&
				 ( i == 0 || stages[i - 1u].kind != PassStageKind::Vertex ) )
				return refuse( "A fragment stage does not follow its vertex stage." );
		}
		if ( ![device supportsCounterSampling:MTLCounterSamplingPointAtStageBoundary] )
			return refuse( "This GPU does not sample counters at stage boundaries." );
		id<MTLCounterSet> timestamps = nil;
		for ( id<MTLCounterSet> candidate in device.counterSets )
			if ( [candidate.name isEqualToString:MTLCommonCounterSetTimestamp] )
				timestamps = candidate;
		if ( timestamps == nil )
			return refuse( "This GPU has no timestamp counter set." );

		auto state = std::make_shared<State>();
		state->stages = stages;
		state->device = device;
		state->history = history;
		state->sink = std::move( sink );
		state->flightCount = flights;
		state->flights = std::make_unique<Flight[]>( flights );
		for ( uint32_t i = 0; i < flights; ++i ) {
			MTLCounterSampleBufferDescriptor* descriptor = [MTLCounterSampleBufferDescriptor new];
			descriptor.counterSet = timestamps;
			descriptor.sampleCount = kStride;
			descriptor.storageMode = MTLStorageModeShared;
			descriptor.label = @"Live frame stages";
			NSError* error = nil;
			state->flights[i].samples = [device newCounterSampleBufferWithDescriptor:descriptor error:&error];
			if ( state->flights[i].samples == nil )
				return refuse( "Metal could not allocate the timestamp counters." );
		}
		const size_t places = size_t( N + 1u ) * history;
		state->storage = std::make_unique<std::atomic<float>[]>( places );
		// An empty place is not a number, so that it can never be taken for a time of zero.
		for ( size_t i = 0; i < places; ++i )
			state->storage[i].store( std::numeric_limits<float>::quiet_NaN(), std::memory_order_relaxed );
		for ( unsigned stage = 0; stage < N; ++stage )
			state->stageMs[stage].values = state->storage.get() + size_t( stage ) * history;
		state->submissionMs.values = state->storage.get() + size_t( N ) * history;
		scratch_ = std::make_unique<float[]>( history );
		[device sampleTimestamps:&state->cpuOrigin gpuTimestamp:&state->gpuOrigin];
		state_ = std::move( state );
		unavailable_ = "";
		return true;
	}

	[[nodiscard]] bool available() const noexcept { return state_ != nullptr; }

	// Takes a flight for the frame about to be encoded and answers with its ticket. Zero means the frame goes
	// untimed: give it to the calls below all the same. A ticket is good for one frame: once its flight has
	// been committed it names nothing, and every call given it does nothing.
	[[nodiscard]] uint64_t begin() noexcept {
		if ( !state_ )
			return 0;
		for ( uint32_t i = 0; i < state_->flightCount; ++i ) {
			Flight& f = state_->flights[i];
			uint64_t seen = f.state.load( std::memory_order_relaxed );
			if ( ( seen & 3u ) != Flight::kFree )
				continue;
			const uint64_t taking = seen >> 2;
			if ( f.state.compare_exchange_strong( seen, Flight::word( taking, Flight::kOut ),
												  std::memory_order_acq_rel, std::memory_order_relaxed ) )
				return taking << kPlaceBits | uint64_t( i + 1u );
		}
		state_->passedOver.fetch_add( 1u, std::memory_order_relaxed );
		return 0;
	}

	// A descriptor for a compute pass, timed as `stage` when the frame has a flight.
	[[nodiscard]] MTLComputePassDescriptor* compute( uint64_t ticket, unsigned stage ) {
		MTLComputePassDescriptor* pass = [MTLComputePassDescriptor computePassDescriptor];
		const Held held = named( ticket );
		if ( held.flight == nullptr || stage >= N || state_->stages[stage].kind != PassStageKind::Compute ||
			 !held.flight->bind( held.taking, uint64_t( 1 ) << stage ) )
			return pass;
		MTLComputePassSampleBufferAttachmentDescriptor* a = pass.sampleBufferAttachments[0];
		a.sampleBuffer = held.flight->samples;
		a.startOfEncoderSampleIndex = 2u * stage;
		a.endOfEncoderSampleIndex = 2u * stage + 1u;
		return pass;
	}

	// Has a render pass timed as the vertex stage `stage` and the fragment stage after it. A pass that already
	// carries counters is left as it is.
	void render( uint64_t ticket, unsigned stage, MTLRenderPassDescriptor* pass ) {
		if ( pass == nil || stage + 1u >= N || pass.sampleBufferAttachments[0].sampleBuffer != nil )
			return;
		const Held held = named( ticket );
		if ( held.flight == nullptr || state_->stages[stage].kind != PassStageKind::Vertex ||
			 !held.flight->bind( held.taking, uint64_t( 3 ) << stage ) )
			return;
		MTLRenderPassSampleBufferAttachmentDescriptor* a = pass.sampleBufferAttachments[0];
		a.sampleBuffer = held.flight->samples;
		a.startOfVertexSampleIndex = 2u * stage;
		a.endOfVertexSampleIndex = 2u * stage + 1u;
		a.startOfFragmentSampleIndex = 2u * stage + 2u;
		a.endOfFragmentSampleIndex = 2u * stage + 3u;
	}

	// Hands the frame's flight to its command buffer, before the buffer is committed. The flight comes back
	// when the GPU has finished, whatever became of the commands; without a command buffer it comes back at
	// once. Only the first commit of a ticket does anything, so a flight is never handed over or given back
	// twice.
	void commit( uint64_t ticket, id<MTLCommandBuffer> commands ) {
		const Held held = named( ticket );
		if ( held.flight == nullptr )
			return;
		uint64_t out = Flight::word( held.taking, Flight::kOut );
		if ( !held.flight->state.compare_exchange_strong( out, Flight::word( held.taking, Flight::kCommitted ),
														  std::memory_order_acq_rel,
														  std::memory_order_relaxed ) )
			return;
		if ( commands == nil ) {
			held.flight->comeBack( held.taking );
			return;
		}
		std::shared_ptr<State> state = state_;
		const uint32_t at = uint32_t( ticket & kPlaceMask ) - 1u;
		const uint64_t taking = held.taking;
		[commands addCompletedHandler:^( id<MTLCommandBuffer> done ) {
		  state->land( at, taking, done );
		}];
	}

	// What the remembered frames cost. Ask from one thread at a time.
	[[nodiscard]] LivePassReport<N> report() const noexcept {
		LivePassReport<N> out;
		out.available = state_ != nullptr;
		out.unavailable = unavailable_;
		if ( !state_ )
			return out;
		const State& state = *state_;
		out.timed = state.timed.load( std::memory_order_relaxed );
		out.refused = state.refused.load( std::memory_order_relaxed );
		out.passedOver = state.passedOver.load( std::memory_order_relaxed );
		float* values = scratch_.get();
		for ( unsigned stage = 0; stage < N; ++stage ) {
			const uint32_t held = state.stageMs[stage].read( state.history, values );
			std::sort( values, values + held );
			out.stages[stage] = { state.stages[stage].name,
								  state.stages[stage].kind,
								  held,
								  quantile( values, held, 0.5 ),
								  quantile( values, held, 0.95 ),
								  held ? double( values[held - 1u] ) : 0.0 };
		}
		const uint32_t held = state.submissionMs.read( state.history, values );
		std::sort( values, values + held );
		out.submissionMedianMs = quantile( values, held, 0.5 );
		out.submissionP95Ms = quantile( values, held, 0.95 );
		return out;
	}
};
#endif // __OBJC__

} // namespace engine::telemetry::frontier
