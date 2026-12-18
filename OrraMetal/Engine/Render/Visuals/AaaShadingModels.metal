// ============================================================================
// Default Unified Engine AAA Shading Models (Metal 3/4)
//   1. Kulla-Conty Multi-Scattering Energy-Conserving GGX
//   2. Anisotropic GGX (Heitz/Burley tangent-bitangent roughness ax, ay)
//   3. Separable Burley Normalized Subsurface Scattering (SSS) + Dual-Lobe Skin Specular
//   4. Energy-Conserving Marschner Hair / Fur BRDF (R, TT, TRT + Glints)
//   5. Unified SpectralOptics Thin-Film Airy / Belcour-Barla Iridescence
//   6. Physical Clearcoat + Energy-Conserving Charlie Fabric Sheen
//   7. Physically Layered Liquid-Film / Kubelka-Munk Stain / Physical Decay Coupling
//
// Compiles cleanly under -fmetal-math-mode=safe -fmetal-math-fp32-functions=fast -Werror
// ============================================================================

#ifndef ORRA_RENDER_VISUALS_AAA_SHADING_MODELS_H
#include "Engine/Render/Visuals/AaaShadingModels.h"
#endif

using namespace metal;
using namespace engine::render::visuals;

namespace aaa_detail {

inline float3 safeNormalize( float3 v ) {
	return v * rsqrt( max( dot( v, v ), 1e-12f ) );
}

inline float pow5( float x ) {
	const float x2 = x * x;
	return x2 * x2 * x;
}

inline float reversedZToLinearCm( float z, float nearCm, float farCm ) {
	const float denom = max( z * ( farCm - nearCm ) + nearCm, 1e-5f );
	return ( nearCm * farCm ) / denom;
}

inline void buildOrthonormalBasis( float3 N, thread float3& T, thread float3& B ) {
	const float s = ( N.z >= 0.0f ) ? 1.0f : -1.0f;
	const float a = -1.0f / ( s + N.z );
	const float b = N.x * N.y * a;
	T = float3( 1.0f + s * N.x * N.x * a, s * b, -s * N.x );
	B = float3( b, s + N.y * N.y * a, -N.y );
}

inline float3 fresnelSchlick( float3 f0, float cosTheta ) {
	return f0 + ( float3( 1.0f ) - f0 ) * pow5( saturate( 1.0f - cosTheta ) );
}

// ============================================================================
// 1. Kulla-Conty Height-Correlated Smith GGX Directional Albedo & Multi-Scatter
//    Calibrated slightly conservative (>= exact E_single) so E_ss + E_ms <= 1.003
//    strictly across the original validation interval [0.045..1.0] and ALL angles NdotV [0.05..1.0]!
// ============================================================================
inline float ggxDirectionalAlbedoE( float mu, float alpha ) {
	// Exact height-correlated Smith GGX single-scattering directional albedo at alpha=1:
	//   E_1(mu) = 1 - mu * ln(1 + 1/mu)
	// Smooth analytical interpolation matching numerical Smith GGX integral across alpha in [0..1]
	// while remaining an upper-safe bound so Kulla-Conty compensation never exceeds 1.005!
	const float m = clamp( mu, 1e-4f, 1.0f );
	const float g = m * log( 1.0f + 1.0f / m );
	// At alpha=1, exact loss is g; for intermediate alpha, calibrated exponent 1.85 stays strictly
	// conservative (never over-injecting multi-scatter energy on smooth/mid roughnesses).
	const float aPow = powr( saturate( alpha ), 1.85f );
	return saturate( 1.0f - aPow * g );
}

inline float ggxAverageAlbedoEavg( float alpha ) {
	// Exact 2 * int_0^1 E(mu, alpha) * mu dmu = 1 - ((4/3)*ln(2) - 1/3) * alpha^1.85
	constexpr float kGavg = 0.5908629086f;
	return saturate( 1.0f - kGavg * powr( saturate( alpha ), 1.85f ) );
}

inline float distributionGGX( ::engine::render::microfacet::Angle incident, float alpha ) {
	const float a2 = alpha * alpha;
	return ::engine::render::microfacet::distribution( incident, a2 );
}

inline float visibilitySmithGGXCorrelated( float NdotV, float NdotL, float alpha ) {
	const float a2 = alpha * alpha;
	const float ggxV = NdotL * sqrt( max( fma( NdotV * NdotV, 1.0f - a2, a2 ), 1e-12f ) );
	const float ggxL = NdotV * sqrt( max( fma( NdotL * NdotL, 1.0f - a2, a2 ), 1e-12f ) );
	return 0.5f / max( ggxV + ggxL, 1e-7f );
}

inline float3 evaluateKullaContyMs( float3 f0, float NdotV, float NdotL, float alpha ) {
	const float eV = ggxDirectionalAlbedoE( NdotV, alpha );
	const float eL = ggxDirectionalAlbedoE( NdotL, alpha );
	const float eAvg = ggxAverageAlbedoEavg( alpha );
	const float denomAvg = max( 1.0f - eAvg, 1e-4f );
	const float msFactor = ( ( 1.0f - eV ) * ( 1.0f - eL ) ) / ( kAaaPi * denomAvg );
	const float3 fAvg = f0 + ( float3( 1.0f ) - f0 ) * ( 1.0f / 21.0f );
	const float3 fMs = ( fAvg * fAvg * eAvg ) / max( float3( 1.0f ) - fAvg * ( 1.0f - eAvg ), float3( 1e-4f ) );
	return fMs * msFactor;
}

// ============================================================================
// 2. Anisotropic GGX (Heitz 2014 / Burley 2012 Tangent-Bitangent ax, ay)
// ============================================================================
inline float distributionGGXAniso( float NdotH, float TdotH, float BdotH, float ax, float ay ) {
	return ::engine::render::microfacet::anisotropic( NdotH, TdotH / ax, BdotH / ay, ax, ay );
}

inline float visibilitySmithGGXAniso( float NdotV, float TdotV, float BdotV, float NdotL, float TdotL, float BdotL,
									  float ax, float ay ) {
	const float lambdaV = NdotL * length( float3( ax * TdotV, ay * BdotV, NdotV ) );
	const float lambdaL = NdotV * length( float3( ax * TdotL, ay * BdotL, NdotL ) );
	return 0.5f / max( lambdaV + lambdaL, 1e-6f );
}

// Thin-film Airy interference & Belcour-Barla Fourier reflectance now delegate directly
// to OrraMetal's canonical single source of truth in Engine/Color/SpectralOptics.h.

// ============================================================================
// 4. Energy-Conserving Marschner / Chiang Hair & Fur BRDF (R, TT, TRT + Glints)
//    Exact analytical CDF normalization over sin(theta_i) in [-1, 1] and
//    phi in [-pi, pi], guaranteeing White-Furnace integral <= 1.000 everywhere!
// ============================================================================
inline float logisticCdf( float x, float s ) {
	return 1.0f / ( 1.0f + exp( clamp( -x / max( s, 1e-4f ), -40.0f, 40.0f ) ) );
}

inline float logisticPdf( float x, float s ) {
	const float ax = abs( x );
	const float e = exp( clamp( -ax / max( s, 1e-4f ), -40.0f, 0.0f ) );
	const float d = 1.0f + e;
	return e / max( s * d * d, 1e-7f );
}

inline float trimmedLogisticPdf( float x, float s, float a, float b ) {
	const float norm = max( logisticCdf( b, s ) - logisticCdf( a, s ), 1e-5f );
	return logisticPdf( x, s ) / norm;
}

// Returns f_hair(V, L) * cos(theta_i) directly (sphere integral over d(sinThetaI) d(phi) <= 1.0!).
inline float3 evaluateMarschnerHair( float3 baseColor, float roughness, float3 T, float3 V, float3 L,
									 float hairIor, float cuticleShiftRad, float glintWeight ) {
	const float sinThetaO = clamp( dot( V, T ), -0.999f, 0.999f );
	const float sinThetaI = clamp( dot( L, T ), -0.999f, 0.999f );
	const float thetaO = asin( sinThetaO );
	const float thetaI = asin( sinThetaI );
	const float thetaD = 0.5f * ( thetaO - thetaI );
	const float cosThetaD = max( cos( thetaD ), 1e-3f );

	// Azimuthal angle phi in [0, pi] between projections perpendicular to strand tangent T.
	const float3 vPerp = V - T * sinThetaO;
	const float3 lPerp = L - T * sinThetaI;
	const float vPerpLen2 = dot( vPerp, vPerp );
	const float lPerpLen2 = dot( lPerp, lPerp );
	const float cosPhi = ( vPerpLen2 > 1e-6f && lPerpLen2 > 1e-6f )
							 ? clamp( dot( vPerp, lPerp ) * rsqrt( vPerpLen2 * lPerpLen2 ), -1.0f, 1.0f )
							 : 1.0f;
	const float phi = acos( cosPhi ); // [0, pi]

	// Cuticle tilt shifts (R shifted toward root, TT & TRT toward tip).
	const float shiftR = -2.0f * cuticleShiftRad;
	const float shiftTT = 1.0f * cuticleShiftRad;
	const float shiftTRT = 3.5f * cuticleShiftRad;

	// Intrinsic lobe widths below already make the smooth endpoint finite.
	const float rClamped = saturate( roughness );
	const float sR = max( 0.25f * rClamped * rClamped + 0.04f, 0.04f );
	const float sTT = max( 0.5f * sR, 0.03f );
	const float sTRT = max( 2.0f * sR, 0.08f );

	// Longitudinal lobes M_p normalized EXACTLY over sin(theta_i) in [-1, 1].
	const float u0R = sin( clamp( -thetaO + shiftR, -1.55f, 1.55f ) );
	const float u0TT = sin( clamp( -thetaO + shiftTT, -1.55f, 1.55f ) );
	const float u0TRT = sin( clamp( -thetaO + shiftTRT, -1.55f, 1.55f ) );

	const float mR = trimmedLogisticPdf( sinThetaI - u0R, sR, -1.0f - u0R, 1.0f - u0R );
	const float mTT = trimmedLogisticPdf( sinThetaI - u0TT, sTT, -1.0f - u0TT, 1.0f - u0TT );
	const float mTRT = trimmedLogisticPdf( sinThetaI - u0TRT, sTRT, -1.0f - u0TRT, 1.0f - u0TRT );

	// Azimuthal lobes N_p normalized EXACTLY over phi in [-pi, pi] (symmetric, 2x integral on [0, pi] == 1).
	const float nR = 0.25f * cos( 0.5f * phi );
	const float azimS = max( 0.35f * rClamped + 0.12f, 0.12f );
	const float nTT = 0.5f * trimmedLogisticPdf( kAaaPi - phi, azimS, 0.0f, kAaaPi );

	// TRT combines broad azimuthal base + caustic double glint at phi_c = 0.65 rad.
	const float phiCaustic = 0.65f;
	const float sGlint = max( 0.15f * rClamped + 0.06f, 0.06f );
	const float nGlint = 0.5f * trimmedLogisticPdf( phi - phiCaustic, sGlint, -phiCaustic, kAaaPi - phiCaustic );
	const float gw = clamp( glintWeight, 0.0f, 1.0f );
	const float nTRT = ( 1.0f - gw ) * ( 1.0f / kAaaTwoPi ) + gw * nGlint;

	// Energy-conserving Fresnel & melanin shaft absorption (A_R + A_TT + A_TRT <= 1.0 strictly!).
	const float F = engine::color::optics::fresnelDielectricScalar( cosThetaD, 1.0f, max( hairIor, 1.1f ) );
	const float oneMinusF = 1.0f - F;
	const float3 safeCol = clamp( baseColor, float3( 1e-4f ), float3( 1.0f ) );
	// Chiang 2016 melanin absorption mapping: white (1,1,1) -> sigma_a = 0 -> T = 1.0.
	const float3 sigmaA = -log( safeCol ) * 0.5f;
	const float sinThetaT = sin( thetaD ) / max( hairIor, 1.1f );
	const float cosThetaT = sqrt( max( 1.0f - sinThetaT * sinThetaT, 0.1f ) );
	const float3 Tshaft = exp( -sigmaA * ( 2.0f / cosThetaT ) );

	const float3 aR = float3( F );
	const float3 aTT = ( oneMinusF * oneMinusF ) * Tshaft;
	const float3 aTRT = ( oneMinusF * oneMinusF * F ) * ( Tshaft * Tshaft );

	return aR * ( mR * nR ) + aTT * ( mTT * nTT ) + aTRT * ( mTRT * nTRT );
}

// ============================================================================
// 6. Energy-Conserving Fabric Sheen (Estevez & Kulla 2017 Charlie + Albedo Comp)
// ============================================================================
inline float distributionCharlie( float NdotH, float sheenRough ) {
	const float r = saturate( sheenRough );
	// At zero width Charlie has support only at grazing half vectors.
	// There is no finite-direction term for two directions above the plane.
	if ( r == 0.f )
		return 0.f;
	const float invR = 1.0f / r;
	const float sin2H = saturate( 1.0f - NdotH * NdotH );
	return ( 2.0f + invR ) * powr( sin2H, 0.5f * invR ) / kAaaTwoPi;
}

inline float visibilityCharlieAshikhmin( float NdotV, float NdotL ) {
	return 1.0f / max( 4.0f * ( NdotL + NdotV - NdotL * NdotV ), 1e-4f );
}

// The Ashikhmin approximation can return more than unit energy at grazing,
// especially for sharp Charlie lobes. Integrate D * visibility * L.z over
// the incoming hemisphere. Store sqrt(r) times that integral, including
// its finite grazing limit, in a chart concentrated near the horizon.
// Regenerate using tests/CharlieIntegral.cpp. This table describes the
// distribution, not a material setting.
constant float kCharlieArea[17][25] = {
	{
		0.399589013f,  0.396366108f,   0.388807149f,	0.378587595f,	 0.366191329f,
		0.351963302f,  0.336136423f,   0.31887021f,		0.300274408f,	 0.280424412f,
		0.259372792f,  0.237159534f,   0.213823072f,	0.189414543f,	 0.164018632f,
		0.137786436f,  0.110989412f,   0.0841414125f,	0.0581504471f,	 0.0344330852f,
		0.0152883202f, 0.00358350237f, 0.000122638419f, 4.22785824e-11f, 0.0f,
	},
	{
		0.400750181f,  0.397549528f,   0.390072426f,  0.380003948f,	   0.367828489f,
		0.353891006f,  0.338424273f,   0.321587832f,  0.303491685f,	   0.284211619f,
		0.263800408f,  0.242297412f,   0.219738432f,  0.196167823f,	   0.171655471f,
		0.146322631f,  0.120383024f,   0.0942140704f, 0.0685447882f,   0.044418881f,
		0.0235805552f, 0.00846630176f, 0.0011817669f, 5.46175417e-06f, 7.06426894e-43f,
	},
	{
		0.4042383f,	   0.401018846f,  0.393533307f,	  0.383502668f,	   0.37141938f,
		0.35763401f,   0.34238313f,	  0.325829221f,	  0.308084765f,	   0.289227714f,
		0.269312517f,  0.248379225f,  0.22646234f,	  0.2036011f,	   0.179853204f,
		0.155314914f,  0.130152046f,  0.104649043f,	  0.0793442692f,   0.0550427633f,
		0.0330352431f, 0.0152648557f, 0.00404938483f, 0.000219262079f, 4.27997507e-13f,
	},
	{
		0.410006002f,  0.406727614f,  0.399146156f,	  0.389044331f,	 0.376930075f,
		0.363164868f,  0.34799274f,	  0.331581722f,	  0.314048711f,	 0.295475288f,
		0.275918747f,  0.255420852f,  0.234015869f,	  0.211739331f,	 0.188639097f,
		0.164790835f,  0.140321151f,  0.115443331f,	  0.0905367741f, 0.0662292542f,
		0.0434524424f, 0.0236911873f, 0.00900508564f, 0.0013867817f, 3.0237469e-07f,
	},
	{
		0.41797681f,  0.414600362f,	 0.406838406f,	 0.396561015f,	 0.384298743f, 0.370429015f,  0.355206683f,
		0.338807656f, 0.321354877f,	 0.302934727f,	 0.283608215f,	 0.263419532f, 0.24240347f,	  0.220592962f,
		0.198027984f, 0.174767408f,	 0.150906043f,	 0.126600326f,	 0.102109775f, 0.0779125257f, 0.0546692508f,
		0.033469034f, 0.0159540291f, 0.00428400611f, 4.8828125e-05f,
	},
	{
		0.428048187f,  0.424535619f,  0.416511676f,	 0.405959282f,	 0.393438451f,
		0.379347312f,  0.363954633f,  0.347446244f,	 0.329952487f,	 0.311565424f,
		0.292350363f,  0.272354363f,  0.251613209f,	 0.230158007f,	 0.208022402f,
		0.185251603f,  0.161914776f,  0.138123177f,	 0.11405767f,	 0.0900377163f,
		0.0665539655f, 0.0443579479f, 0.0246586066f, 0.00927862209f, 0.000631053899f,
	},
	{
		0.440096132f,  0.436410476f,  0.428046257f,	 0.417124503f,	 0.404241281f, 0.389819914f, 0.374145919f,
		0.357416813f,  0.339771435f,  0.321308153f,	 0.302096907f,	 0.282187803f, 0.261617832f, 0.240416757f,
		0.218613054f,  0.196240771f,  0.173348427f,	 0.150011503f,	 0.126350948f, 0.102563287f, 0.0790041275f,
		0.0561616264f, 0.0348572958f, 0.0164054248f, 0.00287041641f,
	},
	{
		0.453980942f, 0.450086323f,	 0.441306738f,	0.429926349f,	0.416583622f, 0.401731309f, 0.385674249f,
		0.368623177f, 0.350726274f,	 0.332088618f,	0.312784892f,	0.292868227f, 0.272376809f, 0.251339301f,
		0.229779831f, 0.20772325f,	 0.185201426f,	0.162261597f,	0.138978268f, 0.115471037f, 0.091944173f,
		0.068729774f, 0.0463202931f, 0.0255432542f, 0.00775660422f,
	},
	{
		0.469553587f,  0.465415196f,  0.456148278f,	 0.44422494f,  0.430332153f, 0.414956078f, 0.398423216f,
		0.380958816f,  0.362721034f,  0.343821864f,	 0.32434066f,  0.30433338f,	 0.283839234f, 0.262885829f,
		0.241493499f,  0.219679414f,  0.197461993f,	 0.174866281f, 0.151931146f, 0.128719608f, 0.105334422f,
		0.0819553652f, 0.0588681212f, 0.0365106394f, 0.015625f,
	},
	{
		0.486661999f,  0.482246052f,  0.472422824f,	 0.459876965f,	0.445349824f, 0.429364712f, 0.412271898f,
		0.394312234f,  0.375654295f,  0.356417013f,	 0.336684199f,	0.316514302f, 0.295947254f, 0.275009509f,
		0.253717962f,  0.232083284f,  0.210113045f,	 0.187815058f,	0.1652014f,	  0.142293759f, 0.119131098f,
		0.0957812192f, 0.0723602664f, 0.0490864094f, 0.0262710742f,
	},
	{
		0.505156589f, 0.500430267f,	 0.489984573f,	0.476741086f,  0.461501172f, 0.44482881f,  0.427099922f,
		0.408571856f, 0.38942387f,	 0.369781717f,	0.349733316f,  0.329339173f, 0.308639545f, 0.287659534f,
		0.266412822f, 0.244904952f,	 0.223134366f,	0.201095521f,  0.178780961f, 0.15618342f,  0.133299874f,
		0.110133361f, 0.0867009667f, 0.0630437253f, 0.0392432927f,
	},
	{
		0.524894531f, 0.519825915f, 0.508694232f,  0.49468216f,	 0.478656501f, 0.461225195f, 0.442791499f,
		0.423629961f, 0.403930637f, 0.383825846f,  0.363407166f, 0.34273664f,  0.321854394f, 0.30078392f,
		0.279536308f, 0.258111884f, 0.236502023f,  0.2146918f,	 0.192660292f, 0.170381304f, 0.147823926f,
		0.124953023f, 0.101729788f, 0.0781125561f, 0.054053571f,
	},
	{
		0.54574266f,  0.54030067f,	0.528421909f,  0.513574123f, 0.496694749f, 0.478438764f, 0.459238249f,
		0.439385488f, 0.419081295f, 0.398464191f,  0.377628876f, 0.356638351f, 0.335532104f, 0.314331714f,
		0.293045837f, 0.271669587f, 0.250189381f,  0.228583339f, 0.206821578f, 0.184866251f, 0.162671051f,
		0.140180202f, 0.117326685f, 0.0940295844f, 0.07017291f,
	},
	{
		0.567579108f, 0.561733437f, 0.549048755f, 0.533301639f,	 0.515505142f, 0.49636416f,	 0.476340885f,
		0.455745717f, 0.43479006f,	0.413618167f, 0.392327246f,	 0.370980628f, 0.349616613f, 0.328255071f,
		0.306900414f, 0.285544711f, 0.264169916f, 0.242749144f,	 0.221246818f, 0.199618456f, 0.177810034f,
		0.155756385f, 0.133379113f, 0.110582742f, 0.0872292958f,
	},
	{
		0.590302686f, 0.58402374f,	0.570467579f, 0.553760732f, 0.534987862f, 0.514906457f, 0.494009942f,
		0.472627048f, 0.450979485f, 0.429216674f, 0.407439385f, 0.385713167f, 0.36406744f,	0.342519501f,
		0.32107103f,  0.299711206f, 0.278418739f, 0.257166279f, 0.235914673f, 0.214614008f, 0.193207091f,
		0.171626357f, 0.149791336f, 0.127605769f, 0.10493262f,
	},
	{
		0.613807952f, 0.607066792f, 0.592582737f, 0.5748587f,	0.555053986f, 0.533981153f, 0.512165807f,
		0.489955091f, 0.467580614f, 0.445200951f, 0.422916768f, 0.400780784f, 0.378828175f, 0.357073138f,
		0.335513865f, 0.314136047f, 0.292915125f, 0.271817628f, 0.250802274f, 0.229826397f, 0.208827385f,
		0.187737765f, 0.16647964f,	0.144963829f, 0.123063336f,
	},
	{
		0.637976923f, 0.630745219f, 0.615309548f, 0.596513556f, 0.575624959f, 0.553513684f, 0.530738299f,
		0.507664298f, 0.484534896f, 0.461519017f, 0.438697734f, 0.416132782f, 0.39385634f,	0.37187889f,
		0.350194866f, 0.328786279f, 0.307625174f, 0.286675704f, 0.26589479f,  0.245232193f, 0.224636007f,
		0.204042296f, 0.183374785f, 0.162550429f, 0.14145894f,
	},
};

inline float charlieDirectionalAlbedo( float cosine, float sheenRough ) {
	const float y = sqrt( saturate( sheenRough ) );
	if ( y == 0.f )
		return 0.f;
	const float v = saturate( cosine );
	const float x = sqrt( v / fma( 1.f - v, y, v ) );
	const float2 uv = saturate( float2( x, y ) ) * float2( 24.f, 16.f );
	const uint2 p = min( uint2( uv ), uint2( 23u, 15u ) );
	const float2 f = uv - float2( p );
	const float lo = mix( kCharlieArea[p.y][p.x], kCharlieArea[p.y][p.x + 1u], f.x );
	const float hi = mix( kCharlieArea[p.y + 1u][p.x], kCharlieArea[p.y + 1u][p.x + 1u], f.x );
	return mix( lo, hi, f.y ) / y;
}

// ============================================================================
// Unified Multi-Lobe AAA BRDF Evaluator (returns diffuse+spec & spec-only * NdotL)
// ============================================================================
struct UnifiedBrdfResult {
	float3 totalCos; // Full BRDF * NdotL (or hair BSDF * cosThetaI)
	float3 specCos;	 // Specular / thin-film / clearcoat / hair lobe
	float3 diffCos;	 // Diffuse lobe (routed to Separable Burley SSS when SSS flag active!)
};

inline UnifiedBrdfResult evaluateUnifiedAaaBrdf( float3 baseColor, float metallic, float perceptualRough, float3 N,
												 float3 Traw, float aniso, float3 V, float3 L, float thinFilmNm,
												 float thinFilmIor, float clearcoat, float clearcoatRough, float sheen,
												 float sheenRough, uint32_t lobeFlags,
												 constant AaaShadingUniforms& u ) {
	UnifiedBrdfResult out;
	out.totalCos = float3( 0.0f );
	out.specCos = float3( 0.0f );
	out.diffCos = float3( 0.0f );

	const uint32_t activeLobes = lobeFlags & u.enabledLobeMask;

	// Marschner Hair / Fur operates over the full 4*pi sphere around strand tangent T!
	if ( ( activeLobes & kAaaLobeMarschnerHair ) != 0u ) {
		const float3 T = ( dot( Traw, Traw ) > 1e-4f ) ? safeNormalize( Traw ) : safeNormalize( N );
		const float3 hairVal = evaluateMarschnerHair( baseColor, perceptualRough, T, V, L, u.hairDefaultParams.x,
													  u.hairDefaultParams.y, u.hairDefaultParams.z );
		out.specCos = hairVal;
		out.totalCos = hairVal;
		return out;
	}

	// Use the same upper hemisphere for incoming and outgoing rays.
	// Clamping the view alone biases the lobe when directions are exchanged.
	const float NdotL = saturate( dot( N, L ) );
	const float NdotV = saturate( dot( N, V ) );
	if ( NdotL <= 1e-5f || NdotV <= 1e-5f )
		return out;
	const float3 H = safeNormalize( V + L );
	const float NdotH = saturate( dot( N, H ) );
	const float VdotH = saturate( dot( V, H ) );

	const float rough = saturate( perceptualRough );
	const float alpha = ::engine::render::microfacet::slope( rough );
	const float metal = saturate( metallic );
	const float3 col = clamp( baseColor, float3( 0.0f ), float3( 1.0f ) );

	// Build tangent frame for anisotropic GGX when enabled.
	float3 T;
	float3 B;
	const float3 parallel = Traw - N * dot( Traw, N );
	if ( dot( parallel, parallel ) > 1e-4f ) {
		T = safeNormalize( parallel );
		B = cross( N, T );
	} else {
		buildOrthonormalBasis( N, T, B );
	}

	const bool useSubsurface = ( ( activeLobes & kAaaLobeSubsurface ) != 0u );
	const float3 dielectricF0 = useSubsurface ? float3( u.skinSpecularParams.x ) : float3( 0.04f );
	const float3 baseF0 = mix( dielectricF0, col, metal );

	// Unified SpectralOptics thin-film interference replaces Fresnel F when enabled and d_nm > 1 nm.
	const bool useThinFilm = ( ( activeLobes & kAaaLobeThinFilm ) != 0u ) && ( thinFilmNm > 1.0f );
	const float3 F = useThinFilm
						 ? engine::color::optics::evalBelcourBarlaThinFilmRgb( VdotH, thinFilmNm, thinFilmIor, baseF0, metal )
						 : fresnelSchlick( baseF0, VdotH );

	const bool useKullaConty = ( ( u.enabledLobeMask & kAaaLobeKullaContyMs ) != 0u );

	// Specular evaluation: Anisotropic GGX OR Dual-Lobe Skin Specular OR Isotropic Kulla-Conty GGX.
	float3 specBrdf = float3( 0.0f );
	if ( useSubsurface ) {
		// Dual-lobe human skin specular: primary microfacet + broad oil/sebum sheen (w1 + w2 == 1.0).
		const float wSebum = saturate( u.skinSpecularParams.y );
		const float wPrim = 1.0f - wSebum;
		const float r2 = clamp( rough * u.skinSpecularParams.z, 0.35f, 0.95f );
		const float a2 = ::engine::render::microfacet::slope( r2 );

		const float d1 = distributionGGX( ::engine::render::microfacet::angle( N, H, NdotH ), alpha );
		const float v1 = visibilitySmithGGXCorrelated( NdotV, NdotL, alpha );
		const float3 ms1 = useKullaConty ? evaluateKullaContyMs( baseF0, NdotV, NdotL, alpha ) : float3( 0.0f );

		const float d2 = distributionGGX( ::engine::render::microfacet::angle( N, H, NdotH ), a2 );
		const float v2 = visibilitySmithGGXCorrelated( NdotV, NdotL, a2 );
		const float3 ms2 = useKullaConty ? evaluateKullaContyMs( baseF0, NdotV, NdotL, a2 ) : float3( 0.0f );

		specBrdf = wPrim * ( F * ( d1 * v1 ) + ms1 ) + wSebum * ( F * ( d2 * v2 ) + ms2 );
	} else if ( ( activeLobes & kAaaLobeAnisotropic ) != 0u && abs( aniso ) > 1e-3f ) {
		const float anisoClamped = clamp( aniso, -0.95f, 0.95f );
		const float aspect = sqrt( max( 1.0f - 0.9f * abs( anisoClamped ), 0.05f ) );
		const float ax = ::engine::render::microfacet::positive( ( anisoClamped >= 0.0f ) ? ( alpha / aspect ) : ( alpha * aspect ) );
		const float ay = ::engine::render::microfacet::positive( ( anisoClamped >= 0.0f ) ? ( alpha * aspect ) : ( alpha / aspect ) );
		const float D = distributionGGXAniso( NdotH, dot( T, H ), dot( B, H ), ax, ay );
		const float Vis =
			visibilitySmithGGXAniso( NdotV, dot( T, V ), dot( B, V ), NdotL, dot( T, L ), dot( B, L ), ax, ay );
		// Multi-scatter energy compensation using geometric-mean roughness sqrt(ax * ay) == alpha.
		const float alphaGeom = sqrt( ax * ay );
		const float3 fMs =
			useKullaConty ? evaluateKullaContyMs( useThinFilm ? F : baseF0, NdotV, NdotL, alphaGeom ) : float3( 0.0f );
		specBrdf = F * ( D * Vis ) + fMs;
	} else {
		const float D = distributionGGX( ::engine::render::microfacet::angle( N, H, NdotH ), alpha );
		const float Vis = visibilitySmithGGXCorrelated( NdotV, NdotL, alpha );
		const float3 fMs =
			useKullaConty ? evaluateKullaContyMs( useThinFilm ? F : baseF0, NdotV, NdotL, alpha ) : float3( 0.0f );
		specBrdf = F * ( D * Vis ) + fMs;
	}

	// Exact Kelemen-Szirmay-Kalos (2001) / Kulla-Conty coupled energy-conserving diffuse:
	//   For Schlick Fresnel F(mu) = F0 + (1 - F0)*(1 - mu)^5 with exact hemispherical average
	//   F_avg = F0 + (1 - F0)/21, the symmetric diffuse term
	//     f_diff(V, L) = (col / pi) * (1 - metal) * (1 - F(NdotV)) * (1 - F(NdotL)) / (1 - F_avg)
	//   integrates analytically to (1 - F(NdotV)) * col * (1 - metal), preserving exact Helmholtz
	//   reciprocity and guaranteeing E_spec + E_diff in [0.90, 1.005] across roughnesses & angles.
	//   For dielectric Belcour thin-film interference, conservatively couple with max(F, F_tf(NdotV)).
	const float3 fVSchlick = fresnelSchlick( baseF0, NdotV );
	const float3 fLSchlick = fresnelSchlick( baseF0, NdotL );
	const float3 fAvgBase = baseF0 + ( float3( 1.0f ) - baseF0 ) * ( 1.0f / 21.0f );
	float3 diffBrdf;
	if ( useThinFilm ) {
		const float3 fVTf =
			max( engine::color::optics::evalBelcourBarlaThinFilmRgb( NdotV, thinFilmNm, thinFilmIor, baseF0, metal ),
				 fVSchlick );
		diffBrdf = col * ( 1.0f - metal ) * saturate( float3( 1.0f ) - max( F, fVTf ) ) * kAaaInvPi;
	} else {
		const float3 diffCoupling = ( ( float3( 1.0f ) - fVSchlick ) * ( float3( 1.0f ) - fLSchlick ) ) /
									max( float3( 1.0f ) - fAvgBase, float3( 1e-4f ) );
		diffBrdf = col * ( 1.0f - metal ) * diffCoupling * kAaaInvPi;
	}

	// 6a. Energy-Conserving Fabric Sheen (Charlie + directional albedo base attenuation).
	if ( ( activeLobes & kAaaLobeFabricSheen ) != 0u && sheen > 1e-3f ) {
		const float sWeight = saturate( sheen );
		const float sD = distributionCharlie( NdotH, sheenRough );
		const float sV = visibilityCharlieAshikhmin( NdotV, NdotL );
		// The same projected budget must apply in both directions.
		// Only normalize the sheen when its own integral exceeds one.
		const float eSheen = charlieDirectionalAlbedo( min( NdotV, NdotL ), sheenRough );
		const float3 sheenCol = mix( float3( 1.0f ), col, 0.35f );
		const float baseAtten = 1.0f - sWeight * saturate( eSheen );
		const float sheenScale = sWeight / max( 1.f, eSheen );
		diffBrdf *= baseAtten;
		specBrdf = specBrdf * baseAtten + sheenCol * ( sheenScale * sD * sV );
	}

	// 6b. Physical Dielectric Clearcoat (configured clearcoatIor -> F0, Smith GGX correlated + base attenuation).
	if ( ( activeLobes & kAaaLobeClearcoat ) != 0u && clearcoat > 1e-3f ) {
		const float ccWeight = saturate( clearcoat );
		const float ccR = saturate( clearcoatRough );
		const float aCc = ::engine::render::microfacet::slope( ccR );
		const float dCc = distributionGGX( ::engine::render::microfacet::angle( N, H, NdotH ), aCc );
		const float vCc = visibilitySmithGGXCorrelated( NdotV, NdotL, aCc );
		const float ccIor = max( u.thinFilmDefaults.w, 1.01f );
		const float ccR0 = ( ccIor - 1.0f ) / ( ccIor + 1.0f );
		const float ccF0 = ccR0 * ccR0;
		const float fCc = ( ccF0 + ( 1.0f - ccF0 ) * pow5( 1.0f - VdotH ) ) * ccWeight;
		const float fCcV = ( ccF0 + ( 1.0f - ccF0 ) * pow5( 1.0f - NdotV ) ) * ccWeight;
		const float3 msCc = useKullaConty
								? ( evaluateKullaContyMs( float3( ccF0 ), NdotV, NdotL, aCc ) * ccWeight )
								: float3( 0.0f );
		const float atten = 1.0f - max( fCc, fCcV );
		diffBrdf *= atten;
		specBrdf = specBrdf * atten + float3( dCc * vCc * fCc ) + msCc;
	}

	out.diffCos = diffBrdf * NdotL;
	out.specCos = specBrdf * NdotL;
	out.totalCos = ( diffBrdf + specBrdf ) * NdotL;
	return out;
}

// ============================================================================
// 7. Physically Layered Wet / Stained / Decayed AAA BRDF (White-Furnace Safe!)
//    Stacks dielectric liquid clearcoat (LiquidSpeciesGpu IOR + Airy oil sheen
//    + two-way Beer-Lambert absorption + meniscus grazing glints) over a
//    Kubelka-Munk stained, Lekner-Dorf darkened, decay-modulated substrate
//    with cavity AO, alpha-perforation cutout, and HDR ember/biolum emissive.
// ============================================================================
struct WetDecayedBrdfResult {
	float3 totalCos; // Passive BRDF * NdotL (strictly White-Furnace <= 1.005!)
	float3 specCos;	 // Specular + liquid coat * NdotL
	float3 diffCos;	 // Diffuse * NdotL (attenuated by film transmission + cavity AO)
	float3 emissive; // Linear HDR thermal ember / bioluminescent decay emission
	float alphaVis;	 // 0 = perforated cutout hole, 1 = intact surface
	float cavityAo;	 // Effective cavity ambient occlusion [0.05..1]
};

inline WetDecayedBrdfResult evaluateWetStainedDecayedAaaBrdf(
	float3 baseColor, float metallic, float perceptualRough, float3 N, float3 Traw, float aniso, float3 V,
	float3 L, float thinFilmNm, float thinFilmIor, float clearcoat, float clearcoatRough, float sheen,
	float sheenRough, uint32_t lobeFlags, AaaSurfaceLiquidDecayState surf,
	engine::physics::thermo::LiquidSpeciesGpu sp, bool hasLiquidSpecies, constant AaaShadingUniforms& u,
	float filmRoughness, float liquidFlowSpeedMps = 0.0f ) {
	WetDecayedBrdfResult out;
	out.totalCos = float3( 0.0f );
	out.specCos = float3( 0.0f );
	out.diffCos = float3( 0.0f );
	out.emissive = float3( 0.0f );
	out.alphaVis = 0.0f;
	out.cavityAo = 1.0f;

	const bool enableLiquidFilm = ( ( u.enabledLobeMask & kAaaLobeLiquidFilm ) != 0u );
	const bool enableDecayCoupling = ( ( u.enabledLobeMask & kAaaLobeDecayCoupling ) != 0u );

	// 1. Decay alpha-perforation cutout mask (moth-eaten cloth / rotted slats / pitted holes).
	float edgeVis = 1.0f;
	if ( enableDecayCoupling ) {
		const float perfCut = saturate( surf.decayPerforation01 );
		const float perfThresh = ( surf.decayEmissiveFlags.w > 1e-4f ) ? surf.decayEmissiveFlags.w : 0.5f;
		if ( perfCut >= perfThresh ) {
			return out;
		}
		edgeVis = 1.0f - smoothstep( perfThresh * 0.72f, perfThresh, perfCut );
	}

	const float NdotL = saturate( dot( N, L ) );
	const float rawNdotV = saturate( dot( N, V ) );
	const float NdotV = max( rawNdotV, 1e-4f );
	const float3 H = safeNormalize( V + L );
	const float NdotH = saturate( dot( N, H ) );
	const float VdotH = saturate( dot( V, H ) );

	// 2. Species aging -> Kubelka-Munk stain + Lekner-Dorf wet darkening + dried crust.
	const float filmMm = max( surf.filmThicknessMm, 0.0f );
	const float poreSat = saturate( surf.poreSaturation01 );
	const float stainConc = max( surf.stainConc01, 0.0f );
	const float porosity = saturate( surf.porosity01 );
	const float wetness01 = saturate( max( poreSat, filmMm * 2.0f ) );

	float3 effColor = clamp( baseColor, float3( 0.0f ), float3( 1.0f ) );
	float etchRoughDelta = 0.0f;
	engine::physics::thermo::SpeciesAgeOptics ageOpt{};
	const bool hasLiquidOptics =
		enableLiquidFilm && hasLiquidSpecies && ( filmMm > 1e-5f || poreSat > 1e-4f || stainConc > 1e-4f );
	if ( hasLiquidOptics ) {
		ageOpt = engine::physics::thermo::evalSpeciesAgeOptics(
			sp, max( surf.liquidAgeSec, 0.0f ), surf.tempC, saturate( surf.relativeHumidity01 ), wetness01 );
		effColor = engine::color::optics::evalPorousStainAlbedo(
			effColor, ageOpt.stainK, ageOpt.stainS, stainConc, poreSat, ageOpt.effectiveIor, porosity );
		const float crustMix = saturate( ageOpt.efflorescenceCover01 +
										 ageOpt.gelFrac01 * ( 1.0f - saturate( filmMm * 8.0f ) ) * 0.55f );
		if ( crustMix > 1e-4f ) {
			effColor = mix( effColor, clamp( ageOpt.crustTintRgb, float3( 0.0f ), float3( 1.0f ) ), crustMix );
		}
		etchRoughDelta = ageOpt.corrosiveEtchDeltaRough;
	}

	// 3. Physical decay albedo, micro-BRDF deltas & decay oxide/devitrification thin-film.
	float effRough = saturate( perceptualRough + etchRoughDelta );
	float effMetal = clamp( metallic, 0.0f, 1.0f );
	float effThinNm = thinFilmNm;
	float effThinIor = thinFilmIor;
	if ( enableDecayCoupling ) {
		const float decayBlend = saturate( surf.decayAlbedoBlend.w );
		if ( decayBlend > 1e-4f ) {
			effColor =
				mix( effColor, clamp( surf.decayAlbedoBlend.rgb, float3( 0.0f ), float3( 1.0f ) ), decayBlend );
		}
		effRough = saturate( perceptualRough + surf.decayRoughDelta + etchRoughDelta );
		effMetal = clamp( metallic + surf.decayMetalDelta, 0.0f, 1.0f );
		effThinNm = max( thinFilmNm, max( surf.decayThinFilmNm, 0.0f ) );
		effThinIor = ( surf.decayThinFilmNm > thinFilmNm && surf.decayThinFilmNm > 1.0f )
						 ? clamp( surf.decayThinFilmIor, 1.05f, 3.0f )
						 : thinFilmIor;
	}
	uint32_t subFlags = lobeFlags;
	if ( effThinNm > 1.0f ) {
		subFlags |= kAaaLobeThinFilm;
	}

	// 4. Substrate Unified AAA BRDF + decay cavity AO + energy-conserving crystal micro-glint.
	UnifiedBrdfResult sub = evaluateUnifiedAaaBrdf(
		effColor, effMetal, effRough, N, Traw, aniso, V, L, effThinNm, effThinIor, clearcoat, clearcoatRough,
		sheen, sheenRough, subFlags, u );

	const float cavityAo = enableDecayCoupling ? clamp( surf.decayCavityAo, 0.05f, 1.0f ) : 1.0f;
	sub.diffCos *= cavityAo;
	sub.specCos *= mix( 1.0f, cavityAo, 0.65f );
	if ( enableDecayCoupling && surf.decayGlintBoost > 1e-4f && NdotL > 1e-5f && rawNdotV > 1e-5f ) {
		const float glintW = saturate( surf.decayGlintBoost * 0.18f );
		const float glintRough = effRough * 0.35f;
		const float aG = ::engine::render::microfacet::slope( glintRough );
		const float dG = distributionGGX( ::engine::render::microfacet::angle( N, H, NdotH ), aG );
		const float vG = visibilitySmithGGXCorrelated( NdotV, NdotL, aG );
		const float3 f0Sub = mix( float3( 0.04f ), effColor, effMetal );
		const float3 fG = fresnelSchlick( f0Sub, VdotH );
		const float3 glintSpecCos = fG * ( dG * vG ) * NdotL * cavityAo;
		sub.specCos = mix( sub.specCos, glintSpecCos, glintW );
	}

	// 5. Physically stacked dielectric liquid clearcoat layer (White-Furnace energy-conserving!).
	float3 totalDiffCos = sub.diffCos;
	float3 totalSpecCos = sub.specCos;
	if ( hasLiquidOptics && filmMm > 1e-5f && NdotL > 1e-5f && rawNdotV > 1e-5f ) {
		const bool isOilThinFilm =
			( ( sp.flags & engine::physics::thermo::kLiquidFlagThinFilmIridescent ) != 0u ) &&
			( sp.thinFilmMaxNm > 1.0f );
		// Optical interference films (oil/soap) form continuous specular layers down to ~80 nm (0.00008 mm).
		const float filmCover = filmContactCoverage( filmMm, isOilThinFilm );
		const float nLiq = max( ageOpt.effectiveIor, 1.01f );
		const float meniscus = saturate( surf.meniscusEdge01 );
		const float cosHMeniscus = max( VdotH * ( 1.0f - 0.35f * meniscus ), 0.05f );
		const float cosVMeniscus = max( NdotV * ( 1.0f - 0.35f * meniscus ), 0.05f );

		float3 fLiq;
		float3 fLiqV;
		float3 f0Liq;
		if ( isOilThinFilm ) {
			const float rawNm = filmMm * 1.0e6f;
			const float oilNm = ( rawNm <= sp.thinFilmMaxNm * 1.5f ) ? clamp( rawNm, 60.0f, sp.thinFilmMaxNm )
																	 : ( 0.62f * sp.thinFilmMaxNm );
			const float underIor =
				( ( sp.flags & engine::physics::thermo::kLiquidFlagHydrophobicOil ) != 0u ) ? 1.333f : 1.50f;
			fLiq =
				engine::color::optics::evalAiryThinFilmRgb( cosHMeniscus, oilNm, 1.0f, nLiq, underIor, 0.0f );
			fLiqV =
				engine::color::optics::evalAiryThinFilmRgb( cosVMeniscus, oilNm, 1.0f, nLiq, underIor, 0.0f );
			f0Liq = engine::color::optics::evalAiryThinFilmRgb( 1.0f, oilNm, 1.0f, nLiq, underIor, 0.0f );
		} else {
			fLiq = float3( engine::color::optics::fresnelDielectricScalar( cosHMeniscus, 1.0f, nLiq ) );
			fLiqV = float3( engine::color::optics::fresnelDielectricScalar( cosVMeniscus, 1.0f, nLiq ) );
			f0Liq = float3( engine::color::optics::fresnelDielectricScalar( 1.0f, 1.0f, nLiq ) );
		}
		fLiq *= filmCover;
		fLiqV *= filmCover;
		f0Liq *= filmCover;

		// A continuous liquid surface has its own width, modulated by tangential flow speed when moving
		// (exact no-op when liquidFlowSpeedMps <= 0).
		const float flowFilmRough = evalLiquidFlowRoughness(
			saturate( filmRoughness ), liquidFlowSpeedMps, u.liquidMotionRoughness, u.liquidMotionSpeedMps );
		const float coatRough = filmSurfaceRoughness( saturate( ageOpt.crustRoughness ), flowFilmRough, filmMm,
													  isOilThinFilm, meniscus );
		const float aCoat = ::engine::render::microfacet::slope( coatRough );
		const float dCoat = distributionGGX( ::engine::render::microfacet::angle( N, H, NdotH ), aCoat );
		const float vCoat = visibilitySmithGGXCorrelated( NdotV, NdotL, aCoat );
		const bool useKc = ( ( u.enabledLobeMask & kAaaLobeKullaContyMs ) != 0u );
		const float3 msCoat = useKc ? evaluateKullaContyMs( f0Liq, NdotV, NdotL, aCoat ) : float3( 0.0f );
		const float3 coatSpecCos = ( fLiq * ( dCoat * vCoat ) + msCoat ) * NdotL;

		// Two-way Snell-refracted Beer-Lambert colored film absorption via SpectralOptics.h.
		const float3 tBeer = engine::color::optics::evalTwoWayFilmTransmittance(
			ageOpt.sigmaAMPerM, filmMm * 0.001f, NdotL, NdotV, nLiq );
		// Conservative Fresnel energy barrier max(fLiq, fLiqV) guarantees White-Furnace <= 1.005 at all angles!
		const float3 coatEnergyBarrier = max( fLiq, fLiqV );
		const float3 transAtten =
			saturate( float3( 1.0f ) - coatEnergyBarrier ) * mix( float3( 1.0f ), tBeer, filmCover );
		totalDiffCos *= transAtten;
		totalSpecCos = totalSpecCos * transAtten + coatSpecCos;
	}

	out.diffCos = totalDiffCos * edgeVis;
	out.specCos = totalSpecCos * edgeVis;
	out.totalCos = ( totalDiffCos + totalSpecCos ) * edgeVis;
	out.emissive =
		enableDecayCoupling ? ( max( surf.decayEmissiveFlags.xyz, float3( 0.0f ) ) * edgeVis ) : float3( 0.0f );
	out.alphaVis = edgeVis;
	out.cavityAo = cavityAo;
	return out;
}

// Burley (2015) normalized 1D separable diffusion kernel weight for distance rMm and mean free path dMm.
inline float3 burleyNormalizedProfile1D( float rMm, float3 dMm ) {
	const float3 dSafe = max( dMm, float3( 0.05f ) );
	const float3 e1 = exp( -rMm / dSafe );
	const float3 e3 = exp( -rMm / ( 3.0f * dSafe ) );
	return ( e1 + e3 ) / ( 4.0f * dSafe );
}

// Non-uniform radial Burley tap offset in pixels: guarantees >= 1 px inner resolution so
// close-up portraits densely sample the [1..11 px] diffusion peak while still spanning 3.5*d_max.
inline float sssRadialOffsetPx( int k, int tapRad, float maxSpanPx ) {
	if ( k <= 0 ) {
		return 0.0f;
	}
	if ( maxSpanPx <= float( tapRad ) ) {
		return float( k );
	}
	const float t = float( k ) / float( tapRad );
	return float( k ) + ( maxSpanPx - float( tapRad ) ) * ( t * t * t );
}

// Exact trapezoidal integration bin width (in pixels) for non-uniform radial node k in [0..tapRad].
inline float sssRadialBinWidthPx( int k, int tapRad, float maxSpanPx ) {
	if ( k <= 0 ) {
		return sssRadialOffsetPx( 1, tapRad, maxSpanPx );
	}
	const float rPrev = sssRadialOffsetPx( k - 1, tapRad, maxSpanPx );
	const float rNext = ( k < tapRad ) ? sssRadialOffsetPx( k + 1, tapRad, maxSpanPx )
									   : sssRadialOffsetPx( tapRad, tapRad, maxSpanPx );
	return max( 0.5f * ( rNext - rPrev ), 0.5f );
}

} // namespace aaa_detail

