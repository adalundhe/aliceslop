#include "Game/Lighting/FixturePalette.hpp"
#include "Game/Runtime/LightGrid.hpp"
#include "Game/Visibility/LightBins.hpp"
#include <cassert>
#include <cstdio>

namespace {
using namespace orra;
namespace F = resources::Fixture;
using fixture::Palette;
using fixture::Source;

template <class Error = std::invalid_argument> void reject( auto operation ) {
	bool caught = false;
	try {
		operation();
	} catch ( const Error& ) {
		caught = true;
	}
	assert( caught );
}
void spectra() {
	// Independent 1 nm Planck integral against CIE 1931 2-degree data.
	// Linear RGB is projected onto nonnegative channels then normalized
	// to GasColour Y. Mid-knots exercise the table interpolation.
	struct Anchor {
		float kelvin;
		V3 rgb;
	};
	const Anchor anchors[] = { { 800.f, V3{ 4.27094573f, 0.00000000f, 0.00000000f } },
							   { 1900.f, V3{ 2.39696118f, 0.55718633f, 0.00000000f } },
							   { 2400.f, V3{ 1.94618656f, 0.68075589f, 0.10360084f } },
							   { 2650.f, V3{ 1.78575309f, 0.72254300f, 0.16218860f } },
							   { 2850.f, V3{ 1.67865666f, 0.74950908f, 0.21049822f } },
							   { 3200.f, V3{ 1.52553812f, 0.78641451f, 0.29590019f } },
							   { 5700.f, V3{ 1.01788056f, 0.88475347f, 0.81699242f } },
							   { 8000.f, V3{ 0.86024708f, 0.90066113f, 1.12370603f } } };
	auto data = F::StreetLantern.data;
	data.transmission = { 1, 1, 1 };
	float thermalError = 0, lightError = 0, areaError = 0;
	for ( const auto& anchor : anchors ) {
		data.kelvin = anchor.kelvin;
		const V4 p = fixture::calibrated( data );
		float err = simd_reduce_max( simd_abs( p.xyz - anchor.rgb ) );
		thermalError = std::max( thermalError, err );
		assert( err < .0009f );
	}
	const V3 reference = bake::GasColour;
	for ( V3 material : { reference, V3{ 1, 1, 1 }, V3{ .99f, .835f, .748f }, V3{ 1.f, .58f, .32f },
						  V3{ .013f, .25f, .6f }, V3{} } ) {
		assert( simd_all( fixture::response( reference, material ) == material ) );
		assert( simd_all( fixture::response( V3{}, material ) == 0.f ) );
		for ( const auto& source : F::all ) {
			auto tint = fixture::optics( source ).xyz;
			auto c = fixture::response( tint, material );
			assert( simd_all( c >= 0.f ) );
			assert( std::abs( fixture::luminance( c ) - fixture::luminance( material ) ) < .000001f );
		}
	}
	for ( const Source& s : F::all ) {
		const auto p = fixture::optics( s );
		const auto& d = s.data;
		assert( p.w > 0.f && simd_all( p.xyz >= 0.f ) );
		float area = d.widthCm * d.heightCm * d.openings * ( d.shape ? 1.f : .25f * std::numbers::pi_v<float> );
		float e = std::abs( std::numbers::pi_v<float> * p.w * p.w / area - 1.f );
		areaError = std::max( areaError, e );
		float y = std::abs( fixture::luminance( p.xyz ) / fixture::luminance( reference ) - 1.f );
		lightError = std::max( lightError, y );
		assert( y < .00055f && e < .0011f );
	}
	const V4 warm = fixture::optics( F::WallSconce ), cool = fixture::optics( F::StagePendant );
	assert( warm.x > warm.z && warm.x > cool.x && cool.z > 3 * warm.z );
	assert( fixture::optics( F::WindsorMantle ).w == 3.25f );
	assert( fixture::optics( F::PendantRing ).w > fixture::optics( F::StagePendant ).w );
	std::fprintf( stderr, "Fixture optical maxima, Planck RGB %.8f, half Y %.8f, area %.8f\n", thermalError,
				  lightError, areaError );
}

void errors() {
	auto rejectData = []( auto alter ) {
		auto d = F::WallSconce.data;
		alter( d );
		reject( [&] { fixture::calibrated( d ); } );
	};
	rejectData( []( auto& d ) { d.kelvin = 799.f; } );
	rejectData( []( auto& d ) { d.kelvin = 8001.f; } );
	rejectData( []( auto& d ) { d.kelvin = NAN; } );
	rejectData( []( auto& d ) { d.shape = 2; } );
	rejectData( []( auto& d ) { d.openings = 0; } );
	rejectData( []( auto& d ) { d.widthCm = 0; } );
	rejectData( []( auto& d ) { d.widthCm = INFINITY; } );
	rejectData( []( auto& d ) { d.heightCm = NAN; } );
	rejectData( []( auto& d ) { d.widthCm = 1.e-30f; } );
	rejectData( []( auto& d ) { d.widthCm = 1.e20f; } );
	rejectData( []( auto& d ) { d.transmission = V3{}; } );
	rejectData( []( auto& d ) { d.transmission.z = -.5f; } );
	rejectData( []( auto& d ) { d.transmission.y = 1.1f; } );
	rejectData( []( auto& d ) { d.transmission.x = NAN; } );
	rejectData( []( auto& d ) {
		d.kelvin = 800;
		d.transmission = V3{ 0, 0, 1 };
	} );
	const auto impostor = F::WallSconce;
	reject( [&] { fixture::optics( impostor ); } );
	const std::array<V4, 1> lamps{ V4{ 0, 0, 0, 1 } };
	std::array<const Source*, 1> refs{ nullptr };
	reject( [&] { Palette p( lamps, refs ); } );
	reject( [&] { Palette p( lamps, {} ); } );
	refs[0] = &impostor;
	reject( [&] { Palette p( lamps, refs ); } );
	refs[0] = &F::WallSconce;
	Palette p( lamps, refs );
	reject( [&] { p.attach( {} ); } );
	reject( [&] { Palette{}.attach( lamps ); } );
	reject<std::out_of_range>( [&] { (void)p.at( 1 ); } );
	reject<std::out_of_range>( [&] { (void)Palette{}.uuid( 0 ); } );
}

void layout() {
	static_assert( sizeof( Palette ) == sizeof( std::shared_ptr<void> ) );
	for ( unsigned n : { 0u, 1u, 2u, 7u, 8u, 27u, unsigned( FineLights::maxFixtures ) } ) {
		std::vector<V4> lights;
		std::vector<const Source*> profiles;
		for ( unsigned i = 0; i < n; i++ ) {
			// Include coincident positions, independent gains and dead sources.
			lights.push_back(
				V4{ float( ( i / 2 ) % 8 ) * 125.f, 100, 296, i % 5 == 2 ? 0.f : float( ( i % 8 ) + 1 ) } );
			profiles.push_back( &F::all[( 3 * i + 2 ) % F::all.size()] );
		}
		const Palette palette( lights, profiles );
		assert( palette.count() == n && palette.bytes() == n * sizeof( uint16_t ) );
		const auto copy = palette;
		for ( const auto& origin : { V3{}, V3{ -2500.f, 2500.f, 0 } } ) {
			FineLights bins;
			if ( n < 100 )
				bins.build( lights, origin );
			else {
				bins.lamps = lights;
				for ( auto& v : bins.lamps )
					v.xyz -= origin;
			}
			const auto blob = copy.attach( bins.lamps );
			assert( blob.size() == ( n ? 24u * n : 16u ) );
			assert( !std::memcmp( blob.data(), bins.lamps.data(), bins.lamps.size() * 16u ) );
			if ( !n ) {
				assert( copy.attach( {} ) == blob );
				for ( auto b : blob )
					assert( !b );
				continue;
			}
			auto check = [&]( unsigned k ) {
				assert( k < n );
				fixture::Packed packed{};
				std::memcpy( &packed, blob.data() + 16u * n + 8u * k, 8u );
				const V4 cpu = fixture::optics( *profiles[k] );
				const V4 read = __builtin_convertvector( packed, V4 );
				assert( simd_all( read == cpu ) && simd_all( palette.at( k ) == cpu ) );
				assert( palette.uuid( k ) == profiles[k]->uuid );
			};
			for ( unsigned k = 0; k < n; ++k )
				check( k );
			if ( n >= 100 )
				continue;
			const V3 point = V3{ 25.f, 50.f, 187.f } - origin;
			const auto span = bins.range( point );
			unsigned previous = 0;
			for ( unsigned j = span.x; j < span.y; j++ ) {
				const auto id = bins.ids[j];
				check( id );
				assert( j == span.x || id > previous );
				previous = id;
			}
			LampPair receiver( lights, origin, point );
			for ( unsigned j = 0; j < receiver.lights.size(); j++ )
				if ( receiver.lights[j].w ) {
					auto k = receiver.ids[j];
					check( k );
					assert( simd_all( receiver.lights[j].xyz == lights[k].xyz - origin ) );
				}
		}
	}
}
} // namespace
int main() {
	spectra();
	errors();
	layout();
}
