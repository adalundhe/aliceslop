#pragma once
// Frontier Generative Adaptive Music Engine, Real-Time Phoneme/Viseme FACS Lip-Sync
// Analyzer & Physical Acoustic Medium-Transition DSP — Pure C++20 POD & Physics ABI.
//
// Zero Objective-C / Metal / Game dependencies. Strictly trivially copyable POD
// types for lock-free audio-thread state exchange and analytical acoustics formulas.

#include <cmath>
#include <cstdint>

namespace engine {
namespace audio {
namespace frontier {

inline constexpr float kGenAudioPi = 3.14159265358979323846f;
inline constexpr float kGenAudioTwoPi = 6.28318530717958647692f;
inline constexpr float kGenAudioHalfPi = 1.57079632679489661923f;
inline constexpr double kGenAudioPiD = 3.14159265358979323846;
inline constexpr double kGenAudioTwoPiD = 6.28318530717958647692;

// Standard physical acoustics reference constants (20 C, 1 atm, ISO/Kinsler & Frey).
inline constexpr float kAirSpeedOfSoundMps = 343.0f;
inline constexpr float kAirDensityKgM3 = 1.2041f;
inline constexpr float kAirAcousticImpedanceRayl = 413.0f;
inline constexpr float kWaterSpeedOfSoundMps = 1480.0f;
inline constexpr float kWaterDensityKgM3 = 998.2f;
inline constexpr float kSeawaterSpeedOfSoundMps = 1522.0f;
inline constexpr float kSeawaterDensityKgM3 = 1025.0f;
inline constexpr float kConcreteSpeedOfSoundMps = 3400.0f;
inline constexpr float kConcreteDensityKgM3 = 2400.0f;

// ============================================================================
// 1. Beat/Bar-Quantized Adaptive Music & Procedural Synth POD Types
// ============================================================================

inline constexpr uint32_t kVerticalRemixStemCount = 5u;

enum class GenerativeMusicStem : uint8_t {
	Ambient = 0u,
	Exploration = 1u,
	Tension = 2u,
	Combat = 3u,
	Boss = 4u,
	Count = 5u,
};

enum class GenerativeMusicSectionId : uint8_t {
	Ambient = 0u,
	Exploration = 1u,
	Tension = 2u,
	Combat = 3u,
	Boss = 4u,
	Bridge = 5u,
	Victory = 6u,
	Count = 7u,
};

enum class MusicalQuantizeGrid : uint8_t {
	Immediate = 0u,
	NextSubdivision = 1u,
	NextBeat = 2u,
	NextBar = 3u,
};

enum class MusicalScaleKind : uint8_t {
	Major = 0u,
	NaturalMinor = 1u,
	Dorian = 2u,
	Phrygian = 3u,
	Lydian = 4u,
	Mixolydian = 5u,
	HarmonicMinor = 6u,
	PentatonicMinor = 7u,
	Count = 8u,
};

enum class SynthWaveform : uint8_t {
	Sine = 0u,
	Saw = 1u,
	Square = 2u,
	Triangle = 3u,
	Count = 4u,
};

enum class PercussionVoiceKind : uint8_t {
	Kick = 0u,
	Snare = 1u,
	HiHatClosed = 2u,
	HiHatOpen = 3u,
	Rim = 4u,
	Count = 5u,
};

enum class SvfFilterMode : uint8_t {
	LowPass = 0u,
	BandPass = 1u,
	HighPass = 2u,
	Notch = 3u,
};

enum class ArpPatternKind : uint8_t {
	Up = 0u,
	Down = 1u,
	UpDown = 2u,
	Broken = 3u,
};

struct MusicalClockState {
	uint64_t samplePosition = 0u;
	uint32_t sampleRateHz = 48000u;
	uint32_t beatsPerBar = 4u;
	uint32_t beatUnit = 4u;
	uint32_t subdivisionsPerBeat = 4u;
	float bpm = 120.0f;
	uint64_t barIndex = 0u;
	uint32_t beatInBar = 0u;
	uint32_t subdivisionInBeat = 0u;
	uint64_t totalBeats = 0u;
	uint64_t totalSubdivisions = 0u;
	double beatPhase01 = 0.0;
	double barPhase01 = 0.0;
	double samplesPerBeatExact = 24000.0;
	double samplesPerBarExact = 96000.0;
	uint64_t nextSubdivisionSample = 6000u;
	uint64_t nextBeatSample = 24000u;
	uint64_t nextBarSample = 96000u;
};

struct VerticalRemixState {
	float intensity01 = 0.0f;
	float stemTargetGains[kVerticalRemixStemCount]{ 1.0f, 0.0f, 0.0f, 0.0f, 0.0f };
	float stemCurrentGains[kVerticalRemixStemCount]{ 1.0f, 0.0f, 0.0f, 0.0f, 0.0f };
	float sumSquaredGain = 1.0f;
	uint8_t customMixActive = 0u;
	uint8_t pad[3]{};
};

struct HorizontalTransitionTelemetry {
	GenerativeMusicSectionId activeSection = GenerativeMusicSectionId::Ambient;
	GenerativeMusicSectionId pendingSection = GenerativeMusicSectionId::Ambient;
	uint8_t hasPendingTransition = 0u;
	uint8_t stingerActive = 0u;
	uint8_t tailOverlapActive = 0u;
	uint8_t pad[3]{};
	uint64_t transitionScheduledSample = 0u;
	uint64_t lastTransitionSample = 0u;
	int64_t lastTransitionDriftSamples = 0;
	uint64_t stingerTriggerSample = 0u;
	uint32_t tailRemainingSamples = 0u;
	uint32_t transitionsCompleted = 0u;
	uint32_t stingersTriggered = 0u;
};

struct SectionMusicalSpec {
	uint8_t rootMidiNote = 50u; // D3
	MusicalScaleKind scale = MusicalScaleKind::Dorian;
	uint8_t chordDegrees[4]{ 0u, 5u, 3u, 4u };
	ArpPatternKind arpPattern = ArpPatternKind::Up;
	uint8_t pad0 = 0u;
	uint16_t kickMask16 = 0x1111u;
	uint16_t snareMask16 = 0x1010u;
	uint16_t hatMask16 = 0x5555u;
	float filterCutoffHz = 2800.0f;
	float pluckDamping = 0.995f;
};

// ============================================================================
// 2. Real-Time Phoneme / 15-Viseme & FACS Lip-Sync POD Types
// ============================================================================

inline constexpr uint32_t kOculusVisemeCount = 15u;

// Canonical 15 Oculus / MPEG-4 visemes.
enum class VisemeId : uint8_t {
	sil = 0u,
	PP = 1u,
	FF = 2u,
	TH = 3u,
	DD = 4u,
	kk = 5u,
	CH = 6u,
	SS = 7u,
	nn = 8u,
	RR = 9u,
	aa = 10u,
	E = 11u,
	ih = 12u,
	oh = 13u,
	ou = 14u,
	Count = 15u,
};

struct VisemeWeights {
	float weights[kOculusVisemeCount]{ 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
									   0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
	VisemeId dominantViseme = VisemeId::sil;
	uint8_t pad[3]{};
	float dominantWeight = 1.0f;
	float speechConfidence01 = 0.0f;
};

// Mapped FACS facial rig blend weights (strictly [0, 1], compatible with FacsActionUnit).
struct FacsLipSyncWeights {
	float jawDrop = 0.0f;		  // AU26_JawDrop
	float mouthStretch = 0.0f;	  // AU27_MouthStretch
	float lipsPart = 0.0f;		  // AU25_LipsPart
	float lipFunnel = 0.0f;		  // AU22_LipFunneler
	float lipPucker = 0.0f;		  // AU18_LipPuckerer
	float lipStretch = 0.0f;	  // AU20_LipStretcher
	float lipCornerPull = 0.0f;	  // AU12_LipCornerPuller
	float lipPress = 0.0f;		  // AU24_LipPressor
	float lipTighten = 0.0f;	  // AU23_LipTightener
	float lipSuck = 0.0f;		  // AU28_LipSuck
	float upperLipRaise = 0.0f;	  // AU10_UpperLipRaiser
	float lowerLipDepress = 0.0f; // AU16_LowerLipDepressor
	float chinRaise = 0.0f;		  // AU17_ChinRaiser
	float tongueTipUp = 0.0f;	  // TongueTipUp
	float tongueBodyHigh = 0.0f;  // TongueBodyHigh
	float tongueRetract = 0.0f;	  // TongueRetract
	float lipProtrusion = 0.0f;	  // LipProtrusion
	float bilabialSeal = 0.0f;	  // StickyLipSealCenter / bilabialClosureCmd
};

struct SpeechFrameFeatures {
	float rmsEnergy = 0.0f;
	float peakAmplitude = 0.0f;
	float zeroCrossingRateHz = 0.0f;
	float spectralCentroidHz = 0.0f;
	float lowBandEnergy = 0.0f;
	float midBandEnergy = 0.0f;
	float highBandEnergy = 0.0f;
	float lowBandRatio = 0.0f;
	float midBandRatio = 0.0f;
	float highBandRatio = 0.0f;
	float f1EstHz = 500.0f;
	float f2EstHz = 1500.0f;
	float f3EstHz = 2600.0f;
	float onsetStrength01 = 0.0f;
	float spectralFlux = 0.0f;
	float voicedProbability01 = 0.0f;
};

struct TimedVisemeCue {
	float startTimeSec = 0.0f;
	float durationSec = 0.08f;
	float weight = 1.0f;
	float blendInSec = 0.02f;
	float blendOutSec = 0.03f;
	VisemeId viseme = VisemeId::sil;
	uint8_t pad[3]{};
};

// ============================================================================
// 3. Physical Acoustic Medium-Transition POD Types & Exact Analytical Formulas
// ============================================================================

enum class AcousticMediumKind : uint8_t {
	Air = 0u,
	Water = 1u,
	Seawater = 2u,
	SolidWall = 3u,
	Vacuum = 4u,
	Custom = 5u,
};

struct AcousticMediumProperties {
	AcousticMediumKind kind = AcousticMediumKind::Air;
	uint8_t pad[3]{};
	float densityKgM3 = kAirDensityKgM3;
	float speedOfSoundMps = kAirSpeedOfSoundMps;
	float acousticImpedanceRayl = kAirAcousticImpedanceRayl;
	float salinityPpt = 0.0f;
	float temperatureC = 20.0f;
	float ph = 8.0f;
	float humidity01 = 0.50f;
	float surfaceMassKgM2 = 0.0f;

