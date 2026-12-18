#pragma once

// Fields on a stage: the engine's physical field bus, fed by hand and read.
//
// The bus has six ports, each answering one question about a place: how the air moves there, how wet the
// surface is, how warm it is, what the ground is made of, where the ground is, and what light there is.
// Systems that know nothing of one another feed a port and read it. On a stage a person does the same:
//
//   a source     one of the bus's own sample records, held over a region between two times of the shot. It
//                is read by the systems that sample that port and changes nothing else: it moves no body
//                and wets no cloth.
//   a deposit    one of the two events the bus carries, pushed in the frame of its moment.
//   an impulse   the other.
//   a probe      a place where every port is asked in every frame, so that what the bus knows there is a
//                set of values over the shot like any other.
//
// Any one number of a port that answers by place can also be asked for as a layer: a grid over the ground,
// sampled through the shot, for a picture of the field.
//
// Nothing here knows what a sample holds. The records are the engine's, described by the compiler, and a
// member added to one arrives in the forms, on the timeline and among the layers with the next build. What
// is written here by hand is what the engine does not say of its own records: which call asks which port,
// which whole number stands for a name of which enumeration, and where an event keeps its place.

#include "Show.hpp"
#include "Stage.hpp"
#include "World.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace orra::stage {

// --- Units -------------------------------------------------------------------------------------------

// A quantity's unit, read from the end of its name, which is where the engine writes it: temperatureK,
// overpressurePa, rainRateMmHr. This list is the whole rule and the only place it is kept: what a layer is
// measured in and what a member of a port is listed with both come from it. A name that ends in none of
// these says no unit, and none is made up for it: the three parts of an air speed are velX, velY and velZ,
// and nothing in those names says metres a second.
struct Measure {
	// The name with the unit taken off, and the unit as it is written beside a number. A share of a whole is
	// written 0..1, as the engine's guides write it.
	std::string_view stem, unit;
};

[[nodiscard]] constexpr Measure measureOf( std::string_view name ) noexcept {
	using Ending = std::pair<std::string_view, std::string_view>;
	// The longer endings first, so that no name is read by the last letter of a longer unit.
	constexpr Ending endings[] = {
		{ "Log10M2", "log10 m²" }, { "Kelvin", "K" }, { "KgM3", "kg/m³" }, { "MmHr", "mm/hr" }, { "Frac", "0..1" },
		{ "PerS", "1/s" },		   { "Wm2", "W/m²" }, { "Mps", "m/s" },		{ "Lux", "lx" },	{ "Deg", "°" },
		{ "Sec", "s" },			   { "Pa", "Pa" },	  { "Mm", "mm" },		{ "Cm", "cm" },		{ "Um", "µm" },
		{ "Ml", "ml" },			   { "01", "0..1" },  { "K", "K" },			{ "C", "°C" },		{ "M", "m" },
	};
	for ( const Ending& ending : endings ) {
		if ( name.size() <= ending.first.size() || !name.ends_with( ending.first ) )
			continue;
		// The ending is a word of its own: what comes before it is the last letter of another word.
		const char before = name[name.size() - ending.first.size() - 1];
		if ( ( before >= 'a' && before <= 'z' ) || ( before >= '0' && before <= '9' ) )
			return { name.substr( 0, name.size() - ending.first.size() ), ending.second };
	}
	return { name, {} };
}

// --- What the bus says of a place --------------------------------------------------------------------

// Everything the bus says of one place in one frame: each port's own record under the bus's own name for the
// port, and the read-outs the bus makes from them, each under the name of the call that makes it.
struct FieldReading {
	bus::VelocityPressureSample velocityPressure{};
	bus::SurfaceLiquidSample surfaceLiquid{};
	bus::ThermalSample thermalPhase{};
	bus::PorousSubstrateSample porousSubstrate{};
	bus::SdfSampleResult geometrySdf{};
	bus::SpectralIlluminantSample spectralIlluminants{};
	// How well a surface grips as the bus makes it from the wet on it, and how strongly wet grains hold
	// together, in pascals.
	float effectiveFootingFriction = 0.f;
	float capillaryCohesionPa = 0.f;
	bus::AcousticWetFoleyBlend acousticWetFoley{};
	bus::SensoryTrailEmission sensoryTrail{};
};

// The bus's ports, each shown to `visit` with where a reading keeps its answer. This is the one list of
// ports on a stage. What a probe reads, what can be a layer and what a source can feed all come from it, in
// this order, and a port the engine gains is one line here.
template <class Bus, class Visit> void eachPort( Bus& fields, Visit&& visit ) {
	visit( &FieldReading::velocityPressure, fields.velocityPressure() );
	visit( &FieldReading::surfaceLiquid, fields.surfaceLiquid() );
	visit( &FieldReading::thermalPhase, fields.thermalPhase() );
	visit( &FieldReading::porousSubstrate, fields.porousSubstrate() );
	visit( &FieldReading::geometrySdf, fields.geometrySdf() );
	visit( &FieldReading::spectralIlluminants, fields.spectralIlluminants() );
}

// What each port answers, by its own call.
[[nodiscard]] inline bus::VelocityPressureSample sampled( const bus::VelocityAndPressurePort& port,
														 simd_float3 atM ) noexcept {
	return port.sampleVelocityPressure( atM );
}
[[nodiscard]] inline bus::SurfaceLiquidSample sampled( const bus::SurfaceDepositAndLiquidPort& port,
													   simd_float3 atM ) noexcept {
	return port.sampleSurfaceLiquid( atM );
}
[[nodiscard]] inline bus::ThermalSample sampled( const bus::ThermalAndPhasePort& port, simd_float3 atM ) noexcept {
	return port.sampleThermal( atM );
}
[[nodiscard]] inline bus::PorousSubstrateSample sampled( const bus::PorousSubstratePort& port,
														 simd_float3 atM ) noexcept {
	return port.samplePorousSubstrate( atM );
}
[[nodiscard]] inline bus::SdfSampleResult sampled( const bus::UnifiedGeometryAndSdfPort& port,
												   simd_float3 atM ) noexcept {
	return port.sampleSignedDistanceDetailed( atM );
}
// The lights are a list and not a field. The one that leads is the same wherever it is asked about, so it is
// asked about with no place.
[[nodiscard]] inline bus::SpectralIlluminantSample sampled( const bus::SpectralIlluminantPort& port ) noexcept {
	return port.dominantIlluminant();
}

// Whether what a port answers depends on the place. A layer of something that is the same everywhere would
// be a picture of nothing.
template <class Port>
inline constexpr bool answersByPlace = requires( const Port& port, simd_float3 atM ) { sampled( port, atM ); };

