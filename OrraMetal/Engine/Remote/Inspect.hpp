#pragma once

#include "Engine/Core/Entity.hpp"
#include "Engine/Core/Resource.hpp"
#include "Engine/Remote/Protocol.hpp"
#include "Engine/Remote/Values.hpp"

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::remote {

// Lets a remote client see the entities of a registry and read their components.
//
// The registry stores components by C++ type. It keeps no type names, no field lists, no list of its
// entities and nothing a protocol could send. A host therefore describes each component type it wants
// seen, once: a name, a sentence, and for each field a schema and a function that reads it. From those
// descriptions and the registry's own typed queries the catalog builds what an outliner needs without
// knowing the types: how many entities carry a type, which ones, what one of them holds, and which
// described types an entity carries. Nothing here needs a change to the registry or to a component.

// An entity on the wire is "index:generation". The pair names one life of one slot, so an id kept after
// its entity is destroyed reads as gone and can never mean the slot's next occupant.
[[nodiscard]] inline std::string entityId( ecs::Entity entity ) {
	return std::to_string( entity.index ) + ":" + std::to_string( entity.generation );
}

// Returns the invalid entity, the one with generation zero, when the text is not an id.
[[nodiscard]] inline ecs::Entity parseEntityId( std::string_view text ) noexcept {
	ecs::Entity out{};
	const char* const end = text.data() + text.size();
	const auto [colon, first] = std::from_chars( text.data(), end, out.index );
	if ( first != std::errc() || colon == end || *colon != ':' )
		return {};
	const auto [rest, second] = std::from_chars( colon + 1, end, out.generation );
	if ( second != std::errc() || rest != end )
		return {};
	return out;
}

// The record an instance was made from, as {uuid, family}. The uuid is the one its authored table gives
// the record, so a client holding the tables can show the record's own name and values. A null pointer
// gives null.
template <class Data>
[[nodiscard]] Json resourceIdentity( std::string_view family, const core::Resource<Data>* base ) {
	if ( !base )
		return {};
	return Json::object().set( "uuid", uuidText( base->uuid ) ).set( "family", family );
}

namespace detail {

template <int Count> struct Members {};

// A structured binding has to name every data member of a struct. Each of these is compiled only when
// hasMembers asks for it, and compiles only for a struct with exactly that many members.
template <class T> auto bound( const T& value, Members<1> ) {
	[[maybe_unused]] const auto& [a] = value;
	return true;
}
template <class T> auto bound( const T& value, Members<2> ) {
	[[maybe_unused]] const auto& [a, b] = value;
	return true;
}
template <class T> auto bound( const T& value, Members<3> ) {
	[[maybe_unused]] const auto& [a, b, c] = value;
	return true;
}
template <class T> auto bound( const T& value, Members<4> ) {
	[[maybe_unused]] const auto& [a, b, c, d] = value;
	return true;
}
template <class T> auto bound( const T& value, Members<5> ) {
	[[maybe_unused]] const auto& [a, b, c, d, e] = value;
	return true;
}
template <class T> auto bound( const T& value, Members<6> ) {
	[[maybe_unused]] const auto& [a, b, c, d, e, f] = value;
	return true;
}
template <class T> auto bound( const T& value, Members<7> ) {
	[[maybe_unused]] const auto& [a, b, c, d, e, f, g] = value;
	return true;
}
template <class T> auto bound( const T& value, Members<8> ) {
	[[maybe_unused]] const auto& [a, b, c, d, e, f, g, h] = value;
	return true;
}
template <class T> auto bound( const T& value, Members<9> ) {
	[[maybe_unused]] const auto& [a, b, c, d, e, f, g, h, i] = value;
	return true;
}
template <class T> auto bound( const T& value, Members<10> ) {
	[[maybe_unused]] const auto& [a, b, c, d, e, f, g, h, i, j] = value;
	return true;
}
template <class T> auto bound( const T& value, Members<11> ) {
	[[maybe_unused]] const auto& [a, b, c, d, e, f, g, h, i, j, k] = value;
	return true;
}
template <class T> auto bound( const T& value, Members<12> ) {
	[[maybe_unused]] const auto& [a, b, c, d, e, f, g, h, i, j, k, l] = value;
	return true;
}
template <class T> auto bound( const T& value, Members<13> ) {
	[[maybe_unused]] const auto& [a, b, c, d, e, f, g, h, i, j, k, l, m] = value;
	return true;
}
template <class T> auto bound( const T& value, Members<14> ) {
	[[maybe_unused]] const auto& [a, b, c, d, e, f, g, h, i, j, k, l, m, n] = value;
	return true;
}
template <class T> auto bound( const T& value, Members<15> ) {
	[[maybe_unused]] const auto& [a, b, c, d, e, f, g, h, i, j, k, l, m, n, o] = value;
	return true;
}
template <class T> auto bound( const T& value, Members<16> ) {
	[[maybe_unused]] const auto& [a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p] = value;
	return true;
}

} // namespace detail

// True when T has exactly Count data members, up to sixteen. With any other number of members it does
// not compile, and the error gives T's real count.
//
// A description is written by hand, so nothing ties it to the struct it describes. A host asserts this
// beside a description, in a build made to check descriptions, and a struct that has gained or lost a
// member then stops that build at its description. It counts members and nothing else: a member that
// changes its type or its meaning passes.
template <class T, int Count>
inline constexpr bool hasMembers =
	sizeof( detail::bound( std::declval<const T&>(), detail::Members<Count>{} ) ) > 0;

class ComponentCatalog {
public:
	struct Field {
		std::string name;
		Json schema;
	};

	using Visit = std::function<void( ecs::Entity )>;

	// One described type, with the registry's typed queries for it hidden behind plain calls.
	class Type {
	public:
		Type( const Type& ) = delete;
		Type& operator=( const Type& ) = delete;
		virtual ~Type() = default;

		[[nodiscard]] const std::string& name() const noexcept { return name_; }
		[[nodiscard]] const std::string& summary() const noexcept { return summary_; }
		[[nodiscard]] std::span<const Field> fields() const noexcept { return fields_; }

		// How many entities carry the component now.
		[[nodiscard]] virtual size_t count( const ecs::Registry& world ) const = 0;
		// Calls visit once for each entity that carries it, in the pool's own order.
		virtual void each( const ecs::Registry& world, const Visit& visit ) const = 0;
		[[nodiscard]] virtual bool on( const ecs::Registry& world, ecs::Entity entity ) const = 0;
		// The component as {type, resource?, fields}, or null when the entity does not carry it. The
		// values are copies. No pointer into the registry outlives the call.
		[[nodiscard]] virtual Json read( const ecs::Registry& world, ecs::Entity entity ) const = 0;

	protected:
		Type( std::string name, std::string summary )
			: name_( std::move( name ) ), summary_( std::move( summary ) ) {}

		std::string name_, summary_;
		std::vector<Field> fields_;
	};

	template <class T> class Described final : public Type {
	public:
		using Reader = std::function<Json( const T& )>;

		Described( std::string name, std::string summary ) : Type( std::move( name ), std::move( summary ) ) {}

		// Describing happens once at start-up, so a repeated field name is a programming error and throws.
		Described& field( std::string name, Json schema, Reader read ) {
			if ( !read )
				throw std::logic_error( "Component field has no reader: " + name_ + "." + name );
			for ( const Field& known : fields_ ) {
				if ( known.name == name )
					throw std::logic_error( "Component field is described twice: " + name_ + "." + name );
			}
			fields_.push_back( Field{ std::move( name ), std::move( schema ) } );
			readers_.push_back( std::move( read ) );
			return *this;
		}

		// For a component made from an immutable shared resource. pick returns the resource pointer the
		// component holds, and family is the name of the table the resource is a record of.
		template <class Pick> Described& resource( std::string family, Pick pick ) {
			resource_ = [family = std::move( family ), pick = std::move( pick )]( const T& part ) {
				return resourceIdentity( family, pick( part ) );
			};
			return *this;
		}

		[[nodiscard]] size_t count( const ecs::Registry& world ) const override {
			size_t found = 0;
			world.each<T>( [&found]( ecs::Entity, const T& ) { ++found; } );
			return found;
		}

		void each( const ecs::Registry& world, const Visit& visit ) const override {
			world.each<T>( [&visit]( ecs::Entity entity, const T& ) { visit( entity ); } );
		}

		[[nodiscard]] bool on( const ecs::Registry& world, ecs::Entity entity ) const override {
			return world.has<T>( entity );
		}

		[[nodiscard]] Json read( const ecs::Registry& world, ecs::Entity entity ) const override {
			const T* part = world.get<T>( entity );
			if ( !part )
				return {};
			Json out = Json::object().set( "type", name_ );
			if ( resource_ ) {
				Json made = resource_( *part );
				if ( !made.isNull() )
					out.set( "resource", std::move( made ) );
			}
			Json values = Json::object();
			for ( size_t i = 0; i < readers_.size(); ++i )
				values.set( fields_[i].name, readers_[i]( *part ) );
			out.set( "fields", std::move( values ) );
			return out;
		}

	private:
		std::vector<Reader> readers_;
		Reader resource_;
	};

	// Describing happens once at start-up, so a repeated type name is a programming error and throws.
	template <class T> Described<T>& add( std::string name, std::string summary ) {
		if ( find( name ) )
			throw std::logic_error( "Component type is described twice: " + name );
		auto made = std::make_unique<Described<T>>( std::move( name ), std::move( summary ) );
		Described<T>& out = *made;
		types_.push_back( std::move( made ) );
		return out;
	}

	// Describes a component that holds no data, where being attached is all there is to report. With
	// ORRA_INSPECT_PINS defined a type that has members is refused, so one that has since gained a field
	// is found and given a proper description; an ordinary build lists it without fields.
	template <class T> void tag( std::string name, std::string summary ) {
#if defined( ORRA_INSPECT_PINS )
		static_assert( std::is_empty_v<T>,
					   "This component has data members. Describe them with add() and field()." );
#endif
		add<T>( std::move( name ), std::move( summary ) );
	}

	[[nodiscard]] std::span<const std::unique_ptr<Type>> types() const noexcept { return types_; }

	[[nodiscard]] const Type* find( std::string_view name ) const noexcept {
		for ( const std::unique_ptr<Type>& type : types_ ) {
			if ( type->name() == name )
				return type.get();
		}
		return nullptr;
	}

	// {types:[{name, summary, count, fields:[{name, schema}]}]}, in the order the types were described.
	[[nodiscard]] Json describe( const ecs::Registry& world ) const {
		Json types = Json::array();
		for ( const std::unique_ptr<Type>& type : types_ ) {
			Json fields = Json::array();
			for ( const Field& field : type->fields() )
				fields.push( Json::object().set( "name", field.name ).set( "schema", field.schema ) );
			types.push( Json::object()
							.set( "name", type->name() )
							.set( "summary", type->summary() )
							.set( "count", type->count( world ) )
							.set( "fields", std::move( fields ) ) );
		}
		return Json::object().set( "types", std::move( types ) );
	}

	// Every entity that carries at least one described component, lowest index first, or with only given
	// every entity that carries that one type. The registry cannot list its entities, so this union of
	// the described pools is the only way to find them: an entity that carries nothing described is not
	// in it.
	[[nodiscard]] std::vector<ecs::Entity> entities( const ecs::Registry& world,
													 const Type* only = nullptr ) const {
		// A live index has exactly one generation. A table from index to generation therefore removes the
		// repeats of an entity found in several pools, and reading it back gives index order without a
		// sort.
		std::vector<uint32_t> generations;
		const Visit note = [&generations]( ecs::Entity entity ) {
			if ( entity.index >= generations.size() )
				generations.resize( size_t( entity.index ) + 1, 0u );
			generations[entity.index] = entity.generation;
		};
		if ( only ) {
			only->each( world, note );
		} else {
			for ( const std::unique_ptr<Type>& type : types_ )
				type->each( world, note );
		}
		std::vector<ecs::Entity> out;
		for ( size_t index = 0; index < generations.size(); ++index ) {
			if ( generations[index] )
				out.push_back( ecs::Entity{ uint32_t( index ), generations[index] } );
		}
		return out;
	}

	// The names of the described types the entity carries, in the order they were described.
	[[nodiscard]] Json names( const ecs::Registry& world, ecs::Entity entity ) const {
		Json out = Json::array();
		for ( const std::unique_ptr<Type>& type : types_ ) {
			if ( type->on( world, entity ) )
				out.push( type->name() );
		}
		return out;
	}

	// Every described component the entity carries, each as Type::read gives it.
	[[nodiscard]] Json components( const ecs::Registry& world, ecs::Entity entity ) const {
		Json out = Json::array();
		for ( const std::unique_ptr<Type>& type : types_ ) {
			Json part = type->read( world, entity );
			if ( !part.isNull() )
				out.push( std::move( part ) );
		}
		return out;
	}

private:
	std::vector<std::unique_ptr<Type>> types_;
};

} // namespace engine::remote
