#pragma once
#include "Game/Enemies/Applause.hpp"
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace orra {
// The camera pass records one transform per submitted instance. Simulation
// steps, shadow draws and presentation callbacks never advance these frames.
class ActorHistory {
public:
	// Each owner scans a 3 x 3 neighbourhood. Cast has up to two actors
	// per crossing and Procession has one on the current level.
	static constexpr std::size_t capacity = 9 * 2 + 9 + 2; // one departure per owner

	struct Previous {
		M4 model; // Already relative to the previous rendered origin when valid.
		bool valid;
		float phase, departure;
		applause::Aim aim{};
		BodyLoad load{};
	};

	// Restarting an abandoned encoding leaves the last submitted frame intact.
	void begin( bool cut ) {
		frames[1 - latest].size = 0;
		frames[1 - latest].aims.size = 0;
		frames[1 - latest].loads.size = 0;
		frames[1 - latest].retired = {};
		reset = cut;
		open = true;
	}

	// The caller owns stable, nonzero keys across both lists. A replacement
	// sharing a draw range needs a new key or a cut if there is no frame gap.
	Previous record( uint32_t instance, uint32_t start, uint32_t count, const M4& model, float phase = 0,
					 float departure = 0, const applause::Aim* aim = nullptr, BodyLoad load = {} ) {
		requireOpen();
		Frame& next = frames[1 - latest];
		if ( !instance || !count || count % 3 || !finiteMatrix( model ) || !( phase >= 0 && phase <= 2 ) ||
			 !( departure >= 0 && departure < 1 ) || next.find( instance ) ) {
			open = false;
			throw std::invalid_argument( "Invalid or duplicate actor draw" );
		}
		if ( next.size == capacity ) {
			open = false;
			throw std::length_error( "Visible actor bound exceeded" );
		}
		if ( !std::isfinite( simd_dot( load.pressure, load.pressure ) + simd_dot( load.strain, load.strain ) +
							 simd_dot( load.impairment, load.impairment ) +
							 simd_dot( load.loss, load.loss ) ) ) {
			open = false;
			throw std::invalid_argument( "Nonfinite actor load" );
		}
		const bool hasLoad = simd_any( load.pressure != V4{} ) || simd_any( load.strain != V4{} ) ||
							 simd_any( load.impairment != V4{} ) || simd_any( load.loss != V4{} );
		if ( ( aim && !next.aims.push( instance, *aim ) ) ||
			 ( hasLoad && !next.loads.push( instance, load ) ) ) {
			open = false;
			throw std::length_error( "Actor state history bound exceeded" );
		}
		if ( departure ) {
			auto& slot = next.retired[next.retired[0].instance ? 1 : 0];
			if ( slot.instance ) {
				open = false;
				throw std::length_error( "More than one departing actor per cast" );
			}
			slot = { instance, departure };
		}
		// Rigid roots contain only yaw and translation. Store the existing
		// sine and cosine exactly, without a lossy angle round trip.
		const auto& c = model.columns;
		if ( c[0].z || c[1].z || c[1].x != -c[0].y || c[1].y != c[0].x || c[0].w || c[1].w ||
			 simd_any( c[2] != V4{ 0, 0, 1, 0 } ) || c[3].w != 1 ) {
			open = false;
			throw std::invalid_argument( "Actor root must be an translation and yaw" );
		}
		next.entries[next.size++] = { instance, start, count, phase, c[0].x, c[0].y, c[3].x, c[3].y, c[3].z };
		const Entry* prior = reset ? nullptr : frames[latest].find( instance );
		if ( prior && prior->start == start && prior->count == count )
			return { prior->model(),
					 true,
					 prior->phase,
					 frames[latest].age( instance ),
					 frames[latest].aims.get( instance ),
					 frames[latest].loads.get( instance ) };
		return { model, false, phase, departure, aim ? *aim : applause::Aim{}, load };
	}

	// Commit even an empty camera pass after submitting its command buffer.
	void commit() {
		requireOpen();
		latest = 1 - latest;
		open = false;
	}

private:
	struct Entry {
		uint32_t instance, start, count;
		float phase;
		float xx, xy, x, y, z;
		M4 model() const {
			return simd_matrix( V4{ xx, xy, 0, 0 }, V4{ -xy, xx, 0, 0 }, V4{ 0, 0, 1, 0 }, V4{ x, y, z, 1 } );
		}
	};
	template <class T, size_t N> struct Snapshots {
		std::array<T, N> records{};
		std::array<uint32_t, N> owners{};
		size_t size = 0;
		bool push( uint32_t id, const T& data ) {
			if ( size == N )
				return false;
			owners[size] = id;
			records[size++] = data;
			return true;
		}
		T get( uint32_t id ) const {
			for ( size_t i = 0; i < size; ++i )
				if ( owners[i] == id )
					return records[i];
			return {};
		}
	};
	struct Frame {
		// Closed injuries and lost support remain visible after disengaging.
		// Nine crossings plus the one retiring procession member. Only the
		// active or retiring hand needs the much larger digital palette.
		Snapshots<BodyLoad, 10> loads;
		Snapshots<applause::Aim, 2> aims;
		std::array<Entry, capacity> entries;
		// Only Cast and Procession can hold a departing actor, one each.
		struct Departure {
			uint32_t instance;
			float age;
		};
		std::array<Departure, 2> retired{};
		float age( uint32_t key ) const {
			for ( const auto& row : retired )
				if ( row.instance == key )
					return row.age;
			return 0.f;
		}
		std::size_t size;
		const Entry* find( uint32_t instance ) const {
			for ( std::size_t i = 0; i < size; ++i )
				if ( entries[i].instance == instance )
					return &entries[i];
			return nullptr;
		}
	};

	static bool finiteMatrix( const M4& model ) {
		for ( const auto& column : model.columns )
			for ( int i = 0; i < 4; ++i )
				if ( !std::isfinite( column[i] ) )
					return false;
		return true;
	}
	void requireOpen() const {
		if ( !open )
			throw std::logic_error( "Actor history requires an open camera pass" );
	}

	std::array<Frame, 2> frames{};
	std::size_t latest = 0;
	bool reset = false, open = false;
};
} // namespace orra