// Whether a port takes a producer of its own sample record, which is what a source is.
template <class Port>
concept Fed = requires( Port& port, typename Port::SampleFn producer ) {
	port.registerProducer( producer, static_cast<void*>( nullptr ) );
};

template <class Slot, class Port> void ask( Slot& slot, const Port& port, simd_float3 atM ) noexcept {
	if constexpr ( answersByPlace<Port> )
		slot = sampled( port, atM );
	else
		slot = sampled( port );
}

// The name a reading keeps a port's record under, as the compiler spells the member, found by where the
// member lies in the reading.
template <class Member> [[nodiscard]] std::string nameOf( Member FieldReading::* into ) {
	static const FieldReading none{};
	const auto offset = size_t( reinterpret_cast<const std::byte*>( &( none.*into ) ) -
								reinterpret_cast<const std::byte*>( &none ) );
	for ( const describe::Field& field : describe::typeOf<FieldReading>()->fields ) {
		if ( field.offset >= offset && field.offset < offset + sizeof( Member ) )
			return field.name.substr( 0, field.name.find( '.' ) );
	}
	return {};
}

// A port as the list above shows it, for what is decided while a stage is performed and not while the host
// is compiled.
struct PortSeen {
	// The bus's name for the port, and the engine's for the record it answers with.
	std::string name, record;
	bool placed = false, fed = false;
	// Whether it is the port that says where the ground is.
	bool ground = false;
};

[[nodiscard]] inline const std::vector<PortSeen>& ports() {
	static const std::vector<PortSeen> seen = [] {
		std::vector<PortSeen> out;
		const bus::PhysicalFieldBus none{};
		eachPort( none, [&]( auto into, const auto& port ) {
			using Port = std::remove_cvref_t<decltype( port )>;
			using Sample = std::remove_cvref_t<decltype( std::declval<FieldReading&>().*into )>;
			out.push_back( { nameOf( into ), describe::typeOf<Sample>()->name, answersByPlace<Port>, Fed<Port>,
							 std::is_same_v<Sample, bus::SdfSampleResult> } );
		} );
		return out;
	}();
	return seen;
}

// Asks one port, by its place in the list, and leaves the rest of the reading as it was.
inline void askPort( const bus::PhysicalFieldBus& fields, size_t index, simd_float3 atM,
					 FieldReading& out ) noexcept {
	size_t at = 0;
	eachPort( fields, [&]( auto into, const auto& port ) {
		if ( at++ == index )
			ask( out.*into, port, atM );
	} );
}

// Asks every port, and the bus for what it makes of them.
[[nodiscard]] inline FieldReading readAt( const bus::PhysicalFieldBus& fields, simd_float3 atM, float baseFriction,
										  float grainRadiusM ) noexcept {
	FieldReading out;
	eachPort( fields, [&]( auto into, const auto& port ) { ask( out.*into, port, atM ); } );
	out.effectiveFootingFriction = fields.sampleEffectiveFootingFriction( baseFriction, atM );
	out.capillaryCohesionPa = fields.sampleCapillaryCohesion( atM, grainRadiusM );
	out.acousticWetFoley = fields.sampleAcousticWetFoley( atM );
	out.sensoryTrail = fields.sampleSensoryTrail( atM );
	return out;
}

// One number of a port's record that can be asked for by name: a quantity, a switch, or one part of a
// vector, which goes by .x, .y, .z or .w as it does wherever a struct is recorded whole.
struct Quantity {
	std::string name;
	const describe::Field* field = nullptr;
	uint32_t part = 0;
};

[[nodiscard]] inline std::vector<Quantity> quantitiesOf( std::string_view port ) {
	static constexpr std::string_view parts[] = { ".x", ".y", ".z", ".w" };
	std::vector<Quantity> out;
	const std::string lead = std::string( port ) + ".";
	for ( const describe::Field& field : describe::typeOf<FieldReading>()->fields ) {
		if ( field.hidden || !field.name.starts_with( lead ) )
			continue;
		const std::string name = field.name.substr( lead.size() );
		if ( field.kind == describe::Kind::Real || field.kind == describe::Kind::Flag ) {
			out.push_back( { name, &field, 0u } );
		} else if ( field.kind == describe::Kind::Vector ) {
			for ( uint32_t part = 0; part < field.count && part < 4u; ++part )
				out.push_back( { name + std::string( parts[part] ), &field, part } );
		}
	}
	return out;
}

[[nodiscard]] inline double valueOf( const FieldReading& reading, const Quantity& quantity ) noexcept {
	const std::byte* at = reinterpret_cast<const std::byte*>( &reading ) + quantity.field->offset;
	if ( quantity.field->kind == describe::Kind::Flag )
		return *reinterpret_cast<const uint8_t*>( at ) ? 1. : 0.;
	if ( quantity.field->kind == describe::Kind::Vector )
		return describe::detail::realAt( at + quantity.part * 4u, 4 );
	return describe::detail::realAt( at, quantity.field->size );
}

// recordAll keeps the numbers of a struct that are quantities. A probe also keeps the ones that count or
// name, as the numbers the engine holds: which liquid, which flags.
template <class T> void recordWholes( Recorder& record, const std::string& thing, const T& value ) {
	const auto type = describe::typeOf<T>();
	const auto* bytes = reinterpret_cast<const std::byte*>( &value );
	for ( const describe::Field& field : type->fields ) {
		if ( !field.hidden && field.kind == describe::Kind::Whole )
			record.value( thing, field.name, double( describe::detail::wholeAt( field, bytes + field.offset ) ) );
	}
}

// --- Numbers that stand for names --------------------------------------------------------------------

// The engine keeps a liquid's species, where a deposit came from and every set of flags as a plain whole
// number, and has an enumeration that names what the number may be. A person is offered the names. The
// compiler spells them, as it does every enumerator a stage shows: for a number that is one of several, the
// way Describe.hpp lists any enumeration, and for a number that holds a bit for each of several, bit by bit,
// since the names of bits lie too far apart to be found by counting up.
struct Names {
	// The engine's name for the enumeration.
	std::string type;
	std::vector<std::pair<uint32_t, std::string>> names;
	// Whether each name is a bit, and any of them may be set at once.
	bool bits = false;
};

namespace detail {

template <class E, size_t... Bit>
[[nodiscard]] constexpr std::array<std::string_view, sizeof...( Bit )>
bitsSpelled( std::index_sequence<Bit...> ) noexcept {
	return { describe::detail::spelled<static_cast<E>( uint64_t( 1 ) << Bit )>()... };
}

[[nodiscard]] inline std::string namesListed( const Names& names ) {
	std::string out;
	for ( const auto& [number, name] : names.names )
		out += ( out.empty() ? "" : ", " ) + name;
	return out;
}

} // namespace detail

