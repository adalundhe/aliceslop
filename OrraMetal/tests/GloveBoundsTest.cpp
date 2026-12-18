#include "Game/Combat/GloveBounds.hpp"
#include <array>
#include <cassert>

using namespace orra;
using combat::GloveBounds;

namespace {
struct Chart {
	struct Face {
		uint32_t v[3];
		uint8_t site;
	};
	static constexpr unsigned first = 17;
	std::vector<Face> faces;
	std::vector<V3> points;
	uint8_t label = anatomy::HandL;
	V3 bind( uint32_t k ) const { return points.at( k - first ); }
	uint8_t site( uint32_t ) const { return label; }
};
HandJoint joint( V4 q, V3 offset ) {
	return { q, simd_make_float4( q.w * offset + simd_cross( offset, q.xyz ), -simd_dot( offset, q.xyz ) ) };
}
void contains( GloveBounds::Box b, V3 v ) {
	assert( simd_all( v >= b.first ) && simd_all( v <= b.second ) );
}
void arc() {
	Chart chart;
	chart.points.assign( 3, V3{ 3, 3, 0 } );
	chart.faces.push_back( { { 17, 18, 19 }, chart.label } );
	const std::array<HandBind, 3> links{ HandBind{ 0, 0, 0, 1, 1, 0 }, HandBind{ 0, 1, 0, 1, 32767, 0 },
										 HandBind{ 0, 2, 0, 1, 19195, 0 } };
	GloveBounds data;
	const auto range = data.append( chart, 0, 1, Chart::first, links, {} );
	assert( range.count == 1 && range.side == 0 );
	HandPose pose{};
	auto& h = pose.side[0];
	h.bone[0] = joint( V4{ 0, 0, 0, 1 }, V3{} );
	h.bone[1] = joint( V4{ 0, 0, 1, 0 }, V3{} );
	const auto box = data.at( range, pose );
	// Intermediate weights take the point above both endpoint heights.
	auto exact = [&]( unsigned i ) {
		V3 normal{ 0, 0, 1 };
		return glovePoint( h, links[i], nullptr, chart.points[i], normal );
	};
	assert( exact( 2 ).y > std::max( exact( 0 ).y, exact( 1 ).y ) + 1.f );
	for ( unsigned i = 0; i < 3; ++i )
		contains( box, exact( i ) );
}

void fieldsAndGather() {
	Chart chart;
	chart.label = anatomy::HandR;
	const std::array<HandDelta, 4> fields{
		HandDelta{ 25, 312, -910, 112, 15, 48, 20 }, HandDelta{ 25, 812, 113, 500, -11, 7, 4 },
		HandDelta{ 11, -276, 1214, -800, 8, 71, 16 }, HandDelta{ 4, 701, -91, 291, -17, -83, 11 } };
	std::vector<HandBind> bindings;
	constexpr uint16_t weights[] = { 0, 1, 11840, 32767, 32768, 39200, 61734, 65534, 65535 };
	for ( unsigned i = 0; i < 768; ++i ) {
		const auto id = Chart::first + i;
		if ( i % 3 == 0 )
			chart.faces.push_back( { { id, id + 1, id + 2 }, chart.label } );
		chart.points.push_back(
			V3{ 7.f + .01f * ( i % 41 ), 24.f + .02f * ( i % 23 ), 89.f + .04f * ( i % 11 ) } );
		bindings.push_back( { 0, i, 20, 0, weights[i % 9], 4 } );
	}
	GloveBounds data;
	const auto range = data.append( chart, 0, 256, Chart::first, bindings, fields );
	assert( range.side == 1 && range.count == 4 );
	HandPose pose{};
	auto& h = pose.side[1];
	h.bone[20] = joint( V4{ 0, 0, 0, 1 }, V3{ -23, 56, -18 } );
	h.bone[0] = joint( V4{ -.8f, 0, 0, -.6f }, V3{ 105, -93, 44 } );
	KnuckleSite line{};
	line.inverseUpper = line.inverseLower = 1.f;
	line.amplitude[0] = 1.f;
	const auto fold = gloveGather( line, .41f, .53f ).shift;
	assert( fold != 0.f );
	for ( const float gain : { -1.f, 0.f, .47f, 1.f } ) {
		h.gain[6].y = gain;
		h.gain[2].w = -gain;
		h.gain[1].x = .25f * gain;
		const auto box = data.at( range, pose );
		for ( unsigned k = 0; k < bindings.size(); ++k ) {
			V3 normal{ 0, 0, 1 };
			const auto raw = glovePoint( h, bindings[k], fields.data(), chart.points[k], normal );
			contains( box, raw + fold * simd_normalize( normal ) );
		}
	}
	chart.faces[1].site = anatomy::HandL;
	bool caught = false;
	try {
		data.append( chart, 0, 256, Chart::first, bindings, fields );
	} catch ( const std::invalid_argument& ) {
		caught = true;
	}
	assert( caught );
}
} // namespace

int main() {
	arc();
	fieldsAndGather();
}
