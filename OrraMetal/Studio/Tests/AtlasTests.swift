import Foundation
import Testing

@testable import OrraKit

/// Small engines held in strings. The path of each text says what the file is, as it does on disk.
private enum Sample {
    static let engine = "OrraMetal/Engine/"

    /// An index that lists subsystems by id, with the hooks and tests some of them have.
    /// Each has the config file its id mirrors, as the index generator gives it.
    static func index(_ ids: [String], hooks: [String: [String]] = [:], tests: [String: [String]] = [:]) -> String {
        let entries = ids.map { id -> JSON in
            JSON(pairs: [
                "id": JSON(id), "domain": JSON(String(id.prefix { $0 != "/" })), "hpp": JSON(engine + id + ".hpp"), "h": JSON(engine + id + ".h"),
                "hooks": JSON(hooks[id] ?? []), "tests": JSON(tests[id] ?? []),
                "config": JSON(engine + "Config/" + (id as NSString).deletingLastPathComponent + "/" + SystemsCatalog.snake((id as NSString).lastPathComponent) + "_config.json"),
            ])
        }
        return JSON(pairs: ["subsystems": .array(entries)]).serialized()
    }

    static func atlas(_ ids: [String], hooks: [String: [String]] = [:], tests: [String: [String]] = [:], _ files: [String: String]) -> Atlas {
        var all = files
        all[engine + "engine_index.json"] = index(ids, hooks: hooks, tests: tests)
        return AtlasScan.build(AtlasSources(files: all))
    }

    /// The part of the engine's unit header the units are learnt from.
    static let units = """
        namespace engine::units {
        inline constexpr double kMsPerSec = 1000.0;
        class Centimeters final : public QuantityBase<Centimeters, float> {};
        namespace literals {
        [[nodiscard]] constexpr Centimeters operator""_cm( long double v ) noexcept { return Centimeters( float( v ) ); }
        [[nodiscard]] constexpr Kilograms operator""_kg( long double v ) noexcept { return Kilograms( float( v ) ); }
        [[nodiscard]] constexpr Meters operator""_m( long double v ) noexcept { return Meters( float( v ) ); }
        }
        }
        """

    static let hearingConfig = """
        #pragma once
        // Ears for characters.
        #include "Engine/Core/Config.hpp"
        namespace engine::ai {
        // Strict mirrored schema for Engine/Config/AI/hearing_config.json. Second sentence.
        struct HearingConfig {
        \tuint32_t maxListeners = 512u; // how many at once
        \tstd::array<float, 3> bandNoiseDb{ 30.0f, 42.0f, 50.0f };
        \tfloat earHeightCm = 160.0f, gain = 1.0f;
        \tfloat densityKgM3 = 1000.f;
        \t[[nodiscard]] static ConfigResult<HearingConfig> fromConfig( const ConfigObject& obj, std::string_view path ) {
        \t\tConfigReader r( obj, path );
        \t\tHearingConfig cfg{};
        \t\tcfg.maxListeners = r.requireUint( "max_listeners", 1u, 4096u );
        \t\tr.requireFloatArray( "band_noise_db", cfg.bandNoiseDb, 0.0f, 100.0f );
        \t\treturn cfg;
        \t}
        \t[[nodiscard]] static ConfigResult<const HearingConfig*> loadDefaultConfig( ConfigRegistry& registry ) {
        \t\treturn registry.loadEngine<HearingConfig>( "AI/Hearing" );
        \t}
        };
        }
        """
}

// MARK: Reading declarations

@Test func aConfigStructKeepsItsFieldsWithUnitsKeysAndBounds() throws {
    let atlas = Sample.atlas(["AI/Hearing", "Core/Units"], [
        "OrraMetal/Engine/AI/Hearing.hpp": Sample.hearingConfig,
        "OrraMetal/Engine/Core/Units.hpp": Sample.units,
        "OrraMetal/Engine/Config/AI/hearing_config.json": "{\n  \"max_listeners\": 512,\n  \"bands\": { \"low\": 1.5 }\n}",
    ])
    let config = try #require(atlas.node("config:engine::ai::HearingConfig"))
    #expect(config.summary == "Strict mirrored schema for Engine/Config/AI/hearing_config.json.")
    #expect(config.place == AtlasPlace(path: "OrraMetal/Engine/AI/Hearing.hpp", line: 6))
    #expect(config.members.map(\.name) == ["maxListeners", "bandNoiseDb", "earHeightCm", "gain", "densityKgM3"])
    let listeners = config.members[0]
    #expect(listeners.type == "uint32_t" && listeners.defaultValue == "512u" && listeners.comment == "how many at once")
    #expect(listeners.key == "max_listeners" && listeners.range == "1u, 4096u")
    #expect(config.members[1].type == "std::array<float, 3>" && config.members[1].key == "band_noise_db" && config.members[1].range == "0.0f, 100.0f")
    #expect(config.members[2].unit == "Cm" && config.members[3].unit == "" && config.members[4].unit == "KgM3")
    let mirror = try #require(atlas.edges(from: config.id, .mirrors).first)
    let file = try #require(atlas.node(mirror.to))
    #expect(file.kind == .configFile && mirror.evidence.line == 19)
    #expect(file.members.map(\.name) == ["max_listeners", "bands.low"] && file.members[1].line == 3)
}