template <class E> [[nodiscard]] Names oneOf() {
	const describe::Choices& choices = describe::choices<E>();
	Names out;
	out.type = choices.type;
	for ( const auto& [number, name] : choices.names )
		out.names.emplace_back( uint32_t( number ), std::string( name ) );
	return out;
}

template <class E> [[nodiscard]] Names anyOf() {
	static constexpr auto spelled =
		detail::bitsSpelled<E>( std::make_index_sequence<sizeof( std::underlying_type_t<E> ) * 8u>{} );
	Names out;
	out.type = std::string( describe::detail::unqualified( describe::detail::spelledType<E>() ) );
	out.bits = true;
	for ( size_t bit = 0; bit < spelled.size(); ++bit ) {
		if ( !spelled[bit].empty() )
			out.names.emplace_back( uint32_t( 1 ) << bit, std::string( spelled[bit] ) );
	}
	return out;
}

// How such a number is offered: one name of a list, or a switch for each bit.
[[nodiscard]] inline Json ruleOf( const Names& names, uint32_t usual ) {
	if ( names.bits ) {
		Json switches = Json::object();
		for ( const auto& [bit, name] : names.names )
			switches.set( name, Json::object().set( "type", "boolean" ).set( "default", ( usual & bit ) != 0u ) );
		return Json::object()
			.set( "type", "object" )
			.set( "properties", std::move( switches ) )
			.set( "additionalProperties", false )
			.set( "x-enum", names.type );
	}
	Json list = Json::array();
	std::string now;
	for ( const auto& [number, name] : names.names ) {
		list.push( name );
		if ( number == usual )
			now = name;
	}
	return Json::object()
		.set( "type", "string" )
		.set( "enum", std::move( list ) )
		.set( "default", now )
		.set( "x-enum", names.type );
}

// The number a person's choice stands for. A name the engine does not have is said, with the ones it has.
[[nodiscard]] inline std::optional<uint32_t> chosen( const Names& names, const Json& value, uint32_t usual,
													 describe::Problems& problems, const std::string& path ) {
	if ( names.bits ) {
		if ( !value.isObject() ) {
			problems.push_back( { path, "is a switch for each of " + detail::namesListed( names ) } );
			return std::nullopt;
		}
		uint32_t out = usual;
		bool refused = false;
		for ( const auto& [key, on] : value.members() ) {
			const auto found = std::find_if( names.names.begin(), names.names.end(),
											 [&]( const auto& each ) { return each.second == key; } );
			if ( found == names.names.end() || !on.isBool() ) {
				problems.push_back( { path + "." + key, found == names.names.end()
															? "is none of " + detail::namesListed( names )
															: std::string( "is a switch: true or false" ) } );
				refused = true;
				continue;
			}
			out = on.boolean() ? ( out | found->first ) : ( out & ~found->first );
		}
		return refused ? std::nullopt : std::optional<uint32_t>( out );
	}
	if ( value.isString() ) {
		for ( const auto& [number, name] : names.names ) {
			if ( name == value.string() )
				return number;
		}
	} else if ( value.isWhole() && value.integer() >= 0 &&
				value.integer() <= int64_t( std::numeric_limits<uint32_t>::max() ) ) {
		// A number is taken as it is: the engine has more of them than it has names, such as a liquid of a
		// game's own.
		return uint32_t( value.integer() );
	}
	problems.push_back( { path, "is one of " + detail::namesListed( names ) } );
	return std::nullopt;
}

// What the compiler cannot say of a record: that one of its whole numbers stands for a name.
struct Note {
	std::string member;
	Names names;
};

template <class Record> [[nodiscard]] std::vector<Note> notesOn( const Record* ) {
	return {};
}
[[nodiscard]] inline std::vector<Note> notesOn( const bus::VelocityPressureSample* ) {
	return { { "mediumFlags", anyOf<bus::MediumFlags>() } };
}
[[nodiscard]] inline std::vector<Note> notesOn( const bus::SurfaceLiquidSample* ) {
	return { { "primarySpeciesId", oneOf<bus::LiquidSpeciesId>() },
			 { "secondarySpeciesId", oneOf<bus::LiquidSpeciesId>() },
			 { "surfaceFlags", anyOf<bus::SurfaceLiquidFlags>() } };
}
[[nodiscard]] inline std::vector<Note> notesOn( const bus::ThermalSample* ) {
	return { { "thermalFlags", anyOf<bus::ThermalFlags>() } };
}

// An event keeps several such numbers packed into one. Each is offered under the name the engine's own
// packing gives it, and the engine's own packing puts them together.
template <class Event> struct Packing;

template <> struct Packing<bus::SurfaceDepositEventGpu> {
	static constexpr std::string_view role = "deposit";
	static constexpr std::string_view member = "speciesAndFlags";
	[[nodiscard]] static std::vector<Note> parts() {
		return { { "speciesId", oneOf<bus::LiquidSpeciesId>() },
				 { "sourceKind", oneOf<bus::SurfaceDepositSourceKind>() },
				 { "flags", anyOf<bus::SurfaceDepositFlags>() } };
	}
	[[nodiscard]] static std::vector<uint32_t> unpacked( const bus::SurfaceDepositEventGpu& event ) {
		return { bus::unpackDepositSpeciesId( event.speciesAndFlags ),
				 bus::unpackDepositSourceKind( event.speciesAndFlags ),
				 bus::unpackDepositFlags( event.speciesAndFlags ) };
	}
	static void pack( bus::SurfaceDepositEventGpu& event, const std::vector<uint32_t>& part ) noexcept {
		event.speciesAndFlags = bus::packSurfaceDepositMeta( part[0], part[1], part[2] );
	}
	[[nodiscard]] static bool push( bus::PhysicalFieldBus& fields, const bus::SurfaceDepositEventGpu& event ) noexcept {
		return fields.surfaceLiquid().pushSurfaceDeposit( event );
	}
};

template <> struct Packing<bus::PressureImpulseEventGpu> {
	static constexpr std::string_view role = "impulse";
	static constexpr std::string_view member = "sourceAndFlags";
	[[nodiscard]] static std::vector<Note> parts() {
		return { { "sourceKind", oneOf<bus::PressureImpulseSourceKind>() },
				 { "flags", anyOf<bus::PressureImpulseFlags>() } };
	}
	[[nodiscard]] static std::vector<uint32_t> unpacked( const bus::PressureImpulseEventGpu& event ) {
		return { bus::unpackPressureSourceKind( event.sourceAndFlags ),
				 bus::unpackPressureFlags( event.sourceAndFlags ) };
	}
	static void pack( bus::PressureImpulseEventGpu& event, const std::vector<uint32_t>& part ) noexcept {
		event.sourceAndFlags = bus::packPressureImpulseMeta( part[0], part[1] );
	}
	[[nodiscard]] static bool push( bus::PhysicalFieldBus& fields, const bus::PressureImpulseEventGpu& event ) noexcept {
		return fields.velocityPressure().pushPressureImpulse( event );
	}
};

