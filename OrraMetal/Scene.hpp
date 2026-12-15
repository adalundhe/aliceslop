#pragma once
#include <simd/simd.h>
#include <cstdint>
#include <vector>
#include <string>

namespace orra {
// World in cm, Z up, +X forward. Linear RGB. Vertex.p.w is a material
// index, n.w roughness, c.w emission, uv.zw available for surface data.
using V2 = simd_float2;
using V3 = simd_float3;
using V4 = simd_float4;
using M4 = simd_float4x4;
struct Vertex {
	V4 p, n, c, uv;
};
struct Mesh {
	std::vector<Vertex> vertices;
	std::vector<uint32_t> indices;
};
static_assert( sizeof( Vertex ) == 64 );
} // namespace orra
