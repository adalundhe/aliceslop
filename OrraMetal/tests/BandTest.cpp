#include "Game/Characters/Nell/Temple.h"
#include "Game/Characters/Garments/DigitContact.hpp"
#include "OrraGloveData.h"
#include <array>
#include <cstdio>

namespace {
using namespace orra;
struct Results {
	int outer = 0, checks = 0, corners = 0, buried = 0;
	float over = 0, paid = 0, err = 0;
};
void verify( int side, int digit, Results& totals ) {
	using namespace orra::resources::DigitFit;
	const Data shapes[2][5] = {
		{ LeftThumb.data, LeftIndex.data, LeftMiddle.data, LeftRing.data, LeftLittle.data },
		{ RightThumb.data, RightIndex.data, RightMiddle.data, RightRing.data, RightLittle.data } };
	const Data& f = shapes[side][digit];
	const int k = ( digit + 4 ) % 5;
	const auto& b = OrraGlove::Bones[side][digit][digit ? 3 : 2].Head;
	const V3 joint{ float( b.X ), float( b.Y ), float( b.Z ) };
	TemplePose pose{};
	auto& pad = pose.finger[k];
	pad = simd_make_float4( f.pulpCm - f.nailCm, f.pulpRadiusCm );
	auto& axis = pose.axis[k];
	axis = simd_make_float4( joint - f.pulpCm, -f.jointCm.z );
	const V4 m = nail::marker( side + 1, k, V4{ 0, 0, 0, f.nailRadiusCm } );
	pose.nail[k] = m;
	const auto plate = nail::plate( k, m, pad, axis );
	std::array<nail::Section, 3> parts{ nail::Section{ pad, axis }, plate.bed, plate.rim };
	const auto shape = nellContactShape();
	const float sign = side ? -1.f : 1.f;
	unsigned rimOnly = 0;
	const auto gap = [&]( V3 p ) {
		float near = 1e3f;
		for ( auto s : parts ) {
			const float u =
				hairClamp( simd_dot( p - s.start.xyz, s.span.xyz ) / simd_length_squared( s.span.xyz ) );
			near = std::min( near, simd_length( p - s.start.xyz - u * s.span.xyz ) -
									   std::lerp( s.start.w, -s.span.w, u ) );
		}
		return near;
	};
	const auto step = [&]( V3 p ) {
		V3 zero{};
		mobileHand( pose, p, zero, sign, shape );
		return p;
	};
	for ( int z = -5; z <= 5; z++ )
		for ( int x = -5; x <= 5; x++ )
			for ( int y = -5; y <= 5; y++ ) {
				const V3 p{ .158f * x, .153f * y, .151f * z };
				const float clearance = gap( p );
				if ( clearance < -.14f || clearance > .24f )
					continue;
				auto independent = p;
				V3 ignored{};
				float strongest = 0;
				for ( auto s : parts ) {
					auto a = p;
					mobilePad( a, ignored, s.start, s.span, sign, shape );
					mobilePad( independent, ignored, s.start, s.span, sign, shape );
					strongest = std::max( strongest, simd_distance( p, a ) );
				}
				V3 t = simd_normalize( V3{ .13f, .856f, .506f } );
				auto actual = p;
				auto u = t;
				mobileHand( pose, actual, u, sign, shape );
				if ( !( simd_length_squared( u ) < 1.e5f ) )
					throw std::logic_error( "Unbounded tangent" );
				if ( clearance < 0.f ) {
					auto withoutRim = p;
					V3 slope{};
					mobilePad( withoutRim, slope, pad, axis, sign, shape );
					mobilePad( withoutRim, slope, plate.bed.start, plate.bed.span, sign, shape,
							   { p, {}, true } );
					if ( gap( withoutRim ) < -.005f && gap( actual ) >= 0.f )
						++rimOnly;
				}
				if ( gap( actual ) < -.0001f )
					++totals.buried;
				if ( clearance >= shape.padding ) {
					++totals.outer;
					totals.over = std::max( totals.over, simd_distance( independent, p ) - strongest );
					totals.paid = std::max( totals.paid, simd_distance( actual, p ) - strongest );
				}
				if ( simd_distance( actual, independent ) < 1.e-5f )
					continue;
				constexpr float h = .0004f;
				const auto left = ( actual - step( p - h * t ) ) / h;
				const auto right = ( step( p + h * t ) - actual ) / h;
				// The closest station changes branches at the end of each
				// segment. Use the derivative on the current side of that seam.
				const auto branch = [&]( V3 point ) {
					const ContactEntry entry{ point, {}, true };
					V3 quiet{};
					unsigned key = 0;
					for ( const auto& section : parts ) {
						const auto v = section.span.xyz;
						const float along = simd_dot( point - section.start.xyz, v );
						key = key * 3 + ( along <= 0.f ? 0u : along >= simd_length_squared( v ) ? 2u : 1u );
						mobilePad( point, quiet, section.start, section.span, sign, shape, entry );
					}
					return key;
				};
				const auto here = branch( p );
				const bool a = branch( p - h * t ) == here, b = branch( p + h * t ) == here;
				if ( !a && !b )
					throw std::logic_error( "Unresolved endpoint" );
				if ( a && b )
					++totals.checks;
				else
					++totals.corners;
				const auto numerical = a && b ? .5f * ( left + right ) : a ? left : right;
				totals.err = std::max( totals.err, simd_distance( numerical, u ) );
			}
	if ( !rimOnly )
		throw std::logic_error( "No independent bearing at the measured free edge" );
}
} // namespace
int main() {
	Results r;
	for ( int i = 0; i < 2; i++ )
		for ( int j = 0; j < 5; j++ )
			verify( i, j, r );
	std::printf( "Clear %d excess %.4f to %.4f mm, buried %d, tangent %d smooth %d transitions max %.6f\n",
				 r.outer, 10 * r.over, 10 * r.paid, r.buried, r.checks, r.corners, r.err );
	return r.outer < 2000 || r.checks < 3000 || r.paid >= .62f * r.over || r.paid > .04f || r.buried ||
		   r.err > .003f;
}
