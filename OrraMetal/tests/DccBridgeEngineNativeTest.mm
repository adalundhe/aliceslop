#import <Foundation/Foundation.h>

// Allow this test to compile cleanly BOTH as a standalone translation unit AND when linked
// with OrraDccBridgeCapi.cpp or liborra_bridge.dylib.
#define ORRA_BRIDGE_API __attribute__( ( visibility( "default" ), weak ) )
#include "Engine/Bridge/OrraDccBridgeCapi.h"
#include "Engine/Bridge/OrraDccBridgeCapi.cpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <string>
#include <string_view>
#include <unistd.h>
#include <vector>
#include <zlib.h>

namespace {

int gFailures = 0;

#define CHECK( cond )                                                                                          \
	do {                                                                                                       \
		if ( !( cond ) ) {                                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> " << #cond << "\n";                  \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

#define CHECK_NEAR( a, b, eps )                                                                                \
	do {                                                                                                       \
		const double _a = static_cast<double>( a );                                                            \
		const double _b = static_cast<double>( b );                                                            \
		const double _e = static_cast<double>( eps );                                                          \
		if ( std::fabs( _a - _b ) > _e ) {                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> |" << _a << " - " << _b << "| > "    \
					  << _e << " (" << #a << " vs " << #b << ")\n";                                            \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

struct ScopedTempDir {
	std::filesystem::path path{};

	explicit ScopedTempDir( std::string_view tag ) {
		const std::string name = "orra_dcc_bridge_test_" + std::string( tag ) + "_" +
								 std::to_string( static_cast<long>( ::getpid() ) );
		path = std::filesystem::path( "/tmp" ) / name;
		std::error_code ec;
		std::filesystem::remove_all( path, ec );
		std::filesystem::create_directories( path, ec );
	}

	~ScopedTempDir() {
		std::error_code ec;
		std::filesystem::remove_all( path, ec );
	}
};

// ============================================================================
// Binary Writers for Synthetic Blender .blend (SDNA) & Maya .mb (IFF FOR4)
// ============================================================================

void appendU16LE( std::vector<uint8_t>& out, uint16_t v ) {
	out.push_back( static_cast<uint8_t>( v & 0xFFu ) );
	out.push_back( static_cast<uint8_t>( ( v >> 8u ) & 0xFFu ) );
}

void appendU32LE( std::vector<uint8_t>& out, uint32_t v ) {
	out.push_back( static_cast<uint8_t>( v & 0xFFu ) );
	out.push_back( static_cast<uint8_t>( ( v >> 8u ) & 0xFFu ) );
	out.push_back( static_cast<uint8_t>( ( v >> 16u ) & 0xFFu ) );
	out.push_back( static_cast<uint8_t>( ( v >> 24u ) & 0xFFu ) );
}

void appendU64LE( std::vector<uint8_t>& out, uint64_t v ) {
	appendU32LE( out, static_cast<uint32_t>( v & 0xFFFFFFFFull ) );
	appendU32LE( out, static_cast<uint32_t>( ( v >> 32u ) & 0xFFFFFFFFull ) );
}

void appendPtrLE( std::vector<uint8_t>& out, uint64_t ptr, uint32_t ptrSize ) {
	if ( ptrSize == 4u ) {
		appendU32LE( out, static_cast<uint32_t>( ptr ) );
	} else {
		appendU64LE( out, ptr );
	}
}

void appendF32LE( std::vector<uint8_t>& out, float v ) {
	uint32_t bits = 0u;
	std::memcpy( &bits, &v, sizeof( bits ) );
	appendU32LE( out, bits );
}

void appendFixedString( std::vector<uint8_t>& out, std::string_view text, size_t fixedLen ) {
	const size_t n = std::min( text.size(), fixedLen > 0u ? fixedLen - 1u : 0u );
	out.insert( out.end(), reinterpret_cast<const uint8_t*>( text.data() ),
				reinterpret_cast<const uint8_t*>( text.data() ) + n );
	out.insert( out.end(), fixedLen - n, 0u );
}

void appendCString( std::vector<uint8_t>& out, std::string_view text ) {
	out.insert( out.end(), reinterpret_cast<const uint8_t*>( text.data() ),
				reinterpret_cast<const uint8_t*>( text.data() ) + text.size() );
	out.push_back( 0u );
}

void padTo4( std::vector<uint8_t>& out ) {
	while ( ( out.size() % 4u ) != 0u ) {
		out.push_back( 0u );
	}
}

void appendU32BE( std::vector<uint8_t>& out, uint32_t v ) {
	out.push_back( static_cast<uint8_t>( ( v >> 24u ) & 0xFFu ) );
	out.push_back( static_cast<uint8_t>( ( v >> 16u ) & 0xFFu ) );
	out.push_back( static_cast<uint8_t>( ( v >> 8u ) & 0xFFu ) );
	out.push_back( static_cast<uint8_t>( v & 0xFFu ) );
}

void appendF32BE( std::vector<uint8_t>& out, float v ) {
	uint32_t bits = 0u;
	std::memcpy( &bits, &v, sizeof( bits ) );
	appendU32BE( out, bits );
}

std::vector<uint8_t> buildSyntheticBlend( uint32_t ptrSize, bool injectNestedOslScript,
										  bool injectNumericScriptType ) {
	// DNA1 SDNA schema table.
	const std::vector<std::string> names = {
		"name[68]",	  "*first",	  "*last",	  "co[3]",	   "no[3]",		"pad",		  "loopstart",
		"totloop",	  "v",		  "e",		  "id",		   "*mvert",	"*mpoly",	  "*mloop",
		"*mat",		  "totvert",  "totpoly",  "*next",	   "*prev",		"*id",		  "name[64]",
		"idname[64]", "type",	  "flag",	  "nodes",	   "r",			"g",		  "b",
		"a",		  "roughness", "metallic", "*nodetree", "*data",		"loc[3]",	  "scale[3]",
		"lens",		  "sensor_x", "clip_start", "clip_end", "energy",	"childbase",  "head[3]",
		"tail[3]",	  "bonebase",
	};

	auto nameIdx = [&]( std::string_view nm ) -> uint16_t {
		for ( size_t i = 0u; i < names.size(); ++i ) {
			if ( names[i] == nm ) {
				return static_cast<uint16_t>( i );
			}
		}
		return 0u;
	};

	const uint16_t p = static_cast<uint16_t>( ptrSize );
	const uint16_t szId = 68u;
	const uint16_t szListBase = static_cast<uint16_t>( 2u * p );
	const uint16_t szMVert = 20u;
	const uint16_t szMPoly = 8u;
	const uint16_t szMLoop = 8u;
	const uint16_t szMesh = static_cast<uint16_t>( szId + 4u * p + 12u );
	const uint16_t szNode = static_cast<uint16_t>( 3u * p + 64u + 64u + 4u );
	const uint16_t szNodeTree = static_cast<uint16_t>( szId + szListBase );
	const uint16_t szMaterial = static_cast<uint16_t>( szId + 24u + p );
	const uint16_t szObject = static_cast<uint16_t>( szId + 4u + p + 24u );
	const uint16_t szCamera = static_cast<uint16_t>( szId + 4u + 16u );
	const uint16_t szLight = static_cast<uint16_t>( szId + 4u + 16u );
	const uint16_t szBone = static_cast<uint16_t>( 2u * p + szListBase + 64u + 24u );
	const uint16_t szArmature = static_cast<uint16_t>( szId + szListBase );

	const std::vector<std::pair<std::string, uint16_t>> types = {
		{ "char", 1u },		  { "short", 2u },		  { "int", 4u },		 { "float", 4u },
		{ "void", 0u },		  { "ID", szId },		  { "ListBase", szListBase }, { "MVert", szMVert },
		{ "MPoly", szMPoly }, { "MLoop", szMLoop },	  { "Mesh", szMesh },	 { "bNode", szNode },
		{ "bNodeTree", szNodeTree }, { "Material", szMaterial }, { "Object", szObject }, { "Camera", szCamera },
		{ "Light", szLight }, { "Bone", szBone },	  { "bArmature", szArmature },
	};

	auto typeIdx = [&]( std::string_view tn ) -> uint16_t {
		for ( size_t i = 0u; i < types.size(); ++i ) {
			if ( types[i].first == tn ) {
				return static_cast<uint16_t>( i );
			}
		}
		return 0u;
	};

	struct StructDef {
		std::string name;
		std::vector<std::pair<std::string, std::string>> fields;
	};
	const std::vector<StructDef> structs = {
		{ "ID", { { "char", "name[68]" } } },														// 0
		{ "ListBase", { { "void", "*first" }, { "void", "*last" } } },								// 1
		{ "MVert", { { "float", "co[3]" }, { "short", "no[3]" }, { "short", "pad" } } },			// 2
		{ "MPoly", { { "int", "loopstart" }, { "int", "totloop" } } },								// 3
		{ "MLoop", { { "int", "v" }, { "int", "e" } } },											// 4
		{ "Mesh",
		  { { "ID", "id" },
			{ "MVert", "*mvert" },
			{ "MPoly", "*mpoly" },
			{ "MLoop", "*mloop" },
			{ "Material", "*mat" },
			{ "int", "totvert" },
			{ "int", "totpoly" },
			{ "int", "totloop" } } },																// 5
		{ "bNode",
		  { { "bNode", "*next" },
			{ "bNode", "*prev" },
			{ "ID", "*id" },
			{ "char", "name[64]" },
			{ "char", "idname[64]" },
			{ "short", "type" },
			{ "short", "flag" } } },																// 6
		{ "bNodeTree", { { "ID", "id" }, { "ListBase", "nodes" } } },								// 7
		{ "Material",
		  { { "ID", "id" },
			{ "float", "r" },
			{ "float", "g" },
			{ "float", "b" },
			{ "float", "a" },
			{ "float", "roughness" },
			{ "float", "metallic" },
			{ "bNodeTree", "*nodetree" } } },														// 8
		{ "Object",
		  { { "ID", "id" },
			{ "short", "type" },
			{ "short", "pad" },
			{ "void", "*data" },
			{ "float", "loc[3]" },
			{ "float", "scale[3]" } } },															// 9
		{ "Camera",
		  { { "ID", "id" },
			{ "short", "type" },
			{ "short", "pad" },
			{ "float", "lens" },
			{ "float", "sensor_x" },
			{ "float", "clip_start" },
			{ "float", "clip_end" } } },															// 10
		{ "Light",
		  { { "ID", "id" },
			{ "short", "type" },
			{ "short", "pad" },
			{ "float", "r" },
			{ "float", "g" },
			{ "float", "b" },
			{ "float", "energy" } } },																// 11
		{ "Bone",
		  { { "Bone", "*next" },
			{ "Bone", "*prev" },
			{ "ListBase", "childbase" },
			{ "char", "name[64]" },
			{ "float", "head[3]" },
			{ "float", "tail[3]" } } },																// 12
		{ "bArmature", { { "ID", "id" }, { "ListBase", "bonebase" } } },							// 13
	};

	std::vector<uint8_t> dna;
	dna.insert( dna.end(), { 'S', 'D', 'N', 'A', 'N', 'A', 'M', 'E' } );
	appendU32LE( dna, static_cast<uint32_t>( names.size() ) );
	for ( const auto& nm : names ) {
		appendCString( dna, nm );
	}
	padTo4( dna );

	dna.insert( dna.end(), { 'T', 'Y', 'P', 'E' } );
	appendU32LE( dna, static_cast<uint32_t>( types.size() ) );
	for ( const auto& tp : types ) {
		appendCString( dna, tp.first );
	}
	padTo4( dna );

	dna.insert( dna.end(), { 'T', 'L', 'E', 'N' } );
	for ( const auto& tp : types ) {
		appendU16LE( dna, tp.second );
	}
	padTo4( dna );

	dna.insert( dna.end(), { 'S', 'T', 'R', 'C' } );
	appendU32LE( dna, static_cast<uint32_t>( structs.size() ) );
	for ( const auto& st : structs ) {
		appendU16LE( dna, typeIdx( st.name ) );
		appendU16LE( dna, static_cast<uint16_t>( st.fields.size() ) );
		for ( const auto& [ft, fn] : st.fields ) {
			appendU16LE( dna, typeIdx( ft ) );
			appendU16LE( dna, nameIdx( fn ) );
		}
	}

	std::vector<uint8_t> file;
	const char hdr[12] = { 'B', 'L', 'E', 'N', 'D', 'E', 'R', ( ptrSize == 8u ) ? '-' : '_', 'v', '4', '0', '0' };
	file.insert( file.end(), hdr, hdr + 12 );

	auto appendBlock = [&]( const char code[4], uint64_t oldPtr, uint32_t sdnaNr, uint32_t count,
							const std::vector<uint8_t>& payload ) {
		file.insert( file.end(), code, code + 4 );
		appendU32LE( file, static_cast<uint32_t>( payload.size() ) );
		appendPtrLE( file, oldPtr, ptrSize );
		appendU32LE( file, sdnaNr );
		appendU32LE( file, count );
		file.insert( file.end(), payload.begin(), payload.end() );
	};

	// Synthetic pointers for cross-block linking.
	constexpr uint64_t kPtrMVert = 0x1000u;
	constexpr uint64_t kPtrMPoly = 0x2000u;
	constexpr uint64_t kPtrMLoop = 0x3000u;
	constexpr uint64_t kPtrMesh = 0x4000u;
	constexpr uint64_t kPtrMat = 0x5000u;
	constexpr uint64_t kPtrNtOuter = 0x6000u;
	constexpr uint64_t kPtrNodePrincipled = 0x6100u;
	constexpr uint64_t kPtrNodeGroup = 0x6200u;
	constexpr uint64_t kPtrNtInner = 0x7000u;
	constexpr uint64_t kPtrNodeInner = 0x7100u;
	constexpr uint64_t kPtrObj = 0x8000u;
	constexpr uint64_t kPtrCam = 0x9000u;
	constexpr uint64_t kPtrLight = 0xA000u;
	constexpr uint64_t kPtrArm = 0xB000u;
	constexpr uint64_t kPtrBoneRoot = 0xB100u;
	constexpr uint64_t kPtrBoneChild = 0xB200u;

	// 1. MVert (8 corners of a closed cube in Blender meters centered at z = 1.0 m).
	const float verts[8][3] = {
		{ -0.2f, -0.2f, 0.8f }, { +0.2f, -0.2f, 0.8f }, { +0.2f, +0.2f, 0.8f }, { -0.2f, +0.2f, 0.8f },
		{ -0.2f, -0.2f, 1.2f }, { +0.2f, -0.2f, 1.2f }, { +0.2f, +0.2f, 1.2f }, { -0.2f, +0.2f, 1.2f },
	};
	std::vector<uint8_t> mvertBuf;
	for ( int i = 0; i < 8; ++i ) {
		appendF32LE( mvertBuf, verts[i][0] );
		appendF32LE( mvertBuf, verts[i][1] );
		appendF32LE( mvertBuf, verts[i][2] );
		appendU16LE( mvertBuf, 0u );
		appendU16LE( mvertBuf, 0u );
		appendU16LE( mvertBuf, 0u );
		appendU16LE( mvertBuf, 0u );
	}
	appendBlock( "DATA", kPtrMVert, 2u, 8u, mvertBuf );

	// 2. MPoly (6 quads -> 12 outward-wound triangles) + MLoop (24 loops).
	const uint32_t quads[6][4] = {
		{ 0, 3, 2, 1 }, { 4, 5, 6, 7 }, { 0, 1, 5, 4 }, { 2, 3, 7, 6 }, { 1, 2, 6, 5 }, { 3, 0, 4, 7 },
	};
	std::vector<uint8_t> mpolyBuf;
	std::vector<uint8_t> mloopBuf;
	for ( int f = 0; f < 6; ++f ) {
		appendU32LE( mpolyBuf, static_cast<uint32_t>( f * 4 ) );
		appendU32LE( mpolyBuf, 4u );
		for ( int k = 0; k < 4; ++k ) {
			appendU32LE( mloopBuf, quads[f][k] );
			appendU32LE( mloopBuf, 0u );
		}
	}
	appendBlock( "DATA", kPtrMPoly, 3u, 6u, mpolyBuf );
	appendBlock( "DATA", kPtrMLoop, 4u, 24u, mloopBuf );

	// 3. ME (Mesh) block.
	std::vector<uint8_t> meshBuf;
	appendFixedString( meshBuf, "MEHeroCube", 68u );
	appendPtrLE( meshBuf, kPtrMVert, ptrSize );
	appendPtrLE( meshBuf, kPtrMPoly, ptrSize );
	appendPtrLE( meshBuf, kPtrMLoop, ptrSize );
	appendPtrLE( meshBuf, kPtrMat, ptrSize );
	appendU32LE( meshBuf, 8u );
	appendU32LE( meshBuf, 6u );
	appendU32LE( meshBuf, 24u );
	appendBlock( "ME\0\0", kPtrMesh, 5u, 1u, meshBuf );

	// 4. Inner nested bNodeTree + bNode (valid ShaderNodeMix OR injected OSL ShaderNodeScript / type=124!).
	std::vector<uint8_t> ntInnerBuf;
	appendFixedString( ntInnerBuf, "NTSkinGroupTree", 68u );
	appendPtrLE( ntInnerBuf, kPtrNodeInner, ptrSize );
	appendPtrLE( ntInnerBuf, kPtrNodeInner, ptrSize );
	appendBlock( "NT\0\0", kPtrNtInner, 7u, 1u, ntInnerBuf );

	std::vector<uint8_t> innerNodeBuf;
	appendPtrLE( innerNodeBuf, 0u, ptrSize );
	appendPtrLE( innerNodeBuf, 0u, ptrSize );
	appendPtrLE( innerNodeBuf, 0u, ptrSize );
	appendFixedString( innerNodeBuf, injectNestedOslScript ? "NestedOslNode" : "NestedMix", 64u );
	if ( injectNestedOslScript ) {
		appendFixedString( innerNodeBuf, "ShaderNodeScript", 64u );
		appendU16LE( innerNodeBuf, 124u );
	} else if ( injectNumericScriptType ) {
		appendFixedString( innerNodeBuf, "SCRIPT", 64u );
		appendU16LE( innerNodeBuf, 124u );
	} else {
		appendFixedString( innerNodeBuf, "ShaderNodeMix", 64u );
		appendU16LE( innerNodeBuf, 10u );
	}
	appendU16LE( innerNodeBuf, 0u );
	appendBlock( "DATA", kPtrNodeInner, 6u, 1u, innerNodeBuf );

	// 5. Outer bNodeTree + Principled + Group node pointing to inner NT.
	std::vector<uint8_t> ntOuterBuf;
	appendFixedString( ntOuterBuf, "NTMainShaderTree", 68u );
	appendPtrLE( ntOuterBuf, kPtrNodePrincipled, ptrSize );
	appendPtrLE( ntOuterBuf, kPtrNodeGroup, ptrSize );
	appendBlock( "NT\0\0", kPtrNtOuter, 7u, 1u, ntOuterBuf );

	std::vector<uint8_t> n1Buf;
	appendPtrLE( n1Buf, kPtrNodeGroup, ptrSize );
	appendPtrLE( n1Buf, 0u, ptrSize );
	appendPtrLE( n1Buf, 0u, ptrSize );
	appendFixedString( n1Buf, "Principled BSDF", 64u );
	appendFixedString( n1Buf, "ShaderNodeBsdfPrincipled", 64u );
	appendU16LE( n1Buf, 193u );
	appendU16LE( n1Buf, 0u );
	appendBlock( "DATA", kPtrNodePrincipled, 6u, 1u, n1Buf );

	std::vector<uint8_t> n2Buf;
	appendPtrLE( n2Buf, 0u, ptrSize );
	appendPtrLE( n2Buf, kPtrNodePrincipled, ptrSize );
	appendPtrLE( n2Buf, kPtrNtInner, ptrSize );
	appendFixedString( n2Buf, "SkinGroup", 64u );
	appendFixedString( n2Buf, "ShaderNodeGroup", 64u );
	appendU16LE( n2Buf, 2u );
	appendU16LE( n2Buf, 0u );
	appendBlock( "DATA", kPtrNodeGroup, 6u, 1u, n2Buf );

	// 6. MA (Material) referencing outer NT.
	std::vector<uint8_t> matBuf;
	appendFixedString( matBuf, "MAHeroMaterial", 68u );
	appendF32LE( matBuf, 0.72f );
	appendF32LE( matBuf, 0.58f );
	appendF32LE( matBuf, 0.48f );
	appendF32LE( matBuf, 1.0f );
	appendF32LE( matBuf, 0.42f );
	appendF32LE( matBuf, 0.05f );
	appendPtrLE( matBuf, kPtrNtOuter, ptrSize );
	appendBlock( "MA\0\0", kPtrMat, 8u, 1u, matBuf );

	// 7. OB (Object) referencing ME.
	std::vector<uint8_t> objBuf;
	appendFixedString( objBuf, "OBHeroCubeObj", 68u );
	appendU16LE( objBuf, 1u );
	appendU16LE( objBuf, 0u );
	appendPtrLE( objBuf, kPtrMesh, ptrSize );
	appendF32LE( objBuf, 0.f );
	appendF32LE( objBuf, 0.f );
	appendF32LE( objBuf, 0.f );
	appendF32LE( objBuf, 1.f );
	appendF32LE( objBuf, 1.f );
	appendF32LE( objBuf, 1.f );
	appendBlock( "OB\0\0", kPtrObj, 9u, 1u, objBuf );

	// 8. CA (Camera) & LA (Light).
	std::vector<uint8_t> camBuf;
	appendFixedString( camBuf, "CAMainCamera", 68u );
	appendU16LE( camBuf, 0u );
	appendU16LE( camBuf, 0u );
	appendF32LE( camBuf, 50.f );
	appendF32LE( camBuf, 36.f );
	appendF32LE( camBuf, 0.1f );
	appendF32LE( camBuf, 500.f );
	appendBlock( "CA\0\0", kPtrCam, 10u, 1u, camBuf );

	std::vector<uint8_t> lightBuf;
	appendFixedString( lightBuf, "LAKeyLight", 68u );
	appendU16LE( lightBuf, 2u ); // spot
	appendU16LE( lightBuf, 0u );
	appendF32LE( lightBuf, 1.f );
	appendF32LE( lightBuf, 0.95f );
	appendF32LE( lightBuf, 0.88f );
	appendF32LE( lightBuf, 120.f );
	appendBlock( "LA\0\0", kPtrLight, 11u, 1u, lightBuf );

	// 9. AR (Armature) + 2 Bones (pelvis -> spine_01).
	std::vector<uint8_t> armBuf;
	appendFixedString( armBuf, "ARHeroRig", 68u );
	appendPtrLE( armBuf, kPtrBoneRoot, ptrSize );
	appendPtrLE( armBuf, kPtrBoneRoot, ptrSize );
	appendBlock( "AR\0\0", kPtrArm, 13u, 1u, armBuf );

	std::vector<uint8_t> boneRootBuf;
	appendPtrLE( boneRootBuf, 0u, ptrSize );
	appendPtrLE( boneRootBuf, 0u, ptrSize );
	appendPtrLE( boneRootBuf, kPtrBoneChild, ptrSize );
	appendPtrLE( boneRootBuf, kPtrBoneChild, ptrSize );
	appendFixedString( boneRootBuf, "pelvis", 64u );
	appendF32LE( boneRootBuf, 0.f );
	appendF32LE( boneRootBuf, 0.f );
	appendF32LE( boneRootBuf, 0.90f );
	appendF32LE( boneRootBuf, 0.f );
	appendF32LE( boneRootBuf, 0.f );
	appendF32LE( boneRootBuf, 1.05f );
	appendBlock( "DATA", kPtrBoneRoot, 12u, 1u, boneRootBuf );

	std::vector<uint8_t> boneChildBuf;
	appendPtrLE( boneChildBuf, 0u, ptrSize );
	appendPtrLE( boneChildBuf, 0u, ptrSize );
	appendPtrLE( boneChildBuf, 0u, ptrSize );
	appendPtrLE( boneChildBuf, 0u, ptrSize );
	appendFixedString( boneChildBuf, "spine_01", 64u );
	appendF32LE( boneChildBuf, 0.f );
	appendF32LE( boneChildBuf, 0.f );
	appendF32LE( boneChildBuf, 0.22f );
	appendF32LE( boneChildBuf, 0.f );
	appendF32LE( boneChildBuf, 0.f );
	appendF32LE( boneChildBuf, 0.42f );
	appendBlock( "DATA", kPtrBoneChild, 12u, 1u, boneChildBuf );

	// 10. DNA1 + ENDB.
	appendBlock( "DNA1", 0u, 0u, 1u, dna );
	appendBlock( "ENDB", 0u, 0u, 0u, {} );
	return file;
}

std::vector<uint8_t> gzipCompressBytes( std::span<const uint8_t> raw ) {
	z_stream zs{};
	std::memset( &zs, 0, sizeof( zs ) );
	const int rcInit = deflateInit2( &zs, Z_DEFAULT_COMPRESSION, Z_DEFLATED, 16 + MAX_WBITS, 8, Z_DEFAULT_STRATEGY );
	CHECK( rcInit == Z_OK );
	zs.next_in = const_cast<Bytef*>( reinterpret_cast<const Bytef*>( raw.data() ) );
	zs.avail_in = static_cast<uInt>( raw.size() );
	std::vector<uint8_t> out( raw.size() + 512u );
	zs.next_out = reinterpret_cast<Bytef*>( out.data() );
	zs.avail_out = static_cast<uInt>( out.size() );
	const int rcDef = deflate( &zs, Z_FINISH );
	CHECK( rcDef == Z_STREAM_END );
	out.resize( out.size() - zs.avail_out );
	deflateEnd( &zs );
	return out;
}

std::vector<uint8_t> makeIffChunk4( const char tag[4], const std::vector<uint8_t>& payload ) {
	std::vector<uint8_t> out;
	out.insert( out.end(), tag, tag + 4 );
	appendU32BE( out, static_cast<uint32_t>( payload.size() ) );
	out.insert( out.end(), payload.begin(), payload.end() );
	padTo4( out );
	return out;
}

std::vector<uint8_t> makeIffForm4( const char formType[4], const std::vector<uint8_t>& children ) {
	std::vector<uint8_t> body;
	body.insert( body.end(), formType, formType + 4 );
	body.insert( body.end(), children.begin(), children.end() );
	return makeIffChunk4( "FOR4", body );
}

std::vector<uint8_t> buildSyntheticMayaBinary( bool injectOsl ) {
	std::vector<uint8_t> topChildren;

	// HEAD form: unit = m, up = y.
	std::vector<uint8_t> headChildren;
	{
		std::vector<uint8_t> u;
		appendCString( u, "m" );
		auto c = makeIffChunk4( "LUNI", u );
		headChildren.insert( headChildren.end(), c.begin(), c.end() );
	}
	{
		std::vector<uint8_t> a;
		appendCString( a, "y" );
		auto c = makeIffChunk4( "UPAX", a );
		headChildren.insert( headChildren.end(), c.begin(), c.end() );
	}
	auto headForm = makeIffForm4( "HEAD", headChildren );
	topChildren.insert( topChildren.end(), headForm.begin(), headForm.end() );

	// MESH form with outward-wound box in Maya Y-up meters!
	std::vector<uint8_t> meshChildren;
	{
		std::vector<uint8_t> t;
		appendCString( t, "mesh" );
		auto c = makeIffChunk4( "TYPE", t );
		meshChildren.insert( meshChildren.end(), c.begin(), c.end() );
	}
	{
		std::vector<uint8_t> n;
		n.push_back( 0u );
		appendCString( n, "mbCubeShape" );
		auto c = makeIffChunk4( "CREA", n );
		meshChildren.insert( meshChildren.end(), c.begin(), c.end() );
	}
	{
		// Box centered at Maya Y = 1.0 m -> Orra Z = 100 cm.
		const float pts[8][3] = {
			{ -0.2f, 0.8f, +0.2f }, { +0.2f, 0.8f, +0.2f }, { +0.2f, 0.8f, -0.2f }, { -0.2f, 0.8f, -0.2f },
			{ -0.2f, 1.2f, +0.2f }, { +0.2f, 1.2f, +0.2f }, { +0.2f, 1.2f, -0.2f }, { -0.2f, 1.2f, -0.2f },
		};
		std::vector<uint8_t> vt;
		for ( int i = 0; i < 8; ++i ) {
			appendF32BE( vt, pts[i][0] );
			appendF32BE( vt, pts[i][1] );
			appendF32BE( vt, pts[i][2] );
		}
		auto c = makeIffChunk4( "VT  ", vt );
		meshChildren.insert( meshChildren.end(), c.begin(), c.end() );
	}
	{
		const uint32_t tris[36] = {
			0, 2, 1, 0, 3, 2, 4, 5, 6, 4, 6, 7, 0, 1, 5, 0, 5, 4,
			2, 3, 7, 2, 7, 6, 1, 2, 6, 1, 6, 5, 3, 0, 4, 3, 4, 7,
		};
		std::vector<uint8_t> idx;
		for ( uint32_t v : tris ) {
			appendU32BE( idx, v );
		}
		auto c = makeIffChunk4( "INDX", idx );
		meshChildren.insert( meshChildren.end(), c.begin(), c.end() );
	}
	auto meshForm = makeIffForm4( "MESH", meshChildren );
	topChildren.insert( topChildren.end(), meshForm.begin(), meshForm.end() );

	// SHAD form (standardSurface OR injected aiOslShader + .oso!).
	std::vector<uint8_t> shadChildren;
	{
		std::vector<uint8_t> t;
		appendCString( t, injectOsl ? "aiOslShader" : "aiStandardSurface" );
		auto c = makeIffChunk4( "TYPE", t );
		shadChildren.insert( shadChildren.end(), c.begin(), c.end() );
	}
	{
		std::vector<uint8_t> n;
		n.push_back( 0u );
		appendCString( n, injectOsl ? "badOslMat" : "mbStandardMat" );
		auto c = makeIffChunk4( "CREA", n );
		shadChildren.insert( shadChildren.end(), c.begin(), c.end() );
	}
	if ( injectOsl ) {
		std::vector<uint8_t> s;
		appendCString( s, "compiled_look.oso" );
		auto c = makeIffChunk4( "STR ", s );
		shadChildren.insert( shadChildren.end(), c.begin(), c.end() );
	} else {
		std::vector<uint8_t> col;
		appendF32BE( col, 0.7f );
		appendF32BE( col, 0.6f );
		appendF32BE( col, 0.5f );
		auto c = makeIffChunk4( "COLR", col );
		shadChildren.insert( shadChildren.end(), c.begin(), c.end() );
	}
	auto shadForm = makeIffForm4( "SHAD", shadChildren );
	topChildren.insert( topChildren.end(), shadForm.begin(), shadForm.end() );

	return makeIffForm4( "Maya", topChildren );
}

// Builds a closed subdivided UV-sphere canonical BridgeScenePackage with > 200 vertices
// and > 350 triangles so multiple <= 64v / <= 124t meshlets are guaranteed!
engine::bridge::BridgeScenePackage buildHighResCanonicalPackage( std::string_view assetName ) {
	using namespace engine::bridge;
	BridgeScenePackage pkg{};
	pkg.assetName = std::string( assetName );
	pkg.assetUuidStr = deriveUuidV5String( "asset:" + pkg.assetName );
	pkg.sourceDcc = "blender";
	pkg.sourceFile = pkg.assetName + ".blend";
	pkg.maxBoneInfluences = 8u;

	BridgeShaderGraph mat{};
	mat.name = "pbr_surface";
	mat.uuidStr = deriveUuidV5String( "mat:" + pkg.assetName + ":pbr_surface" );
	mat.baseColor = { 0.75f, 0.60f, 0.50f, 1.f };
	mat.roughness = 0.45f;
	mat.metallic = 0.0f;
	mat.nodes.push_back( BridgeMaterialNode{ "Principled BSDF", "ShaderNodeBsdfPrincipled", "", "", {}, {} } );
	mat.nodes.push_back( BridgeMaterialNode{ "DetailMix", "ShaderNodeMix", "SurfaceGroup", "", {}, {} } );
	pkg.materials.push_back( std::move( mat ) );

	// 3-bone skeleton.
	pkg.hasSkeleton = true;
	pkg.skeleton.name = "hero_rig";
	pkg.skeleton.joints = {
		BridgeJoint{ "pelvis", -1, { 0.f, 0.f, 90.f }, { 0.f, 0.f, 0.f, 1.f }, { 1.f, 1.f, 1.f }, "free", {} },
		BridgeJoint{ "spine_01", 0, { 0.f, 0.f, 20.f }, { 0.f, 0.f, 0.f, 1.f }, { 1.f, 1.f, 1.f },
					 "ball_and_socket", {} },
		BridgeJoint{ "shoulder_l", 1, { 0.f, 16.f, 22.f }, { 0.f, 0.f, 0.f, 1.f }, { 1.f, 1.f, 1.f },
					 "ball_and_socket", {} },
	};

	// Watertight closed subdivided sphere (16 lon x 12 lat -> 178 verts, 352 tris -> >= 3 meshlets!).
	constexpr uint32_t kLon = 16u;
	constexpr uint32_t kLat = 12u;
	constexpr float kRadius = 25.f;
	constexpr float kCenterZ = 100.f;
	constexpr float kPi = 3.14159265358979323846f;

	BridgeMesh mesh{};
	mesh.name = "subdivided_sphere";
	mesh.uuidStr = deriveUuidV5String( "mesh:" + pkg.assetName + ":subdivided_sphere" );
	mesh.materialSlot = 0u;
	mesh.skinned = true;
	mesh.closed = true;

	auto addVert = [&]( float nx, float ny, float nz, float u, float v ) {
		mesh.positions.push_back( BridgeVec3{ nx * kRadius, ny * kRadius, kCenterZ + nz * kRadius } );
		mesh.normals.push_back( BridgeVec3{ nx, ny, nz } );
		mesh.tangents.push_back( BridgeVec4{ 1.f, 0.f, 0.f, 1.f } );
		mesh.uvs.push_back( BridgeVec2{ u, v } );
		if ( nz < 0.f ) {
			mesh.skinWeights.push_back( BridgeVertexSkinWeights{ { 0u, 1u }, { 0.75f, 0.25f } } );
		} else {
			mesh.skinWeights.push_back( BridgeVertexSkinWeights{ { 1u, 2u }, { 0.65f, 0.35f } } );
		}
	};

	addVert( 0.f, 0.f, 1.f, 0.5f, 0.f ); // North pole: 0
	for ( uint32_t lat = 1u; lat < kLat; ++lat ) {
		const float theta = kPi * float( lat ) / float( kLat );
		const float sinT = std::sin( theta );
		const float cosT = std::cos( theta );
		for ( uint32_t lon = 0u; lon < kLon; ++lon ) {
			const float phi = 2.f * kPi * float( lon ) / float( kLon );
			addVert( sinT * std::cos( phi ), sinT * std::sin( phi ), cosT, float( lon ) / float( kLon ),
					 float( lat ) / float( kLat ) );
		}
	}
	const uint32_t southIdx = static_cast<uint32_t>( mesh.positions.size() );
	addVert( 0.f, 0.f, -1.f, 0.5f, 1.f ); // South pole

	// Top cap triangles (outward winding).
	for ( uint32_t lon = 0u; lon < kLon; ++lon ) {
		const uint32_t next = ( lon + 1u ) % kLon;
		mesh.indices.push_back( 0u );
		mesh.indices.push_back( 1u + lon );
		mesh.indices.push_back( 1u + next );
	}
	// Middle bands.
	for ( uint32_t lat = 0u; lat + 2u < kLat; ++lat ) {
		const uint32_t rowA = 1u + lat * kLon;
		const uint32_t rowB = 1u + ( lat + 1u ) * kLon;
		for ( uint32_t lon = 0u; lon < kLon; ++lon ) {
			const uint32_t next = ( lon + 1u ) % kLon;
			mesh.indices.push_back( rowA + lon );
			mesh.indices.push_back( rowB + lon );
			mesh.indices.push_back( rowB + next );
			mesh.indices.push_back( rowA + lon );
			mesh.indices.push_back( rowB + next );
			mesh.indices.push_back( rowA + next );
		}
	}
	// Bottom cap.
	const uint32_t lastRow = 1u + ( kLat - 2u ) * kLon;
	for ( uint32_t lon = 0u; lon < kLon; ++lon ) {
		const uint32_t next = ( lon + 1u ) % kLon;
		mesh.indices.push_back( lastRow + lon );
		mesh.indices.push_back( southIdx );
		mesh.indices.push_back( lastRow + next );
	}

	mesh.blendshapes.push_back( BridgeBlendShape{
		"shoulder_lift",
		{ BridgeBlendShapeDelta{ 1u, { 0.f, 0.5f, 1.f } }, BridgeBlendShapeDelta{ 2u, { 0.f, 0.5f, 1.f } } },
	} );
	pkg.meshes.push_back( std::move( mesh ) );

	BridgeRbfSolver rbf{};
	rbf.name = "shoulder_rbf";
	rbf.driverBones = { "shoulder_l" };
	rbf.poses = {
		BridgeRbfPose{ "rest", { { 0.f, 0.f, 0.f, 1.f } }, { { "shoulder_lift", 0.f } } },
		BridgeRbfPose{ "up", { { 0.70710678f, 0.f, 0.f, 0.70710678f } }, { { "shoulder_lift", 1.f } } },
	};
	pkg.rbfCorrectives.push_back( std::move( rbf ) );

	pkg.groom.expectedStrandCount = 2u;
	pkg.groom.strands = {
		BridgeGroomStrand{ { { 0.f, 0.f, 130.f }, { -3.f, 1.f, 120.f }, { -5.f, 2.f, 108.f } },
						   { 0.004f, 0.003f, 0.002f } },
		BridgeGroomStrand{ { { 1.f, 2.f, 129.f }, { -2.f, 3.f, 119.f }, { -4.f, 4.f, 107.f } },
						   { 0.004f, 0.003f, 0.002f } },
	};
	pkg.sockets.push_back( BridgeSocket{ "hand_grip_r", "pelvis", { 0.f, -18.f, 0.f }, { 0.f, 0.f, 0.f, 1.f } } );
	pkg.colliders.push_back(
		BridgeCollider{ "col_torso", "pelvis", "capsule", { 0.f, 0.f, -10.f }, { 0.f, 0.f, 15.f }, 14.f, {}, {} } );
	return pkg;
}

// ============================================================================
// Test 1: Strict Mirrored Engine Config + Positive Override + Negative Controls
// ============================================================================
void testStrictConfigMirrorAndNegativeControls() {
	using namespace engine::bridge;
	using namespace engine::core;

	{
		ConfigRegistry reg;
		auto res = DccBridgeEngineConfig::loadDefaultConfig( reg );
		CHECK( static_cast<bool>( res ) );
		if ( res ) {
			const auto& cfg = *res.value();
			CHECK( cfg.abiVersion == kDccBridgeAbiVersion );
			CHECK( cfg.maxMeshletVertices == 64u );
			CHECK( cfg.maxMeshletTriangles == 124u );
			CHECK( cfg.maxBoneInfluences == 8u );
			CHECK( cfg.strictRecursiveOslBan );
			CHECK( cfg.maxPayloadMib == 256u );
			CHECK( !cfg.socketPath.empty() );
			CHECK( !cfg.liveSyncStagingDir.empty() );
		}
	}

	{
		ConfigRegistry reg;
		reg.setEngineOverrideJson( "Bridge/DccBridgeEngine",
								   R"({"max_meshlet_vertices": 48, "max_bone_influences": 12})" );
		auto res = DccBridgeEngineConfig::loadDefaultConfig( reg );
		CHECK( static_cast<bool>( res ) );
		if ( res ) {
			CHECK( res.value()->maxMeshletVertices == 48u );
			CHECK( res.value()->maxBoneInfluences == 12u );
		}
	}

	// Negative Control A: Unknown key rejected strictly.
	{
		ConfigRegistry reg;
		reg.setEngineOverrideJson( "Bridge/DccBridgeEngine", R"({"bogus_bridge_knob": 42})" );
		auto res = DccBridgeEngineConfig::loadDefaultConfig( reg );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::UnknownKey );
		}
	}

	// Negative Control B: Wrong schema_version rejected.
	{
		ConfigRegistry reg;
		reg.setEngineOverrideJson( "Bridge/DccBridgeEngine", R"({"schema_version": 99})" );
		auto res = DccBridgeEngineConfig::loadDefaultConfig( reg );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::SchemaVersionMismatch );
		}
	}

	// Negative Control C: Disabling strict_recursive_osl_ban MUST fail loudly!
	{
		ConfigRegistry reg;
		reg.setEngineOverrideJson( "Bridge/DccBridgeEngine", R"({"strict_recursive_osl_ban": false})" );
		auto res = DccBridgeEngineConfig::loadDefaultConfig( reg );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::RangeViolation );
		}
	}
}

