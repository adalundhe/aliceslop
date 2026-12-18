#include <metal_stdlib>
#include "OceanSpectrumCoupler.h"

using namespace metal;
using namespace engine::physics::fluids::frontier;
using namespace engine::physics::fluids::frontier::detail;

// ===========================================================================
// Multi-Cascade JONSWAP / Tessendorf 40-Core Metal GPU Radix-2 Stockham 2D FFT
// & Depth-Aware SWE Shoreline Breaking Coupler
// ===========================================================================

inline float2 oceanCmul( float2 a, float2 b ) {
	return float2( a.x * b.x - a.y * b.y, a.x * b.y + a.y * b.x );
}

inline float2 oceanPackHermitianPair( float2 A, float2 B ) {
	// Z = A + i * B -> IFFT(Z) = a(x) + i * b(x) for real spatial fields a, b!
	return float2( A.x - B.y, A.y + B.x );
}

inline uint32_t oceanPcgHash( uint32_t v ) {
	uint32_t state = v * 747796405u + 2891336453u;
	uint32_t word = ( ( state >> ( ( state >> 28u ) + 4u ) ) ^ state ) * 277803737u;
	return ( word >> 22u ) ^ word;
}

inline float2 oceanGaussianPair( uint32_t ix, uint32_t iy, uint32_t seed ) {
	const uint32_t h0 = oceanPcgHash( ix * 1973u ^ iy * 9277u ^ seed * 26699u ^ 0xA511E9B3u );
	const uint32_t h1 = oceanPcgHash( h0 ^ 0x63D83595u );
	const float u1 = max( 1.e-6f, float( h0 & 0x00FFFFFFu ) / 16777216.f );
	const float u2 = float( h1 & 0x00FFFFFFu ) / 16777216.f;
	const float r = sqrt( -2.f * log( u1 ) );
	const float ang = kOceanTwoPi * u2;
	return float2( r * cos( ang ), r * sin( ang ) );
}

