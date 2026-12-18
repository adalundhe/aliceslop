#include "Game/Characters/Nell/HandReceiver.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <cassert>
#include <cstdio>

using namespace orra;
using namespace orra::impact;
namespace {
Receiver hand( V3 p, float x, bool contact ) {
	Receiver r{};
	r.action = { combat::Command::Cut, 4, contact };
	r.frame[anatomy::bone( anatomy::Carried )] = matrix_identity_float4x4;
	for ( unsigned j = 0; j <= combat::spans; ++j ) {
		const auto u = float( j ) / combat::spans;
		r.gloves.body.put( applause::Receipt::Edging, p + V3{ x, 66 * ( u - .5f ), 0 }, combat::tipRadiusCm,
						   anatomy::Carried );
	}
	return r;
}
void dropped() {
	Exchange x;
	Actor actor{};
	actor.instance = 34;
	x.select( actor.instance );
	HandReceiver handReceiver;
	auto r = hand( V3{}, 0, true );
	r.gloves.posed = true;
	x.begin( r, {}, SimulationTick );
	x.begin( r, {}, SimulationTick );
	bool rejected = false;
	try {
		handReceiver.advance( x, r, actor, .45f, false, {} );
	} catch ( const std::logic_error& ) {
		rejected = true;
	}
	assert( rejected && x.returns().empty() );
}
void one( int n, bool second, float yaw ) {
	Exchange x;
	HandReceiver receiver;
	applause::ContactSkin samples;
	for ( int k = 0; k < 2; ++k ) {
		Vertex v{};
		v.p = simd_make_float4( applause::palm( k ), 39.f );
		v.n = V4{ 1, 0, 0, .32 };
		v.uv = V4{ 0, 200.f + 5 * k, 0, 1.f + k };
		samples.samples[k].push_back( v );
	}
	auto& target = samples.samples[n][0];
	Actor actor{};
	actor.instance = 34;
	actor.pos = V3{ 41, 72, 13 };
	actor.yaw = yaw;
	constexpr float phase = .53f;
	const applause::ContactSkin::Palm pose{ applause::flight( n, phase, second, actor.aim ),
											applause::articulate( actor.aim ), actor.load };
	const auto p = actor.pos + applause::local( pose.at( target, n ), -yaw );
	x.select( actor.instance );
	for ( float u : { -12.f, -10.f, -8.f, 8.f } ) {
		const auto r = hand( p, u, u > 0 );
		x.begin( r, V3{}, SimulationTick );
		receiver.advance( x, r, actor, phase, second, samples );
	}
	assert( x.returns().size() == 1 );
	const auto& h = x.returns().begin()->hit;
	assert( h.source == nell && h.recipient == 34 && h.stroke == 4 && h.site.part == applause::part( target ) );
	assert( simd_distance( h.site.bindCm, target.p.xyz ) < .001f );
	assert( std::abs( h.contact.pointCm.y - p.y ) < .01f );
	assert( h.contact.velocityMps.x > 0 && h.contact.accelerationMps2.x > 0 );
	std::printf( "Hand %d yaw %.2f contact %.3f site %u\n", n, yaw, h.contact.fraction, h.site.part );
}
} // namespace
int main() {
	dropped();
	one( 0, false, 0 );
	one( 1, false, -1.7f );
	one( 0, true, 1.41f );
	one( 1, true, 2.9f );
}
