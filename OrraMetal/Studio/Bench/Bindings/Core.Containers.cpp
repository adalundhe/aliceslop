// Core: the tables the engine keeps its things in, without a node of their own for each.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Core/FlatMap.hpp"

#include <algorithm>
#include <random>

namespace core = engine::core;

namespace {

// How a key is asked for: the one answers with nothing when it is not there, the other throws.
enum class Lookup { FindPtr, At };

// --- The hash map -----------------------------------------------------------------------------------------

// The engine test's keys, i * 2654435761 + 7, each with the value i * 11 + 3. After they are in, every second
// one is erased again from the second on, and all of them are asked for. One, by its number, is asked for alone.
struct Entries {
	uint32_t inserted = 1000, reserveEntries = 0, eraseEvery = 2;
	uint64_t keyStride = 2654435761ull;
	uint32_t probe = 0;
	Lookup lookup = Lookup::FindPtr;
};

struct Hashed {
	uint64_t bucketCount = 0, capacity = 0, size = 0;
	uint32_t insertsRefused = 0;
	uint64_t sizeAfterErase = 0, bucketCountAfterErase = 0;
	uint32_t keptFound = 0, erasedFound = 0, iterated = 0;
	bool probeFound = false;
	uint64_t probeValue = 0;
};

// --- The sorted map ---------------------------------------------------------------------------------------

enum class InsertOrder { Descending, Ascending, Shuffled };

// The engine test's keys, 10, 12, 14 and so on, each with three times itself, put in from the largest down.
struct Ordered {
	uint32_t entries = 17;
	InsertOrder order = InsertOrder::Descending;
	uint32_t shuffleSeed = 1;
	uint32_t probeKey = 21;
	Lookup lookup = Lookup::FindPtr;
};

struct Looked {
	uint64_t lowerBoundIndex = 0;
	bool contains = false;
	uint32_t lowerBoundKey = 0, value = 0;
	uint64_t size = 0, capacity = 0;
	std::vector<uint32_t> insertedKeys, storedKeys;
};

const orra::bench::Bound containers{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Core/FlatHashMap.hpp", "Open-addressing hash map growth and backward-shift erasure" )
		.input<Entries>()
		.limit( "inserted", 0, 8192 )
		.limit( "reserveEntries", 0, 16384 )
		.limit( "eraseEvery", 0, 64 )
		.limit( "keyStride", 0., 1e12 )
		.limit( "probe", 0, 8191 )
		.answer( []( const Entries& in ) {
			const auto keyOf = [&]( uint64_t i ) { return i * in.keyStride + 7ull; };
			const auto erasedAt = [&]( uint64_t i ) { return in.eraseEvery && i >= 1 && ( i - 1 ) % in.eraseEvery == 0; };
			core::FlatHashMap<uint64_t, uint64_t> map;
			if ( in.reserveEntries )
				map.reserve( in.reserveEntries );
			Hashed out;
			for ( uint64_t i = 0; i < in.inserted; ++i )
				out.insertsRefused += !map.emplace( keyOf( i ), i * 11u + 3u ).second;
			out.bucketCount = map.bucket_count();
			out.capacity = map.capacity();
			out.size = map.size();
			for ( uint64_t i = 0; i < in.inserted; ++i ) {
				if ( erasedAt( i ) )
					map.erase( keyOf( i ) );
			}
			out.sizeAfterErase = map.size();
			out.bucketCountAfterErase = map.bucket_count();
			for ( uint64_t i = 0; i < in.inserted; ++i ) {
				const uint64_t* value = map.findPtr( keyOf( i ) );
				if ( erasedAt( i ) )
					out.erasedFound += value != nullptr;
				else
					out.keptFound += value && *value == i * 11u + 3u;
			}
			for ( auto entry = map.begin(); entry != map.end(); ++entry )
				++out.iterated;
			if ( in.lookup == Lookup::At ) {
				out.probeValue = map.at( keyOf( in.probe ) );
				out.probeFound = true;
			} else if ( const uint64_t* value = map.findPtr( keyOf( in.probe ) ) ) {
				out.probeValue = *value;
				out.probeFound = true;
			}
			return out;
		} )
		.sweep( "inserted", 0, 4096 );

	bind.at( "OrraMetal/Engine/Core/FlatMap.hpp", "Sorted flat map storage order and lower-bound lookup" )
		.input<Ordered>()
		.limit( "entries", 0, 1024 )
		.limit( "probeKey", 0, 4096 )
		.answer( []( const Ordered& in ) {
			Looked out;
			for ( uint32_t k = 0; k < in.entries; ++k )
				out.insertedKeys.push_back( ( in.order == InsertOrder::Ascending ? k : in.entries - 1u - k ) * 2u + 10u );
			if ( in.order == InsertOrder::Shuffled )
				std::shuffle( out.insertedKeys.begin(), out.insertedKeys.end(), std::mt19937( in.shuffleSeed ) );

			core::FlatMap<uint32_t, uint32_t> map;
			for ( const uint32_t key : out.insertedKeys )
				map.emplace( key, key * 3u );
			out.size = map.size();
			out.capacity = map.capacity();
			out.storedKeys.assign( map.keys().begin(), map.keys().end() );

			const auto bound = map.lower_bound( in.probeKey );
			out.lowerBoundIndex = uint64_t( bound - map.begin() );
			if ( bound != map.end() )
				out.lowerBoundKey = ( *bound ).first;
			out.contains = map.contains( in.probeKey );
			if ( in.lookup == Lookup::At )
				out.value = map.at( in.probeKey );
			else if ( const uint32_t* value = map.findPtr( in.probeKey ) )
				out.value = *value;
			return out;
		} )
		.sweep( "probeKey", 0, 49 );
} };

} // namespace