// ============================================================================
// Test 2: SHA-256 FIPS Vectors & RFC 4122 UUIDv5 Determinism
// ============================================================================
void testSha256AndUuidV5Determinism() {
	using namespace engine::bridge;
	CHECK( sha256Hex( "" ) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855" );
	CHECK( sha256Hex( "abc" ) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" );

	const std::string u1 = deriveUuidV5String( "asset:parity_hero" );
	const std::string u2 = deriveUuidV5String( "asset:parity_hero" );
	CHECK( u1 == u2 );
	CHECK( u1.size() == 36u );
	CHECK( u1[14] == '5' ); // UUIDv5 version nibble
	const auto parsed = parseUuidString( u1 );
	CHECK( parsed.has_value() );
	if ( parsed ) {
		CHECK( formatUuidString( *parsed ) == u1 );
		CHECK( ( parsed->bytes[8] & 0xC0u ) == 0x80u ); // RFC 4122 variant
	}
}

// ============================================================================
// Test 3: Blender `.blend` SDNA Binary Reader (64-bit, 32-bit, Gzip, OSL Ban)
// ============================================================================
void testBlenderSdnaBinaryImportGzipAndOslRejection() {
	using namespace engine::bridge;
	DccBridgeEngine eng;

	// A. Valid 64-bit BLENDER-v400 binary import + cook to ORCK!
	const auto blend64 = buildSyntheticBlend( 8u, false, false );
	const auto res64 = eng.importBlendBinary( blend64, "synthetic_hero.blend" );
	CHECK( res64.ok );
	CHECK( res64.blendVersionString == "400" );
	CHECK( res64.parsedSdnaStructCount >= 14u );
	CHECK( res64.package.meshes.size() == 1u );
	CHECK( res64.package.materials.size() == 1u );
	CHECK( res64.package.cameras.size() == 1u );
	CHECK( res64.package.lights.size() == 1u );
	CHECK( res64.package.objects.size() == 1u );
	CHECK( res64.package.hasSkeleton );
	CHECK( res64.package.skeleton.joints.size() == 2u );
	if ( !res64.package.meshes.empty() ) {
		CHECK( res64.package.meshes[0].name == "HeroCube" );
		CHECK( res64.package.meshes[0].positions.size() == 8u );
		CHECK( res64.package.meshes[0].indices.size() == 36u );
	}
	if ( !res64.package.cameras.empty() ) {
		CHECK_NEAR( res64.package.cameras[0].focalLengthMm, 50.0, 1e-4 );
	}
	if ( !res64.package.lights.empty() ) {
		CHECK( res64.package.lights[0].kind == "spot" );
		CHECK_NEAR( res64.package.lights[0].intensity, 120.0, 1e-4 );
	}
	const auto cook64 = eng.cookAndPack( res64.package );
	CHECK( cook64.ok );
	CHECK( cook64.orckByteSize >= sizeof( engine::cooker::CookBundleHeader ) );
	CHECK( cook64.meshletCount >= 1u );

	// B. Valid 32-bit BLENDER_v400 binary import!
	const auto blend32 = buildSyntheticBlend( 4u, false, false );
	const auto res32 = eng.importBlendBinary( blend32, "synthetic_32.blend" );
	CHECK( res32.ok );
	CHECK( res32.package.meshes.size() == 1u );
	CHECK( res32.package.meshes[0].indices.size() == 36u );

	// C. Transparent gzip-compressed .blend import!
	const auto blendGz = gzipCompressBytes( blend64 );
	CHECK( blendGz.size() >= 2u && blendGz[0] == 0x1Fu && blendGz[1] == 0x8Bu );
	const auto resGz = eng.importBlendBinary( blendGz, "synthetic_gzipped.blend" );
	CHECK( resGz.ok );
	CHECK( resGz.package.meshes.size() == 1u );
	CHECK( resGz.package.meshes[0].indices.size() == 36u );

	// D. Embedded nested ShaderNodeScript OSL inside inner bNodeTree MUST be rejected!
	const auto blendOsl = buildSyntheticBlend( 8u, true, false );
	const auto resOsl = eng.importBlendBinary( blendOsl, "poisoned_osl.blend" );
	CHECK( !resOsl.ok );
	CHECK( resOsl.errorCode == BridgeErrorCode::ForbiddenOslDetected );
	CHECK( !resOsl.oslAudit.passed );
	CHECK( !resOsl.oslAudit.findings.empty() );
	if ( !resOsl.oslAudit.findings.empty() ) {
		CHECK( resOsl.oslAudit.findings[0].groupPath.find( "SkinGroup" ) != std::string::npos );
	}

	// E. Embedded Blender SCRIPT / numeric SH_NODE_SCRIPT (124) MUST be rejected!
	const auto blendScript = buildSyntheticBlend( 8u, false, true );
	const auto resScript = eng.importBlendBinary( blendScript, "poisoned_script.blend" );
	CHECK( !resScript.ok );
	CHECK( resScript.errorCode == BridgeErrorCode::ForbiddenOslDetected );
}

// ============================================================================
// Test 4: Maya `.ma` (ASCII with -s/-n/-p flags) & `.mb` (IFF FOR4) + OSL Ban
// ============================================================================
void testMayaAsciiAndBinaryImportAndOslRejection() {
	using namespace engine::bridge;
	DccBridgeEngine eng;

	// Valid Maya .ma scene (Y-up meters, outward-wound closed box via .vt/.ed/.fc polyFaces).
	const char* validMa = R"MEL(
//Maya ASCII 2025 scene
currentUnit -l m -a degree -t film;
upAxis -ax y;
createNode transform -n "heroBox";
	setAttr ".t" -type "double3" 0 1 0;
createNode mesh -s -n "heroBoxShape" -p "heroBox";
	setAttr -s 8 ".vt[0:7]"
		-0.2 -0.2  0.2
		 0.2 -0.2  0.2
		 0.2 -0.2 -0.2
		-0.2 -0.2 -0.2
		-0.2  0.2  0.2
		 0.2  0.2  0.2
		 0.2  0.2 -0.2
		-0.2  0.2 -0.2;
	setAttr -s 12 ".ed[0:11]"
		0 1 0  1 2 0  2 3 0  3 0 0
		4 5 0  5 6 0  6 7 0  7 4 0
		0 4 0  1 5 0  2 6 0  3 7 0;
	setAttr -s 6 ".fc[0:5]" -type "polyFaces"
		f 4 -4 -3 -2 -1
		f 4 4 5 6 7
		f 4 0 9 -5 -9
		f 4 2 11 -7 -11
		f 4 1 10 -6 -10
		f 4 3 8 -8 -12;
createNode standardSurface -s -n "heroSurface";
	setAttr ".baseColor" -type "float3" 0.72 0.55 0.44;
	setAttr ".specularRoughness" 0.35;
	setAttr ".metalness" 0.1;
createNode camera -n "shotCam";
	setAttr ".fl" 42.0;
createNode pointLight -n "keyLight";
	setAttr ".intensity" 80.0;
createNode joint -n "pelvis";
	setAttr ".t" -type "double3" 0 0.9 0;
createNode joint -n "spine_01" -p "pelvis";
	setAttr ".t" -type "double3" 0 0.2 0;
connectAttr "heroSurface.outColor" "initialShadingGroup.surfaceShader";
)MEL";

	const auto maRes = eng.importMayaAscii( validMa, "hero_maya.ma" );
	CHECK( maRes.ok );
	CHECK( maRes.package.meshes.size() == 1u );
	CHECK( maRes.package.materials.size() == 1u );
	CHECK( maRes.package.cameras.size() == 1u );
	CHECK( maRes.package.lights.size() == 1u );
	CHECK( maRes.package.hasSkeleton );
	CHECK( maRes.package.skeleton.joints.size() == 2u );
	if ( !maRes.package.meshes.empty() ) {
		CHECK( maRes.package.meshes[0].name == "heroBoxShape" );
		CHECK( maRes.package.meshes[0].positions.size() == 8u );
		CHECK( maRes.package.meshes[0].indices.size() == 36u );
		// Verify Maya Y-up meters (0, 1, 0) + (0, -0.2, 0.2) -> Orra Z-up cm (-20, -20, 80)!
		CHECK_NEAR( maRes.package.meshes[0].positions[0].z, 80.0, 1e-3 );
		CHECK_NEAR( maRes.package.meshes[0].positions[0].y, -20.0, 1e-3 );
	}
	if ( !maRes.package.skeleton.joints.empty() ) {
		CHECK_NEAR( maRes.package.skeleton.joints[0].bindPos.z, 90.0, 1e-3 );
		CHECK( maRes.package.skeleton.joints[1].parent == 0 );
	}
	const auto maCook = eng.cookAndPack( maRes.package );
	CHECK( maCook.ok );
	CHECK( maCook.meshletCount >= 1u );

	// Maya .ma OSL rejection cases (aiOslShader, oslShader, pxrosl, vrayosl, .osl attr).
	const std::vector<std::string> badMaSnippets = {
		"createNode aiOslShader -s -n \"oslNode1\";",
		"createNode oslShader -n \"oslNode2\";",
		"createNode pxrosl -n \"oslNode3\";",
		"createNode vrayosl -n \"oslNode4\";",
		"createNode standardSurface -n \"s1\"; setAttr \".shader\" -type \"string\" \"look/custom.osl\";",
	};
	for ( const auto& bad : badMaSnippets ) {
		const auto badRes = eng.importMayaAscii( bad, "bad.ma" );
		CHECK( !badRes.ok );
		CHECK( badRes.errorCode == BridgeErrorCode::ForbiddenOslDetected );
	}

	// Maya .mb (IFF FOR4) valid import + cook + OSL rejection!
	const auto mbValid = buildSyntheticMayaBinary( false );
	const auto mbRes = eng.importMayaBinary( mbValid, "hero_maya.mb" );
	CHECK( mbRes.ok );
	CHECK( mbRes.package.meshes.size() == 1u );
	CHECK( mbRes.package.materials.size() == 1u );
	CHECK( mbRes.package.meshes[0].positions.size() == 8u );
	CHECK( mbRes.package.meshes[0].indices.size() == 36u );
	const auto mbCook = eng.cookAndPack( mbRes.package );
	CHECK( mbCook.ok );

	const auto mbOsl = buildSyntheticMayaBinary( true );
	const auto mbOslRes = eng.importMayaBinary( mbOsl, "poisoned.mb" );
	CHECK( !mbOslRes.ok );
	CHECK( mbOslRes.errorCode == BridgeErrorCode::ForbiddenOslDetected );
}

// ============================================================================
// Test 5: OpenUSD `.usda`, MaterialX `.mtlx` & Wavefront `.obj` + OSL Ban
// ============================================================================
void testOpenUsdMaterialXAndWavefrontObjImportAndOslRejection() {
	using namespace engine::bridge;
	DccBridgeEngine eng;

	const char* validUsda = R"USDA(#usda 1.0
(
    upAxis = "Y"
    metersPerUnit = 1.0
)
def Mesh "UsdCube" {
    point3f[] points = [(-0.2, 0.8, 0.2), (0.2, 0.8, 0.2), (0.2, 0.8, -0.2), (-0.2, 0.8, -0.2), (-0.2, 1.2, 0.2), (0.2, 1.2, 0.2), (0.2, 1.2, -0.2), (-0.2, 1.2, -0.2)]
    int[] faceVertexCounts = [4, 4, 4, 4, 4, 4]
    int[] faceVertexIndices = [0, 3, 2, 1, 4, 5, 6, 7, 0, 1, 5, 4, 2, 3, 7, 6, 1, 2, 6, 5, 3, 0, 4, 7]
}
def Material "UsdMat" {
    def Shader "Preview" {
        uniform token info:id = "UsdPreviewSurface"
        color3f inputs:diffuseColor = (0.7, 0.6, 0.5)
        float inputs:roughness = 0.4
        float inputs:metallic = 0.0
    }
}
)USDA";
	const auto usdRes = eng.importUsdShadeUsda( validUsda, "cube.usda" );
	CHECK( usdRes.ok );
	CHECK( usdRes.package.meshes.size() == 1u );
	CHECK( usdRes.package.materials.size() == 1u );
	CHECK( eng.cookAndPack( usdRes.package ).ok );

	const char* badUsda = R"USDA(#usda 1.0
def Material "BadMat" {
    def Shader "OslNode" {
        uniform token info:id = "PxrOSL"
        asset info:sourceAsset = @shaders/custom.osl@
    }
}
)USDA";
	const auto badUsdRes = eng.importUsdShadeUsda( badUsda, "bad.usda" );
	CHECK( !badUsdRes.ok );
	CHECK( badUsdRes.errorCode == BridgeErrorCode::ForbiddenOslDetected );

	const char* validMtlx = R"XML(<?xml version="1.0"?>
