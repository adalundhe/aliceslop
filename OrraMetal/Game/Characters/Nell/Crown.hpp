#pragma once
#include "Engine/Core/FlatHashMap.hpp"
#include "Game/Characters/Garments/FibreMotion.h"
#include "Game/Characters/Nell/NellGroom.hpp"
#include <algorithm>
#include <cmath>
#include <span>
#include <stdexcept>
#include <vector>

namespace orra {
// A sparse set of ordered ranges avoids a new per-knot allocation. These
// are whole, already fitted filaments, including the hidden inner followers.
template <class Profile> struct GuideRange {
	uint32_t first, end, bank;
	float materialCm{};
	template <class Knot> static unsigned identify( const Knot* k, unsigned count ) {
		if ( !k || count < 2 )
			throw std::runtime_error( "Nell invalid temple path" );
		if ( const unsigned bank = Profile::loose( k, count ) )
			return bank;
		// Include the entire fitted path. Its downward continuation still
		// receives the ordinary rear-lock motion. Select by geometry, not by
		// tier, camera or action. No centreline or pigment is resampled here.
		for ( unsigned i = 0; i < count; ++i )
			if ( supported( k[i].p.xyz ) )
				return 8;
		return 0;
	}
	static bool supported( V3 p ) {
		const auto shape = Profile::surface();
		const auto b = shape.bounds;
		return std::abs( p.y ) > shape.seam && p.x > b.x && p.x < b.y && p.z > b.z && p.z < b.w;
	}
	template <class Knots> bool variant( const Knots& knots ) const {
		return bank >= 1 && bank <= 6 && Profile::overBrow( knots[first].p.xyz );
	}
	template <class Knots> float arcFactor( const Knots& knots ) const {
		if ( bank < 1 || bank > 9 || first >= end || end > knots.size() || end - first < 2 )
			throw std::runtime_error( "Nell invalid temple range" );
		if ( bank != 7 )
			return 1.f;
		float length = 0;
		for ( unsigned j = first + 1; j < end; ++j )
			length += simd_distance( knots[j].p.xyz, knots[j - 1].p.xyz );
		if ( !( length > .1f ) || !std::isfinite( length ) )
			throw std::runtime_error( "Nell collapsed comb arch" );
		return ArchExtent / length;
	}

	template <class Knots, class Write> void visit( const Knots& knots, const Write& write ) const {
		const float scale = arcFactor( knots );
		if ( materialCm != 0.f &&
			 ( bank > 6 || !( materialCm > 0.f && materialCm < 31.99f ) ||
			   knots[first].t.w != 0.f || knots[end - 1].t.w != 1.f ) )
			throw std::runtime_error( "Broken material arc on a free lock" );
		const bool brow = variant( knots );
		float arc = 0;
		const auto root = knots[first].p.xyz;
		const auto lane = templeGuide( bank, root, brow, Profile::surface() );
		if ( bank != 8 && ( lane >= 18 || !( Profile::required & ( 1u << lane ) ) ) )
			throw std::runtime_error( "Absent guide in groom profile" );
		for ( unsigned j = first; j < end; ++j ) {
			const auto p = knots[j].p;
			const float distance = j == first ? 0.f : simd_distance( p.xyz, knots[j - 1].p.xyz );
			if ( !std::isfinite( simd_length( p ) ) || p.w < 0.f ||
				 ( bank == 9 && lane != templeGuide( bank, p.xyz, false, Profile::surface() ) ) ||
				 ( bank >= 1 && bank <= 6 && p.y * root.y <= 0.f ) ||
				 ( j > first && bank != 8 && distance < .00001f ) )
				throw std::runtime_error( "Nell corrupt temple path" );
			if ( bank == 8 ) {
				// The exact follicle stays fixed. Full compliance at 4 cm,
				// including on short, steep hairs near the auricle.
				if ( j > first )
					arc = std::min( 4.f, arc + distance );
				const auto step = unsigned( arc * 64.f + .5f );
				write( j, ( 1u + std::max( unsigned( j > first ), step ) ) << 18 );
				continue;
			}
			// Keep one root. Scale the two-ended arch to the exact surveyed
			// span so its other attachment is the final knot on every path.
			if ( materialCm != 0.f ) {
				// Curve fitting adds distance. Do not retime the existing
				// pressure chart or let companion shafts drift along it.
				const float u = knots[j].t.w;
				if ( !( u >= 0.f && u <= 1.f ) || ( j != first && u <= knots[j - 1].t.w ) )
					throw std::runtime_error( "Nonmonotone free lock" );
				arc = u * materialCm;
			} else if ( j > first )
				arc += scale * distance;
			if ( !( arc < 31.99f ) )
				throw std::runtime_error( "Nell temple shaft outside fitted length" );
			unsigned step = std::max( unsigned( j > first ), unsigned( arc * 64.f + .5f ) );
			if ( bank == 7 )
				step = j + 1 == end ? ArchCode : std::min( step, ArchCode - 1u );
			if ( bank == 9 && step + CurlCode > 2047u )
				throw std::runtime_error( "Nell curl outside fitted length" );
			const unsigned word = bank == 9 ? ( step + CurlCode ) << 18 : ( bank << 29 ) | ( step << 18 );
			const unsigned packed = word | unsigned( ( j == first || ( bank == 7 && j + 1 == end ) ) != brow );
			if ( fibreVariant( packed ) != brow || templeBank( packed ) != bank )
				throw std::runtime_error( "Nell invalid temple chart" );
			write( j, packed );
		}
	}
};

// Keep the optical area in fixed head space for the bound crown, and
// transport temple area with exactly the same arc field as the ribbons.
// Occupied quarter-centimetre bins store the area-weighted centroid and
// arc per material bank. The half-centimetre volume stays independent of
// the lens, draw thinning and jitter at every distance.
template <class Profile> class GuideLight {
	using Range = GuideRange<Profile>;
	static constexpr int side = CrownSide;
	static constexpr float pitch = float( CrownCm ) / side;
	static constexpr V3 low{ -.5f * CrownCm, -.5f * CrownCm, CrownBaseCm };
	struct Sample {
		V3 p{};
		float arc = 0, area = 0, radiusCm = 0;
		unsigned bank = 0;
		bool brow = false;
		unsigned station = 0;
		float transfer = 0;
	};
	std::vector<Sample> movable, supported, carried;
	unsigned requiredFrames = 0;
	// Paired grids share one evaluation of each moving optical sample.
	// The crown resolves the part and hairline. The wider grid carries
	// the long locks as they fan away from the back during a turn.
	static constexpr float widePitch = float( LengthsCm ) / side;
	static constexpr float ratio = pitch / widePitch;
	static constexpr V3 wideLow{ -.5f * LengthsCm, -.5f * LengthsCm, LengthsBaseCm };
	struct Field {
		std::vector<float> crown, lengths;
		void copyFrom( const Field& other ) {
			std::copy( other.crown.begin(), other.crown.end(), crown.begin() );
			std::copy( other.lengths.begin(), other.lengths.end(), lengths.begin() );
		}
	};
	Field base, field;
	std::vector<_Float16> half, outer;
	static void deposit( Field& out, V3 world, float area ) {
		depositGrid( out.crown, ( world - low ) / pitch - .5f, area );
		if ( !out.lengths.empty() )
			depositGrid( out.lengths, ( world - wideLow ) / widePitch - .5f, area * ( ratio * ratio * ratio ) );
	}
	static void depositGrid( std::vector<float>& out, V3 p, float area ) {
		if ( simd_reduce_min( p ) <= -1 || simd_reduce_max( p ) >= side )
			return;
		const V3 cell{ std::floor( p.x ), std::floor( p.y ), std::floor( p.z ) }, f = p - cell;
		for ( int k = 0; k < 8; ++k ) {
			int x = int( cell.x ) + ( k & 1 ), y = int( cell.y ) + ( ( k >> 1 ) & 1 ),
				z = int( cell.z ) + ( k >> 2 );
			if ( x < 0 || y < 0 || z < 0 || x >= side || y >= side || z >= side )
				continue;
			out[x + side * ( y + side * z )] += area * ( ( k & 1 ) ? f.x : 1.f - f.x ) *
												( ( k & 2 ) ? f.y : 1.f - f.y ) *
												( ( k & 4 ) ? f.z : 1.f - f.z );
		}
	}

public:
	template <class Knots>
	void prepare( const Knots& knots, std::span<const Range> ranges, std::vector<float> fixed,
				  std::span<const uint32_t> links = {}, std::vector<float> lengths = {} ) {
		if ( fixed.size() != side * side * side || ranges.empty() )
			throw std::runtime_error( "Nell missing mobile crown bindings" );
		if ( !lengths.empty() && lengths.size() != fixed.size() )
			throw std::invalid_argument( "Incomplete outer hair field" );
		base.crown = std::move( fixed );
		base.lengths = std::move( lengths );
		field.crown.resize( base.crown.size() );
		field.lengths.resize( base.lengths.size() );
		half.resize( base.crown.size() );
		outer.clear();
		movable.clear();
		supported.clear();
		carried.clear();
		requiredFrames = 0;
		if ( !links.empty() && links.size() != knots.size() )
			throw std::runtime_error( "Incomplete optical guide links" );
		::engine::core::FlatHashMap<uint64_t, unsigned> bins;
		bool lanes[18]{};
		auto span = [&]( unsigned j, unsigned bank, unsigned word, float previous ) {
			const float arc = bank ? templeArcCm( word ) : 0.f;
			const auto a = knots[j - 1].p, b = knots[j].p;
			const bool backed = bank == 8;
			const unsigned left = links.empty() ? 0 : links[j - 1], right = links.empty() ? 0 : links[j];
			const unsigned splice = guideExtent( left ) ? left : right;
			unsigned start = guideStation( left ), stop = guideStation( right );
			if ( guideExtent( splice ) ) {
				// Reconstruct only the neighbouring optical sample's virtual
				// endpoint. The actual material pin remains unlinked.
				if ( !start )
					start = stop - 1;
				if ( !stop )
					stop = start + 1;
				if ( start < 4 || stop != start + 1 || bank < 1 || bank > 6 ||
					 ( left && right && guideExtent( left ) && guideExtent( right ) &&
					   ( left >> 19 ) != ( right >> 19 ) ) )
					throw std::runtime_error( "Invalid optical follower span" );
			}
			const float length = simd_distance( a.xyz, b.xyz );
			const int count = std::max( 1, int( std::ceil( 2.f * length / pitch ) ) );
			const float scale = 2.f * length / ( count * pitch * pitch * pitch );
			for ( int i = 0; i < count; ++i ) {
				const float f = ( i + .5f ) / count;
				const float area = scale * ( a.w + f * ( b.w - a.w ) );
				if ( area <= 0.f )
					continue;
				const auto p = a.xyz + f * ( b.xyz - a.xyz );
				const float u = previous + f * ( arc - previous );
				// A follower interpolates from a physical pin to its neighbor.
				// Quantize the optical centroid to the same quarter-step grid
				// as the curved ribbons. Never merge separate guide owners.
				unsigned link = f < .5f ? start : stop;
				if ( start && stop )
					link = unsigned( start + f * ( float( stop ) - start ) + .5f );
				const bool independent = bank != 0 && bank != 8;
				if ( !link && ( !bank || arc == 0.f || ( backed && !Range::supported( p ) ) ) ) {
					deposit( base, p, area );
					continue;
				}
				const unsigned lane = independent
										  ? templeGuide( bank, p, fibreVariant( word ), Profile::surface() )
										  : ( backed ? 18u : 19u );
				if ( lane < 18 )
					lanes[lane] = true;
				// A pressure neighborhood is sampled twice as finely as the
				// voxel grid. Outside it, the trilinear cell sets the footprint.
				const bool detailed = independent || ( backed && Range::supported( p ) );
				auto bin = ( p - low ) * ( detailed ? 4.f : 2.f ) + 512.f;
				if ( link >= ( 1u << 19 ) || simd_reduce_min( bin ) < 0 || simd_reduce_max( bin ) >= 1024 )
					throw std::runtime_error( "Optical guide outside index range" );
				const uint64_t key = ( uint64_t( link ) << 43 ) | ( uint64_t( detailed ) << 42 ) |
									 ( uint64_t( lane ) << 37 ) | ( uint64_t( u * 4.f ) << 30 ) |
									 ( uint64_t( bin.x ) << 20 ) | ( uint64_t( bin.y ) << 10 ) |
									 uint64_t( bin.z );
				auto& list = independent ? movable : link ? carried : supported;
				auto [entry, fresh] = bins.try_emplace( key, unsigned( list.size() ) );
				if ( fresh )
					list.emplace_back();
				auto& m = list[entry->second];
				m.p += area * p;
				m.arc += area * u;
				m.radiusCm += area * ( a.w + f * ( b.w - a.w ) );
				m.area += area;
				m.bank = bank;
				m.brow = fibreVariant( word );
				m.station = link;
				if ( independent ) {
					const float t = .25f * ( float( start & 3u ) + f );
					const float weight = guideExtent( splice ) ? guideEase( guideToPin( splice ) ? 1.f - t : t ) : 1.f;
					m.transfer += area * weight;
				}
				if ( link )
					requiredFrames = std::max( requiredFrames, ( link >> 2 ) + unsigned( bool( link & 3u ) ) );
			}
		};
		for ( const auto& range : ranges ) {
			float previous = 0;
			range.visit( knots, [&]( unsigned j, unsigned word ) {
				if ( j != range.first )
					span( j, range.bank, word, previous );
				previous = templeArcCm( word );
			} );
		}
		if ( !links.empty() ) {
			auto mobile = ranges.begin();
			for ( unsigned i = 1; i < knots.size(); ++i ) {
				while ( mobile != ranges.end() && mobile->end <= i )
					++mobile;
				if ( mobile != ranges.end() && mobile->first < i )
					continue;
				if ( knots[i].t.w <= knots[i - 1].t.w || !( links[i - 1] || links[i] ) )
					continue;
				span( i, 0, 0, 0 );
			}
		}
		for ( unsigned lane = 0; lane < 18; ++lane )
			if ( ( Profile::required & ( 1u << lane ) ) && !lanes[lane] )
				throw std::runtime_error( "Nell missing temple guide" );
		for ( auto& m : carried ) {
			m.p /= m.area;
			m.arc /= m.area;
			m.radiusCm /= m.area;
		}
		for ( auto& m : movable ) {
			m.transfer /= m.area;
			m.p /= m.area;
			m.arc /= m.area;
			m.radiusCm /= m.area;
		}
		for ( auto& m : supported ) {
			m.p /= m.area;
			m.arc /= m.area;
			m.radiusCm /= m.area;
			deposit( base, m.p, m.area );
		}
	}
	size_t samples() const { return movable.size() + supported.size() + carried.size(); }
	unsigned requiredFrameCount() const { return requiredFrames; }
	std::span<const float> baseCrown() const { return base.crown; }
	std::span<const float> baseLengths() const { return base.lengths; }
	static constexpr ContactShape contactShape() { return Profile::surface(); }
	std::vector<CrownSampleGpu> exportGpuSamples() const {
		std::vector<CrownSampleGpu> out;
		out.reserve( samples() );
		auto append = [&]( const std::vector<Sample>& src, unsigned kind ) {
			for ( const auto& m : src ) {
				CrownSampleGpu g{};
				g.pArc = V4{ m.p.x, m.p.y, m.p.z, m.arc };
				g.areaRadTr = V4{ m.area, m.radiusCm, m.transfer, 0.f };
				g.station = m.station;
				g.packed = ( m.bank & 0xFFu ) | ( m.brow ? 0x100u : 0u ) | ( ( kind & 0x3u ) << 9u );
				out.push_back( g );
			}
		};
		append( movable, 0u );
		append( carried, 1u );
		append( supported, 2u );
		return out;
	}
	std::span<const _Float16> sample( const TempleState& pose, std::span<const StrandFrame> frames = {} ) {
		if ( frames.size() < requiredFrames )
			throw std::logic_error( "Missing optical strand pose" );
		field.copyFrom( base );
		auto move = [&]( const Sample& m, unsigned mode ) {
			return poseFibre( mode, m.bank, m.arc, m.brow, Profile::surface(), FibreSite{ m.p, {} }, m.station,
							  frames.data(), pose, pose.support, m.radiusCm, m.transfer )
				.p;
		};
		for ( const auto& m : movable )
			deposit( field, move( m, RibbonFree ), m.area );
		const bool loaded = crownActive( pose.support );
		for ( const auto& m : carried )
			deposit( field, move( m, loaded && m.bank == 8 ? RibbonSupport : RibbonRear ), m.area );
		// Transfer only the loaded neighbourhood. Deposit the exact same
		// binned area removed from rest, including during delayed release.
		if ( crownActive( pose.support ) )
			for ( const auto& m : supported ) {
				if ( !crownLoaded( pose.support, m.p, Profile::surface() ) )
					continue;
				auto p = move( m, RibbonSupport );
				deposit( field, m.p, -m.area );
				deposit( field, p, m.area );
			}
		std::copy( field.crown.begin(), field.crown.end(), half.begin() );
		outer.resize( field.lengths.size() );
		std::copy( field.lengths.begin(), field.lengths.end(), outer.begin() );
		return half;
	}
	std::span<const _Float16> lengths() const {
		if ( outer.empty() )
			throw std::logic_error( "Unprepared outer hair field" );
		return outer;
	}
};
using TempleRange = GuideRange<NellGroom::Side>;
using CrownField = GuideLight<NellGroom::Side>;
} // namespace orra
