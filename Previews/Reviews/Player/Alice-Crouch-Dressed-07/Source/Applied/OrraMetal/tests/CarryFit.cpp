// Cook the actual fitted object's six material regions in the authored
// grip frame. Every triangle belongs to one convex span, including the
// guard trim, the reverse gem, and faces crossing a boundary.
#include "Game/Characters/Nell/CharacterSetup.hpp"
#include "Game/Characters/Nell/Nell.hpp"
#include "Game/Combat/ReceivingSkin.hpp"
#include "Game/Runtime/ProjectConfig.hpp"
#include "Engine/Geometry/ColliderFitter.hpp"
#include <cstdio>
#include <iostream>
#include <iomanip>

namespace {
using engine::core::V3;
struct CarryFit {
    std::array<float, 3> splits;
    std::array<float, 2> guard;
    static engine::core::ConfigResult<CarryFit> fromConfig( const engine::core::ConfigObject& obj, std::string_view file ) {
        using namespace engine::core;
        ConfigReader r( obj, file );
        (void)r.requireSchemaVersion( 1u );
        CarryFit cfg{};
        r.requireFloatArray( "sash_stations_cm", cfg.splits, -200.f, 200.f );
        r.requireFloatArray( "guard_stations_cm", cfg.guard, -200.f, 200.f );
        if ( !( cfg.splits[0] < cfg.splits[1] && cfg.splits[1] < cfg.splits[2] ) )
            r.fail( ConfigErrorCode::RangeViolation, "sash_stations_cm", "Stations must increase along the blade" );
        if ( !( cfg.guard[0] < 0 && cfg.guard[1] > 0 ) )
            r.fail( ConfigErrorCode::RangeViolation, "guard_stations_cm", "Both quillons must be present" );
        if ( auto st = r.finishStrict(); !st )
            return configErr<CarryFit>( std::move( st ).error() );
        return configOk<CarryFit>( cfg );
    }
    size_t station( float x, float z ) const {
        if ( x < splits[0] ) return 0;
        if ( x < splits[1] ) return 1;
        if ( x >= splits[2] ) return 5;
        return z < guard[0] ? 2 : z >= guard[1] ? 4 : 3;
    }
};
auto column( engine::core::ConfigVec3 v ) { return V3{ v.x, v.y, v.z }; }
void array( V3 p ) {
    std::cout << "[" << p.x << ", " << p.y << ", " << p.z << "]";
}
} // namespace
int main( int argc, char** argv ) try {
    const bool emit = argc == 2 && std::string_view( argv[1] ) == "--emit";
    if ( argc > 1 && !emit )
        throw std::runtime_error( "Usage: CarryFit [--emit]" );
    auto reg = game::orra::runtime::projectRegistry();
    using engine::core::requireConfigOrThrow;
    using engine::geometry::ColliderFitterConfig;
    const auto& settings = *requireConfigOrThrow( ColliderFitterConfig::loadDefaultConfig( *reg ) );
    const auto& bands = *requireConfigOrThrow( reg->loadGame<CarryFit>( "Characters/Locomotion/CarryFit" ) );
    const auto& rig = *requireConfigOrThrow( reg->loadGame<orra::CharacterSetup::Fittings>( "Characters/Locomotion/GearPose" ) );
    const auto bind = column( rig.sashAnchorCm );
    const auto axis = simd_normalize( column( rig.sashEndSiteCm ) - bind );
    const auto up = simd_normalize( simd_cross( axis, V3{ 0, 1, 0 } ) );
    if ( !std::isfinite( simd_length( up ) ) )
        throw std::runtime_error( "The bind axis does not define the guard" );
    auto actor = std::make_shared<orra::Nell>();
    actor->load();
    orra::EyeStudy eyes;
    eyes.baseline = actor->prepareEyes( &eyes );
    auto fitted = orra::combat::ReceivingSkin::fit( actor );
    std::array<std::vector<V3>, 6> bins;
    for ( const auto& f : fitted->faces ) {
        if ( f.site != orra::anatomy::Carried ) continue;
        const auto a = fitted->bind( f.v[0] ), b = fitted->bind( f.v[1] ), c = fitted->bind( f.v[2] );
        const auto offset = ( a + b + c ) / 3.f - bind;
        const auto i = bands.station( simd_dot( offset, axis ), simd_dot( offset, up ) );
        bins[i].insert( bins[i].end(), { a, b, c } );
    }
    // The compositor consumes cooked spans. Catch an edited scene,
    // unbound module, or missing end of the guard at content build time.
    if ( !emit && rig.carrySpans.size() != bins.size() )
        throw std::runtime_error( "Carry regions and registered spans disagree" );
    size_t corners = 0;
    if ( emit ) std::cout << std::setprecision( std::numeric_limits<float>::max_digits10 ) << "{\"carry_spans\":[\n";
    for ( size_t i = 0; i < bins.size(); ++i ) {
        auto& pts = bins[i];
        if ( pts.size() < settings.minVerticesPerBone )
            throw std::runtime_error( "Missing a region in the carried mesh" );
        auto result = engine::geometry::fitCapsulePca( pts, settings.capsuleRadiusPaddingCm,
                                                        settings.jacobiMaxIterations, settings.minColliderExtentCm );
        if ( !result ) throw std::runtime_error( "Could not fit the registered object" );
        const auto& span = result.value();
        const auto a = span.pointA, b = span.pointB, ab = b - a;
        float outer = 0;
        for ( auto v : pts ) {
            const auto u = v - a;
            const auto d = simd_dot( ab, ab );
            const auto pos = d > 0 ? std::clamp( simd_dot( ab, u ) / d, 0.f, 1.f ) : 0.f;
            const auto radial = simd_length( u - ab * pos );
            if ( !( radial <= span.radius + std::numeric_limits<float>::epsilon() * simd_length( v ) ) )
                throw std::runtime_error( "Incomplete coverage" );
            outer = std::max( outer, radial );
        }
        if ( !emit ) {
            const auto& entry = rig.carrySpans[i];
            const auto ca = column( entry.a ), cb = column( entry.b );
            // Both orientations describe the same segment. Compare in
            // centimetres using the precision of the uploaded endpoints.
            const float err = 8.f * std::numeric_limits<float>::epsilon() *
                              std::max( { 1.f, simd_length( a ), simd_length( b ), span.radius } );
            const auto same = [&]( V3 x, V3 y ) {
                return simd_length( x - a ) <= err && simd_length( y - b ) <= err;
            };
            if ( ( !same( ca, cb ) && !same( cb, ca ) ) || std::abs( entry.radius - span.radius ) > err )
                throw std::runtime_error( "Carry profile does not match the installed mesh at span " + std::to_string( i ) );
        }
        corners += pts.size();
        std::cerr << "span " << i << " corners " << pts.size() << " max " << outer << " cm reserve " << span.radius - outer << "\n";
        if ( !emit ) continue;
        std::cout << ( i ? ", " : "" ) << "{\"a_cm\":";
        array( a );
        std::cout << ",\"b_cm\":";
        array( b );
        std::cout << ",\"radius_cm\":" << span.radius << "}\n";
    }
    if ( emit ) std::cout << "]}\n";
    std::cerr << corners << " carried corners\n";
    return 0;
} catch ( const std::exception& e ) {
    std::cerr << "Carry fit refused. " << e.what() << '\n';
    return 1;
}
