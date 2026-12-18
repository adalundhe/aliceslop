#include "Engine/AI/HTN/HtnCompiler.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>
#include <unistd.h>
#include <vector>

namespace {

using namespace engine::ai::htn;
using namespace engine::core;

void check( bool cond, const char* expr, int line ) {
	if ( !cond ) {
		std::fprintf( stderr, "[FAIL] HtnCompilerNativeTest.cpp:%d: %s\n", line, expr );
		std::abort();
	}
}

#define HTN_CHECK( expr ) check( ( expr ), #expr, __LINE__ )

struct TempDirGuard {
	std::filesystem::path dir{};
	explicit TempDirGuard( std::filesystem::path p ) : dir( std::move( p ) ) {
		std::error_code ec;
		std::filesystem::remove_all( dir, ec );
		std::filesystem::create_directories( dir, ec );
	}
	~TempDirGuard() {
		std::error_code ec;
		std::filesystem::remove_all( dir, ec );
	}
};

// Complete engine-generic dual-tier tactical HTN domain exercising every
// .htn.json v1 grammar feature.
constexpr const char* kFullTacticalDomainJson = R"JSON({
  "version": 1,
  "name": "TacticalSquad",
  "about": "Engine-generic dual-tier HTN test domain covering Prolog backtracking, keyed dispatch, utility hysteresis, subtree repair, and full expression grammar.",
  "max_plan_steps": 64,
  "max_depth": 16,
  "max_branches": 16,
  "symbols": {
    "RoleNone": 0,
    "Lead": 1,
    "Flanker": 2,
    "Scout": 3,
    "Support": 4,
    "BandClose": 10,
    "BandMid": 11,
    "BandFar": 12,
    "AlertCalm": 20,
    "AlertSearch": 21,
    "AlertCombat": 22,
    "WeaponStowed": 30,
    "WeaponDrawn": 31,
    "WeaponGuardReady": 32,
    "SlotFree": 0,
    "CoverOpen": 50,
    "CoverTaken": 51,
    "CueWarn": 60,
    "CueFlank": 61,
    "CueGuard": 62
  },
  "relations": [
    { "name": "SquadMember", "fields": ["squad", "agent"] },
    { "name": "HasRole", "fields": ["agent", "role"] },
    { "name": "CoverNode", "fields": ["coverNode", "zone", "state"] },
    { "name": "FlankSlot", "fields": ["squad", "slotId", "zone", "occupant"] },
    { "name": "SlotCoverLink", "fields": ["slotId", "coverNode"] },
    { "name": "ThreatNear", "fields": ["agent", "target", "distBand"] },
    { "name": "AlertLevel", "fields": ["squad", "level"] },
    { "name": "WeaponReady", "fields": ["agent", "weaponState"] },
    { "name": "ZoneClear", "fields": ["zone"] },
    { "name": "BlockedZone", "fields": ["zone"] },
    { "name": "SelfLink", "fields": ["nodeA", "nodeB", "tag"] }
  ],
  "primitives": [
    { "name": "AssignRole", "params": ["squad", "agent", "role"], "graph": "", "message": "RoleAssignMsg" },
    { "name": "ReserveFlankSlot", "params": ["squad", "slotId", "agent"], "graph": "", "message": "SlotReserveMsg" },
    { "name": "SignalAlert", "params": ["squad", "cueId", "level"], "graph": "SignalGraph", "message": "AudioCueMsg" },
    { "name": "MoveToSlot", "params": ["agent", "slotId", "speedMode"], "graph": "LocomotionGraph", "message": "MoveCmdMsg" },
    { "name": "MoveToCover", "params": ["agent", "coverNode", "speedMode"], "graph": "CoverGraph", "message": "MoveCmdMsg" },
    { "name": "ScanSector", "params": ["agent", "zone", "cueId"], "graph": "SignalGraph", "message": "AudioCueMsg" },
    { "name": "TelegraphAction", "params": ["agent", "target", "intensity"], "graph": "CombatGraph", "message": "TelegraphMsg" },
    { "name": "ExecuteAction", "params": ["agent", "target", "staminaAfter"], "graph": "CombatGraph", "message": "ImpulseMsg" },
    { "name": "EnterGuard", "params": ["agent", "target", "brace"], "graph": "CombatGraph", "message": "GuardMsg" },
    { "name": "RetreatToCover", "params": ["agent", "coverNode", "staminaAfter"], "graph": "LocomotionGraph", "message": "MoveCmdMsg" },
    { "name": "EmitMetric", "params": ["a", "b", "c", "d"] }
  ],
  "entry_points": [
    { "name": "SquadPlan", "task": "CoordinateSquad", "tier": 1, "note": "Tier 1 squad coordinator" },
    { "name": "UnitPlan", "task": "ActUnit", "tier": 2, "note": "Tier 2 individual planner" }
  ],
  "tasks": [
    {
      "name": "CoordinateSquad",
      "params": ["squad", "target"],
      "methods": [
        {
          "name": "FullEnvelopment",
          "preconditions": [
            { "op": "query", "relation": "AlertLevel", "args": ["$squad", "AlertCombat"] },
            { "op": "query", "relation": "SquadMember", "args": ["$squad", "?lead"] },
            { "op": "query", "relation": "WeaponReady", "args": ["$lead", "WeaponDrawn"] },
            { "op": "query", "relation": "SquadMember", "args": ["$squad", "?flanker"] },
            { "op": "guard", "expr": { "op": "ne", "args": ["$flanker", "$lead"] } }
          ],
          "subtasks": [
            { "op": "task", "task": "AssignLeadBranch", "args": ["$squad", "$lead"] },
            { "op": "task", "task": "AssignFlankerBranch", "args": ["$squad", "$flanker"] },
            { "op": "task", "task": "AssignSupportBranch", "args": ["$squad", "$lead", "$flanker"] },
            { "op": "task", "task": "SignalAlert", "args": ["$squad", "CueFlank", "AlertCombat"] }
          ]
        },
        {
          "name": "HoldFallback",
          "preconditions": [
            { "op": "query", "relation": "SquadMember", "args": ["$squad", "?lead"] }
          ],
          "subtasks": [
            { "op": "task", "task": "AssignLeadBranch", "args": ["$squad", "$lead"] },
            { "op": "task", "task": "SignalAlert", "args": ["$squad", "CueWarn", "AlertSearch"] }
          ]
        }
      ]
    },
    {
      "name": "AssignLeadBranch",
      "params": ["squad", "lead"],
      "repairable": true,
      "subject_param": "lead",
      "methods": [
        {
          "name": "CommitLeadRole",
          "subtasks": [
            { "op": "task", "task": "AssignRole", "args": ["$squad", "$lead", "Lead"] }
          ]
        }
      ]
    },
    {
      "name": "AssignFlankerBranch",
      "params": ["squad", "flanker"],
      "repairable": true,
      "subject_param": "flanker",
      "methods": [
        {
          "name": "CommitClearFlankSlot",
          "zone_var": "zone",
          "preconditions": [
            { "op": "query", "relation": "FlankSlot", "args": ["$squad", "?slot", "?zone", "SlotFree"] },
            { "op": "query", "relation": "ZoneClear", "args": ["$zone"] }
          ],
          "subtasks": [
            { "op": "task", "task": "AssignRole", "args": ["$squad", "$flanker", "Flanker"] },
            { "op": "task", "task": "ReserveFlankSlot", "args": ["$squad", "$slot", "$flanker"] }
          ]
        },
        {
          "name": "FallbackSupportWhenBlocked",
          "subtasks": [
            { "op": "task", "task": "AssignRole", "args": ["$squad", "$flanker", "Support"] }
          ]
        }
      ]
    },
    {
      "name": "AssignSupportBranch",
      "params": ["squad", "excludeA", "excludeB"],
      "repairable": true,
      "subject_param": "squad",
      "methods": [
        {
          "name": "AssignSupportAndScout",
          "preconditions": [
            { "op": "query", "relation": "SquadMember", "args": ["$squad", "?sup"] },
            { "op": "guard", "expr": { "op": "ne", "args": ["$sup", "$excludeA"] } },
            { "op": "guard", "expr": { "op": "ne", "args": ["$sup", "$excludeB"] } },
            { "op": "query", "relation": "SquadMember", "args": ["$squad", "?scout"] },
            { "op": "guard", "expr": { "op": "ne", "args": ["$scout", "$excludeA"] } },
            { "op": "guard", "expr": { "op": "ne", "args": ["$scout", "$excludeB"] } },
            { "op": "guard", "expr": { "op": "ne", "args": ["$scout", "$sup"] } }
          ],
          "subtasks": [
            { "op": "task", "task": "AssignRole", "args": ["$squad", "$sup", "Support"] },
            { "op": "task", "task": "AssignRole", "args": ["$squad", "$scout", "Scout"] }
          ]
        },
        {
          "name": "NoExtraSupport",
          "subtasks": []
        }
      ]
    },
    {
      "name": "ActUnit",
      "params": ["agent", "squad", "stamina"],
      "subject_param": "agent",
      "methods": [
        {
          "name": "FlankerTactic",
          "preconditions": [
            { "op": "query", "relation": "HasRole", "args": ["$agent", "Flanker"] }
          ],
          "subtasks": [
            { "op": "task", "task": "ExecuteFlank", "args": ["$agent", "$squad", "$stamina"] }
          ]
        },
        {
          "name": "LeadTactic",
          "preconditions": [
            { "op": "query", "relation": "HasRole", "args": ["$agent", "Lead"] }
          ],
          "subtasks": [
            { "op": "task", "task": "ExecuteDuel", "args": ["$agent", "$squad", "$stamina"] }
          ]
        },
        {
          "name": "SupportTactic",
          "zone_var": "zone",
          "preconditions": [
            { "op": "query", "relation": "HasRole", "args": ["$agent", "Support"] },
            { "op": "query", "relation": "ThreatNear", "args": ["$agent", "?target", "*"] },
            { "op": "query", "relation": "CoverNode", "args": ["?cover", "?zone", "CoverOpen"] }
          ],
          "subtasks": [
            { "op": "task", "task": "MoveToCover", "args": ["$agent", "$cover", 1] },
            { "op": "task", "task": "TelegraphAction", "args": ["$agent", "$target", 50] },
            { "op": "task", "task": "ScanSector", "args": ["$agent", "$zone", "CueWarn"] }
          ]
        },
        {
          "name": "ScoutTactic",
          "zone_var": "zone",
          "preconditions": [
            { "op": "query", "relation": "HasRole", "args": ["$agent", "Scout"] },
            { "op": "query", "relation": "CoverNode", "args": ["?cover", "?zone", "CoverOpen"] }
          ],
          "subtasks": [
            { "op": "task", "task": "MoveToCover", "args": ["$agent", "$cover", 0] },
            { "op": "task", "task": "ScanSector", "args": ["$agent", "$zone", "CueWarn"] }
          ]
        },
        {
          "name": "EmergencyRetreat",
          "zone_var": "zone",
          "preconditions": [
            { "op": "query", "relation": "CoverNode", "args": ["?cover", "?zone", "CoverOpen"] }
          ],
          "subtasks": [
            { "op": "task", "task": "RetreatToCover", "args": ["$agent", "$cover", 0] }
          ]
        }
      ]
    },
    {
      "name": "ExecuteFlank",
      "params": ["agent", "squad", "stamina"],
      "repairable": true,
      "subject_param": "agent",
      "methods": [
        {
          "name": "FlankViaCoverAndStrike",
          "zone_var": "zone",
          "preconditions": [
            { "op": "guard", "expr": { "op": "ge", "args": ["$stamina", 40] } },
            { "op": "query", "relation": "FlankSlot", "args": ["$squad", "?slot", "?zone", "SlotFree"] },
            { "op": "query", "relation": "SlotCoverLink", "args": ["$slot", "?cover"] },
            { "op": "query", "relation": "CoverNode", "args": ["$cover", "$zone", "CoverOpen"] }
          ],
          "let": {
            "nextStamina": { "op": "sub_sat", "args": ["$stamina", 25] }
          },
          "subtasks": [
            { "op": "task", "task": "MoveToCover", "args": ["$agent", "$cover", 1] },
            { "op": "task", "task": "CommitFlank", "args": ["$agent", "$slot", "$zone", "$nextStamina"] }
          ]
        },
        {
          "name": "FallbackCoverReposition",
          "zone_var": "zone",
          "preconditions": [
            { "op": "query", "relation": "CoverNode", "args": ["?cover", "?zone", "CoverOpen"] },
            { "op": "query", "relation": "ZoneClear", "args": ["$zone"] }
          ],
          "subtasks": [
            { "op": "task", "task": "MoveToCover", "args": ["$agent", "$cover", 1] },
            { "op": "task", "task": "ScanSector", "args": ["$agent", "$zone", "CueWarn"] }
          ]
        }
      ]
    },
    {
      "name": "CommitFlank",
      "params": ["agent", "slot", "zone", "stamina"],
      "methods": [
        {
          "name": "PressIntoClearZone",
          "zone_var": "zone",
          "preconditions": [
            { "op": "query", "relation": "ZoneClear", "args": ["$zone"] },
            { "op": "query", "relation": "ThreatNear", "args": ["$agent", "?target", "BandMid"] },
            { "op": "guard", "expr": { "op": "ge", "args": ["$stamina", 15] } }
          ],
          "let": {
            "finalStamina": { "op": "sub_sat", "args": ["$stamina", 15] }
          },
          "subtasks": [
            { "op": "task", "task": "MoveToSlot", "args": ["$agent", "$slot", 2] },
            { "op": "task", "task": "TelegraphAction", "args": ["$agent", "$target", 80] },
            { "op": "task", "task": "ExecuteAction", "args": ["$agent", "$target", "$finalStamina"] }
          ]
        }
      ]
    },
    {
      "name": "ExecuteDuel",
      "params": ["agent", "squad", "stamina"],
      "utility_ordered": true,
      "repairable": true,
      "subject_param": "agent",
      "methods": [
        {
          "name": "PressCloseAttack",
          "utility": {
            "base": 50.0,
            "hysteresis": 15.0,
            "terms": [
              { "weight": 45.0, "feature": "stamina_ratio" },
              { "weight": -30.0, "feature": "threat_pressure" },
              { "weight": 15.0, "feature": "role_affinity", "symbol": "Lead" }
            ]
          },
          "preconditions": [
            { "op": "query", "relation": "ThreatNear", "args": ["$agent", "?target", "BandClose"] },
            { "op": "query", "relation": "WeaponReady", "args": ["$agent", "WeaponDrawn"] },
            { "op": "guard", "expr": { "op": "ge", "args": ["$stamina", 30] } }
          ],
          "let": {
            "afterStrike": { "op": "sub_sat", "args": ["$stamina", 30] }
          },
          "subtasks": [
            { "op": "task", "task": "TelegraphAction", "args": ["$agent", "$target", 100] },
            { "op": "task", "task": "ExecuteAction", "args": ["$agent", "$target", "$afterStrike"] }
          ]
        },
        {
          "name": "GuardHoldClose",
          "utility": {
            "base": 35.0,
            "hysteresis": 15.0,
            "terms": [
              { "weight": 60.0, "feature": "threat_pressure" },
              { "weight": 20.0, "feature": "fatigue" },
              { "weight": 10.0, "feature": "spacing_crowding" }
            ]
          },
          "preconditions": [
            { "op": "query", "relation": "ThreatNear", "args": ["$agent", "?target", "BandClose"] },
            { "op": "query", "relation": "WeaponReady", "args": ["$agent", "WeaponGuardReady"] }
          ],
          "subtasks": [
            { "op": "task", "task": "EnterGuard", "args": ["$agent", "$target", 100] },
            { "op": "task", "task": "ScanSector", "args": ["$agent", 0, "CueGuard"] }
          ]
        },
        {
          "name": "AdvanceToRange",
          "utility": {
            "base": 40.0,
            "hysteresis": 10.0,
            "terms": [
              { "weight": 25.0, "feature": "stamina_ratio" },
              { "weight": -15.0, "feature": "spacing_crowding" }
            ]
          },
          "preconditions": [
            { "op": "query", "relation": "ThreatNear", "args": ["$agent", "?target", "BandMid"] },
            { "op": "guard", "expr": { "op": "ge", "args": ["$stamina", 20] } }
          ],
          "subtasks": [
            { "op": "task", "task": "MoveToSlot", "args": ["$agent", "$target", 2] },
            { "op": "task", "task": "TelegraphAction", "args": ["$agent", "$target", 60] }
          ]
        },
        {
          "name": "RetreatWhenExhausted",
          "zone_var": "zone",
          "utility": {
            "base": 15.0,
            "hysteresis": 12.0,
            "terms": [
              { "weight": 75.0, "feature": "fatigue" },
              { "weight": 25.0, "feature": "threat_pressure" }
            ]
          },
          "preconditions": [
            { "op": "query", "relation": "CoverNode", "args": ["?cover", "?zone", "CoverOpen"] }
          ],
          "let": {
            "afterRetreat": { "op": "sub_sat", "args": ["$stamina", 10] }
          },
          "subtasks": [
            { "op": "task", "task": "RetreatToCover", "args": ["$agent", "$cover", "$afterRetreat"] }
          ]
        }
      ]
    },
    {
      "name": "SelectFormation",
      "params": ["squad"],
      "utility_ordered": true,
      "methods": [
        {
          "name": "FormLine",
          "utility": { "base": 10.0, "hysteresis": 5.0, "terms": [{ "weight": 10.0, "feature": "alert_level" }] },
          "subtasks": [{ "op": "task", "task": "SignalAlert", "args": ["$squad", 1, 1] }]
        },
        {
          "name": "FormWedge",
          "utility": { "base": 20.0, "hysteresis": 5.0, "terms": [{ "weight": 30.0, "feature": "alert_level" }] },
          "subtasks": [{ "op": "task", "task": "SignalAlert", "args": ["$squad", 2, 2] }]
        },
        {
          "name": "FormEchelon",
          "utility": { "base": 15.0, "hysteresis": 5.0, "terms": [{ "weight": 50.0, "feature": "spacing_crowding" }] },
          "subtasks": [{ "op": "task", "task": "SignalAlert", "args": ["$squad", 3, 3] }]
        },
        {
          "name": "FormBox",
          "utility": { "base": 12.0, "hysteresis": 5.0, "terms": [{ "weight": 40.0, "feature": "threat_pressure" }] },
          "subtasks": [{ "op": "task", "task": "SignalAlert", "args": ["$squad", 4, 4] }]
        },
        {
          "name": "FormScatter",
          "utility": { "base": 5.0, "hysteresis": 5.0, "terms": [{ "weight": 80.0, "feature": "fatigue" }] },
          "subtasks": [{ "op": "task", "task": "SignalAlert", "args": ["$squad", 5, 5] }]
        }
      ]
    },
    {
      "name": "AdvancedStepOps",
      "params": ["seed", "limit"],
      "methods": [
        {
          "name": "InterleavedStepsCheck",
          "steps": [
            { "relation": "SelfLink", "args": ["?dup", "?dup", "?tag"] },
            { "op": "not_exists", "relation": "BlockedZone", "args": ["$dup"] },
            { "op": "not_exists", "relation": "BlockedZone", "args": ["*"] },
            { "relation": "ZoneClear", "args": ["?dup"] },
            {
              "expr": {
                "op": "and",
                "args": [
                  { "op": "or", "args": [
                    { "op": "lt", "args": ["$seed", "$limit"] },
                    { "op": "eq", "args": ["$seed", "$limit"] }
                  ] },
                  { "op": "not", "args": [{ "op": "gt", "args": ["$tag", 999] }] }
                ]
              }
            },
            { "op": "let", "var": "sumVal", "expr": { "op": "add", "args": ["$dup", "$seed"] } },
            { "op": "let", "var": "prodVal", "expr": { "op": "mul", "args": ["$tag", 3] } },
            { "op": "let", "var": "loVal", "expr": { "op": "min", "args": ["$sumVal", "$limit"] } },
            { "op": "let", "var": "hiVal", "expr": { "op": "max", "args": ["$prodVal", 10] } },
            { "task": "EmitMetric", "args": ["$dup", "$loVal", "$hiVal", "$sumVal"] }
          ]
        }
      ]
    },
    {
      "name": "NestedParentBranch",
      "params": ["squad", "flanker"],
      "repairable": true,
      "subject_param": "flanker",
      "methods": [
        {
          "name": "WrapFlanker",
          "subtasks": [
            { "op": "task", "task": "AssignFlankerBranch", "args": ["$squad", "$flanker"] },
            { "op": "task", "task": "SignalAlert", "args": ["$squad", "CueFlank", "AlertCombat"] }
          ]
        }
      ]
    }
  ]
})JSON";

