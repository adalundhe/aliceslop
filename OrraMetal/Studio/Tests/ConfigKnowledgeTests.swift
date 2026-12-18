import Foundation
import Testing

@testable import OrraKit
@testable import OrraStudioUI

/// The engine's own reader of config files, cut down to what its loaders are read by.
private let readerSource = """
    class ConfigReader {
        const ConfigMember* lookupRequiredMember( std::string_view key ) { return nullptr; }
        void requireHidden( std::string_view key ) {}
    public:
        [[nodiscard]] bool ok() const noexcept { return true; }
        void fail( ConfigErrorCode code, std::string_view key, std::string message, uint32_t line = 0 ) {}
        [[nodiscard]] uint32_t requireSchemaVersion( uint32_t expectedVersion, std::string_view key = "schema_version" ) { return 0u; }
        [[nodiscard]] double requireDouble( std::string_view key, double minVal, double maxVal ) { return 0.0; }
        [[nodiscard]] float requireFloat( std::string_view key, float minVal, float maxVal ) { return 0.f; }
        [[nodiscard]] float requireFloatAtLeast( std::string_view key, float minVal, float maxVal = std::numeric_limits<float>::max() ) { return 0.f; }
        [[nodiscard]] uint32_t requireUint( std::string_view key, uint32_t minVal, uint32_t maxVal ) { return 0u; }
        [[nodiscard]] uint32_t requireUintAtLeast( std::string_view key, uint32_t minVal = 0u, uint32_t maxVal = std::numeric_limits<uint32_t>::max() ) { return 0u; }
        [[nodiscard]] uint32_t requirePowerOfTwoUint( std::string_view key, uint32_t minVal = 2u, uint32_t maxVal = ( 1u << 30 ) ) {
            fail( ConfigErrorCode::RangeViolation, key, "value must be a power of two" );
            return 0u;
        }
        [[nodiscard]] bool requireBool( std::string_view key ) { return false; }
        [[nodiscard]] std::string requireString( std::string_view key, bool allowEmpty = false ) { return {}; }
        [[nodiscard]] ConfigVec3 requireVec3( std::string_view key, float minElem = -std::numeric_limits<float>::max(), float maxElem = std::numeric_limits<float>::max() ) { return {}; }
        [[nodiscard]] std::vector<int32_t> requireIntVector( std::string_view key, size_t minLen, size_t maxLen, int32_t minVal, int32_t maxVal ) { return {}; }
        void requireFloatArray( std::string_view key, std::span<float> out, float minVal, float maxVal ) {}
        template <class Fn> void requireObject( std::string_view key, Fn&& readerFn ) {}
        template <class Fn> void requireObjectArray( std::string_view key, size_t minLen, size_t maxLen, Fn&& elemFn ) {}
        [[nodiscard]] ConfigResult<Unit> finishStrict() const { return {}; }
    };
    template <class T>
    concept ConfigSchema = requires( const ConfigObject& obj, std::string_view path ) {
        { T::fromConfig( obj, path ) } -> std::same_as<ConfigResult<T>>;
    };
    class ConfigRegistry {
    public:
        template <ConfigSchema T> [[nodiscard]] ConfigResult<const T*> loadEngine( std::string_view modulePath ) { return {}; }
    };
    """
private let forms = ConfigReaderForms(declaration: readerSource)

/// A struct with a loader that reads what is given, as the engine writes one.
private func header(_ body: String, name: String = "ProbeConfig", module: String = "Lab/Probe", around: String = "") -> String {
    """
    namespace engine::lab {
    \(around)
    struct \(name) {
        [[nodiscard]] static ConfigResult<\(name)> fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
            engine::core::ConfigReader r( obj, filePath );
            (void)r.requireSchemaVersion( 1u );
            \(name) cfg{};
            \(body)
            if ( auto st = r.finishStrict(); !st )
                return configErr<\(name)>( std::move( st ).error() );
            return configOk<\(name)>( cfg );
        }
        static ConfigResult<const \(name)*> loadDefaultConfig( ConfigRegistry& registry ) { return registry.loadEngine<\(name)>( "\(module)" ); }
    };
    } // namespace engine::lab
    """
}

private func keys(_ body: String, around: String = "", companion: String = "") -> [String: ConfigLoaderKey] {
    let reading = ConfigLoaders.read(header: header(body, around: around), companion: companion, forms: forms)
    return Dictionary((reading.loaders.first?.keys ?? []).map { ($0.path.joined(separator: "/"), $0) }, uniquingKeysWith: { first, _ in first })
}

private let probe = "OrraMetal/Engine/Config/Lab/probe_config.json"
private let other = "OrraMetal/Engine/Config/Lab/other_config.json"

/// What is known when one header, some guides and a config file or two are all there is.
private func knowledge(
    _ guide: String, loader: String, holds: JSON, more: [String: JSON] = [:], headers: [String: String] = [:], sources: [String: String] = [:]
) -> ConfigKnowledge {
    var read = headers.mapValues { ConfigLoaders.read(header: $0, forms: forms) }
    read["OrraMetal/Engine/Lab/Probe.hpp"] = ConfigLoaders.read(header: header(loader), forms: forms)
    return ConfigKnowledge(
        headers: read, uses: sources.mapValues { ConfigUses.read($0, forms: forms) }, guides: ["OrraMetal/Engine/Docs/Lab/Probes.md": GuideKeys.read(guide, title: "Probes")],
        configs: more.merging([probe: holds]) { _, own in own })
}

// MARK: The loaders