	[[nodiscard]] static constexpr AcousticMediumProperties air( float speedOfSoundMps = kAirSpeedOfSoundMps,
																 float densityKgM3 = kAirDensityKgM3,
																 float humidity01 = 0.50f,
																 float temperatureC = 20.0f ) noexcept {
		AcousticMediumProperties m{};
		m.kind = AcousticMediumKind::Air;
		m.densityKgM3 = densityKgM3;
		m.speedOfSoundMps = speedOfSoundMps;
		m.acousticImpedanceRayl = densityKgM3 * speedOfSoundMps;
		m.humidity01 = humidity01;
		m.temperatureC = temperatureC;
		return m;
	}

	[[nodiscard]] static constexpr AcousticMediumProperties
	water( float speedOfSoundMps = kWaterSpeedOfSoundMps, float densityKgM3 = kWaterDensityKgM3,
		   float salinityPpt = 0.0f, float temperatureC = 20.0f, float ph = 8.0f ) noexcept {
		AcousticMediumProperties m{};
		m.kind = ( salinityPpt > 1.0f ) ? AcousticMediumKind::Seawater : AcousticMediumKind::Water;
		m.densityKgM3 = densityKgM3;
		m.speedOfSoundMps = speedOfSoundMps;
		m.acousticImpedanceRayl = densityKgM3 * speedOfSoundMps;
		m.salinityPpt = salinityPpt;
		m.temperatureC = temperatureC;
		m.ph = ph;
		return m;
	}