<materialx version="1.38">
  <surfacematerial name="FabricLook" type="material"/>
  <nodegraph name="FabricGraph">
    <standard_surface name="FabricBSDF" type="surfaceshader">
      <input name="base_color" type="color3" value="0.5, 0.4, 0.35"/>
      <input name="specular_roughness" type="float" value="0.55"/>
    </standard_surface>
  </nodegraph>
</materialx>
)XML";
	const auto mtlxRes = eng.importMaterialX( validMtlx, "fabric.mtlx" );
	CHECK( mtlxRes.ok );
	CHECK( mtlxRes.package.materials.size() == 1u );
	CHECK_NEAR( mtlxRes.package.materials[0].roughness, 0.55, 1e-4 );

	const char* badMtlx = R"XML(<?xml version="1.0"?>
<materialx version="1.38">
  <implementation name="IM_bad" nodedef="ND_custom" target="genosl" file="custom_noise.osl"/>
</materialx>
)XML";
	const auto badMtlxRes = eng.importMaterialX( badMtlx, "bad.mtlx" );
	CHECK( !badMtlxRes.ok );
	CHECK( badMtlxRes.errorCode == BridgeErrorCode::ForbiddenOslDetected );

	const char* validObj = R"OBJ(
o ObjCube
usemtl StoneMat
v -10 -10 0
v  10 -10 0
v  10  10 0
v -10  10 0
v -10 -10 20
v  10 -10 20
v  10  10 20
v -10  10 20
f 1 4 3 2
f 5 6 7 8
f 1 2 6 5
f 3 4 8 7
f 2 3 7 6
f 4 1 5 8
)OBJ";
	const auto objRes = eng.importWavefrontObj( validObj, "stone.obj" );
	CHECK( objRes.ok );
	CHECK( objRes.package.meshes.size() == 1u );
	CHECK( objRes.package.meshes[0].indices.size() == 36u );
	CHECK( eng.cookAndPack( objRes.package ).ok );
}

