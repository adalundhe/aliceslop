#include "Studio/MCP/Server.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <set>
#include <string>
#include <unistd.h>
#include <vector>

namespace {

int gFailures = 0;

void checkImpl( bool cond, const char* expr, int line ) {
	if ( !cond ) {
		std::fprintf( stderr, "OrraMcpServerTest: CHECK FAILED at line %d: %s\n", line, expr );
		++gFailures;
	}
}

#define CHECK( expr ) checkImpl( static_cast<bool>( expr ), #expr, __LINE__ )

using namespace orra::mcp;

Json modernMeta() {
	return Json::pairs( {
		{ Wire::kProtocolVersionKey, Wire::kModern },
		{ Wire::kClientCapabilitiesKey, Json::object() },
		{ Wire::kClientInfoKey, Json::pairs( { { "name", "unit-test" }, { "version", "1" } } ) },
	} );
}

void testJsonStrictFiniteAndOrder() {
	const std::string text = R"({"b":1,"a":[true,null,-2.5,"x\né"],"c":{"z":{},"y":[]}})";
	Json parsed = Json::parse( text );
	CHECK( parsed.serialize() == text );
	CHECK( parsed["a"][3].stringValue() == std::optional<std::string>( "x\n\xC3\xA9" ) );
	CHECK( parsed["missing"]["deeper"].isNull() );
	CHECK( Json::parse( parsed.pretty() ) == parsed );

	// Whole doubles read as int64; NaN/Inf construct null.
	CHECK( Json::parse( "4" ).intValue() == std::optional<int64_t>( 4 ) );
	CHECK( Json::parse( "4.0" ).intValue() == std::optional<int64_t>( 4 ) );
	CHECK( !Json::parse( "4.5" ).intValue().has_value() );
	CHECK( Json::number( std::numeric_limits<double>::quiet_NaN() ).isNull() );
	CHECK( Json::number( std::numeric_limits<double>::infinity() ).isNull() );

	// Strict RFC 8259 & finite number rejection.
	const std::vector<std::string> bad = {
		"", "{", "[1,]", "{\"a\":1,}", "nul", "\"\x01\"", "1 2", "{\"a\" 1}",
		"1e309", "-1e309", "NaN", "Infinity", "-Infinity", "01", ".5", "1.", "1e",
	};
	for ( const auto& s : bad ) {
		CHECK( !Json::tryParse( s ).has_value() );
	}

	// Truncation produces valid marked JSON.
	std::vector<Json> rows;
	for ( int i = 0; i < 400; ++i ) {
		rows.push_back( Json::pairs( {
			{ "name", "method." + std::to_string( i ) },
			{ "summary", std::string( 150, 'w' ) },
		} ) );
	}
	auto fitted = Truncation::fit( Json::array( std::move( rows ) ), 6000 );
	CHECK( fitted.truncated );
	std::string ser = fitted.value.serialize();
	CHECK( ser.size() < 9000 );
	CHECK( ser.find( Truncation::kMarker ) != std::string::npos );
	CHECK( Json::parse( ser ) == fitted.value );
	CHECK( fitted.value[0]["summary"].stringValue().value_or( "" ).size() == 150 );
}

void testSkillFrontmatterAndNames() {
	// Ported from StudioTests.swift: frontmatterReadsPlainAndQuotedScalars
	const std::string text =
		"---\n"
		"name: frame-capture\n"
		"description: Use when a frame is needed. It covers views, exposure and files.\n"
		"license: \"Apache-2.0\"\n"
		"note: 'it''s quoted'\n"
		"count: 3\n"
		"ratio: 0.5\n"
		"draft: false\n"
		"---\n"
		"# Body\n";
	auto parsed = SkillLibrary::frontmatter( text );
	CHECK( parsed.value.has_value() );
	if ( parsed.value ) {
		std::vector<std::string> expectedKeys = { "name", "description", "license", "note", "count", "ratio", "draft" };
		CHECK( parsed.value->keys() == expectedKeys );
		CHECK( parsed.value->atOrNull( "description" ).stringValue() ==
			   std::optional<std::string>( "Use when a frame is needed. It covers views, exposure and files." ) );
		CHECK( parsed.value->atOrNull( "license" ) == Json::string( "Apache-2.0" ) );
		CHECK( parsed.value->atOrNull( "note" ) == Json::string( "it's quoted" ) );
		CHECK( parsed.value->atOrNull( "count" ) == Json::integer( 3 ) );
		CHECK( parsed.value->atOrNull( "ratio" ) == Json::number( 0.5 ) );
		CHECK( parsed.value->atOrNull( "draft" ) == Json::boolean( false ) );
	}

	// Ported from StudioTests.swift: frontmatterRefusesWhatItCannotReadExactly
	const std::vector<std::string> refused = {
		"name: a\ndescription: uses: a colon",
		"name: a\ndescription: >\n  folded",
		"name: a\ntools: [Read, Write]",
		"name: a\nmetadata:\n  author: x",
		"name: a\nwhen: yes",
		"name: a\nversion: 1e3",
		"name: a\noverflow: 1e309",
		"name: a\ndate: 2026-12-16",
		"name: a\nname: b",
	};
	for ( const auto& body : refused ) {
		std::string doc = "---\n" + body + "\n---\n";
		CHECK( !SkillLibrary::frontmatter( doc ).value.has_value() );
	}
	CHECK( !SkillLibrary::frontmatter( "# No frontmatter" ).value.has_value() );

	// Ported from StudioTests.swift: skillNamesFollowTheAgentSkillsRule
	CHECK( SkillLibrary::isValidName( "engine-api" ) );
	CHECK( !SkillLibrary::isValidName( "Engine" ) );
	CHECK( !SkillLibrary::isValidName( "a--b" ) );
	CHECK( !SkillLibrary::isValidName( "-a" ) );
	CHECK( !SkillLibrary::isValidName( "a-" ) );
	CHECK( !SkillLibrary::isValidName( std::string( 65, 'a' ) ) );
}

void testSkillManifestSha256() {
	// Ported from StudioTests.swift: skillManifestListsEveryFileWithItsDigest
	namespace fs = std::filesystem;
	std::error_code ec;
	fs::path home = fs::temp_directory_path( ec ) / ( "orra-mcp-skill-test-" + std::to_string( ::getpid() ) );
	fs::remove_all( home, ec );
	fs::path skillDir = home / "sample-skill";
	fs::create_directories( skillDir / "references", ec );

	auto writeStr = []( const fs::path& p, std::string_view s ) {
		std::ofstream ofs( p, std::ios::binary );
		ofs.write( s.data(), static_cast<std::streamsize>( s.size() ) );
	};
	writeStr( skillDir / "SKILL.md", "---\nname: sample-skill\ndescription: A sample.\n---\nBody\n" );
	writeStr( skillDir / "references" / "notes with space.md", "notes" );
	writeStr( skillDir / ".DS_Store", "hidden" );

	SkillLibrary lib( { home.string() } );
	auto found = lib.skills();
	CHECK( found.size() == 1 );
	if ( found.size() == 1 ) {
		CHECK( found[0].name == "sample-skill" );
		CHECK( found[0].uri() == "skill://sample-skill/SKILL.md" );
		CHECK( found[0].files.size() == 2 );
		if ( found[0].files.size() == 2 ) {
			CHECK( found[0].files[0].uri == "skill://sample-skill/SKILL.md" );
			CHECK( found[0].files[1].uri == "skill://sample-skill/references/notes%20with%20space.md" );
			// SHA-256 of the five bytes "notes".
			CHECK( found[0].files[1].digest == "sha256:ab5aa97074c454a0632057e704220d9a6678fbf773a0a5806fc09b8173b07309" );
			CHECK( found[0].files[1].size == 5 );
		}
	}
	CHECK( !lib.file( "skill://sample-skill/.DS_Store" ).has_value() );
	CHECK( lib.problems().empty() );

	fs::remove_all( home, ec );
}

void testStagePathStepsAndEvents() {
	// Ported from StudioTests.swift: aPathIsTheStepsThatLeadThere
	auto s1 = StageHelper::parseSteps( "keys[1].value" );
	CHECK( s1.size() == 3 && !s1[0].isIndex && s1[0].key == "keys" && s1[1].isIndex && s1[1].index == 1 && !s1[2].isIndex && s1[2].key == "value" );
	auto s2 = StageHelper::parseSteps( "posCm" );
	CHECK( s2.size() == 1 && s2[0].key == "posCm" );
	auto s3 = StageHelper::parseSteps( "a.b[0][2]" );
	CHECK( s3.size() == 4 && s3[2].index == 0 && s3[3].index == 2 );

	for ( const char* wrong : { "posCm[", "", "a[x]", "a[-1]", "[0]", "a]" } ) {
		bool threw = false;
		try { (void)StageHelper::parseSteps( wrong ); } catch ( ... ) { threw = true; }
		CHECK( threw );
	}

	Json kinds = Json::pairs( {
		{ "kinds", Json::array( { Json::pairs( { { "kind", "people.mark" }, { "role", "mark" } } ) } ) },
	} );
	JsonText doc( StageHelper::kFreshStage );
	StageHelper::applyEditStep( Json::pairs( { { "add", Json::pairs( { { "kind", "people.mark" }, { "name", "Door" } } ) } } ), kinds, doc );
	StageHelper::applyEditStep( Json::pairs( { { "set", Json::pairs( { { "id", "mark" }, { "path", "posCm" }, { "value", Json::array( { 1, 2, 3 } ) } } ) } } ), kinds, doc );
	StageHelper::applyEditStep( Json::pairs( { { "length", 4 } } ), kinds, doc );
	Json val = doc.value();
	CHECK( val["seconds"].intValue() == std::optional<int64_t>( 4 ) );
	CHECK( val["items"][0]["id"].stringValue() == std::optional<std::string>( "mark" ) );
	CHECK( val["items"][0]["name"].stringValue() == std::optional<std::string>( "Door" ) );
	CHECK( val["items"][0]["values"]["posCm"][2].intValue() == std::optional<int64_t>( 3 ) );
	StageHelper::applyEditStep( Json::pairs( { { "remove", "mark" } } ), kinds, doc );
	CHECK( doc.value()["items"].arrayPtr()->empty() );
}

void testEngineMethodSchemaGeneration() {
	// Ported from StudioTests.swift: engineMethodsBecomeToolsWithTheirOwnSchemas
	Json catalog = Json::pairs( {
		{ "methods", Json::array( {
			Json::pairs( {
				{ "name", "camera.set" },
				{ "summary", "Moves the camera." },
				{ "access", "write" },
				{ "params", Json::pairs( {
					{ "type", "object" },
					{ "properties", Json::pairs( { { "yaw", Json::pairs( { { "type", "number" } } ) } } ) },
					{ "additionalProperties", false },
				} ) },
			} ),
			Json::pairs( {
				{ "name", "engine.quit" },
				{ "summary", "Ends the session." },
				{ "access", "destructive" },
				{ "params", Json::pairs( { { "type", "object" }, { "properties", Json::object() }, { "additionalProperties", false } } ) },
			} ),
		} ) },
	} );
	auto methods = EngineLink::methodsIn( catalog );
	CHECK( methods.size() == 2 );
	CHECK( methods[0].toolName() == "camera_set" );
	CHECK( methods[1].toolName() == "engine_quit" );
	Json tool0 = CoreTools::engineToolDefinition( methods[0] );
	CHECK( tool0["inputSchema"]["properties"]["yaw"]["type"].stringValue() == std::optional<std::string>( "number" ) );
	CHECK( tool0["annotations"]["readOnlyHint"].boolValue() == std::optional<bool>( false ) );
	Json tool1 = CoreTools::engineToolDefinition( methods[1] );
	CHECK( tool1["annotations"]["destructiveHint"].boolValue() == std::optional<bool>( true ) );
}

void testServerDualEraToolsPromptsResourcesCompletion() {
	Workspace ws = Workspace::discover();
	Server server( ws, "/bin/false" );

	// 1. Validate all 29 static tool definitions (ported + expanded from toolDefinitionsFitWhatClientsAccept).
	const auto& tools = server.staticTools();
	CHECK( tools.size() == 29 );
	std::set<std::string> names;
	std::vector<std::string> alwaysLoad;
	for ( const auto& t : tools ) {
		const Json& def = t.definition;
		std::string name = def["name"].stringValue().value_or( "" );
		CHECK( name == t.name );
		CHECK( names.insert( name ).second );
		CHECK( name.size() >= 1 && name.size() <= 64 );
		for ( unsigned char c : name ) {
			CHECK( std::isalnum( c ) || c == '_' || c == '-' );
		}
		std::string desc = def["description"].stringValue().value_or( "" );
		CHECK( desc.size() > 80 && desc.size() <= 4096 );
		CHECK( def["inputSchema"]["type"].stringValue() == std::optional<std::string>( "object" ) );
		CHECK( def["inputSchema"]["anyOf"].isNull() );
		CHECK( def["inputSchema"]["oneOf"].isNull() );
		CHECK( def["inputSchema"]["allOf"].isNull() );
		if ( const auto* props = def["inputSchema"]["properties"].objectPtr() ) {
			for ( const auto& pm : props->members() ) {
				CHECK( pm.key.size() >= 1 && pm.key.size() <= 64 );
				CHECK( !pm.value()["description"].stringValue().value_or( "" ).empty() );
			}
		}
		if ( def["_meta"]["anthropic/alwaysLoad"].boolValue().value_or( false ) ) {
			alwaysLoad.push_back( name );
		}
	}
	std::vector<std::string> expectedAlways = { "status", "search", "execute", "capture" };
	CHECK( alwaysLoad == expectedAlways );
	std::string instr = server.instructions();
	CHECK( instr.size() > 200 && instr.size() <= 4096 );

	// 2. Modern era (2026-07-28) server/discover & error checks.
	auto disc = server.respond( "server/discover", Json::pairs( { { "_meta", modernMeta() } } ), "d1", nullptr );
	CHECK( disc.has_value() && ( *disc )["result"]["resultType"].stringValue() == std::optional<std::string>( "complete" ) );
	CHECK( ( *disc )["result"]["_meta"][Wire::kServerInfoKey]["version"].stringValue() == std::optional<std::string>( "0.2.0" ) );
	CHECK( ( *disc )["result"]["capabilities"]["extensions"][Wire::kSkillsExtension].isObject() );
	CHECK( ( *disc )["result"]["capabilities"]["extensions"][Wire::kTasksExtension].isObject() );

	auto badVer = server.respond( "server/discover", Json::pairs( {
		{ "_meta", Json::pairs( { { Wire::kProtocolVersionKey, "2099-01-01" }, { Wire::kClientCapabilitiesKey, Json::object() } } ) },
	} ), 2, nullptr );
	CHECK( badVer.has_value() && ( *badVer )["error"]["code"].intValue() == std::optional<int64_t>( Failure::kUnsupportedVersion ) );

	// 3. Legacy era (2025-11-25) initialize handshake.
	auto init = server.respond( "initialize", Json::pairs( {
		{ "protocolVersion", "2025-11-25" }, { "capabilities", Json::object() },
	} ), 3, nullptr );
	CHECK( init.has_value() && ( *init )["result"]["protocolVersion"].stringValue() == std::optional<std::string>( "2025-11-25" ) );
	CHECK( ( *init )["result"]["resultType"].isNull() );
	CHECK( ( *init )["result"]["capabilities"]["extensions"].isNull() );

	// 4. prompts/list & prompts/get (all 6 guided workflows).
	auto pList = server.respond( "prompts/list", Json::pairs( { { "_meta", modernMeta() } } ), 4, nullptr );
	CHECK( pList.has_value() && ( *pList )["result"]["prompts"].arrayPtr()->size() == 6 );
	auto pGet = server.respond( "prompts/get", Json::pairs( {
		{ "_meta", modernMeta() },
		{ "name", "scaffold-engine-module" },
		{ "arguments", Json::pairs( { { "domain", "Physics" }, { "name", "DemoSolver" } } ) },
	} ), 5, nullptr );
	CHECK( pGet.has_value() && !( *pGet )["result"]["messages"].arrayPtr()->empty() );
	auto pMissingReq = server.respond( "prompts/get", Json::pairs( {
		{ "_meta", modernMeta() }, { "name", "scaffold-engine-module" }, { "arguments", Json::object() },
	} ), 6, nullptr );
	CHECK( pMissingReq.has_value() && ( *pMissingReq )["error"]["code"].intValue() == std::optional<int64_t>( Failure::kInvalidParams ) );

	// 5. resources/templates/list & orra:// reads.
	auto tmpls = server.respond( "resources/templates/list", Json::pairs( { { "_meta", modernMeta() } } ), 7, nullptr );
	CHECK( tmpls.has_value() && ( *tmpls )["result"]["resourceTemplates"].arrayPtr()->size() == 6 );
	for ( const char* uri : { "orra://index", "orra://studios", "orra://wiring/mermaid" } ) {
		auto read = server.respond( "resources/read", Json::pairs( { { "_meta", modernMeta() }, { "uri", uri } } ), 8, nullptr );
		CHECK( read.has_value() && !( *read )["result"]["contents"][0]["text"].stringValue().value_or( "" ).empty() );
	}

	// 6. completion/complete (capped <= 50 with hasMore).
	auto comp = server.respond( "completion/complete", Json::pairs( {
		{ "_meta", modernMeta() },
		{ "ref", Json::pairs( { { "type", "ref/resource" }, { "uri", "orra://config/{module}" } } ) },
		{ "argument", Json::pairs( { { "name", "module" }, { "value", "" } } ) },
	} ), 9, nullptr );
	CHECK( comp.has_value() );
	if ( comp ) {
		const auto* vals = ( *comp )["result"]["completion"]["values"].arrayPtr();
		CHECK( vals != nullptr && vals->size() <= PromptsAndResources::kMaxCompletions );
		if ( ( *comp )["result"]["completion"]["total"].intValue().value_or( 0 ) > 50 ) {
			CHECK( ( *comp )["result"]["completion"]["hasMore"].boolValue() == std::optional<bool>( true ) );
		}
	}

	// 7. logging/setLevel + structured notifications/message.
	std::vector<Json> emitted;
	server.setOutputSink( [&]( const Json& msg ) { emitted.push_back( msg ); } );
	auto logRes = server.respond( "logging/setLevel", Json::pairs( {
		{ "_meta", modernMeta() }, { "level", "info" },
	} ), 10, nullptr );
	CHECK( logRes.has_value() && ( *logRes )["error"].isNull() );
	CHECK( !emitted.empty() && emitted.back()["method"].stringValue() == std::optional<std::string>( "notifications/message" ) );
	server.setOutputSink( nullptr );

	// 8. structuredContent on ToolResult::value(object) + scaffold dry_run default true.
	auto doctorCall = server.respond( "tools/call", Json::pairs( {
		{ "_meta", modernMeta() }, { "name", "doctor" }, { "arguments", Json::object() },
	} ), 11, nullptr );
	CHECK( doctorCall.has_value() && ( *doctorCall )["result"]["structuredContent"].isObject() );
	CHECK( ( *doctorCall )["result"]["structuredContent"]["serverVersion"].stringValue() == std::optional<std::string>( "0.2.0" ) );

	auto scaffCall = server.respond( "tools/call", Json::pairs( {
		{ "_meta", modernMeta() },
		{ "name", "scaffold" },
		{ "arguments", Json::pairs( { { "domain", "Core" }, { "name", "DryRunProbe" } } ) },
	} ), 12, nullptr );
	CHECK( scaffCall.has_value() );
	CHECK( ( *scaffCall )["result"]["isError"].boolValue() == std::optional<bool>( false ) );
	CHECK( ( *scaffCall )["result"]["structuredContent"]["dry_run"].boolValue() == std::optional<bool>( true ) );
	CHECK( ( *scaffCall )["result"]["structuredContent"]["files"][0]["written"].boolValue() == std::optional<bool>( false ) );
}

void testWave1SubsystemMcpTools() {
	namespace fs = std::filesystem;
	Workspace ws = Workspace::discover();
	Server server( ws, "/bin/false" );

	std::error_code ec;
	const fs::path tmpDir = fs::temp_directory_path( ec ) / ( "orra-mcp-wave1-test-" + std::to_string( ::getpid() ) );
	fs::remove_all( tmpDir, ec );
	fs::create_directories( tmpDir, ec );

	auto writeStr = []( const fs::path& p, std::string_view s ) {
		std::ofstream ofs( p, std::ios::binary | std::ios::trunc );
		ofs.write( s.data(), static_cast<std::streamsize>( s.size() ) );
	};

	// 1. import_asset: valid glTF 2.0 triangle + material, plus missing & corrupt negative controls.
	{
		const float verts[9] = { 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f };
		std::vector<uint8_t> raw( sizeof( verts ) );
		std::memcpy( raw.data(), verts, sizeof( verts ) );
		const std::string b64 = base64Encode( raw );
		const std::string gltfJson =
			std::string( R"({"asset":{"version":"2.0","generator":"orra-mcp-test"},"buffers":[{"byteLength":36,"uri":"data:application/octet-stream;base64,)" ) +
			b64 +
			R"("}],"bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36}],"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"}],"materials":[{"name":"ProbeStone","pbrMetallicRoughness":{"metallicFactor":0.1,"roughnessFactor":0.6}}],"meshes":[{"name":"ProbeTri","primitives":[{"attributes":{"POSITION":0},"material":0}]}]})";
		const fs::path gltfPath = tmpDir / "probe_tri.gltf";
		writeStr( gltfPath, gltfJson );

