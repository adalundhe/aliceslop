#pragma once
#include "Game/City/Loom.hpp"
#include "Game/Characters/Garments/TrimTies.hpp"
#include "Game/Characters/Garments/LayerContact.hpp"
#include "Game/Characters/Garments/PressureCloth.hpp"
#include "Game/Characters/Garments/FoldContact.hpp"
#include "Game/Characters/Locomotion/FloorReach.hpp"
#include "Game/Physics/PanelWarp.hpp"
#include "Game/Physics/CourseTension.hpp"
#include "Game/Physics/SewnEdge.hpp"
#include "Game/Characters/Garments/CourseMap.hpp"
#include <bit>
#include <algorithm>
#include "Game/Characters/Nell/EyeStudy.hpp"
#include "Game/Characters/Garments/SettingStudy.hpp"
#include <memory>

namespace orra {
// 4 chart stations, two UNORM16 coordinates. One entry per final cloth
// vertex, including coincident chart and normal splits.
struct DressPin {
	uint32_t site, ab, cd, st;
	unsigned tap( int k ) const { return ( ( k < 2 ? ab : cd ) >> ( 16 * ( k & 1 ) ) ) & 65535u; }
	V4 read( std::span<const V4> value ) const {
		const float s = ( st & 65535 ) / 65535.f, t = ( st >> 16 ) / 65535.f;
		auto a = value[tap( 0 )], b = value[tap( 1 )], c = value[tap( 2 )], d = value[tap( 3 )];
		auto first = a + ( b - a ) * s;
		return first + ( c + ( d - c ) * s - first ) * t;
	}
};
static_assert( sizeof( DressPin ) == 16 );
struct DressStudy {
	enum Cut : uint8_t {
		Coat,
		Facing,
		Jabots,
		Corset,
		StockL,
		StockR,
		TiesL,
		TiesR,
		SleeveL,
		SleeveR,
		StripeL,
		StripeR,
		CuffL,
		CuffR,
		Skirt,
		Border,
		Pleat,
		Under,
		Hem,
		Bow,
		Tail,
		Cuts
	};
	enum Pattern : uint8_t { Rib, Leg, Arm, Ring, Fan };
	struct Piece {
		Pattern pattern;
		weave::Material material;
		unsigned columns, rows, base;
		float bottom, top, excursionCm, radians, exposure;
		int part;
	};
	Piece cut[Cuts]{};
	physics::cloth::SewnEdge woolEdge, silkEdge;
	std::array<V3, 2> sashBed{};
	// Fitted triangle beneath the raised fastening. All split corners
	// at each material position must obey the same local attachment.
	std::array<V3, 3> sashSupport{};
	weave::Panel panel;
	weave::Layers layers;
	std::shared_ptr<const StockFit> stock;
	weave::ContactCut contact;
	weave::Fold fold;
	std::vector<DressPin> pins;
	tailoring::TrimTies ties;
	weave::FloorReach reach;
	physics::cloth::PanelWarp<weave::FloorReach::lanes, 3> warp;
	physics::cloth::CourseTension<weave::FloorReach::lanes> course;
	tailoring::CourseMap cotton;
	std::vector<int> track;
	std::vector<SettingStudy::Take> sample;
	std::array<size_t, Cuts> sites{};
	size_t stitches = 0;
	size_t woolIndex = SIZE_MAX;
	size_t pleatIndex = SIZE_MAX; // first ORR2 index of the outside overskirt
	void validate( const Mesh& mesh ) const {
		if ( pins.empty() || track.size() != panel.guide.size() || panel.guide.empty() || !stitches )
			throw std::invalid_argument( "Missing dress constraints" );
		if ( !stock )
			throw std::invalid_argument( "Unbound stocking surface" );
		if ( !warp.fitted() || !course.fitted() )
			throw std::invalid_argument( "Missing fitted hanging spans" );
		if ( !woolEdge.size() || !silkEdge.size() || !( simd_distance( sashBed[0], sashBed[1] ) > 0.f ) )
			throw std::invalid_argument( "Missing fitted waist" );
		for ( auto p : sashSupport )
			if ( !( p.z > 100.5f && simd_distance( p, sashBed[1] ) < 1.56f &&
					weave::LayerSite::from( pin( Pleat, p, 0 ) ).pressedCm( panel.guide ) == 0.f ) )
				throw std::invalid_argument( "Unbound raised sash support" );
		if ( cotton.empty() )
			throw std::invalid_argument( "Missing cotton binding" );
		layers.validate( panel.guide );
		fold.validate( panel.guide );
		ties.validate( mesh );
		contact.validate( mesh, *this );
		size_t below = 0;
		for ( unsigned i = Skirt; i < Cuts; ++i )
			below += sites[i];
		if ( !below || reach.size() != below )
			throw std::invalid_argument( "Missing floor profile" );
		std::array<size_t, Cuts> bound{};
		unsigned prev = 0;
		bool first = true;
		for ( const auto& pin : pins ) {
			if ( pin.site >= mesh.vertices.size() || ( !first && pin.site <= prev ) )
				throw std::invalid_argument( "Scrambled or duplicate textile site" );
			prev = pin.site;
			first = false;
			unsigned source = pin.tap( 0 );
			unsigned i = 0;
			while ( i < Cuts &&
					( source < cut[i].base || source >= cut[i].base + cut[i].columns * cut[i].rows ) )
				++i;
			if ( i >= Cuts || mesh.vertices[pin.site].uv.w != float( cut[i].part ) )
				throw std::invalid_argument( "Garment origin is invalid" );
			const Piece& p = cut[i];
			++bound[i];
			for ( int k = 0; k < 4; ++k ) {
				unsigned j = pin.tap( k );
				if ( j < p.base || j >= p.base + p.columns * p.rows || j >= panel.guide.size() )
					throw std::invalid_argument( "Textile guide crosses panel boundary" );
			}
		}
		if ( bound != sites || std::find( bound.begin(), bound.end(), 0 ) != bound.end() )
			throw std::invalid_argument( "Unbound garment sites" );
	}
	static Cut piece( int part, uint16_t tag );
	DressPin pin( Cut type, V3 p, uint32_t site ) const;
	static std::shared_ptr<const DressStudy> fit( Mesh&, std::span<const uint16_t> tags,
												  std::span<const Delta> motion, unsigned stride );
};
struct ClothFrames {
	struct Pair {
		V4 now, prior;
	};
	std::vector<Pair> data;
	void update( std::span<const V4> values, bool cut ) {
		if ( values.empty() )
			throw std::logic_error( "Missing live textile field" );
		if ( data.size() != values.size() ) {
			data.resize( values.size() );
			cut = true;
		}
		for ( size_t k = 0; k < values.size(); ++k )
			data[k] = { values[k], cut ? values[k] : data[k].now };
	}
};
inline uint64_t stampFabric( size_t count, const auto& read ) {
	uint64_t hash = 14695981039346656037ULL;
	for ( size_t i = 0; i < count; ++i ) {
		const V4 v = read( i );
		for ( int k = 0; k < 4; ++k )
			hash = ( hash ^ std::bit_cast<uint32_t>( float( v[k] ) ) ) * 1099511628211ULL;
	}
	return hash;
}
inline uint64_t clothStamp( std::span<const V4> values ) {
	return stampFabric( values.size(), [&]( size_t i ) { return values[i]; } );
}
inline uint64_t clothStamp( const ClothFrames& pairs ) {
	return stampFabric( pairs.data.size(), [&]( size_t i ) { return pairs.data[i].now; } );
}
} // namespace orra
