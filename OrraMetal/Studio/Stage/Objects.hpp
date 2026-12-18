#pragma once

// Things laid down in the world: the engine's WorldPlacement, each with the model file it stands for. The
// engine reads the file (glTF binary, glTF text with its buffer beside it, USD text) and measures what it
// read. The engine has no step from what it reads to a mesh in its own units, so that step is here: the
// file's metres and its up axis become the world's centimetres with Z up. The engine reads no pictures, so
// a model has the colours of its materials and no textures.

#include "Engine/Geometry/ColliderFitter.hpp"
#include "Engine/Tools/Frontier/MultiDomainGraphsOpenAssetsAndTelemetry.hpp"
#include "Engine/World/WorldPartition.hpp"
#include "Show.hpp"
#include "Stage.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace orra::stage {

namespace assets = ::engine::tools::frontier;

// A model as the picture needs it: corners, the way each faces, triangles, and the parts of one material.
struct Model {
	struct Part {
		uint32_t first = 0, count = 0;
		float rgba[4]{ 0.8f, 0.8f, 0.8f, 1.f };
		float metallic = 0.f, roughness = 0.5f;
	};
	std::vector<simd_float3> points, normals;
	std::vector<uint32_t> indices;
	std::vector<Part> parts;
	simd_float3 low{ 0.f, 0.f, 0.f }, high{ 0.f, 0.f, 0.f };
	// The engine's own fit of a box to it, when it could make one.
	simd_float3 fitted{ 0.f, 0.f, 0.f };
	std::string refusal, cached;
};