		auto okRes = server.respond( "tools/call", Json::pairs( {
			{ "_meta", modernMeta() },
			{ "name", "import_asset" },
			{ "arguments", Json::pairs( { { "path", gltfPath.string() } } ) },
		} ), 101, nullptr );
		CHECK( okRes.has_value() );
		if ( okRes ) {
			const Json& r = ( *okRes )["result"];
			CHECK( r["isError"].boolValue() == std::optional<bool>( false ) );
			const Json& sc = r["structuredContent"];
			CHECK( sc["ok"].boolValue() == std::optional<bool>( true ) );
			CHECK( sc["provenance"]["sha256"].stringValue().value_or( "" ).size() == 64u );
			CHECK( sc["counts"]["meshes"].intValue() == std::optional<int64_t>( 1 ) );
			CHECK( sc["counts"]["vertices"].intValue() == std::optional<int64_t>( 3 ) );
			CHECK( sc["counts"]["materials"].intValue() == std::optional<int64_t>( 1 ) );
			CHECK( sc["meshes"][0]["name"].stringValue() == std::optional<std::string>( "ProbeTri" ) );
		}

		auto missRes = server.respond( "tools/call", Json::pairs( {
			{ "_meta", modernMeta() },
			{ "name", "import_asset" },
			{ "arguments", Json::pairs( { { "path", ( tmpDir / "does_not_exist.glb" ).string() } } ) },
		} ), 102, nullptr );
		CHECK( missRes.has_value() );
		if ( missRes ) {
			CHECK( ( *missRes )["result"]["isError"].boolValue() == std::optional<bool>( true ) );
			CHECK( ( *missRes )["result"]["structuredContent"]["ok"].boolValue() == std::optional<bool>( false ) );
			CHECK( !( *missRes )["result"]["structuredContent"]["error_code"].stringValue().value_or( "" ).empty() );
		}