// A value under a dotted name, however deep.
[[nodiscard]] inline const Json& valueAt( const Json& values, std::string_view name ) noexcept {
	const size_t dot = name.find( '.' );
	const Json& head = values.at( name.substr( 0, dot ) );
	return dot == std::string_view::npos ? head : valueAt( head, name.substr( dot + 1 ) );
}

// The same values with the one under a dotted name changed, or taken out when it is given as nothing.
[[nodiscard]] inline Json replaced( const Json& values, std::string_view name, Json value ) {
	const size_t dot = name.find( '.' );
	const std::string head( name.substr( 0, dot ) );
	if ( dot == std::string_view::npos ) {
		if ( value.isNull() )
			return detail::without( values, head );
		Json out = values;
		out.set( head, std::move( value ) );
		return out;
	}
	// What is not a set of named values is left as it is, for whoever reads it to refuse.
	if ( !values.at( head ).isObject() )
		return values;
	Json out = values;
	out.set( head, replaced( values.at( head ), name.substr( dot + 1 ), std::move( value ) ) );
	return out;
}

// --- The kinds ---------------------------------------------------------------------------------------

// The longest a shot can be, which is how long a source lasts that is not told when to end.
inline constexpr float longestShotSec = 3600.f;

// One of the bus's sample records held over a region between two times of the shot.
template <class Sample> struct FieldSource {
	simd_float3 centerCm{ 0.f, 0.f, 0.f };
	// All of it is felt this far from the centre.
	float radiusCm = 200.f;
	// And none of it this much farther out: the soft edge between.
	float featherCm = 100.f;
	float fromSec = 0.f;
	float untilSec = longestShotSec;
	Sample sample{};
};

// One of the bus's two events at a place and a moment.
template <class Event> struct FieldMoment {
	simd_float3 atCm{ 0.f, 0.f, 0.f };
	float atSec = 0.f;
	Event event{};
};

// A place where everything the bus knows is read in every frame.
struct FieldProbe {
	simd_float3 atCm{ 0.f, 0.f, 0.f };
	// What the footing is a share of: how well the surface grips when it is dry. At one, the read-out is the
	// share itself.
	float baseFriction = 1.f;
	// The grain the bus is asked about for how wet grains hold together, in metres as the bus takes it:
	// medium sand, a quarter to half a millimetre across.
	float grainRadiusM = 0.00018f;
};

namespace detail {

inline void memberLost( Kind& kind, std::string_view record, std::string_view member ) {
	if ( kind.fault.empty() )
		kind.fault = std::string( record ) + " has no " + std::string( member ) + " any more";
}

// Offers each noted number of the record kept under `under` by its names.
template <class Record> void offerNames( Kind& kind, const std::string& under, const Record& usual ) {
	const auto type = describe::typeOf<Record>();
	for ( const Note& note : notesOn( &usual ) ) {
		const describe::Field* field = type->find( note.member );
		const bool whole = field && field->kind == describe::Kind::Whole;
		const bool found = whole && edit( kind.rules, under + "." + note.member, [&]( Json was ) {
			const std::byte* at = reinterpret_cast<const std::byte*>( &usual ) + field->offset;
			return ruleOf( note.names, uint32_t( describe::detail::wholeAt( *field, at ) ) )
				.set( "x-type", was.at( "x-type" ) );
		} );
		if ( !found )
			memberLost( kind, type->name, note.member );
	}
}

// Offers what an event's packed number holds in place of the number.
template <class Event> void offerUnpacked( Kind& kind, const std::string& under, const Event& usual ) {
	const std::vector<Note> parts = Packing<Event>::parts();
	const std::vector<uint32_t> numbers = Packing<Event>::unpacked( usual );
	const bool found = edit( kind.rules, under, [&]( Json group ) {
		Json properties = without( group.at( "properties" ), Packing<Event>::member );
		for ( size_t i = 0; i < parts.size(); ++i )
			properties.set( parts[i].member, ruleOf( parts[i].names, numbers[i] ) );
		return group.set( "properties", std::move( properties ) );
	} );
	if ( !found || !describe::typeOf<Event>()->find( Packing<Event>::member ) )
		memberLost( kind, describe::typeOf<Event>()->name, Packing<Event>::member );
}

} // namespace detail

// --- What is put in the world ------------------------------------------------------------------------

class Fields final : public System {
public:
	// The kinds, and what can be asked for as a layer: every number of every port that answers by place,
	// with the unit its name ends in.
	static void describe( std::vector<Kind>& kinds, Json& layers ) {
		const bus::PhysicalFieldBus none{};
		eachPort( none, [&]( auto into, const auto& port ) {
			using Port = std::remove_cvref_t<decltype( port )>;
			using Sample = std::remove_cvref_t<decltype( std::declval<FieldReading&>().*into )>;
			const std::string name = nameOf( into );
			if constexpr ( Fed<Port> ) {
				Kind kind = Kind::of<FieldSource<Sample>>( "fields", name );
				// The engine's name for what is held, and not the host's for what holds it.
				kind.type = describe::typeOf<Sample>()->name;
				detail::offerNames( kind, "sample", Sample{} );
				kind.rules.set( "description",
								"Held over its region between its two times. It is read by the systems that sample "
								"this port of the field bus and by nothing else: it moves no body, cloth or "
								"character, and no solver takes it in." );
				const auto [sort, tone] = lookOf( name );
				kinds.push_back( kind.place( "centerCm" )
									 .reach( "radiusCm" )
									 .reach( "featherCm", { .past = "radiusCm" } )
									 .looks( sort, tone )
									 .time( "fromSec" )
									 .time( "untilSec" )
									 .first( { "sample", "radiusCm", "featherCm", "fromSec", "untilSec" } ) );
			}
		} );
		kinds.push_back( moment<bus::SurfaceDepositEventGpu>(
			"Pushed on the field bus in the frame of its moment and kept for that frame. It reaches the systems "
			"that drain deposits and no others, and wets nothing by itself." ) );
		kinds.push_back( moment<bus::PressureImpulseEventGpu>(
			"Pushed on the field bus in the frame of its moment and kept for that frame. It reaches the systems "
			"that drain impulses and no others, and moves nothing by itself." ) );
		Kind probe = Kind::of<FieldProbe>( "fields", "probe" );
		probe.rules.set( "description", "Asks every port of the field bus at its place in every frame, and the bus "
										"for what it makes of the wet there. A port that nothing feeds answers "
										"with the engine's usual values." );
		kinds.push_back( probe.place( "atCm" ).looks( "signal", "third" ).first( { "baseFriction", "grainRadiusM" } ) );

		for ( const PortSeen& port : ports() ) {
			if ( !port.placed )
				continue;
			Json members = Json::array();
			for ( const Quantity& quantity : quantitiesOf( port.name ) ) {
				const Measure measure = measureOf( quantity.name );
				members.push( Json::object()
								  .set( "name", quantity.name )
								  .set( "stem", measure.stem )
								  .set( "unit", measure.unit ) );
			}
			layers.push( Json::object()
							 .set( "port", port.name )
							 .set( "record", port.record )
							 .set( "members", std::move( members ) ) );
		}
	}