namespace detail {

[[nodiscard]] inline simd_float4x4 placed( simd_float3 move, simd_quatf turn, simd_float3 scale ) noexcept {
	simd_float4x4 out = simd_matrix4x4( turn );
	out.columns[0] *= scale.x;
	out.columns[1] *= scale.y;
	out.columns[2] *= scale.z;
	out.columns[3] = simd_make_float4( move, 1.f );
	return out;
}

// Adds a part: its corners carried by `into`, which takes the file's own space to the world's.
inline void take( Model& model, const simd_float4x4& into, std::span<const assets::Vec3f> points,
				  std::span<const assets::Vec3f> normals, std::span<const uint32_t> indices, Model::Part part ) {
	if ( points.empty() )
		return;
	const uint32_t base = uint32_t( model.points.size() );
	// A direction is carried by the transpose of the inverse, so that it stays square to its surface when
	// the model is stretched more one way than another.
	const simd_float3x3 turn = simd_transpose( simd_inverse( simd_matrix(
		simd_make_float3( into.columns[0] ), simd_make_float3( into.columns[1] ), simd_make_float3( into.columns[2] ) ) ) );
	for ( size_t i = 0; i < points.size(); ++i ) {
		const simd_float4 at = simd_mul( into, simd_make_float4( points[i].x, points[i].y, points[i].z, 1.f ) );
		model.points.push_back( simd_make_float3( at ) );
		simd_float3 normal{ 0.f, 0.f, 0.f };
		if ( i < normals.size() ) {
			normal = simd_mul( turn, simd_make_float3( normals[i].x, normals[i].y, normals[i].z ) );
			normal = simd_length( normal ) > 1.e-12f ? simd_normalize( normal ) : simd_float3{ 0.f, 0.f, 0.f };
		}
		model.normals.push_back( normal );
	}
	part.first = uint32_t( model.indices.size() );
	if ( indices.empty() ) {
		for ( uint32_t i = 0; i + 2 < points.size(); i += 3 )
			model.indices.insert( model.indices.end(), { base + i, base + i + 1, base + i + 2 } );
	} else {
		for ( size_t i = 0; i + 2 < indices.size(); i += 3 ) {
			if ( indices[i] >= points.size() || indices[i + 1] >= points.size() || indices[i + 2] >= points.size() )
				continue;
			model.indices.insert( model.indices.end(), { base + indices[i], base + indices[i + 1], base + indices[i + 2] } );
		}
	}
	part.count = uint32_t( model.indices.size() ) - part.first;
	// A file that says no way its surface faces is given the way its triangles face.
	if ( normals.size() < points.size() ) {
		for ( uint32_t i = part.first; i + 2 < part.first + part.count; i += 3 ) {
			const uint32_t a = model.indices[i], b = model.indices[i + 1], c = model.indices[i + 2];
			const simd_float3 face = simd_cross( model.points[b] - model.points[a], model.points[c] - model.points[a] );
			for ( const uint32_t corner : { a, b, c } )
				model.normals[corner] += face;
		}
		for ( uint32_t i = base; i < model.points.size(); ++i )
			model.normals[i] = simd_length( model.normals[i] ) > 1.e-12f ? simd_normalize( model.normals[i] )
																		  : simd_float3{ 0.f, 0.f, 1.f };
	}
	if ( part.count )
		model.parts.push_back( part );
}

// Metres with Y up, as glTF has it, to centimetres with Z up: a quarter turn about the first axis.
[[nodiscard]] inline simd_float4x4 fromYUpMetres( float metresPerUnit ) noexcept {
	const float k = 100.f * metresPerUnit;
	return simd_matrix( simd_float4{ k, 0.f, 0.f, 0.f }, simd_float4{ 0.f, 0.f, k, 0.f },
						simd_float4{ 0.f, -k, 0.f, 0.f }, simd_float4{ 0.f, 0.f, 0.f, 1.f } );
}

inline void walk( Model& model, const assets::GltfAsset& asset, uint32_t index, const simd_float4x4& above,
				  uint32_t depth ) {
	if ( index >= asset.nodes.size() || depth > 256u )
		return;
	const assets::GltfNode& node = asset.nodes[index];
	const simd_float4x4 here = simd_mul(
		above, placed( simd_float3{ node.translation.x, node.translation.y, node.translation.z },
					   simd_quaternion( node.rotation.x, node.rotation.y, node.rotation.z, node.rotation.w ),
					   simd_float3{ node.scale.x, node.scale.y, node.scale.z } ) );
	if ( node.meshIndex >= 0 && size_t( node.meshIndex ) < asset.meshes.size() ) {
		for ( const assets::GltfPrimitive& each : asset.meshes[size_t( node.meshIndex )].primitives ) {
			Model::Part part;
			if ( each.materialIndex >= 0 && size_t( each.materialIndex ) < asset.materials.size() ) {
				const assets::GltfPbrMaterial& material = asset.materials[size_t( each.materialIndex )];
				part.rgba[0] = material.baseColorFactor.x;
				part.rgba[1] = material.baseColorFactor.y;
				part.rgba[2] = material.baseColorFactor.z;
				part.rgba[3] = material.baseColorFactor.w;
				part.metallic = material.metallicFactor;
				part.roughness = material.roughnessFactor;
			}
			take( model, here, each.positions, each.normals, each.indices, part );
		}
	}
	for ( const uint32_t child : node.children )
		walk( model, asset, child, here, depth + 1u );
}

[[nodiscard]] inline bool slurp( const std::filesystem::path& path, std::string& out ) {
	std::ifstream file( path, std::ios::binary );
	if ( !file )
		return false;
	std::stringstream text;
	text << file.rdbuf();
	out = text.str();
	return true;
}

} // namespace detail

