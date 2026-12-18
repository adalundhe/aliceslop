#pragma once
#define ORRA_API_MODULE_CORE_HPP 1

// ============================================================================
// OrraMetal Modular Domain Umbrella: Core Runtime (`Engine/API/OrraCore.hpp`)
//
// Standalone, minimal-footprint Core runtime umbrella for products and tools
// that do not require rendering, physics, audio, AI, character, world, network,
// or UI/scripting headers:
//   - AllCoreRuntime & Lockless Chase-Lev Work-Stealing Jobs
//   - Strict RFC 8259 ConfigRegistry, ConfigBootstrap & PresetLibrary
//   - Typed Algebraic Effects (fx::Effect, fx::SmallEffect, fx::Env, fx::OwnedEnv)
//   - Sparse-Set Generational ECS & Open Component Dispatch (Entity.hpp)
//   - Multi-Rate Causal SystemScheduler, Wait-Free EventBus, Deadlines & Time
//   - Zero-Malloc Resources (CoreFile, Memory, FlatHashMap, FlatMap, StaticTileBlob)
//   - PhysicalFieldBus, Units, Scene & DecimaEngineHost
// ============================================================================

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/CoreFile.hpp"
#include "Engine/Core/Deadlines.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Engine.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Core/FlatMap.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Engine/Core/Memory.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Core/PresetLibrary.hpp"
#include "Engine/Core/Resource.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Engine/Core/StaticTileBlob.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include "Engine/Core/Units.hpp"