@Test func aConfigListsTheFieldsOfTheStructsItHolds() throws {
    let atlas = Sample.atlas(["AI/Squad", "Core/Boot"], [
        "OrraMetal/Engine/AI/Squad.hpp": """
            namespace engine::ai {
            // How a squad spreads out.
            struct SpreadConfig {
                // Furthest apart two may stand.
                float maxGapCm = 80.f;
            };
            struct SquadConfig {
                SpreadConfig spread{};
                static ConfigResult<SquadConfig> fromConfig( const ConfigObject& obj, std::string_view path ) {
                    ConfigReader r( obj, path );
                    SquadConfig cfg{};
                    r.requireObject( "spread", [&]( ConfigReader& s ) { cfg.spread.maxGapCm = s.requireFloat( "max_gap_cm", 1.f, 500.f ); } );
                    const std::string mode = r.requireString( "mode" );
                    return cfg;
                }
            };
            }
            """,
        "OrraMetal/Engine/Core/Boot.hpp": "namespace engine::core {\nORRA_REGISTER_CONFIG_SCHEMA_TRAITS( ::engine::ai::SquadConfig,\n\t\"AI/Squad\" )\n}\n",
        "OrraMetal/Engine/Core/Units.hpp": Sample.units,
        "OrraMetal/Engine/Config/AI/squad_config.json": "{}",
    ])
    let config = try #require(atlas.node("config:engine::ai::SquadConfig"))
    let held = try #require(config.members.first { $0.name == "spread.maxGapCm" })
    #expect(held.type == "float" && held.defaultValue == "80.f" && held.unit == "Cm" && held.comment == "Furthest apart two may stand.")
    #expect(held.key == "max_gap_cm" && held.range == "1.f, 500.f")
    #expect(config.members.contains { $0.name == "mode" && $0.key == "mode" && $0.type.isEmpty })
    // Nothing in the struct loads its file; the engine's table of schemas says which it is.
    let mirror = try #require(atlas.edges(from: config.id, .mirrors).first)
    #expect(mirror.evidence == AtlasPlace(path: "OrraMetal/Engine/Core/Boot.hpp", line: 2) && mirror.detail == "registered as \"AI/Squad\"")
}

@Test func aUnitIsTakenFromTheNameOrTheCommentAndNotGuessed() throws {
    let atlas = Sample.atlas(["Core/Units"], [
        "OrraMetal/Engine/Core/Units.hpp": Sample.units,
        "OrraMetal/Game/Kit.hpp": """
            struct ReachDesc {
                float rangeCm = 0.f;
                float rangeM = 0.f;
                float conicM = 0.f;
                float waitMs = 0.f;
                float ventLevel = 0.f; // how far it opens (cm)
                float4 sphere; // xyz = centre (cm), w = weight (kg)
                float count = 0.f;
                float loudAt1mMs = 0.f;
                float densityKgCm3 = 0.f;
                float weight2Kg = 0.f;
            };
            """,
    ])
    let members = try #require(atlas.node("description:ReachDesc")).members
    // "rangeM" is believed because "range" also stands before "Cm"; "conicM" has nothing to vouch for it.
    #expect(members.map(\.unit) == ["Cm", "M", "", "Ms", "cm", "", "", "Ms", "KgCm3", "Kg"])
}

@Test func aFilesSummaryIsItsOwnAndNotItsConfigs() {
    let facts = AtlasReader.read(Array("""
        #pragma once
        // Strict mirrored configuration schema.

        struct WindConfig { int a = 0; };

        // ====================================
        // How wind moves through the town.
        // ====================================

        inline constexpr int kSides = 4;
        """.utf8))
    #expect(facts.summary == "How wind moves through the town.")
}

@Test func typesThatShareANameAreShownApart() {
    let atlas = Sample.atlas(["Core/Base"], [
        "OrraMetal/Engine/Core/Base.hpp": "",
        "OrraMetal/Resources/Generated/Bird.hpp": "namespace orra::resources::Bird { struct Data { int a; }; inline constexpr std::array<Resource<Data>, 1> all{}; }",
        "OrraMetal/Resources/Generated/Rat.hpp": "namespace orra::resources::Rat { struct Data { int a; }; inline constexpr std::array<Resource<Data>, 1> all{}; }",
    ])
    #expect(atlas.nodes(.description).map(\.name) == ["Bird::Data", "Rat::Data"])
    #expect(atlas.nodes(.description).map(\.id) == ["description:orra::resources::Bird::Data", "description:orra::resources::Rat::Data"])
}

