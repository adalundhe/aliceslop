#pragma once

// People: the engine's EncounterChoreographer. It walks its actors along paths, sends them to marks, holds
// them together for a beat and fires rules. Nothing in it is a function of time: everybody moves a step at a
// time, so a performance is the only way to see where anybody is.

#include "Engine/AI/Choreography/EncounterChoreographer.hpp"
#include "Engine/AI/Choreography/EncounterTemplatesAndAuditor.hpp"
#include "Show.hpp"
#include "Stage.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

namespace orra::stage {

namespace people = ::engine::ai::choreography;

// The engine's enumerations a note may name, by the engine's name for each.
[[nodiscard]] inline const describe::Choices* peopleEnum( std::string_view name ) {
	static const std::map<std::string, describe::Choices, std::less<>> all = [] {
		std::map<std::string, describe::Choices, std::less<>> out;
		out.emplace( "MovementGait", describe::choices<people::MovementGait>() );
		out.emplace( "NpcGesture", describe::choices<people::NpcGesture>() );
		out.emplace( "BlockingPosture", describe::choices<people::BlockingPosture>() );
		out.emplace( "FormationPreset", describe::choices<people::FormationPreset>() );
		out.emplace( "EncounterPhaseId", describe::choices<people::EncounterPhaseId>() );
		out.emplace( "AlertState", describe::choices<::engine::ai::AlertState>() );
		out.emplace( "SensoryTag", describe::choices<::engine::ai::senses::SensoryTag>() );
		return out;
	}();
	const auto found = all.find( name );
	return found == all.end() ? nullptr : &found->second;
}

// What a person wrote down about one of the engine's catch-all structs: a file beside the host, so that it
// can be added to when the engine gains a kind.
[[nodiscard]] inline std::filesystem::path notesFolder( const std::filesystem::path& repository ) {
	return repository / "OrraMetal" / "Studio" / "Stage" / "Notes";
}
[[nodiscard]] inline Json notesFrom( const std::filesystem::path& repository, std::string_view name, Faults& faults ) {
	const std::filesystem::path path = notesFolder( repository ) / ( std::string( name ) + ".json" );
	std::ifstream file( path, std::ios::binary );
	if ( !file ) {
		faults.push_back( { "", std::string( name ), "notes not found at " + path.string() } );
		return Json::object();
	}
	std::stringstream text;
	text << file.rdbuf();
	auto parsed = Json::parse( text.str() );
	if ( !parsed ) {
		faults.push_back( { "", std::string( name ), "notes not read: " + parsed.error().message } );
		return Json::object();
	}
	return parsed.value();
}

// The engine knows a path, a mark, a beat and a signal by a number made from its name, and gives back only
// the number. This keeps the name of every number it has made.
class Named {
public:
	uint64_t of( std::string_view name ) {
		if ( name.empty() )
			return 0ull;
		const uint64_t hash = people::hashId( name );
		names_.emplace( hash, std::string( name ) );
		return hash;
	}
	[[nodiscard]] std::string name( uint64_t hash ) const {
		const auto found = names_.find( hash );
		return found == names_.end() ? "#" + std::to_string( hash ) : found->second;
	}

private:
	std::map<uint64_t, std::string> names_;
};

struct Cast {
	Named named;
	// The number each actor is known to the engine by, counted from one in the order they are on the stage.
	std::map<std::string, uint32_t, std::less<>> actors;

