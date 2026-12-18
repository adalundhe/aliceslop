#pragma once
#include "Game/Characters/Nell/FaceFlex.h"
#include "Game/Characters/Garments/PadSite.hpp"
#include "Game/Graphs/Generated/PadTravel.hpp"
#include <array>
#include <stdexcept>
#include <vector>

namespace orra {
// The two wet margins do not meet along a shared vertical line. Resolve
// residual travel after the jaw, pad roll, corner and fitted take in the
// local oblique section of each lip. No new animation clock or state.
class LipContact {
public:
	static constexpr int count = PadSite::count;
	using Band = std::array<float, count>;
	// Seven wet-margin candidates on each side of each transverse section.
	static constexpr int samples = 7;
	static constexpr int middle = samples / 2;
	struct Fit {
		const Vertex* site[count][2]{};
		const Vertex* patch[count][2][samples]{};
		float best[count][2][samples]{};
		void offer( const Vertex& v ) {
			if ( ( v.p.w != 11 && v.p.w != 13 ) || v.uv.w != 4 || v.uv.z < 0 || v.p.z < 148.5f ||
				 v.p.z > 149.45f || v.p.x < 7.f )
				return;
			float y = 10.f * v.p.y;
			if ( !( std::abs( y ) < 21.f ) )
				return;
			int i = int( std::round( y + PadSite::radius ) );
			if ( i < 0 || i >= count )
				return;
			float u = i - PadSite::radius;
			auto arc = PadSite::section( u );
			float z = ( v.p.z - 148.8f ) * 10.f;
			int upper = z > arc.mid();
			float dx = v.p.x * 10.f - ( upper ? arc.depth1 : arc.depth0 );
			float dz = z - ( upper ? arc.top : arc.base );
			float along = arc.normal.z * dx - arc.normal.x * dz;
			float radial = arc.normal.x * dx + arc.normal.z * dz + arc.normal.y * ( y - u );
			if ( std::abs( radial ) > 1.0f )
				return;
			for ( int j = 0; j < samples; j++ ) {
				float f = along - ( j - middle ) * .32f;
				float error = j == middle ? dx * dx + dz * dz + 2.f * ( y - u ) * ( y - u )
										  : f * f + 1.8f * ( y - u ) * ( y - u ) + .15f * radial * radial;
				if ( !( error < 1.f ) || ( patch[i][upper][j] && error >= best[i][upper][j] ) )
					continue;
				patch[i][upper][j] = &v;
				best[i][upper][j] = error;
			}
			site[i][upper] = patch[i][upper][middle];
		}
	};
	void bind( const Fit& fit, const auto& model, unsigned ticks, const auto& posed ) {
		quiet.clear();
		PadSite::validate();
		for ( int i = 0; i < count; ++i ) {
			auto& pair = station[i];
			pair = {};
			const float w = std::abs( i - PadSite::radius );
			const auto& p = resources::PadResponse::Nell.data;
			const float uncertainty =
				std::abs( PadSite::section( w + .5f ).normal.x - PadSite::section( w - .5f ).normal.x );
			pair.reserve = std::lerp( p.edgeClearanceMm, p.clearanceMm + p.curvatureMm * uncertainty,
									  PadSite::plateau( ( w - p.outerMm + 5.f ) / 3.f ) );
			auto n = PadSite::section( i - PadSite::radius ).normal;
			for ( int top = 0; top < 2; ++top )
				for ( int j = 0; j < samples; ++j ) {
					const auto* v = j == middle ? fit.site[i][top] : fit.patch[i][top][j];
					auto& patch = pair.side[top][j];
					if ( j == middle && v != fit.patch[i][top][middle] )
						throw std::runtime_error( "Listening: unmatched central support" );
					if ( !v || ( v->p.w != 13 && v->p.w != 11 ) || v->uv.w != 4 ||
						 !( v->uv.z >= 0 && v->uv.z < model.stride && std::trunc( v->uv.z ) == v->uv.z ) )
						throw std::runtime_error( "Listening: missing lip attachment " + std::to_string( i ) +
												  " " + std::to_string( top ) + " " + std::to_string( j ) );
					auto range = model.faceMap.at( size_t( v - model.mesh.vertices.data() ) );
					bool edge = false, hinge = false, local = false;
					for ( unsigned k = 0; k < faceCount( range ); ++k ) {
						auto field = model.fields.at( faceStart( range ) + k );
						if ( field.layer < 0 || field.layer >= FaceChannels ||
							 ( field.layer >= 56 && field.layer < ContactLead ) )
							throw std::runtime_error( "Listening: invalid lip field" );
						float d = ( top ? .001f : -.001f ) * ( n.x * field.x + n.y * field.y + n.z * field.z );
						if ( field.layer < ContactLead ) {
							patch.response[field.layer / 4][field.layer % 4] += d;
							edge |= field.layer == 2;
							hinge |= field.layer == 33;
						} else {
							patch.gain -= d;
							local = true;
						}
					}
					if ( !local || ( j == middle && ( !edge || !hinge ) ) )
						throw std::runtime_error( "Listening: lip lost a contact or jaw control" );
				}
			if ( !( pair.side[0][middle].gain > .21f && pair.side[1][middle].gain > .16f ) )
				throw std::runtime_error( "Listening: invalid lip closing direction " + std::to_string( i ) +
										  " " + std::to_string( pair.side[0][middle].gain ) + " " +
										  std::to_string( pair.side[1][middle].gain ) );
		}
		std::vector<Margin> table( ticks );
		for ( unsigned t = 0; t < ticks; ++t )
			for ( int i = 0; i < count; ++i ) {
				auto n = PadSite::section( i - PadSite::radius ).normal;
				auto row = table[t].margin[i];
				for ( int top = 0; top < 2; ++top )
					for ( int j = 0; j < samples; ++j ) {
						const auto* v = fit.patch[i][top][j];
						V3 p = posed( *v, t ) - V3{ 0, 0, 148.8f };
						row[top][j] = ( top ? 10.f : -10.f ) * simd_dot( n, p );
						if ( !std::isfinite( row[top][j] ) )
							throw std::runtime_error( "Listening: non-finite margin" );
					}
				const float mm = row[0][middle] + row[1][middle];
				if ( !( mm > 0 && mm < 3.f ) )
					throw std::runtime_error( "Listening: independent lip margins invalid" );
			}
		quiet.swap( table );
	}
	bool ready( unsigned ticks ) const { return ticks > 0 && quiet.size() == ticks; }
	FacePose resolve( const FacePose& input, unsigned sample ) const {
		FacePose output = input;
		for ( int i = ContactLead / 4; i < FaceChannels / 4; ++i )
			output.channel[i] = V4{};
		const float edge = input.channel[0].z;
		if ( edge <= 0 && input.channel[8].w <= 0 )
			return output;
		const auto& frame = quiet.at( sample );
		Instance<resources::PadResponse::Data, Band> instance( &resources::PadResponse::Nell );
		const auto& p = instance.base->data;
		auto& u = instance.state;
		// Each gathered strip contributes its nearest surface support. The
		// depth of that point can change with roll, pitch and corner draw.
		const float active = 1.f - PadSite::plateau( edge / p.engagement );
		for ( int i = 0; i < count; ++i ) {
			const auto& pair = station[i];
			float d = 0, gain = 0;
			for ( int top = 0; top < 2; ++top ) {
				float best = 1.e5f, weight = 0;
				for ( int j = 0; j < samples; j++ ) {
					const auto& patch = pair.side[top][j];
					float gap = frame.margin[i][top][j];
					for ( int k = 0; k < 14; ++k )
						gap += simd_dot( patch.response[k], input.channel[k] );
					if ( gap < best ) {
						best = gap;
						weight = patch.gain;
					}
				}
				d += best;
				gain += weight;
			}
			float w = std::abs( i - PadSite::radius );
			auto out = graph::PadTravel::evaluate(
				{ edge, w, p.innerMm, p.outerMm, p.fullPress, p.cornerPress, d, pair.reserve, p.softRangeMm } );
			u[i] = active * out.movementMm / std::max( .7f, gain );
		}
		// The outside control repeats the endpoint value to keep a flat
		// derivative as the two paths join the uncut cheek.
		for ( int i = 0; i < ContactBands; ++i ) {
			int k = std::clamp( i - 1, 0, count - 1 );
			int channel = ContactLead + i;
			output.channel[channel / 4][channel % 4] = u[k];
		}
		return output;
	}

private:
	struct Probe {
		V4 response[14];
		float gain;
	};
	struct Pair {
		Probe side[2][samples];
		float reserve;
	};
	struct Margin {
		float margin[count][2][samples];
	};
	Pair station[count]{};
	std::vector<Margin> quiet;
};
} // namespace orra
