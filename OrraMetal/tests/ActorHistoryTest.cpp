#include "Game/Characters/Nell/ActorHistory.hpp"
#include <cassert>
#include <limits>
#include <type_traits>

#ifdef NDEBUG
#error ActorHistoryTest requires assertions.
#endif

namespace {
using namespace orra;
static_assert( std::is_trivially_copyable_v<ActorHistory> );
static_assert( sizeof( ActorHistory ) <= 5 * 1024 );

// Use exact quarter turns so the independent point checks have no trig error.
M4 pose( float x, float y, bool turned = false ) {
	M4 model = matrix_identity_float4x4;
	if ( turned ) {
		model.columns[0] = V4{ 0, 1, 0, 0 };
		model.columns[1] = V4{ -1, 0, 0, 0 };
	}
	model.columns[3] = V4{ x, y, 0, 1 };
	return model;
}

void expect( ActorHistory::Previous sample, bool valid, M4 model ) {
	assert( sample.valid == valid );
	for ( int i = 0; i < 4; ++i )
		assert( simd_all( sample.model.columns[i] == model.columns[i] ) );
}

void renderedOrder() {
	ActorHistory history;
	// Two copies of one model and an apparition in a separate mesh with
	// the same index range. The figures are reordered on the next draw.
	const auto left = pose( 16, -107 ), right = pose( 16, 107 );
	const auto first = pose( 1260, 25 ), next = pose( -1240, 25, true );
	M4 live = first;
	history.begin( false );
	expect( history.record( 11, 0, 6, left ), false, left );
	expect( history.record( 12, 0, 6, right ), false, right );
	expect( history.record( 240006, 0, 6, live ), false, first );
	history.commit();

	// Mutate the same source matrix on an intermediate simulation tick.
	// Abandon that encoding before submission and step again.
	live = pose( 1259, 25 );
	history.begin( true );
	expect( history.record( 240006, 0, 6, live ), false, live );
	live = next;
	history.begin( false );
	const auto prior = history.record( 240006, 0, 6, live );
	expect( prior, true, first );
	expect( history.record( 12, 0, 6, pose( -2484, 107 ) ), true, right );
	expect( history.record( 11, 0, 6, pose( -2484, -107 ) ), true, left );
	history.commit();

	// Origin advanced +2500 cm. Local point (30, 4) rotated to (-4, 30).
	// Converting each result from its own origin must recover (-34, 26).
	const V4 point{ 30, 4, 80, 1 };
	const V4 movement = simd_mul( next, point ) + V4{ 2500, 0, 0, 0 } - simd_mul( prior.model, point );
	assert( simd_all( movement == V4{ -34, 26, 0, 0 } ) );
	history.begin( false );
	expect( history.record( 240006, 0, 6, next ), true, next );
	history.commit();
}

void discontinuities() {
	ActorHistory history;
	auto draw = [&]( bool cut, uint32_t instance, uint32_t start, uint32_t count, M4 model ) {
		history.begin( cut );
		auto sample = history.record( instance, start, count, model );
		history.commit();
		return sample;
	};
	const auto a = pose( 7, 4 ), b = pose( 8, 3, true );
	expect( draw( false, 1, 0, 6, a ), false, a );
	expect( draw( true, 1, 0, 6, b ), false, b );
	expect( draw( false, 1, 0, 6, a ), true, b );
	expect( draw( false, 1, 6, 6, b ), false, b );
	expect( draw( false, 1, 6, 3, a ), false, a );
	expect( draw( false, 2, 6, 3, b ), false, b );
	history.begin( false );
	history.commit();
	expect( draw( false, 2, 6, 3, a ), false, a );
}

template <class Error, class Action> void rejects( Action action ) {
	try {
		action();
	} catch ( const Error& ) {
		return;
	}
	assert( false );
}

void articulation() {
	ActorHistory history;
	history.begin( false );
	auto model = pose( 1, 2 );
	auto a = history.record( 58, 0, 6, model, .24f, .037f );
	assert( !a.valid && a.phase == .24f );
	history.commit();
	history.begin( false );
	history.record( 58, 0, 6, model, .54f, .22f ); // aborted draw
	history.begin( false );
	auto b = history.record( 58, 0, 6, model, .65f );
	assert( b.valid && b.phase == .24f && b.departure == .037f );
	history.commit();
	history.begin( true );
	auto c = history.record( 58, 0, 6, model, 1.65f );
	assert( !c.valid && c.phase == 1.65f );
	history.commit();
	history.begin( false );
	rejects<std::invalid_argument>( [&] { history.record( 58, 0, 6, model, NAN ); } );
	history.begin( false );
	rejects<std::invalid_argument>( [&] { history.record( 58, 0, 6, model, .35f, NAN ); } );
	history.begin( true );
	history.record( 101, 0, 6, model, 0, .28f );
	history.record( 222, 0, 6, model, 0, .31f );
	history.commit();
	history.begin( false );
	assert( history.record( 222, 0, 6, model, 0, .05f ).departure == .31f );
	assert( history.record( 103, 0, 6, model ).departure == 0 );
	assert( history.record( 101, 0, 6, model, 0, .13f ).departure == .28f );
	rejects<std::length_error>( [&] { history.record( 7, 0, 6, model, 0, .41f ); } );
	history.begin( false );
	assert( history.record( 222, 0, 6, model, 0, 0 ).departure == .31f );
	history.commit();
}
void secondaryHistory() {
	ActorHistory history;
	const M4 world = pose( 0, 0 );
	applause::Aim first, other;
	first.motion.wrist = { -127, -3, 49, 83 };
	other.motion.wrist = { 1, 0, -14, -113 };
	first.motion.seam = { -127, 127, -119, 26, 90, -21, -1, 1, 2, -17 };
	other.motion.seam = { 126, 127, 127, 0, -127, 0, -127, 55, 1, 9 };
	for ( size_t i = 0; i < first.sheet.size(); ++i )
		first.sheet[i] = uint8_t( i * 7 + 19 );
	history.begin( false );
	history.record( 30, 0, 6, world, .4f, 0.f, &first );
	history.record( 14, 0, 6, world, .8f, .07f, &other );
	history.commit();
	history.begin( false );
	const auto b = history.record( 14, 0, 6, world, .9f, .11f, &first );
	const auto a = history.record( 30, 0, 6, world, .5f, 0.f, &other );
	assert( a.valid && b.valid );
	assert( a.aim.sheet == first.sheet && b.aim.sheet == other.sheet );
	assert( a.aim.motion.wrist == first.motion.wrist && b.aim.motion.wrist == other.motion.wrist );
	assert( a.aim.motion.seam == first.motion.seam && b.aim.motion.seam == other.motion.seam );
	for ( auto sample : { a.aim, b.aim } ) {
		const auto palette = applause::articulate( sample );
		for ( int i = 0; i < 10; ++i )
			assert( std::abs( 127.f * repairComponent( palette, i ) - float( sample.motion.seam[i] ) ) <
					1.e-4f );
	}
	history.commit();
	history.begin( true );
	const auto clear = history.record( 30, 0, 6, world );
	assert( !clear.valid && clear.aim.motion.seam == applause::SoftMotion{}.seam );
	history.commit();
}
void loads() {
	ActorHistory history;
	BodyLoad load{};
	load.impairment = { 0, .9f, .27f, .35f };
	load.loss = { .01f, 0, .3f, 1 };
	auto root = pose( 147, -700, true );
	root.columns[3].z = -57;
	history.begin( false );
	history.record( 32, 0, 6, root, 0, 0, nullptr, load );
	history.commit();
	history.begin( false );
	const auto prior = history.record( 32, 0, 6, pose( 1, 2 ) );
	expect( prior, true, root );
	assert( simd_all( prior.load.impairment == load.impairment ) );
	assert( simd_all( prior.load.loss == load.loss ) );
	root.columns[1].z = .2f;
	history.begin( false );
	rejects<std::invalid_argument>( [&] { history.record( 7, 0, 6, root ); } );
	for ( int i = 0; i < 2; ++i ) {
		history.begin( false );
		if ( i )
			load.loss.y = NAN;
		else
			load.impairment.w = NAN;
		rejects<std::invalid_argument>( [&] { history.record( 7, 0, 6, pose( 0, 0 ), 0, 0, nullptr, load ); } );
		load = {};
	}
}
void parked() {
	ActorHistory history;
	BodyLoad load{};
	history.begin( false );
	for ( unsigned i = 1; i <= 10; ++i ) {
		load.loss.y = .03f * i;
		history.record( i, 0, 6, pose( 3, 7 ), 0, 0, nullptr, load );
	}
	history.commit();
	history.begin( false );
	for ( unsigned i = 10; i > 0; --i ) {
		const auto old = history.record( i, 0, 6, pose( 4, 7 ), 0, 0, nullptr, load );
		assert( old.valid && old.load.loss.y == .03f * i );
	}
	rejects<std::length_error>( [&] { history.record( 11, 0, 6, pose( 1, 1 ), 0, 0, nullptr, load ); } );
}
void limits() {
	ActorHistory history;
	const M4 a = pose( 0, 0 );
	rejects<std::logic_error>( [&] { history.record( 1, 0, 3, a ); } );
	history.begin( false );
	for ( uint32_t i = 1; i <= ActorHistory::capacity; ++i )
		expect( history.record( i, 0, 3, pose( i, 1 ) ), false, pose( i, 1 ) );
	history.commit();
	rejects<std::logic_error>( [&] { history.commit(); } );
	history.begin( false );
	for ( uint32_t i = ActorHistory::capacity; i > 0; --i )
		expect( history.record( i, 0, 3, a ), true, pose( i, 1 ) );
	rejects<std::length_error>( [&] { history.record( ActorHistory::capacity + 1, 0, 3, a ); } );
	rejects<std::logic_error>( [&] { history.commit(); } );
	history.begin( false );
	expect( history.record( 1, 0, 3, a ), true, pose( 1, 1 ) );
	rejects<std::invalid_argument>( [&] { history.record( 1, 3, 6, a ); } );
	rejects<std::logic_error>( [&] { history.commit(); } );
	history.begin( false );
	rejects<std::invalid_argument>( [&] { history.record( 0, 0, 3, a ); } );
	history.begin( false );
	rejects<std::invalid_argument>( [&] { history.record( 1, 0, 0, a ); } );
	history.begin( false );
	rejects<std::invalid_argument>( [&] { history.record( 1, 0, 4, a ); } );
	M4 bad = a;
	bad.columns[2].y = std::numeric_limits<float>::quiet_NaN();
	history.begin( false );
	rejects<std::invalid_argument>( [&] { history.record( 1, 0, 3, bad ); } );
}
} // namespace

int main() {
	renderedOrder();
	discontinuities();
	articulation();
	secondaryHistory();
	loads();
	parked();
	limits();
}