// ============================================================================
// Test 6: Canonical .orra_asset.json -> cookAndPack -> ORCK + CRC32 + Meshlets
// ============================================================================
void testCanonicalOrraAssetJsonCookPackOrckMeshletsAndCanaries() {
	using namespace engine::bridge;
	DccBridgeEngine eng;

	const auto pkg = buildHighResCanonicalPackage( "hero_subdiv" );
	std::string origDigest;
	const std::string json1 = serializeSceneToOrraAssetJson( pkg, &origDigest );
	CHECK( origDigest.size() == 64u );

	// Round-trip parse canonical JSON -> cookAndPack with omission canaries enabled!
	const auto imp = eng.importOrraAssetJson( json1, "hero_subdiv.orra_asset.json" );
	CHECK( imp.ok );
	const auto cook = eng.cookAndPack( imp.package, true );
	CHECK( cook.ok );
	CHECK( cook.meshCount == 1u );
	CHECK( cook.materialCount == 1u );
	CHECK( cook.vertexCount == pkg.meshes[0].positions.size() );
	CHECK( cook.meshletCount >= 3u );
	CHECK( cook.maxObservedMeshletVertices <= 64u );
	CHECK( cook.maxObservedMeshletTriangles <= 124u );
	CHECK( cook.contentSha256 == origDigest );
	CHECK( cook.canaryTotalCount >= 8u );
	CHECK( cook.canaryCaughtCount == cook.canaryTotalCount );

	// Verify byte-exact ORCK bundle directly via engine::cooker::CookBundleView::open!
	auto opened = engine::cooker::CookBundleView::open( cook.orckBytes );
	CHECK( static_cast<bool>( opened ) );
	if ( opened ) {
		const auto& view = opened.value();
		CHECK( view.header().magic == engine::cooker::kOrraCookMagic );
		CHECK( view.header().version == engine::cooker::kOrraCookVersion );
		CHECK( view.header().crc32 == cook.crc32 );
		CHECK( view.header().crc32 == engine::cooker::CookBundleView::computeBundleCrc32( cook.orckBytes ) );
		CHECK( view.meshlets().size() == cook.meshletCount );
		for ( const auto& ml : view.meshlets() ) {
			CHECK( ml.vertexCount > 0u && ml.vertexCount <= 64u );
			CHECK( ml.triangleCount > 0u && ml.triangleCount <= 124u );
		}
	}

	// Negative Control A: Missing normals MUST fail loudly (zero silent drops).
	{
		auto badNoNorms = pkg;
		badNoNorms.meshes[0].normals.clear();
		const auto badCook = eng.cookAndPack( badNoNorms );
		CHECK( !badCook.ok );
		CHECK( badCook.errorCode == BridgeErrorCode::ValidationFailed );
	}

	// Negative Control B: Unnormalized skin weights MUST fail loudly.
	{
		auto badSkin = pkg;
		badSkin.meshes[0].skinWeights[0].weights = { 0.2f, 0.1f };
		const auto badCook = eng.cookAndPack( badSkin );
		CHECK( !badCook.ok );
		CHECK( badCook.errorCode == BridgeErrorCode::ValidationFailed );
	}

	// Negative Control C: Cyclic skeleton MUST fail loudly.
	{
		auto badSkel = pkg;
		badSkel.skeleton.joints[1].parent = 2;
		badSkel.skeleton.joints[2].parent = 1;
		const auto badCook = eng.cookAndPack( badSkel );
		CHECK( !badCook.ok );
		CHECK( badCook.errorCode == BridgeErrorCode::ValidationFailed );
	}
}

