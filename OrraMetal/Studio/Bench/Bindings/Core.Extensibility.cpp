// Core, extensibility: what a mod's bytecode costs, which plural a count takes, and how small a patch is.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Core/Extensibility/CrossPlatformI18nReflectionAndScripting.hpp"

#include <array>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using namespace engine::core::extensibility;
using Config = CrossPlatformI18nReflectionAndScriptingConfig;

namespace {

constexpr const char* header = "OrraMetal/Engine/Core/Extensibility/CrossPlatformI18nReflectionAndScripting.hpp";

// --- The script VM -----------------------------------------------------------------------------------------
// The programs are those of the engine's own test. Register 0 takes the argument and holds the result.

enum class Script { RecursiveFibonacci, IterativeFibonacci, EndlessLoop };

struct Run {
	Script script = Script::RecursiveFibonacci;
	uint32_t argument = 12;
};

struct Ran {
	VmStatus status{};
	int64_t result = 0;
	uint64_t gasUsed = 0, gasRemaining = 0, instructionsExecuted = 0;
	uint32_t finalPc = 0;
	uint64_t programInstructions = 0, wireBytes = 0;
};

[[nodiscard]] VmProgram programOf( Script script ) {
	BytecodeBuilder b;
	switch ( script ) {
		case Script::RecursiveFibonacci: {
			const auto fib = b.createLabel(), recurse = b.createLabel();
			b.emitLoadImmI64( 1u, 1 );
			b.emitLoadImmI64( 2u, 2 );
			b.emitCall( fib );
			b.emitHalt();

			b.bindLabel( fib );
			b.emitAlu( VmOpcode::CmpLtI64, 3u, 0u, 2u );
			b.emitJumpIfZero( 3u, recurse );
			b.emitRet();

			b.bindLabel( recurse );
			b.emitPush( 0u );
			b.emitAlu( VmOpcode::SubI64, 0u, 0u, 1u );
			b.emitCall( fib );
			b.emitPop( 3u );
			b.emitPush( 0u );
			b.emitAlu( VmOpcode::SubI64, 0u, 3u, 2u );
			b.emitCall( fib );
			b.emitPop( 3u );
			b.emitAlu( VmOpcode::AddI64, 0u, 0u, 3u );
			b.emitRet();
			break;
		}
		case Script::IterativeFibonacci: {
			const auto loop = b.createLabel(), done = b.createLabel();
			b.emitLoadImmI64( 1u, 0 );
			b.emitLoadImmI64( 2u, 1 );
			b.emitLoadImmI64( 3u, 0 );
			b.emitLoadImmI64( 4u, 1 );
			b.bindLabel( loop );
			b.emitAlu( VmOpcode::CmpLtI64, 5u, 3u, 0u );
			b.emitJumpIfZero( 5u, done );
			b.emitAlu( VmOpcode::AddI64, 6u, 1u, 2u );
			b.emitMov( 1u, 2u );
			b.emitMov( 2u, 6u );
			b.emitAlu( VmOpcode::AddI64, 3u, 3u, 4u );
			b.emitJump( loop );
			b.bindLabel( done );
			b.emitMov( 0u, 1u );
			b.emitHalt();
			break;
		}
		case Script::EndlessLoop: {
			const auto loop = b.createLabel();
			b.bindLabel( loop );
			b.emitAlu( VmOpcode::AddI64, 0u, 0u, 1u );
			b.emitJump( loop );
			break;
		}
	}
	std::optional<VmProgram> program = b.finish();
	if ( !program )
		throw std::runtime_error( "The program jumps to a label that was never bound" );
	return std::move( *program );
}

// --- Plurals -----------------------------------------------------------------------------------------------

// The engine test's forty-two items in Egyptian Arabic, which has a form for each of the six categories. A
// locale is chosen and not typed, since the layer describes an array of characters as one of numbers; the last
// is one the engine refuses.
enum class Locale { en_US, fr_FR, ru_RU, pl_PL, ar_EG, ja_JP, sr_RS, cs_CZ, zh_hant_tw, malformed };
constexpr std::string_view localeTags[] = {
	"en-US", "fr-FR", "ru-RU", "pl-PL", "ar-EG", "ja-JP", "sr-RS", "cs-CZ", "zh_hant_tw", "en--US",
};

struct Counted {
	Locale locale = Locale::ar_EG;
	int64_t count = 42;
};

struct Localised {
	PluralCategory category{};
	PluralRuleSet rules{};
	bool found = false;
	std::string canonicalLocale, resolvedLocale, text, integer;
	std::vector<std::string> fallbackChain;
};

// --- Patches -----------------------------------------------------------------------------------------------

// A file of noise, of which so many bytes are turned over in place and before which so many are put in.
struct Edit {
	uint32_t fileBytes = 16384, editBytes = 128, editOffset = 4096, insertedBytes = 0;
	uint32_t contentSeed = 1;
};

struct Patched {
	uint64_t patchBytes = 0, literalBytes = 0, copiedBytes = 0, literalOpCount = 0, copyOpCount = 0;
	uint32_t opCount = 0, windowBytes = 0;
	uint64_t payloadBytes = 0, restoredBytes = 0;
};

const orra::bench::Bound bound{ []( orra::bench::Bindings& bind ) {
	bind.at( header, "Gas-metered sandboxed bytecode execution", "Script VM" )
		.config<Config>()
		.input<Run>()
		.limit( "argument", 0, 90 )
		.answer( []( const Run& in, const Config& config ) {
			const VmProgram program = programOf( in.script );
			SandboxedScriptVm vm( config.effectiveScriptingVmConfig() );
			const std::array<std::pair<uint8_t, uint64_t>, 2> registers{ { { uint8_t( 0 ), in.argument }, { uint8_t( 1 ), 1ull } } };
			const VmExecutionResult ran = vm.execute( program, std::nullopt, registers );
			return Ran{ ran.status,	  ran.regI64( 0u ),		ran.gasUsed,							ran.gasRemaining,
						ran.instructionsExecuted, ran.finalPc, program.code.size(), serializeVmProgram( program ).size() };
		} )
		.sweep( "argument", 0, 24 );

	bind.at( header, "Plural category and localised text of a count", "Plurals" )
		.config<Config>()
		.input<Counted>()
		.limit( "count", -1000, 2000000 )
		.answer( []( const Counted& in, const Config& config ) -> I18nResult<Localised> {
			using Answer = I18nResult<Localised>;
			const std::string_view locale = localeTags[size_t( in.locale ) % std::size( localeTags )];
			const auto parsed = LocaleTag::parse( locale );
			if ( !parsed )
				return Answer::failure( parsed.error() );
			// A form for every category under the language itself, as the engine's test gives Arabic.
			LocalizationEngine l10n( config.effectiveI18nConfig() );
			PluralForms forms;
			forms.zero = "zero:{count}";
			forms.one = "one:{count}";
			forms.two = "two:{count}";
			forms.few = "few:{count}";
			forms.many = "many:{count}";
			forms.other = "other:{count}";
			if ( const auto added = l10n.addPluralTranslation( parsed.value().language, "items", std::move( forms ) ); !added )
				return Answer::failure( added.error() );
			const LocalizationEngine::LookupMatch match = l10n.translatePlural( locale, "items", in.count );
			return Answer::success( Localised{ selectPluralCategory( locale, in.count ),
											   pluralRuleSetForLanguage( parsed.value().language ), match.found,
											   parsed.value().canonical(), match.resolvedLocale, match.text,
											   l10n.formatInteger( locale, in.count ),
											   buildBcp47FallbackChain( locale, l10n.config() ) } );
		} )
		.sweep( "count", 0, 120 );

	bind.at( header, "Delta patch size against the bytes edited", "Patch" )
		.config<Config>()
		.input<Edit>()
		.limit( "fileBytes", 0, 262144 )
		.limit( "editBytes", 0, 262144 )
		.limit( "editOffset", 0, 262144 )
		.limit( "insertedBytes", 0, 4096 )
		.answer( []( const Edit& in, const Config& config ) -> PatchResult<Patched> {
			using Answer = PatchResult<Patched>;
			std::vector<uint8_t> base( in.fileBytes );
			std::mt19937 noise( in.contentSeed );
			for ( uint8_t& byte : base )
				byte = uint8_t( noise() );
			std::vector<uint8_t> target = base;
			for ( uint32_t i = 0; i < in.editBytes && size_t( in.editOffset ) + i < target.size(); ++i )
				target[in.editOffset + i] ^= uint8_t( 0xA5u ^ uint8_t( i ) );
			target.insert( target.begin() + std::min<size_t>( in.editOffset, target.size() ), in.insertedBytes, uint8_t( 0x5A ) );

			const OrraPatchEngine engine( config.effectivePatcherConfig() );
			const auto made = engine.generatePatch( base, target );
			if ( !made )
				return Answer::failure( made.error() );
			const PatchGenerationSummary& summary = made.value();
			const auto restored = engine.applyPatch( base, summary.patchBytes );
			if ( !restored )
				return Answer::failure( restored.error() );
			return Answer::success( Patched{ summary.patchBytes.size(), summary.literalBytes, summary.copiedBytes,
											 summary.literalOpCount, summary.copyOpCount, summary.header.opCount,
											 summary.header.windowBytes, summary.header.payloadBytes, restored.value().size() } );
		} )
		.sweep( "editBytes", 0, 4096 );
} };

} // namespace