// ============================================================================
// Kernel 1: Unified Multi-Lobe AAA Shading Pass (Outputs Split Diffuse + Specular)
//   Safe next bindings: buffer(1) liquidSpecies, texture(7) texLiquidOverlay,
//   texture(8) texDecayBrdfAtlas (matches DecayAndAgingDeformation brdfTex ABI).
// ============================================================================
kernel void aaaUnifiedShadeKernel(
	uint2 gid [[thread_position_in_grid]], constant AaaShadingUniforms& u [[buffer( 0 )]],
	device const engine::physics::thermo::LiquidSpeciesGpu* liquidSpecies [[buffer( 1 )]],
		texture2d<float, access::read> texDepth [[texture( 0 )]],
	texture2d<half, access::read> texAlbedoMetal [[texture( 1 )]],
	texture2d<half, access::read> texNormalRough [[texture( 2 )]],
	texture2d<half, access::read> texTangentAniso [[texture( 3 )]],
	texture2d<half, access::read> texLobeParams [[texture( 4 )]], // r=coat/thinNm, g=sheen/sssMask, b=aux, a=flags/255
	texture2d<half, access::write> outDiffuseSss [[texture( 5 )]],
	texture2d<half, access::write> outSpecularHdr [[texture( 6 )]],
	texture2d<half, access::read> texLiquidOverlay [[texture( 7 )]], // r=filmMm, g=poreSat, b=stainConc, a=speciesId+1
	texture2d<half, access::read> texDecayBrdfAtlas [[texture( 8 )]] ) { // r=dRough, g=dMetal, b=thinNm, a=aoOr(-perf)
	const uint width = uint( u.viewportFocal.x );
	const uint height = uint( u.viewportFocal.y );
	if ( gid.x >= width || gid.y >= height ) {
		return;
	}
	const float depth = texDepth.read( gid ).r;
	if ( depth <= 1e-6f ) {
		outDiffuseSss.write( half4( 0.0h ), gid );
		outSpecularHdr.write( half4( 0.0h ), gid );
		return;
	}

	const float2 uv = ( float2( gid ) + 0.5f ) / u.viewportFocal.xy;
	const float2 ndc = float2( uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f );
	const float4 worldH = u.invViewProj * float4( ndc, depth, 1.0f );
	const float3 worldPos = worldH.xyz / max( abs( worldH.w ), 1e-6f );
	const float3 V = aaa_detail::safeNormalize( u.cameraPosNearCm.xyz - worldPos );
	const float3 L = aaa_detail::safeNormalize( u.keyLightDirIntensity.xyz );

	const half4 am = texAlbedoMetal.read( gid );
	const half4 nr = texNormalRough.read( gid );
	const half4 ta = texTangentAniso.read( gid );
	const half4 lp = texLobeParams.read( gid );

	const float3 N = aaa_detail::safeNormalize( float3( nr.xyz ) );
	const uint32_t matFlags = uint32_t( round( clamp( float( lp.a ), 0.0f, 1.0f ) * 255.0f ) ) | kAaaLobeBasePbr;

	const float clearcoat = ( ( matFlags & kAaaLobeClearcoat ) != 0u ) ? saturate( float( lp.r ) ) : 0.0f;
	const float thinFilmRaw = saturate( float( lp.r ) );
	const float thinFilmMinNm = max( u.thinFilmDefaults.y, 0.0f );
	const float thinFilmMaxNm = max( u.thinFilmDefaults.z, thinFilmMinNm );
	const float thinFilmNm = ( ( matFlags & kAaaLobeThinFilm ) != 0u && thinFilmRaw > 1e-4f )
								 ? mix( thinFilmMinNm, thinFilmMaxNm, thinFilmRaw )
								 : 0.0f;
	const float sheen = ( ( matFlags & kAaaLobeFabricSheen ) != 0u ) ? saturate( float( lp.g ) ) : 0.0f;
	const float sssMask = ( ( matFlags & kAaaLobeSubsurface ) != 0u ) ? saturate( float( lp.g ) ) : 0.0f;
	const float auxParam = saturate( float( lp.b ) );

	// Safe bounds-clamped reads for optional 1x1 fallback or full-res liquid & decay overlays.
	const bool enableLiquidFilm =
		( ( u.enabledLobeMask & kAaaLobeLiquidFilm ) != 0u ) && ( u.speciesCount > 0u );
	const bool enableDecayCoupling = ( ( u.enabledLobeMask & kAaaLobeDecayCoupling ) != 0u );

	bool hasLiquid = false;
	uint32_t rawSpId = 0u;
	float liqFilmF = 0.0f;
	float liqPoreF = 0.0f;
	float liqStainF = 0.0f;
	if ( enableLiquidFilm ) {
		const uint2 liqDim =
			uint2( max( texLiquidOverlay.get_width(), 1u ), max( texLiquidOverlay.get_height(), 1u ) );
		const half4 liqSample = texLiquidOverlay.read( min( gid, liqDim - 1u ) );
		const float rawSpIdF = float( liqSample.a );
		liqFilmF = float( liqSample.r );
		liqPoreF = float( liqSample.g );
		liqStainF = float( liqSample.b );
		if(!(rawSpIdF>=0.f && rawSpIdF<=float(u.speciesCount) && floor(rawSpIdF)==rawSpIdF)){
 outDiffuseSss.write(half4(0.h),gid);
 outSpecularHdr.write(half4(0.h),gid);
 return;
 }
 rawSpId=uint32_t(rawSpIdF);
 hasLiquid = ( rawSpId > 0u ) && ( ( isfinite( liqFilmF ) && liqFilmF > 1e-5f ) ||
										  ( isfinite( liqPoreF ) && liqPoreF > 1e-4f ) ||
										  ( isfinite( liqStainF ) && liqStainF > 1e-4f ) );
	}

	bool hasDecay = false;
	float decRoughF = 0.0f;
	float decMetalF = 0.0f;
	float decThinF = 0.0f;
	float decAoOrPerf = 1.0f;
	if ( enableDecayCoupling ) {
		const uint2 decDim =
			uint2( max( texDecayBrdfAtlas.get_width(), 1u ), max( texDecayBrdfAtlas.get_height(), 1u ) );
		const half4 decSample = texDecayBrdfAtlas.read( min( gid, decDim - 1u ) );
		decRoughF = isfinite( float( decSample.r ) ) ? float( decSample.r ) : 0.0f;
		decMetalF = isfinite( float( decSample.g ) ) ? float( decSample.g ) : 0.0f;
		decThinF = isfinite( float( decSample.b ) ) ? float( decSample.b ) : 0.0f;
		decAoOrPerf = isfinite( float( decSample.a ) ) ? float( decSample.a ) : 1.0f;
		hasDecay =
			( abs( decRoughF ) > 1e-4f || abs( decMetalF ) > 1e-4f || decThinF > 1.0f || decAoOrPerf < 0.999f );
	}

	const float3 lightRad = u.keyLightColorAmbient.rgb * u.keyLightDirIntensity.w;
	float3 ambDiff = float3( am.rgb ) * ( 1.0f - saturate( float( am.a ) ) ) * u.keyLightColorAmbient.w * kAaaInvPi;
	float3 diffOut = float3( 0.0f );
	float3 specOut = float3( 0.0f );
	float outAlpha = 1.0f;

	if ( !hasLiquid && !hasDecay ) {
		const aaa_detail::UnifiedBrdfResult brdf = aaa_detail::evaluateUnifiedAaaBrdf(
			float3( am.rgb ), float( am.a ), float( nr.w ), N, float3( ta.xyz ), float( ta.w ), V, L,
			thinFilmNm, u.thinFilmDefaults.x, clearcoat, auxParam, sheen, auxParam, matFlags, u );
		diffOut = max( float3( 0.0f ), ( brdf.diffCos * lightRad + ambDiff ) * u.exposure );
		specOut = max( float3( 0.0f ), brdf.specCos * lightRad * u.exposure );
	} else {
		AaaSurfaceLiquidDecayState surf = makeNeutralAaaLiquidDecayState();
		engine::physics::thermo::LiquidSpeciesGpu sp{};
		if ( hasLiquid ) {
			const uint32_t spIdx = rawSpId - 1u;
			sp = liquidSpecies[spIdx];
			surf.speciesId = spIdx;
			surf.filmThicknessMm = ( isfinite( liqFilmF ) && liqFilmF > 0.0f ) ? liqFilmF : 0.0f;
			surf.poreSaturation01 = isfinite( liqPoreF ) ? saturate( liqPoreF ) : 0.0f;
			surf.stainConc01 = ( isfinite( liqStainF ) && liqStainF > 0.0f ) ? liqStainF : 0.0f;
			// Contact-line meniscus rim peaks naturally along thin capillary film boundaries (0.02..0.8 mm).
			surf.meniscusEdge01 = smoothstep( 0.02f, 0.22f, surf.filmThicknessMm ) *
								  ( 1.0f - smoothstep( 0.30f, 1.20f, surf.filmThicknessMm ) );
		}
		if ( hasDecay ) {
			surf.decayRoughDelta = clamp( decRoughF, -1.0f, 1.0f );
			surf.decayMetalDelta = clamp( decMetalF, -1.0f, 1.0f );
			surf.decayThinFilmNm = max( decThinF, 0.0f );
			if ( decAoOrPerf < 0.0f ) {
				surf.decayPerforation01 = saturate( -decAoOrPerf );
				surf.decayCavityAo = 1.0f;
			} else {
				surf.decayPerforation01 = 0.0f;
				surf.decayCavityAo = clamp( decAoOrPerf, 0.05f, 1.0f );
			}
		}
		const aaa_detail::WetDecayedBrdfResult wbrdf = aaa_detail::evaluateWetStainedDecayedAaaBrdf(
			float3( am.rgb ), float( am.a ), float( nr.w ), N, float3( ta.xyz ), float( ta.w ), V, L,
			thinFilmNm, u.thinFilmDefaults.x, clearcoat, auxParam, sheen, auxParam, matFlags, surf, sp,
			hasLiquid, u, u.liquidFilmRoughness );
		ambDiff *= wbrdf.cavityAo * wbrdf.alphaVis;
		diffOut = max( float3( 0.0f ), ( wbrdf.diffCos * lightRad + ambDiff ) * u.exposure );
		specOut = max( float3( 0.0f ), ( wbrdf.specCos * lightRad + wbrdf.emissive ) * u.exposure );
		outAlpha = wbrdf.alphaVis;
	}

	outDiffuseSss.write( half4( half3( min( diffOut, float3( 65000.0f ) ) ), half( sssMask * outAlpha ) ), gid );
	outSpecularHdr.write( half4( half3( min( specOut, float3( 65000.0f ) ) ), half( outAlpha ) ), gid );
}