// ============================================================================
// 1. Config Mirror & Override Validation
// ============================================================================

void testConfigMirrorAndOverrides() {
	// Load mirrored Engine/Config/AI/HTN/htn_compiler_config.json via default loader
	auto cfgRes = HtnCompilerConfig::loadEngineDefault();
	HTN_CHECK( static_cast<bool>( cfgRes ) );
	const HtnCompilerConfig& cfg = cfgRes.value();
	HTN_CHECK( cfg.defaultNamespace == "engine::ai::htn::generated" );
	HTN_CHECK( cfg.maxSourceBytes == 1048576u );
	HTN_CHECK( cfg.defaultMaxPlanSteps == 64u );
	HTN_CHECK( cfg.minPlanSteps == 4u );
	HTN_CHECK( cfg.maxPlanStepsLimit == 256u );
	HTN_CHECK( cfg.defaultMaxDepth == 16u );
	HTN_CHECK( cfg.minDepth == 2u );
	HTN_CHECK( cfg.maxDepthLimit == 64u );
	HTN_CHECK( cfg.defaultMaxBranches == 16u );
	HTN_CHECK( cfg.minBranches == 2u );
	HTN_CHECK( cfg.maxBranchesLimit == 64u );
	HTN_CHECK( cfg.maxMethodsPerTask == 16u );
	HTN_CHECK( cfg.maxTupleArity == 4u );
	HTN_CHECK( cfg.maxIdentifierLength == 63u );
	HTN_CHECK( cfg.maxKeyedDispatchCases == 32u );
	HTN_CHECK( cfg.maxEvaluatorSteps == 8192u );
	HTN_CHECK( cfg.enableKeyedDispatch );
	HTN_CHECK( cfg.rejectCycles );
	HTN_CHECK( !cfg.allowGuardedSelfRecursion );
	HTN_CHECK( cfg.emitProvenanceHeader );
	HTN_CHECK( cfg.emitByrdTraceHooks );

	// Exercise working ConfigRegistry override reaching final consumer (HtnCompiler)
	{
		ConfigRegistry reg;
		reg.setEngineOverrideJson( "AI/HTN/HtnCompiler", R"JSON({
			"default_namespace": "custom::ai::planners",
			"enable_keyed_dispatch": false,
			"emit_byrd_trace_hooks": false,
			"emit_provenance_header": false
		})JSON" );
		auto ov = reg.loadEngine<HtnCompilerConfig>( "AI/HTN/HtnCompiler" );
		HTN_CHECK( static_cast<bool>( ov ) );
		HTN_CHECK( ov.value()->defaultNamespace == "custom::ai::planners" );
		HTN_CHECK( !ov.value()->enableKeyedDispatch );
		HTN_CHECK( !ov.value()->emitByrdTraceHooks );
		HTN_CHECK( !ov.value()->emitProvenanceHeader );

		HtnCompiler compiler( *ov.value() );
		auto res = compiler.compileJson( kFullTacticalDomainJson );
		HTN_CHECK( res.ok );
		HTN_CHECK( res.generatedCpp.find( "namespace custom::ai::planners::TacticalSquad {" ) !=
				   std::string::npos );
		HTN_CHECK( res.generatedCpp.find( "// Generated by " ) == std::string::npos );
		HTN_CHECK( res.generatedCpp.find( "world.forEachKeyed2(" ) == std::string::npos );
		HTN_CHECK( res.generatedCpp.find( "trace.record(" ) == std::string::npos );
	}

	// Verify invalid config overrides fail loudly
	{
		ConfigRegistry reg;
		reg.setEngineOverrideJson( "AI/HTN/HtnCompiler", R"JSON({ "schema_version": 2 })JSON" );
		auto badVer = reg.loadEngine<HtnCompilerConfig>( "AI/HTN/HtnCompiler" );
		HTN_CHECK( !badVer && badVer.error().code == ConfigErrorCode::SchemaVersionMismatch );
	}
	{
		ConfigRegistry reg;
		reg.setEngineOverrideJson( "AI/HTN/HtnCompiler", R"JSON({ "unknown_policy_knob": true })JSON" );
		auto badKey = reg.loadEngine<HtnCompilerConfig>( "AI/HTN/HtnCompiler" );
		HTN_CHECK( !badKey && badKey.error().code == ConfigErrorCode::UnknownKey );
	}
	{
		ConfigRegistry reg;
		reg.setEngineOverrideJson( "AI/HTN/HtnCompiler", R"JSON({ "default_namespace": "bad::__ns" })JSON" );
		auto badNs = reg.loadEngine<HtnCompilerConfig>( "AI/HTN/HtnCompiler" );
		HTN_CHECK( !badNs && badNs.error().code == ConfigErrorCode::RangeViolation );
	}
	{
		ConfigRegistry reg;
		reg.setEngineOverrideJson( "AI/HTN/HtnCompiler",
								   R"JSON({ "min_plan_steps": 128, "default_max_plan_steps": 64 })JSON" );
		auto badRange = reg.loadEngine<HtnCompilerConfig>( "AI/HTN/HtnCompiler" );
		HTN_CHECK( !badRange && badRange.error().code == ConfigErrorCode::RangeViolation );
	}

	std::printf( "[PASS] Config Mirror (htn_compiler_config.json), Overrides & Invalid Rejection\n" );
}