@Test func commentsAndLiteralsDoNotMoveTheBraces() {
    let facts = AtlasReader.read(Array(#"""
        namespace engine {
        /* a { in a comment */
        struct First { // and } here
            char open = '{';
            const char* text = "}\"}";
            const char* raw = R"x( }; )" } )x";
            int many = 1'000'000;
            char32_t wide = U'}';
        };
        struct Second final : First { int after = 2; };
        }
        """#.utf8))
    #expect(facts.declarations.map(\.name) == ["First", "Second"])
    #expect(facts.declarations[0].members.map(\.name) == ["open", "text", "raw", "many", "wide"])
    #expect(facts.declarations[0].members[3].value == "1'000'000")
    #expect(facts.unread.isEmpty)
}

@Test func theShadersSideOfASharedHeaderIsNotRead() {
    let facts = AtlasReader.read(Array("""
        #ifdef __METAL_VERSION__
        namespace field {
        #else
        namespace engine::field {
        #endif
        #ifndef __METAL_VERSION__
        struct Host { int a = 0; };
        #else
        struct Shader { int a; };
        #endif
        #if defined( __ARM_NEON )
        struct Wide { int a; };
        #else
        struct Narrow { int a; };
        #endif
        }
        """.utf8))
    #expect(facts.declarations.map(\.name) == ["Host", "Wide", "Narrow"])
    #expect(facts.declarations.allSatisfy { $0.namespace == "engine::field" } && facts.unread.isEmpty)
}

@Test func nestedTypesAttributesAndEnumsAreRead() {
    let facts = AtlasReader.read(Array("""
        namespace engine {
        // What a body is made of.
        enum class Matter : uint8_t {
            None = 0u, // nothing
            Iron = 1u,
        };
        class Solver {
            int hidden = 0;
        public:
            struct alignas( 16 ) Row { float v[3]{}; uint32_t bits : 4 = 0u; };
            int shown = 0;
            enum Limit { Free, Held } limit = Limit::Free;
            void step( float dt ) { struct Local { int x; }; }
        };
        template <> struct Solver<int> { int other = 0; };
        }
        """.utf8))
    #expect(facts.declarations.map(\.name) == ["Matter", "Solver", "Row", "Limit"])
    #expect(facts.declarations[0].comment == "What a body is made of.")
    #expect(facts.declarations[0].members.map(\.value) == ["0u", "1u"] && facts.declarations[0].members[0].comment == "nothing")
    #expect(facts.declarations[1].members.map(\.name) == ["shown", "limit"] && facts.declarations[1].members[1].type == "Limit")
    #expect(facts.declarations[2].outer == "Solver" && facts.declarations[2].members.map(\.type) == ["float[3]", "uint32_t : 4"])
    #expect(facts.read == 5)
}

@Test func whatCannotBeReadIsSaidToBeUnread() throws {
    let atlas = Sample.atlas(["Core/Odd"], [
        "OrraMetal/Engine/Core/Odd.hpp": """
            namespace engine {
            struct OddDesc {
                int known = 1;
                void ( *callback )( void* ) = nullptr;
                struct { int a; } inner;
            };
            }
            """
    ])
    let odd = try #require(atlas.node("description:engine::OddDesc"))
    // The unnamed struct is one field; what is inside it is what was not read.
    #expect(odd.members.map(\.name) == ["known", "inner"])
    #expect(atlas.unread.map(\.line) == [4, 5] && atlas.unread.allSatisfy { $0.what == "member" && $0.path == "OrraMetal/Engine/Core/Odd.hpp" })
    let report = try #require(atlas.files.first { $0.path == "OrraMetal/Engine/Core/Odd.hpp" })
    #expect(report.unread == 2 && report.declarations == 1 && atlas.unreadCount == 2)
}

@Test func bracesThatDoNotCloseAreSaidToBeUnread() {
    let facts = AtlasReader.read(Array("namespace engine {\nstruct Open { int a = 0;\n".utf8))
    #expect(facts.unread.contains { $0.what == "file" })
    #expect(AtlasReader.read([]).declarations.isEmpty)
}

// MARK: Events, messages and components

private let bang = """
    namespace engine::events {
    struct BangEvent { static constexpr size_t kRingCapacity = 64u; float loudDb = 0.f; };
    struct QuietEvent { int why = 0; };
    }
    """

@Test func anEventKnowsWhoMakesItAndWhoHearsIt() throws {
    let atlas = Sample.atlas(["Core/Bus", "AI/Ears", "Audio/Guns"], [
        "OrraMetal/Engine/Core/Bus.hpp": bang,
        "OrraMetal/Engine/Audio/Guns.hpp": """
            namespace engine::audio {
            inline void fire( events::EventBus& bus ) { (void)bus.tryPublish<events::BangEvent>( 0u, 0u, {} ); }
            [[nodiscard]] inline events::QuietEvent lastQuiet() { return {}; }
            }
            """,
        "OrraMetal/Engine/AI/Ears.hpp": """
            namespace engine::ai {
            class Ears {
                events::EventCursor<engine::events::BangEvent> cursor_{};
            public:
                bool hear( const events::QuietEvent& quiet );
            };
            }
            """,
        "OrraMetal/Game/Yard.hpp": """
            namespace game {
            void shout( engine::events::EventRuntime& rt ) { engine::events::BangEvent ev{}; auto e = events::emit( std::move( ev ) ).run( rt ); }
            }
            """,
    ])
    let event = try #require(atlas.node("event:engine::events::BangEvent"))
    #expect(event.attributes[Atlas.Attribute.ring] == "64u" && event.fields.map(\.name) == ["loudDb"])
    #expect(Set(atlas.producers(of: event.id).map(\.node.id)) == ["subsystem:Audio/Guns", "gameFile:OrraMetal/Game/Yard.hpp"])
    #expect(atlas.producers(of: event.id).first { $0.node.kind == .subsystem }?.edge.detail == "tryPublish<T>")
    #expect(atlas.producers(of: event.id).first { $0.node.kind == .gameFile }?.edge.detail == "emit()")
    #expect(atlas.consumers(of: event.id).map(\.node.id) == ["subsystem:AI/Ears"])
    let quiet = "event:engine::events::QuietEvent"
    #expect(atlas.producers(of: quiet).map(\.edge.detail) == ["returns"] && atlas.consumers(of: quiet).map(\.edge.detail) == ["takes"])
}

@Test func aClosedMessageIsAnsweredByItsReceivers() throws {
    let atlas = Sample.atlas(["Core/Entity"], [
        "OrraMetal/Engine/Core/Entity.hpp": "namespace engine::ecs { struct Entity { int index = 0; }; }",
        "OrraMetal/Game/Push.hpp": """
            namespace game {
            struct Body;
            struct Grant { bool allowed = false; };
            struct Push {
                using Receivers = Components<Body>;
                using Reply = Grant;
                using Error = Fault;
                using Services = Space;
                float impulseNs = 0.f;
            };
            struct Body {
                int id = 0;
                auto receive( const Push& request, const Grant& prior ) const { return prior; }
            };
            inline void shove( Entity target ) { auto r = target.send( Push{ 1.f } ); }
            }
            """,
    ])
    let push = try #require(atlas.node("message:game::Push"))
    #expect(push.attributes[Atlas.Attribute.closed] == "true" && push.attributes[Atlas.Attribute.reply] == "Grant")
    #expect(atlas.node("component:game::Body") != nil)
    #expect(Set(atlas.consumers(of: push.id).map(\.edge.detail)) == ["Receivers", "receive"])
    #expect(atlas.consumers(of: push.id).allSatisfy { $0.node.id == "component:game::Body" })
    #expect(atlas.producers(of: push.id).map(\.node.id) == ["gameFile:OrraMetal/Game/Push.hpp"])
    #expect(atlas.edges(from: push.id, .holds).map(\.to) == ["structure:game::Grant"])
}

@Test func aComponentIsTiedToItsTraitsMessagesAndResource() throws {
    let atlas = Sample.atlas(["AI/Nose"], [
        "OrraMetal/Engine/AI/Nose.hpp": """
            namespace engine::ai {
            struct SmellTrait {};
            struct SniffMsg { using Reply = int; using Error = Never; using Services = None; };
            struct Scent { float strength = 1.f; };
            using Smell = engine::core::Instance<Scent, int>;
            struct Nose {
                using Traits = engine::ecs::TraitsList<SmellTrait>;
                using Handles = engine::ecs::Messages<SniffMsg>;
                Smell smell;
            };
            }
            """
    ])
    let nose = "component:engine::ai::Nose"
    #expect(atlas.edges(from: nose, .hasTrait).map(\.to) == ["trait:engine::ai::SmellTrait"])
    #expect(atlas.edges(from: nose, .answers).map(\.to) == ["message:engine::ai::SniffMsg"])
    #expect(atlas.edges(from: nose, .builtOn).map(\.to) == ["description:engine::ai::Scent"])
    #expect(try #require(atlas.node("message:engine::ai::SniffMsg")).attributes[Atlas.Attribute.closed] == nil)
    #expect(atlas.declared(by: "subsystem:AI/Nose").map(\.kind) == [.description, .component, .trait, .message])
}

@Test func aCursorIsDrainedEvenWhenItIsHandedOverToBeMoved() {
    let atlas = Sample.atlas(["Core/Bus", "AI/Ears"], [
        "OrraMetal/Engine/Core/Bus.hpp": bang,
        "OrraMetal/Engine/AI/Ears.hpp": """
            namespace engine::ai {
            inline int drainAll( events::EventBus& bus, events::EventCursor<events::BangEvent>& cursor ) { return 0; }
            inline bool poll( events::QuietEvent& out ) { return false; }
            }
            """,
    ])
    #expect(atlas.producers(of: "event:engine::events::BangEvent").isEmpty)
    #expect(atlas.consumers(of: "event:engine::events::BangEvent").map(\.edge.detail) == ["EventCursor<T>"])
    #expect(atlas.producers(of: "event:engine::events::QuietEvent").map(\.edge.detail) == ["fills"])
}

@Test func anEventHeldByAResultIsFollowedAndOneThatIsNotShownIsUnread() {
    let atlas = Sample.atlas(["Core/Bus", "World/Walls"], [
        "OrraMetal/Engine/Core/Bus.hpp": bang,
        "OrraMetal/Engine/World/Walls.hpp": """
            namespace engine::world {
            struct FallResult { events::BangEvent loud{}; std::array<events::QuietEvent, 4> soft{}; };
            inline void settle( events::EventRuntime& rt, const FallResult& res ) {
                events::emit( res.loud ).run( rt );
                events::emit( res.soft[0] ).run( rt );
                events::emit( pick( res ) ).run( rt );
                publish( res, 3 );
            }
            }
            """,
    ])
    #expect(atlas.producers(of: "event:engine::events::BangEvent").map(\.node.id) == ["subsystem:World/Walls"])
    #expect(atlas.producers(of: "event:engine::events::QuietEvent").map(\.edge.evidence.line) == [5])
    #expect(atlas.unread.map(\.line) == [6] && atlas.unread.first?.what == "event")
}

@Test func aTemplatesParameterIsNotTheTypeThatSharesItsName() {
    let atlas = Sample.atlas(["Core/Bus"], [
        "OrraMetal/Engine/Core/Bus.hpp": """
            namespace engine::events {
            template <class Payload, size_t Capacity = 4> class Channel { EventCursor<Payload> cursor{}; };
            template <class Payload> void send( const Payload& value ) {}
            struct MadeEvent {
                int a = 0;
                static MadeEvent make( int a ) { return {}; }
            };
            }
            """,
        "OrraMetal/Game/Pack.hpp": "struct Payload { int size = 0; };",
    ])
    #expect(atlas.nodes(.event).map(\.name) == ["MadeEvent"])
    // A type's own maker says nothing about who emits it.
    #expect(atlas.edges.allSatisfy { $0.relation != .emits && $0.relation != .drains })
}

@Test func aMessageMayDefineItsReplyErrorAndServicesInside() throws {
    let atlas = Sample.atlas(["Core/Entity"], [
        "OrraMetal/Engine/Core/Entity.hpp": "",
        "OrraMetal/Game/Comb.hpp": """
            namespace game {
            struct Comb;
            struct Gather {
                using Receivers = Components<Comb>;
                struct Reply { float depthCm = 0.f; };
                enum class Error { NoHand };
                struct Services { int hands = 2; };
            };
            struct Comb { int id = 0; };
            }
            """,
    ])
    let gather = try #require(atlas.node("message:game::Gather"))
    #expect(gather.attributes[Atlas.Attribute.reply] == "Reply" && gather.attributes[Atlas.Attribute.closed] == "true")
    #expect(Set(atlas.edges(from: gather.id, .holds).map(\.to)) == ["structure:game::Gather::Reply", "enumeration:game::Gather::Error", "structure:game::Gather::Services"])
    #expect(atlas.consumers(of: gather.id).map(\.node.id) == ["component:game::Comb"])
}

// MARK: Ties between subsystems

@Test func anIncludeIsAUseSeenFromBothEnds() {
    let atlas = Sample.atlas(["Core/Base", "AI/Mind"], [
        "OrraMetal/Engine/Core/Base.hpp": "#pragma once\n",
        "OrraMetal/Engine/AI/Mind.hpp": "#pragma once\n#include \"Engine/Core/Base.hpp\"\n#include <vector>\n",
        "OrraMetal/Game/Yard.hpp": "#include \"Engine/AI/Mind.hpp\"\n",
        "OrraMetal/Studio/Stage/People.hpp": "#include \"Engine/AI/Mind.hpp\"\n",
        "OrraMetal/Studio/Bench/Minds.hpp": "#include \"Engine/AI/Mind.hpp\"\nclass MindsLab final : public Lab {};\n",
    ])
    #expect(atlas.edges(from: "subsystem:AI/Mind", .uses).map(\.evidence) == [AtlasPlace(path: "OrraMetal/Engine/AI/Mind.hpp", line: 2)])
    #expect(atlas.edges(to: "subsystem:Core/Base", .uses).map(\.from) == ["subsystem:AI/Mind"])
    #expect(atlas.edges(to: "subsystem:AI/Mind", .uses).map(\.from) == ["gameFile:OrraMetal/Game/Yard.hpp"])
    #expect(atlas.edges(to: "subsystem:AI/Mind", .binds).count == 2)
    let around = atlas.neighbours(of: "subsystem:AI/Mind")
    #expect(around.contains { $0.relation == .uses && $0.outgoing } && around.contains { $0.relation == .uses && !$0.outgoing })
}

@Test func whoeverIncludesATablesHeaderUsesTheTable() {
    let atlas = Sample.atlas(["Physics/Light"], [
        "OrraMetal/Resources/Generated/Afterglow.hpp": "#include \"Engine/Core/Resource.hpp\"\nnamespace orra::resources::Afterglow { struct Data { float split; }; }\n",
        "OrraMetal/Engine/Physics/Light.hpp": "#pragma once\n#include \"Resources/Generated/Afterglow.hpp\"\n",
        "OrraMetal/Game/Physics/Glow.hpp": "#include \"Resources/Generated/Afterglow.hpp\"\n#include \"Resources/Generated/Missing.hpp\"\n",
        "OrraMetal/Game/Physics/Other.hpp": "#include \"Game/Physics/Glow.hpp\"\n",
    ])
    let table = "resourceTable:OrraMetal/Resources/Generated/Afterglow.hpp"
    let uses = atlas.edges(to: table, .uses)
    #expect(uses.map(\.from) == ["subsystem:Physics/Light", "gameFile:OrraMetal/Game/Physics/Glow.hpp"])
    #expect(uses.first?.evidence == AtlasPlace(path: "OrraMetal/Engine/Physics/Light.hpp", line: 2) && uses.first?.detail == "Resources/Generated/Afterglow.hpp")
    // Including a plain game file is not a use of anything the atlas names.
    #expect(atlas.edges(from: "gameFile:OrraMetal/Game/Physics/Other.hpp", .uses).isEmpty)
    #expect(atlas.coverage(of: "subsystem:Physics/Light")?.usedByGame == false)
}

@Test func aFrontierHeaderBuildsOnTheDefaultItIncludes() {
    let atlas = Sample.atlas(["AI/Crowd", "AI/Frontier/BigCrowd", "AI/Frontier/Alone", "Core/Base"], [
        "OrraMetal/Engine/AI/Crowd.hpp": "",
        "OrraMetal/Engine/Core/Base.hpp": "",
        "OrraMetal/Engine/AI/Frontier/BigCrowd.hpp": "#include \"Engine/AI/Crowd.hpp\"\n#include \"Engine/Core/Base.hpp\"\n",
        "OrraMetal/Engine/AI/Frontier/Alone.hpp": "#include \"Engine/Core/Base.hpp\"\n",
    ])
    #expect(atlas.edges.filter { $0.relation == .buildsOn }.map { [$0.from, $0.to] } == [["subsystem:AI/Frontier/BigCrowd", "subsystem:AI/Crowd"]])
    #expect(atlas.node("subsystem:AI/Frontier/Alone")?.attributes[Atlas.Attribute.variant] == "Frontier")
}

@Test func aHookedSystemsPortsAreReachedThroughItsAccessors() {
    let atlas = Sample.atlas(["Core/FieldBus", "Physics/Wind"], hooks: ["Core/FieldBus": ["FieldBus"], "Physics/Wind": ["FieldBus"]], [
        "OrraMetal/Engine/Core/FieldBus.hpp": """
            namespace engine::fields {
            // Port 1: velocity.
            class VelocityPort {};
            class FieldBus {
            public:
                VelocityPort& velocity() noexcept { return velocity_; }
                const VelocityPort& velocity() const noexcept { return velocity_; }
            };
            }
            """,
        "OrraMetal/Engine/Physics/Wind.hpp": """
            namespace engine::physics {
            inline void join( fields::FieldBus& bus ) { bus.velocity().registerProducer( nullptr, nullptr ); }
            }
            """,
    ])
    let port = "fieldPort:engine::fields::VelocityPort"
    #expect(atlas.node(port)?.summary == "Port 1: velocity.")
    #expect(atlas.edges(to: port, .reaches).map(\.from) == ["subsystem:Physics/Wind"])
    #expect(atlas.edges(to: port, .reaches).map(\.detail) == ["registerProducer"])
    #expect(atlas.edges(from: "subsystem:Physics/Wind", .hooks).map(\.evidence.line) == [2])
}

@Test func aHookThatIsOnlyNamedSaysSo() {
    let atlas = Sample.atlas(["Core/FieldBus", "World/Trees"], hooks: ["World/Trees": ["FieldBus"]], [
        "OrraMetal/Engine/Core/FieldBus.hpp": "class FieldBus {};",
        "OrraMetal/Engine/World/Trees.hpp": "#pragma once\n\n// Leaves that could one day join the FieldBus.\nclass Trees {};\n",
    ])
    let hook = atlas.edges(from: "subsystem:World/Trees", .hooks)
    #expect(hook.map(\.evidence.line) == [3] && hook.first?.detail == "FieldBus, named only in a comment, an include or a string")
}

@Test func presetsTargetTheConfigFilesTheyOverride() throws {
    let config = "OrraMetal/Engine/Config/AI/hearing_config.json"
    let atlas = Sample.atlas(["AI/Hearing"], [
        "OrraMetal/Engine/AI/Hearing.hpp": Sample.hearingConfig,
        config: "{\"max_listeners\": 1}",
        "OrraMetal/Engine/Presets/Catalogs/Ears.preset_catalog.json": """
            {"catalog_id": "Ears", "presets": [
              {"id": "Ears/Keen", "title": "Keen", "overrides": {"AI/hearing_config.json": {"max_listeners": 2}}},
              {"id": "Ears/Dull", "overrides": {"Engine/Config/AI/hearing_config.json": {"max_listeners": 3}}}]}
            """,
        "OrraMetal/Engine/Presets/Genre/Stealth/preset_manifest.json": "{\"id\": \"Genre/Stealth\", \"title\": \"Stealth\"}",
        "OrraMetal/Engine/Presets/Genre/Stealth/AI/hearing_config.json": "{\"max_listeners\": 4}",
    ])
    let catalog = try #require(atlas.node("presets:OrraMetal/Engine/Presets/Catalogs/Ears.preset_catalog.json"))
    #expect(catalog.members.map(\.name) == ["Ears/Keen", "Ears/Dull"] && catalog.attributes[Atlas.Attribute.presets] == "2")
    let targets = atlas.edges(to: "configFile:" + config, .targets)
    #expect(Set(targets.map(\.detail)) == ["2 presets", "1 presets"])
    #expect(targets.contains { $0.from == "presets:OrraMetal/Engine/Presets/Genre" })
}

// MARK: Guides, coverage, search

private let whole = Sample.atlas(
    ["AI/Hearing", "AI/Sight", "Core/Base"], tests: ["AI/Hearing": ["HearingTest.cpp"]],
    [
        "OrraMetal/Engine/AI/Hearing.hpp": Sample.hearingConfig + "\nnamespace engine::ai { struct HearEvent { int a = 0; }; struct EarComponent { int b = 0; }; }",
        "OrraMetal/Engine/AI/Sight.hpp": "// Eyes.\nnamespace engine::ai { class SightSystem {}; struct HearingAidDesc { int maxListeners = 0; }; }",
        "OrraMetal/Engine/Core/Base.hpp": "",
        "OrraMetal/Engine/Config/AI/hearing_config.json": "{\"max_listeners\": 1}",
        "OrraMetal/Engine/Docs/AI/Senses.md": """
            # Senses
            Opening.
            ## Seeing (`SightSystem`)
            Text.
            ```cpp
            #include "Engine/AI/Hearing.hpp"
            ```
            ## Hearing
            Read `Hearing.hpp`, which `HearingConfig` tunes.
            """,
        "OrraMetal/tests/HearingTest.cpp": "// Checks the ears.\n#include \"Engine/AI/Hearing.hpp\"\n",
        "OrraMetal/Game/Yard.hpp": "#include \"Engine/AI/Hearing.hpp\"\n",
        "OrraMetal/Studio/Bench/Ears.hpp": "#include \"Engine/AI/Hearing.hpp\"\nnamespace orra::bench { class EarsLab final : public orra::bench::Lab {}; }\n",
    ])

@Test func aGuideDescribesTheSubsystemItNamesUnderItsHeading() throws {
    let guide = "guide:OrraMetal/Engine/Docs/AI/Senses.md"
    #expect(atlasDescribed(guide) == ["subsystem:AI/Hearing": "Seeing (SightSystem)", "subsystem:AI/Sight": "Seeing (SightSystem)"])
    #expect(try #require(whole.node(guide)).members.map(\.name) == ["Senses", "Seeing (SightSystem)", "Hearing"])
}

@Test func aPlainWordInAGuideIsNotTakenForAClass() {
    let atlas = Sample.atlas(["Core/Effect", "Core/Config"], [
        "OrraMetal/Engine/Core/Effect.hpp": "namespace engine::fx { template <class T> class Result {}; class Effect {}; class EffectRunner {}; }",
        "OrraMetal/Engine/Core/Config.hpp": "namespace engine::core { class ConfigReader {}; }",
        "OrraMetal/Engine/Docs/A.md": "# A\nReturns a `Result<int>` from its `Config`.\n",
        "OrraMetal/Engine/Docs/B.md": "# B\nAn `Effect` is run by the `EffectRunner`.\n",
        "OrraMetal/Engine/Docs/C.md": "# C\nKeys are read with `ConfigReader`, in `Config.hpp`.\n",
    ])
    #expect(atlas.edges(to: "subsystem:Core/Effect", .describes).map(\.from) == ["guide:OrraMetal/Engine/Docs/B.md"])
    #expect(atlas.edges(to: "subsystem:Core/Config", .describes).map(\.from) == ["guide:OrraMetal/Engine/Docs/C.md"])
}

@Test func theGuideMostAboutASubsystemComesFirst() {
    let atlas = Sample.atlas(["AI/Ears", "AI/Eyes", "AI/Nose"], [
        "OrraMetal/Engine/AI/Ears.hpp": "class Ears {};", "OrraMetal/Engine/AI/Eyes.hpp": "", "OrraMetal/Engine/AI/Nose.hpp": "",
        "OrraMetal/Engine/Docs/A.md": "# All\nSee `Ears.hpp`, `Eyes.hpp` and `Nose.hpp`.\n",
        "OrraMetal/Engine/Docs/B.md": "# Some\nSee `Ears.hpp` and `Eyes.hpp`.\n",
        "OrraMetal/Engine/Docs/C.md": "# Book\n`Eyes.hpp` and `Nose.hpp` too.\n## The `Ears` system\nText.\n",
    ])
    #expect(atlas.guides(of: "subsystem:AI/Ears").map(\.node.name) == ["Book", "Some", "All"])
}

private func atlasDescribed(_ guide: String) -> [String: String] {
    Dictionary(uniqueKeysWithValues: whole.edges(from: guide, .describes).map { ($0.to, $0.detail) })
}

@Test func coverageIsReadOffTheEdges() throws {
    #expect(whole.coverage().map(\.name) == ["Hearing", "Sight", "Base"])
    let hearing = try #require(whole.coverage(of: "subsystem:AI/Hearing"))
    #expect(hearing.hasGuide && hearing.hasTests && hearing.hasConfig && hearing.usedByGame && hearing.boundByBench)
    #expect(hearing.declaresComponents && hearing.declaresEvents)
    #expect(!hearing.hasPresets && !hearing.boundByStage && !hearing.hooksFieldBus)
    let base = try #require(whole.coverage(of: "subsystem:Core/Base"))
    #expect(!base.hasGuide && !base.hasTests && !base.hasConfig && !base.usedByGame && !base.declaresEvents)
    #expect(whole.coverage(of: "config:engine::ai::HearingConfig") == nil)
}

@Test func searchPutsExactNamesFirstThenWhatStartsWithTheText() {
    let found = whole.search("hearing")
    #expect(found.first?.node.id == "subsystem:AI/Hearing" && found.first?.rank == 0)
    #expect(found.dropFirst().first?.rank == 1)
    #expect(found.map(\.rank) == found.map(\.rank).sorted())
    let field = whole.search("maxListeners")
    #expect(Set(field.map(\.node.id)) == ["config:engine::ai::HearingConfig", "description:engine::ai::HearingAidDesc"])
    #expect(field.allSatisfy { $0.member == "maxListeners" })
    #expect(whole.search("System").first?.node.kind == .subsystem || whole.search("nothing at all").isEmpty)
    #expect(whole.search("  ").isEmpty && whole.search("hearing", limit: 1).count == 1)
}

@Test func aSubsystemHasItsConfigFileWhereverTheStructIsWritten() throws {
    let atlas = Sample.atlas(["Physics/Solver", "Physics/Rows"], [
        "OrraMetal/Engine/Physics/Solver.hpp": "#include \"Engine/Physics/Rows.hpp\"\n",
        "OrraMetal/Engine/Physics/Rows.hpp": """
            namespace engine::physics {
            struct SolverConfig {
                int rows = 4;
                static const SolverConfig* load( ConfigRegistry& r ) { return r.loadEngine<SolverConfig>( kPath ); }
            };
            }
            """,
        "OrraMetal/Engine/Config/Physics/solver_config.json": "{}",
    ])
    let solver = try #require(atlas.coverage(of: "subsystem:Physics/Solver")), rows = try #require(atlas.coverage(of: "subsystem:Physics/Rows"))
    #expect(solver.hasConfig && !rows.hasConfig)
    // The path is a constant, so the struct is not tied to the file, and that is said.
    #expect(atlas.edges(from: "config:engine::physics::SolverConfig", .mirrors).isEmpty)
    #expect(atlas.unread.map(\.what) == ["module path"] && atlas.unread.first?.line == 4)
}

@Test func anIndexThatIsMissingIsSaidToBeMissing() {
    let atlas = AtlasScan.build(AtlasSources(files: ["OrraMetal/Engine/AI/Hearing.hpp": Sample.hearingConfig]))
    #expect(atlas.nodes(.subsystem).isEmpty && atlas.nodes(.engineFile).count == 1 && atlas.problems.count == 1)
}

// MARK: The cache

@Test func factsComeBackFromTheirBytesUnchanged() {
    let facts = AtlasReader.read(Array(Sample.hearingConfig.utf8), hooks: ["ConfigReader"])
    var archive = AtlasArchive()
    facts.write(to: &archive)
    archive.put(-1_234_567)
    var back = AtlasUnarchive(archive.bytes)
    #expect(AtlasFacts(from: &back) == facts && back.int() == -1_234_567 && back.atEnd && !back.failed)
    var short = AtlasUnarchive(Array(archive.bytes.prefix(archive.bytes.count / 2)))
    _ = AtlasFacts(from: &short)
    #expect(short.failed)
}

@Test func aSecondScanReadsOnlyWhatChanged() throws {
    let root = FileManager.default.temporaryDirectory.appendingPathComponent("atlas-\(UUID().uuidString)")
    defer { try? FileManager.default.removeItem(at: root) }
    func write(_ path: String, _ text: String) throws {
        let url = root.appendingPathComponent(path)
        try FileManager.default.createDirectory(at: url.deletingLastPathComponent(), withIntermediateDirectories: true)
        try text.write(to: url, atomically: true, encoding: .utf8)
    }
    try write("OrraMetal/Engine/engine_index.json", Sample.index(["AI/Hearing", "AI/Sight"]))
    try write("OrraMetal/Engine/AI/Hearing.hpp", Sample.hearingConfig)
    try write("OrraMetal/Engine/AI/Sight.hpp", "struct SightDesc { int a = 0; };")
    let workspace = Workspace(root: root)
    let cache = AtlasCache(path: root.path + "/kept/facts.cache")
    let first = AtlasScan.read(workspace, cache: cache)
    #expect(first.filesRead == 2 && first.filesReused == 0 && first.cacheBytes > 0)
    let second = AtlasScan.read(workspace, cache: cache)
    #expect(second.filesRead == 0 && second.filesReused == 2 && second.atlas.nodes == first.atlas.nodes && second.atlas.edges == first.atlas.edges)
    try write("OrraMetal/Engine/AI/Sight.hpp", "struct SightDesc { int a = 0; int added = 1; };")
    let third = AtlasScan.read(workspace, cache: cache)
    #expect(third.filesRead == 1 && third.atlas.node("description:SightDesc")?.members.count == 2)
    try Data("not a cache".utf8).write(to: URL(fileURLWithPath: cache.path))
    #expect(AtlasScan.read(workspace, cache: cache).filesRead == 2)
}

// MARK: The real engine

/// The workspace when the engine's index is there to be read.
private let engineWorkspace: Workspace? = Workspace.discover().flatMap {
    FileManager.default.fileExists(atPath: $0.path("OrraMetal/Engine/engine_index.json")) ? $0 : nil
}

@Test(.enabled(if: engineWorkspace != nil, "the engine folder is not here")) func theRealEngineIsReadWhole() throws {
    let workspace = try #require(engineWorkspace)
    let result = AtlasScan.read(workspace)
    let atlas = result.atlas
    let index = try JSON.parse(Data(contentsOf: URL(fileURLWithPath: workspace.path("OrraMetal/Engine/engine_index.json"))))
    let listed = (index["subsystems"].arrayValue ?? []).compactMap { $0["id"].stringValue }
    #expect(atlas.nodes(.subsystem).map(\.qualifiedName) == listed && !listed.isEmpty)
    #expect(atlas.nodes(.event).filter { $0.place.path.hasPrefix("OrraMetal/Engine/") }.count >= 80)
    #expect(atlas.nodes(.config).filter { $0.place.path.hasPrefix("OrraMetal/Engine/") }.count >= 400)
    #expect(Set(atlas.nodes.map(\.id)).count == atlas.nodes.count && Set(atlas.edges.map(\.id)).count == atlas.edges.count)
    #expect(atlas.edges.allSatisfy { atlas.node($0.from) != nil && atlas.node($0.to) != nil && $0.evidence.line >= 1 })
    #expect(atlas.unreadCount == atlas.unread.count && !atlas.files.isEmpty)
    print("atlas: \(atlas.nodes.count) nodes, \(atlas.edges.count) edges, \(atlas.unreadCount) unread in \(atlas.files.filter { $0.unread > 0 }.count) files, \(result.seconds) s")
}

// MARK: What a type derives from

@Test func aTypeSaysWhatItDerivesFrom() throws {
    let facts = AtlasReader.read(Array("""
        namespace orra::bench {
        class RoomsLab final : public Lab {};
        struct Both : private detail::Shared<int, 4>, public virtual Listener { int a = 1; };
        struct Alone { int a = 1; };
        }
        """.utf8), hooks: [])
    let bases = Dictionary(uniqueKeysWithValues: facts.declarations.map { ($0.name, $0.bases) })
    #expect(bases["RoomsLab"] == ["Lab"] && bases["Both"] == ["detail::Shared", "Listener"] && bases["Alone"] == [])
    // It is kept with the rest of what a file gives, so that a cached reading says the same.
    var archive = AtlasArchive()
    facts.write(to: &archive)
    var back = AtlasUnarchive(archive.bytes)
    #expect(AtlasFacts(from: &back) == facts)
}
