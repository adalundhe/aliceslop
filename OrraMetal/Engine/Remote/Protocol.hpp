#pragma once

#include "Engine/Remote/Json.hpp"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::remote {

// The remote protocol is JSON-RPC 2.0, one message per line. A host registers named methods and topics
// with their schemas; every client (an editor, an agent bridge, a test) discovers them from rpc.describe.

inline constexpr int32_t kProtocolVersion = 1;

namespace code {
inline constexpr int32_t parseError = -32700;
inline constexpr int32_t invalidRequest = -32600;
inline constexpr int32_t methodNotFound = -32601;
inline constexpr int32_t invalidParams = -32602;
inline constexpr int32_t internalError = -32603;
// The host cannot apply the call in its present state; the message says what would make it possible.
inline constexpr int32_t unavailable = -32001;
// Too much is queued. Nothing ran; the caller may try again.
inline constexpr int32_t busy = -32002;
// The host's own rules forbid the call.
inline constexpr int32_t refused = -32003;
// The caller left or the host shut down before a deferred call finished.
inline constexpr int32_t cancelled = -32004;
} // namespace code

struct Error {
	int32_t code = code::internalError;
	std::string message;
	Json data;
};

using Reply = fx::Result<Json, Error>;

[[nodiscard]] inline Reply ok( Json value = Json::object() ) {
	return Reply::success( std::move( value ) );
}

[[nodiscard]] inline Reply fail( int32_t code, std::string message, Json data = {} ) {
	return Reply::failure( Error{ code, std::move( message ), std::move( data ) } );
}

// Builders for the subset of JSON Schema that mismatch() checks. Agent tools are generated from these, so
// every field carries a description a reader can act on.
namespace schema {

[[nodiscard]] inline Json described( Json value, std::string_view description ) {
	if ( !description.empty() )
		value.set( "description", description );
	return value;
}

[[nodiscard]] inline Json boolean( std::string_view description = {} ) {
	return described( Json::object().set( "type", "boolean" ), description );
}

[[nodiscard]] inline Json string( std::string_view description = {} ) {
	return described( Json::object().set( "type", "string" ), description );
}

[[nodiscard]] inline Json integer( int64_t least, int64_t most, std::string_view description = {} ) {
	return described( Json::object().set( "type", "integer" ).set( "minimum", least ).set( "maximum", most ),
					  description );
}

[[nodiscard]] inline Json number( double least, double most, std::string_view description = {} ) {
	return described( Json::object().set( "type", "number" ).set( "minimum", least ).set( "maximum", most ),
					  description );
}

[[nodiscard]] inline Json anyNumber( std::string_view description = {} ) {
	return described( Json::object().set( "type", "number" ), description );
}

[[nodiscard]] inline Json choice( std::initializer_list<std::string_view> values,
								  std::string_view description = {} ) {
	Json options = Json::array();
	for ( const std::string_view value : values )
		options.push( value );
	return described( Json::object().set( "type", "string" ).set( "enum", std::move( options ) ), description );
}

[[nodiscard]] inline Json list( Json items, std::string_view description = {} ) {
	return described( Json::object().set( "type", "array" ).set( "items", std::move( items ) ), description );
}

[[nodiscard]] inline Json any( std::string_view description = {} ) {
	return described( Json::object(), description );
}

struct Field {
	std::string_view name;
	Json value;
	bool required = true;
};

[[nodiscard]] inline Json object( std::initializer_list<Field> fields, std::string_view description = {} ) {
	Json properties = Json::object();
	Json required = Json::array();
	for ( const Field& field : fields ) {
		properties.set( std::string( field.name ), field.value );
		if ( field.required )
			required.push( field.name );
	}
	Json out = Json::object();
	out.set( "type", "object" );
	out.set( "properties", std::move( properties ) );
	if ( required.size() > 0 )
		out.set( "required", std::move( required ) );
	out.set( "additionalProperties", false );
	return described( std::move( out ), description );
}

[[nodiscard]] inline Json nothing() {
	return object( {} );
}

} // namespace schema