	void build( Setting& setting, Recorder& record ) override {
		// The two events of the bus, as the timeline words them. What is on the bus is told to whoever drains it.
		record.says( std::string( Packing<bus::SurfaceDepositEventGpu>::role ), "put liquid on the bus", "tell" );
		record.says( std::string( Packing<bus::PressureImpulseEventGpu>::role ), "put an impulse on the bus", "tell" );
		if ( !setting.world )
			return;
		eachPort( setting.world->fields(), [&]( auto into, auto& port ) {
			using Port = std::remove_cvref_t<decltype( port )>;
			using Sample = std::remove_cvref_t<decltype( std::declval<FieldReading&>().*into )>;
			const std::string kind = "fields." + nameOf( into );
			if constexpr ( Fed<Port> ) {
				for ( const Item& item : setting.document.items ) {
					if ( item.kind == kind )
						hold<Sample>( item, port, setting, record );
				}
			}
		} );
		for ( const Item& item : setting.document.items ) {
			if ( item.kind == kindOf<bus::SurfaceDepositEventGpu>() )
				set<bus::SurfaceDepositEventGpu>( item, setting );
			else if ( item.kind == kindOf<bus::PressureImpulseEventGpu>() )
				set<bus::PressureImpulseEventGpu>( item, setting );
		}
	}

	void step( Frame& frame, Recorder& record ) override {
		// Whoever samples a port in this frame finds the sources as they are at this moment of the shot. The
		// records keep their times as floats, so the moment is taken as one: a tenth of a second is a hair more
		// as a float, and what is set for it would otherwise come a frame late.
		now_ = float( frame.seconds );
		for ( const auto& held : held_ )
			record.value( held->id, "weight", held->lasts( now_ ) ? 1. : 0. );
		if ( !frame.world )
			return;
		// An event is pushed in the first frame that is not before its moment, and the bus keeps it until the
		// next frame begins: the systems that step after this one find it there.
		for ( Moment& moment : moments_ ) {
			if ( moment.done || now_ < moment.atSec )
				continue;
			moment.done = true;
			if ( moment.push( frame.world->fields() ) )
				record.event( moment.role, moment.id );
			else
				moment.refused = true;
		}
	}

	void finish( Faults& faults, Recorder& ) override {
		for ( const Moment& moment : moments_ ) {
			if ( moment.refused )
				faults.push_back( { moment.id, "", "the field bus would not take it: its ring was full or is "
												   "switched off in the engine's settings" } );
			else if ( !moment.done )
				faults.push_back( { moment.id, "atSec", "is after the shot ends, so it never happens" } );
		}
	}

	// Shows `take` how far each source reaches on the ground, in centimetres: where its centre is, and how
	// far from it anything of it is felt.
	template <class Take> void reach( Take&& take ) const {
		for ( const auto& held : held_ ) {
			const simd_float3 centre = inCentimetres( held->centreM );
			take( double( centre.x ), double( centre.y ), double( inCentimetres( held->radiusM + held->featherM ) ) );
		}
	}

private:
	// A source as the bus asks it: how much of it there is at a place, now.
	struct Held {
		std::string id;
		simd_float3 centreM{ 0.f, 0.f, 0.f };
		float radiusM = 0.f, featherM = 0.f;
		float fromSec = 0.f, untilSec = 0.f;
		const float* now = nullptr;

		virtual ~Held() = default;

		[[nodiscard]] bool lasts( float seconds ) const noexcept { return seconds >= fromSec && seconds <= untilSec; }
		// All of it within its radius, none beyond its soft edge, and none outside its times.
		[[nodiscard]] float share( simd_float3 atM ) const noexcept {
			if ( !lasts( *now ) )
				return 0.f;
			const float beyond = simd_distance( atM, centreM ) - radiusM;
			if ( beyond <= 0.f )
				return 1.f;
			if ( beyond >= featherM )
				return 0.f;
			const float in = 1.f - beyond / featherM;
			return in * in * ( 3.f - 2.f * in );
		}
	};

	template <class Sample> struct HeldSample final : Held {
		Sample asked{}, usual{};
		// Where each quantity of the record lies, and how wide it is: found once, so that answering the bus
		// asks for no memory.
		std::vector<std::pair<uint32_t, uint32_t>> quantities;

		// What the bus calls for every place anybody samples. Across the soft edge every quantity goes from
		// what the engine makes it when nothing is said to what was asked for. What is not a quantity, such as
		// which liquid, holds wherever any of the source is felt.
		static bool answer( void* context, simd_float3 atM, Sample& out ) noexcept {
			const auto& held = *static_cast<const HeldSample*>( context );
			const float share = held.share( atM );
			if ( share <= 0.f )
				return false;
			out = held.asked;
			if ( share < 1.f ) {
				auto* into = reinterpret_cast<std::byte*>( &out );
				const auto* usual = reinterpret_cast<const std::byte*>( &held.usual );
				const auto* asked = reinterpret_cast<const std::byte*>( &held.asked );
				for ( const auto& [offset, size] : held.quantities ) {
					const double from = describe::detail::realAt( usual + offset, size );
					const double to = describe::detail::realAt( asked + offset, size );
					describe::detail::setReal( into + offset, size, from + ( to - from ) * double( share ) );
				}
			}
			return true;
		}
	};

	struct Moment {
		std::string id, role;
		float atSec = 0.f;
		std::function<bool( bus::PhysicalFieldBus& )> push;
		bool done = false, refused = false;
	};

	// What holds a port's sample over a region is, to whoever looks at the picture, some weather, some water, a
	// part of the world, or the ground itself.
	[[nodiscard]] static std::pair<std::string_view, std::string_view> lookOf( std::string_view port ) noexcept {
		if ( port == "velocityPressure" )
			return { "weather", "first" };
		if ( port == "surfaceLiquid" )
			return { "water", "first" };
		if ( port == "porousSubstrate" )
			return { "ground", "second" };
		return { "region", "fourth" };
	}

	template <class Event> [[nodiscard]] static std::string kindOf() {
		return "fields." + std::string( Packing<Event>::role );
	}

