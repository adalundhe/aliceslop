#pragma once

// Virtual Production LiveLink: backed by the engine's LiveLinkAndVirtualProduction
// (SMPTE 12M Timecode, GenlockClock PLL & ANSI E1.31 sACN / DMX512 stage lighting bridge).
// Evaluates exact SMPTE 12M timecode frame progression and live DMX dimmer channels.

#include "Engine/Cinematics/VirtualProduction/LiveLinkAndVirtualProduction.hpp"
#include "Show.hpp"
#include "Stage.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace orra::stage {

namespace vp = ::engine::cinematics::vp;

enum class VpPreviewMode : uint8_t {
	FinalPixel = 0,
	FrustumWireframe = 1,
	ChromaKey = 2,
	DmxMonitor = 3,
	TimecodeBurnIn = 4,
};

struct VpLiveLinkDesc {
	float fps = 24.f;
	bool dropFrame = false;
	uint32_t sacnUniverse = 1u;
	VpPreviewMode previewMode = VpPreviewMode::FinalPixel;
	uint32_t startHour = 1u;
	uint32_t startMinute = 0u;
	uint32_t startSecond = 0u;
	uint32_t startFrame = 0u;
	uint32_t dmxStartChannel = 1u;
};

class VirtualProduction final : public System {
public:
	static void describe( std::vector<Kind>& kinds, const vp::LiveLinkAndVirtualProductionConfig& cfg ) {
		VpLiveLinkDesc usual{};
		const vp::SmpteRateInfo info = vp::smpteRateInfo( cfg.defaultTimecodeRate );
		usual.fps = float( info.framesPerSecond() );
		usual.dropFrame = info.dropFrame;
		Kind link = Kind::of<VpLiveLinkDesc>( "vp", "livelink" );
		link.rules = describe::rules( usual );
		kinds.push_back( std::move( link ).looks( "signal", "quiet" ).first( { "fps", "dropFrame", "sacnUniverse", "previewMode" } ) );
	}

	void build( Setting& setting, Recorder& ) override {
		cfg_ = configured<vp::LiveLinkAndVirtualProductionConfig>(
			setting, "Cinematics/VirtualProduction/LiveLinkAndVirtualProduction" );

		VpLiveLinkDesc usual{};
		const vp::SmpteRateInfo defInfo = vp::smpteRateInfo( cfg_.defaultTimecodeRate );
		usual.fps = float( defInfo.framesPerSecond() );
		usual.dropFrame = defInfo.dropFrame;

		for ( const Item& item : setting.document.items ) {
			if ( item.kind != "vp.livelink" )
				continue;
			const auto desc = made<VpLiveLinkDesc>( item, setting.faults, {}, {}, usual );
			if ( !desc )
				continue;
			if ( desc->sacnUniverse < vp::kSacnMinUniverse || desc->sacnUniverse > vp::kSacnMaxUniverse ) {
				setting.faults.push_back( { item.id, "sacnUniverse", "must be 1 to 63999 (ANSI E1.31 sACN)" } );
				continue;
			}
			if ( desc->dmxStartChannel < 1u || desc->dmxStartChannel > vp::kDmx512SlotCount - 14u ) {
				setting.faults.push_back( { item.id, "dmxStartChannel", "must be 1 to 498 for 3x5-channel DMX patch" } );
				continue;
			}
			vp::SmpteFrameRate rate = vp::SmpteFrameRate::Fps24;
			if ( !resolveSmpteRate( desc->fps, desc->dropFrame, rate ) ) {
				setting.faults.push_back(
					{ item.id, "dropFrame",
					  "SMPTE 12M drop-frame timecode is valid only at 29.97/30 fps or 59.94/60 fps" } );
				continue;
			}
			vp::SmpteTimecode startTc{};
			startTc.hours = uint8_t( std::min( desc->startHour, 23u ) );
			startTc.minutes = uint8_t( std::min( desc->startMinute, 59u ) );
			startTc.seconds = uint8_t( std::min( desc->startSecond, 59u ) );
			startTc.frames = uint8_t( std::min( desc->startFrame, vp::smpteRateInfo( rate ).nominalFps - 1u ) );
			startTc.frameRate = rate;
			if ( !startTc.isValid() ) {
				startTc = vp::SmpteTimecode::fromFrameNumber( 0LL, rate );
			}

			Entry entry{};
			entry.id = item.id;
			entry.desc = *desc;
			entry.rate = rate;
			entry.startFrameNumber = startTc.toFrameNumber();
			entry.hub = std::make_unique<vp::VirtualProductionHub>();
			entry.hub->initialize( cfg_ );
			entry.hub->genlock().configure( cfg_, rate, entry.startFrameNumber );
			entries_.push_back( std::move( entry ) );
		}
	}