// ============================================================================
// 2. Valid Compilation, Canonical SHA-256 & Generated C++20 Output Verification
// ============================================================================

void testValidCompilationAndCodegen() {
	// FIPS 180-4 SHA-256 known vector check
	HTN_CHECK( computeHtnSha256Hex( "abc" ) ==
			   "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" );
	HTN_CHECK( computeHtnSha256Hex( "" ) ==
			   "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855" );

	auto cfgRes = HtnCompilerConfig::loadEngineDefault();
	HTN_CHECK( static_cast<bool>( cfgRes ) );
	HtnCompiler compiler( cfgRes.value() );

	auto res = compiler.compileJson( kFullTacticalDomainJson );
	HTN_CHECK( res.ok );
	HTN_CHECK( !res.hasErrors() );
	HTN_CHECK( res.sha256Hex.size() == 64u );
	HTN_CHECK( res.domain.name == "TacticalSquad" );
	HTN_CHECK( res.domain.cppNamespace == "engine::ai::htn::generated" );
	HTN_CHECK( res.domain.symbols.size() == 20u );
	HTN_CHECK( res.domain.stateVars.size() == 11u );
	HTN_CHECK( res.domain.primitives.size() == 11u );
	HTN_CHECK( res.domain.tasks.size() == 11u );
	HTN_CHECK( res.domain.entryPoints.size() == 2u );

	// AST lookup checks
	HTN_CHECK( res.domain.findSymbol( "Flanker" ) != nullptr && res.domain.findSymbol( "Flanker" )->value == 2u );
	HTN_CHECK( res.domain.findStateVar( "FlankSlot" ) != nullptr &&
			   res.domain.findStateVar( "FlankSlot" )->arity == 4u );
	HTN_CHECK( res.domain.findPrimitive( "ExecuteAction" ) != nullptr &&
			   res.domain.findPrimitive( "ExecuteAction" )->graph == "CombatGraph" );
	HTN_CHECK( res.domain.findTask( "ExecuteDuel" ) != nullptr &&
			   res.domain.findTask( "ExecuteDuel" )->utilityOrdered );
	HTN_CHECK( res.domain.findTask( "ExecuteFlank" ) != nullptr &&
			   res.domain.findTask( "ExecuteFlank" )->repairable );

	// Verify generated C++20 output contains all expected AOT constructs
	const std::string& cpp = res.generatedCpp;
	HTN_CHECK( cpp.find( "// Generated by AI/HTN/HtnCompiler from TacticalSquad.htn.json  " + res.sha256Hex ) ==
			   0u );
	HTN_CHECK( cpp.find( "#pragma once\n" ) != std::string::npos );
	HTN_CHECK( cpp.find( "#include \"Engine/AI/HTN/Trace.hpp\"" ) != std::string::npos );
	HTN_CHECK( cpp.find( "#include \"Engine/AI/HTN/WorldState.hpp\"" ) != std::string::npos );
	HTN_CHECK( cpp.find( "namespace engine::ai::htn::generated::TacticalSquad {" ) != std::string::npos );
	HTN_CHECK( cpp.find( "inline constexpr size_t kMaxPlanSteps = 64u;" ) != std::string::npos );
	HTN_CHECK( cpp.find( "inline constexpr uint16_t kMaxPlanDepth = 16u;" ) != std::string::npos );
	HTN_CHECK( cpp.find( "inline constexpr size_t kMaxBranches = 16u;" ) != std::string::npos );
	HTN_CHECK( cpp.find( "enum class Symbol : uint32_t {" ) != std::string::npos );
	HTN_CHECK( cpp.find( "enum class Relation : uint16_t {" ) != std::string::npos );
	HTN_CHECK( cpp.find( "inline bool assertFlankSlot(" ) != std::string::npos );
	HTN_CHECK( cpp.find( "inline bool retractFlankSlot(" ) != std::string::npos );
	HTN_CHECK( cpp.find( "enum class Action : uint16_t {" ) != std::string::npos );
	HTN_CHECK( cpp.find( "case Action::ExecuteAction: return \"CombatGraph\";" ) != std::string::npos );
	HTN_CHECK( cpp.find( "case Action::ExecuteAction: return \"ImpulseMsg\";" ) != std::string::npos );
	HTN_CHECK( cpp.find( "enum class TaskId : uint16_t {" ) != std::string::npos );
	HTN_CHECK( cpp.find( "struct UtilityContext {" ) != std::string::npos );
	HTN_CHECK( cpp.find( "struct PlanStep {" ) != std::string::npos );
	HTN_CHECK( cpp.find( "struct BranchSpan {" ) != std::string::npos );
	HTN_CHECK( cpp.find( "struct Plan {" ) != std::string::npos );
	HTN_CHECK( cpp.find( "struct TracePtrAdapter {" ) != std::string::npos );

	// Prolog label/goto backtracking + extra_eq + ground/exists optimizations
	HTN_CHECK( cpp.find( "::engine::ai::htn::QueryCursor cur_0{};" ) != std::string::npos );
	HTN_CHECK( cpp.find( "retry_0:" ) != std::string::npos );
	HTN_CHECK( cpp.find( "goto retry_0;" ) != std::string::npos );
	HTN_CHECK( cpp.find( "fail_method:" ) != std::string::npos );
	HTN_CHECK( cpp.find( "if ( row_0[1u] != v_dup ) goto retry_0;" ) != std::string::npos );
	HTN_CHECK( cpp.find( "world.containsExact<1u>( uint16_t( Relation::ZoneClear ), v_zone )" ) !=
			   std::string::npos );
	HTN_CHECK( cpp.find( "world.exists( uint16_t( Relation::BlockedZone ), 1u, ::engine::ai::htn::kAny" ) !=
			   std::string::npos );

	// Prefix keyed dispatch optimization on ActUnit
	HTN_CHECK( cpp.find( "world.forEachKeyed2( uint16_t( Relation::HasRole ), v_agent," ) != std::string::npos );
	HTN_CHECK( cpp.find( "std::countr_zero( dm )" ) != std::string::npos );
	HTN_CHECK( cpp.find( "bool SkipFirstPrecond = false" ) != std::string::npos );
	HTN_CHECK( cpp.find( "method_ActUnit_0<Trace, true>(" ) != std::string::npos );
	HTN_CHECK( cpp.find( "method_ActUnit_0<Trace, false>(" ) != std::string::npos );

	// Utility sorting network (4 methods on ExecuteDuel) & insertion sort (5 methods on SelectFormation)
	HTN_CHECK( cpp.find( "const float staminaRatio = 1.0f - utility->fatigue;" ) != std::string::npos );
	HTN_CHECK( cpp.find( "utility->previousMethod == 0u ? 15.0f : 0.0f" ) != std::string::npos );
	HTN_CHECK( cpp.find( "utility->activeRole == uint32_t( Symbol::Lead ) ? 15.0f : 0.0f" ) !=
			   std::string::npos );
	HTN_CHECK( cpp.find( "cmpSwap( 0u, 1u );" ) != std::string::npos );
	HTN_CHECK( cpp.find( "cmpSwap( 1u, 2u );" ) != std::string::npos );
	HTN_CHECK( cpp.find( "while ( j > 0u && scores[order[j - 1u]] < keyScore ) {" ) != std::string::npos );

	// Incremental subtree repair engine & dual-tier entry points
	HTN_CHECK( cpp.find( "inline bool repairBranchImpl(" ) != std::string::npos );
	HTN_CHECK( cpp.find( "inline bool repairBranch(" ) != std::string::npos );
	HTN_CHECK( cpp.find( "inline uint32_t repairMatchingBranches(" ) != std::string::npos );
	HTN_CHECK( cpp.find( "inline bool planSquadPlan(" ) != std::string::npos );
	HTN_CHECK( cpp.find( "inline bool planUnitPlan(" ) != std::string::npos );

	// Dead-label elimination: NoExtraSupport (AssignSupportBranch method 1) has empty subtasks -> NO fail_method!
	{
		const size_t pos = cpp.find( "method_AssignSupportBranch_1(" );
		HTN_CHECK( pos != std::string::npos );
		const size_t endPos = cpp.find( "\n}\n", pos );
		HTN_CHECK( endPos != std::string::npos );
		const std::string fnBody = cpp.substr( pos, endPos - pos );
		HTN_CHECK( fnBody.find( "fail_method:" ) == std::string::npos );
	}

	// Canonical JSON SHA-256 invariance across key reordering & whitespace
	const char* domA = R"JSON({
		"version": 1, "name": "CanonTest",
		"symbols": { "B": 2, "A": 1 },
		"relations": [{ "name": "Flag", "fields": ["id"] }],
		"primitives": [{ "name": "Act", "params": ["id"] }],
		"tasks": [{ "name": "Root", "params": ["id"], "methods": [{ "name": "M0", "subtasks": [{ "op": "task", "task": "Act", "args": ["$id"] }] }] }],
		"entry_points": [{ "name": "Main", "task": "Root", "tier": 1 }]
	})JSON";
	const char* domB = R"JSON({
		"entry_points": [{ "tier": 1, "task": "Root", "name": "Main" }],
		"tasks": [{ "methods": [{ "subtasks": [{ "args": ["$id"], "task": "Act", "op": "task" }], "name": "M0" }], "params": ["id"], "name": "Root" }],
		"primitives": [{ "params": ["id"], "name": "Act" }],
		"relations": [{ "fields": ["id"], "name": "Flag" }],
		"symbols": { "A": 1, "B": 2 },
		"name": "CanonTest", "version": 1
	})JSON";
	auto rA = compiler.compileJson( domA );
	auto rB = compiler.compileJson( domB );
	HTN_CHECK( rA.ok && rB.ok );
	HTN_CHECK( rA.sha256Hex == rB.sha256Hex );
	HTN_CHECK( rA.domain.canonicalJson == rB.domain.canonicalJson );

	// Atomic header writer & staleness check + file compile round-trip
	{
		std::error_code ec;
		const auto tmpBase = std::filesystem::temp_directory_path( ec );
		HTN_CHECK( !ec && !tmpBase.empty() );
		TempDirGuard guard( tmpBase / ( "orra_htn_compiler_test_" + std::to_string( ::getpid() ) ) );
		const auto headerPath = guard.dir / "TacticalSquadHtn.hpp";
		std::string errMsg;
		HTN_CHECK( HtnCompiler::writeGeneratedHeader( headerPath, res.generatedCpp, false, &errMsg ) ==
				   HtnWriteStatus::Written );
		HTN_CHECK( HtnCompiler::writeGeneratedHeader( headerPath, res.generatedCpp, true, &errMsg ) ==
				   HtnWriteStatus::Unchanged );
		HTN_CHECK( HtnCompiler::writeGeneratedHeader( headerPath, res.generatedCpp + "// modified\n", true,
													  &errMsg ) == HtnWriteStatus::Stale );

		// Also verify compileFile
		const auto jsonPath = guard.dir / "CanonTest.htn.json";
		HTN_CHECK( HtnCompiler::writeGeneratedHeader( jsonPath, domA, false, &errMsg ) == HtnWriteStatus::Written );
		auto fRes = compiler.compileFile( jsonPath );
		HTN_CHECK( fRes.ok && fRes.sha256Hex == rA.sha256Hex );
	}

	std::printf( "[PASS] Valid Compilation, Canonical SHA-256, Keyed Dispatch, Utility & C++20 Codegen\n" );
}