	template <class Event> [[nodiscard]] static Kind moment( const char* description ) {
		Kind kind = Kind::of<FieldMoment<Event>>( "fields", std::string( Packing<Event>::role ) );
		kind.type = describe::typeOf<Event>()->name;
		detail::offerUnpacked( kind, "event", Event{} );
		kind.rules.set( "description", description );
		// Where it is in the world is the place a person gives it, which the host writes into the record in
		// the bus's metres.
		return kind.own( "event.worldX" )
			.own( "event.worldY" )
			.own( "event.worldZ" )
			.place( "atCm" )
			.looks( "moment", kind.role == Packing<bus::PressureImpulseEventGpu>::role ? "fourth" : "first" )
			.time( "atSec" )
			.first( { "atSec", "event" } );
	}

	template <class Sample, class Port>
	void hold( const Item& item, Port& port, Setting& setting, Recorder& record ) {
		// The numbers a person gave by name go to the engine as the numbers they stand for.
		Item plain = item;
		describe::Problems problems;
		const Sample usual{};
		const auto type = describe::typeOf<Sample>();
		for ( const Note& note : notesOn( &usual ) ) {
			const std::string path = "sample." + note.member;
			const Json& said = valueAt( item.values, path );
			const describe::Field* field = type->find( note.member );
			if ( said.isNull() || !field )
				continue;
			const std::byte* at = reinterpret_cast<const std::byte*>( &usual ) + field->offset;
			const auto number =
				chosen( note.names, said, uint32_t( describe::detail::wholeAt( *field, at ) ), problems, path );
			// What was refused is taken out, so that it is said once and not again by whoever reads the rest.
			plain.values = replaced( plain.values, path, number ? Json( *number ) : Json() );
		}
		take( setting.faults, item.id, problems );
		const auto source = made<FieldSource<Sample>>( plain, setting.faults );
		if ( !source || !problems.empty() )
			return;
		if ( source->radiusCm < 0.f || source->featherCm < 0.f ) {
			setting.faults.push_back( { item.id, source->radiusCm < 0.f ? "radiusCm" : "featherCm",
										"is a length, and cannot be less than nothing" } );
			return;
		}
		if ( source->untilSec < source->fromSec ) {
			setting.faults.push_back( { item.id, "untilSec", "is before it begins" } );
			return;
		}
		auto held = std::make_unique<HeldSample<Sample>>();
		held->id = item.id;
		held->centreM = inMetres( source->centerCm );
		held->radiusM = inMetres( source->radiusCm );
		held->featherM = inMetres( source->featherCm );
		held->fromSec = source->fromSec;
		held->untilSec = source->untilSec;
		held->now = &now_;
		held->asked = source->sample;
		for ( const describe::Field& field : type->fields ) {
			if ( field.kind == describe::Kind::Real )
				held->quantities.emplace_back( field.offset, field.size );
		}
		if ( port.registerProducer( &HeldSample<Sample>::answer, held.get() ) == bus::kInvalidProducerHandle ) {
			setting.faults.push_back(
				{ item.id, "",
				  port.isEnabled() ? "the field bus takes " + std::to_string( bus::kFieldBusMaxProducersPerPort ) +
										 " producers on a port and this is one more"
								   : std::string( "this port of the field bus is switched off in the engine's settings" ) } );
			return;
		}
		// Its edge, and the edge of its soft edge on its own level.
		const V3 centre = v3( source->centerCm );
		const double radius = source->radiusCm;
		outlined( record, item.id, centre, source->featherCm, [&]( V3 at ) {
			return std::hypot( at.x - centre.x, at.y - centre.y, at.z - centre.z ) - radius;
		} );
		held_.push_back( std::move( held ) );
	}

	template <class Event> void set( const Item& item, Setting& setting ) {
		Item plain = item;
		describe::Problems problems;
		const std::vector<Note> parts = Packing<Event>::parts();
		std::vector<uint32_t> numbers = Packing<Event>::unpacked( Event{} );
		for ( size_t i = 0; i < parts.size(); ++i ) {
			const std::string path = "event." + parts[i].member;
			const Json& said = valueAt( item.values, path );
			if ( said.isNull() )
				continue;
			if ( const auto number = chosen( parts[i].names, said, numbers[i], problems, path ) )
				numbers[i] = *number;
			plain.values = replaced( plain.values, path, Json() );
		}
		take( setting.faults, item.id, problems );
		auto moment = made<FieldMoment<Event>>( plain, setting.faults );
		if ( !moment || !problems.empty() )
			return;
		Packing<Event>::pack( moment->event, numbers );
		const simd_float3 at = inMetres( moment->atCm );
		moment->event.worldX = at.x;
		moment->event.worldY = at.y;
		moment->event.worldZ = at.z;
		moments_.push_back( { item.id, std::string( Packing<Event>::role ), moment->atSec,
							  [event = moment->event]( bus::PhysicalFieldBus& fields ) {
								  return Packing<Event>::push( fields, event );
							  } } );
	}

	float now_ = 0.f;
	std::vector<std::unique_ptr<Held>> held_;
	std::vector<Moment> moments_;
};

// --- What is read ------------------------------------------------------------------------------------

// Reads the bus after every other system has stepped: the probes, the bus's own counts, and the layers that
// were asked for with the performance.
class FieldReadings final : public System {
public:
	// A layer is modest unless more is asked for, and bounded whatever is asked for.
	static constexpr uint32_t usualSide = 32u, mostSide = 128u;
	// How many grids a layer has through a shot when nobody says how often to sample.
	static constexpr uint32_t usualGrids = 64u;
	// The most numbers one layer answers with, and the most layers one performance does.
	static constexpr uint32_t mostNumbers = 1u << 19u;
	static constexpr uint32_t mostLayers = 4u;
	// With no rectangle asked for, a layer covers everything that has a place and this much round it: a share
	// of its longer side, and never less than a few steps. A stage with nothing on it is covered this far
	// from its middle.
	static constexpr double marginShare = 0.2, leastMarginCm = 300., bareHalfCm = 500.;

	FieldReadings( const Fields& put, Json asked ) : put_( put ), asked_( std::move( asked ) ) {}

	void build( Setting& setting, Recorder& record ) override {
		for ( const Item& item : setting.document.items ) {
			if ( item.kind != "fields.probe" )
				continue;
			if ( const auto probe = made<FieldProbe>( item, setting.faults ) )
				probes_.push_back( { item.id, inMetres( probe->atCm ), probe->baseFriction, probe->grainRadiusM } );
		}
		const uint32_t frames = std::max( record.frameCount(), 1u );
		for ( const Json& each : asked_.items() )
			layers_.push_back( layer( each, frames, uint32_t( layers_.size() ) ) );
	}