// ============================================================================
// Test 7: Unified Live-Sync IPC (AF_UNIX Socket + Atomic Staging Directory)
// ============================================================================
void testUnifiedLiveSyncUnixSocketAndAtomicStagingDir() {
	using namespace engine::bridge;
	ScopedTempDir tmp( "livesync" );
	const std::string sockPath = ( tmp.path / "orra_live.sock" ).string();
	const std::filesystem::path stageDir = tmp.path / "staging";

	DccLiveSyncServer server;
	std::string err;
	CHECK( server.start( sockPath, stageDir, err ) );
	CHECK( server.isListening() );

	DccLiveSyncClient client;

	// Push 1 via AF_UNIX Unix domain socket!
	BridgeLiveSyncPacket pkt1{};
	pkt1.sequence = 1u;
	pkt1.timestampUtc = "2026-12-17T23:00:00Z";
	pkt1.sourceDcc = "blender";
	pkt1.assetName = "live_actor";
	pkt1.assetUuid = deriveUuidV5String( "asset:live_actor" );
	pkt1.contentSha256 = sha256Hex( "rev1" );
	pkt1.changedChannels = { "meshes", "materials" };
	CHECK( client.pushUnixSocket( sockPath, pkt1.toJson(), err ) );

	size_t got = 0u;
	for ( int attempt = 0; attempt < 10 && server.pendingCount() == 0u; ++attempt ) {
		got += server.poll( 25u );
	}
	CHECK( got >= 1u );
	BridgeLiveSyncPacket rx1{};
	CHECK( server.popPacket( rx1 ) );
	CHECK( rx1.sequence == 1u );
	CHECK( rx1.assetName == "live_actor" );
	CHECK( rx1.sourceDcc == "blender" );
	CHECK( rx1.contentSha256 == pkt1.contentSha256 );
	CHECK( rx1.changedChannels.size() == 2u );

	// Push 2 via Atomic Staging Directory (write tmp -> fsync -> rename)!
	BridgeLiveSyncPacket pkt2 = pkt1;
	pkt2.sequence = 2u;
	pkt2.sourceDcc = "maya";
	pkt2.contentSha256 = sha256Hex( "rev2" );
	pkt2.changedChannels = { "sockets" };
	CHECK( client.pushUnified( stageDir.string(), pkt2.toJson(), err ) );
	CHECK( std::filesystem::is_regular_file( stageDir / "orra_live_sync.json" ) );

	CHECK( server.poll( 10u ) >= 1u );
	BridgeLiveSyncPacket rx2{};
	CHECK( server.popPacket( rx2 ) );
	CHECK( rx2.sequence == 2u );
	CHECK( rx2.sourceDcc == "maya" );
	CHECK( rx2.contentSha256 == pkt2.contentSha256 );
	CHECK( rx2.changedChannels.size() == 1u && rx2.changedChannels[0] == "sockets" );

	// Negative Control: OSL-poisoned payload MUST be blocked before live-sync push!
	const std::string badPayload =
		R"({"schema_version":1,"sequence":3,"shader_nodes":[{"name":"evil","type":"ShaderNodeScript"}]})";
	CHECK( !client.pushUnixSocket( sockPath, badPayload, err ) );
	CHECK( !client.pushStagingDir( stageDir, badPayload, err ) );

	server.stop();
}

