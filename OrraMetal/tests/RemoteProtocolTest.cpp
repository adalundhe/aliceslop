#include "Engine/Core/Config.hpp"
#include "Engine/Remote/Server.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <new>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

// Counts every allocation in the process so the idle path can be shown to make none.
static std::atomic<uint64_t> gAllocations{ 0 };

void* operator new( std::size_t size ) {
	gAllocations.fetch_add( 1, std::memory_order_relaxed );
	if ( void* block = std::malloc( size ? size : 1 ) )
		return block;
	throw std::bad_alloc();
}

void operator delete( void* block ) noexcept {
	std::free( block );
}

void operator delete( void* block, std::size_t ) noexcept {
	std::free( block );
}

namespace {

using namespace engine::remote;

void expect( bool condition, const char* message ) {
	if ( !condition )
		throw std::runtime_error( std::string( "RemoteProtocolTest failure: " ) + message );
}

[[nodiscard]] Json parsed( std::string_view text ) {
	auto result = Json::parse( text );
	expect( static_cast<bool>( result ), "text should parse" );
	return std::move( result ).value();
}

[[nodiscard]] bool rejects( std::string_view text ) {
	return !static_cast<bool>( Json::parse( text ) );
}

void testJson() {
	const Json value = parsed( R"({"a":1,"b":[true,false,null,-2.5,1e3],"c":{"d":"x\ny"},"e":""})" );
	expect( value.at( "a" ).isInt() && value.at( "a" ).integer() == 1, "integer member" );
	expect( value.at( "b" ).size() == 5, "array length" );
	expect( value.at( "b" ).items()[3].number() == -2.5, "negative fraction" );
	expect( value.at( "b" ).items()[4].isWhole() && value.at( "b" ).items()[4].integer() == 1000,
			"an exponent that lands on a whole number reads as one" );
	expect( value.at( "c" ).at( "d" ).string() == "x\ny", "escaped newline" );
	expect( value.at( "missing" ).at( "deeper" ).isNull(), "missing members read as null" );
	expect( value.text() == R"({"a":1,"b":[true,false,null,-2.5,1000],"c":{"d":"x\ny"},"e":""})",
			"writing keeps member order and escapes" );
	expect( parsed( value.text() ).text() == value.text(), "write then parse is stable" );

	expect( parsed( R"("\ud83d\ude00 \u00e9 \u0041")" ).string() == "\xf0\x9f\x98\x80 \xc3\xa9 A",
			"surrogate pairs and escapes decode to UTF-8" );
	expect( Json( "tab\there \x01" ).text() == R"("tab\there \u0001")", "control characters are escaped" );
	expect( Json( std::numeric_limits<double>::infinity() ).text() == "null",
			"a non-finite number writes null" );
	expect( Json( std::numeric_limits<int64_t>::min() ).text() == "-9223372036854775808", "smallest integer" );
	expect( parsed( "9223372036854775807" ).integer() == std::numeric_limits<int64_t>::max(),
			"largest integer" );
	expect( !parsed( "9223372036854775808" ).isInt(), "an integer past the range becomes a number" );
	expect( parsed( "0.1" ).text() == "0.1", "shortest form that reads back the same" );
	expect( Json( uint64_t{ 18446744073709551615ull } ).isNumber() &&
				!Json( uint64_t{ 18446744073709551615ull } ).isInt(),
			"an unsigned value past the signed range is a number" );
	expect( parsed( " \t\r\n [ ] " ).isArray(), "surrounding space is allowed" );

	for ( const char* bad : { "", "{", "[1,]", "{\"a\":1,}", "01", "1.", ".5", "+1", "nul", "\"a", "\"\\x\"",
							  "\"\\ud800\"", "\"\\udc00\"", "[1] 2", "{\"a\" 1}", "\"\t\"", "1e", "--1" } )
		expect( rejects( bad ), bad );
	expect( rejects( std::string_view( "\"\xc3\x28\"" ) ), "an invalid UTF-8 sequence is rejected" );
	expect( rejects( std::string_view( "\"\xed\xa0\x80\"" ) ), "an encoded surrogate is rejected" );
	expect( rejects( std::string_view( "\"\xc0\xaf\"" ) ), "an overlong sequence is rejected" );
	expect( rejects( std::string( 70, '[' ) + std::string( 70, ']' ) ), "nesting past the limit is rejected" );
	expect( !rejects( std::string( 60, '[' ) + std::string( 60, ']' ) ),
			"nesting within the limit is accepted" );

	Json built =
		Json::object().set( "n", 3 ).set( "s", "two" ).set( "list", Json::array().push( 1 ).push( 2.5 ) );
	built.set( "n", 4 );
	expect( built.text() == R"({"n":4,"s":"two","list":[1,2.5]})", "set replaces in place" );
}

void testSchema() {
	const Json rule = schema::object( { { "ticks", schema::integer( 1, 600, "Steps to run." ) },
										{ "mode", schema::choice( { "travel", "portrait" } ), false },
										{ "tags", schema::list( schema::string() ), false } } );
	expect( mismatch( rule, parsed( R"({"ticks":10})" ) ).empty(), "a valid value passes" );
	expect( mismatch( rule, parsed( R"({"ticks":10.0,"mode":"portrait","tags":["a"]})" ) ).empty(),
			"a whole number satisfies integer" );
	expect( mismatch( rule, parsed( "{}" ) ) == "params.ticks is required", "missing field" );
	expect( mismatch( rule, parsed( R"({"ticks":0})" ) ) == "params.ticks must be at least 1 and at most 600",
			"range" );
	expect( mismatch( rule, parsed( R"({"ticks":1.5})" ) ) == "params.ticks must be of type integer",
			"fraction is not an integer" );
	expect( mismatch( rule, parsed( R"({"ticks":1,"mode":"orbit"})" ) ) ==
				"params.mode must be one of: travel, portrait",
			"choice" );
	expect( mismatch( rule, parsed( R"({"ticks":1,"tags":["a",2]})" ) ) ==
				"params.tags[1] must be of type string",
			"array item" );
	expect( mismatch( rule, parsed( R"({"ticks":1,"tick":2})" ) ) ==
				"params has no field named tick; its fields are: ticks, mode, tags",
			"unknown field names the real ones" );
	expect( mismatch( schema::nothing(), parsed( R"({"x":1})" ) ) ==
				"params has no field named x; it takes no fields",
			"a method without parameters says so" );
	expect( mismatch( rule, parsed( "[]" ) ) == "params must be of type object", "wrong root type" );
}

void testRegistry() {
	Registry registry;
	registry.add( Method{ "demo.zeta", "Last by name.", Access::Read, schema::nothing(), schema::any(),
						  []( const Json&, Call& ) { return ok(); } } );
	registry.add( Method{ "demo.alpha", "First by name.", Access::Destructive, schema::nothing(), schema::any(),
						  []( const Json&, Call& ) { return ok(); } } );
	const TopicId tick = registry.add( Topic{ "demo.tick", "A step ran.", schema::any() } );
	expect( tick == 0 && registry.topic( "demo.tick" ) == 0 && registry.topic( "demo.none" ) == kNoTopic,
			"topic ids" );
	expect( registry.find( "demo.alpha" ) && registry.find( "demo.zeta" ) && !registry.find( "demo.beta" ),
			"lookup" );
	expect( registry.methods()[0].name == "demo.alpha", "methods are kept in name order" );

	const Json catalog = registry.describe();
	expect( catalog.at( "protocol" ).integer() == kProtocolVersion, "protocol version" );
	expect( catalog.at( "methods" ).size() == 2 &&
				catalog.at( "methods" ).items()[0].at( "access" ).string() == "destructive",
			"catalog lists access" );

	const auto throws = [&]( Method method ) {
		try {
			registry.add( std::move( method ) );
		} catch ( const std::logic_error& ) {
			return true;
		}
		return false;
	};
	const Handler none = []( const Json&, Call& ) { return ok(); };
	expect( throws( Method{ "demo.alpha", "", Access::Read, schema::nothing(), schema::any(), none } ),
			"a taken name throws" );
	for ( const char* name : { "demo", "Demo.x", ".x", "x.", "a..b", "a.b c", "a.1b" } )
		expect( throws( Method{ name, "", Access::Read, schema::nothing(), schema::any(), none } ), name );
	expect( throws( Method{ "demo.empty", "", Access::Read, schema::nothing(), schema::any(), {} } ),
			"a method needs a handler" );
}

// A blocking test client. The server only answers when the test thread pumps it, so every wait pumps.
struct Wire {
	int fd = -1;
	std::string buffered;
	std::vector<Json> events;