// ============================================================================
// 3. Negative Validation & Recursive Cycle Rejection
// ============================================================================

void testNegativeValidationAndCycleRejection() {
	auto cfgRes = HtnCompilerConfig::loadEngineDefault();
	HTN_CHECK( static_cast<bool>( cfgRes ) );
	const HtnCompiler compiler( cfgRes.value() );

	// 3a. Direct self-recursion rejected
	{
		const char* directCycle = R"JSON({
			"version": 1, "name": "DirectCycle",
			"relations": [],
			"primitives": [{ "name": "Step", "params": ["x"] }],
			"tasks": [{
				"name": "Loop", "params": ["x"],
				"methods": [{
					"name": "Recur",
					"subtasks": [
						{ "op": "task", "task": "Step", "args": ["$x"] },
						{ "op": "task", "task": "Loop", "args": ["$x"] }
					]
				}]
			}],
			"entry_points": [{ "name": "Go", "task": "Loop", "tier": 2 }]
		})JSON";
		auto r = compiler.compileJson( directCycle );
		HTN_CHECK( !r.ok && r.hasDiagnostic( HtnDiagnosticCode::RecursiveCycle ) );
	}

	// 3b. Mutual recursion Ping -> Pong -> Ping rejected
	{
		const char* mutualCycle = R"JSON({
			"version": 1, "name": "MutualCycle",
			"relations": [],
			"primitives": [{ "name": "Tick", "params": ["x"] }],
			"tasks": [
				{
					"name": "Ping", "params": ["x"],
					"methods": [{ "name": "ToPong", "subtasks": [{ "op": "task", "task": "Pong", "args": ["$x"] }] }]
				},
				{
					"name": "Pong", "params": ["x"],
					"methods": [{ "name": "ToPing", "subtasks": [{ "op": "task", "task": "Ping", "args": ["$x"] }] }]
				}
			],
			"entry_points": [{ "name": "Start", "task": "Ping", "tier": 2 }]
		})JSON";
		auto r = compiler.compileJson( mutualCycle );
		HTN_CHECK( !r.ok && r.hasDiagnostic( HtnDiagnosticCode::RecursiveCycle ) );
		HTN_CHECK( r.formatDiagnostics().find( "Ping -> Pong -> Ping" ) != std::string::npos );
	}

	// 3c. 3-node cycle A -> B -> C -> A rejected
	{
		const char* triCycle = R"JSON({
			"version": 1, "name": "TriCycle",
			"relations": [], "primitives": [],
			"tasks": [
				{ "name": "TaskA", "params": [], "methods": [{ "name": "M", "subtasks": [{ "op": "task", "task": "TaskB" }] }] },
				{ "name": "TaskB", "params": [], "methods": [{ "name": "M", "subtasks": [{ "op": "task", "task": "TaskC" }] }] },
				{ "name": "TaskC", "params": [], "methods": [{ "name": "M", "subtasks": [{ "op": "task", "task": "TaskA" }] }] }
			],
			"entry_points": []
		})JSON";
		auto r = compiler.compileJson( triCycle );
		HTN_CHECK( !r.ok && r.hasDiagnostic( HtnDiagnosticCode::RecursiveCycle ) );
	}

	// 3d. Guarded self-recursion with base case: rejected by default, allowed under explicit config override!
	{
		const char* guardedRec = R"JSON({
			"version": 1, "name": "Countdown",
			"relations": [],
			"primitives": [{ "name": "Pulse", "params": ["n"] }],
			"tasks": [{
				"name": "CountDown", "params": ["n"],
				"methods": [
					{
						"name": "StepDown",
						"preconditions": [{ "op": "guard", "expr": { "op": "gt", "args": ["$n", 0] } }],
						"let": { "prev": { "op": "sub_sat", "args": ["$n", 1] } },
						"subtasks": [
							{ "op": "task", "task": "Pulse", "args": ["$n"] },
							{ "op": "task", "task": "CountDown", "args": ["$prev"] }
						]
					},
					{
						"name": "Done",
						"subtasks": []
					}
				]
			}],
			"entry_points": [{ "name": "Run", "task": "CountDown", "tier": 2 }]
		})JSON";
		auto rDefault = compiler.compileJson( guardedRec );
		HTN_CHECK( !rDefault.ok && rDefault.hasDiagnostic( HtnDiagnosticCode::RecursiveCycle ) );

		HtnCompilerConfig allowCfg = cfgRes.value();
		allowCfg.allowGuardedSelfRecursion = true;
		HtnCompiler allowCompiler( allowCfg );
		auto rAllowed = allowCompiler.compileJson( guardedRec );
		HTN_CHECK( rAllowed.ok );

		// Dry-run guarded self-recursion in HtnDomainEvaluator: 3 -> 2 -> 1 -> Done!
		HtnDomainEvaluator eval( rAllowed.domain, allowCfg );
		WorldState emptyWorld{};
		HtnEvalPlan plan{};
		HTN_CHECK( eval.planEntry( "Run", emptyWorld, plan, std::array<uint32_t, 1>{ 3u } ) );
		HTN_CHECK( plan.size() == 3u );
		HTN_CHECK( plan.steps[0].args[0] == 3u && plan.steps[1].args[0] == 2u && plan.steps[2].args[0] == 1u );

		// Unguarded self-recursion STILL rejected even when allowGuardedSelfRecursion == true!
		const char* unguarded = R"JSON({
			"version": 1, "name": "Unguarded",
			"relations": [], "primitives": [],
			"tasks": [{
				"name": "Bad", "params": [],
				"methods": [
					{ "name": "Infinite", "subtasks": [{ "op": "task", "task": "Bad" }] },
					{ "name": "Base", "subtasks": [] }
				]
			}],
			"entry_points": []
		})JSON";
		auto rUnguarded = allowCompiler.compileJson( unguarded );
		HTN_CHECK( !rUnguarded.ok && rUnguarded.hasDiagnostic( HtnDiagnosticCode::RecursiveCycle ) );
	}

	// 3e. Undefined task in subtask & entry_point
	{
		const char* undefSubtask = R"JSON({
			"version": 1, "name": "UndefTask",
			"relations": [], "primitives": [],
			"tasks": [{ "name": "Root", "params": [], "methods": [{ "name": "M", "subtasks": [{ "op": "task", "task": "GhostAction" }] }] }],
			"entry_points": []
		})JSON";
		auto r = compiler.compileJson( undefSubtask );
		HTN_CHECK( !r.ok && r.hasDiagnostic( HtnDiagnosticCode::UndefinedTask ) );
	}
	{
		const char* undefEp = R"JSON({
			"version": 1, "name": "UndefEp",
			"relations": [], "primitives": [],
			"tasks": [{ "name": "Root", "params": [], "methods": [{ "name": "M", "subtasks": [] }] }],
			"entry_points": [{ "name": "Go", "task": "MissingRoot", "tier": 1 }]
		})JSON";
		auto r = compiler.compileJson( undefEp );
		HTN_CHECK( !r.ok && r.hasDiagnostic( HtnDiagnosticCode::UndefinedTask ) );
	}

	// 3f. Undeclared variable, undefined relation, undefined symbol
	{
		const char* undefVar = R"JSON({
			"version": 1, "name": "UndefVar",
			"relations": [],
			"primitives": [{ "name": "Act", "params": ["a"] }],
			"tasks": [{
				"name": "Root", "params": ["x"],
				"methods": [{ "name": "M", "subtasks": [{ "op": "task", "task": "Act", "args": ["$missingVar"] }] }]
			}],
			"entry_points": []
		})JSON";
		auto r = compiler.compileJson( undefVar );
		HTN_CHECK( !r.ok && r.hasDiagnostic( HtnDiagnosticCode::UndefinedVariable ) );
	}
	{
		const char* undefRel = R"JSON({
			"version": 1, "name": "UndefRel",
			"relations": [], "primitives": [],
			"tasks": [{
				"name": "Root", "params": ["x"],
				"methods": [{ "name": "M", "preconditions": [{ "op": "query", "relation": "NoSuchRel", "args": ["$x"] }], "subtasks": [] }]
			}],
			"entry_points": []
		})JSON";
		auto r = compiler.compileJson( undefRel );
		HTN_CHECK( !r.ok && r.hasDiagnostic( HtnDiagnosticCode::UndefinedRelation ) );
	}
	{
		const char* undefSym = R"JSON({
			"version": 1, "name": "UndefSym",
			"relations": [],
			"primitives": [{ "name": "Act", "params": ["a"] }],
			"tasks": [{
				"name": "Root", "params": [],
				"methods": [{ "name": "M", "subtasks": [{ "op": "task", "task": "Act", "args": ["MissingSymbol"] }] }]
			}],
			"entry_points": []
		})JSON";
		auto r = compiler.compileJson( undefSym );
		HTN_CHECK( !r.ok && r.hasDiagnostic( HtnDiagnosticCode::UndefinedSymbol ) );
	}

	// 3g. Type errors, arity errors, shadowing, not_exists binder, duplicate names, strict JSON errors
	{
		// Boolean expression in let -> ExpressionTypeMismatch
		const char* badLetType = R"JSON({
			"version": 1, "name": "BadLetType",
			"relations": [], "primitives": [],
			"tasks": [{
				"name": "Root", "params": ["x"],
				"methods": [{ "name": "M", "let": { "b": { "op": "eq", "args": ["$x", 1] } }, "subtasks": [] }]
			}],
			"entry_points": []
		})JSON";
		HTN_CHECK( compiler.compileJson( badLetType ).hasDiagnostic( HtnDiagnosticCode::ExpressionTypeMismatch ) );

		// Uint32 expression in guard -> ExpressionTypeMismatch
		const char* badGuardType = R"JSON({
			"version": 1, "name": "BadGuardType",
			"relations": [], "primitives": [],
			"tasks": [{
				"name": "Root", "params": ["x"],
				"methods": [{ "name": "M", "preconditions": [{ "op": "guard", "expr": { "op": "add", "args": ["$x", 1] } }], "subtasks": [] }]
			}],
			"entry_points": []
		})JSON";
		HTN_CHECK(
			compiler.compileJson( badGuardType ).hasDiagnostic( HtnDiagnosticCode::ExpressionTypeMismatch ) );

		// let shadowing task parameter -> ShadowedParameter
		const char* shadowParam = R"JSON({
			"version": 1, "name": "ShadowParam",
			"relations": [], "primitives": [],
			"tasks": [{
				"name": "Root", "params": ["x"],
				"methods": [{ "name": "M", "let": { "x": 5 }, "subtasks": [] }]
			}],
			"entry_points": []
		})JSON";
		HTN_CHECK( compiler.compileJson( shadowParam ).hasDiagnostic( HtnDiagnosticCode::ShadowedParameter ) );

		// not_exists attempting to bind ?var -> InvalidBinding
		const char* badNotExists = R"JSON({
			"version": 1, "name": "BadNotExists",
			"relations": [{ "name": "Flag", "fields": ["id"] }],
			"primitives": [],
			"tasks": [{
				"name": "Root", "params": [],
				"methods": [{ "name": "M", "preconditions": [{ "op": "not_exists", "relation": "Flag", "args": ["?x"] }], "subtasks": [] }]
			}],
			"entry_points": []
		})JSON";
		HTN_CHECK( compiler.compileJson( badNotExists ).hasDiagnostic( HtnDiagnosticCode::InvalidBinding ) );

		// Duplicate task / primitive collision -> DuplicateTask
		const char* dupCollision = R"JSON({
			"version": 1, "name": "DupCollision",
			"relations": [],
			"primitives": [{ "name": "Move", "params": [] }],
			"tasks": [{ "name": "Move", "params": [], "methods": [{ "name": "M", "subtasks": [] }] }],
			"entry_points": []
		})JSON";
		HTN_CHECK( compiler.compileJson( dupCollision ).hasDiagnostic( HtnDiagnosticCode::DuplicateTask ) );

		// Duplicate method name in task -> DuplicateMethod
		const char* dupMethod = R"JSON({
			"version": 1, "name": "DupMethod",
			"relations": [], "primitives": [],
			"tasks": [{ "name": "Root", "params": [], "methods": [{ "name": "Same", "subtasks": [] }, { "name": "Same", "subtasks": [] }] }],
			"entry_points": []
		})JSON";
		HTN_CHECK( compiler.compileJson( dupMethod ).hasDiagnostic( HtnDiagnosticCode::DuplicateMethod ) );

		// Query arity mismatch -> ArityMismatch
		const char* badArity = R"JSON({
			"version": 1, "name": "BadArity",
			"relations": [{ "name": "Pair", "fields": ["a", "b"] }],
			"primitives": [],
			"tasks": [{
				"name": "Root", "params": ["x"],
				"methods": [{ "name": "M", "preconditions": [{ "op": "query", "relation": "Pair", "args": ["$x"] }], "subtasks": [] }]
			}],
			"entry_points": []
		})JSON";
		HTN_CHECK( compiler.compileJson( badArity ).hasDiagnostic( HtnDiagnosticCode::ArityMismatch ) );

		// Invalid zone_var not in scope -> InvalidZoneVar
		const char* badZone = R"JSON({
			"version": 1, "name": "BadZone",
			"relations": [], "primitives": [],
			"tasks": [{ "name": "Root", "params": [], "methods": [{ "name": "M", "zone_var": "missingZone", "subtasks": [] }] }],
			"entry_points": []
		})JSON";
		HTN_CHECK( compiler.compileJson( badZone ).hasDiagnostic( HtnDiagnosticCode::InvalidZoneVar ) );

		// Reserved identifier -> InvalidIdentifier
		const char* reservedName = R"JSON({
			"version": 1, "name": "Plan",
			"relations": [], "primitives": [], "tasks": [], "entry_points": []
		})JSON";
		HTN_CHECK( compiler.compileJson( reservedName ).hasDiagnostic( HtnDiagnosticCode::InvalidIdentifier ) );

		// Duplicate JSON key rejected by strict RFC 8259 parser -> JsonParseError
		const char* dupJsonKey = R"JSON({
			"version": 1, "version": 1, "name": "DupJson",
			"relations": [], "primitives": [], "tasks": [], "entry_points": []
		})JSON";
		HTN_CHECK( compiler.compileJson( dupJsonKey ).hasDiagnostic( HtnDiagnosticCode::JsonParseError ) );

		// Source exceeding max_source_bytes -> SourceTooLarge
		HtnCompilerConfig tinyCfg = cfgRes.value();
		tinyCfg.maxSourceBytes = 64u;
		HtnCompiler tinyCompiler( tinyCfg );
		HTN_CHECK(
			tinyCompiler.compileJson( kFullTacticalDomainJson ).hasDiagnostic( HtnDiagnosticCode::SourceTooLarge ) );
	}

	std::printf( "[PASS] Negative Semantic Validation (Cycles, Undefined Refs, Types, Duplicates, Strict JSON)\n" );
}

