#pragma once
#include "Engine/Build/ShaderManifest.hpp"
#include <cctype>
#include <string>
#include <sstream>
#include <iomanip>

namespace engine::build::shaders {
inline std::string bindingName( const Binding& b ) {
	return "orra_" + b.stage + "_" + b.entry + "_" + b.argument;
}
// Use the same generated symbol in [[buffer(...)]] and setFragmentBytes:atIndex:.
// Do not reuse a binding selected for a different stage or entry point.
inline std::string bindingHeader( const Plan& plan ) {
	std::string text = "#pragma once\n// Generated from the active shader contract. Do not edit.\n";
	std::set<std::string> symbols;
	for ( const auto& b : plan.bindings ) {
		const auto symbol = bindingName( b );
		detail::check(
			symbol.find_first_not_of( "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_" ) ==
				std::string::npos,
			b.feature, "non-identifier stage, entry or binding" );
		detail::check( symbols.insert( symbol ).second, b.feature, "duplicate argument " + symbol );
		text += "enum : unsigned { " + symbol + " = " + std::to_string( b.buffer ) + "u };\n";
	}
	return text;
}
inline std::string description( const Plan& plan, const std::string& query ) {
	std::ostringstream out;
	if ( query.empty() )
		out << plan.order.size() << " modules, " << plan.files.size() << " shader inputs, "
			<< plan.bindings.size() << " bindings\n";
	bool match = query.empty();
	auto explainImports = [&]( const std::string& module ) {
		if ( query.empty() )
			return;
		const auto& downstream = plan.dependents.at( module );
		if ( !downstream.empty() ) {
			out << "  Modules importing " << module << " directly or indirectly\n";
			for ( const auto& id : downstream )
				out << "    " << id << "\n";
		}
	};
	for ( const auto& b : plan.bindings ) {
		if ( !query.empty() && query != b.feature && query != b.owner && query != b.argument &&
			 query != b.profile )
			continue;
		match = true;
		out << b.feature << " (" << b.owner << ")\n  " << b.stage << " " << b.entry << " / " << b.argument
			<< " / buffer " << b.buffer << "\n  C++ " << b.header << "\n  Setting " << b.profile << " / "
			<< b.option << "\n  Verify " << b.test << "\n";
		if ( !query.empty() )
			for ( const auto& s : plan.files )
				if ( s.owner == b.owner )
					out << "  " << s.path.generic_string() << "\n";
	}
	for ( const auto& group : plan.order ) {
		if ( !query.empty() && query != group )
			continue;
		match = true;
		out << group << "\n";
		explainImports( group );
		for ( const auto& s : plan.files )
			if ( s.owner == group )
				out << "  " << s.path.generic_string() << "\n";
	}
	if ( !match )
		for ( const auto& s : plan.files )
			if ( s.path.generic_string() == query || s.path.filename() == query ) {
				match = true;
				out << s.path.generic_string() << " is supplied by " << s.owner << "\n";
				explainImports( s.owner );
			}
	detail::check( match, query, "unknown feature, module or source" );
	return out.str();
}
inline std::string report( const Plan& plan ) {
	// JSON usable by editors. Keep human-readable output out of this stream.
	std::ostringstream out;
	out << "{\"sources\":[";
	bool comma = false;
	for ( const auto& f : plan.files ) {
		if ( comma )
			out << ",";
		out << "{\"module\":" << std::quoted( f.owner )
			<< ",\"path\":" << std::quoted( f.path.generic_string() ) << "}";
		comma = true;
	}
	out << "],\"bindings\":[";
	comma = false;
	for ( const auto& b : plan.bindings ) {
		if ( comma )
			out << ",";
		out << "{\"feature\":" << std::quoted( b.feature ) << ",\"module\":" << std::quoted( b.owner )
			<< ",\"stage\":" << std::quoted( b.stage ) << ",\"entry\":" << std::quoted( b.entry )
			<< ",\"argument\":" << std::quoted( b.argument ) << ",\"buffer\":" << b.buffer
			<< ",\"header\":" << std::quoted( b.header ) << ",\"profile\":" << std::quoted( b.profile )
			<< ",\"option\":" << std::quoted( b.option ) << ",\"test\":" << std::quoted( b.test ) << "}";
		comma = true;
	}
	out << "]}\n";
	return out.str();
}
inline std::string inputs( const Plan& plan ) {
	std::string out;
	for ( auto& f : plan.files )
		out += f.path.generic_string() + "\n";
	return out;
}
inline Plan prepare( core::ConfigRegistry& registry, const std::filesystem::path& root,
					 const std::string& name ) {
	const auto& declared = *core::requireConfigOrThrow( registry.loadGame<Manifest>( name ) );
	const auto& graph = *core::requireConfigOrThrow( FeatureShaderGraphConfig::loadDefaultConfig( registry ) );
	auto plan = resolve( declared, root, graph );
	(void)bindingHeader( plan );
	return plan;
}
} // namespace engine::build::shaders