	void step( Frame& frame, Recorder& record ) override {
		if ( !frame.world )
			return;
		const bus::PhysicalFieldBus& fields = frame.world->fields();
		for ( const Probe& probe : probes_ ) {
			const FieldReading reading = readAt( fields, probe.atM, probe.baseFriction, probe.grainRadiusM );
			recordAll( record, probe.id, reading );
			recordWholes( record, probe.id, reading );
		}
		// What the bus itself counts. The events of a frame are counted and never drained: a ring gives each
		// event to whoever drains it first, and these belong to the systems they were pushed for.
		static const std::string thing = "fields";
		eachPort( fields, [&]( auto into, const auto& port ) {
			if constexpr ( requires { port.producerCount(); } )
				record.value( thing, nameOf( into ) + ".producerCount", double( port.producerCount() ) );
			else
				record.value( thing, nameOf( into ) + ".count", double( port.count() ) );
		} );
		record.value( thing, "surfaceDepositPublishedCount", double( fields.surfaceLiquid().surfaceDepositPublishedCount() ) );
		record.value( thing, "surfaceDepositDroppedThisFrame", double( fields.surfaceLiquid().surfaceDepositDroppedThisFrame() ) );
		record.value( thing, "pressureImpulsePublishedCount", double( fields.velocityPressure().pressureImpulsePublishedCount() ) );
		record.value( thing, "pressureImpulseDroppedThisFrame", double( fields.velocityPressure().pressureImpulseDroppedThisFrame() ) );
		for ( Layer& layer : layers_ ) {
			if ( layer.fault.empty() && frame.index % layer.every == 0u )
				sample( layer, fields, frame );
		}
	}

	// Each layer as it was asked for and as it was sampled: where its grid lies, one grid for every so many
	// frames, the least and the most of all of them, and the unit. A grid is its rows one after another, from
	// the low corner. One that is the same as the one before is sent as nothing.
	[[nodiscard]] Json layers() const {
		Json out = Json::array();
		for ( const Layer& layer : layers_ ) {
			Json each = Json::object().set( "port", layer.port ).set( "member", layer.member );
			if ( !layer.fault.empty() ) {
				out.push( std::move( each ).set( "fault", layer.fault ) );
				continue;
			}
			Json grids = Json::array();
			for ( size_t i = 0; i < layer.grids.size(); ++i ) {
				if ( i && same( layer.grids[i], layer.grids[i - 1] ) ) {
					grids.push( Json() );
					continue;
				}
				Json grid = Json::array();
				for ( const float value : layer.grids[i] )
					grid.push( rounded( value ) );
				grids.push( std::move( grid ) );
			}
			// Where the ground is under each place of the grid, or one height when it is level.
			Json ground = Json::array();
			const bool level = std::all_of( layer.groundCm.begin(), layer.groundCm.end(),
											[&]( float z ) { return z == layer.groundCm.front(); } );
			for ( const float z : layer.groundCm )
				ground.push( rounded( z, 100. ) );
			each.set( "unit", layer.unit )
				.set( "fromCm", Json::array().push( rounded( layer.lowX, 100. ) ).push( rounded( layer.lowY, 100. ) ) )
				.set( "toCm", Json::array().push( rounded( layer.highX, 100. ) ).push( rounded( layer.highY, 100. ) ) )
				.set( "heightCm", rounded( layer.heightCm, 100. ) )
				.set( "columns", layer.columns )
				.set( "rows", layer.rows )
				.set( "every", layer.every )
				.set( "least", layer.least <= layer.most ? rounded( layer.least ) : Json() )
				.set( "most", layer.least <= layer.most ? rounded( layer.most ) : Json() )
				.set( "groundCm", level ? rounded( layer.groundCm.empty() ? 0.f : layer.groundCm.front(), 100. )
										: std::move( ground ) )
				.set( "grids", std::move( grids ) );
			if ( !layer.cut.empty() )
				each.set( "cut", layer.cut );
			out.push( std::move( each ) );
		}
		return out;
	}

private:
	struct Probe {
		std::string id;
		simd_float3 atM{ 0.f, 0.f, 0.f };
		float baseFriction = 1.f, grainRadiusM = 0.f;
	};

	struct Layer {
		std::string port, member, unit;
		size_t index = 0;
		Quantity quantity;
		// The switch by which a record says whether it is an answer at all, for a record that has one.
		Quantity valid;
		// Read on the level itself, and not on the ground: the port that says where the ground is.
		bool flat = false;
		// Whether a rectangle was asked for. Without one it is found when the first grid is sampled.
		bool boxed = false;
		double lowX = 0., lowY = 0., highX = 0., highY = 0., heightCm = 0.;
		uint32_t columns = usualSide, rows = usualSide, every = 1u;
		// What was asked for and not given, and why there is nothing at all.
		std::string cut, fault;
		std::vector<float> groundCm;
		std::vector<std::vector<float>> grids;
		float least = std::numeric_limits<float>::infinity(), most = -std::numeric_limits<float>::infinity();
	};

