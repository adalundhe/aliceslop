// Check the contact chart against the loaded character, including the
// render splits. A position shortcut is only valid on a single rigid link.
#include "Game/Characters/Nell/Nell.hpp"
#include "Game/Combat/ReceivingSkin.hpp"
#include <cstdio>
#include <memory>
#include <stdexcept>

namespace {
using namespace orra;
using namespace orra::combat;
void require( bool ok, const char* reason ) {
	if ( !ok )
		throw std::runtime_error( reason );
}

void check() {
	auto hero = std::make_shared<Nell>();
	hero->load();
	EyeStudy eyes;
	eyes.baseline = hero->prepareEyes( &eyes );
	const auto& hands = hero->hands;
	auto& vertex = hero->mesh.vertices.at( hands.first );
	auto& material = vertex.p;
	const float original = material.w;
	for ( float invalid : { -.5f, 5.25f, 256.f } ) {
		material.w = invalid;
		bool refused = false;
		try {
			(void)ReceivingSkin::fit( hero );
		} catch ( const std::invalid_argument& ) {
			refused = true;
		}
		require( refused, "Malformed material turned into a valid contact surface" );
	}
	material.w = original;
	const auto skin = ReceivingSkin::fit( hero );
	ReceivingPose sample{};
	for ( int side : { 0, 1 } ) {
		auto& hand = sample.hands.side[side];
		for ( int j = 0; j < 21; ++j ) {
			const float arm = ( side ? 1.f : -1.f ) * ( j + 1 );
			hand.bone[j] = { simd_quaternion( .027f * arm, V3{ 0, 0, 1 } ).vector, V4{ 0.f, 0.f, arm, 0.f } };
		}
		for ( auto& gain : hand.gain )
			gain = V4{ .2f, .91f, .4f, .57f };
	}

	unsigned pads[2][2]{}, plates[2][2]{};
	unsigned fixed = 0, split = 0, blended = 0, shaped = 0, scalp = 0;
	for ( uint32_t i = 0; i < skin->size(); ++i ) {
		const auto src = skin->source( i );
		const auto& v = hero->mesh.vertices.at( src );
		require( v.p.w == float( skin->material( i ) ), "Material remap" );
		const auto joint = skin->fixedHandLink( i );
		if ( src < hands.first ) {
			require( joint < 0, "Hand shortcut on non-hand site" );
			scalp += skin->site( i ) == anatomy::Head && skin->material( i ) == 11 && v.p.y < -4.f &&
					 v.p.x > 1.4f && v.p.x < 8.f && v.p.z > 149.5f && v.p.z < 160.5f;
			continue;
		}
		const auto k = src - hands.first;
		const auto& binding = hands.bind.at( k );
		if ( binding.count || ( binding.a != binding.b && binding.weight && binding.weight != UINT16_MAX ) ) {
			shaped += binding.count != 0;
			blended += binding.count == 0;
			require( joint < 0, "Blended or corrected site collapsed onto one joint" );
		}
		if ( joint < 0 )
			continue;
		const int side = v.uv.w == 2.f;
		require( joint < 21, "Invalid hand link" );
		auto direct = handPoint( sample.hands.side[side].bone[joint], v.p.xyz );
		require( simd_distance( direct, skin->at( i, sample ) ) < .0001f, "Rigid point detached" );
		++fixed;
		split += k >= hands.skin.size();
		if ( joint == 7 || joint == 11 ) {
			pads[side][joint == 11] += v.p.w == 5.f;
			plates[side][joint == 11] += v.p.w == 9.f;
		}
	}
	for ( int side : { 0, 1 } )
		for ( int d : { 0, 1 } )
			require( pads[side][d] && plates[side][d], "Missing finger pad or plate" );
	require( fixed && split && blended && shaped && scalp, "Unexercised skin paths" );
	std::printf( "Rigid %u including %u render splits, blended %u, corrected %u, temple %u\n", fixed, split,
				 blended, shaped, scalp );
}
} // namespace

int main() {
	try {
		check();
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "%s\n", e.what() );
		return 1;
	}
}