// Reads a model file with the engine's reader for its kind, and measures it.
[[nodiscard]] inline std::shared_ptr<const Model>
modelFrom( const std::filesystem::path& path, const assets::MultiDomainGraphsOpenAssetsAndTelemetryConfig& config ) {
	auto model = std::make_shared<Model>();
	std::string extension = path.extension().string();
	for ( char& each : extension )
		each = char( std::tolower( static_cast<unsigned char>( each ) ) );
	std::error_code failed;
	const uintmax_t size = std::filesystem::file_size( path, failed );
	if ( failed ) {
		model->refusal = "is not there";
		return model;
	}
	if ( size > config.assets.maxGlbBytes ) {
		model->refusal = "is larger than the engine's settings let it read";
		return model;
	}
	std::string bytes;
	if ( !detail::slurp( path, bytes ) ) {
		model->refusal = "could not be read";
		return model;
	}
	const auto refused = [&]( const assets::AssetIoDiagnostic& told ) {
		model->refusal = "the engine would not read it: " + std::string( assets::assetIoErrorName( told.code ) ) +
						 ( told.detail.empty() ? "" : ", " + told.detail );
	};
	if ( extension == ".glb" || extension == ".gltf" ) {
		assets::AssetIoResult<assets::GltfAsset> read =
			assets::AssetIoResult<assets::GltfAsset>::failure( assets::AssetIoDiagnostic{} );
		if ( extension == ".glb" ) {
			read = assets::parseGlb(
				std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( bytes.data() ), bytes.size() ), config );
		} else {
			// A glTF text file keeps its numbers inside itself or in a file of the same name beside it.
			std::string beside;
			std::filesystem::path buffer = path;
			buffer.replace_extension( ".bin" );
			(void)detail::slurp( buffer, beside );
			read = assets::parseGltfJson(
				bytes, std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( beside.data() ), beside.size() ),
				config );
		}
		if ( !read ) {
			refused( read.error() );
			return model;
		}
		const assets::GltfAsset& asset = read.value();
		// What stands at the top: the scene's own list, or every node that is nobody's child.
		std::vector<uint32_t> roots = asset.sceneRootNodes;
		if ( roots.empty() ) {
			std::vector<bool> child( asset.nodes.size(), false );
			for ( const assets::GltfNode& node : asset.nodes )
				for ( const uint32_t each : node.children )
					if ( each < child.size() )
						child[each] = true;
			for ( uint32_t i = 0; i < asset.nodes.size(); ++i )
				if ( !child[i] )
					roots.push_back( i );
		}
		const simd_float4x4 into = detail::fromYUpMetres( 1.f );
		for ( const uint32_t root : roots )
			detail::walk( *model, asset, root, into, 0u );
	} else if ( extension == ".usda" ) {
		const auto read = assets::parseUsda( bytes, config );
		if ( !read ) {
			refused( read.error() );
			return model;
		}
		const assets::UsdScene& scene = read.value();
		const float metres = float( scene.metersPerUnit );
		const simd_float4x4 into = scene.upAxis == "Z" ? simd_matrix( simd_float4{ 100.f * metres, 0.f, 0.f, 0.f },
																	   simd_float4{ 0.f, 100.f * metres, 0.f, 0.f },
																	   simd_float4{ 0.f, 0.f, 100.f * metres, 0.f },
																	   simd_float4{ 0.f, 0.f, 0.f, 1.f } )
														: detail::fromYUpMetres( metres );
		// Each prim's place is its own turned and moved by every prim above it.
		std::vector<simd_float4x4> placed( scene.prims.size(), matrix_identity_float4x4 );
		for ( size_t i = 0; i < scene.prims.size(); ++i ) {
			const assets::UsdPrim& prim = scene.prims[i];
			const assets::UsdTransform& t = prim.transform;
			const simd_float4x4 own = detail::placed(
				simd_float3{ float( t.translate.x ), float( t.translate.y ), float( t.translate.z ) },
				simd_quaternion( t.orient.x, t.orient.y, t.orient.z, t.orient.w ),
				simd_float3{ float( t.scale.x ), float( t.scale.y ), float( t.scale.z ) } );
			const bool child = prim.parentIndex >= 0 && size_t( prim.parentIndex ) < i;
			placed[i] = child ? simd_mul( placed[size_t( prim.parentIndex )], own ) : own;
			if ( prim.mesh.points.empty() )
				continue;
			// Faces of any number of corners, as fans of triangles from each one's first corner.
			std::vector<uint32_t> triangles;
			size_t at = 0;
			for ( const int32_t count : prim.mesh.faceVertexCounts ) {
				if ( count < 3 || at + size_t( count ) > prim.mesh.faceVertexIndices.size() )
					break;
				for ( int32_t corner = 1; corner + 1 < count; ++corner )
					for ( const size_t each : { at, at + size_t( corner ), at + size_t( corner ) + 1u } )
						triangles.push_back( uint32_t( std::max( prim.mesh.faceVertexIndices[each], 0 ) ) );
				at += size_t( count );
			}
			Model::Part part;
			part.rgba[0] = prim.material.diffuseColor.x;
			part.rgba[1] = prim.material.diffuseColor.y;
			part.rgba[2] = prim.material.diffuseColor.z;
			part.metallic = prim.material.metallic;
			part.roughness = prim.material.roughness;
			// A normal for each corner of a face, and not for each point, cannot be laid beside the points.
			const bool perPoint = prim.mesh.normals.size() == prim.mesh.points.size();
			detail::take( *model, simd_mul( into, placed[i] ), prim.mesh.points,
						  perPoint ? std::span<const assets::Vec3f>( prim.mesh.normals ) : std::span<const assets::Vec3f>(),
						  triangles, part );
		}
	} else {
		model->refusal = "is a kind of file the engine has no reader for";
		return model;
	}
	if ( model->indices.empty() ) {
		model->refusal = "holds no triangles the engine could read";
		return model;
	}
	model->low = model->high = model->points.front();
	for ( const simd_float3 at : model->points ) {
		model->low = simd_min( model->low, at );
		model->high = simd_max( model->high, at );
	}
	if ( const auto fit = ::engine::geometry::fitObbPca( model->points ); fit ) {
		const simd_float3 fitted = fit.value().halfExtents * 2.f;
		std::array<float, 3> sides{ fitted.x, fitted.y, fitted.z };
		std::sort( sides.begin(), sides.end(), std::greater<float>() );
		model->fitted = simd_float3{ sides[0], sides[1], sides[2] };
	}
	return model;
}