	explicit Wire( const std::filesystem::path& path ) {
		sockaddr_un address{};
		address.sun_family = AF_UNIX;
		const std::string text = path.string();
		std::memcpy( address.sun_path, text.data(), text.size() );
		fd = ::socket( AF_UNIX, SOCK_STREAM, 0 );
		expect( fd >= 0, "client socket" );
		expect( ::connect( fd, reinterpret_cast<const sockaddr*>( &address ), sizeof address ) == 0,
				"client connects" );
	}
	Wire( const Wire& ) = delete;
	Wire& operator=( const Wire& ) = delete;
	~Wire() { shut(); }

	void shut() {
		if ( fd >= 0 )
			::close( fd );
		fd = -1;
	}

	void send( std::string_view line ) const {
		std::string out( line );
		out.push_back( '\n' );
		size_t done = 0;
		while ( done < out.size() ) {
			const ssize_t wrote = ::write( fd, out.data() + done, out.size() - done );
			expect( wrote > 0, "client write" );
			done += static_cast<size_t>( wrote );
		}
	}

	// Next message of any kind, or nothing once the wait runs out or the server hangs up.
	[[nodiscard]] std::optional<Json> next( Server& server, int waitMillis = 2000 ) {
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds( waitMillis );
		for ( ;; ) {
			const size_t end = buffered.find( '\n' );
			if ( end != std::string::npos ) {
				Json message = parsed( std::string_view( buffered ).substr( 0, end ) );
				buffered.erase( 0, end + 1 );
				return message;
			}
			if ( std::chrono::steady_clock::now() >= deadline )
				return std::nullopt;
			server.pump();
			pollfd watched{ fd, POLLIN, 0 };
			if ( ::poll( &watched, 1, 2 ) > 0 ) {
				char chunk[8192];
				const ssize_t got = ::read( fd, chunk, sizeof chunk );
				if ( got <= 0 )
					return std::nullopt;
				buffered.append( chunk, static_cast<size_t>( got ) );
			}
		}
	}

