// Studio's checks, as one program: every suite, or the ones named, each against its installed helper or the program
// given. Each case says ok or NO with why; the program ends 1 when any failed, so that the native runner counts it.
//
//   studio-checks [bind] [stage] [mcp] [--program PATH] [--reports DIR]
//
// Run from the repository's root: Tools/orra test run --binary Saved/OrraMetal/Studio/studio-checks

#include "Checks/Check.hpp"

#include "Checks/BindChecks.hpp"
#include "Checks/McpChecks.hpp"
#include "Checks/StageChecks.hpp"

#include <iostream>

using namespace orra::studio::checks;

namespace {

// The program each suite works, as Studio installs it.
[[nodiscard]] std::filesystem::path installed( const std::filesystem::path& root, std::string_view suite ) {
	const char* name = suite == "bind" ? "orra-bind" : suite == "stage" ? "orra-stage" : "orra-mcp";
	return root / "Saved/OrraMetal/Studio" / name;
}

[[nodiscard]] std::string firstLine( std::string_view text ) {
	const size_t end = text.find( '\n' );
	return std::string( end == std::string_view::npos ? text : text.substr( 0, end ) );
}

} // namespace

int main( int argc, const char* argv[] ) {
	std::vector<std::string> wanted;
	std::filesystem::path program, reports;
	for ( int i = 1; i < argc; ++i ) {
		const std::string_view argument = argv[i];
		if ( argument == "--program" && i + 1 < argc ) {
			program = argv[++i];
		} else if ( argument == "--reports" && i + 1 < argc ) {
			reports = argv[++i];
		} else if ( argument == "bind" || argument == "stage" || argument == "mcp" ) {
			wanted.emplace_back( argument );
		} else {
			std::cerr << "studio-checks: what is " << argument << "?\n"
					  << "usage: studio-checks [bind] [stage] [mcp] [--program PATH] [--reports DIR]\n";
			return 2;
		}
	}
	if ( wanted.empty() )
		wanted = { "bind", "stage", "mcp" };
	if ( !program.empty() && wanted.size() != 1 ) {
		std::cerr << "studio-checks: --program names one program, so name the one suite it is for\n";
		return 2;
	}
	const std::filesystem::path root = std::filesystem::current_path();
	size_t failed = 0;
	for ( const std::string& suite : wanted ) {
		const Where where{ root, program.empty() ? installed( root, suite ) : program };
		if ( !std::filesystem::exists( where.program ) ) {
			std::cout << "NO  " << suite << ": " << where.program.string() << " is not built\n";
			++failed;
			continue;
		}
		std::cout << "== " << suite << " (" << where.program.string() << ")\n" << std::flush;
		const TestSuiteReport report = suite == "bind" ? bindSuite( where ) : suite == "stage" ? stageSuite( where ) : mcpSuite( where );
		for ( const auto& result : report.results ) {
			const char* mark = result.passed() ? "  ok  " : result.outcome == TestCaseOutcome::Skipped ? "  --  " : "  NO  ";
			std::cout << mark << result.name;
			if ( !result.stdoutTail.empty() )
				std::cout << ": " << firstLine( result.stdoutTail );
			std::cout << '\n';
			for ( const auto& why : result.assertionFailures )
				std::cout << "        " << why << '\n';
		}
		std::cout << suite << ": " << report.passedCount << " passed, " << report.failedCount << " failed, " << report.skippedCount
				  << " skipped\n"
				  << std::flush;
		failed += report.failedCount + report.timedOutCount + report.crashedCount;
		if ( !reports.empty() ) {
			std::string why;
			if ( !report.writeReports( reports, "studio-" + suite, true, true, &why ) )
				std::cerr << "studio-checks: " << why << '\n';
		}
	}
	std::cout << ( failed ? "STUDIO CHECKS FAILED" : "STUDIO CHECKS PASSED" ) << '\n';
	return failed ? 1 : 0;
}
