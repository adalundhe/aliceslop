#pragma once
#include "Game/Characters/Nell/StrandDigest.hpp"
#include <bit>
#include <span>
#include <stdexcept>

namespace orra {
// A picture can cover several simulation steps, or none. The previous array
// belongs to the previous picture. A camera cut never resets the live solve.
class StrandHistory {
public:
	void update( std::span<const StrandFrame> sample, bool cut ) {
		if ( sample.empty() )
			throw std::logic_error( "Missing live strand poses" );
		if ( now.size() != sample.size() ) {
			if ( !now.empty() && !cut )
				throw std::logic_error( "Unannounced change of strand topology" );
			now.resize( sample.size() );
			prior.resize( sample.size() );
			cut = true;
		}
		now.swap( prior );
		priorGen = nowGen;
		std::copy( sample.begin(), sample.end(), now.begin() );
		++nextGen;
		nowGen = nextGen;
		if ( cut ) {
			std::copy( now.begin(), now.end(), prior.begin() );
			priorGen = nowGen;
		}
	}
	std::span<const StrandFrame> current() const { return now; }
	std::span<const StrandFrame> previous() const { return prior; }
	uint64_t currentGeneration() const noexcept { return nowGen; }
	uint64_t previousGeneration() const noexcept { return priorGen; }

private:
	std::vector<StrandFrame> now, prior;
	uint64_t nowGen = 0, priorGen = 0, nextGen = 0;
};

inline uint64_t strandStamp( std::span<const StrandFrame> sample ) {
	if ( sample.empty() )
		throw std::logic_error( "Missing strand history" );
	simd_uint4 hash = { 0x811c9dc5u, 0x9e3779b9u, 0x85ebca6bu, 0xc2b2ae35u };
	for ( const auto& s : sample ) {
		strandDigestStep( hash, s.swing );
		strandDigestStep( hash, s.offset );
	}
	return ( uint64_t( hash.x ^ std::rotl( unsigned( hash.y ), 7 ) ) << 32 ) |
		   ( hash.z ^ std::rotl( unsigned( hash.w ), 13 ) );
}
} // namespace orra