// Writes a model where Studio can read it: counts, then points, normals, triangles and parts, as they lie in
// memory on this machine.
[[nodiscard]] inline bool cache( const Model& model, const std::filesystem::path& path ) {
	std::error_code failed;
	std::filesystem::create_directories( path.parent_path(), failed );
	const std::filesystem::path part = path.string() + ".part";
	{
		std::ofstream file( part, std::ios::binary | std::ios::trunc );
		if ( !file )
			return false;
		const uint32_t head[5] = { 0x4D53524Fu, 1u, uint32_t( model.points.size() ), uint32_t( model.indices.size() ),
								   uint32_t( model.parts.size() ) };
		file.write( reinterpret_cast<const char*>( head ), sizeof head );
		for ( const auto* list : { &model.points, &model.normals } )
			for ( const simd_float3 each : *list ) {
				const float three[3] = { each.x, each.y, each.z };
				file.write( reinterpret_cast<const char*>( three ), sizeof three );
			}
		file.write( reinterpret_cast<const char*>( model.indices.data() ),
					std::streamsize( model.indices.size() * sizeof( uint32_t ) ) );
		for ( const Model::Part& each : model.parts ) {
			const uint32_t range[2] = { each.first, each.count };
			const float look[6] = { each.rgba[0], each.rgba[1], each.rgba[2], each.rgba[3], each.metallic, each.roughness };
			file.write( reinterpret_cast<const char*>( range ), sizeof range );
			file.write( reinterpret_cast<const char*>( look ), sizeof look );
		}
		if ( !file )
			return false;
	}
	std::filesystem::rename( part, path, failed );
	return !failed;
}

class Objects final : public System {
public:
	explicit Objects( std::filesystem::path repository ) : repository_( std::move( repository ) ) {}

	static void describe( std::vector<Kind>& kinds ) {
		kinds.push_back( Kind::of<::engine::world::WorldPlacement>( "world", "object" )
							 .own( "placementId" )
							 .own( "meshIndex" )
							 // Which cooked asset it is: nothing on a stage is cooked.
							 .own( "assetUuid" )
							 .place( "positionCm" )
							 .turn( "rotation" )
							 .file( "file", { "glb", "gltf", "usda" } )
							 // A thing with a model is as large as its model. Only one with none goes by this.
							 .when( "halfExtentsCm", "file", { "" } )
							 .size( "halfExtentsCm", { .about = "rotation", .by = "scale" } )
							 .looks( "object", "solid" )
							 .first( { "file", "scale", "rotation" } ) );
	}

