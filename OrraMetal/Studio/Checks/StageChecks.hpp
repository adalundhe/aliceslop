#pragma once

// the stage host, worked as Studio works it. Port of stage-check.py: see Saved/OrraMetal/Studio/research/python-originals.

#include "Checks/Check.hpp"

namespace orra::studio::checks {

[[nodiscard]] inline TestSuiteReport stageSuite( const Where& where ) {
	TestSuiteReport report{};
	report.suiteName = "StudioStage";
	Helper helper;
	report.addResult( runCase( "starts and answers", report.suiteName, [&]( InlineCheckContext& context ) {
		std::string why;
		if ( !helper.start( where, {}, &why ) )
			return context.fail( "did not start: " + why );
		const auto hello = helper.hello();
		context.expect( hello.ok(), "rpc.hello: " + whyNot( hello ) );
	} ) );
	return report;
}

} // namespace orra::studio::checks
