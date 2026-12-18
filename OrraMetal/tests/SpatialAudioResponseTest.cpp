#include "Engine/Audio/SpatialAudioEngine.hpp"
#include <array>
#include <cmath>
#include <cstdio>

using namespace engine::audio;

namespace {
float pole( float hz, float decay ) {
	ModalProfile profile{};
	profile.modes[0] = { hz, -kAudioPi * hz / ( 48000.f * std::log( decay ) ), 1.f };
	ModalBank8 bank;
	bank.excite( profile, 48000, 1, 1, 1 );
	return std::sqrt( -bank.c2[0] );
}
int firstReturn( float delayMs, float wet, int rate ) {
	HadamardFdnReverb room;
	RoomAcoustics acoustics;
	acoustics.preDelayMs = delayMs;
	acoustics.wetSendGain = wet;
	room.configure( acoustics, float( rate ) );
	for ( int i = 0; i < rate / 4; ++i ) {
		float left = 0, right = 0;
		room.processSample( i == 0 ? 1.f : 0.f, 0.f, left, right );
		if ( left != 0 || right != 0 )
			return i;
	}
	return -1;
}
// A mode crossing the audible floor must retire at the same sample in
// the 60 Hz movie pass and in an asynchronously divided device buffer.
std::array<float, 2 * 12000> ring( uint32_t block ) {
	SpatialAudioEngineConfig config;
	config.defaultReverbWetMix = 0;
	SpatialAudioEngine mixer( config );
	ModalProfile bell{};
	bell.modes[0] = { 220.f, 8.f, .07f };
	std::array<float, 2 * 12000> samples{};
	if ( !mixer.playModalImpact( bell, {} ) )
		return samples;
	for ( uint32_t start = 0; start < 12000; start += block )
		mixer.renderBlock( samples.data() + 2 * start, std::min( block, 12000u - start ), 48000 );
	return samples;
}
}
int main() {
	bool ok = true;
	for ( float decay : { .9988f, .999976f, .999982f } ) {
		const float actual = pole( 146.83f, decay );
		std::printf( "Authored pole %.8f got %.8f\n", decay, actual );
		ok &= std::abs( actual - decay ) < 2.e-7f;
	}
	for ( int rate : { 48000, 192000 } ) {
		const int dry = firstReturn( 0, 1, rate );
		const int shifted = firstReturn( 100, 1, rate );
		const int muted = firstReturn( 8, 0, rate );
		std::printf( "%d Hz first return %d, +100 ms %d, muted %d\n", rate, dry, shifted, muted );
		ok &= dry > 0 && shifted == dry + rate / 10 && muted == -1;
	}
	const auto film = ring( 800 ), live = ring( 37 );
	const auto diff = std::mismatch( film.begin(), film.end(), live.begin() );
	std::printf( "First differing stereo frame %zu / 12000\n", size_t( diff.first - film.begin() ) / 2 );
	ok &= film[40] != 0.f && film == live;
	return ok ? 0 : 1;
}