namespace detail {

[[nodiscard]] inline bool typeMatches( std::string_view type, const Json& value ) noexcept {
	if ( type == "object" )
		return value.isObject();
	if ( type == "array" )
		return value.isArray();
	if ( type == "string" )
		return value.isString();
	if ( type == "boolean" )
		return value.isBool();
	if ( type == "number" )
		return value.isNumber();
	if ( type == "integer" )
		return value.isNumber() && value.isWhole();
	if ( type == "null" )
		return value.isNull();
	return true;
}

[[nodiscard]] inline bool sameScalar( const Json& a, const Json& b ) noexcept {
	if ( a.isString() && b.isString() )
		return a.string() == b.string();
	if ( a.isNumber() && b.isNumber() )
		return a.number() == b.number();
	if ( a.isBool() && b.isBool() )
		return a.boolean() == b.boolean();
	return a.isNull() && b.isNull();
}

inline void check( const Json& rule, const Json& value, const std::string& path, std::string& problem ) {
	if ( !problem.empty() )
		return;
	const std::string_view type = rule.at( "type" ).string();
	if ( !type.empty() && !typeMatches( type, value ) ) {
		problem = path + " must be of type " + std::string( type );
		return;
	}
	if ( const Json* choices = rule.find( "enum" ) ) {
		bool found = false;
		std::string listed;
		for ( const Json& option : choices->items() ) {
			found = found || sameScalar( option, value );
			if ( !listed.empty() )
				listed += ", ";
			listed += option.isString() ? std::string( option.string() ) : option.text();
		}
		if ( !found ) {
			problem = path + " must be one of: " + listed;
			return;
		}
	}
	if ( value.isNumber() ) {
		const Json& least = rule.at( "minimum" );
		const Json& most = rule.at( "maximum" );
		if ( ( least.isNumber() && value.number() < least.number() ) ||
			 ( most.isNumber() && value.number() > most.number() ) ) {
			problem = path + " must be";
			if ( least.isNumber() )
				problem += " at least " + least.text();
			if ( least.isNumber() && most.isNumber() )
				problem += " and";
			if ( most.isNumber() )
				problem += " at most " + most.text();
			return;
		}
	}
	if ( value.isString() ) {
		const Json& longest = rule.at( "maxLength" );
		if ( longest.isNumber() && value.string().size() > static_cast<size_t>( longest.integer() ) ) {
			problem = path + " must be at most " + longest.text() + " bytes long";
			return;
		}
	}
	if ( value.isArray() ) {
		const Json& fewest = rule.at( "minItems" );
		const Json& most = rule.at( "maxItems" );
		if ( fewest.isNumber() && value.size() < static_cast<size_t>( fewest.integer() ) ) {
			problem = path + " must have at least " + fewest.text() + " items";
			return;
		}
		if ( most.isNumber() && value.size() > static_cast<size_t>( most.integer() ) ) {
			problem = path + " must have at most " + most.text() + " items";
			return;
		}
		if ( const Json* each = rule.find( "items" ) ) {
			size_t index = 0;
			for ( const Json& item : value.items() ) {
				check( *each, item, path + "[" + std::to_string( index++ ) + "]", problem );
				if ( !problem.empty() )
					return;
			}
		}
	}
	if ( value.isObject() ) {
		const Json& properties = rule.at( "properties" );
		for ( const Json& name : rule.at( "required" ).items() ) {
			if ( !value.has( name.string() ) ) {
				problem = path + "." + std::string( name.string() ) + " is required";
				return;
			}
		}
		const Json& extra = rule.at( "additionalProperties" );
		const bool closed = extra.isBool() && !extra.boolean();
		for ( const Json::Member& member : value.members() ) {
			const Json* field = properties.find( member.first );
			if ( field ) {
				check( *field, member.second, path + "." + member.first, problem );
				if ( !problem.empty() )
					return;
			} else if ( closed ) {
				std::string known;
				for ( const Json::Member& property : properties.members() ) {
					if ( !known.empty() )
						known += ", ";
					known += property.first;
				}
				problem = path + " has no field named " + member.first;
				problem += known.empty() ? "; it takes no fields" : "; its fields are: " + known;
				return;
			}
		}
	}
}

} // namespace detail

// Returns an empty string when the value satisfies the schema, else one sentence naming the first problem.
[[nodiscard]] inline std::string mismatch( const Json& rule, const Json& value,
										   std::string_view root = "params" ) {
	std::string problem;
	detail::check( rule, value, std::string( root ), problem );
	return problem;
}

enum class Access : uint8_t {
	Read,		 // reports state and changes nothing
	Write,		 // changes live state in a way a later call can undo
	Destructive, // ends, discards or overwrites something
};