// ============================================================================
// Test 8: Engine-Owned Thin Host Shim Generator & Installer (All 3 Targets)
// ============================================================================
void testEngineOwnedHostShimGeneratorAndInstaller() {
	using namespace engine::bridge;
	ScopedTempDir tmp( "shims" );
	DccBridgeEngine eng;

	const std::array<BridgeHostTarget, 3> targets = {
		BridgeHostTarget::BlenderPython,
		BridgeHostTarget::MayaPython,
		BridgeHostTarget::MayaCppPlugin,
	};
	const std::array<std::string_view, 7> forbiddenCookLogic = {
		"FMT_BUNDLE_HEADER", "FMT_MESHLET", "0x4B43524F", "build_orck_bundle",
		"_build_meshlets",	 "zlib.crc32",	"CookBundleBuilder",
	};

	for ( BridgeHostTarget target : targets ) {
		const auto art = eng.generateHostShim( target );
		CHECK( art.abiVersion == kDccBridgeAbiVersion );
		CHECK( !art.sourceCode.empty() );
		CHECK( art.contentSha256.size() == 64u );

		// Count lines to verify thin-shim compactness!
		const size_t loc = static_cast<size_t>( std::count( art.sourceCode.begin(), art.sourceCode.end(), '\n' ) );
		CHECK( loc >= 80u && loc <= 190u );

		// Verify ABI version lock & native C-ABI calls.
		CHECK( art.sourceCode.find( "orra_bridge_abi_version" ) != std::string::npos );
		CHECK( art.sourceCode.find( "orra_bridge_create" ) != std::string::npos );
		CHECK( art.sourceCode.find( "orra_bridge_validate_and_cook_json" ) != std::string::npos );
		CHECK( art.sourceCode.find( "orra_bridge_push_live_sync" ) != std::string::npos );

		// Verify ZERO cooking / ORCK binary packing duplication inside thin shims!
		for ( std::string_view banned : forbiddenCookLogic ) {
			CHECK( art.sourceCode.find( banned ) == std::string::npos );
		}

		if ( target == BridgeHostTarget::BlenderPython ) {
			CHECK( art.sourceCode.find( "bpy" ) != std::string::npos );
			CHECK( art.sourceCode.find( "depsgraph_update_post" ) != std::string::npos );
			CHECK( art.sourceCode.find( "ctypes" ) != std::string::npos );
		} else if ( target == BridgeHostTarget::MayaPython ) {
			CHECK( art.sourceCode.find( "maya.cmds" ) != std::string::npos );
			CHECK( art.sourceCode.find( "scriptJob" ) != std::string::npos );
			CHECK( art.sourceCode.find( "ctypes" ) != std::string::npos );
		} else {
			CHECK( art.sourceCode.find( "MPxCommand" ) != std::string::npos );
			CHECK( art.sourceCode.find( "initializePlugin" ) != std::string::npos );
			CHECK( art.sourceCode.find( "OrraDccBridgeCapi.h" ) != std::string::npos );
		}

		// Install to temp dir and verify on-disk integrity.
		const auto inst = eng.installHostShim( target, tmp.path );
		CHECK( inst.ok );
		CHECK( inst.contentSha256 == art.contentSha256 );
		CHECK( std::filesystem::is_regular_file( inst.installedPath ) );
	}
}