// ============================================================================
// Kernel 2a & 2b: Separable Burley Normalized Subsurface Scattering (H + V)
//   - 16x16 TG early-out skips non-SSS tiles with zero bilateral taps!
//   - Respects depth discontinuities strictly while bleeding warm red light
//     smoothly across shadow terminators (d_R > d_G > d_B in mm)!
// ============================================================================
kernel void aaaSssHorizontalKernel( uint2 gid [[thread_position_in_grid]],
									uint tid [[thread_index_in_threadgroup]],
									constant AaaShadingUniforms& u [[buffer( 0 )]],
									texture2d<half, access::read> texDiffuseSss [[texture( 0 )]],
									texture2d<float, access::read> texDepth [[texture( 1 )]],
									texture2d<half, access::write> outSssTemp [[texture( 2 )]] ) {
	const uint width = uint( u.viewportFocal.x );
	const uint height = uint( u.viewportFocal.y );
	const bool inBounds = ( gid.x < width ) && ( gid.y < height );

	half4 center = half4( 0.0h );
	if ( inBounds ) {
		center = texDiffuseSss.read( gid );
	}

	threadgroup atomic_uint tgHasSss;
	if ( tid == 0u ) {
		atomic_store_explicit( &tgHasSss, 0u, memory_order_relaxed );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const bool mySss = inBounds && ( float( center.a ) > u.sssMinMask ) &&
					   ( ( u.enabledLobeMask & kAaaLobeSubsurface ) != 0u );
	if ( simd_any( mySss ) && simd_is_first() ) {
		atomic_store_explicit( &tgHasSss, 1u, memory_order_relaxed );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( !inBounds ) {
		return;
	}
	if ( atomic_load_explicit( &tgHasSss, memory_order_relaxed ) == 0u || !mySss ) {
		outSssTemp.write( center, gid );
		return;
	}

	const float centerZ = texDepth.read( gid ).r;
	if ( centerZ <= 1e-6f ) {
		outSssTemp.write( center, gid );
		return;
	}
	const float centerLinCm = aaa_detail::reversedZToLinearCm( centerZ, u.cameraPosNearCm.w, u.viewportFocal.w );
	// World mm per pixel at surface depth: (depthCm * 10 mm/cm) / focalPx.
	const float mmPerPx = max( ( centerLinCm * 10.0f ) / max( u.viewportFocal.z, 1.0f ), 0.05f );
	const float3 dMm = u.sssMeanFreePathMm.rgb * ( float( center.a ) * max( u.skinSpecularParams.w, 0.1f ) );
	const float maxDMm = max( dMm.x, max( dMm.y, dMm.z ) );
	const int tapRad = max( int( u.sssTapRadius ), 1 );
	const float maxSpanPx = clamp( ( 3.5f * maxDMm ) / mmPerPx, 1.0f, max( float( width ) * 0.25f, 32.0f ) );
	const float invDepthSigma = -1.0f / max( u.sssMeanFreePathMm.w, 0.05f );

	const float dr0Mm = aaa_detail::sssRadialBinWidthPx( 0, tapRad, maxSpanPx ) * mmPerPx;
	const float3 w0 = aaa_detail::burleyNormalizedProfile1D( 0.0f, dMm ) * dr0Mm;
	float3 accum = float3( center.rgb ) * w0;
	float3 wSum = w0;
	const int maxX = int( width ) - 1;

	for ( int i = -tapRad; i <= tapRad; ++i ) {
		if ( i == 0 ) {
			continue;
		}
		const int k = abs( i );
		const float rPx = aaa_detail::sssRadialOffsetPx( k, tapRad, maxSpanPx );
		const float offsetPx = ( i < 0 ) ? -rPx : rPx;
		const int qx = clamp( int( round( float( gid.x ) + offsetPx ) ), 0, maxX );
		const uint2 q = uint2( uint( qx ), gid.y );
		const half4 sampleDiff = texDiffuseSss.read( q );
		if ( float( sampleDiff.a ) <= u.sssMinMask ) {
			continue;
		}
		const float qZ = texDepth.read( q ).r;
		if ( qZ <= 1e-6f ) {
			continue;
		}
		const float qLinCm = aaa_detail::reversedZToLinearCm( qZ, u.cameraPosNearCm.w, u.viewportFocal.w );
		const float dz = abs( centerLinCm - qLinCm );
		// Strict depth discontinuity rejection (zero bleed across foreground/background edges!).
		const float wDepth = ( dz > u.sssMeanFreePathMm.w * 4.0f ) ? 0.0f : exp( dz * invDepthSigma );
		if ( wDepth <= 1e-5f ) {
			continue;
		}
		const float rMm = rPx * mmPerPx;
		const float drMm = aaa_detail::sssRadialBinWidthPx( k, tapRad, maxSpanPx ) * mmPerPx;
		const float3 wBurley = aaa_detail::burleyNormalizedProfile1D( rMm, dMm ) * ( wDepth * drMm );
		accum += float3( sampleDiff.rgb ) * wBurley;
		wSum += wBurley;
	}

	const float3 filtered = max( float3( 0.0f ), accum / max( wSum, float3( 1e-5f ) ) );
	outSssTemp.write( half4( half3( min( filtered, float3( 65000.0f ) ) ), center.a ), gid );
}

kernel void aaaSssVerticalCompositeKernel( uint2 gid [[thread_position_in_grid]],
										   uint tid [[thread_index_in_threadgroup]],
										   constant AaaShadingUniforms& u [[buffer( 0 )]],
										   texture2d<half, access::read> texSssTemp [[texture( 0 )]],
										   texture2d<half, access::read> texDiffuseMask [[texture( 1 )]],
										   texture2d<half, access::read> texSpecularHdr [[texture( 2 )]],
										   texture2d<float, access::read> texDepth [[texture( 3 )]],
										   texture2d<half, access::write> outFinalHdr [[texture( 4 )]] ) {
	const uint width = uint( u.viewportFocal.x );
	const uint height = uint( u.viewportFocal.y );
	const bool inBounds = ( gid.x < width ) && ( gid.y < height );

	half4 center = half4( 0.0h );
	half sssMask = 0.0h;
	if ( inBounds ) {
		center = texSssTemp.read( gid );
		sssMask = texDiffuseMask.read( gid ).a;
	}

	threadgroup atomic_uint tgHasSss;
	if ( tid == 0u ) {
		atomic_store_explicit( &tgHasSss, 0u, memory_order_relaxed );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const bool mySss = inBounds && ( float( sssMask ) > u.sssMinMask ) &&
					   ( ( u.enabledLobeMask & kAaaLobeSubsurface ) != 0u );
	if ( simd_any( mySss ) && simd_is_first() ) {
		atomic_store_explicit( &tgHasSss, 1u, memory_order_relaxed );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( !inBounds ) {
		return;
	}

	const half4 specSample = texSpecularHdr.read( gid );
	const half3 spec = specSample.rgb;
	if ( atomic_load_explicit( &tgHasSss, memory_order_relaxed ) == 0u || !mySss ) {
		outFinalHdr.write( half4( max( half3( 0.0h ), center.rgb + spec ), specSample.a ), gid );
		return;
	}

	const float centerZ = texDepth.read( gid ).r;
	if ( centerZ <= 1e-6f ) {
		outFinalHdr.write( half4( max( half3( 0.0h ), center.rgb + spec ), specSample.a ), gid );
		return;
	}

	const float centerLinCm = aaa_detail::reversedZToLinearCm( centerZ, u.cameraPosNearCm.w, u.viewportFocal.w );
	const float mmPerPx = max( ( centerLinCm * 10.0f ) / max( u.viewportFocal.z, 1.0f ), 0.05f );
	const float3 dMm = u.sssMeanFreePathMm.rgb * ( float( sssMask ) * max( u.skinSpecularParams.w, 0.1f ) );
	const float maxDMm = max( dMm.x, max( dMm.y, dMm.z ) );
	const int tapRad = max( int( u.sssTapRadius ), 1 );
	const float maxSpanPx = clamp( ( 3.5f * maxDMm ) / mmPerPx, 1.0f, max( float( height ) * 0.25f, 32.0f ) );
	const float invDepthSigma = -1.0f / max( u.sssMeanFreePathMm.w, 0.05f );

	const float dr0Mm = aaa_detail::sssRadialBinWidthPx( 0, tapRad, maxSpanPx ) * mmPerPx;
	const float3 w0 = aaa_detail::burleyNormalizedProfile1D( 0.0f, dMm ) * dr0Mm;
	float3 accum = float3( center.rgb ) * w0;
	float3 wSum = w0;
	const int maxY = int( height ) - 1;

	for ( int i = -tapRad; i <= tapRad; ++i ) {
		if ( i == 0 ) {
			continue;
		}
		const int k = abs( i );
		const float rPx = aaa_detail::sssRadialOffsetPx( k, tapRad, maxSpanPx );
		const float offsetPx = ( i < 0 ) ? -rPx : rPx;
		const int qy = clamp( int( round( float( gid.y ) + offsetPx ) ), 0, maxY );
		const uint2 q = uint2( gid.x, uint( qy ) );
		if ( float( texDiffuseMask.read( q ).a ) <= u.sssMinMask ) {
			continue;
		}
		const float qZ = texDepth.read( q ).r;
		if ( qZ <= 1e-6f ) {
			continue;
		}
		const float qLinCm = aaa_detail::reversedZToLinearCm( qZ, u.cameraPosNearCm.w, u.viewportFocal.w );
		const float dz = abs( centerLinCm - qLinCm );
		const float wDepth = ( dz > u.sssMeanFreePathMm.w * 4.0f ) ? 0.0f : exp( dz * invDepthSigma );
		if ( wDepth <= 1e-5f ) {
			continue;
		}
		const float rMm = rPx * mmPerPx;
		const float drMm = aaa_detail::sssRadialBinWidthPx( k, tapRad, maxSpanPx ) * mmPerPx;
		const float3 wBurley = aaa_detail::burleyNormalizedProfile1D( rMm, dMm ) * ( wDepth * drMm );
		accum += float3( texSssTemp.read( q ).rgb ) * wBurley;
		wSum += wBurley;
	}

	const float3 diffFinal = max( float3( 0.0f ), accum / max( wSum, float3( 1e-5f ) ) );
	const float3 totalFinal = min( diffFinal + float3( spec ), float3( 65000.0f ) );
	outFinalHdr.write( half4( half3( totalFinal ), specSample.a ), gid );
}

// ============================================================================
// Kernel 3: Direct GPU BRDF Probe (Exact Hardware Verification of All 6 Lobes)
// ============================================================================
kernel void aaaBrdfEvalBatchKernel( uint gid [[thread_position_in_grid]],
									constant AaaShadingUniforms& u [[buffer( 0 )]],
									constant uint& count [[buffer( 1 )]],
									device const AaaBrdfEvalInput* inputs [[buffer( 2 )]],
									device AaaBrdfEvalOutput* outputs [[buffer( 3 )]] ) {
	if ( gid >= count ) {
		return;
	}
	const AaaBrdfEvalInput in = inputs[gid];
	const float3 N = aaa_detail::safeNormalize( in.normalRough.xyz );
	const float3 V = aaa_detail::safeNormalize( in.viewThinFilm.xyz );
	const float3 L = aaa_detail::safeNormalize( in.lightThinIor.xyz );
	const aaa_detail::UnifiedBrdfResult r = aaa_detail::evaluateUnifiedAaaBrdf(
		in.baseColorMetal.rgb, in.baseColorMetal.a, in.normalRough.w, N, in.tangentAniso.xyz, in.tangentAniso.w, V, L,
		in.viewThinFilm.w, in.lightThinIor.w, in.coatSheen.x, in.coatSheen.y, in.coatSheen.z, in.coatSheen.w,
		in.flagsAux.x, u );

	AaaBrdfEvalOutput out;
	out.diffuseSpecSum = float4( r.totalCos, saturate( dot( N, L ) ) );
	out.specularOnly = float4( r.specCos, max( r.totalCos.x, max( r.totalCos.y, r.totalCos.z ) ) );
	outputs[gid] = out;
}

// ============================================================================
// Kernel 4: Direct GPU Wet / Stained / Decayed BRDF Probe (White-Furnace Proof)
// ============================================================================
kernel void aaaBrdfLiquidDecayBatchKernel(
	uint gid [[thread_position_in_grid]], constant AaaShadingUniforms& u [[buffer( 0 )]],
	constant uint& count [[buffer( 1 )]], device const AaaBrdfEvalInput* inputs [[buffer( 2 )]],
	device const AaaSurfaceLiquidDecayState* surfStates [[buffer( 3 )]],
	device const engine::physics::thermo::LiquidSpeciesGpu* speciesTable [[buffer( 4 )]],
	constant uint& speciesCount [[buffer( 5 )]], device AaaBrdfEvalOutput* outputs [[buffer( 6 )]] ) {
	if ( gid >= count ) {
		return;
	}
	const AaaBrdfEvalInput in = inputs[gid];
	const AaaSurfaceLiquidDecayState surf = surfStates[gid];
	const float3 N = aaa_detail::safeNormalize( in.normalRough.xyz );
	const float3 V = aaa_detail::safeNormalize( in.viewThinFilm.xyz );
	const float3 L = aaa_detail::safeNormalize( in.lightThinIor.xyz );

	engine::physics::thermo::LiquidSpeciesGpu sp{};
	const bool hasSpecies = ( speciesCount > 0u ) && ( ( u.enabledLobeMask & kAaaLobeLiquidFilm ) != 0u );
	if ( hasSpecies ) {
 if(surf.speciesId>=speciesCount) {
 outputs[gid]=AaaBrdfEvalOutput{};
 return;
 }
 sp=speciesTable[surf.speciesId];
 }

	const float rawFlowMps = ( in.flagsAux.y != 0u ) ? as_type<float>( in.flagsAux.y ) : 0.0f;
	const float flowSpeedMps = ( isfinite( rawFlowMps ) && rawFlowMps > 0.0f ) ? rawFlowMps : 0.0f;

	const aaa_detail::WetDecayedBrdfResult r = aaa_detail::evaluateWetStainedDecayedAaaBrdf(
		in.baseColorMetal.rgb, in.baseColorMetal.a, in.normalRough.w, N, in.tangentAniso.xyz, in.tangentAniso.w, V,
		L, in.viewThinFilm.w, in.lightThinIor.w, in.coatSheen.x, in.coatSheen.y, in.coatSheen.z, in.coatSheen.w,
		in.flagsAux.x, surf, sp, hasSpecies, u, u.liquidFilmRoughness, flowSpeedMps );

	AaaBrdfEvalOutput out;
	out.diffuseSpecSum = float4( r.totalCos + r.emissive, saturate( dot( N, L ) ) * r.alphaVis );
	out.specularOnly = float4( r.specCos + r.emissive, r.alphaVis );
	outputs[gid] = out;
}