// ===========================================================================
// Pass 0: Initialize JONSWAP + TMA Directional Spectrum h0(k) & omega(k)
// ===========================================================================
kernel void oceanInitJonswapSpectrum( device float4* h0Spectrum [[buffer( 0 )]],
									  constant OceanSpectrumParams& p [[buffer( 1 )]],
									  uint2 tid [[thread_position_in_grid]] ) {
	const uint32_t N = p.fftDim;
	if ( tid.x >= N || tid.y >= N )
		return;
	const uint32_t idx = tid.y * N + tid.x;
	const uint32_t halfN = N >> 1u;

	// Standard DFT wavevector indexing; zero exact Nyquist border for strict Hermitian symmetry.
	if ( ( tid.x == 0u && tid.y == 0u ) || tid.x == halfN || tid.y == halfN ) {
		h0Spectrum[idx] = float4( 0.f );
		return;
	}

	const int m = ( tid.x < halfN ) ? int( tid.x ) : int( tid.x ) - int( N );
	const int n = ( tid.y < halfN ) ? int( tid.y ) : int( tid.y ) - int( N );
	const float dk = kOceanTwoPi / max( 1.e-3f, p.patchSizeM );
	const float kx = float( m ) * dk;
	const float ky = float( n ) * dk;
	const float k = sqrt( kx * kx + ky * ky );

	// Finite-depth gravity-capillary dispersion relation omega(k) & group velocity dOmega/dk.
	const float g = kOceanGravityMps2;
	const float kh = min( k * p.refWaterDepthM, 20.f );
	const float th = tanh( kh );
	const float sech2 = max( 0.f, 1.f - th * th );
	const float capCoeff = kOceanCapillaryTensionNpm / kOceanSeawaterDensityKgM3;
	const float capTerm = capCoeff * k * k * k;
	const float omega = sqrt( max( 1.e-8f, g * k * th + capTerm ) );
	const float dOmegaDk = ( g * ( th + kh * sech2 ) + 3.f * capCoeff * k * k ) / max( 1.e-6f, 2.f * omega );

	// Non-overlapping cascade band filter with smooth cosine transition around [kMinCutRadM, kMaxCutRadM].
	float bandMask = 1.f;
	if ( p.kMinCutRadM > 0.001f )
		bandMask *= smoothstep( p.kMinCutRadM * 0.85f, p.kMinCutRadM * 1.15f, k );
	if ( p.kMaxCutRadM < 5.e4f )
		bandMask *= ( 1.f - smoothstep( p.kMaxCutRadM * 0.85f, p.kMaxCutRadM * 1.15f, k ) );
	if ( bandMask <= 1.e-5f ) {
		h0Spectrum[idx] = float4( 0.f, 0.f, omega, k );
		return;
	}

	// JONSWAP 1D frequency spectrum (Hasselmann et al. 1973).
	const float u10 = max( 0.5f, p.windSpeedMps );
	const float fetch = max( 500.f, p.fetchM );
	const float fTilde = max( 100.f, ( g * fetch ) / ( u10 * u10 ) );
	const float alphaP = 0.076f * pow( fTilde, -0.22f );
	const float omegaP = 22.f * pow( ( g * g ) / ( u10 * fetch ), 1.f / 3.f );
	const float sigma = ( omega <= omegaP ) ? 0.07f : 0.09f;
	const float dW = ( omega - omegaP ) / max( 1.e-5f, sigma * omegaP );
	const float peakEnhance = pow( max( 1.f, p.jonswapGamma ), exp( -0.5f * dW * dW ) );
	const float omega5 = omega * omega * omega * omega * omega;
	const float wpRatio = omegaP / max( 1.e-5f, omega );
	const float wp4 = ( wpRatio * wpRatio ) * ( wpRatio * wpRatio );
	const float sJonswap = ( alphaP * g * g / max( 1.e-8f, omega5 ) ) * exp( -1.25f * wp4 ) * peakEnhance;

	// TMA finite-depth correction factor Phi(omega_h) (Bouws et al. 1985).
	const float omegaH = omega * sqrt( p.refWaterDepthM / g );
	float tmaPhi = 1.f;
	if ( omegaH <= 1.f ) {
		tmaPhi = 0.5f * omegaH * omegaH;
	} else if ( omegaH < 2.f ) {
		const float t = 2.f - omegaH;
		tmaPhi = 1.f - 0.5f * t * t;
	}

	// Hasselmann directional spreading D(theta) ~ cos^(2s)((theta - theta_wind)/2).
	const float theta = atan2( ky, kx );
	const float dTheta = theta - p.windDirRad;
	const float cHalf = abs( cos( 0.5f * dTheta ) );
	const float sExp = max( 0.5f, p.swellAlignment );
	const float normInv = 0.5f * sqrt( ( sExp + 0.25f ) / kOceanPi );
	float dirSpread = pow( max( 1.e-6f, cHalf ), 2.f * sExp ) * normInv;
	// Optional directional attenuation of counter-wind components.
	if ( cos( dTheta ) < 0.f )
		dirSpread *= ( 1.f - 0.85f * p.swellBias );

	// Short-wavelength viscous capillary roll-off.
	const float shortDamp = exp( -k * k * p.dampShortWavesM * p.dampShortWavesM );

	// Exact Parseval-conserving 2D wavenumber variance density S_2D(kx, ky) = S(omega) * D(theta) *
	// (dOmega/dk)/k. With H(k,t) = h0(k) e^{iwt} + conj(h0(-k)) e^{-iwt} and unnormalized IFFT, amp = 0.5 *
	// sqrt(S_2D * dk^2) yields Var(h) = sum S_2D(k) * dk^2 = integral S_JONSWAP(omega) d(omega) = (H_s / 4)^2!
	const float sK = sJonswap * tmaPhi * dirSpread * ( dOmegaDk / max( 1.e-6f, k ) ) * shortDamp * bandMask;
	const float amp = p.spectrumScale * 0.5f * sqrt( max( 0.f, sK * dk * dk ) );
	const float2 xi = oceanGaussianPair( tid.x, tid.y, p.randomSeed );
	const float2 h0 = xi * amp;

	h0Spectrum[idx] = float4( h0.x, h0.y, omega, k );
}