[[nodiscard]] constexpr std::string_view accessName( Access access ) noexcept {
	switch ( access ) {
		case Access::Read:
			return "read";
		case Access::Write:
			return "write";
		case Access::Destructive:
			return "destructive";
	}
	return "read";
}

struct Call {
	uint64_t client = 0;
	std::string_view clientName;
	uint64_t ticket = 0;
	bool deferred = false;

	// The reply will come later through Server::resolve( ticket, ... ). The handler's own return is dropped.
	[[nodiscard]] uint64_t defer() noexcept {
		deferred = true;
		return ticket;
	}
};

using Handler = std::function<Reply( const Json& params, Call& call )>;

struct Method {
	std::string name;
	std::string summary;
	Access access = Access::Read;
	Json params = schema::nothing();
	Json result = schema::any();
	Handler handler;
};

struct Topic {
	std::string name;
	std::string summary;
	Json payload = schema::any();
};

using TopicId = uint32_t;
inline constexpr TopicId kNoTopic = std::numeric_limits<TopicId>::max();

namespace detail {

// Names read as owner.verb: lower-case segments joined by dots, with letters and digits inside a segment.
[[nodiscard]] inline bool wellNamed( std::string_view name ) noexcept {
	bool dotted = false;
	bool start = true;
	for ( const char c : name ) {
		if ( c == '.' ) {
			if ( start )
				return false;
			dotted = true;
			start = true;
			continue;
		}
		const bool lower = c >= 'a' && c <= 'z';
		const bool other = ( c >= 'A' && c <= 'Z' ) || ( c >= '0' && c <= '9' );
		if ( !lower && !( other && !start ) )
			return false;
		start = false;
	}
	return dotted && !start;
}

} // namespace detail

class Registry {
public:
	// Registration is a start-up step, so a taken or malformed name is a programming error and throws.
	Registry& add( Method method ) {
		if ( !detail::wellNamed( method.name ) )
			throw std::logic_error( "Remote method name is malformed: " + method.name );
		if ( !method.handler )
			throw std::logic_error( "Remote method has no handler: " + method.name );
		const auto at = std::lower_bound(
			methods_.begin(), methods_.end(), method.name,
			[]( const Method& left, const std::string& right ) { return left.name < right; } );
		if ( at != methods_.end() && at->name == method.name )
			throw std::logic_error( "Remote method is registered twice: " + method.name );
		methods_.insert( at, std::move( method ) );
		return *this;
	}

	TopicId add( Topic topic ) {
		if ( !detail::wellNamed( topic.name ) )
			throw std::logic_error( "Remote topic name is malformed: " + topic.name );
		if ( this->topic( topic.name ) != kNoTopic )
			throw std::logic_error( "Remote topic is registered twice: " + topic.name );
		topics_.push_back( std::move( topic ) );
		return static_cast<TopicId>( topics_.size() - 1 );
	}

	[[nodiscard]] const Method* find( std::string_view name ) const noexcept {
		const auto at =
			std::lower_bound( methods_.begin(), methods_.end(), name,
							  []( const Method& left, std::string_view right ) { return left.name < right; } );
		return at != methods_.end() && at->name == name ? &*at : nullptr;
	}

	[[nodiscard]] TopicId topic( std::string_view name ) const noexcept {
		for ( size_t i = 0; i < topics_.size(); ++i ) {
			if ( topics_[i].name == name )
				return static_cast<TopicId>( i );
		}
		return kNoTopic;
	}

	[[nodiscard]] std::span<const Method> methods() const noexcept { return methods_; }
	[[nodiscard]] std::span<const Topic> topics() const noexcept { return topics_; }

	[[nodiscard]] Json describe() const {
		Json methods = Json::array();
		for ( const Method& method : methods_ ) {
			methods.push( Json::object()
							  .set( "name", method.name )
							  .set( "summary", method.summary )
							  .set( "access", accessName( method.access ) )
							  .set( "params", method.params )
							  .set( "result", method.result ) );
		}
		Json topics = Json::array();
		for ( const Topic& topic : topics_ ) {
			topics.push( Json::object()
							 .set( "name", topic.name )
							 .set( "summary", topic.summary )
							 .set( "payload", topic.payload ) );
		}
		return Json::object()
			.set( "protocol", kProtocolVersion )
			.set( "methods", std::move( methods ) )
			.set( "topics", std::move( topics ) );
	}

private:
	std::vector<Method> methods_;
	std::vector<Topic> topics_;
};

} // namespace engine::remote
