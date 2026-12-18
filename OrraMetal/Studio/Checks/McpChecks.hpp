#pragma once

// The MCP server, worked as a client of it works it. Port of mcp-check.py: see
// Saved/OrraMetal/Studio/research/python-originals.

#include "Checks/Check.hpp"

namespace orra::studio::checks {

[[nodiscard]] inline TestSuiteReport mcpSuite( const Where& where ) {
	TestSuiteReport report{};
	report.suiteName = "StudioMcp";
	engine::testing::StdioJsonRpcClient client{};
	report.addResult( runCase( "starts and initializes", report.suiteName, [&]( InlineCheckContext& context ) {
		std::string why;
		engine::testing::SubprocessOptions options{};
		options.workingDir = where.root;
		if ( !client.start( where.program, {}, options, engine::testing::JsonRpcFraming::NewlineDelimited, 16777216u, &why ) )
			return context.fail( "did not start: " + why );
		const auto initialized = client.initialize( "2025-11-25", "studio-checks", "1" );
		context.expect( initialized.ok(), "initialize: " + whyNot( initialized ) );
	} ) );
	return report;
}

} // namespace orra::studio::checks