// ===========================================================================
// Pass 1: Time-Evolve Spectrum & Pack All 8 Real Fields into 4 Complex Channels
//   Ch 0: H(k,t) + i * Dx(k,t)      -> (h, dx)
//   Ch 1: Dy(k,t) + i * Hx(k,t)     -> (dy, dh/dx)
//   Ch 2: Hy(k,t) + i * Dxx(k,t)    -> (dh/dy, d(dx)/dx)
//   Ch 3: Dyy(k,t) + i * Dxy(k,t)   -> (d(dy)/dy, d(dy)/dx)
// ===========================================================================
kernel void oceanEvolveSpectrum( const device float4* h0Spectrum [[buffer( 0 )]],
								 device float2* fftWork [[buffer( 1 )]],
								 constant OceanSpectrumParams& p [[buffer( 2 )]],
								 uint2 tid [[thread_position_in_grid]] ) {
	const uint32_t N = p.fftDim;
	if ( tid.x >= N || tid.y >= N )
		return;
	const uint32_t mask = N - 1u;
	const uint32_t idx = tid.y * N + tid.x;
	const uint32_t negX = ( N - tid.x ) & mask;
	const uint32_t negY = ( N - tid.y ) & mask;
	const uint32_t negIdx = negY * N + negX;

	const float4 sPos = h0Spectrum[idx];
	const float4 sNeg = h0Spectrum[negIdx];
	const float omega = sPos.z;
	const float k = sPos.w;

	const float phase = omega * p.simTimeS;
	const float c = cos( phase );
	const float s = sin( phase );
	const float2 expPos = float2( c, s );
	const float2 expNeg = float2( c, -s );

	const float2 h0Pos = sPos.xy;
	const float2 h0NegConj = float2( sNeg.x, -sNeg.y );
	// Exact Hermitian-symmetric wave height spectrum H(k, t): H(-k, t) == conj(H(k, t)).
	const float2 Hk = oceanCmul( h0Pos, expPos ) + oceanCmul( h0NegConj, expNeg );

	const uint32_t halfN = N >> 1u;
	const int m = ( tid.x < halfN ) ? int( tid.x ) : int( tid.x ) - int( N );
	const int n = ( tid.y < halfN ) ? int( tid.y ) : int( tid.y ) - int( N );
	const float dk = kOceanTwoPi / max( 1.e-3f, p.patchSizeM );
	const float kx = float( m ) * dk;
	const float ky = float( n ) * dk;
	const float invK = ( k > 1.e-6f ) ? ( 1.f / k ) : 0.f;
	const float kHatX = kx * invK;
	const float kHatY = ky * invK;

	// Gerstner horizontal displacement spectra for exp(+i k.x) IFFT:
	// D_x = +i * (kx/k) * H, D_y = +i * (ky/k) * H so crests pinch (J < 1) and troughs spread (J > 1).
	const float2 Dx = float2( -Hk.y * kHatX, Hk.x * kHatX );
	const float2 Dy = float2( -Hk.y * kHatY, Hk.x * kHatY );
	// Slope spectra: +i*kx*H, +i*ky*H.
	const float2 Hx = float2( -Hk.y * kx, Hk.x * kx );
	const float2 Hy = float2( -Hk.y * ky, Hk.x * ky );
	// Horizontal displacement Jacobian spectra: (+i*kx)*Dx = -(kx*kHatX)*H, etc.
	const float2 Dxx = -Hk * ( kx * kHatX );
	const float2 Dyy = -Hk * ( ky * kHatY );
	const float2 Dxy = -Hk * ( kx * kHatY );

	const uint32_t sliceStride = N * N;
	fftWork[0u * sliceStride + idx] = oceanPackHermitianPair( Hk, Dx );
	fftWork[1u * sliceStride + idx] = oceanPackHermitianPair( Dy, Hx );
	fftWork[2u * sliceStride + idx] = oceanPackHermitianPair( Hy, Dxx );
	fftWork[3u * sliceStride + idx] = oceanPackHermitianPair( Dyy, Dxy );
}

// ===========================================================================
// Dynamic Threadgroup-SRAM Radix-2 Cooley-Tukey Stockham 1D FFT (N = 16..2048!)
// Zero hardcoded 256 cap: caller binds 2 * N * sizeof(float2) via [[threadgroup(0)]].
// ===========================================================================
inline uint32_t runStockham1dSram( threadgroup float2* sBuf, uint32_t lTid, uint32_t tpgWidth, uint32_t N,
								   uint32_t log2N, float dirSign ) {
	const uint32_t halfN = N >> 1u;
	uint32_t src = 0u;
	for ( uint32_t stage = 0u; stage < log2N; ++stage ) {
		const uint32_t dst = src ^ 1u;
		const uint32_t m = 1u << stage;
		const uint32_t srcOff = src * N;
		const uint32_t dstOff = dst * N;

		for ( uint32_t t = lTid; t < halfN; t += tpgWidth ) {
			const uint32_t j = t & ( m - 1u );
			const uint32_t k = t >> stage;
			const float angle = dirSign * ( kOceanPi * float( j ) / float( m ) );
			const float2 twiddle = float2( cos( angle ), sin( angle ) );

			const float2 a = sBuf[srcOff + t];
			const float2 b = sBuf[srcOff + t + halfN];
			const float2 wb = oceanCmul( twiddle, b );

			const uint32_t o0 = ( k << ( stage + 1u ) ) + j;
			sBuf[dstOff + o0] = a + wb;
			sBuf[dstOff + o0 + m] = a - wb;
		}

		threadgroup_barrier( mem_flags::mem_threadgroup );
		src = dst;
	}
	return src;
}