// ============================================================================
// Test 9: Direct C ABI (OrraDccBridgeCapi.h) End-to-End Verification
// ============================================================================
void testDirectCapiEndToEnd() {
	ScopedTempDir tmp( "capi" );

	CHECK( orra_bridge_abi_version() == engine::bridge::kDccBridgeAbiVersion );
	OrraBridgeHandle* handle = orra_bridge_create();
	CHECK( handle != nullptr );

	// 1. Write synthetic .blend to disk and import via orra_bridge_import_file!
	const std::filesystem::path blendPath = tmp.path / "capi_hero.blend";
	{
		const auto bytes = buildSyntheticBlend( 8u, false, false );
		std::ofstream ofs( blendPath, std::ios::binary );
		ofs.write( reinterpret_cast<const char*>( bytes.data() ), static_cast<std::streamsize>( bytes.size() ) );
	}
	char* importedJson = nullptr;
	size_t importedLen = 0u;
	CHECK( orra_bridge_import_file( handle, blendPath.c_str(), &importedJson, &importedLen ) == ORRA_BRIDGE_OK );
	CHECK( importedJson != nullptr && importedLen > 100u );

	// 2. Validate & cook JSON -> .orracook via orra_bridge_validate_and_cook_json!
	const std::filesystem::path outOrckPath = tmp.path / "capi_hero.orracook";
	char* cookReportJson = nullptr;
	size_t cookReportLen = 0u;
	CHECK( orra_bridge_validate_and_cook_json( handle, importedJson, outOrckPath.c_str(), &cookReportJson,
											   &cookReportLen ) == ORRA_BRIDGE_OK );
	CHECK( cookReportJson != nullptr && cookReportLen > 20u );
	CHECK( std::filesystem::is_regular_file( outOrckPath ) );
	{
		std::ifstream ifs( outOrckPath, std::ios::binary );
		std::vector<uint8_t> orckBytes( ( std::istreambuf_iterator<char>( ifs ) ),
										std::istreambuf_iterator<char>() );
		auto view = engine::cooker::CookBundleView::open( orckBytes );
		CHECK( static_cast<bool>( view ) );
	}
	orra_bridge_free_string( importedJson );
	orra_bridge_free_string( cookReportJson );

	// 3. Direct C-ABI strict recursive OSL check across ALL banned tokens!
	const char* cleanGraph = R"({"materials":[{"name":"m","shader_nodes":[{"name":"p","type":"ShaderNodeBsdfPrincipled"}]}]})";
	char* oslRep = nullptr;
	size_t oslLen = 0u;
	CHECK( orra_bridge_check_osl_json( handle, cleanGraph, &oslRep, &oslLen ) == ORRA_BRIDGE_OK );
	CHECK( oslRep != nullptr && std::string_view( oslRep, oslLen ).find( "\"passed\":true" ) != std::string_view::npos );
	orra_bridge_free_string( oslRep );

	const std::vector<std::string> poisonedGraphs = {
		R"({"nodes":[{"type":"ShaderNodeScript"}]})",
		R"({"nodes":[{"type":"SCRIPT"}]})",
		R"({"nodes":[{"type":"aiOslShader"}]})",
		R"({"nodes":[{"type":"oslShader"}]})",
		R"({"nodes":[{"type":"pxrosl"}]})",
		R"({"nodes":[{"type":"vrayosl"}]})",
		R"({"nodes":[{"target":"genosl"}]})",
		R"({"shader_file":"materials/skin_custom.osl"})",
		R"({"compiled_shader":"materials/skin_custom.oso"})",
		R"({"nested":{"deep":{"osl_bytecode":"0xdeadbeef"}}})",
	};
	for ( const auto& badGraph : poisonedGraphs ) {
		char* rep = nullptr;
		size_t repLen = 0u;
		const int32_t rc = orra_bridge_check_osl_json( handle, badGraph.c_str(), &rep, &repLen );
		CHECK( rc == ORRA_BRIDGE_ERR_FORBIDDEN_OSL );
		CHECK( rep != nullptr && std::string_view( rep, repLen ).find( "\"passed\":false" ) != std::string_view::npos );
		orra_bridge_free_string( rep );
	}

	// 4. Push live sync via C ABI to BOTH Unix socket & staging dir!
	const std::string sockPath = ( tmp.path / "capi_live.sock" ).string();
	const std::filesystem::path stageDir = tmp.path / "capi_stage";
	engine::bridge::DccLiveSyncServer srv;
	std::string srvErr;
	CHECK( srv.start( sockPath, stageDir, srvErr ) );

	const char* syncPayload = R"({"schema_version":1,"sequence":7,"asset_name":"capi_actor","source_dcc":"maya"})";
	char* syncRep = nullptr;
	size_t syncLen = 0u;
	CHECK( orra_bridge_push_live_sync( handle, sockPath.c_str(), syncPayload, &syncRep, &syncLen ) ==
		   ORRA_BRIDGE_OK );
	orra_bridge_free_string( syncRep );

	for ( int i = 0; i < 10 && srv.pendingCount() == 0u; ++i ) {
		(void)srv.poll( 20u );
	}
	engine::bridge::BridgeLiveSyncPacket rx{};
	CHECK( srv.popPacket( rx ) );
	CHECK( rx.sequence == 7u && rx.assetName == "capi_actor" );

	CHECK( orra_bridge_push_live_sync( handle, stageDir.c_str(), syncPayload, &syncRep, &syncLen ) ==
		   ORRA_BRIDGE_OK );
	orra_bridge_free_string( syncRep );
	CHECK( std::filesystem::is_regular_file( stageDir / "orra_live_sync.json" ) );
	srv.stop();

	// 5. Install all 3 host shims via C ABI + reject invalid target ID!
	const std::filesystem::path shimDir = tmp.path / "capi_shims";
	for ( uint32_t tid = 0u; tid <= 2u; ++tid ) {
		char* instPath = nullptr;
		size_t instLen = 0u;
		CHECK( orra_bridge_install_host_shim( handle, tid, shimDir.c_str(), &instPath, &instLen ) ==
			   ORRA_BRIDGE_OK );
		CHECK( instPath != nullptr && instLen > 0u && std::filesystem::is_regular_file( instPath ) );
		orra_bridge_free_string( instPath );
	}
	{
		char* badPath = nullptr;
		size_t badLen = 0u;
		CHECK( orra_bridge_install_host_shim( handle, 99u, shimDir.c_str(), &badPath, &badLen ) ==
			   ORRA_BRIDGE_ERR_INVALID_ARG );
		orra_bridge_free_string( badPath );
	}

	orra_bridge_destroy( handle );

	// 6. Opportunistic live verification of compiled Saved/OrraMetal/liborra_bridge.dylib when present.
	const std::filesystem::path dylibPath( "Saved/OrraMetal/liborra_bridge.dylib" );
	if ( std::filesystem::is_regular_file( dylibPath ) ) {
		void* dl = ::dlopen( dylibPath.c_str(), RTLD_NOW | RTLD_LOCAL );
		CHECK( dl != nullptr );
		if ( dl != nullptr ) {
			using AbiFn = uint32_t ( * )( void );
			auto abiFn = reinterpret_cast<AbiFn>( ::dlsym( dl, "orra_bridge_abi_version" ) );
			CHECK( abiFn != nullptr );
			if ( abiFn != nullptr ) {
				CHECK( abiFn() == engine::bridge::kDccBridgeAbiVersion );
			}
			CHECK( ::dlsym( dl, "orra_bridge_create" ) != nullptr );
			CHECK( ::dlsym( dl, "orra_bridge_destroy" ) != nullptr );
			CHECK( ::dlsym( dl, "orra_bridge_import_file" ) != nullptr );
			CHECK( ::dlsym( dl, "orra_bridge_validate_and_cook_json" ) != nullptr );
			CHECK( ::dlsym( dl, "orra_bridge_check_osl_json" ) != nullptr );
			CHECK( ::dlsym( dl, "orra_bridge_push_live_sync" ) != nullptr );
			CHECK( ::dlsym( dl, "orra_bridge_install_host_shim" ) != nullptr );
			CHECK( ::dlsym( dl, "orra_bridge_free_string" ) != nullptr );
			::dlclose( dl );
		}
	}
}

} // namespace

int main() {
	@autoreleasepool {
		testStrictConfigMirrorAndNegativeControls();
		testSha256AndUuidV5Determinism();
		testBlenderSdnaBinaryImportGzipAndOslRejection();
		testMayaAsciiAndBinaryImportAndOslRejection();
		testOpenUsdMaterialXAndWavefrontObjImportAndOslRejection();
		testCanonicalOrraAssetJsonCookPackOrckMeshletsAndCanaries();
		testUnifiedLiveSyncUnixSocketAndAtomicStagingDir();
		testEngineOwnedHostShimGeneratorAndInstaller();
		testDirectCapiEndToEnd();

		if ( gFailures > 0 ) {
			std::cerr << "[DccBridgeEngineNativeTest] FAILED with " << gFailures << " error(s).\n";
			return 1;
		}
		std::cout << "[DccBridgeEngineNativeTest] ALL CHECKS PASSED.\n";
		return 0;
	}
}