	[[nodiscard]] uint32_t actor( std::string_view id ) const {
		const auto found = actors.find( id );
		return found == actors.end() ? 0u : found->second;
	}
	[[nodiscard]] std::string actor( uint32_t number ) const {
		for ( const auto& [id, each] : actors )
			if ( each == number )
				return id;
		return {};
	}
};

// Fills one of the engine's catch-all structs from an entry, by the notes for the entry's kind: a slot that
// names something takes the number of what is named, a slot that is one of an enumeration takes the
// enumerator's number, and the rest are written as they are.
template <class T>
void noted( T& out, const Json& entry, const Json& notes, Cast& cast, describe::Problems& problems,
			const std::string& path ) {
	const auto type = describe::typeOf<T>();
	const Json usual = describe::read( T{} );
	const std::string kind( entry.at( "kind" ).isString() ? entry.at( "kind" ).string() : usual.at( "kind" ).string() );
	const Json& slots = notes.at( kind ).at( "slots" );
	Json plain = Json::object();
	std::vector<std::pair<const describe::Field*, uint64_t>> numbers;
	for ( const auto& [name, value] : entry.members() ) {
		const Json& role = slots.at( name );
		const describe::Field* field = type->find( name );
		if ( field && value.isString() && role.at( "names" ).isArray() ) {
			bool actor = false;
			for ( const Json& each : role.at( "names" ).items() )
				actor = actor || each.string() == "people.actor";
			numbers.emplace_back( field, actor ? uint64_t( cast.actor( value.string() ) ) : cast.named.of( value.string() ) );
		} else if ( field && value.isString() && role.at( "enum" ).isString() ) {
			const describe::Choices* choices = peopleEnum( role.at( "enum" ).string() );
			bool found = false;
			for ( const auto& [number, text] : choices ? choices->names : decltype( choices->names ){} ) {
				if ( text == value.string() ) {
					numbers.emplace_back( field, uint64_t( number ) );
					found = true;
				}
			}
			if ( !found )
				problems.push_back( { path + "." + name, "is not one of " + std::string( role.at( "enum" ).string() ) } );
		} else {
			plain.set( name, value );
		}
	}
	describe::write( out, plain, problems, path );
	auto* bytes = reinterpret_cast<std::byte*>( &out );
	for ( const auto& [field, value] : numbers )
		std::memcpy( bytes + field->offset, &value, std::min<size_t>( field->size, sizeof value ) );
}

class People final : public System {
public:
	explicit People( Json notes ) : notes_( std::move( notes ) ) {}