	void build( Setting& setting, Recorder& record ) override {
		const auto config = configured<assets::MultiDomainGraphsOpenAssetsAndTelemetryConfig>(
			setting, "Tools/Frontier/MultiDomainGraphsOpenAssetsAndTelemetry" );
		for ( const Item& item : setting.document.items ) {
			if ( item.kind != "world.object" )
				continue;
			auto placement = made<::engine::world::WorldPlacement>( item, setting.faults, {}, { "file" } );
			if ( !placement )
				continue;
			placement->placementId = numberOf( item.id );
			simd_float3 low = -placement->halfExtentsCm, high = placement->halfExtentsCm;
			const std::string named( item.values.at( "file" ).string() );
			if ( !named.empty() ) {
				const std::filesystem::path given( named );
				const std::filesystem::path path = given.is_absolute() ? given : repository_ / given;
				const std::shared_ptr<const Model> model = loaded( path, config );
				if ( !model->refusal.empty() ) {
					setting.faults.push_back( { item.id, "file", model->refusal } );
				} else {
					low = model->low;
					high = model->high;
					record.text( item.id, "mesh", model->cached );
					record.value( item.id, "triangles", double( model->indices.size() / 3u ) );
					record.value( item.id, "corners", double( model->points.size() ) );
					record.place( item.id, "sizeCm", v3( ( high - low ) * placement->scale ) );
					// The engine's own fit of a box to the model as the file has it, longest side first.
					record.place( item.id, "fittedCm", v3( model->fitted ) );
				}
			}
			// How it stands, for whoever draws its model.
			record.place( item.id, "positionCm", v3( placement->positionCm ) );
			record.place( item.id, "scale", v3( placement->scale ) );
			record.place( item.id, "turn", V3{ placement->rotation.vector.x, placement->rotation.vector.y, placement->rotation.vector.z } );
			record.value( item.id, "turn.w", placement->rotation.vector.w );
			// Its box, where it stands and as it is turned and scaled: the model's own, or the placement's
			// where it has no model.
			const simd_float4x4 into = detail::placed( placement->positionCm, placement->rotation, placement->scale );
			const auto corner = [&]( int i ) {
				const simd_float3 at{ i & 1 ? high.x : low.x, i & 2 ? high.y : low.y, i & 4 ? high.z : low.z };
				return v3( simd_make_float3( simd_mul( into, simd_make_float4( at, 1.f ) ) ) );
			};
			Shape box{ "segments", named.empty() ? "first" : "quiet", {} };
			for ( int i = 0; i < 8; ++i )
				for ( const int bit : { 1, 2, 4 } )
					if ( !( i & bit ) ) {
						box.points.push_back( corner( i ) );
						box.points.push_back( corner( i | bit ) );
					}
			record.shape( item.id, std::move( box ) );
		}
	}

	void step( Frame&, Recorder& ) override {}

private:
	// A file is read once for as long as it stays the same, however many times the stage is performed.
	[[nodiscard]] std::shared_ptr<const Model>
	loaded( const std::filesystem::path& path, const assets::MultiDomainGraphsOpenAssetsAndTelemetryConfig& config ) {
		static std::map<std::string, std::shared_ptr<const Model>> kept;
		std::error_code failed;
		const auto written = std::filesystem::last_write_time( path, failed );
		const uintmax_t size = failed ? 0u : std::filesystem::file_size( path, failed );
		const std::string key = path.string() + "|" + std::to_string( size ) + "|" +
								std::to_string( failed ? 0ll : static_cast<long long>( written.time_since_epoch().count() ) ) + "|" +
								std::to_string( config.enabled );
		if ( const auto found = kept.find( key ); found != kept.end() )
			return found->second;
		if ( kept.size() >= 64u )
			kept.clear();
		auto model = std::make_shared<Model>( *modelFrom( path, config ) );
		if ( model->refusal.empty() ) {
			char name[32];
			std::snprintf( name, sizeof name, "%016llx.mesh",
						   static_cast<unsigned long long>( std::hash<std::string>{}( key ) ) );
			const std::filesystem::path out = repository_ / "Saved" / "OrraMetal" / "Studio" / "stage-models" / name;
			if ( cache( *model, out ) )
				model->cached = out.string();
			else
				model->refusal = "was read, and could not be written where Studio looks for it";
		}
		kept[key] = model;
		return model;
	}

	std::filesystem::path repository_;
};

} // namespace orra::stage
