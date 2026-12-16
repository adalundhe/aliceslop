#pragma once
#include "Section.hpp"
namespace orra::section::street {
enum class Fabric { Bedding, BrokenRock, Chert, Clay, Dust, Dyke, Endgrain, Granite, Granular, Husk, Lime, Paver, PavingTar, PitchWood, Ragstone, Shale };
struct Recipe { unsigned slot; Fabric fabric; float depth, spacing, inclusion, particle, relief, bias, tools, pore; };
inline constexpr Recipe records[] = {
    { 0u, Fabric::Dyke, 0.86000002920f, 44.0f, 2.150f, 0.40f, 0.720f, 0.080f, 0.820f, 0.0050f }, // BlueWhin
    { 1u, Fabric::Granite, 1.12000003460f, 55.0f, 5.650f, 0.70f, 0.840f, 0.070f, 0.940f, 0.0060f }, // Cornish
    { 2u, Fabric::Granite, 1.28000006080f, 36.0f, 3.170f, 1.20f, 0.760f, 0.060f, 0.910f, 0.0170f }, // GreySett
    { 3u, Fabric::Bedding, 0.78000001610f, 24.0f, 2.150f, 0.180f, 0.690f, 0.130f, 0.740f, 0.0790f }, // Pennant
    { 4u, Fabric::Bedding, 1.03000000120f, 45.0f, 3.170f, 0.240f, 0.620f, 0.180f, 0.550f, 0.0890f }, // YorkFlag
    { 5u, Fabric::Shale, 1.70000001790f, 31.0f, 5.440f, 0.410f, 0.950f, 0.060f, 0.620f, 0.1410f }, // SplitFlag
    { 11u, Fabric::Ragstone, 1.5899999440f, 37.0f, 5.310f, 0.470f, 0.820f, 0.220f, 0.610f, 0.1480f }, // KentRag
    { 20u, Fabric::PavingTar, 0.61000000690f, 58.0f, 3.440f, 0.670f, 0.650f, 0.120f, 0.150f, 0.0180f }, // Mastic
    { 21u, Fabric::Endgrain, 1.46999999880f, 28.0f, 3.810f, 0.140f, 0.830f, 0.070f, 0.710f, 0.540f }, // WoodPavior
    { 22u, Fabric::PitchWood, 0.93000002210f, 37.0f, 3.410f, 0.130f, 0.540f, 0.230f, 0.410f, 0.270f }, // TarBlock
    { 23u, Fabric::BrokenRock, 3.89999985690f, 72.0f, 16.60f, 4.50f, 0.910f, 0.110f, 0.120f, 0.190f }, // Macadam
    { 26u, Fabric::Chert, 0.71000002320f, 48.0f, 9.170f, 0.310f, 0.870f, 0.170f, 0.680f, 0.0080f }, // Flint
    { 27u, Fabric::Paver, 0.92000000180f, 29.0f, 1.380f, 0.160f, 0.610f, 0.080f, 0.590f, 0.1020f }, // Engineering
    { 16u, Fabric::Lime, 1.30999997260f, 23.0f, 2.310f, 0.290f, 0.820f, 0.170f, 0.130f, 0.350f }, // LimePoint
    { 17u, Fabric::Granular, 1.19000002740f, 18.0f, 1.830f, 0.490f, 0.810f, 0.070f, 0.060f, 0.390f }, // JointSand
    { 12u, Fabric::Dust, 0.41999999430f, 22.0f, 0.920f, 0.0530f, 0.60f, 0.170f, 0.0f, 0.560f }, // CoalDust
    { 14u, Fabric::Clay, 1.19000002740f, 28.0f, 1.180f, 0.0250f, 0.620f, 0.120f, 0.0f, 0.450f }, // WheelClay
    { 15u, Fabric::Husk, 1.26000002030f, 21.0f, 2.980f, 0.510f, 0.780f, 0.220f, 0.0f, 0.640f }, // Wort
    { 18u, Fabric::Granular, 2.3499999940f, 39.0f, 5.330f, 1.670f, 0.890f, 0.080f, 0.0f, 0.350f }, // Grit
    { 19u, Fabric::Clay, 1.33000001310f, 42.0f, 1.720f, 0.0340f, 0.560f, 0.140f, 0.0f, 0.540f }, // DockSilt
    { 28u, Fabric::Dust, 0.68999998270f, 27.0f, 1.850f, 0.190f, 0.760f, 0.070f, 0.0f, 0.520f }, // BrickDust
    { 29u, Fabric::Dust, 1.05999998750f, 34.0f, 1.910f, 0.0840f, 0.820f, 0.210f, 0.0f, 0.670f }, // Ash
    { 31u, Fabric::Husk, 2.25999996070f, 49.0f, 6.540f, 1.10f, 0.890f, 0.180f, 0.0f, 0.680f }, // StableSweep
};
} // namespace orra::section::street