	static void describe( std::vector<Kind>& kinds, const Json& notes ) {
		using namespace people;
		const auto enumerated = []( std::string_view name ) {
			const describe::Choices* found = peopleEnum( name );
			if ( !found )
				return Json();
			Json out = Json::array();
			for ( const auto& [number, text] : found->names )
				out.push( text );
			return out;
		};
		kinds.push_back(
			Kind::of<NpcMovementPath>( "people", "path" )
				.own( "pathHash" )
				.list( "waypoints",
					   Kind::of<WaypointNode>( "people", "point" )
						   .place( "posCm" )
						   .place( "lookAtPointCm" )
						   .when( "lookAtPointCm", "facingMode", { "LookAtPoint" } )
						   .when( "fixedYawRad", "facingMode", { "FixedYaw", "ScanArc" } )
						   .when( "scanArcDeg", "facingMode", { "ScanArc" } )
						   .names( "emitSignalHash", { "*" } )
						   .names( "waitForSignalHash", { "*" } )
						   // The engine keeps it and never reads it.
						   .own( "smartObjectId" )
						   .reach( "arrivalRadiusCm" )
						   .aim( "lookAtPointCm" )
						   .aim( "fixedYawRad" )
						   .cone( {}, "scanArcDeg", { .about = "fixedYawRad", .whole = true } )
						   .rules,
					   4096 )
				.looks( "path", "second" )
				.first( { "mode", "waypoints" } ) );
		kinds.push_back( Kind::of<BlockingMark>( "people", "mark" )
							 .own( "markHash" )
							 // The engine reads this on a beat and never on a mark.
							 .own( "requireOffScreenEntry" )
							 .place( "posCm" )
							 .place( "gazeTargetCm" )
							 .when( "gazeTargetCm", "hasGazeTarget", { "true" } )
							 .unless( "anchorOffsetDistCm", "anchorKind", { "WorldStatic" } )
							 .unless( "anchorAngleOffsetRad", "anchorKind", { "WorldStatic" } )
							 .when( "conversationSlotIdx", "anchorKind", { "ConversationalSemiCircleCheatedToCamera" } )
							 .when( "conversationSlotCount", "anchorKind", { "ConversationalSemiCircleCheatedToCamera" } )
							 .aim( "facingYawRad" )
							 .aim( "gazeTargetCm" )
							 .reach( "arrivalToleranceCm" )
							 .looks( "spot", "third" )
							 .first( { "posture", "gesture", "facingYawRad" } ) );
		kinds.push_back( Kind::of<ChoreographyActorDesc>( "people", "actor" )
							 .own( "actorId" )
							 .place( "posCm" )
							 .names( "initialPathHash", { "people.path" } )
							 .names( "initialMarkHash", { "people.mark" } )
							 .aim( "yawRad" )
							 .looks( "person", "third" )
							 .first( { "initialPathHash", "initialMarkHash", "initialGait" } ) );
		kinds.push_back( Kind::of<SyncedBlockingBeatDesc>( "people", "beat" )
							 .own( "beatHash" )
							 .names( "releaseSignalHash", { "*" } )
							 .names( "emitOnReadySignalHash", { "*" } )
							 .names( "nextBeatHash", { "people.beat" } )
							 .list( "assignments",
									Kind::of<SyncedBeatAssignment>( "people", "place" )
										.names( "actorId", { "people.actor" } )
										.names( "markHash", { "people.mark" } )
										.names( "nextPathHash", { "people.path" } )
										.names( "nextMarkHash", { "people.mark" } )
										.own( "arrived" )
										.rules,
									256 )
							 .looks( "link", "third" )
							 .first( { "assignments", "releaseSignalHash", "emitOnReadySignalHash" } ) );

		kinds.push_back( Kind::of<FormationGroupDesc>( "people", "formation" )
							 .own( "groupId" )
							 .names( "leaderActorId", { "people.actor" } )
							 .list( "members",
									Kind::of<FormationMemberDesc>( "people", "member" )
										.names( "actorId", { "people.actor" } )
										.rules,
									64 )
							 .looks( "link", "third" )
							 .first( { "leaderActorId", "preset", "members", "spacingCm" } ) );
		kinds.push_back(
			Kind::of<PairedBeatDesc>( "people", "pair" )
				.own( "beatHash" )
				.names( "actorAId", { "people.actor" } )
				.names( "actorBId", { "people.actor" } )
				.names( "coverAllyActorId", { "people.actor" } )
				.names( "targetMarkHash", { "people.mark" } )
				.names( "offDutyPathHash", { "people.path" } )
				.names( "emitOnCompleteSignalHash", { "*" } )
				.place( "destinationCm" )
				.when( "coverAllyActorId", "kind", { "DragWoundedAllyToCover" } )
				.when( "destinationCm", "kind", { "DragWoundedAllyToCover", "CarryHeavyLockstep" } )
				.when( "offDutyPathHash", "kind", { "ChangingOfTheGuardHandover" } )
				.when( "handoverDurationSec", "kind", { "ChangingOfTheGuardHandover" } )
				.when( "targetMarkHash", "kind", { "ChangingOfTheGuardHandover", "DragWoundedAllyToCover" } )
				.looks( "link", "third" )
				.first( { "kind", "actorAId", "actorBId", "targetMarkHash", "destinationCm" } ) );

		Kind condition = Kind::of<TriggerCondition>( "people", "condition" );
		condition.parts( "kind", notes.at( "conditions" ), enumerated )
			.names( "filter.entityId", { "people.actor" } )
			.place( "volume.centerCm" )
			.when( "volume.halfExtentsCm", "volume.shape", { "Box" } )
			.when( "volume.yawRad", "volume.shape", { "Box" } )
			.unless( "volume.radiusCm", "volume.shape", { "Box" } )
			.when( "volume.halfHeightCm", "volume.shape", { "Capsule", "Cylinder" } )
			.when( "volume.forwardDir", "volume.shape", { "SightCone" } )
			.when( "volume.halfConeAngleRad", "volume.shape", { "SightCone" } )
			.reach( "volume.radiusCm", { .from = "volume.centerCm" } )
			.size( "volume.halfExtentsCm", { .from = "volume.centerCm", .about = "volume.yawRad" } )
			.aim( "volume.yawRad", { .from = "volume.centerCm" } )
			.level( "volume.halfHeightCm", { .from = "volume.centerCm" } )
			.aim( "volume.forwardDir", { .from = "volume.centerCm" } )
			.cone( {}, "volume.halfConeAngleRad", { .from = "volume.centerCm", .about = "volume.forwardDir" } )
			.when( "riseThreshold", "useHysteresis", { "true" } )
			.when( "fallThreshold", "useHysteresis", { "true" } );
		Kind action = Kind::of<TriggerAction>( "people", "action" );
		// Where an action happens, for the few that happen somewhere.
		action.parts( "kind", notes.at( "actions" ), enumerated ).place( "posCm" );
		std::vector<std::string> phases;
		for ( const auto& [number, text] : peopleEnum( "EncounterPhaseId" )->names )
			phases.emplace_back( text );
		Kind rule = Kind::of<TriggerRuleDesc>( "people", "rule" );
		rule.own( "ruleHash" )
			.own( "scopePhaseId" )
			.choose( "scopePhaseId", phases )
			.list( "conditions", condition.rules, 64 )
			.list( "actions", action.rules, 64 )
			.parts( "kind", notes.at( "conditions" ), enumerated, "rearmCondition." )
			.names( "rearmCondition.filter.entityId", { "people.actor" } )
			.when( "minK", "combinator", { "AtLeastKOfN" } )
			.when( "maxGapSec", "combinator", { "OrderedSequence" } )
			.when( "rearmCondition", "hasRearmCondition", { "true" } )
			.when( "rearmCondition.riseThreshold", "rearmCondition.useHysteresis", { "true" } )
			.when( "rearmCondition.fallThreshold", "rearmCondition.useHysteresis", { "true" } )
			.when( "rearmResetsFireCount", "hasRearmCondition", { "true" } )
			.looks( "rule", "quiet" )
			.first( { "conditions", "actions", "combinator", "maxFireCount" } )
			.drives( "", "when" );
		for ( const Kind* inner : { &condition, &action } )
			if ( rule.fault.empty() )
				rule.fault = inner->fault;
		kinds.push_back( std::move( rule ) );
	}

