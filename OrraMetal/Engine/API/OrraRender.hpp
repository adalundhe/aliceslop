#pragma once
#define ORRA_API_MODULE_RENDER_HPP 1

// ============================================================================
// OrraMetal Modular Domain Umbrella: Render, Visuals & Cinema (`Engine/API/OrraRender.hpp`)
//
// Includes Core + VisualsAndMaterialsStudio, FrontierRenderStudio,
// CinemaAndAutomationStudio, EngineFrameRenderer, FramePacer, and Track Automation.
// ============================================================================

#include "Engine/API/OrraCore.hpp"
#include "Engine/API/CinemaAndAutomationStudio.hpp"
#include "Engine/API/FrontierRenderStudio.hpp"
#include "Engine/API/VisualsAndMaterialsStudio.hpp"
#include "Engine/Camera/TracksAndFollow/CameraTrackAutomation.hpp"
#include "Engine/Core/Automation/UniversalAutomationDirector.hpp"
#include "Engine/Render/EngineFrameRenderer.hpp"
#include "Engine/Render/FramePacer.hpp"
#include "Engine/Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation.hpp"