	void step( Frame& frame, Recorder& record ) override {
		if ( entries_.empty() )
			return;

		const auto readShow = [&]( const char* name, double fallback ) {
			const auto it = frame.shown.find( name );
			return it != frame.shown.end() ? it->second : fallback;
		};
		const float keyDim = float( std::clamp( readShow( "LightingKeyDimmer01", 1. ), 0., 1. ) );
		const float fillDim = float( std::clamp( readShow( "LightingFillDimmer01", 0.5 ), 0., 1. ) );
		const float rimDim = float( std::clamp( readShow( "LightingRimDimmer01", 0.35 ), 0., 1. ) );
		const float cctK = float( std::clamp( readShow( "LightingCctKelvin", 5600. ), 2000., 10000. ) );

		for ( Entry& entry : entries_ ) {
			const vp::SmpteRateInfo info = vp::smpteRateInfo( entry.rate );
			const double exactFrames = frame.seconds * info.framesPerSecond();
			const int64_t wholeFrames = int64_t( std::floor( exactFrames + 1.e-6 ) );
			const double fracFrame = std::clamp( exactFrames - double( wholeFrames ), 0., 0.9999 );
			const uint8_t subframe = uint8_t( std::floor( fracFrame * double( vp::kSmpteSubframesPerFrame ) ) );

			const vp::SmpteTimecode tc =
				vp::SmpteTimecode::fromFrameNumber( entry.startFrameNumber + wholeFrames, entry.rate, subframe );
			vp::GenlockSample genlockSample{};
			(void)entry.hub->stepGenlock( frame.seconds, genlockSample );

			std::array<char, 16> tcBuf{};
			const size_t tcLen = tc.formatToBuffer( tcBuf );
			const std::string tcText( tcBuf.data(), tcLen );
			if ( frame.index == 0u )
				record.text( entry.id, "startTimecode", tcText );
			record.text( entry.id, "endTimecode", tcText );

			// Encode Key / Fill / Rim into ANSI E1.31 sACN DMX512 universe using DmxStageProtocol.
			vp::DmxUniverseFrame univ{};
			univ.protocol = vp::DmxProtocolKind::SacnE131;
			univ.universe = uint16_t( entry.desc.sacnUniverse );
			univ.slotCount = 32u;
			univ.sequence = uint8_t( frame.index & 0xFFu );
			univ.priority = cfg_.dmxDefaultPriority;
			univ.options = entry.desc.previewMode == VpPreviewMode::FinalPixel ? 0u : vp::kSacnOptionPreviewData;
			univ.setSourceName( "OrraStage-VP" );

			const auto packGroup = [&]( uint32_t rigId, uint16_t startCh, float dimmer01 ) {
				vp::DmxFixturePatch patch{};
				patch.rigId = rigId;
				patch.universe = univ.universe;
				patch.startChannel1Based = startCh;
				patch.personality = vp::DmxFixturePersonality::DimmerCctRgb5Ch;

				::engine::render::lighting::tracks::AutomatedLightRigState st{};
				st.enabled = true;
				st.dimmerCommand01 = dimmer01;
				st.colorTemperatureK = cctK;
				st.gelTintRgb = simd_make_float3( 1.f, 1.f, 1.f );
				vp::DmxStageProtocol::encodeRigStateToPatch( patch, st, univ );
			};

			const uint16_t ch0 = uint16_t( entry.desc.dmxStartChannel );
			packGroup( 1u, ch0, keyDim );
			packGroup( 2u, uint16_t( ch0 + 5u ), fillDim );
			packGroup( 3u, uint16_t( ch0 + 10u ), rimDim );

			std::array<uint8_t, vp::kSacnDmxHeaderBytes + 64u> packetBuf{};
			size_t packetBytes = 0u;
			const vp::DmxPacketStatus encStatus = vp::DmxStageProtocol::encodeSacnE131( univ, packetBuf, packetBytes );

			const uint8_t dmxKey = univ.channel1Based( ch0 );
			const uint8_t dmxCct = univ.channel1Based( uint16_t( ch0 + 1u ) );
			const uint8_t dmxFill = univ.channel1Based( uint16_t( ch0 + 5u ) );
			const uint8_t dmxRim = univ.channel1Based( uint16_t( ch0 + 10u ) );

			record.value( entry.id, "smpteFrameNumber", double( tc.toFrameNumber() ) );
			record.value( entry.id, "tcHours", double( tc.hours ) );
			record.value( entry.id, "tcMinutes", double( tc.minutes ) );
			record.value( entry.id, "tcSeconds", double( tc.seconds ) );
			record.value( entry.id, "tcFrames", double( tc.frames ) );
			record.value( entry.id, "tcSubframe", double( tc.subframe ) );
			record.value( entry.id, "genlockLocked", genlockSample.locked ? 1. : 0. );
			record.value( entry.id, "genlockPhaseErrorMs", genlockSample.phaseErrorMs );
			record.value( entry.id, "sacnUniverse", double( univ.universe ) );
			record.value( entry.id, "sacnPacketBytes", encStatus == vp::DmxPacketStatus::Ok ? double( packetBytes ) : 0. );
			record.value( entry.id, "dmxKeyDimmerCh", double( dmxKey ) );
			record.value( entry.id, "dmxCctCh", double( dmxCct ) );
			record.value( entry.id, "dmxFillDimmerCh", double( dmxFill ) );
			record.value( entry.id, "dmxRimDimmerCh", double( dmxRim ) );
			record.value( entry.id, "dmxKeyDimmer01", double( dmxKey ) / 255. );
		}
	}

private:
	struct Entry {
		std::string id;
		VpLiveLinkDesc desc;
		vp::SmpteFrameRate rate = vp::SmpteFrameRate::Fps24;
		int64_t startFrameNumber = 0;
		std::unique_ptr<vp::VirtualProductionHub> hub;
	};

	[[nodiscard]] static bool resolveSmpteRate( float fps, bool dropFrame, vp::SmpteFrameRate& out ) noexcept {
		if ( dropFrame ) {
			if ( fps >= 29.5f && fps <= 30.5f ) {
				out = vp::SmpteFrameRate::Fps29_97_DF;
				return true;
			}
			if ( fps >= 59.0f && fps <= 60.5f ) {
				out = vp::SmpteFrameRate::Fps59_94_DF;
				return true;
			}
			return false;
		}
		if ( std::abs( fps - 23.976f ) < 0.05f ) {
			out = vp::SmpteFrameRate::Fps23_976;
		} else if ( fps < 24.5f ) {
			out = vp::SmpteFrameRate::Fps24;
		} else if ( fps < 27.5f ) {
			out = vp::SmpteFrameRate::Fps25;
		} else if ( fps < 40.f ) {
			out = vp::SmpteFrameRate::Fps30;
		} else if ( fps < 55.f ) {
			out = vp::SmpteFrameRate::Fps50;
		} else {
			out = vp::SmpteFrameRate::Fps60;
		}
		return true;
	}

	vp::LiveLinkAndVirtualProductionConfig cfg_{};
	std::vector<Entry> entries_;
};

} // namespace orra::stage