	[[nodiscard]] static constexpr AcousticMediumProperties
	seawater( float temperatureC = 20.0f, float salinityPpt = 35.0f, float ph = 8.0f ) noexcept {
		return water( kSeawaterSpeedOfSoundMps, kSeawaterDensityKgM3, salinityPpt, temperatureC, ph );
	}

	[[nodiscard]] static constexpr AcousticMediumProperties
	solidWall( float surfaceMassKgM2 = 60.0f, float densityKgM3 = kConcreteDensityKgM3,
			   float speedOfSoundMps = kConcreteSpeedOfSoundMps ) noexcept {
		AcousticMediumProperties m{};
		m.kind = AcousticMediumKind::SolidWall;
		m.densityKgM3 = densityKgM3;
		m.speedOfSoundMps = speedOfSoundMps;
		m.acousticImpedanceRayl = densityKgM3 * speedOfSoundMps;
		m.surfaceMassKgM2 = surfaceMassKgM2;
		return m;
	}

	[[nodiscard]] static constexpr AcousticMediumProperties vacuum() noexcept {
		AcousticMediumProperties m{};
		m.kind = AcousticMediumKind::Vacuum;
		m.densityKgM3 = 0.0f;
		m.speedOfSoundMps = 0.0f;
		m.acousticImpedanceRayl = 0.0f;
		return m;
	}
};

struct MediumTransitionParams {
	AcousticMediumProperties sourceMedium = AcousticMediumProperties::air();
	AcousticMediumProperties listenerMedium = AcousticMediumProperties::air();
	float propagationDistanceM = 5.0f;
	float interveningWallSurfaceMassKgM2 = 0.0f; // > 0 applies solid-wall mass law TL ~ 20*log10(m*f)
	float submersionDepth01 = 0.0f;				 // [0..1] underwater submersion low-pass blend
	float sourceVelocityTowardListenerMps = 0.0f;
	float listenerVelocityTowardSourceMps = 0.0f;
	float boneConductionMix01 = 0.0f;
	float bubbleModDepth01 = 0.0f;
	float bubbleRateHz = 5.5f;
	float bubbleResonanceHz = 820.0f;
};

struct MediumTransitionTelemetry {
	double energyTransmissionCoeff = 1.0; // Exact T = 4*Z1*Z2 / (Z1+Z2)^2
	double amplitudeTransmissionGain = 1.0;
	double reflectedEnergyCoeff = 0.0;
	double dopplerPitchRatio = 1.0;
	float sourceSpeedOfSoundMps = kAirSpeedOfSoundMps;
	float listenerSpeedOfSoundMps = kAirSpeedOfSoundMps;
	float absorptionDbAt200Hz = 0.0f;
	float absorptionDbAt1kHz = 0.0f;
	float absorptionDbAt8kHz = 0.0f;
	float wallMassLawLossDbAt200Hz = 0.0f;
	float wallMassLawLossDbAt1kHz = 0.0f;
	float wallMassLawLossDbAt8kHz = 0.0f;
	float submersionCutoffHz = 20000.0f;
	uint8_t isVacuumPath = 0u;
	uint8_t pad[3]{};
};

// ============================================================================
// Pure Analytical Acoustics & Music Math Helpers
// ============================================================================

[[nodiscard]] inline float midiNoteToHz( float midiNote ) noexcept {
	return 440.0f * std::pow( 2.0f, ( midiNote - 69.0f ) / 12.0f );
}

[[nodiscard]] inline constexpr double computeAcousticImpedanceRayl( double densityKgM3,
																	double speedOfSoundMps ) noexcept {
	if ( densityKgM3 <= 0.0 || speedOfSoundMps <= 0.0 )
		return 0.0;
	return densityKgM3 * speedOfSoundMps;
}

// Exact normal-incidence Fresnel acoustic intensity transmission coefficient:
//   T = 4 * Z1 * Z2 / (Z1 + Z2)^2
// Returns 0.0 when either medium is vacuum (Z <= 0), 1.0 when Z1 == Z2 > 0.
[[nodiscard]] inline double computeFresnelAcousticTransmission( double z1Rayl, double z2Rayl ) noexcept {
	if ( !( z1Rayl > 0.0 ) || !( z2Rayl > 0.0 ) || !std::isfinite( z1Rayl ) || !std::isfinite( z2Rayl ) )
		return 0.0;
	const double sum = z1Rayl + z2Rayl;
	const double t = ( 4.0 * z1Rayl * z2Rayl ) / ( sum * sum );
	return ( t < 0.0 ) ? 0.0 : ( t > 1.0 ? 1.0 : t );
}

[[nodiscard]] inline double computeFresnelAmplitudeGain( double z1Rayl, double z2Rayl ) noexcept {
	return std::sqrt( computeFresnelAcousticTransmission( z1Rayl, z2Rayl ) );
}

// Thorp / Francois-Garrison acoustic absorption in water (dB / km) at frequency freqHz.
// Scales ionic relaxation terms smoothly with salinityPpt while preserving pure-water Stokes viscosity.
[[nodiscard]] inline double computeThorpWaterAbsorptionDbPerKm( double freqHz, double temperatureC = 20.0,
																double salinityPpt = 0.0,
																double ph = 8.0 ) noexcept {
	if ( !( freqHz > 0.0 ) || !std::isfinite( freqHz ) )
		return 0.0;
	const double fHz = ( freqHz > 1.0e6 ) ? 1.0e6 : freqHz;
	const double fKhz = fHz * 0.001;
	const double f2 = fKhz * fKhz;
	const double salClamped = std::isfinite( salinityPpt )
								  ? ( salinityPpt < 0.0 ? 0.0 : ( salinityPpt > 50.0 ? 50.0 : salinityPpt ) )
								  : 0.0;
	const double salNorm = salClamped / 35.0;
	const double tempClamped =
		std::isfinite( temperatureC )
			? ( temperatureC < -5.0 ? -5.0 : ( temperatureC > 60.0 ? 60.0 : temperatureC ) )
			: 20.0;
	const double phClamped = std::isfinite( ph ) ? ( ph < 5.0 ? 5.0 : ( ph > 10.0 ? 10.0 : ph ) ) : 8.0;
	const double phFactor = std::pow( 10.0, 0.78 * ( phClamped - 8.0 ) );

	// Boric acid relaxation (~1 kHz) & MgSO4 relaxation (~64 kHz) scale with salinity.
	const double boric = salNorm * phFactor * ( 0.11 * f2 ) / ( 1.0 + f2 );
	const double mgso4 = salNorm * ( 44.0 * f2 ) / ( 4100.0 + f2 );
	// Pure water Stokes viscous absorption (decreases modestly with warming).
	const double viscTempScale = 1.0 - 0.015 * ( tempClamped - 20.0 );
	const double pureWater = ( 2.75e-4 * f2 ) * ( viscTempScale > 0.4 ? viscTempScale : 0.4 );
	const double lowFreqFloor = salNorm * 0.003;
	const double total = boric + mgso4 + pureWater + lowFreqFloor;
	return ( std::isfinite( total ) && total > 0.0 ) ? total : 0.0;
}

// ISO 9613-1 / Stokes-Kirchhoff frequency-dependent air absorption (dB / m).
[[nodiscard]] inline double computeAirStokesAbsorptionDbPerM( double freqHz, double humidity01 = 0.50,
															  double temperatureC = 20.0 ) noexcept {
	if ( !( freqHz > 0.0 ) || !std::isfinite( freqHz ) )
		return 0.0;
	const double fHz = ( freqHz > 1.0e6 ) ? 1.0e6 : freqHz;
	const double tempClamped =
		std::isfinite( temperatureC )
			? ( temperatureC < -60.0 ? -60.0 : ( temperatureC > 80.0 ? 80.0 : temperatureC ) )
			: 20.0;
	const double humClamped = std::isfinite( humidity01 )
								  ? ( humidity01 < 0.01 ? 0.01 : ( humidity01 > 1.0 ? 1.0 : humidity01 ) )
								  : 0.50;
	const double T = tempClamped + 273.15;
	const double T0 = 293.15;
	const double T01 = 273.16;
	const double rhPct = humClamped * 100.0;
	const double psatRatio = std::pow( 10.0, -6.8346 * std::pow( T01 / T, 1.261 ) + 4.6151 );
	const double h = rhPct * psatRatio; // molar concentration of water vapor (%)
	const double frO = 24.0 + 4.04e4 * h * ( 0.02 + h ) / ( 0.391 + h );
	const double frN = std::pow( T / T0, -0.5 ) *
					   ( 9.0 + 280.0 * h * std::exp( -4.170 * ( std::pow( T / T0, -1.0 / 3.0 ) - 1.0 ) ) );
	const double f2 = fHz * fHz;
	const double classical = 1.84e-11 * std::sqrt( T / T0 );
	const double vibO = 0.01275 * std::exp( -2239.1 / T ) / ( frO + f2 / frO );
	const double vibN = 0.1068 * std::exp( -3352.0 / T ) / ( frN + f2 / frN );
	const double alphaDbPerM = 8.686 * f2 * ( classical + std::pow( T / T0, -2.5 ) * ( vibO + vibN ) );
	return ( std::isfinite( alphaDbPerM ) && alphaDbPerM > 0.0 ) ? alphaDbPerM : 0.0;
}

// Exact normal-incidence limp-wall mass law transmission loss (dB):
//   TL(f, m) = 10 * log10(1 + (pi * f * m / Z_ref)^2)  [~ 20 * log10(m * f) - 42.38 dB in air]
[[nodiscard]] inline double
computeSolidWallMassLawLossDb( double surfaceMassKgM2, double freqHz,
							   double referenceImpedanceRayl = kAirAcousticImpedanceRayl ) noexcept {
	if ( !( surfaceMassKgM2 > 0.0 ) || !( freqHz > 0.0 ) || !( referenceImpedanceRayl > 0.0 ) ||
		 !std::isfinite( surfaceMassKgM2 ) || !std::isfinite( freqHz ) ||
		 !std::isfinite( referenceImpedanceRayl ) )
		return 0.0;
	const double x = ( kGenAudioPiD * freqHz * surfaceMassKgM2 ) / referenceImpedanceRayl;
	const double tl = 20.0 * std::log10( std::hypot( 1.0, x ) );
	return ( std::isfinite( tl ) && tl > 0.0 ) ? tl : 0.0;
}

// Exact classical acoustic Doppler frequency ratio f_obs / f_src across media:
//   r = (1 + v_listenerTowardSource / c_listener) / (1 - v_sourceTowardListener / c_source)
// Returns 0.0 in vacuum (c <= 0); clamps safely away from sonic singularity.
[[nodiscard]] inline double computeMediumDopplerRatio( double sourceSpeedOfSoundMps,
													   double listenerSpeedOfSoundMps,
													   double sourceVelTowardListenerMps,
													   double listenerVelTowardSourceMps,
													   double maxPitchRatio = 2.0 ) noexcept {
	if ( !( sourceSpeedOfSoundMps > 0.0 ) || !( listenerSpeedOfSoundMps > 0.0 ) ||
		 !std::isfinite( sourceSpeedOfSoundMps ) || !std::isfinite( listenerSpeedOfSoundMps ) )
		return 0.0;
	const double maxR = ( maxPitchRatio > 1.01 ) ? maxPitchRatio : 1.01;
	const double minR = 1.0 / maxR;
	const double vSrc = std::isfinite( sourceVelTowardListenerMps ) ? sourceVelTowardListenerMps : 0.0;
	const double vLst = std::isfinite( listenerVelTowardSourceMps ) ? listenerVelTowardSourceMps : 0.0;
	const double srcMach = vSrc / sourceSpeedOfSoundMps;
	const double lstMach = vLst / listenerSpeedOfSoundMps;
	const double denom = ( 1.0 - srcMach > 0.05 ) ? ( 1.0 - srcMach ) : 0.05;
	const double numer = ( 1.0 + lstMach > 0.05 ) ? ( 1.0 + lstMach ) : 0.05;
	const double ratio = numer / denom;
	return ( ratio < minR ) ? minR : ( ratio > maxR ? maxR : ratio );
}

} // namespace frontier
} // namespace audio
} // namespace engine