	// A layer as it was asked for, held to what a layer may be.
	[[nodiscard]] static Layer layer( const Json& asked, uint32_t frames, uint32_t before ) {
		Layer out;
		out.port = std::string( asked.at( "port" ).string() );
		out.member = std::string( asked.at( "member" ).string() );
		if ( before >= mostLayers ) {
			out.fault = "a performance carries " + std::to_string( mostLayers ) + " layers and this is one more";
			return out;
		}
		const std::vector<PortSeen>& known = ports();
		const auto port = std::find_if( known.begin(), known.end(), [&]( const PortSeen& each ) {
			return each.placed && each.name == out.port;
		} );
		if ( port == known.end() ) {
			std::string names;
			for ( const PortSeen& each : known )
				if ( each.placed )
					names += ( names.empty() ? "" : ", " ) + each.name;
			out.fault = "no port of the field bus that answers by place has this name: they are " + names;
			return out;
		}
		const std::vector<Quantity> quantities = quantitiesOf( port->name );
		const auto quantity = std::find_if( quantities.begin(), quantities.end(), [&]( const Quantity& each ) {
			return each.name == out.member;
		} );
		if ( quantity == quantities.end() ) {
			std::string names;
			for ( const Quantity& each : quantities )
				names += ( names.empty() ? "" : ", " ) + each.name;
			out.fault = port->record + " has no number of this name: it has " + names;
			return out;
		}
		out.index = size_t( port - known.begin() );
		out.quantity = *quantity;
		for ( const Quantity& each : quantities )
			if ( each.name == "valid" && each.name != out.member )
				out.valid = each;
		out.flat = port->ground;
		out.unit = std::string( measureOf( out.member ).unit );

		const Json& from = asked.at( "fromCm" );
		const Json& to = asked.at( "toCm" );
		if ( !from.isNull() || !to.isNull() ) {
			const auto two = []( const Json& value ) {
				return value.isArray() && value.size() == 2 && value.items()[0].isNumber() && value.items()[1].isNumber();
			};
			if ( !two( from ) || !two( to ) ) {
				out.fault = "fromCm and toCm are two corners of the ground, each two numbers";
				return out;
			}
			out.lowX = std::min( from.items()[0].number(), to.items()[0].number() );
			out.highX = std::max( from.items()[0].number(), to.items()[0].number() );
			out.lowY = std::min( from.items()[1].number(), to.items()[1].number() );
			out.highY = std::max( from.items()[1].number(), to.items()[1].number() );
			if ( !( out.highX > out.lowX ) || !( out.highY > out.lowY ) ) {
				out.fault = "fromCm and toCm are two corners of the ground, and these hold no ground between them";
				return out;
			}
			out.boxed = true;
		}
		out.heightCm = asked.at( "heightCm" ).isNumber() ? asked.at( "heightCm" ).number() : 0.;

		bool cut = false;
		const auto side = [&]( const Json& value ) {
			if ( !value.isNumber() )
				return usualSide;
			const double wanted = value.number();
			const double held = std::clamp( wanted, 2., double( mostSide ) );
			cut = cut || held != wanted;
			return uint32_t( held );
		};
		out.columns = side( asked.at( "columns" ) );
		out.rows = side( asked.at( "rows" ) );
		// So many grids through the shot unless told how often, and never more numbers than a layer holds.
		const uint32_t usual = ( frames + usualGrids - 1u ) / usualGrids;
		const Json& every = asked.at( "every" );
		const double wanted = every.isNumber() ? every.number() : double( usual );
		const uint32_t grids = std::max( mostNumbers / ( out.columns * out.rows ), 1u );
		const uint32_t least = ( frames + grids - 1u ) / grids;
		out.every = uint32_t( std::clamp( wanted, double( least ), double( frames ) ) );
		cut = cut || ( every.isNumber() && double( out.every ) != wanted );
		if ( cut )
			out.cut = "more was asked for than a layer holds, and this is " + std::to_string( out.columns ) + " by " +
					  std::to_string( out.rows ) + " every " + std::to_string( out.every ) + " frames";
		return out;
	}

	// Whether two grids hold the same at every place. A place with no number is the same as another with none,
	// which comparing them as numbers would deny.
	[[nodiscard]] static bool same( const std::vector<float>& one, const std::vector<float>& other ) noexcept {
		return one.size() == other.size() && std::memcmp( one.data(), other.data(), one.size() * sizeof( float ) ) == 0;
	}

	// Where the ground is under a place, in metres up, by the bus's own geometry port: up or down the upright
	// through the place by as far as the port says the ground is, until it says the ground is there. With no
	// port to ask, or no answer, the ground is the level of nothing.
	[[nodiscard]] static float groundUnder( const bus::PhysicalFieldBus& fields, float xM, float yM ) noexcept {
		simd_float3 at{ xM, yM, 0.f };
		if ( !fields.geometrySdf().hasSdfProducers() )
			return at.z;
		for ( int tries = 0; tries < 8; ++tries ) {
			const bus::SdfSampleResult found = fields.geometrySdf().sampleSignedDistanceDetailed( at );
			if ( !found.valid )
				break;
			at.z -= found.signedDistanceM;
			if ( std::abs( found.signedDistanceM ) < 1.e-4f )
				break;
		}
		return at.z;
	}

	// Lays the grid: over what was asked for, or over everything that has a place, and on the ground.
	void lay( Layer& layer, const bus::PhysicalFieldBus& fields, const Frame& frame ) const {
		if ( !layer.boxed ) {
			bool any = false;
			const auto take = [&]( double x, double y, double far ) {
				layer.lowX = any ? std::min( layer.lowX, x - far ) : x - far;
				layer.highX = any ? std::max( layer.highX, x + far ) : x + far;
				layer.lowY = any ? std::min( layer.lowY, y - far ) : y - far;
				layer.highY = any ? std::max( layer.highY, y + far ) : y + far;
				any = true;
			};
			for ( const auto& [id, at] : frame.places )
				take( at.x, at.y, 0. );
			put_.reach( take );
			if ( !any )
				take( 0., 0., bareHalfCm );
			const double margin = std::max( marginShare * std::max( layer.highX - layer.lowX, layer.highY - layer.lowY ),
											leastMarginCm );
			layer.lowX -= margin;
			layer.highX += margin;
			layer.lowY -= margin;
			layer.highY += margin;
			layer.boxed = true;
		}
		layer.groundCm.assign( size_t( layer.columns ) * layer.rows, 0.f );
		if ( layer.flat )
			return;
		for ( uint32_t row = 0; row < layer.rows; ++row ) {
			for ( uint32_t column = 0; column < layer.columns; ++column ) {
				const simd_float3 at = place( layer, row, column, 0.f );
				layer.groundCm[size_t( row ) * layer.columns + column] =
					inCentimetres( groundUnder( fields, inMetres( at.x ), inMetres( at.y ) ) );
			}
		}
	}

	// One place of the grid, in centimetres, so far above the low corner's level.
	[[nodiscard]] static simd_float3 place( const Layer& layer, uint32_t row, uint32_t column, float z ) noexcept {
		const double x = layer.lowX + ( layer.highX - layer.lowX ) * column / double( layer.columns - 1u );
		const double y = layer.lowY + ( layer.highY - layer.lowY ) * row / double( layer.rows - 1u );
		return simd_float3{ float( x ), float( y ), z };
	}

	void sample( Layer& layer, const bus::PhysicalFieldBus& fields, const Frame& frame ) const {
		if ( layer.groundCm.empty() )
			lay( layer, fields, frame );
		std::vector<float> grid;
		grid.reserve( layer.groundCm.size() );
		FieldReading reading;
		for ( uint32_t row = 0; row < layer.rows; ++row ) {
			for ( uint32_t column = 0; column < layer.columns; ++column ) {
				const float ground = layer.groundCm[size_t( row ) * layer.columns + column];
				askPort( fields, layer.index, inMetres( place( layer, row, column, ground + float( layer.heightCm ) ) ),
						 reading );
				// Where the port has no answer there is no number, whatever the record was left holding.
				const bool answered = !layer.valid.field || valueOf( reading, layer.valid ) != 0.;
				const float value = answered ? float( valueOf( reading, layer.quantity ) ) : std::numeric_limits<float>::quiet_NaN();
				if ( std::isfinite( value ) ) {
					layer.least = std::min( layer.least, value );
					layer.most = std::max( layer.most, value );
				}
				grid.push_back( value );
			}
		}
		layer.grids.push_back( std::move( grid ) );
	}

	const Fields& put_;
	Json asked_;
	std::vector<Probe> probes_;
	std::vector<Layer> layers_;
};

} // namespace orra::stage