// ============================================================================
// 4. HtnDomainEvaluator: Backtracking, Stateless Future-State, Expressions & ByrdTrace
// ============================================================================

void testEvaluatorBacktrackingAndExpressions() {
	auto cfgRes = HtnCompilerConfig::loadEngineDefault();
	HTN_CHECK( static_cast<bool>( cfgRes ) );
	HtnCompiler compiler( cfgRes.value() );
	auto compiled = compiler.compileJson( kFullTacticalDomainJson );
	HTN_CHECK( compiled.ok );

	HtnDomainEvaluator eval( compiled.domain, cfgRes.value() );
	const uint32_t symFlanker = *eval.symbolValue( "Flanker" );
	const uint32_t symBandMid = *eval.symbolValue( "BandMid" );
	const uint32_t symSlotFree = *eval.symbolValue( "SlotFree" );
	const uint32_t symCoverOpen = *eval.symbolValue( "CoverOpen" );

	// 4a. Multi-level Prolog backtracking: Slot 1 (Zone 101) fails CommitFlank -> rewinds MoveToCover(11) ->
	//     binds Slot 2 (Zone 102, clear) -> emits exact 4-step plan with future stamina 80 -> 55 -> 40!
	{
		WorldState world{};
		HTN_CHECK( eval.assertFact( world, "HasRole", std::array{ 2u, symFlanker } ) );
		HTN_CHECK( eval.assertFact( world, "ThreatNear", std::array{ 2u, 900u, symBandMid } ) );

		// Candidate 1: Zone 101 NOT clear
		HTN_CHECK( eval.assertFact( world, "FlankSlot", std::array{ 1u, 1u, 101u, symSlotFree } ) );
		HTN_CHECK( eval.assertFact( world, "SlotCoverLink", std::array{ 1u, 11u } ) );
		HTN_CHECK( eval.assertFact( world, "CoverNode", std::array{ 11u, 101u, symCoverOpen } ) );

		// Candidate 2: Zone 102 clear
		HTN_CHECK( eval.assertFact( world, "FlankSlot", std::array{ 1u, 2u, 102u, symSlotFree } ) );
		HTN_CHECK( eval.assertFact( world, "SlotCoverLink", std::array{ 2u, 12u } ) );
		HTN_CHECK( eval.assertFact( world, "CoverNode", std::array{ 12u, 102u, symCoverOpen } ) );
		HTN_CHECK( eval.assertFact( world, "ZoneClear", std::array{ 102u } ) );

		const uint64_t digestBefore = world.digest();
		ByrdTrace trace{};
		HtnEvalPlan plan{};
		HTN_CHECK( eval.planEntry( "UnitPlan", world, plan, std::array{ 2u, 1u, 80u }, &trace, nullptr, true ) );
		HTN_CHECK( world.digest() == digestBefore ); // Strictly read-only!
		HTN_CHECK( !plan.hitStepBudget );

		HTN_CHECK( plan.size() == 4u );
		HTN_CHECK( plan.steps[0].actionName == "MoveToCover" && plan.steps[0].args[1] == 12u );
		HTN_CHECK( plan.steps[1].actionName == "MoveToSlot" && plan.steps[1].args[1] == 2u );
		HTN_CHECK( plan.steps[2].actionName == "TelegraphAction" && plan.steps[2].args[1] == 900u );
		HTN_CHECK( plan.steps[3].actionName == "ExecuteAction" && plan.steps[3].args[1] == 900u &&
				   plan.steps[3].args[2] == 40u );

		// Verify Byrd-box trace ports & ASCII formatting
		HTN_CHECK( trace.countPort( Port::Call ) > 0u );
		HTN_CHECK( trace.countPort( Port::Fail ) > 0u );
		HTN_CHECK( trace.countPort( Port::Redo ) > 0u );
		HTN_CHECK( trace.countPort( Port::Exit ) > 0u );
		const std::string ascii = trace.formatString();
		HTN_CHECK( ascii.find( "REDO" ) != std::string::npos );
		HTN_CHECK( ascii.find( "FlankViaCoverAndStrike" ) != std::string::npos );

		// Verify Studio/MCP stepTrace captured MethodRedo & LetAssign & PrimitivePush
		bool sawRedo = false;
		bool sawLet = false;
		bool sawPush = false;
		for ( const auto& rec : plan.stepTrace ) {
			if ( rec.event == HtnEvalEventKind::MethodRedo )
				sawRedo = true;
			if ( rec.event == HtnEvalEventKind::LetAssign && rec.label == "nextStamina" && rec.args[0] == 55u )
				sawLet = true;
			if ( rec.event == HtnEvalEventKind::PrimitivePush && rec.label == "ExecuteAction" )
				sawPush = true;
		}
		HTN_CHECK( sawRedo && sawLet && sawPush );

		// 4b. Exhaust all flank slots -> fall through cleanly to Method 1 (FallbackCoverReposition)
		HTN_CHECK( eval.retractFact( world, "ZoneClear", std::array{ 102u } ) );
		HTN_CHECK( eval.assertFact( world, "CoverNode", std::array{ 13u, 103u, symCoverOpen } ) );
		HTN_CHECK( eval.assertFact( world, "ZoneClear", std::array{ 103u } ) );

		trace.clear();
		HTN_CHECK( eval.planEntry( "UnitPlan", world, plan, std::array{ 2u, 1u, 80u }, &trace ) );
		HTN_CHECK( plan.size() == 2u );
		HTN_CHECK( plan.steps[0].actionName == "MoveToCover" && plan.steps[0].args[1] == 13u );
		HTN_CHECK( plan.steps[1].actionName == "ScanSector" && plan.steps[1].args[1] == 103u );
		const auto* flankTask = compiled.domain.findTask( "ExecuteFlank" );
		HTN_CHECK( flankTask != nullptr && plan.chosenMethod[flankTask->id] == 1u );
	}

	// 4c. Interleaved steps, duplicate ?dup extra_eq, already-bound ?dup unification, not_exists, & full expr ops
	{
		WorldState world{};
		// Row 1: nodeA != nodeB -> rejected by extra_eq!
		HTN_CHECK( eval.assertFact( world, "SelfLink", std::array{ 10u, 20u, 5u } ) );
		// Row 2: nodeA == nodeB == 30, tag == 1200 -> rejected by guard !(tag > 999)!
		HTN_CHECK( eval.assertFact( world, "SelfLink", std::array{ 30u, 30u, 1200u } ) );
		HTN_CHECK( eval.assertFact( world, "ZoneClear", std::array{ 30u } ) );
		// Row 3: nodeA == nodeB == 40, tag == 7, ZoneClear(40) -> succeeds!
		HTN_CHECK( eval.assertFact( world, "SelfLink", std::array{ 40u, 40u, 7u } ) );
		HTN_CHECK( eval.assertFact( world, "ZoneClear", std::array{ 40u } ) );

		HtnEvalPlan plan{};
		HTN_CHECK( eval.planTaskByName( "AdvancedStepOps", world, plan, std::array{ 15u, 50u }, nullptr, nullptr,
										true ) );
		HTN_CHECK( plan.size() == 1u );
		HTN_CHECK( plan.steps[0].actionName == "EmitMetric" );
		// dup=40, sumVal=40+15=55, prodVal=7*3=21, loVal=min(55,50)=50, hiVal=max(21,10)=21
		HTN_CHECK( plan.steps[0].args[0] == 40u );
		HTN_CHECK( plan.steps[0].args[1] == 50u );
		HTN_CHECK( plan.steps[0].args[2] == 21u );
		HTN_CHECK( plan.steps[0].args[3] == 55u );

		// Asserting any BlockedZone causes not_exists wildcard to fail cleanly
		HTN_CHECK( eval.assertFact( world, "BlockedZone", std::array{ 99u } ) );
		HTN_CHECK( !eval.planTaskByName( "AdvancedStepOps", world, plan, std::array{ 15u, 50u } ) );
	}

	std::printf( "[PASS] HtnDomainEvaluator Backtracking, Stateless Future-State, Expressions & ByrdTrace\n" );
}