	void build( Setting& setting, Recorder& record ) override {
		using namespace people;
		saysOfRules( record );
		saysOfCues( record );
		record.says( "point", "reached", "reach" );
		record.says( "arrive", "arrived at", "reach" );
		record.says( "signal", "signalled", "tell" );
		record.says( "phase", "phase", "tell" );
		auto bundle = ChoreographyBundleConfig::loadAllFromRegistry( setting.configs );
		if ( !bundle )
			setting.faults.push_back( { "", "AI/Choreography", "settings not read: " + bundle.error().format() } );
		choreo_.configure( bundle ? bundle.value() : ChoreographyBundleConfig{} );

		Faults& faults = setting.faults;
		const auto full = [&]( const Item& item ) {
			faults.push_back( { item.id, "", "the engine would not take it: it holds no more of these" } );
		};
		const auto took = [&]( const Item& item, const describe::Problems& problems ) {
			for ( const describe::Problem& problem : problems )
				faults.push_back( { item.id, problem.path, problem.message } );
			return problems.empty();
		};
		const auto text = []( const Json& value ) { return value.isString() ? value.string() : std::string_view{}; };
		std::set<std::string, std::less<>> paths, marks;

		uint32_t number = 0;
		for ( const Item& item : setting.document.items )
			if ( item.kind == "people.actor" )
				cast_.actors[item.id] = ++number;

		for ( const Item& item : setting.document.items ) {
			if ( item.kind == "people.path" ) {
				auto path = made<NpcMovementPath>( item, faults, {}, { "waypoints" } );
				if ( !path )
					continue;
				path->name = item.id;
				path->pathHash = cast_.named.of( item.id );
				describe::Problems problems;
				Shape line{ "line", "first", {} };
				uint32_t at = 0;
				for ( const Json& each : item.values.at( "waypoints" ).items() ) {
					WaypointNode node{};
					Json plain = Json::object();
					for ( const auto& [key, value] : each.members() ) {
						if ( key == "emitSignalHash" )
							node.emitSignalHash = cast_.named.of( text( value ) );
						else if ( key == "waitForSignalHash" )
							node.waitForSignalHash = cast_.named.of( text( value ) );
						else
							plain.set( key, value );
					}
					describe::write( node, plain, problems, "waypoints[" + std::to_string( at++ ) + "]" );
					line.points.push_back( v3( node.posCm ) );
					path->waypoints.push_back( std::move( node ) );
				}
				if ( !took( item, problems ) )
					continue;
				if ( path->waypoints.empty() ) {
					faults.push_back( { item.id, "waypoints", "has no points yet" } );
					continue;
				}
				if ( choreo_.addPath( *path ) == kInvalidIndex ) {
					full( item );
					continue;
				}
				paths.insert( item.id );
				if ( path->mode == PathPlaybackMode::Loop && line.points.size() > 2 )
					line.points.push_back( line.points.front() );
				record.shape( item.id, std::move( line ) );
			} else if ( item.kind == "people.mark" ) {
				auto mark = made<BlockingMark>( item, faults );
				if ( !mark )
					continue;
				mark->name = item.id;
				mark->markHash = cast_.named.of( item.id );
				if ( choreo_.addBlockingMark( *mark ) == kInvalidIndex ) {
					full( item );
					continue;
				}
				marks.insert( item.id );
				record.value( item.id, "yawRad", mark->facingYawRad );
			}
		}
		for ( const Item& item : setting.document.items ) {
			if ( item.kind != "people.actor" )
				continue;
			auto actor = made<ChoreographyActorDesc>( item, faults, {}, { "initialPathHash", "initialMarkHash" } );
			if ( !actor )
				continue;
			const std::string_view path = text( item.values.at( "initialPathHash" ) );
			const std::string_view mark = text( item.values.at( "initialMarkHash" ) );
			// The engine says nothing when an actor is sent somewhere that is not there.
			if ( !path.empty() && !paths.contains( path ) )
				faults.push_back( { item.id, "initialPathHash", "starts on a path that is not on the stage" } );
			if ( !mark.empty() && !marks.contains( mark ) )
				faults.push_back( { item.id, "initialMarkHash", "starts for a mark that is not on the stage" } );
			actor->actorId = cast_.actor( item.id );
			actor->initialPathHash = cast_.named.of( path );
			actor->initialMarkHash = cast_.named.of( mark );
			if ( choreo_.spawnActor( *actor ) == kInvalidIndex )
				full( item );
			else
				actors_.push_back( item.id );
		}
		for ( const Item& item : setting.document.items ) {
			if ( item.kind == "people.beat" ) {
				auto beat = made<SyncedBlockingBeatDesc>(
					item, faults, {}, { "releaseSignalHash", "emitOnReadySignalHash", "nextBeatHash", "assignments" } );
				if ( !beat )
					continue;
				beat->name = item.id;
				beat->beatHash = cast_.named.of( item.id );
				beat->releaseSignalHash = cast_.named.of( text( item.values.at( "releaseSignalHash" ) ) );
				beat->emitOnReadySignalHash = cast_.named.of( text( item.values.at( "emitOnReadySignalHash" ) ) );
				beat->nextBeatHash = cast_.named.of( text( item.values.at( "nextBeatHash" ) ) );
				describe::Problems problems;
				uint32_t at = 0;
				for ( const Json& each : item.values.at( "assignments" ).items() ) {
					SyncedBeatAssignment one{};
					Json plain = Json::object();
					for ( const auto& [key, value] : each.members() ) {
						if ( key == "actorId" )
							one.actorId = cast_.actor( text( value ) );
						else if ( key == "markHash" )
							one.markHash = cast_.named.of( text( value ) );
						else if ( key == "nextPathHash" )
							one.nextPathHash = cast_.named.of( text( value ) );
						else if ( key == "nextMarkHash" )
							one.nextMarkHash = cast_.named.of( text( value ) );
						else
							plain.set( key, value );
					}
					const std::string where = "assignments[" + std::to_string( at++ ) + "]";
					describe::write( one, plain, problems, where );
					if ( one.actorId == 0u )
						problems.push_back( { where + ".actorId", "names nobody" } );
					beat->assignments.push_back( one );
				}
				if ( !took( item, problems ) )
					continue;
				if ( choreo_.addSyncedBeat( *beat ) == kInvalidIndex )
					full( item );
			} else if ( item.kind == "people.rule" ) {
				auto rule = made<TriggerRuleDesc>( item, faults, {},
												   { "scopePhaseId", "conditions", "actions", "rearmCondition" } );
				if ( !rule )
					continue;
				rule->name = item.id;
				rule->ruleHash = cast_.named.of( item.id );
				describe::Problems problems;
				if ( const std::string_view phase = text( item.values.at( "scopePhaseId" ) ); !phase.empty() ) {
					bool found = false;
					for ( const auto& [value, name] : peopleEnum( "EncounterPhaseId" )->names ) {
						if ( name == phase ) {
							rule->scopePhaseId = uint32_t( value );
							found = true;
						}
					}
					if ( !found )
						problems.push_back( { "scopePhaseId", "is not a phase the engine has" } );
				}
				// Who a condition's filter lets through is an actor by name, which the engine takes as a number.
				const auto condition = [&]( const Json& given, const std::string& where ) {
					Json entry = given;
					if ( entry.at( "filter" ).at( "entityId" ).isString() ) {
						Json filter = entry.at( "filter" );
						filter.set( "entityId", cast_.actor( entry.at( "filter" ).at( "entityId" ).string() ) );
						entry.set( "filter", std::move( filter ) );
					}
					TriggerCondition out{};
					noted( out, entry, notes_.at( "conditions" ), cast_, problems, where );
					return out;
				};
				uint32_t at = 0;
				Shape rings{ "segments", "first", {} };
				for ( const Json& each : item.values.at( "conditions" ).items() ) {
					rule->conditions.push_back( condition( each, "conditions[" + std::to_string( at++ ) + "]" ) );
					const TriggerCondition& made = rule->conditions.back();
					if ( notes_.at( "conditions" ).at( describe::read( made ).at( "kind" ).string() ).at( "slots" ).has( "volume" ) )
						ring( rings.points, made.volume );
				}
				at = 0;
				for ( const Json& each : item.values.at( "actions" ).items() ) {
					TriggerAction out{};
					noted( out, each, notes_.at( "actions" ), cast_, problems, "actions[" + std::to_string( at++ ) + "]" );
					rule->actions.push_back( out );
				}
				if ( rule->hasRearmCondition )
					rule->rearmCondition = condition( item.values.at( "rearmCondition" ), "rearmCondition" );
				if ( !took( item, problems ) )
					continue;
				const uint32_t index = choreo_.addTrigger( *rule );
				if ( index == kInvalidIndex ) {
					full( item );
					continue;
				}
				rules_.emplace_back( item.id, index );
				if ( !rings.points.empty() )
					record.shape( item.id, std::move( rings ) );
			}
		}
		for ( const Item& item : setting.document.items ) {
			if ( item.kind == "people.formation" ) {
				auto formation = made<FormationGroupDesc>( item, faults, {}, { "leaderActorId", "members" } );
				if ( !formation )
					continue;
				formation->groupId = ++groups_;
				formation->leaderActorId = cast_.actor( text( item.values.at( "leaderActorId" ) ) );
				describe::Problems problems;
				if ( formation->leaderActorId == 0u )
					problems.push_back( { "leaderActorId", "follows nobody yet" } );
				uint32_t at = 0;
				for ( const Json& each : item.values.at( "members" ).items() ) {
					FormationMemberDesc member{};
					Json plain = Json::object();
					for ( const auto& [key, value] : each.members() ) {
						if ( key == "actorId" )
							member.actorId = cast_.actor( text( value ) );
						else
							plain.set( key, value );
					}
					const std::string where = "members[" + std::to_string( at++ ) + "]";
					describe::write( member, plain, problems, where );
					if ( member.actorId == 0u )
						problems.push_back( { where + ".actorId", "names nobody" } );
					formation->members.push_back( member );
				}
				if ( !took( item, problems ) )
					continue;
				if ( choreo_.addFormation( *formation ) == kInvalidIndex )
					full( item );
			} else if ( item.kind == "people.pair" ) {
				auto pair = made<PairedBeatDesc>( item, faults, {},
												  { "actorAId", "actorBId", "coverAllyActorId", "targetMarkHash",
													"offDutyPathHash", "emitOnCompleteSignalHash" } );
				if ( !pair )
					continue;
				pair->name = item.id;
				pair->beatHash = cast_.named.of( item.id );
				pair->actorAId = cast_.actor( text( item.values.at( "actorAId" ) ) );
				pair->actorBId = cast_.actor( text( item.values.at( "actorBId" ) ) );
				pair->coverAllyActorId = cast_.actor( text( item.values.at( "coverAllyActorId" ) ) );
				pair->targetMarkHash = cast_.named.of( text( item.values.at( "targetMarkHash" ) ) );
				pair->offDutyPathHash = cast_.named.of( text( item.values.at( "offDutyPathHash" ) ) );
				pair->emitOnCompleteSignalHash = cast_.named.of( text( item.values.at( "emitOnCompleteSignalHash" ) ) );
				if ( pair->actorAId == 0u || pair->actorBId == 0u ) {
					faults.push_back( { item.id, pair->actorAId == 0u ? "actorAId" : "actorBId", "needs two people" } );
					continue;
				}
				(void)choreo_.addPairedBeat( *pair );
			}
		}
		choreo_.prepareForExecution();
		fired_.assign( rules_.size(), 0u );
		phase_ = choreo_.triggers().currentPhaseId();

		// The engine's own check of what was built: a beat nobody can release, a signal nothing raises.
		const EncounterAuditReport report = auditEncounterChoreography( choreo_ );
		for ( const EncounterAuditIssue& issue : report.issues ) {
			// The engine's check knows only the people. A signal that the lights, the camera or the show wait
			// for is heard, whatever it says.
			if ( issue.kind == AuditIssueKind::OrphanedSignalHash ) {
				const std::string signal = cast_.named.name( issue.subjectHash );
				bool heard = false;
				for ( const Item& item : setting.document.items )
					heard = heard || ( !item.kind.starts_with( "people." ) && says( item.values, signal ) );
				if ( heard )
					continue;
			}
			std::string about;
			for ( const Item& item : setting.document.items )
				if ( item.id == issue.subjectName || people::hashId( item.id ) == issue.subjectHash )
					about = item.id;
			// The engine keeps no names, so what it calls a number is given its name back.
			const std::string named = cast_.named.name( issue.subjectHash );
			faults.push_back( { about, "", about.empty() && issue.subjectHash && named.front() != '#'
											   ? "\"" + named + "\": " + issue.message
											   : issue.message } );
		}
	}

