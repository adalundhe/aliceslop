// ============================================================================
// OrraMetal SceneEditorAndPrefabCore — Metal 3.1 Compute Shaders
//
// Parallel GPU viewport ID-buffer ray picking with race-free two-stage atomic
// depth reduction & deterministic lowest-index tie resolution:
//   1. editorIdBufferPickRay      : Parallel ray-primitive intersection +
//                                   threadgroup-coalesced atomic min depth key.
//   2. editorIdBufferPickResolve  : Deterministic lowest-index winner selection
//                                   for primitives matching the winning key.
//   3. editorIdBufferPickFinalize : Single-thread IdPickResultGpu writeback.
// ============================================================================

#ifndef ORRA_ENGINE_TOOLS_EDITOR_SCENE_EDITOR_AND_PREFAB_CORE_H
#include "SceneEditorAndPrefabCore.h"
#endif

using namespace metal;
using namespace engine::tools::editor;

kernel void editorIdBufferPickRay( constant IdPickUniforms& uniforms [[buffer( 0 )]],
								   device const PickablePrimitiveGpu* primitives [[buffer( 1 )]],
								   device uint32_t* perPrimDepthKeys [[buffer( 2 )]],
								   device atomic_uint* atomicState [[buffer( 3 )]],
								   uint gid [[thread_position_in_grid]],
								   uint tid [[thread_index_in_threadgroup]] ) {
	threadgroup atomic_uint tgMinKey;
	if ( tid == 0u ) {
		atomic_store_explicit( &tgMinKey, kEditorPickNoHitKey, memory_order_relaxed );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	uint32_t localKey = kEditorPickNoHitKey;
	if ( gid < uniforms.primitiveCount ) {
		const IdPickUniforms u = uniforms;
		float3 rayOrigin = float3( 0.0f );
		float3 rayDir = float3( 0.0f );
		if ( editorUnprojectPickRay( u, rayOrigin, rayDir ) ) {
			const PickablePrimitiveGpu prim = primitives[gid];
			float hitDepth = 0.0f;
			if ( editorIntersectRayPrimitive( rayOrigin, rayDir, prim, u.flags, hitDepth ) ) {
				localKey = editorEncodePickDepthKey( hitDepth, prim.flags, u.flags );
			}
		}
		perPrimDepthKeys[gid] = localKey;
	}

	if ( localKey < kEditorPickNoHitKey ) {
		atomic_fetch_min_explicit( &tgMinKey, localKey, memory_order_relaxed );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( tid == 0u ) {
		const uint32_t tgBest = atomic_load_explicit( &tgMinKey, memory_order_relaxed );
		if ( tgBest < kEditorPickNoHitKey ) {
			atomic_fetch_min_explicit( &atomicState[0], tgBest, memory_order_relaxed );
		}
	}
}

kernel void editorIdBufferPickResolve( constant IdPickUniforms& uniforms [[buffer( 0 )]],
									   device const uint32_t* perPrimDepthKeys [[buffer( 1 )]],
									   device atomic_uint* atomicState [[buffer( 2 )]],
									   uint gid [[thread_position_in_grid]] ) {
	if ( gid >= uniforms.primitiveCount ) {
		return;
	}
	const uint32_t bestKey = atomic_load_explicit( &atomicState[0], memory_order_relaxed );
	if ( bestKey >= kEditorPickNoHitKey ) {
		return;
	}
	if ( perPrimDepthKeys[gid] == bestKey ) {
		atomic_fetch_min_explicit( &atomicState[1], gid, memory_order_relaxed );
	}
}

kernel void editorIdBufferPickFinalize( constant IdPickUniforms& uniforms [[buffer( 0 )]],
										device const PickablePrimitiveGpu* primitives [[buffer( 1 )]],
										device atomic_uint* atomicState [[buffer( 2 )]],
										device IdPickResultGpu* outResult [[buffer( 3 )]],
										uint gid [[thread_position_in_grid]] ) {
	if ( gid != 0u ) {
		return;
	}
	const uint32_t bestKey = atomic_load_explicit( &atomicState[0], memory_order_relaxed );
	const uint32_t winnerIdx = atomic_load_explicit( &atomicState[1], memory_order_relaxed );
	IdPickResultGpu res;
	if ( bestKey < kEditorPickNoHitKey && winnerIdx != kEditorPickInvalidIndex &&
		 winnerIdx < uniforms.primitiveCount ) {
		const PickablePrimitiveGpu prim = primitives[winnerIdx];
		res.hitEntityId = prim.entityId;
		res.hitSubPartId = prim.subPartId;
		res.hitDepthZ = editorDecodePickDepthKey( bestKey );
		res.hitValid = 1u;
	} else {
		res.hitEntityId = 0u;
		res.hitSubPartId = 0u;
		res.hitDepthZ = 0.0f;
		res.hitValid = 0u;
	}
	outResult[0] = res;
}
