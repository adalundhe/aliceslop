#pragma once
#define ORRA_API_MODULE_NETWORK_HPP 1

// ============================================================================
// OrraMetal Modular Domain Umbrella: Networking (`Engine/API/OrraNetwork.hpp`)
//
// Includes Core + Socket Transport & Noise Handshake, Encrypted Delta
// Replication, Rollback Netcode, Cloud/Portal Streaming, VOIP, AOI & Lag Comp.
// Pulls ZERO Render, Physics, Audio, AI, Character, World, or UI headers!
// ============================================================================

#include "Engine/API/OrraCore.hpp"
#include "Engine/Network/Frontier/EncryptedDeltaReplication.hpp"
#include "Engine/Network/Frontier/RollbackNetcodeCloudAndPortalStreaming.hpp"
#include "Engine/Network/Services/MultiplayerVoipAoiAndLagComp.hpp"
#include "Engine/Network/SocketTransportAndHandshake.hpp"