// ============================================================================
// 5. HtnDomainEvaluator: Utility-Weighted Dynamic Method Ordering + Hysteresis
// ============================================================================

void testEvaluatorUtilityAndHysteresis() {
	auto cfgRes = HtnCompilerConfig::loadEngineDefault();
	HTN_CHECK( static_cast<bool>( cfgRes ) );
	HtnCompiler compiler( cfgRes.value() );
	auto compiled = compiler.compileJson( kFullTacticalDomainJson );
	HTN_CHECK( compiled.ok );

	HtnDomainEvaluator eval( compiled.domain, cfgRes.value() );
	const uint32_t symLead = *eval.symbolValue( "Lead" );
	const uint32_t symBandClose = *eval.symbolValue( "BandClose" );
	const uint32_t symDrawn = *eval.symbolValue( "WeaponDrawn" );
	const uint32_t symGuardReady = *eval.symbolValue( "WeaponGuardReady" );
	const uint32_t symCoverOpen = *eval.symbolValue( "CoverOpen" );
	const uint16_t duelTaskId = compiled.domain.findTask( "ExecuteDuel" )->id;

	WorldState world{};
	HTN_CHECK( eval.assertFact( world, "HasRole", std::array{ 1u, symLead } ) );
	HTN_CHECK( eval.assertFact( world, "ThreatNear", std::array{ 1u, 900u, symBandClose } ) );
	HTN_CHECK( eval.assertFact( world, "WeaponReady", std::array{ 1u, symDrawn } ) );
	HTN_CHECK( eval.assertFact( world, "WeaponReady", std::array{ 1u, symGuardReady } ) );
	HTN_CHECK( eval.assertFact( world, "CoverNode", std::array{ 11u, 101u, symCoverOpen } ) );

	HtnEvalPlan plan{};

	// Low threat, fresh stamina -> Method 0 (PressCloseAttack)
	const HtnEvalUtilityContext uLow{ 0.20f, 0.20f, 0.10f, 1.0f, symLead, kInvalidMethodIndex };
	HTN_CHECK( eval.planEntry( "UnitPlan", world, plan, std::array{ 1u, 1u, 80u }, nullptr, &uLow, true ) );
	HTN_CHECK( plan.chosenMethod[duelTaskId] == 0u );
	HTN_CHECK( plan.size() == 2u && plan.steps[0].actionName == "TelegraphAction" &&
			   plan.steps[1].actionName == "ExecuteAction" && plan.steps[1].args[2] == 50u );

	// Verify UtilityRank records emitted in descending order
	std::vector<float> rankedScores;
	for ( const auto& rec : plan.stepTrace ) {
		if ( rec.event == HtnEvalEventKind::UtilityRank && rec.taskId == duelTaskId )
			rankedScores.push_back( rec.utilityScore );
	}
	HTN_CHECK( rankedScores.size() == 4u );
	for ( size_t i = 1u; i < rankedScores.size(); ++i )
		HTN_CHECK( rankedScores[i - 1u] >= rankedScores[i] );

	// High threat + crowding -> reorders to Method 1 (GuardHoldClose)
	const HtnEvalUtilityContext uHigh{ 0.95f, 0.20f, 0.50f, 1.0f, symLead, kInvalidMethodIndex };
	HTN_CHECK( eval.planEntry( "UnitPlan", world, plan, std::array{ 1u, 1u, 80u }, nullptr, &uHigh ) );
	HTN_CHECK( plan.chosenMethod[duelTaskId] == 1u );
	HTN_CHECK( plan.size() == 2u && plan.steps[0].actionName == "EnterGuard" &&
			   plan.steps[1].actionName == "ScanSector" );

	// Borderline scores (M0=83 vs M1=78, diff=5 < hysteresis 15): previousMethod locks choice!
	const HtnEvalUtilityContext uBorder0{ 0.60f, 0.20f, 0.30f, 1.0f, symLead, 0u };
	const HtnEvalUtilityContext uBorder1{ 0.60f, 0.20f, 0.30f, 1.0f, symLead, 1u };
	HTN_CHECK( eval.planEntry( "UnitPlan", world, plan, std::array{ 1u, 1u, 80u }, nullptr, &uBorder0 ) );
	HTN_CHECK( plan.chosenMethod[duelTaskId] == 0u );
	HTN_CHECK( eval.planEntry( "UnitPlan", world, plan, std::array{ 1u, 1u, 80u }, nullptr, &uBorder1 ) );
	HTN_CHECK( plan.chosenMethod[duelTaskId] == 1u );

	// Exhausted stamina -> Method 3 (RetreatWhenExhausted, sub_sat(10,10) == 0)
	const HtnEvalUtilityContext uExhausted{ 0.40f, 0.95f, 0.0f, 1.0f, symLead, kInvalidMethodIndex };
	HTN_CHECK( eval.planEntry( "UnitPlan", world, plan, std::array{ 1u, 1u, 10u }, nullptr, &uExhausted ) );
	HTN_CHECK( plan.chosenMethod[duelTaskId] == 3u );
	HTN_CHECK( plan.size() == 1u && plan.steps[0].actionName == "RetreatToCover" && plan.steps[0].args[2] == 0u );

	// 5-method utility task (SelectFormation): crowding picks FormEchelon (Method 2), fatigue picks FormScatter (Method 4)
	const uint16_t formTaskId = compiled.domain.findTask( "SelectFormation" )->id;
	const HtnEvalUtilityContext uCrowd{ 0.0f, 0.0f, 1.0f, 0.0f, 0u, kInvalidMethodIndex };
	HTN_CHECK( eval.planTask( formTaskId, world, plan, std::array{ 1u }, nullptr, &uCrowd ) );
	HTN_CHECK( plan.chosenMethod[formTaskId] == 2u && plan.steps[0].args[1] == 3u );

	const HtnEvalUtilityContext uTired{ 0.0f, 1.0f, 0.0f, 0.0f, 0u, kInvalidMethodIndex };
	HTN_CHECK( eval.planTask( formTaskId, world, plan, std::array{ 1u }, nullptr, &uTired ) );
	HTN_CHECK( plan.chosenMethod[formTaskId] == 4u && plan.steps[0].args[1] == 5u );

	std::printf( "[PASS] HtnDomainEvaluator Utility Ordering (4-Method + 5-Method) & Hysteresis\n" );
}