@Test func theReadersOwnDeclarationSaysWhichCallsThereAre() {
    #expect(forms.loader == "fromConfig" && forms.object == "ConfigObject" && forms.failure?.name == "fail" && forms.loads == ["loadEngine": "Engine"])
    #expect(forms.forms["requireFloat"]?.kind == .real && forms.forms["requireUint"]?.kind == .whole && forms.forms["requireBool"]?.kind == .toggle)
    #expect(forms.forms["requireString"]?.kind == .text && forms.forms["requireVec3"]?.kind == .vector && forms.forms["requireObject"]?.kind == .group)
    #expect(forms.forms["requireIntVector"]?.items == .whole && forms.forms["requireFloatArray"]?.items == .real)
    #expect(forms.forms["requirePowerOfTwoUint"]?.powerOfTwo == true && forms.forms["requireUint"]?.powerOfTwo == false)
    // What the reader keeps to itself is no call a loader can make.
    #expect(forms.forms["requireHidden"] == nil)
}

@Test func eachFormOfCallGivesItsKindAndItsLimits() {
    let read = keys("""
        cfg.reachCm = r.requireFloat( "reach_cm", 0.f, 500.f );
        cfg.falloff = r.requireDouble( "falloff", 1e-9, 1.0 );
        cfg.gain = r.requireFloatAtLeast( "gain", -1.5f );
        cfg.count = static_cast<uint16_t>( r.requireUint( "count", 1u, 1'000u ) );
        cfg.pool = r.requireUintAtLeast( "pool" );
        cfg.ring = r.requirePowerOfTwoUint( "ring", 4u );
        cfg.enabled = r.requireBool( "enabled" );
        cfg.name = r.requireString( "name" );
        cfg.up = r.requireVec3( "up", -1.f, 1.f );
        cfg.sizes = r.requireIntVector( "sizes", 1u, 4u, 0, 64 );
        r.requireFloatArray( "tint", cfg.tint, 0.f, 1.f );
        if ( obj.contains( "extra" ) )
            cfg.extra = r.requireUint( "extra", 0u, 8u ); // r.requireUint( "ghost", 0u, 1u )
        cfg.cells = r.requireUint( "cells", 16u, 4096u );
        if ( r.ok() && ( cfg.cells & ( cfg.cells - 1u ) ) != 0u )
            r.fail( ConfigErrorCode::RangeViolation, "cells", "cells must be a power of two" );
        /* r.requireUint( "ghost", 0u, 1u ); */
        """)
    #expect(read["reach_cm"]?.kind == .real && read["reach_cm"]?.least?.limit == 0 && read["reach_cm"]?.most?.limit == 500 && read["reach_cm"]?.field == "reachCm")
    #expect(read["falloff"]?.least?.limit == 1e-9 && read["gain"]?.least?.limit == -1.5)
    #expect(read["gain"]?.most?.isTypeLimit == true && read["gain"]?.most?.limit == nil)
    #expect(read["count"]?.kind == .whole && read["count"]?.most?.limit == 1000 && read["count"]?.field == "count")
    #expect(read["pool"]?.least?.isImplied == true && read["pool"]?.least?.limit == 0 && read["pool"]?.most?.limit == nil)
    #expect(read["ring"]?.powerOfTwo == true && read["ring"]?.least?.limit == 4 && read["ring"]?.most?.value == 1_073_741_824)
    #expect(read["cells"]?.powerOfTwo == true && read["cells"]?.least?.limit == 16 && read["count"]?.powerOfTwo == false)
    #expect(read["enabled"]?.kind == .toggle && read["name"]?.kind == .text && read["up"]?.kind == .vector && read["up"]?.least?.limit == -1)
    #expect(read["sizes"]?.kind == .list && read["sizes"]?.items == .whole && read["sizes"]?.mostCount?.value == 4 && read["sizes"]?.most?.limit == 64)
    #expect(read["tint"]?.items == .real && read["tint"]?.most?.limit == 1 && read["extra"]?.most?.limit == 8)
    #expect(read["schema_version"] != nil && read["ghost"] == nil && read.count == 14)
}

@Test func aNamedLimitIsWorkedOutOnlyWhereItIsDeclared() {
    let read = keys(
        """
        cfg.ring = r.requireUint( "ring", 0u, kRingMost );
        cfg.mask = r.requireUint( "mask", 1u, kMask + 1u );
        cfg.angle = r.requireFloat( "angle", -kPi, kPi );
        cfg.bytes = r.requireUint( "bytes", 64u << 10, 4u * 1024u * 1024u );
        cfg.most = r.requireUint( "most", 0u, std::numeric_limits<uint32_t>::max() );
        cfg.far = r.requireUint( "far", 0u, kElsewhere );
        cfg.twice = r.requireUint( "twice", 0u, kTwice );
        """,
        around: "inline constexpr float kPi = 3.5f;\nnamespace a { constexpr uint32_t kTwice = 1u; }\nnamespace b { constexpr uint32_t kTwice = 2u; }",
        companion: "ORRA_LAB_CONST uint32_t kRingMost = 1'048'576u;\n#define kMask 0x3FFu\n")
    #expect(read["ring"]?.most == ConfigBound(value: 1_048_576, written: "kRingMost"))
    #expect(read["mask"]?.most?.limit == 1024)
    #expect(read["angle"]?.least?.limit == -3.5 && read["angle"]?.most?.limit == 3.5)
    #expect(read["bytes"]?.least?.limit == 65536 && read["bytes"]?.most?.limit == 4_194_304)
    #expect(read["most"]?.most?.isTypeLimit == true)
    // One that is declared somewhere else, or in two ways, keeps its name and claims no number.
    #expect(read["far"]?.most == ConfigBound(value: nil, written: "kElsewhere") && read["twice"]?.most?.value == nil && read["twice"]?.most?.written == "kTwice")
}