		const fs::path badGlb = tmpDir / "corrupt.glb";
		writeStr( badGlb, "NOT_A_VALID_GLB_FILE_0123456789" );
		auto badRes = server.respond( "tools/call", Json::pairs( {
			{ "_meta", modernMeta() },
			{ "name", "import_asset" },
			{ "arguments", Json::pairs( { { "path", badGlb.string() } } ) },
		} ), 103, nullptr );
		CHECK( badRes.has_value() );
		if ( badRes ) {
			CHECK( ( *badRes )["result"]["isError"].boolValue() == std::optional<bool>( true ) );
			CHECK( ( *badRes )["result"]["structuredContent"]["ok"].boolValue() == std::optional<bool>( false ) );
		}
	}

	// 2. compile_material_graph: valid layered PBR graph + OSL rejection negative control.
	{
		const std::string validGraph = R"({
			"schema_version": 1,
			"name": "mcp_pbr_probe",
			"nodes": [
				{ "id": "base_ggx", "kind": "MicrofacetGGX", "params": { "base_color": [0.7, 0.55, 0.45], "roughness": 0.35, "metallic": 0.1, "ior": 1.5 } },
				{ "id": "coat", "kind": "ClearcoatSlab", "params": { "ior": 1.5, "roughness": 0.08, "weight": 0.6 } },
				{ "id": "layered", "kind": "SlabOver", "inputs": { "top": "coat", "bottom": "base_ggx" } },
				{ "id": "out", "kind": "PhysicalCouplingOutput", "inputs": { "bsdf": "layered" }, "params": { "friction": 0.55, "restitution": 0.1 } }
			]
		})";
		auto okRes = server.respond( "tools/call", Json::pairs( {
			{ "_meta", modernMeta() },
			{ "name", "compile_material_graph" },
			{ "arguments", Json::pairs( { { "graph_json", validGraph }, { "include_source", true } } ) },
		} ), 104, nullptr );
		CHECK( okRes.has_value() );
		if ( okRes ) {
			const Json& r = ( *okRes )["result"];
			CHECK( r["isError"].boolValue() == std::optional<bool>( false ) );
			const Json& sc = r["structuredContent"];
			CHECK( sc["ok"].boolValue() == std::optional<bool>( true ) );
			CHECK( sc["osl_check_passed"].boolValue() == std::optional<bool>( true ) );
			CHECK( sc["white_furnace"]["passed"].boolValue() == std::optional<bool>( true ) );
			CHECK( sc["content_sha256"].stringValue().value_or( "" ).size() == 64u );
			CHECK( sc["metal_source"].stringValue().value_or( "" ).find( "evalMaterial_" ) != std::string::npos );
		}

		const std::string oslGraph = R"({
			"schema_version": 1,
			"name": "mcp_osl_reject",
			"nodes": [
				{ "id": "evil_osl", "kind": "OslScript" },
				{ "id": "base", "kind": "DiffuseLambert", "params": { "albedo": [0.5, 0.5, 0.5] } },
				{ "id": "out", "kind": "PhysicalCouplingOutput", "inputs": { "bsdf": "base" } }
			]
		})";
		auto oslRes = server.respond( "tools/call", Json::pairs( {
			{ "_meta", modernMeta() },
			{ "name", "compile_material_graph" },
			{ "arguments", Json::pairs( { { "graph_json", oslGraph } } ) },
		} ), 105, nullptr );
		CHECK( oslRes.has_value() );
		if ( oslRes ) {
			const Json& r = ( *oslRes )["result"];
			CHECK( r["isError"].boolValue() == std::optional<bool>( true ) );
			const Json& sc = r["structuredContent"];
			CHECK( sc["ok"].boolValue() == std::optional<bool>( false ) );
			CHECK( sc["osl_rejected"].boolValue() == std::optional<bool>( true ) );
			CHECK( sc["error_code"].stringValue() == std::optional<std::string>( "ForbiddenOslNode" ) );
		}
	}

	// 3. compile_script: valid OrraScript module + exact file:line:col type-error diagnostic.
	{
		const std::string validScript =
			"const K_TWO: int = 1 + 1;\n"
			"struct Pair { a: int, b: int }\n"
			"fn add_scaled(x: int, y: int) -> int {\n"
			"    return x + y * K_TWO;\n"
			"}\n";
		auto okRes = server.respond( "tools/call", Json::pairs( {
			{ "_meta", modernMeta() },
			{ "name", "compile_script" },
			{ "arguments", Json::pairs( { { "source", validScript }, { "file_name", "probe_ok.os" } } ) },
		} ), 106, nullptr );
		CHECK( okRes.has_value() );
		if ( okRes ) {
			const Json& r = ( *okRes )["result"];
			CHECK( r["isError"].boolValue() == std::optional<bool>( false ) );
			const Json& sc = r["structuredContent"];
			CHECK( sc["ok"].boolValue() == std::optional<bool>( true ) );
			CHECK( sc["diagnostic_count"].intValue() == std::optional<int64_t>( 0 ) );
			CHECK( sc["counts"]["functions"].intValue() == std::optional<int64_t>( 1 ) );
			CHECK( sc["counts"]["vm_bytecode_ops"].intValue().value_or( 0 ) > 0 );
		}

		const std::string badScript =
			"fn broken(x: int) -> int {\n"
			"    return \"not_an_int\";\n"
			"}\n";
		auto badRes = server.respond( "tools/call", Json::pairs( {
			{ "_meta", modernMeta() },
			{ "name", "compile_script" },
			{ "arguments", Json::pairs( { { "source", badScript }, { "file_name", "probe_err.os" } } ) },
		} ), 107, nullptr );
		CHECK( badRes.has_value() );
		if ( badRes ) {
			const Json& r = ( *badRes )["result"];
			CHECK( r["isError"].boolValue() == std::optional<bool>( true ) );
			const Json& sc = r["structuredContent"];
			CHECK( sc["ok"].boolValue() == std::optional<bool>( false ) );
			CHECK( sc["diagnostic_count"].intValue().value_or( 0 ) >= 1 );
			CHECK( sc["diagnostics"][0]["file"].stringValue() == std::optional<std::string>( "probe_err.os" ) );
			CHECK( sc["diagnostics"][0]["line"].intValue().value_or( 0 ) >= 2 );
			CHECK( sc["diagnostics"][0]["col"].intValue().value_or( 0 ) >= 1 );
		}
	}

	// 4. inspect_font: real macOS SFNT font inspection + missing/corrupt negative controls.
	{
		std::string fontPath;
		for ( const char* cand : { "/System/Library/Fonts/Supplemental/Arial.ttf", "/System/Library/Fonts/Geneva.ttf" } ) {
			if ( fs::is_regular_file( cand, ec ) ) {
				fontPath = cand;
				break;
			}
		}
		if ( !fontPath.empty() ) {
			auto okRes = server.respond( "tools/call", Json::pairs( {
				{ "_meta", modernMeta() },
				{ "name", "inspect_font" },
				{ "arguments", Json::pairs( {
					{ "path", fontPath },
					{ "sample_text", "AV To fi fl OrraMetal" },
					{ "font_size_px", 24.0 },
				} ) },
			} ), 108, nullptr );
			CHECK( okRes.has_value() );
			if ( okRes ) {
				const Json& r = ( *okRes )["result"];
				CHECK( r["isError"].boolValue() == std::optional<bool>( false ) );
				const Json& sc = r["structuredContent"];
				CHECK( sc["ok"].boolValue() == std::optional<bool>( true ) );
				CHECK( sc["sfnt"]["table_count"].intValue().value_or( 0 ) >= 6 );
				CHECK( sc["metrics"]["units_per_em"].intValue().value_or( 0 ) > 0 );
				CHECK( sc["metrics"]["num_glyphs"].intValue().value_or( 0 ) > 0 );
				CHECK( sc["shaping"]["glyph_count"].intValue().value_or( 0 ) > 0 );
				CHECK( sc["shaping"]["total_width_px"].doubleValue().value_or( 0.0 ) > 0.0 );
			}
		}

		auto missRes = server.respond( "tools/call", Json::pairs( {
			{ "_meta", modernMeta() },
			{ "name", "inspect_font" },
			{ "arguments", Json::pairs( { { "path", ( tmpDir / "missing.ttf" ).string() } } ) },
		} ), 109, nullptr );
		CHECK( missRes.has_value() );
		if ( missRes ) {
			CHECK( ( *missRes )["result"]["isError"].boolValue() == std::optional<bool>( true ) );
			CHECK( ( *missRes )["result"]["structuredContent"]["ok"].boolValue() == std::optional<bool>( false ) );
			CHECK( ( *missRes )["result"]["structuredContent"]["error_code"].stringValue() == std::optional<std::string>( "FileNotFound" ) );
		}

		const fs::path badFont = tmpDir / "corrupt.ttf";
		writeStr( badFont, "NOT_A_VALID_SFNT_FONT_HEADER_0123456789" );
		auto badRes = server.respond( "tools/call", Json::pairs( {
			{ "_meta", modernMeta() },
			{ "name", "inspect_font" },
			{ "arguments", Json::pairs( { { "path", badFont.string() } } ) },
		} ), 110, nullptr );
		CHECK( badRes.has_value() );
		if ( badRes ) {
			CHECK( ( *badRes )["result"]["isError"].boolValue() == std::optional<bool>( true ) );
			CHECK( ( *badRes )["result"]["structuredContent"]["ok"].boolValue() == std::optional<bool>( false ) );
			CHECK( ( *badRes )["result"]["structuredContent"]["error_code"].stringValue() == std::optional<std::string>( "InvalidSignature" ) );
		}
	}

	fs::remove_all( tmpDir, ec );
}

} // namespace

int main() {
	testJsonStrictFiniteAndOrder();
	testSkillFrontmatterAndNames();
	testSkillManifestSha256();
	testStagePathStepsAndEvents();
	testEngineMethodSchemaGeneration();
	testServerDualEraToolsPromptsResourcesCompletion();
	testWave1SubsystemMcpTools();

	if ( gFailures > 0 ) {
		std::fprintf( stderr, "OrraMcpServerTest: %d FAILURE(S)\n", gFailures );
		return 1;
	}
	std::printf( "OrraMcpServerTest: ALL PASSED\n" );
	return 0;
}