// ===========================================================================
// Pass 2: Stockham 1D FFT Over All Rows (Supports 1..N Batched Complex Slices)
// Dispatch: threadgroups = (N, channelCount, 1), threadsPerThreadgroup = (N/2, 1, 1)
// Threadgroup memory 0: 2 * N * sizeof(float2) bytes.
// ===========================================================================
kernel void oceanStockhamFftRows( const device float2* inBuf [[buffer( 0 )]],
								  device float2* outBuf [[buffer( 1 )]],
								  constant OceanSpectrumParams& p [[buffer( 2 )]],
								  threadgroup float2* sBuf [[threadgroup( 0 )]],
								  uint2 tgId [[threadgroup_position_in_grid]],
								  uint lTid [[thread_index_in_threadgroup]],
								  uint2 tpgDims [[threads_per_threadgroup]] ) {
	const uint32_t N = p.fftDim;
	const uint32_t halfN = N >> 1u;
	const uint32_t tpgWidth = max( 1u, tpgDims.x );
	if ( tgId.x >= N || tgId.y >= p.channelCount )
		return;

	const uint32_t base = tgId.y * ( N * N ) + tgId.x * N;
	for ( uint32_t t = lTid; t < halfN; t += tpgWidth ) {
		sBuf[t] = inBuf[base + t];
		sBuf[t + halfN] = inBuf[base + t + halfN];
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint32_t finalOff = runStockham1dSram( sBuf, lTid, tpgWidth, N, p.fftLog2, p.fftDirectionSign ) * N;
	for ( uint32_t t = lTid; t < halfN; t += tpgWidth ) {
		outBuf[base + t] = sBuf[finalOff + t] * p.invScaleOut;
		outBuf[base + t + halfN] = sBuf[finalOff + t + halfN] * p.invScaleOut;
	}
}

// ===========================================================================
// Pass 3A (Raw Complex 2D FFT Verification Kernel): Stockham 1D FFT Over Columns
// Dispatch: threadgroups = (N, channelCount, 1), threadsPerThreadgroup = (N/2, 1, 1)
// Threadgroup memory 0: 2 * N * sizeof(float2) bytes.
// ===========================================================================
kernel void oceanStockhamFftColsRaw( const device float2* inBuf [[buffer( 0 )]],
									 device float2* outBuf [[buffer( 1 )]],
									 constant OceanSpectrumParams& p [[buffer( 2 )]],
									 threadgroup float2* sBuf [[threadgroup( 0 )]],
									 uint2 tgId [[threadgroup_position_in_grid]],
									 uint lTid [[thread_index_in_threadgroup]],
									 uint2 tpgDims [[threads_per_threadgroup]] ) {
	const uint32_t N = p.fftDim;
	const uint32_t halfN = N >> 1u;
	const uint32_t tpgWidth = max( 1u, tpgDims.x );
	if ( tgId.x >= N || tgId.y >= p.channelCount )
		return;

	const uint32_t sliceBase = tgId.y * ( N * N );
	const uint32_t col = tgId.x;
	for ( uint32_t t = lTid; t < halfN; t += tpgWidth ) {
		sBuf[t] = inBuf[sliceBase + t * N + col];
		sBuf[t + halfN] = inBuf[sliceBase + ( t + halfN ) * N + col];
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint32_t finalOff = runStockham1dSram( sBuf, lTid, tpgWidth, N, p.fftLog2, p.fftDirectionSign ) * N;
	for ( uint32_t t = lTid; t < halfN; t += tpgWidth ) {
		outBuf[sliceBase + t * N + col] = sBuf[finalOff + t] * p.invScaleOut;
		outBuf[sliceBase + ( t + halfN ) * N + col] = sBuf[finalOff + t + halfN] * p.invScaleOut;
	}
}

// ===========================================================================
// Pass 3B (Fused Production Kernel): Column Stockham IFFT for All 4 Channels +
// Direct RGBA16F Gerstner Displacement, Analytical Normal & Jacobian Whitecap Assembly!
// Eliminates writing 4 intermediate FP32 complex buffers to global VRAM!
// Dispatch: threadgroups = (N, 1, 1), threadsPerThreadgroup = (min(N/2, maxTPG), 1, 1)
// Threadgroup memory 0: 2 * N * sizeof(float2) bytes.
// ===========================================================================
kernel void oceanStockhamColsAndAssemble(
	const device float2* rowFftBuf [[buffer( 0 )]], device half4* outDispFoam [[buffer( 1 )]],
	device half4* outNormalJac [[buffer( 2 )]], constant OceanSpectrumParams& p [[buffer( 3 )]],
	threadgroup float2* sBuf [[threadgroup( 0 )]], uint tgId [[threadgroup_position_in_grid]],
	uint lTid [[thread_index_in_threadgroup]], uint tpgWidth [[threads_per_threadgroup]] ) {
	const uint32_t N = p.fftDim;
	const uint32_t halfN = N >> 1u;
	if ( tgId >= N )
		return;

	const uint32_t stride = max( 1u, tpgWidth );
	const uint32_t sliceStride = N * N;
	const uint32_t col = tgId;

	const float lam = p.choppinessLambda;
	const float foamDenom = max( 0.05f, p.foamJacobianBreak - p.foamJacobianFull );

	auto assembleAndStore = [&]( uint32_t rowY, float2 c0, float2 c1, float2 c2, float2 c3 ) {
		const float h = c0.x;
		const float dx = lam * c0.y;
		const float dy = lam * c1.x;
		const float dhdx = c1.y;
		const float dhdy = c2.x;
		const float dxdx = lam * c2.y;
		const float dydy = lam * c3.x;
		const float dydx = lam * c3.y;

		// Analytical Jacobian of choppy horizontal map (x + dx, y + dy).
		const float jxx = 1.f + dxdx;
		const float jyy = 1.f + dydy;
		const float J = jxx * jyy - dydx * dydx;
		const float foam = clamp( ( p.foamJacobianBreak - J ) / foamDenom, 0.f, 1.f );

		// Analytical surface normal from exact partial tangents T_x x T_y (Z-up).
		const float3 tx = float3( jxx, dydx, dhdx );
		const float3 ty = float3( dydx, jyy, dhdy );
		float3 normal = oceanNormalize( cross( tx, ty ) );
		if ( normal.z < 0.f )
			normal = -normal;

		const uint32_t outIdx = rowY * N + col;
		outDispFoam[outIdx] = half4( dx, dy, h, foam );
		outNormalJac[outIdx] = half4( normal.x, normal.y, normal.z, J );
	};

	// Bounded per-thread register tiles cover N up to 2048 down to tpgWidth=128 in a single pass;
	// outer chunk loop handles smaller threadgroups without ever dropping a row.
	constexpr uint32_t kMaxSteps = 8u;
	const uint32_t rowsPerChunk = kMaxSteps * stride;

	for ( uint32_t chunkBase = 0u; chunkBase < halfN; chunkBase += rowsPerChunk ) {
		float2 ch0_y0[kMaxSteps];
		float2 ch0_y1[kMaxSteps];
		float2 ch1_y0[kMaxSteps];
		float2 ch1_y1[kMaxSteps];
		float2 ch2_y0[kMaxSteps];
		float2 ch2_y1[kMaxSteps];

		// Channel 0: (h, dx)
		for ( uint32_t t = lTid; t < halfN; t += stride ) {
			sBuf[t] = rowFftBuf[0u * sliceStride + t * N + col];
			sBuf[t + halfN] = rowFftBuf[0u * sliceStride + ( t + halfN ) * N + col];
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
		const uint32_t f0 = runStockham1dSram( sBuf, lTid, stride, N, p.fftLog2, p.fftDirectionSign ) * N;
		for ( uint32_t step = 0u, t = chunkBase + lTid; step < kMaxSteps && t < halfN; ++step, t += stride ) {
			ch0_y0[step] = sBuf[f0 + t];
			ch0_y1[step] = sBuf[f0 + t + halfN];
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		// Channel 1: (dy, dh/dx)
		for ( uint32_t t = lTid; t < halfN; t += stride ) {
			sBuf[t] = rowFftBuf[1u * sliceStride + t * N + col];
			sBuf[t + halfN] = rowFftBuf[1u * sliceStride + ( t + halfN ) * N + col];
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
		const uint32_t f1 = runStockham1dSram( sBuf, lTid, stride, N, p.fftLog2, p.fftDirectionSign ) * N;
		for ( uint32_t step = 0u, t = chunkBase + lTid; step < kMaxSteps && t < halfN; ++step, t += stride ) {
			ch1_y0[step] = sBuf[f1 + t];
			ch1_y1[step] = sBuf[f1 + t + halfN];
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		// Channel 2: (dh/dy, d(dx)/dx)
		for ( uint32_t t = lTid; t < halfN; t += stride ) {
			sBuf[t] = rowFftBuf[2u * sliceStride + t * N + col];
			sBuf[t + halfN] = rowFftBuf[2u * sliceStride + ( t + halfN ) * N + col];
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
		const uint32_t f2 = runStockham1dSram( sBuf, lTid, stride, N, p.fftLog2, p.fftDirectionSign ) * N;
		for ( uint32_t step = 0u, t = chunkBase + lTid; step < kMaxSteps && t < halfN; ++step, t += stride ) {
			ch2_y0[step] = sBuf[f2 + t];
			ch2_y1[step] = sBuf[f2 + t + halfN];
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		// Channel 3: (d(dy)/dy, d(dy)/dx)
		for ( uint32_t t = lTid; t < halfN; t += stride ) {
			sBuf[t] = rowFftBuf[3u * sliceStride + t * N + col];
			sBuf[t + halfN] = rowFftBuf[3u * sliceStride + ( t + halfN ) * N + col];
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
		const uint32_t f3 = runStockham1dSram( sBuf, lTid, stride, N, p.fftLog2, p.fftDirectionSign ) * N;

		for ( uint32_t step = 0u, t = chunkBase + lTid; step < kMaxSteps && t < halfN; ++step, t += stride ) {
			assembleAndStore( t, ch0_y0[step], ch1_y0[step], ch2_y0[step], sBuf[f3 + t] );
			assembleAndStore( t + halfN, ch0_y1[step], ch1_y1[step], ch2_y1[step], sBuf[f3 + t + halfN] );
		}

		if ( chunkBase + rowsPerChunk < halfN )
			threadgroup_barrier( mem_flags::mem_threadgroup );
	}
}

// ===========================================================================
// Pass 4: Depth-Aware Shoreline Refraction & SWE Wave-Breaking Boundary Coupler
// Evaluates shared sampleOceanSurface(x, y, h) on GPU across coastal SWE strip!
// ===========================================================================
kernel void oceanCoupleToSweBoundary( const device half4* dispCascades [[buffer( 0 )]],
									  const device half4* normalJacCascades [[buffer( 1 )]],
									  const device float* bathymetryDepthM [[buffer( 2 )]],
									  device OceanSweBoundaryCell* outSweCells [[buffer( 3 )]],
									  constant OceanCouplerParams& cp [[buffer( 4 )]],
									  uint2 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= cp.sweWidth || tid.y >= cp.sweHeight )
		return;
	const uint32_t idx = tid.y * cp.sweWidth + tid.x;
	const float h = bathymetryDepthM[idx];

	// Central-difference bathymetry gradient grad(h) for shoreline wave refraction.
	const uint32_t xM = tid.x > 0u ? ( tid.x - 1u ) : 0u;
	const uint32_t xP = min( cp.sweWidth - 1u, tid.x + 1u );
	const uint32_t yM = tid.y > 0u ? ( tid.y - 1u ) : 0u;
	const uint32_t yP = min( cp.sweHeight - 1u, tid.y + 1u );
	const float inv2dx = 0.5f / max( 1.e-3f, cp.sweDxM );
	const float dhdx =
		( bathymetryDepthM[tid.y * cp.sweWidth + xP] - bathymetryDepthM[tid.y * cp.sweWidth + xM] ) * inv2dx;
	const float dhdy =
		( bathymetryDepthM[yP * cp.sweWidth + tid.x] - bathymetryDepthM[yM * cp.sweWidth + tid.x] ) * inv2dx;

	const float worldX = cp.sweOriginXM + ( float( tid.x ) + 0.5f ) * cp.sweDxM;
	const float worldY = cp.sweOriginYM + ( float( tid.y ) + 0.5f ) * cp.sweDxM;

	const OceanSurfaceSample s =
		sampleOceanSurface( dispCascades, normalJacCascades, cp, worldX, worldY, h, float2( dhdx, dhdy ) );

	OceanSweBoundaryCell cell;
	cell.dispAndFoam = float4( s.displacementM.x, s.displacementM.y, s.displacementM.z, s.foam01 );
	cell.fluxDepthBrk =
		float4( s.sweFluxM2S.x, s.sweFluxM2S.y, max( 0.f, h + s.displacementM.z ), s.breakingEnergy );
	outSweCells[idx] = cell;
}