@Test func theWordsATextMayBeAreTheOnesItIsComparedWith() {
    let read = keys(
        """
        const std::string mode = r.requireString( "mode" );
        if ( mode == "axial" ) { cfg.mode = Mode::Axial; } else if ( "radial" == mode ) { cfg.mode = Mode::Radial; }
        else { r.fail( ConfigErrorCode::RangeViolation, "mode", "unknown mode '" + mode + "'" ); }
        const std::string locale = r.requireString( "locale" );
        if ( locale == "ar" || locale == "he" ) cfg.rightToLeft = true;
        const std::string curve = r.requireString( "curve" );
        if ( !parseCurve( curve, cfg.curve ) )
            r.fail( ConfigErrorCode::RangeViolation, "curve", "unknown curve" );
        const std::string shape = r.requireString( "shape" );
        if ( !elsewhere::parseShape( shape, cfg.shape ) )
            r.fail( ConfigErrorCode::RangeViolation, "shape", "expected one of: round, " "square" );
        cfg.title = r.requireString( "title" );
        """,
        around: """
            inline bool parseCurve( std::string_view name, Curve& out ) {
                if ( name == "linear" ) { out = Curve::Linear; return true; }
                if ( name == "cubic" ) { out = Curve::Cubic; return true; }
                return false;
            }
            """)
    #expect(read["mode"]?.words == ["axial", "radial"] && read["curve"]?.words == ["linear", "cubic"])
    #expect(read["shape"]?.words == ["round", "square"] && read["title"]?.words == [])
    // Two locales are treated apart, and any other is as welcome.
    #expect(read["locale"]?.words == [])
}

@Test func aReaderIsFollowedIntoObjectsAndHelpersAndNeverIntoAnothersHelper() {
    let text = header(
        """
        r.requireObject( "arm", [&]( engine::core::ConfigReader& a ) {
            cfg.arm.lengthCm = a.requireFloat( "length_cm", 20.f, 5000.f );
            a.requireObject( "lens", [&]( engine::core::ConfigReader& l ) { LensConfig::readFields( l, cfg.arm.lens ); } );
        } );
        auto readRing = []( engine::core::ConfigReader& c, Ring& dst ) { dst.cells = c.requireUint( "cells", 1u, 64u ); };
        r.requireObject( "near", [&]( engine::core::ConfigReader& c ) { readRing( c, cfg.near ); } );
        r.requireObject( "far", [&]( engine::core::ConfigReader& c ) { readRing( c, cfg.rings[ static_cast<size_t>( Ring::Far ) ] ); } );
        r.requireObjectArray( "marks", 0u, 8u, [&]( size_t, engine::core::ConfigReader& m ) { (void)m.requireFloat( "x", 0.f, 1.f ); } );
        r.requireObject( "pool", [&]( engine::core::ConfigReader& p ) { PoolConfig::readFields( p, cfg.pool ); } );
        """,
        around: """
            struct LensConfig {
                static void readFields( engine::core::ConfigReader& r, LensConfig& l ) { l.focalMm = r.requireFloat( "focal_mm", 8.f, 600.f ); }
            };
            """)
    let reading = ConfigLoaders.read(header: text, forms: forms)
    let read = Dictionary(uniqueKeysWithValues: (reading.loaders.first?.keys ?? []).map { ($0.path.joined(separator: "/"), $0) })
    #expect(reading.loaders.count == 1 && reading.loaders[0].qualifiedName == "engine::lab::ProbeConfig")
    #expect(reading.bindings == [ConfigBinding(type: "ProbeConfig", module: "Lab/Probe", layer: "Engine", line: reading.bindings.first?.line ?? 0)])
    #expect(read["arm/length_cm"]?.field == "arm.lengthCm" && read["arm/lens/focal_mm"]?.field == "arm.lens.focalMm" && read["arm/lens/focal_mm"]?.most?.limit == 600)
    #expect(read["near/cells"]?.most?.limit == 64 && read["near/cells"]?.field == "near.cells" && read["far/cells"]?.field == "rings.cells" && read["marks/[]/x"]?.most?.limit == 1 && read["marks"]?.mostCount?.value == 8)
    #expect(read["marks/[]/x"]?.matches(["marks", "3", "x"]) == true)
    // The pool's helper has the same name as the lens's and is in no text given here. It is said to be missing.
    #expect(read["pool/focal_mm"] == nil && reading.wants == ["PoolConfig::readFields"] && reading.unread.contains { $0.what.contains("PoolConfig::readFields") })

    // Given a way to the files the header includes, the helper is found there.
    let tree = [
        "OrraMetal/Engine/Lab/Probe.hpp": "#include \"Engine/Lab/Pool.hpp\"\n" + text,
        "OrraMetal/Engine/Lab/Pool.hpp": "struct PoolConfig { static void readFields( engine::core::ConfigReader& r, PoolConfig& p ) { p.most = r.requireUint( \"most\", 1u, 9u ); } };",
    ]
    let whole = ConfigLoaders.read(at: "OrraMetal/Engine/Lab/Probe.hpp", forms: forms) { tree[$0] }
    #expect(whole.wants.isEmpty && whole.loaders[0].keys.contains { $0.path == ["pool", "most"] && $0.most?.limit == 9 })
}

