#include "Game/Physics/CarrierHistory.hpp"
#include "Game/Physics/RunoffHistory.hpp"
#include "Resources/Generated/Matter.hpp"
#include <cstdio>
using namespace orra;
using namespace orra::physics;
namespace {
void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::runtime_error( why );
}
field::Observer observe( V3 eye, V3 origin ) {
	M4 clip = matrix_identity_float4x4;
	clip.columns[0] = V4{ .95f, 0, 0, 0 };
	clip.columns[1] = V4{ 0, 1.69f, 0, 0 };
	clip.columns[2] = V4{ 0, 0, 0, 1 };
	clip.columns[3] = V4{ 0, 0, 2, 0 } - simd_mul( clip, simd_make_float4( eye, 0.f ) );
	return { origin, eye, clip, false };
}
void startOfMotion() {
	field::CarrierHistory history;
	std::array<FieldBatch, 1> out{};
	auto view = observe( {}, {} );
	impact::Carrier source{
		7,	  84, { 0, 0, 380 }, { 9.5f, 0, 0 }, 18, .65f, resources::Matter::all[0].uuid, { .68f, .4f, 1.70f },
		65.f, 0 };
	auto sample = [&]() -> const FieldBatch& {
		check( history.write( std::span( &source, 1 ), view, out ) == 1, "Visible travel dropped" );
		return out[0];
	};
	const auto launch = sample();
	check( launch.prior.w < 0 && launch.grain.w == 0 && launch.sweep.w == 0, "Velocity before free travel" );
	const float dt = 1.f / 60;
	source.ageSeconds += dt;
	source.trajectoryAgeSeconds = .002f;
	source.worldCm.x += 1.9f;
	const auto paired = sample();
	check( paired.prior.w > 0 && simd_all( paired.prior.xyz == launch.centre.xyz ) &&
			   std::abs( paired.sweep.w - fall::sample.sampleSeconds / dt ) < 2.e-6f &&
			   std::abs( paired.sweep.x * paired.grain.w - 1.9f ) < 1.e-5f,
		   "Measured motion replaced by extrapolation" );
	auto stationary = sample();
	check( stationary.sweep.w == 0 && stationary.grain.w == source.trajectoryAgeSeconds,
		   "Repeated sample lost the segment cap" );
	source.worldCm.x += 10000;
	check( !history.write( std::span( &source, 1 ), view, out ), "Remote motion visible" );
	source.worldCm.x -= 10000;
	const auto reentry = sample();
	check( reentry.prior.w < 0 && reentry.sweep.w == 0 && reentry.grain.w == source.trajectoryAgeSeconds,
		   "Re-entry extrapolated before release" );
	view.cut = true;
	source.trajectoryAgeSeconds = .1f;
	auto cut = sample();
	check( cut.prior.w < 0 && cut.grain.w == fall::sample.sampleSeconds, "History cut lost mature exposure" );
	for ( float age : { -1.f, 1.f, NAN } ) {
		source.trajectoryAgeSeconds = age;
		bool invalid = false;
		try {
			sample();
		} catch ( const std::invalid_argument& ) {
			invalid = true;
		}
		check( invalid, "Discontinuous or unbounded motion age" );
	}
	std::printf( "Source exposure at 950 cm/s, first %.5g cm, partial %.5g cm, mature %.5g cm\n",
				 launch.sweep.x * launch.grain.w, reentry.sweep.x * reentry.grain.w,
				 cut.sweep.x * cut.grain.w );
}
void carriers() {
	field::CarrierHistory h;
	const auto id = resources::Matter::all[0].uuid;
	std::array<impact::Carrier, field::CarrierHistory::capacity> a{};
	std::array<FieldBatch, field::CarrierHistory::capacity> b{};
	for ( unsigned i = 0; i < a.size(); ++i )
		a[i] = { i + 1, 84, { float( i / 3 ) - 17, 0, 380 }, { 1, 0, 0 }, 5, .11f, id, { .67f, .4f, 1.6f },
				 29.f };
	auto eye = observe( {}, {} );
	check( h.write( a, eye, b ) == a.size(), "Moving lights lost" );
	auto cold = b;
	for ( auto& x : b ) {
		check( x.kind == 10 && x.volume == 4 && x.prior.w < 0 && simd_all( x.limits.xyz == a[0].emittedRGB ),
			   "Emission material" );
		check( std::abs( x.grain.y * x.lanes - 29.f ) < .00001f, "Emission double coverage" );
	}
	std::reverse( a.begin(), a.end() );
	const V3 d = { -5000, 2500, 0 };
	eye = observe( -d, d );
	for ( auto& x : a ) {
		x.worldCm.x += 8;
		x.ageSeconds += .08f;
	}
	a[1].owner = 85;
	a[2].ageSeconds = .03f;
	a[4].material = resources::Matter::all[1].uuid;
	check( h.write( a, eye, b ) == a.size(), "Rebased in-frustum field culled" );
	for ( unsigned i = 0; i < a.size(); ++i ) {
		const auto& prev = cold[a.size() - 1 - i];
		check( ( b[i].prior.w < 0 ) == ( i == 1 || i == 2 || i == 4 ), "Ownership, age or UUID discontinuity" );
		if ( b[i].prior.w > 0 )
			check( simd_all( b[i].prior.xyz == prev.centre.xyz ) &&
					   simd_all( b[i].centre.xyz == a[i].worldCm - d ) && b[i].seed == prev.seed,
				   "History paired by slot rather than ID" );
	}
	eye.cut = true;
	check( h.write( a, eye, b ) == a.size() && b[0].prior.w < 0, "Moving light cut" );
	eye.cut = false;
	check( !h.write( {}, eye, b ) && h.write( a, eye, b ) == a.size() && b[0].prior.w < 0,
		   "Stale emission resumed" );
	bool rejected = false;
	a[3].material = {};
	try {
		h.write( a, eye, b );
	} catch ( const std::invalid_argument& ) {
		rejected = true;
	}
	check( rejected, "Anonymous material" );
	rejected = false;
	a[3] = a[0];
	try {
		h.write( a, eye, b );
	} catch ( const std::invalid_argument& ) {
		rejected = true;
	}
	check( rejected, "Double publication" );
}
void runoff() {
	field::RunoffHistory history;
	roof::Parcel q;
	q.id = 1;
	q.seed = 42;
	q.ageS = .13;
	q.source = 32;
	q.serial = 7;
	q.radiusCm = .2;
	q.volumeM3 = .0001;
	q.durationS = 1.f / 15;
	q.phase = roof::Phase::Thread;
	q.centreCm = { 32, 42, 500 };
	q.trailCm = { 0, 22, 14 };
	FieldBatch b{};
	auto submit = [&]( const field::Observer& obs ) {
		return history.write( { &q, 1 }, {}, obs, { &b, 1 } ) == 1;
	};
	check( submit( observe( {}, {} ) ) && b.prior.w < 0 && b.kind == 1 && b.volume == 3 && b.lanes == 32,
		   "Unresolved roof thread" );
	auto prev = b;
	q.centreCm.x += 2;
	q.ageS += .13;
	q.trailCm = { 1, 22, 17 };
	const V3 delta = { -2500, 5000, 0 };
	check( submit( observe( -delta, delta ) ) && b.prior.w > 0 && simd_all( b.prior.xyz == prev.centre.xyz ) &&
			   simd_all( b.sweep.xyz == prev.limits.xyz ) && simd_all( b.limits.xyz == q.trailCm ) &&
			   simd_all( b.centre.xyz == q.centreCm - delta ),
		   "Roof phase history" );
	q.phase = roof::Phase::Bead;
	q.trailCm = {};
	check( submit( observe( {}, {} ) ) && b.prior.w < 0 && b.lanes == 1 && b.volume == 2,
		   "Single bead paired with a stream" );
	q.serial++;
	check( submit( observe( {}, {} ) ) && b.prior.w < 0, "Reused world ID paired across reset" );
}
} // namespace
int main() {
	startOfMotion();
	carriers();
	runoff();
	std::puts( "128 moving sources, trail continuity, rebase, reordering, cut, removal, stale owner and UUID "
			   "controls passed" );
}
