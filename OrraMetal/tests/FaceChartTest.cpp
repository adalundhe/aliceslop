#include "Game/Combat/FaceChart.hpp"
#include <stdexcept>

using namespace orra;
using namespace orra::combat;
namespace {
constexpr V3 x{ 1, 0, 0 }, y{ 0, 1, 0 }, z{ 0, 0, 1 };
void require( bool ok, const char* why ) {
	if ( !ok )
		throw std::logic_error( why );
}
void maps( simd_float3x3 m, V3 in, V3 expected ) {
	require( simd_distance( simd_mul( m, in ), expected ) < 1.e-5f, "Different material tangent" );
}
simd_float3x3 unexpected() {
	throw std::logic_error( "Full rank chart used fallback" );
}
void moving() {
	const V3 origin{ 8, 12, 43 }, bind[3] = { origin, origin + x, origin + y };
	const V3 low{ 0, 550000, 0 }, high{ 8192, 512, 3 };
	// Independent corner translation. Moving every bind corner by the
	// same probe delta would see an identity map throughout.
	const FaceMotion posed{ { low, low + x, low + y }, { high, high + 5.f * x, high + y } };
	maps( faceChart( bind, posed, 0.f, unexpected ), x, x );
	maps( faceChart( bind, posed, 1.f, unexpected ), 5.f * x, x );
	const auto hit = faceChart( bind, posed, .25f, unexpected );
	maps( hit, 2.f * x, x );
	maps( hit, y, y );
	maps( hit, z, z );
}
void anisotropic() {
	for ( float size : { 1.f / 8192.f, 1.f, 8192.f } ) {
		V3 bind[3] = { {}, size * x, size * y };
		const V3 u = .25f * y, v = 1.25f * y + 8.f * z;
		FaceMotion posed{ { {}, size * u, size * v }, { {}, size * u, size * v } };
		for ( int order = 0; order < 2; ++order ) {
			const auto chart = faceChart( bind, posed, .5f, unexpected );
			maps( chart, u, x );
			maps( chart, v, y );
			maps( chart, x, z );
			maps( chart, 2.f * u - 3.f * v + 4.f * x, 2.f * x - 3.f * y + 4.f * z );
			std::swap( bind[1], bind[2] );
			std::swap( posed.from[1], posed.from[2] );
			std::swap( posed.to[1], posed.to[2] );
		}
	}
}
void singular() {
	const V3 bind[3] = { {}, x, y }, line[3] = { {}, x, 2.f * x };
	const FaceMotion fold{ { {}, x, y }, { {}, x, -y } };
	const FaceMotion narrow{ { {}, x, x + 1.e-9f * y }, { {}, x, x + 1.e-9f * y } };
	int calls = 0;
	const auto alternate = [&]() {
		++calls;
		return simd_matrix( y, z, x );
	};
	maps( faceChart( bind, fold, .5f, alternate ), z, x );
	maps( faceChart( line, fold, 0.f, alternate ), z, x );
	maps( faceChart( bind, narrow, .5f, alternate ), z, x );
	require( calls == 3, "Invalid fallback count" );
	maps( faceChart( bind, fold, .25f, unexpected ), .5f * y, y );
	maps( faceChart( bind, fold, .75f, unexpected ), -z, z );
	try {
		(void)faceChart( bind, fold, 2.f, alternate );
	} catch ( const std::invalid_argument& ) {
		require( calls == 3, "Invalid time entered chart fallback" );
		return;
	}
	throw std::logic_error( "Invalid time accepted" );
}
} // namespace
int main() {
	moving();
	anisotropic();
	singular();
}