@Test func aRuleAcrossFieldsIsSaidOfEachKeyItNames() {
    let reading = ConfigLoaders.read(
        header: header("""
            cfg.least = r.requireFloat( "least", 0.f, 9.f );
            cfg.most = r.requireFloat( "most", 0.f, 9.f );
            cfg.other = r.requireFloat( "other", 0.f, 9.f );
            if ( r.ok() && cfg.least > cfg.most )
                r.fail( ConfigErrorCode::RangeViolation, "most", "least must be <= most" );
            """), forms: forms)
    let rule = reading.loaders.first?.rules.first
    #expect(rule?.path == ["most"] && rule?.sentence == "least must be <= most")
    #expect(rule?.names(["least"]) == true && rule?.names(["most"]) == true && rule?.names(["other"]) == false && rule?.names(["deep", "least"]) == false)
    #expect(ConfigLoaderRule(path: ["rates", "full_k"], sentence: "full_k must exceed limits.onset_k", line: 1).names(["limits", "onset_k"]))
}

// MARK: The guides

@Test func aTablesRowIsTiedToTheConfigItsSectionNames() {
    let guide = """
        # Probes
        ## 4. Configuration
        Mirrored file: `Engine/Config/Lab/probe_config.json`, parsed by `ProbeConfig::fromConfig()`.

        | JSON Key | C++ Field | Default | Valid Range | Purpose |
        | --- | --- | ---: | --- | --- |
        | `reach_cm` | `reachCm` | `120.0` | `[0, 500]` | How far the **probe** reaches from its [mount](Mounts.md#arm) |
        | `arm.first` / `second` | `first` / `second` | `1` / `2` | `[0, 4]` / `[0, 8]` | The two joints |
        | `ring` | `ring` | `64` | Power of 2 `>= 4` | Events kept |
        """
    let known = knowledge(
        guide,
        loader: """
            cfg.reachCm = r.requireFloat( "reach_cm", 0.f, 500.f );
            r.requireObject( "arm", [&]( ConfigReader& a ) { cfg.arm.first = a.requireUint( "first", 0u, 4u ); cfg.arm.second = a.requireUint( "second", 0u, 8u ); } );
            cfg.ring = r.requirePowerOfTwoUint( "ring", 4u );
            """,
        holds: ["schema_version": 1, "reach_cm": 120, "arm": ["first": 1, "second": 2], "ring": 64])
    let reach = known.about(probe, ["reach_cm"])
    #expect(reach?.meaning?.sentence == "How far the probe reaches from its mount" && reach?.meaning?.isCertain == true)
    #expect(reach?.meaning?.spot == GuideSpot(path: "OrraMetal/Engine/Docs/Lab/Probes.md", line: 6, guide: "Probes", heading: "4. Configuration"))
    #expect(reach?.meaning?.range?.most == 500 && reach?.meaning?.standard == "120.0" && reach?.span == 0...500 && reach?.allowed(900) == 500)
    #expect(known.about(probe, ["arm", "second"])?.meanings.first?.standard == "2" && known.about(probe, ["arm", "second"])?.meanings.first?.range?.most == 8)
    #expect(known.about(probe, ["ring"])?.allowed(100) == 128 && known.about(probe, ["ring"])?.allowed(1) == 4)
    #expect(known.about(probe, ["absent"]) == nil && known.files[probe]?.type == "engine::lab::ProbeConfig")
    #expect(known.keys(of: probe).allSatisfy { $0.disagreements.isEmpty })
}

@Test func oneKeyInTwoConfigsKeepsTwoMeanings() {
    let guide = """
        # Probes
        ## `probe_config.json`
        | Key | Default | Range | Meaning |
        |---|---|---|---|
        | `rate` | `5` | `[1, 10]` | Probes sent each second |
        ## `OtherConfig`
        | Key | Default | Range | Meaning |
        |---|---|---|---|
        | `rate` | `7` | `[1, 20]` | Pages turned each minute |
        ## Both at once
        `probe_config.json` and `other_config.json` share one key.

        | Key | Default | Range | Meaning |
        |---|---|---|---|
        | `shared` | `1` | `[0, 9]` | Written once for both |
        """
    let known = knowledge(
        guide, loader: "cfg.rate = r.requireUint( \"rate\", 1u, 10u ); cfg.shared = r.requireUint( \"shared\", 0u, 2u );", holds: ["rate": 5, "shared": 1],
        more: [other: ["rate": 7, "shared": 1]],
        headers: ["OrraMetal/Engine/Lab/Other.hpp": header("cfg.rate = r.requireUint( \"rate\", 1u, 20u );", name: "OtherConfig", module: "Lab/Other")])
    #expect(known.about(probe, ["rate"])?.meanings.map(\.sentence) == ["Probes sent each second"] && known.about(probe, ["rate"])?.most == 10)
    #expect(known.about(other, ["rate"])?.meanings.map(\.sentence) == ["Pages turned each minute"] && known.about(other, ["rate"])?.most == 20)
    // A section that names both settles nothing: each has the sentence, under its guide's name, and no one is called wrong.
    let shared = known.about(probe, ["shared"])
    #expect(shared?.meaning?.isCertain == false && known.about(other, ["shared"])?.meaning?.sentence == "Written once for both")
    #expect(shared?.disagreements.isEmpty == true && shared?.explanation().hasPrefix("Probes: Written once for both") == true)
}

