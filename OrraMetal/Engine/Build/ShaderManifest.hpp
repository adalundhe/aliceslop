#pragma once
#include "Engine/Build/FeatureShaderGraph.hpp"
#include "Engine/Core/Config.hpp"
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <vector>

namespace engine::build::shaders {
// Build inputs only. Runtime quality, weather and look parameters stay with their
// typed operating profiles. The compiler owns #include expansion and line numbers.
struct Module {
	std::string name;
	std::vector<std::string> imports, sources;
};
struct Binding {
	std::string feature, owner, entry, stage, argument;
	uint32_t buffer = 0;
	std::string header, profile, option, test;
};
struct Manifest {
	std::vector<std::string> roots;
	std::vector<Module> modules;
	std::vector<Binding> bindings;
	static core::ConfigResult<Manifest> fromConfig( const core::ConfigObject& object, std::string_view path ) {
		core::ConfigReader input( object, path );
		(void)input.requireSchemaVersion( 1u );
		constexpr size_t max = std::numeric_limits<size_t>::max();
		Manifest m;
		m.roots = input.requireStringVector( "roots", 1, max );
		input.requireObjectArray( "modules", 1, max, [&]( size_t, core::ConfigReader& r ) {
			m.modules.push_back( { r.requireString( "name" ), r.requireStringVector( "imports", 0, max ),
								   r.requireStringVector( "sources", 0, max ) } );
		} );
		input.requireObjectArray( "bindings", 0, max, [&]( size_t, core::ConfigReader& r ) {
			m.bindings.push_back( { r.requireString( "feature" ), r.requireString( "module" ),
									r.requireString( "entry" ), r.requireString( "stage" ),
									r.requireString( "argument" ), r.requireUintAtLeast( "buffer" ),
									r.requireString( "header" ), r.requireString( "profile" ),
									r.requireString( "option" ), r.requireString( "test" ) } );
		} );
		if ( auto s = input.finishStrict(); !s )
			return core::configErr<Manifest>( std::move( s ).error() );
		return core::configOk<Manifest>( std::move( m ) );
	}
};

struct Source {
	std::string owner;
	std::filesystem::path path;
};

struct Plan {
	std::vector<std::string> order;
	std::unordered_map<std::string, std::vector<std::string>> dependents;
	std::vector<Source> files;
	std::vector<Binding> bindings;
	std::string translationUnit() const {
		std::string out;
		if ( !bindings.empty() )
			out += "#include \"OrraShaderBindings.h\"\n";
		for ( const auto& file : files )
			out += "#include <" + file.path.generic_string() + ">\n";
		return out;
	}
	const Binding& explain( std::string_view name ) const {
		for ( const auto& b : bindings )
			if ( b.feature == name )
				return b;
		throw std::invalid_argument( "No active shader feature named '" + std::string( name ) + "'" );
	}
};

namespace detail {
namespace fs = std::filesystem;
inline void check( bool ok, const std::string& context, const std::string& why ) {
	if ( !ok )
		throw std::invalid_argument( "Shader " + context + ": " + why );
}
inline void name( const std::string& value ) {
	check( !value.empty() &&
			   value.find_first_not_of( "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-." ) ==
				   std::string::npos,
		   "name", "expected an identifier, got '" + value + "'" );
}
inline fs::path item( const fs::path& root, const std::string& owner, const std::string& raw,
					  bool folder = false ) {
	const fs::path p( raw );
	check(
		!raw.empty() && !p.is_absolute() && p.lexically_normal() == p && p.generic_string() == raw &&
			p.has_filename() && *p.begin() != ".." && raw != "." &&
			raw.find_first_of( "<>\"\\\n\r\t" ) == std::string::npos &&
			std::none_of( raw.begin(), raw.end(), []( unsigned char c ) { return c < 0x20u || c == 0x7Fu; } ),
		owner, "invalid project path '" + raw + "'" );
	const auto f = root / p;
	std::error_code ec;
	const bool exists = folder ? fs::is_directory( f, ec ) : fs::is_regular_file( f, ec );
	check( exists && !ec, owner, "missing " + raw );
	const auto real = fs::canonical( f, ec );
	check( !ec && real == f, owner, "redirected input " + raw );
	return p;
}
} // namespace detail

struct Draft {
	std::filesystem::path input, staged;
};
inline Plan resolve( const Manifest& m, const std::filesystem::path& workspace,
					 const FeatureShaderGraphConfig& cfg, const Draft* draft = nullptr ) {
	namespace fs = std::filesystem;
	using detail::check;
	const fs::path root = fs::canonical( workspace );
	Plan plan;
	std::map<std::string, const Module*> index;
	FeatureCartridgeRegistry cartridges;
	for ( const auto& group : m.modules ) {
		detail::name( group.name );
		check( !group.imports.empty() || !group.sources.empty(), group.name, "empty module" );
		FeatureCartridgeSpec input;
		input.featureId = group.name;
		input.dependsOnFeatures = group.imports;
		if ( auto r = cartridges.registerCartridge( std::move( input ) ); !r )
			throw std::invalid_argument( r.error().rawMessage );
		index.emplace( group.name, &group );
	}
	const FeatureGraphResolver resolver( cfg );
	auto deps = resolver.dependencies( cartridges, m.roots, FeatureGraphResolver::Order::Declared );
	if ( !deps )
		throw std::invalid_argument( DiagnosticRemapper::formatTerminal( deps.error() ) );
	check( !deps.value().disabledBypass, "roots", "project requires Build/FeatureShaderGraph enabled" );
	auto dependencyPlan = std::move( deps ).value();
	plan.order = std::move( dependencyPlan.topoOrder );
	plan.dependents = std::move( dependencyPlan.reverseDependents );
	std::map<fs::path, std::string> emitted;
	auto append = [&]( const Module& module, const std::string& src ) {
		auto p = detail::item( root, module.name,
							   draft && draft->input == src ? draft->staged.generic_string() : src );
		const auto [it, added] = emitted.emplace( p, module.name );
		check( added, module.name, src + " also belongs to " + it->second + "; import that module instead" );
		plan.files.push_back( { module.name, p } );
	};
	for ( const auto& id : plan.order ) {
		const Module& module = *index.at( id );
		for ( const auto& s : module.sources ) {
			if ( !s.ends_with( "/*.metal" ) ) {
				append( module, s );
				continue;
			}
			const auto folder =
				detail::item( root, module.name, fs::path( s ).parent_path().generic_string(), true );
			std::vector<std::string> matches;
			for ( const auto& e : fs::directory_iterator( root / folder ) )
				if ( e.path().extension() == ".metal" )
					matches.push_back( ( folder / e.path().filename() ).generic_string() );
			if ( draft && draft->input.parent_path() == folder ) {
				auto proposed = draft->input.generic_string();
				if ( std::find( matches.begin(), matches.end(), proposed ) == matches.end() )
					matches.push_back( proposed );
			}
			check( !matches.empty(), module.name, "no sources for " + s );
			std::sort( matches.begin(), matches.end() );
			for ( const auto& f : matches )
				append( module, f );
		}
	}
	check( !plan.files.empty(), "roots", "no active files" );
	using Slot = std::tuple<std::string, std::string, uint32_t>;
	std::map<Slot, std::string> occupied;
	std::set<std::string> features;
	for ( const auto& b : m.bindings ) {
		detail::name( b.feature );
		detail::name( b.entry );
		detail::name( b.argument );
		detail::name( b.option );
		check( features.insert( b.feature ).second, b.feature, "duplicate feature" );
		check( plan.dependents.contains( b.owner ), b.feature,
			   "required module '" + b.owner + "' is not active" );
		check( b.stage == "fragment" || b.stage == "vertex" || b.stage == "kernel", b.feature,
			   "unknown stage " + b.stage );
		const auto [it, added] = occupied.emplace( Slot{ b.stage, b.entry, b.buffer }, b.feature );
		check( added, b.feature,
			   b.stage + " " + b.entry + " buffer " + std::to_string( b.buffer ) + " already belongs to " +
				   it->second );
		for ( const auto* path : { &b.header, &b.profile, &b.test } )
			(void)detail::item( root, b.feature, *path );
		const auto doc = core::parseConfigFile( root / b.profile );
		if ( !doc )
			throw std::invalid_argument( "Shader " + b.feature + ": cannot parse profile " + b.profile );
		check( doc.value().isObject() && doc.value().asObject().contains( b.option ), b.feature,
			   "unknown setting " + b.option + " in " + b.profile );
		plan.bindings.push_back( b );
	}
	return plan;
}
} // namespace engine::build::shaders