	void step( Frame& frame, Recorder& record ) override {
		using namespace people;
		if ( actors_.empty() && rules_.empty() ) {
			heard_ = frame.heard.size();
			return;
		}
		// What happens on the stage is a signal of the same name to the people on it, and an event of its kind.
		std::vector<uint64_t> kinds;
		std::set<uint64_t> fed;
		for ( ; heard_ < frame.heard.size(); ++heard_ ) {
			const Frame::Event& event = frame.heard[heard_];
			if ( event.from == "people" )
				continue;
			choreo_.emitSignal( event.name );
			fed.insert( cast_.named.of( event.name ) );
			kinds.push_back( people::hashId( event.kind ) );
		}

		EncounterStepInput in{};
		in.firedEventTypeIds = kinds;
		in.musicClockSec = float( frame.seconds );
		const auto f3 = []( V3 v ) { return simd_float3{ float( v.x ), float( v.y ), float( v.z ) }; };
		const simd_float3 forward = f3( frame.cameraForward );
		simd_float3 right = simd_cross( forward, simd_float3{ 0.f, 0.f, 1.f } );
		right = simd_length( right ) > 1.e-4f ? simd_normalize( right ) : simd_float3{ 0.f, -1.f, 0.f };
		const simd_float3 up = simd_cross( right, forward );
		const simd_float3 eye = f3( frame.cameraCm );
		for ( int i = 0; i < 3; ++i ) {
			in.staging.camera.posCm[i] = eye[i];
			in.staging.camera.forwardDir[i] = forward[i];
			in.staging.camera.rightDir[i] = right[i];
			in.staging.camera.upDir[i] = up[i];
		}
		in.staging.camera.valid = !frame.camera.empty();
		in.staging.primaryTargetPosCm = f3( frame.subjectCm );
		// What the camera attends to is somebody the rules can see, unless it is one of the actors already.
		SpatialEntitySnapshot subject{};
		if ( !frame.subject.empty() && cast_.actor( frame.subject ) == 0u ) {
			subject.entityId = kSubject;
			const simd_float3 at = f3( frame.subjectCm );
			for ( int i = 0; i < 3; ++i ) {
				subject.posCm[i] = at[i];
				subject.velCmps[i] = frame.dt > 0.f ? ( at[i] - lastSubject_[i] ) / frame.dt : 0.f;
			}
			lastSubject_ = at;
			in.externalEntities = std::span<const SpatialEntitySnapshot>( &subject, 1 );
		}
		choreo_.step( frame.dt, in );

		for ( const ChoreographyActorState& state : choreo_.pathing().actors() ) {
			const std::string id = cast_.actor( state.actorId );
			if ( id.empty() )
				continue;
			const V3 at{ state.posCm[0], state.posCm[1], state.posCm[2] };
			record.place( id, "positionCm", at );
			frame.places[id] = at;
			recordAll( record, id, state );
			for ( const auto& [name, value] : { std::pair<const char*, uint8_t>{ "mode", state.mode },
												{ "gait", state.gait },
												{ "posture", state.posture },
												{ "gesture", state.gesture } } )
				record.value( id, name, value );
			record.value( id, "point", state.activePathIdx == kInvalidIndex ? 0. : double( state.currentKnotIdx ) + 1. );
		}

		// An arrival the engine gives again in the very next step is the same arrival: it repeats the last one
		// of a walk that is over for as long as the actor stands there.
		std::set<std::tuple<uint32_t, uint64_t, uint32_t>> now;
		for ( const WaypointArrivalEvent& arrival : choreo_.pathing().waypointArrivals() ) {
			const auto key = std::make_tuple( arrival.actorId, arrival.pathHash, arrival.knotIdx );
			now.insert( key );
			if ( !arrived_.contains( key ) )
				record.event( "point", cast_.actor( arrival.actorId ),
							  cast_.named.name( arrival.pathHash ) + " " + std::to_string( arrival.knotIdx + 1u ) );
		}
		for ( const BlockingMarkArrivalEvent& arrival : choreo_.pathing().markArrivals() ) {
			const auto key = std::make_tuple( arrival.actorId, arrival.markHash, kInvalidIndex );
			now.insert( key );
			if ( arrived_.contains( key ) )
				continue;
			const std::string mark = cast_.named.name( arrival.markHash );
			record.event( "arrive", cast_.actor( arrival.actorId ), mark );
			// The show has a name for this and nothing in the engine raises it. The stage does.
			frame.heard.push_back( { "OnNpcBlockingMark", mark, 1., "people" } );
		}
		arrived_ = std::move( now );

		for ( const uint64_t signal : choreo_.stepEmittedSignals() ) {
			if ( fed.contains( signal ) )
				continue;
			const std::string name = cast_.named.name( signal );
			record.event( "signal", name );
			frame.heard.push_back( { "OnNamedEvent", name, 1., "people" } );
		}
		for ( const ChoreographyCueEvent& cue : choreo_.stepEmittedCues() ) {
			const std::string name = cast_.named.name( cue.cueHash );
			record.event( "cue", name );
			frame.heard.push_back( { "OnNamedEvent", name, cue.param0, "people" } );
		}
		const auto& states = choreo_.triggers().ruleStates();
		for ( size_t i = 0; i < rules_.size(); ++i ) {
			const uint32_t count = rules_[i].second < states.size() ? states[rules_[i].second].fireCount : 0u;
			if ( count > fired_[i] )
				record.event( "rule", rules_[i].first );
			fired_[i] = count;
		}
		if ( const uint32_t phase = choreo_.triggers().currentPhaseId(); phase != phase_ ) {
			std::string name = std::to_string( phase );
			for ( const auto& [value, text] : peopleEnum( "EncounterPhaseId" )->names )
				if ( uint32_t( value ) == phase )
					name = std::string( text );
			record.event( "phase", "", name );
			phase_ = phase;
		}
	}

private:
	// The edge of one of the engine's volumes on the level of its middle, found by asking the engine what is
	// inside: outwards from the middle in every direction until it says no.
	static void ring( std::vector<V3>& out, const people::SpatialVolume& volume ) {
		const simd_float3 middle{ volume.centerCm[0], volume.centerCm[1], volume.centerCm[2] };
		static constexpr int around = 72;
		std::vector<V3> edge;
		for ( int i = 0; i < around; ++i ) {
			const float turn = 6.2831853f * float( i ) / float( around );
			const simd_float3 way{ std::cos( turn ), std::sin( turn ), 0.f };
			float inside = 0.f, outside = 0.f;
			if ( volume.containsPoint( middle + way * 1.f ) ) {
				outside = 2.f;
				while ( outside < 1.e6f && volume.containsPoint( middle + way * outside ) )
					outside *= 2.f;
				inside = outside * 0.5f;
				for ( int step = 0; step < 24; ++step ) {
					const float half = ( inside + outside ) * 0.5f;
					( volume.containsPoint( middle + way * half ) ? inside : outside ) = half;
				}
			}
			edge.push_back( v3( middle + way * inside ) );
		}
		for ( int i = 0; i < around; ++i ) {
			out.push_back( edge[size_t( i )] );
			out.push_back( edge[size_t( ( i + 1 ) % around )] );
		}
	}

	// Whether a value holds this text anywhere in it.
	[[nodiscard]] static bool says( const Json& value, std::string_view text ) {
		if ( value.isString() )
			return value.string() == text;
		if ( value.isArray() ) {
			for ( const Json& each : value.items() )
				if ( says( each, text ) )
					return true;
		} else if ( value.isObject() ) {
			for ( const auto& [key, each] : value.members() )
				if ( says( each, text ) )
					return true;
		}
		return false;
	}

	static constexpr uint32_t kSubject = 0x7FFFFFFFu;

	Json notes_;
	people::EncounterChoreographer choreo_;
	Cast cast_;
	std::vector<std::string> actors_;
	std::vector<std::pair<std::string, uint32_t>> rules_;
	std::vector<uint32_t> fired_;
	std::set<std::tuple<uint32_t, uint64_t, uint32_t>> arrived_;
	simd_float3 lastSubject_{ 0.f, 0.f, 0.f };
	uint32_t groups_ = 0;
	uint32_t phase_ = 0;
	size_t heard_ = 0;
};

} // namespace orra::stage