@Test func whatAGuidesAuditSaysIsNotUsedIsMarkedOnThatKeyAlone() {
    let guide = """
        # Probes
        ## 2. Configuration (`probe_config.json`)
        | JSON Key | Default | Range | Notes |
        |---|---|---|---|
        | `blend` | `0.5` | `[0, 1]` | **Audit Warning:** Parsed, currently unused in the solver! |
        | `steps` | `8` | `[1, 64]` | Floored to `4` in the kernel |
        | `signals` | `true` | `bool` | Report emitted-unused and consumed-unemitted signals |
        | `gain` | `1` | `[0, 2]` | Level of the probe |
        ## 9. Verified Header-vs-Config Discrepancies
        1. **`ProbeConfig::budgetNs` is parsed from `probe_config.json` but unused by `Probe` (`Probe.hpp:12`):** it divides by a constant. Tune `gain` instead.
        2. `max_slots` (`16`) is validated in `ProbeConfig`, whereas `initialize()` hardcodes `32` slots.
        3. `Probe::solve()` hardcodes `eps = 1e-12f` instead of consuming `ProbeConfig::pivotEpsilon`.
        4. Previously unwired, `reach` is now fully wired live.
        5. An out-of-range `limit` can never read past the buffer.
        6. Memory grows when `first_most` was left at its defaults, or `gain` was raised instead of `last_most`.
        7. `ProbeConfig` defines `defaultLead = 180.f`, whereas the motor leaves it at `0.f`.
        ```text
        `gain` is unused
        ```
        """
    let names = ["blend", "steps", "signals", "gain", "budget_ns", "max_slots", "pivot_epsilon", "reach", "limit", "first_most", "last_most", "default_lead"]
    let known = knowledge(
        guide, loader: names.map { "cfg.\(ConfigKnowledgeTestNames.camel($0)) = r.requireFloat( \"\($0)\", 0.f, 99.f );" }.joined(separator: "\n"),
        holds: .object(JSONObject(names.map { JSONObject.Member(key: $0, value: 1) })))
    func audit(_ key: String) -> ConfigAudit? { known.about(probe, [key])?.audits.first }
    #expect(audit("blend")?.kind == .unused && audit("blend")?.words == "Audit Warning: Parsed, currently unused in the solver!")
    #expect(audit("steps")?.kind == .clamped && audit("signals") == nil)
    #expect(audit("budget_ns")?.kind == .unused && audit("budget_ns")?.spot.heading == "9. Verified Header-vs-Config Discrepancies")
    #expect(audit("max_slots")?.kind == .unused && audit("pivot_epsilon")?.kind == .unused)
    #expect(audit("gain") == nil && audit("reach") == nil && audit("limit") == nil)
    // Somebody's mistake is not the code's, and one value set against another says nothing of use.
    #expect(audit("first_most") == nil && audit("last_most") == nil && audit("default_lead") == nil)
    #expect(known.about(probe, ["blend"])?.marks.first?.word == "unused" && known.about(probe, ["steps"])?.marks.first?.word == "clamped")
}

private enum ConfigKnowledgeTestNames {
    static func camel(_ key: String) -> String {
        let words = key.split(separator: "_")
        return words[0] + words.dropFirst().map { $0.prefix(1).uppercased() + $0.dropFirst() }.joined()
    }
}

@Test func aLineThatTakesASettingOutOfItsStructIsFoundAndNoOtherIs() {
    let found = ConfigUses.read("""
        namespace engine::lab {
        using Profiles = cine::FilmConfig;
        struct PartConfig { float depth = 1.f; };
        struct ProbeConfig {
            PartConfig part{}; std::array<PartConfig, 4> rings{};
            static ConfigResult<ProbeConfig> fromConfig( const ConfigObject& obj, std::string_view path ) {
                ConfigReader r( obj, path );
                ProbeConfig cfg{};
                if ( cfg.checked > cfg.most ) r.fail( ConfigErrorCode::RangeViolation, "checked", "checked must be <= most" );
                return configOk<ProbeConfig>( cfg );
            }
        };
        class Probe {
        public:
            explicit Probe( const ProbeConfig& cfg ) : gain_( cfg.gain ), stick_{ cfg.stick }, size_( 3 ) { limit_ = std::max( 1u, cfg.limits.most[ 2 ] ); }
            const ProbeConfig& config() const { return cfg_; }
            float step( const OtherConfig& cfg ) { return cfg.elsewhere * scale( cfg_.sizes.size() ); }
            void widen() { cfg_.written = 4.f; cfg_.sum += 1.f; }
        private:
            ProbeConfig cfg_{};
            const Profiles film_;
        };
        // float Probe::said() { return cfg_.said; }
        float Probe::shown() { return cfg_.shown + film_.grain; }
        float depth( const PartConfig& part, const Probe& probe ) { return part.depth * probe.config().reach; }
        class Stranger { Settings cfg_; float odd() { return cfg_.foreign; } };
        float first( const std::vector<PartConfig>& all ) { return all[ 0 ].width; }
        bool loud( const std::vector<ProbeConfig::Item>& items ) { return items[ 0 ].loud; }
        } // namespace engine::lab
        """, forms: forms)
    #expect(found.reads["ProbeConfig"].map { Set($0.keys) } == ["gain", "stick", "limits.most", "sizes", "shown", "reach"] && found.reads["ProbeConfig"]?["gain"] == 15)
    #expect(found.reads["OtherConfig"] == ["elsewhere": 17] && found.reads["FilmConfig"] == ["grain": 24] && found.reads["PartConfig"] == ["depth": 25, "width": 27])
    #expect(found.parts == ["ProbeConfig": ["part": "PartConfig", "rings": "PartConfig"]])
}

