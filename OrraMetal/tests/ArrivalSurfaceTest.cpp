#include "Game/Combat/ArrivalSurface.hpp"
#include "Game/Runtime/Observe.hpp"
#include "Game/Characters/Nell/Nell.hpp"
#include "Game/Characters/Nell/Groom.hpp"
#include <cstdio>
#include <numbers>
#include <stdexcept>

namespace {
using namespace orra;
using namespace orra::combat;
using physics::Arrival;

void check( bool passed, const char* why ) {
	if ( !passed )
		throw std::logic_error( why );
}
Arrival sample() {
	Arrival a{};
	a.serial = 13;
	a.instance = impact::nell;
	a.site = 19;
	a.source = 23;
	a.part = anatomy::CuffL;
	a.material = physics::Material::Wood;
	a.fraction = .5f;
	a.sourceShape = { physics::Geometry::Sphere, { 1, 1, 1 } };
	a.normal = { -.6f, 0, -.8f };
	a.impulseNs = a.normal * 2.f;
	a.relativeMps = -a.normal * 3.f;
	a.dissipatedJ = 6;
	a.recipientJ = 2;
	a.slidingJ = .5;
	a.appliedToRecipient = true;
	return a;
}
void sameSolve( const Arrival& a, const Arrival& b ) {
	check( a.serial == b.serial && a.source == b.source && a.instance == b.instance && a.site == b.site &&
			   a.part == b.part && a.material == b.material && a.fraction == b.fraction && a.cause == b.cause &&
			   a.appliedToRecipient == b.appliedToRecipient && a.dissipatedJ == b.dissipatedJ &&
			   a.slidingJ == b.slidingJ && a.recipientJ == b.recipientJ && simd_all( a.normal == b.normal ) &&
			   simd_all( a.impulseNs == b.impulseNs ) && simd_all( a.relativeMps == b.relativeMps ) &&
			   simd_all( a.sourceCentreCm == b.sourceCentreCm ) &&
			   simd_all( a.sourceRotation == b.sourceRotation ),
		   "A geometric fit changed the solve" );
}

// A moving stretched surface with two coincident material charts, a
// farther overlapping chart, and a singular bind chart. No gameplay tick.
void selection() {
	StrikingSkin mesh;
	constexpr V3 corners[]{ { -3, -3, 0 }, { 3, -3, 0 }, { 0, 3, 0 } };
	constexpr uint32_t first[]{ 27, 6, 3, 0 };
	for ( unsigned j = 0; j < 4; ++j ) {
		const auto offset = uint32_t( mesh.size() );
		for ( V3 p : corners ) {
			Vertex v{};
			if ( j == 3 )
				p.y = 0;
			v.p = simd_make_float4( p + V3{ 10.f * j, 0, 0 }, 1.f );
			mesh.points.push_back( v );
		}
		mesh.faces.push_back( { { offset, offset + 1, offset + 2 }, first[j] } );
	}
	mesh.index.fit( mesh.faces, mesh );
	int scans = 0, posed = 0;
	const auto bounds = [&]( const SurfaceIndex::Cluster& ) {
		++scans;
		MovingBounds b;
		b.from = { { -6, -3, -2 }, { 6, 3, -1.5f } };
		b.to = { { -6, -3, 2 }, { 6, 3, 2.5f } };
		return b;
	};
	const auto vertex = [&]( uint32_t id ) {
		++posed;
		V3 p = corners[id % 3];
		p.x *= 2;
		if ( id / 3 == 2 )
			p.z = .5f;
		return VertexMotion{ p - V3{ 0, 0, 2 }, p + V3{ 0, 0, 2 } };
	};
	auto fit = [&]( const Arrival& a, uint32_t only = UINT32_MAX ) {
		return fitArrivalSurface( a, mesh, 0, bounds, vertex,
								  [&]( const auto& f ) { return only == UINT32_MAX || f.first == only; } );
	};
	const auto a = sample();
	auto hit = fit( a );
	sameSolve( a, hit );
	check( !a.chart && hit.chart && simd_length( hit.worldCm ) < 1.e-6f &&
			   simd_distance( hit.bindCm, V3{ 10, 0, 0 } ) < 2.e-6f &&
			   std::abs( hit.patchAreaCm2 - std::numbers::pi ) < 1.e-6,
		   "Original corner or clipped area lost" );
	check( simd_distance( hit.bindNormal, simd_normalize( V3{ 1.2f, 0, .8f } ) ) < 1.e-6f,
		   "Outward normal treated as a tangent" );
	std::reverse( mesh.faces.begin(), mesh.faces.end() );
	mesh.index.fit( mesh.faces, mesh );
	check( simd_all( fit( a ).bindCm == hit.bindCm ), "Traversal order broke a tie" );
	check( fit( a, 27 ).chart && simd_length( fit( a, 27 ).bindCm ) < 1.e-6f && !fit( a, 0 ).chart,
		   "Rejected material or collapsed bind chart was awarded" );
	auto near = a;
	near.worldCm.z = .45f;
	const auto closer = fit( near );
	check( closer.chart && closer.worldCm.z == .5f &&
			   std::abs( closer.patchAreaCm2 - .75 * std::numbers::pi ) < 1.e-6,
		   "Original index outranked the nearer witness" );
	for ( float t : { 0.f, 1.f } ) {
		auto other = hit;
		other.fraction = t;
		posed = 0;
		const auto absent = fit( other );
		sameSolve( other, absent );
		check( !absent.chart && !posed && !absent.patchAreaCm2 && simd_all( absent.bindCm == V3{} ) &&
				   simd_all( absent.bindNormal == V3{} ) && simd_all( absent.worldCm == other.worldCm ),
			   "Separated cluster was posed or retained its previous result" );
	}
	scans = 0;
	auto invalid = a;
	invalid.serial = 0;
	check( !fit( invalid ).chart && !scans, "Empty arrival touched a pose" );
	invalid = a;
	invalid.site = 0;
	check( !fit( invalid ).chart && !scans, "Missing station touched a pose" );
	invalid = a;
	invalid.fraction = std::numeric_limits<float>::quiet_NaN();
	check( !fit( invalid ).chart && !scans, "Invalid time touched a pose" );
}

// A synthetic source descriptor placed inside an actual submitted face
// between two rig samples. This isolates mapping from Physics publication.
void loaded() {
	auto nell = std::make_shared<Nell>();
	nell->load();
	auto eyes = std::make_shared<EyeStudy>();
	eyes->baseline = nell->prepareEyes( eyes.get() );
	const auto skin = ReceivingSkin::fit( nell );
	Groom groom;
	groom.load( nell->mesh );
	City city;
	city.stream( {} );
	Cast cast;
	cast.load();
	Rig rig;
	rig.attachEyes( eyes );
	rig.attachDress( nell->dress );
	rig.attachSettings( nell->settings );
	rig.attachSurfaces( skin );
	rig.attachStrands( groom.study );
	const V2 wish{ .4f, .5f };
	rig.stepTick( wish, false, city, cast );
	const auto low = receiver( rig );
	const ArrivalPose from{ rig.position, low.gloves.facing, low.gloves.pose };
	rig.stepTick( wish, false, city, cast );
	const auto high = receiver( rig );
	const ArrivalPose to{ rig.position, high.gloves.facing, high.gloves.pose };
	const auto before = rig.digest();
	const auto posed = [&]( uint32_t id ) {
		auto sampleAt = [&]( const ArrivalPose& s ) {
			return s.rootCm + applause::local( skin->at( id, s.pose ), -s.facing );
		};
		return .5f * ( sampleAt( from ) + sampleAt( to ) );
	};
	for ( auto site : { anatomy::CuffL, anatomy::HandR } ) {
		auto a = sample();
		a.part = site;
		float radius = 0;
		V3 bind{}, outward{};
		// Half the shortest distance from a centroid to a triangle edge.
		for ( const auto& face : skin->faces ) {
			if ( face.site != site )
				continue;
			const auto* v = face.v;
			const V3 x = posed( v[0] ), y = posed( v[1] ), z = posed( v[2] );
			const V3 normal = simd_cross( y - x, z - x );
			const float longest =
				std::max( { simd_distance( x, y ), simd_distance( y, z ), simd_distance( z, x ) } );
			if ( !( longest > 0 ) )
				continue;
			const float r = simd_length( normal ) / ( 6 * longest );
			if ( !( r > radius ) )
				continue;
			radius = r;
			a.normal = -simd_normalize( normal );
			a.sourceCentreCm = a.worldCm = ( x + y + z ) / 3.f;
			const V3 p = skin->bind( v[0] ), q = skin->bind( v[1] ), s = skin->bind( v[2] );
			bind = ( p + q + s ) / 3.f;
			outward = simd_normalize( simd_cross( q - p, s - p ) );
		}
		check( radius > 0, "Missing submitted receiver region" );
		a.sourceShape.halfCm = { radius, radius, radius };
		a.impulseNs = a.normal * 2.f;
		a.relativeMps = -a.normal * 3.f;
		const auto hit = arrivalSurface( a, *skin, from, to );
		sameSolve( a, hit );
		const float area = std::numbers::pi_v<float> * radius * radius;
		check( hit.chart && std::abs( hit.patchAreaCm2 - area ) < area * 1.e-4f &&
				   simd_distance( hit.worldCm, a.worldCm ) < .001f &&
				   simd_distance( hit.bindCm, bind ) < .001f && simd_dot( hit.bindNormal, outward ) > .999f,
			   "Loaded surface lost its entry chart" );
		a.instance = 12;
		check( !arrivalSurface( a, *skin, from, to ).chart, "Different owner reached player chart" );
		a.instance = impact::nell;
		a.part = anatomy::FootL;
		check( !arrivalSurface( a, *skin, from, to ).chart, "Unfitted region borrowed a nearby face" );
	}
	check( rig.digest() == before, "Fitting advanced the rig" );
}
} // namespace
int main() {
	selection();
	loaded();
	std::puts( "Arrival selection and posed surface controls passed" );
}