// ============================================================================
// 6. HtnDomainEvaluator: Incremental Subtree Plan Repair (Same/Shrink/Grow/Nested)
// ============================================================================

void testEvaluatorSubtreeRepair() {
	auto cfgRes = HtnCompilerConfig::loadEngineDefault();
	HTN_CHECK( static_cast<bool>( cfgRes ) );
	HtnCompiler compiler( cfgRes.value() );
	auto compiled = compiler.compileJson( kFullTacticalDomainJson );
	HTN_CHECK( compiled.ok );

	HtnDomainEvaluator eval( compiled.domain, cfgRes.value() );
	const uint32_t symCombat = *eval.symbolValue( "AlertCombat" );
	const uint32_t symDrawn = *eval.symbolValue( "WeaponDrawn" );
	const uint32_t symSlotFree = *eval.symbolValue( "SlotFree" );
	const uint32_t symSupport = *eval.symbolValue( "Support" );

	WorldState world{};
	HTN_CHECK( eval.assertFact( world, "AlertLevel", std::array{ 1u, symCombat } ) );
	for ( uint32_t a = 1u; a <= 4u; ++a )
		HTN_CHECK( eval.assertFact( world, "SquadMember", std::array{ 1u, a } ) );
	HTN_CHECK( eval.assertFact( world, "WeaponReady", std::array{ 1u, symDrawn } ) );
	HTN_CHECK( eval.assertFact( world, "FlankSlot", std::array{ 1u, 1u, 101u, symSlotFree } ) ); // unclear
	HTN_CHECK( eval.assertFact( world, "FlankSlot", std::array{ 1u, 2u, 102u, symSlotFree } ) ); // clear
	HTN_CHECK( eval.assertFact( world, "ZoneClear", std::array{ 102u } ) );

	HtnEvalPlan squadPlan{};
	HTN_CHECK( eval.planEntry( "SquadPlan", world, squadPlan, std::array{ 1u, 900u } ) );
	HTN_CHECK( squadPlan.size() == 6u );
	HTN_CHECK( squadPlan.steps[0].actionName == "AssignRole" && squadPlan.steps[0].args[1] == 1u );
	HTN_CHECK( squadPlan.steps[1].actionName == "AssignRole" && squadPlan.steps[1].args[1] == 2u );
	HTN_CHECK( squadPlan.steps[2].actionName == "ReserveFlankSlot" && squadPlan.steps[2].args[1] == 2u );
	HTN_CHECK( squadPlan.steps[3].actionName == "AssignRole" && squadPlan.steps[3].args[1] == 3u );
	HTN_CHECK( squadPlan.steps[4].actionName == "AssignRole" && squadPlan.steps[4].args[1] == 4u );
	HTN_CHECK( squadPlan.steps[5].actionName == "SignalAlert" );
	HTN_CHECK( squadPlan.branches.size() == 3u );
	HTN_CHECK( squadPlan.branches[1].zoneId == 102u && squadPlan.branches[2].startStep == 3u );

	// 6a. Same-size splice: compromise Zone 102, open Zone 104 (Slot 4)
	HTN_CHECK( eval.retractFact( world, "ZoneClear", std::array{ 102u } ) );
	HTN_CHECK( eval.assertFact( world, "FlankSlot", std::array{ 1u, 4u, 104u, symSlotFree } ) );
	HTN_CHECK( eval.assertFact( world, "ZoneClear", std::array{ 104u } ) );

	ByrdTrace trace{};
	bool anyFailed = false;
	const uint32_t rep1 =
		eval.repairMatchingBranches( world, squadPlan, kAny, 102u, anyFailed, &trace, nullptr, true );
	HTN_CHECK( rep1 == 1u && !anyFailed && squadPlan.repairCount == 1u );
	HTN_CHECK( squadPlan.size() == 6u );
	HTN_CHECK( squadPlan.steps[0].args[1] == 1u );
	HTN_CHECK( squadPlan.steps[2].actionName == "ReserveFlankSlot" && squadPlan.steps[2].args[1] == 4u );
	HTN_CHECK( squadPlan.steps[3].args[1] == 3u && squadPlan.steps[4].args[1] == 4u &&
			   squadPlan.steps[5].actionName == "SignalAlert" );
	HTN_CHECK( squadPlan.branches[1].zoneId == 104u );
	HTN_CHECK( trace.formatString().find( "~REPAIR:Branch(" ) != std::string::npos );

	// 6b. Shrinking splice (2 -> 1 step): compromise Zone 104 -> Flanker falls back to Support
	HTN_CHECK( eval.retractFact( world, "ZoneClear", std::array{ 104u } ) );
	const uint32_t rep2 = eval.repairMatchingBranches( world, squadPlan, kAny, 104u, anyFailed, &trace );
	HTN_CHECK( rep2 == 1u && !anyFailed && squadPlan.repairCount == 2u );
	HTN_CHECK( squadPlan.size() == 5u );
	HTN_CHECK( squadPlan.steps[1].actionName == "AssignRole" && squadPlan.steps[1].args[2] == symSupport );
	HTN_CHECK( squadPlan.steps[2].args[1] == 3u && squadPlan.steps[3].args[1] == 4u &&
			   squadPlan.steps[4].actionName == "SignalAlert" );
	// Sibling branch AssignSupportBranch shifted from startStep=3 -> startStep=2!
	HTN_CHECK( squadPlan.branches[2].startStep == 2u && squadPlan.branches[2].stepCount == 2u );

	// 6c. Growing splice (1 -> 2 steps): open Zone 105 (Slot 5) -> repair Flanker branch by subjectId == 2
	HTN_CHECK( eval.assertFact( world, "FlankSlot", std::array{ 1u, 5u, 105u, symSlotFree } ) );
	HTN_CHECK( eval.assertFact( world, "ZoneClear", std::array{ 105u } ) );
	const uint32_t rep3 = eval.repairMatchingBranches( world, squadPlan, 2u, kAny, anyFailed, &trace );
	HTN_CHECK( rep3 == 1u && !anyFailed && squadPlan.repairCount == 3u );
	HTN_CHECK( squadPlan.size() == 6u );
	HTN_CHECK( squadPlan.steps[2].actionName == "ReserveFlankSlot" && squadPlan.steps[2].args[1] == 5u );
	HTN_CHECK( squadPlan.branches[1].zoneId == 105u && squadPlan.branches[1].stepCount == 2u );
	HTN_CHECK( squadPlan.branches[2].startStep == 3u && squadPlan.branches[2].stepCount == 2u );

	// 6d. Nested descendant repairable branch invalidation & re-registration
	{
		HtnEvalPlan nestedPlan{};
		HTN_CHECK( eval.planTaskByName( "NestedParentBranch", world, nestedPlan, std::array{ 1u, 2u } ) );
		HTN_CHECK( nestedPlan.size() == 3u && nestedPlan.branches.size() == 2u );
		// branches[0] = AssignFlankerBranch (depth=2: Task(0)->Method(1)->Task(2)), branches[1] = NestedParentBranch (depth=0)
		HTN_CHECK( nestedPlan.branches[0].depth == 2u && nestedPlan.branches[0].zoneId == 105u );
		HTN_CHECK( nestedPlan.branches[1].depth == 0u && nestedPlan.branches[1].stepCount == 3u );

		// Retract Zone 105 and open Zone 106 -> repair parent (index 1) invalidates old child & re-registers new child!
		HTN_CHECK( eval.retractFact( world, "ZoneClear", std::array{ 105u } ) );
		HTN_CHECK( eval.assertFact( world, "FlankSlot", std::array{ 1u, 6u, 106u, symSlotFree } ) );
		HTN_CHECK( eval.assertFact( world, "ZoneClear", std::array{ 106u } ) );
		HTN_CHECK( eval.repairBranch( world, nestedPlan, 1u, &trace, nullptr, true ) );
		HTN_CHECK( nestedPlan.size() == 3u );
		HTN_CHECK( nestedPlan.steps[1].actionName == "ReserveFlankSlot" && nestedPlan.steps[1].args[1] == 6u );
		HTN_CHECK( nestedPlan.branches[0].valid && nestedPlan.branches[0].depth == 2u &&
				   nestedPlan.branches[0].zoneId == 106u );
	}

	std::printf( "[PASS] HtnDomainEvaluator Incremental Subtree Repair (Same/Shrink/Grow/Nested + ByrdTrace)\n" );
}

} // namespace

int main() {
	testConfigMirrorAndOverrides();
	testValidCompilationAndCodegen();
	testNegativeValidationAndCycleRejection();
	testEvaluatorBacktrackingAndExpressions();
	testEvaluatorUtilityAndHysteresis();
	testEvaluatorSubtreeRepair();
	std::printf( "ALL HTN NATIVE COMPILER + EVALUATOR TESTS PASSED!\n" );
	return 0;
}