	// Next reply. Notifications that arrive first are kept in events.
	[[nodiscard]] Json reply( Server& server, int waitMillis = 2000 ) {
		for ( ;; ) {
			std::optional<Json> message = next( server, waitMillis );
			expect( message.has_value(), "a reply arrives" );
			if ( message->has( "method" ) ) {
				events.push_back( std::move( *message ) );
				continue;
			}
			return std::move( *message );
		}
	}

	[[nodiscard]] Json call( Server& server, std::string_view method, const Json& params = Json::object() ) {
		static int64_t nextId = 1;
		const int64_t id = nextId++;
		send( Json::object()
				  .set( "jsonrpc", "2.0" )
				  .set( "id", id )
				  .set( "method", method )
				  .set( "params", params )
				  .text() );
		Json answer = reply( server );
		expect( answer.at( "id" ).integer() == id, "the reply carries the request id" );
		return answer;
	}

	// Waits for a notification on the topic, keeping any others.
	[[nodiscard]] std::optional<Json> event( Server& server, std::string_view topic, int waitMillis = 1000 ) {
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds( waitMillis );
		for ( ;; ) {
			for ( size_t i = 0; i < events.size(); ++i ) {
				if ( events[i].at( "method" ).string() == topic ) {
					Json found = std::move( events[i] );
					events.erase( events.begin() + static_cast<std::ptrdiff_t>( i ) );
					return found;
				}
			}
			if ( std::chrono::steady_clock::now() >= deadline )
				return std::nullopt;
			std::optional<Json> message = next( server, 20 );
			if ( message && message->has( "method" ) )
				events.push_back( std::move( *message ) );
		}
	}
};

// Pumps until the server has seen the expected number of clients, or gives up.
void settle( Server& server, size_t clients ) {
	const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds( 2 );
	while ( server.clients() != clients && std::chrono::steady_clock::now() < deadline ) {
		server.pump();
		std::this_thread::sleep_for( std::chrono::milliseconds( 1 ) );
	}
	expect( server.clients() == clients, "the client count settles" );
}

[[nodiscard]] std::filesystem::path scratch( const char* name ) {
	const char* temp = std::getenv( "TMPDIR" );
	std::filesystem::path root =
		std::filesystem::path( temp ? temp : "/tmp" ) / ( "remote-test-" + std::to_string( ::getpid() ) );
	return root / name;
}

void testServer() {
	const std::filesystem::path path = scratch( "a.sock" );
	auto opened = Server::open( path, ServerConfig{}, Json::object().set( "host", "test" ) );
	expect( static_cast<bool>( opened ), "the server opens" );
	const std::unique_ptr<Server> server = std::move( opened ).value();

	struct stat info{};
	expect( ::stat( path.c_str(), &info ) == 0 && ( info.st_mode & 0777 ) == 0600, "socket is owner-only" );
	expect( ::stat( path.parent_path().c_str(), &info ) == 0 && ( info.st_mode & 0777 ) == 0700,
			"socket directory is owner-only" );
	expect( !static_cast<bool>( Server::open( path ) ), "a second host on the same socket is refused" );

	uint64_t deferredTicket = 0;
	int throws = 0;
	server->registry().add( Method{
		"demo.add", "Adds two numbers.", Access::Read,
		schema::object( { { "a", schema::anyNumber( "First." ) }, { "b", schema::anyNumber( "Second." ) } } ),
		schema::any(), []( const Json& params, Call& ) {
			return ok( Json::object().set( "sum", params.at( "a" ).number() + params.at( "b" ).number() ) );
		} } );
	server->registry().add( Method{ "demo.later", "Answers when the test resolves it.", Access::Read,
									schema::nothing(), schema::any(), [&]( const Json&, Call& call ) {
										deferredTicket = call.defer();
										return ok();
									} } );
	server->registry().add( Method{ "demo.throw", "Always throws.", Access::Write, schema::nothing(),
									schema::any(), [&]( const Json&, Call& ) -> Reply {
										++throws;
										throw std::runtime_error( "boom" );
									} } );
	server->registry().add( Method{ "demo.refuse", "Always refuses.", Access::Write, schema::nothing(),
									schema::any(), []( const Json&, Call& ) {
										return fail( code::refused, "Not while recording.",
													 Json::object().set( "recording", true ) );
									} } );
	const TopicId tick = server->registry().add( Topic{ "demo.tick", "A step ran.", schema::any() } );

	Wire first( path );
	settle( *server, 1 );

	// Calls, replies and errors.
	const Json hello =
		first.call( *server, "rpc.hello", Json::object().set( "name", "Studio" ).set( "kind", "editor" ) );
	expect( hello.at( "result" ).at( "protocol" ).integer() == kProtocolVersion &&
				hello.at( "result" ).at( "about" ).at( "host" ).string() == "test",
			"hello returns the protocol and host facts" );
	expect( first.call( *server, "demo.add", Json::object().set( "a", 2 ).set( "b", 0.5 ) )
					.at( "result" )
					.at( "sum" )
					.number() == 2.5,
			"a call returns its result" );
	const Json describe = first.call( *server, "rpc.describe" );
	expect( describe.at( "result" ).at( "methods" ).size() == 10, "catalog lists built-in and host methods" );
	expect( describe.at( "result" ).at( "topics" ).size() == 3, "catalog lists topics" );
	expect( first.call( *server, "rpc.ping" ).at( "result" ).isObject(), "ping answers" );

	const Json unknown = first.call( *server, "demo.nothing" );
	expect( unknown.at( "error" ).at( "code" ).integer() == code::methodNotFound, "unknown method" );
	const Json wrong = first.call( *server, "demo.add", Json::object().set( "a", "two" ).set( "b", 1 ) );
	expect( wrong.at( "error" ).at( "code" ).integer() == code::invalidParams &&
				wrong.at( "error" ).at( "message" ).string() == "params.a must be of type number",
			"invalid parameters name the field" );
	const Json refused = first.call( *server, "demo.refuse" );
	expect( refused.at( "error" ).at( "code" ).integer() == code::refused &&
				refused.at( "error" ).at( "data" ).at( "recording" ).boolean(),
			"a handler's error and its data reach the caller" );
	const Json thrown = first.call( *server, "demo.throw" );
	expect( thrown.at( "error" ).at( "code" ).integer() == code::internalError && throws == 1 &&
				thrown.at( "error" ).at( "message" ).string() == "demo.throw failed: boom",
			"a throwing handler becomes an error reply" );

	first.send( "this is not json" );
	expect( first.reply( *server ).at( "error" ).at( "code" ).integer() == code::parseError, "parse error" );
	first.send( R"({"id":1,"method":"rpc.ping"})" );
	expect( first.reply( *server ).at( "error" ).at( "code" ).integer() == code::invalidRequest,
			"a request without the version marker is invalid" );
	first.send( R"({"jsonrpc":"2.0","id":1.5,"method":"rpc.ping"})" );
	expect( first.reply( *server ).at( "error" ).at( "code" ).integer() == code::invalidRequest,
			"a fractional id is invalid" );
	first.send( R"({"jsonrpc":"2.0","id":"text-id","method":"rpc.ping","params":[1]})" );
	const Json badParams = first.reply( *server );
	expect( badParams.at( "error" ).at( "code" ).integer() == code::invalidParams &&
				badParams.at( "id" ).string() == "text-id",
			"array parameters are refused and a string id is echoed" );
	first.send( R"({"jsonrpc":"2.0","method":"demo.throw"})" );
	first.send( R"({"jsonrpc":"2.0","id":"after","method":"rpc.ping"})" );
	expect( first.reply( *server ).at( "id" ).string() == "after" && throws == 2,
			"a notification runs and gets no reply" );

	// Deferred replies.
	first.send( R"({"jsonrpc":"2.0","id":"wait","method":"demo.later"})" );
	first.send( R"({"jsonrpc":"2.0","id":"now","method":"rpc.ping"})" );
	expect( first.reply( *server ).at( "id" ).string() == "now" && deferredTicket != 0,
			"a deferred call does not hold up the next one" );
	server->resolve( deferredTicket, ok( Json::object().set( "done", true ) ) );
	const Json later = first.reply( *server );
	expect( later.at( "id" ).string() == "wait" && later.at( "result" ).at( "done" ).boolean(),
			"resolve delivers the deferred reply" );
	server->resolve( deferredTicket, ok() );

	// Topics.
	Wire second( path );
	settle( *server, 2 );
	(void)second.call( *server, "rpc.hello", Json::object().set( "name", "Agent" ).set( "kind", "agent" ) );
	expect( !server->wanted( tick ), "no one listens yet" );
	const Json subscribed = second.call(
		*server, "rpc.subscribe",
		Json::object().set( "topics",
							Json::array().push( "demo.tick" ).push( "rpc.clients" ).push( "rpc.activity" ) ) );
	expect( subscribed.at( "result" ).at( "topics" ).size() == 3 && server->wanted( tick ), "subscribed" );
	const Json noTopic = second.call( *server, "rpc.subscribe",
									  Json::object().set( "topics", Json::array().push( "demo.none" ) ) );
	expect( noTopic.at( "error" ).at( "message" ).string() ==
				"No topic is named demo.none. Topics are: rpc.clients, rpc.activity, demo.tick",
			"an unknown topic names the real ones" );

	server->publish( tick, Json::object().set( "tick", 7 ) );
	const std::optional<Json> ticked = second.event( *server, "demo.tick" );
	expect( ticked && ticked->at( "params" ).at( "tick" ).integer() == 7 && !ticked->has( "id" ),
			"a subscriber receives the notification" );
	(void)first.call( *server, "demo.add", Json::object().set( "a", 1 ).set( "b", 1 ) );
	expect( first.events.empty(), "a client that did not subscribe receives nothing" );
	const std::optional<Json> activity = second.event( *server, "rpc.activity" );
	expect( activity && activity->at( "params" ).at( "method" ).string() == "demo.add" &&
				activity->at( "params" ).at( "name" ).string() == "Studio" &&
				activity->at( "params" ).at( "ok" ).boolean(),
			"activity reports who called what" );

	const Json roster = second.call( *server, "rpc.clients" );
	expect( roster.at( "result" ).at( "clients" ).size() == 2 &&
				roster.at( "result" ).at( "clients" ).items()[1].at( "kind" ).string() == "agent",
			"roster lists both clients" );

	// A client that leaves with a call outstanding.
	first.send( R"({"jsonrpc":"2.0","id":"orphan","method":"demo.later"})" );
	(void)first.call( *server, "rpc.ping" );
	const uint64_t orphan = deferredTicket;
	first.shut();
	settle( *server, 1 );
	server->resolve( orphan, ok() );
	const std::optional<Json> left = second.event( *server, "rpc.clients" );
	expect( left.has_value(), "the remaining client hears about the departure" );

	(void)second.call( *server, "rpc.unsubscribe",
					   Json::object().set( "topics", Json::array().push( "demo.tick" ) ) );
	expect( !server->wanted( tick ), "unsubscribing clears the listener count" );

	// The idle path: clients attached, nothing queued, nothing published.
	for ( int i = 0; i < 50; ++i )
		server->pump();
	const uint64_t before = gAllocations.load( std::memory_order_relaxed );
	for ( int i = 0; i < 100000; ++i ) {
		server->pump();
		if ( server->wanted( tick ) )
			server->publish( tick, Json::object() );
	}
	expect( gAllocations.load( std::memory_order_relaxed ) == before, "an idle pump allocates nothing" );

	second.shut();
	settle( *server, 0 );
}

void testLimits() {
	const std::filesystem::path path = scratch( "b.sock" );

	// A socket file left behind by a host that died is replaced.
	{
		sockaddr_un address{};
		address.sun_family = AF_UNIX;
		const std::string text = path.string();
		std::filesystem::create_directories( path.parent_path() );
		std::memcpy( address.sun_path, text.data(), text.size() );
		const int stale = ::socket( AF_UNIX, SOCK_STREAM, 0 );
		expect( ::bind( stale, reinterpret_cast<const sockaddr*>( &address ), sizeof address ) == 0,
				"stale socket is created" );
		::close( stale );
	}

	ServerConfig config;
	config.maxRequestBytes = 4096;
	config.maxQueuedRequests = 4;
	config.pumpBudgetMicros = 50;
	auto opened = Server::open( path, config );
	expect( static_cast<bool>( opened ), "a stale socket file is replaced" );
	const std::unique_ptr<Server> server = std::move( opened ).value();
	int ran = 0;
	server->registry().add( Method{ "demo.slow", "Takes longer than the pump budget.", Access::Read,
									schema::nothing(), schema::any(), [&]( const Json&, Call& ) {
										++ran;
										std::this_thread::sleep_for( std::chrono::microseconds( 300 ) );
										return ok();
									} } );

	Wire wire( path );
	settle( *server, 1 );

	// More calls than the queue holds, sent while the host is not pumping.
	for ( int i = 0; i < 10; ++i )
		wire.send( Json::object().set( "jsonrpc", "2.0" ).set( "id", i ).set( "method", "demo.slow" ).text() );
	int busy = 0;
	std::string buffered;
	const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds( 2 );
	while ( busy < 6 && std::chrono::steady_clock::now() < deadline ) {
		pollfd watched{ wire.fd, POLLIN, 0 };
		if ( ::poll( &watched, 1, 5 ) <= 0 )
			continue;
		char chunk[4096];
		const ssize_t got = ::read( wire.fd, chunk, sizeof chunk );
		expect( got > 0, "busy replies arrive without a pump" );
		buffered.append( chunk, static_cast<size_t>( got ) );
		for ( size_t end = buffered.find( '\n' ); end != std::string::npos; end = buffered.find( '\n' ) ) {
			const Json message = parsed( std::string_view( buffered ).substr( 0, end ) );
			buffered.erase( 0, end + 1 );
			expect( message.at( "error" ).at( "code" ).integer() == code::busy,
					"overflow is reported as busy" );
			++busy;
		}
	}
	expect( busy == 6 && ran == 0, "calls past the queue limit are refused, and nothing ran" );

	// The budget lets one slow call through per pump; the rest wait their turn in order.
	server->pump();
	expect( ran == 1, "a pump stops once its budget is spent" );
	for ( int i = 0; i < 4; ++i )
		expect( wire.reply( *server ).at( "id" ).integer() == i, "queued calls finish in order" );
	expect( ran == 4, "every queued call ran once" );

	// A line longer than the limit ends the connection with an explanation.
	wire.send( std::string( 6000, 'x' ) );
	const std::optional<Json> tooLong = wire.next( *server );
	expect( tooLong && tooLong->at( "error" ).at( "code" ).integer() == code::invalidRequest,
			"an oversized line is refused" );
	expect( !wire.next( *server, 200 ).has_value(), "and the connection is closed" );
	settle( *server, 0 );

	const std::string longPath = ( scratch( "x" ).parent_path() / std::string( 120, 'p' ) ).string();
	expect( !static_cast<bool>( Server::open( longPath ) ), "a path too long for a socket is refused" );

	// Verify listen backlog scales with cfg_.maxClients (> 16 concurrent clients connect & ping cleanly)!
	{
		const std::filesystem::path hiPath = scratch( "high_clients.sock" );
		ServerConfig hiCfg{};
		hiCfg.maxClients = 32u;
		auto hiOpened = Server::open( hiPath, hiCfg );
		expect( static_cast<bool>( hiOpened ), "Server::open with maxClients=32 must succeed" );
		const std::unique_ptr<Server> hiServer = std::move( hiOpened ).value();
		std::vector<std::unique_ptr<Wire>> clients;
		clients.reserve( 24u );
		for ( size_t i = 0u; i < 24u; ++i )
			clients.push_back( std::make_unique<Wire>( hiPath ) );
		settle( *hiServer, 24u );
		const Json pingReply = clients.back()->call( *hiServer, "rpc.ping" );
		expect( pingReply.at( "result" ).isObject() && !pingReply.has( "error" ),
				"24th concurrent client (>16) must connect and complete rpc.ping cleanly" );
	}

	// reject() MUST enforce maxOutboxBytes and evict a peer flooding invalid lines without reading.
	{
		const std::filesystem::path outPath = scratch( "outbox_reject.sock" );
		ServerConfig outCfg{};
		outCfg.maxRequestBytes = 4096u;
		outCfg.maxOutboxBytes = 65536u;
		auto outOpened = Server::open( outPath, outCfg );
		expect( static_cast<bool>( outOpened ), "outbox-cap server opens" );
		const std::unique_ptr<Server> outServer = std::move( outOpened ).value();

		Wire flood( outPath );
		settle( *outServer, 1u );
		std::string badBatch;
		badBatch.reserve( 8000u );
		for ( int i = 0; i < 4000; ++i )
			badBatch += "x\n";
		size_t written = 0u;
		while ( written < badBatch.size() ) {
			const ssize_t n = ::write( flood.fd, badBatch.data() + written, badBatch.size() - written );
			if ( n <= 0 )
				break;
			written += static_cast<size_t>( n );
		}
		settle( *outServer, 0u );

		size_t totalRead = 0u;
		::fcntl( flood.fd, F_SETFL, ::fcntl( flood.fd, F_GETFL, 0 ) | O_NONBLOCK );
		char drainBuf[16384];
		for ( ;; ) {
			const ssize_t n = ::recv( flood.fd, drainBuf, sizeof drainBuf, 0 );
			if ( n > 0 )
				totalRead += static_cast<size_t>( n );
			else
				break;
		}
		expect( totalRead <= outCfg.maxOutboxBytes,
				"reject() MUST NOT buffer more than maxOutboxBytes before evicting peer" );
	}

	// Slow-draining subscriber reading small chunks across >256 KiB of published traffic compacts peer.out
	// cleanly.
	{
		const std::filesystem::path slowPath = scratch( "slow_drain.sock" );
		ServerConfig slowCfg{};
		slowCfg.maxOutboxBytes = 512u * 1024u;
		auto slowOpened = Server::open( slowPath, slowCfg );
		expect( static_cast<bool>( slowOpened ), "slow-drain server opens" );
		const std::unique_ptr<Server> slowServer = std::move( slowOpened ).value();
		const TopicId burstTopic =
			slowServer->registry().add( Topic{ "demo.burst", "Burst topic.", schema::any() } );

		Wire slow( slowPath );
		settle( *slowServer, 1u );
		const Json subReply = slow.call( *slowServer, "rpc.subscribe",
										 Json::object().set( "topics", Json::array().push( "demo.burst" ) ) );
		expect( !subReply.has( "error" ), "slow client subscribes" );

		const std::string blob( 4096u, 'a' );
		constexpr int kBurstCount = 80; // ~330 KiB total (> 64 KiB compaction threshold)
		int received = 0;
		for ( int i = 0; i < kBurstCount; ++i ) {
			slowServer->publish( burstTopic, Json::object().set( "seq", i ).set( "blob", blob ) );
			if ( ( i % 8 ) == 7 ) {
				for ( int k = 0; k < 8; ++k ) {
					auto ev = slow.event( *slowServer, "demo.burst", 2000 );
					expect( ev.has_value() && ev->at( "params" ).at( "seq" ).integer() == received,
							"slow-draining subscriber receives every published message in order" );
					++received;
				}
			}
		}
		expect( received == kBurstCount, "all burst notifications delivered cleanly across compaction" );
		const Json stillAlive = slow.call( *slowServer, "rpc.ping" );
		expect( !stillAlive.has( "error" ), "slow-draining client remains connected and responsive" );
	}
}

void testConfig( const std::string& root ) {
	const auto document = engine::core::parseConfigFile( root + "/Engine/Config/Remote/server_config.json" );
	expect( static_cast<bool>( document ), "the shipped config parses" );
	const auto loaded = ServerConfig::fromConfig( document.value().asObject(), "server_config.json" );
	expect( static_cast<bool>( loaded ), "the shipped config validates" );
	const ServerConfig shipped = loaded.value();
	const ServerConfig built{};
	expect( shipped.maxClients == built.maxClients && shipped.maxRequestBytes == built.maxRequestBytes &&
				shipped.maxQueuedRequests == built.maxQueuedRequests &&
				shipped.maxOutboxBytes == built.maxOutboxBytes &&
				shipped.pumpBudgetMicros == built.pumpBudgetMicros,
			"the shipped config mirrors the built-in defaults" );

	const auto bad =
		engine::core::parseConfigJson( R"({"schema_version":1,"max_clients":0,"max_request_bytes":1048576,)"
									   R"("max_queued_requests":256,"max_outbox_bytes":16777216,)"
									   R"("pump_budget_us":2000})" );
	expect( static_cast<bool>( bad ) &&
				!static_cast<bool>( ServerConfig::fromConfig( bad.value().asObject(), "bad" ) ),
			"an out-of-range value is refused" );
}

} // namespace

int main( int argc, char** argv ) {
	const std::string root = argc > 1 ? argv[1] : "OrraMetal";
	testJson();
	testSchema();
	testRegistry();
	testServer();
	testLimits();
	testConfig( root );
	std::error_code ignored;
	std::filesystem::remove_all( scratch( "x" ).parent_path(), ignored );
	std::printf( "RemoteProtocolTest: ALL PASSED\n" );
	return 0;
}