@Test func whatAGuideCallsUnusedIsNotCalledSoWhereALineReadsIt() {
    let guide = """
        # Probes
        ## 9. Verified config discrepancies
        1. `gain_db` is parsed from `probe_config.json` but unused by the solver.
        2. `part.depth` is parsed in `ProbeConfig`, yet the solver hardcodes `2.f`.
        3. `part.handed` is parsed in `ProbeConfig`, but never read.
        4. `left_over` is validated in `ProbeConfig`, but never read.
        5. `OtherConfig` is not consumed directly by the solver.
        6. `Solver::coarse()` ignores `passed_over` and `left_out`.
        """
    let known = knowledge(
        guide,
        loader: """
            cfg.gainDb = r.requireFloat( "gain_db", 0.f, 9.f );
            cfg.leftOver = r.requireFloat( "left_over", 0.f, 9.f );
            cfg.passedOver = r.requireFloat( "passed_over", 0.f, 9.f );
            cfg.leftOut = r.requireFloat( "left_out", 0.f, 9.f );
            r.requireObject( "part", [&]( ConfigReader& p ) { cfg.part.depth = p.requireFloat( "depth", 0.f, 9.f ); cfg.part.handed = p.requireFloat( "handed", 0.f, 9.f ); } );
            """,
        holds: ["gain_db": 1, "left_over": 1, "passed_over": 1, "left_out": 1, "part": ["depth": 1, "handed": 1]], more: [other: ["stick": ["inner": 1], "alone": 2]],
        headers: [
            "OrraMetal/Engine/Lab/Other.hpp": header(
                "r.requireObject( \"stick\", [&]( ConfigReader& s ) { cfg.stick.inner = s.requireFloat( \"inner\", 0.f, 1.f ); } ); cfg.alone = r.requireUint( \"alone\", 0u, 9u );",
                name: "OtherConfig", module: "Lab/Other")
        ],
        sources: [
            "OrraMetal/Engine/Lab/Solver.hpp": """
                struct ProbeConfig { PartConfig part{}; };
                struct Solver {
                    ProbeConfig cfg_{};
                    float step( const OtherConfig& with ) { return cfg_.gainDb * whole( cfg_.part ) * stick( with.stick ); }
                };
                inline float deep( const PartConfig& p ) { return p.depth; }
                float Solver::fine() { return cfg_.passedOver; }
                """
        ])
    let gain = known.about(probe, ["gain_db"])
    #expect(gain?.audits.isEmpty == true && gain?.disagreements.map(\.subject) == [.use] && gain?.marks.map(\.word) == ["stale guide"])
    #expect(gain?.marks.first?.why == """
        The guide says it is not used. Solver.hpp reads it at line 4.
        `gain_db` is parsed from `probe_config.json` but unused by the solver.
        From Probes, 9. Verified config discrepancies
        """.replacingOccurrences(of: "`", with: ""))
    // The part is a struct of its own, and what reads a member of that reads the setting.
    #expect(known.about(probe, ["part", "depth"])?.disagreements.first?.engine == "Solver.hpp reads it at line 6")
    // Its other member is passed on with the rest of it, which does not show that anything looks at it.
    #expect(known.about(probe, ["part", "handed"])?.marks.map(\.word) == ["unused"] && known.about(probe, ["left_over"])?.marks.map(\.word) == ["unused"])
    // That some code passes it over may be so beside a line that reads it, and is said only where there is none.
    #expect(known.about(probe, ["passed_over"])?.marks.isEmpty == true && known.about(probe, ["left_out"])?.marks.map(\.word) == ["ignored"])
    // Said of the whole config, it is answered by a line that passes on an object of it, for what is in that object.
    #expect(known.about(other, ["stick", "inner"])?.disagreements.first?.engine == "Solver.hpp passes on stick at line 4" && known.about(other, ["alone"])?.marks.map(\.word) == ["unused"])
}

@Test func aGuideThatIsOutOfDateIsSetAgainstTheLoaderAndTheFile() {
    let guide = """
        # Probes
        ## `probe_config.json`
        | Key | Default | Range | Meaning |
        |---|---|---|---|
        | `hz` | `60` | `[1, 1000]` | Rate |
        | `open` | `3` | `> 0` | A least a little above nothing is no quarrel |
        | `peers` | `2` | `[0, peer_count - 1]` | A limit in words claims no number |
        | `long` | `0.0033528` | `[0, 1]` | A rounded figure is the same figure |
        | `free` | `4` | `>= 1` | The loader has a limit of its own |
        | `a` / `b` | `1` / `2` | `[0, 4]`, `[0, 8]` | Each has its own |
        """
    let known = knowledge(
        guide,
        loader: """
            cfg.hz = r.requireUint( "hz", 1u, 480u );
            cfg.open = r.requireFloat( "open", 0.001f, std::numeric_limits<float>::max() );
            cfg.peers = r.requireUint( "peers", 0u, 15u );
            cfg.longValue = r.requireFloat( "long", 0.f, 1.f );
            cfg.free = r.requireUint( "free", 1u, 64u );
            cfg.a = r.requireUint( "a", 0u, 4u );
            cfg.b = r.requireUint( "b", 0u, 8u );
            """,
        holds: ["hz": 120, "open": 3, "peers": 2, "long": 0.0033528106647474805, "free": 4, "a": 1, "b": 2])
    let hz = known.about(probe, ["hz"])
    #expect(hz?.disagreements.map(\.subject) == [.range, .standard] && hz?.disagreements.first?.guide == "[1, 1000]" && hz?.disagreements.first?.engine == "1 to 480")
    #expect(hz?.disagreements.last?.guide == "60" && hz?.disagreements.last?.engine == "120" && hz?.marks.map(\.word) == ["stale guide"])
    #expect(hz?.marks.first?.why == "The guide says [1, 1000]. The loader takes 1 to 480.\nThe guide gives the default as 60. The config file has 120.\nFrom Probes, probe_config.json")
    #expect(known.about(probe, ["free"])?.disagreements.map(\.subject) == [.range])
    for key in ["open", "peers", "long", "a", "b"] { #expect(known.about(probe, [key])?.disagreements == [], "\(key)") }
}

@Test func aNumberFieldNeverLeavesWhatTheLoaderTakes() {
    let known = knowledge(
        "# Probes\n", loader: """
            cfg.count = r.requireUint( "count", 1u, 64u );
            cfg.least = r.requireFloatAtLeast( "least", 2.f );
            cfg.up = r.requireVec3( "up", -1.f, 1.f );
            """, holds: ["count": 4, "least": 3, "up": [0, 1, 0]])
    let count = known.about(probe, ["count"])
    #expect(count?.allowed(900) == 64 && count?.allowed(-3) == 1 && count?.allowed(2.6) == 3 && count?.allowed(.nan) == 1 && count?.span == 1...64)
    #expect(known.about(probe, ["least"])?.span == nil && known.about(probe, ["least"])?.allowed(-9) == 2 && known.about(probe, ["least"])?.allowed(1e30) == 1e30)
    // One component of a vector keeps the limits of the whole.
    #expect(known.about(probe, ["up", "2"])?.allowed(7) == 1)
}

@Test func aKeysTooltipIsItsSentenceThenItsLimitsThenWhereItsValueComesFrom() {
    let known = knowledge(
        "# Probes\n## `probe_config.json`\n| Key | Default | Range | Meaning |\n|---|---|---|---|\n| `count` | `4` | `[1, 64]` | Probes in flight |\n",
        loader: """
            cfg.count = r.requireUint( "count", 1u, 64u );
            cfg.most = r.requireUint( "most", 1u, 64u );
            if ( cfg.count > cfg.most )
                r.fail( ConfigErrorCode::RangeViolation, "count", "count must be <= most" );
            """, holds: ["count": 4, "most": 8])
    #expect(known.about(probe, ["count"])?.explanation(origin: "Changed for this project")
        == "Probes in flight\ncount  ·  1 to 64\ncount must be <= most\nChanged for this project\nFrom Probes, probe_config.json")
    #expect(known.about(probe, ["most"])?.explanation() == "most  ·  1 to 64\ncount must be <= most")
}

@Test func aSettingsPropertyTakesWhatIsKnownOfItsKey() {
    let known = knowledge(
        """
        # Probes
        ## `probe_config.json`
        | Key | Default | Range | Meaning |
        |---|---|---|---|
        | `count` | `4` | `[1, 99]` | Probes in flight, currently unused |
        """,
        loader: """
            cfg.count = r.requireUint( "count", 1u, 64u );
            const std::string mode = r.requireString( "mode" );
            if ( mode != "axial" && mode != "radial_wide" )
                r.fail( ConfigErrorCode::RangeViolation, "mode", "unknown mode" );
            """, holds: ["count": 4, "mode": "axial"])
    var count = Property(id: "set/count", label: "Count", value: 4, kind: .number(range: nil, integer: false), editable: true)
    count.take(known.about(probe, ["count"]), key: "count", origin: "Set by the preset Busy")
    #expect(count.kind == .number(range: 1...64, integer: true) && count.notes.map(\.word) == ["unused", "stale guide"])
    #expect(count.help.hasPrefix("Probes in flight, currently unused\ncount  ·  1 to 64\nSet by the preset Busy"))
    var mode = Property(id: "set/mode", label: "Mode", value: "axial", kind: .text, editable: true)
    mode.take(known.about(probe, ["mode"]), key: "mode", comment: "Which way it turns")
    #expect(mode.kind == .choice(["axial", "radial_wide"]) && mode.titles["radial_wide"] == "Radial wide" && mode.notes.isEmpty)
    // The guides say nothing of it, so the comment beside its declaration stands in their place.
    #expect(mode.help == "Which way it turns\nmode  ·  one of axial, radial_wide")
    // A word the loader would refuse stays in a field, to be seen and put right.
    var wrong = Property(id: "set/mode", label: "Mode", value: "axal", kind: .text, editable: true)
    wrong.take(known.about(probe, ["mode"]), key: "mode")
    #expect(wrong.kind == .text && wrong.help.contains("one of axial, radial_wide"))
    var unknown = Property(id: "set/other", label: "Other", value: 1, kind: .number(range: nil, integer: true), editable: true)
    unknown.take(nil, key: "other", origin: "Changed for this project")
    #expect(unknown.help == "other\nChanged for this project" && unknown.kind == .number(range: nil, integer: true))
    #expect(known.about(probe, ["count"])?.kept(900) == 64 && known.about(probe, ["count"])?.kept(.number(2.6)) == 3 && known.about(probe, ["mode"])?.kept("axial") == "axial")
}

// MARK: The files

@Test func aChangedGuideOrHeaderIsReadAgainAndNothingElseIs() throws {
    let root = FileManager.default.temporaryDirectory.appendingPathComponent("orra-dials-\(UUID().uuidString)")
    defer { try? FileManager.default.removeItem(at: root) }
    var moment = Date(timeIntervalSince1970: 1_700_000_000)
    func put(_ text: String, _ path: String) throws {
        let file = root.appendingPathComponent(path)
        try FileManager.default.createDirectory(at: file.deletingLastPathComponent(), withIntermediateDirectories: true)
        try text.write(to: file, atomically: true, encoding: .utf8)
        // A date of its own for each writing, whatever the clock of the disk counts in.
        moment.addTimeInterval(10)
        try FileManager.default.setAttributes([.modificationDate: moment], ofItemAtPath: file.path)
    }
    func guide(_ sentence: String) -> String { "# Probes\n## `probe_config.json`\n| Key | Default | Range | Meaning |\n|---|---|---|---|\n| `count` | `4` | `[1, 64]` | \(sentence) |\n" }
    try put(readerSource, ConfigReaderForms.home)
    try put(header("cfg.count = r.requireUint( \"count\", 1u, kMost );"), "OrraMetal/Engine/Lab/Probe.hpp")
    try put("constexpr uint32_t kMost = 64u;", "OrraMetal/Engine/Lab/Probe.h")
    try put(guide("Probes in flight"), "OrraMetal/Engine/Docs/Lab/Probes.md")
    try put(#"{"schema_version": 1, "count": 4}"#, probe)

    let workspace = Workspace(root: root)
    let cache = root.appendingPathComponent("kept.plist").path
    let library = ConfigLibrary(workspace: workspace, cache: cache)
    let first = library.current()
    #expect(first.about(probe, ["count"])?.meaning?.sentence == "Probes in flight" && first.about(probe, ["count"])?.most == 64 && first.unread.isEmpty)
    #expect(library.current().edition == first.edition)

    // Another launch takes up what was kept: of all the files only the config's value is read again.
    let again = ConfigLibrary(workspace: workspace, cache: cache)
    #expect(again.current().about(probe, ["count"])?.meaning?.sentence == "Probes in flight" && again.filesRead == 1)

    try put(guide("Probes at sea"), "OrraMetal/Engine/Docs/Lab/Probes.md")
    let second = library.current()
    #expect(second.about(probe, ["count"])?.meaning?.sentence == "Probes at sea" && second.edition > first.edition && library.filesRead == 1)
    // The limit is declared in the header's companion, so a change there reads the header again.
    try put("constexpr uint32_t kMost = 32u;", "OrraMetal/Engine/Lab/Probe.h")
    #expect(library.current().about(probe, ["count"])?.most == 32)
    try put(#"{"schema_version": 1, "count": 9}"#, probe)
    #expect(library.current().about(probe, ["count"])?.disagreements.first { $0.subject == .standard }?.engine == "9")
    try FileManager.default.removeItem(at: root.appendingPathComponent("OrraMetal/Engine/Docs/Lab/Probes.md"))
    #expect(library.current().about(probe, ["count"])?.meanings == [])
}

@Test func mostSettingsOfTheEngineSayWhatTheyMayBe() throws {
    guard let workspace = Workspace.discover(), FileManager.default.fileExists(atPath: workspace.path(ConfigReaderForms.home)) else { return }
    let cache = FileManager.default.temporaryDirectory.appendingPathComponent("orra-dials-\(UUID().uuidString).plist").path
    defer { try? FileManager.default.removeItem(atPath: cache) }
    let known = ConfigLibrary(workspace: workspace, cache: cache).current()
    let share = known.coverage
    func told(_ what: String, _ share: ConfigCoverage.Share) -> String { "\(what) \(share.keys) keys of \(share.files) files" }
    print([
        told("all", share.all), told("meaning", share.meaning), told("range", share.range), told("unused", share.unused), told("stale guide", share.disagreement),
        "not read in full: \(known.unread.count) files",
    ].joined(separator: "; "))
    // Fewer than half would mean that the loaders are written in a way this does not read. The files below say which.
    #expect(share.all.keys > 0 && share.range.keys * 2 >= share.all.keys, "\(known.unread.prefix(20).map { $0.file + ": " + ($0.items.first?.what ?? "") })")
}

// MARK: Units

@Test func aConfigKeysUnitIsAllOfItAndNotItsLastLetter() {
    #expect(Property.name("max_turn_rate_rad_s") == ("Max turn rate", "rad/s") && Property.name("air_density_kg_m3") == ("Air density", "kg/m³"))
    #expect(Property.name("decay_per_sec") == ("Decay", "/s") && Property.name("max_pan_speed_deg_per_sec") == ("Max pan speed", "°/s"))
    #expect(Property.name("gravity_m_s2").unit == "m/s²" && Property.name("cp_j_kg_k").unit == "J/(kg·K)" && Property.name("water_viscosity_pa_s").unit == "Pa·s")
    // What is a unit beside one quantity is a name or another unit beside the next.
    #expect(Property.name("ambient_temp_k").unit == "K" && Property.name("spring_stiffness_k").unit == "")
    #expect(Property.name("max_torque_nm").unit == "N·m" && Property.name("hero_lambda_g_nm") == ("Hero lambda g", "nm"))
    #expect(Property.name("wake_impulse_ns").unit == "N·s" && Property.name("frame_budget_60hz_ns").unit == "ns")
    #expect(Property.name("roll_inertia_kg_m2").unit == "kg·m²" && Property.name("wall_mass_kg_m2").unit == "kg/m²")
    #expect(Property.name("initial_day_of_year").unit == "" && Property.name("memory_budget_mib").unit == "MiB" && Property.name("sequencer_frames_per_step").unit == "")
}
