#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Remote/Protocol.hpp"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <exception>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/un.h>
#include <unistd.h>

namespace engine::remote {

struct ServerConfig {
	uint32_t maxClients = 16u;
	uint32_t maxRequestBytes = 1u << 20;
	uint32_t maxQueuedRequests = 256u;
	uint32_t maxOutboxBytes = 16u << 20;
	uint32_t pumpBudgetMicros = 2000u;

	[[nodiscard]] static engine::core::ConfigResult<ServerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ServerConfig cfg{};
		cfg.maxClients = r.requireUint( "max_clients", 1u, 64u );
		cfg.maxRequestBytes = r.requireUint( "max_request_bytes", 1024u, 64u << 20 );
		cfg.maxQueuedRequests = r.requireUint( "max_queued_requests", 1u, 65536u );
		cfg.maxOutboxBytes = r.requireUint( "max_outbox_bytes", 65536u, 1u << 30 );
		cfg.pumpBudgetMicros = r.requireUint( "pump_budget_us", 50u, 1000000u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<ServerConfig>( std::move( st ).error() );
		return engine::core::configOk<ServerConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ServerConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ServerConfig>( "Remote/Server" );
	}
};

// Serves the remote protocol on a Unix domain socket that only the owning user can reach.
//
// One thread owns the sockets and parses incoming lines. Every method runs on the thread that calls
// pump(), which the host does between simulation steps, so handlers read and change host state without
// locks. With nothing queued pump() costs one atomic load and allocates nothing.
class Server {
public:
	using Clock = std::chrono::steady_clock;

	[[nodiscard]] static fx::Result<std::unique_ptr<Server>, Error>
	open( const std::filesystem::path& socketPath, ServerConfig config = {}, Json about = Json::object() ) {
		using Opened = fx::Result<std::unique_ptr<Server>, Error>;
		const std::string path = socketPath.string();
		sockaddr_un address{};
		if ( path.empty() || path.size() >= sizeof address.sun_path ) {
			return Opened::failure( Error{
				code::unavailable,
				"Socket path must be 1 to " + std::to_string( sizeof address.sun_path - 1 ) + " bytes: " + path,
				{} } );
		}
		address.sun_family = AF_UNIX;
		std::memcpy( address.sun_path, path.data(), path.size() );

		std::error_code ignored;
		if ( socketPath.has_parent_path() &&
			 std::filesystem::create_directories( socketPath.parent_path(), ignored ) )
			(void)::chmod( socketPath.parent_path().c_str(), S_IRWXU );

		// A socket file that still answers belongs to a live host. One that does not is left over.
		const int probe = ::socket( AF_UNIX, SOCK_STREAM, 0 );
		if ( probe < 0 )
			return Opened::failure( systemError( "socket" ) );
		const bool answered =
			::connect( probe, reinterpret_cast<const sockaddr*>( &address ), sizeof address ) == 0;
		::close( probe );
		if ( answered ) {
			return Opened::failure( Error{ code::unavailable, "Another host is already serving " + path, {} } );
		}
		(void)::unlink( path.c_str() );

		std::unique_ptr<Server> server( new Server( socketPath, config, std::move( about ) ) );
		server->listener_ = ::socket( AF_UNIX, SOCK_STREAM, 0 );
		if ( server->listener_ < 0 )
			return Opened::failure( systemError( "socket" ) );
		if ( ::bind( server->listener_, reinterpret_cast<const sockaddr*>( &address ), sizeof address ) != 0 )
			return Opened::failure( systemError( "bind" ) );
		server->bound_ = true;
		(void)::chmod( path.c_str(), S_IRUSR | S_IWUSR );
		if ( ::listen( server->listener_,
					   static_cast<int>( std::max<uint32_t>( server->config_.maxClients, 16u ) ) ) != 0 )
			return Opened::failure( systemError( "listen" ) );
		if ( ::pipe( server->wake_ ) != 0 )
			return Opened::failure( systemError( "pipe" ) );
		quiet( server->listener_ );
		quiet( server->wake_[0] );
		quiet( server->wake_[1] );
		server->thread_ = std::thread( [raw = server.get()] { raw->serve(); } );
		return Opened::success( std::move( server ) );
	}

	Server( const Server& ) = delete;
	Server& operator=( const Server& ) = delete;

	~Server() {
		stop_.store( true, std::memory_order_release );
		dirty_.store( true, std::memory_order_release );
		nudge();
		if ( thread_.joinable() )
			thread_.join();
		for ( const Peer& peer : peers_ )
			::close( peer.fd );
		for ( const int fd : { listener_, wake_[0], wake_[1] } ) {
			if ( fd >= 0 )
				::close( fd );
		}
		if ( bound_ )
			(void)::unlink( path_.c_str() );
	}

	[[nodiscard]] Registry& registry() noexcept { return registry_; }
	[[nodiscard]] const std::filesystem::path& path() const noexcept { return path_; }
	[[nodiscard]] size_t clients() const noexcept { return clients_.size(); }

	// Runs queued calls on the calling thread until none remain or the time budget is spent.
	void pump() {
		if ( !inboxReady_.load( std::memory_order_acquire ) && cursor_ == working_.size() )
			return;
		if ( cursor_ == working_.size() ) {
			working_.clear();
			cursor_ = 0;
			const std::lock_guard<std::mutex> lock( inboxLock_ );
			working_.swap( inbox_ );
			inboxReady_.store( false, std::memory_order_release );
		}
		const Clock::time_point deadline = Clock::now() + std::chrono::microseconds( config_.pumpBudgetMicros );
		while ( cursor_ < working_.size() ) {
			handle( working_[cursor_++] );
			if ( Clock::now() >= deadline )
				break;
		}
		nudge();
	}

	// True while at least one client listens to the topic. Check it before building a payload.
	[[nodiscard]] bool wanted( TopicId topic ) const noexcept {
		return topic < listeners_.size() && listeners_[topic] != 0;
	}

	void publish( TopicId topic, const Json& payload ) {
		if ( !wanted( topic ) )
			return;
		std::string line = "{\"jsonrpc\":\"2.0\",\"method\":";
		detail::writeJsonString( registry_.topics()[topic].name, line );
		line += ",\"params\":";
		payload.write( line );
		line += "}\n";
		for ( const Client& client : clients_ ) {
			if ( topic < client.subscribed.size() && client.subscribed[topic] )
				post( client.id, line );
		}
		nudge();
	}

	// Finishes a call whose handler deferred. A ticket whose client has left is dropped.
	void resolve( uint64_t ticket, Reply reply ) {
		for ( size_t i = 0; i < pending_.size(); ++i ) {
			if ( pending_[i].ticket != ticket )
				continue;
			const Pending done = std::move( pending_[i] );
			pending_.erase( pending_.begin() + static_cast<std::ptrdiff_t>( i ) );
			if ( done.hasId )
				respond( done.client, done.id, reply );
			record( done.client, done.method, static_cast<bool>( reply ), done.began );
			nudge();
			return;
		}
	}

private:
	struct Peer {
		int fd = -1;
		uint64_t id = 0;
		std::string in;
		std::string out;
		size_t sent = 0;
		bool closing = false;
	};

	struct Arrival {
		enum class Kind : uint8_t { Joined, Left, Request };
		Kind kind = Kind::Request;
		uint64_t client = 0;
		bool hasId = false;
		Json id;
		std::string method;
		Json params;
	};

	struct Departure {
		uint64_t client = 0;
		std::string line;
		bool close = false;
	};

	struct Client {
		uint64_t id = 0;
		std::string name = "unnamed";
		std::string kind = "tool";
		std::string version;
		int64_t joinedMillis = 0;
		std::vector<uint8_t> subscribed;
	};

	struct Pending {
		uint64_t ticket = 0;
		uint64_t client = 0;
		bool hasId = false;
		Json id;
		std::string method;
		Clock::time_point began;
	};

	Server( std::filesystem::path path, ServerConfig config, Json about )
		: path_( std::move( path ) ), config_( config ), about_( std::move( about ) ), opened_( Clock::now() ) {
		registerBuiltins();
	}

	[[nodiscard]] static Error systemError( const char* call ) {
		return Error{ code::unavailable, std::string( call ) + " failed: " + std::strerror( errno ), {} };
	}

	static void quiet( int fd ) noexcept {
		(void)::fcntl( fd, F_SETFL, ::fcntl( fd, F_GETFL, 0 ) | O_NONBLOCK );
		(void)::fcntl( fd, F_SETFD, FD_CLOEXEC );
	}

	void nudge() noexcept {
		if ( wake_[1] >= 0 && dirty_.exchange( false, std::memory_order_acq_rel ) ) {
			const char byte = 1;
			(void)::write( wake_[1], &byte, 1 );
		}
	}

	// --- Owner thread -------------------------------------------------------------------------------

	void post( uint64_t client, std::string line, bool close = false ) {
		{
			const std::lock_guard<std::mutex> lock( outboxLock_ );
			outbox_.push_back( Departure{ client, std::move( line ), close } );
		}
		dirty_.store( true, std::memory_order_release );
	}

	static void writeError( const Json& id, bool hasId, const Error& error, std::string& line ) {
		line = "{\"jsonrpc\":\"2.0\",\"id\":";
		if ( hasId )
			id.write( line );
		else
			line += "null";
		line += ",\"error\":{\"code\":";
		line += std::to_string( error.code );
		line += ",\"message\":";
		detail::writeJsonString( error.message, line );
		if ( !error.data.isNull() ) {
			line += ",\"data\":";
			error.data.write( line );
		}
		line += "}}\n";
	}

	void respond( uint64_t client, const Json& id, const Reply& reply ) {
		std::string line;
		if ( reply ) {
			line = "{\"jsonrpc\":\"2.0\",\"id\":";
			id.write( line );
			line += ",\"result\":";
			reply.value().write( line );
			line += "}\n";
		} else {
			writeError( id, true, reply.error(), line );
		}
		post( client, std::move( line ) );
	}

	[[nodiscard]] Client* client( uint64_t id ) noexcept {
		for ( Client& candidate : clients_ ) {
			if ( candidate.id == id )
				return &candidate;
		}
		return nullptr;
	}

	[[nodiscard]] Json roster() const {
		Json out = Json::array();
		for ( const Client& each : clients_ ) {
			out.push( Json::object()
						  .set( "id", each.id )
						  .set( "name", each.name )
						  .set( "kind", each.kind )
						  .set( "version", each.version )
						  .set( "joinedMillis", each.joinedMillis ) );
		}
		return out;
	}

	void announce() {
		if ( wanted( clientsTopic_ ) )
			publish( clientsTopic_, Json::object().set( "clients", roster() ) );
	}

	void record( uint64_t caller, std::string_view method, bool succeeded, Clock::time_point began ) {
		if ( !wanted( activityTopic_ ) || method.starts_with( "rpc." ) )
			return;
		const Client* who = client( caller );
		const auto micros =
			std::chrono::duration_cast<std::chrono::microseconds>( Clock::now() - began ).count();
		publish( activityTopic_, Json::object()
									 .set( "client", caller )
									 .set( "name", who ? std::string_view( who->name ) : std::string_view() )
									 .set( "kind", who ? std::string_view( who->kind ) : std::string_view() )
									 .set( "method", method )
									 .set( "ok", succeeded )
									 .set( "micros", static_cast<int64_t>( micros ) ) );
	}

	void handle( Arrival& arrival ) {
		if ( arrival.kind == Arrival::Kind::Joined ) {
			Client joined;
			joined.id = arrival.client;
			joined.joinedMillis =
				std::chrono::duration_cast<std::chrono::milliseconds>( Clock::now() - opened_ ).count();
			clients_.push_back( std::move( joined ) );
			announce();
			return;
		}
		if ( arrival.kind == Arrival::Kind::Left ) {
			for ( size_t i = 0; i < clients_.size(); ++i ) {
				if ( clients_[i].id != arrival.client )
					continue;
				for ( size_t topic = 0; topic < clients_[i].subscribed.size(); ++topic ) {
					if ( clients_[i].subscribed[topic] && topic < listeners_.size() )
						--listeners_[topic];
				}
				clients_.erase( clients_.begin() + static_cast<std::ptrdiff_t>( i ) );
				break;
			}
			std::erase_if( pending_,
						   [&]( const Pending& waiting ) { return waiting.client == arrival.client; } );
			announce();
			return;
		}

		queued_.fetch_sub( 1, std::memory_order_acq_rel );
		const Clock::time_point began = Clock::now();
		Call call;
		call.client = arrival.client;
		call.ticket = nextTicket_++;
		if ( const Client* who = client( arrival.client ) )
			call.clientName = who->name;
		const Reply reply = invoke( arrival, call );
		if ( call.deferred ) {
			pending_.push_back( Pending{ call.ticket, arrival.client, arrival.hasId, std::move( arrival.id ),
										 arrival.method, began } );
			return;
		}
		if ( arrival.hasId )
			respond( arrival.client, arrival.id, reply );
		record( arrival.client, arrival.method, static_cast<bool>( reply ), began );
	}

	[[nodiscard]] Reply invoke( const Arrival& arrival, Call& call ) {
		const Method* method = registry_.find( arrival.method );
		if ( !method ) {
			return fail( code::methodNotFound,
						 "No method is named " + arrival.method + ". Call rpc.describe for the list." );
		}
		if ( std::string problem = mismatch( method->params, arrival.params ); !problem.empty() )
			return fail( code::invalidParams, std::move( problem ) );
		// A handler that throws must not take the host down with it.
		try {
			return method->handler( arrival.params, call );
		} catch ( const std::exception& thrown ) {
			call.deferred = false;
			return fail( code::internalError, arrival.method + " failed: " + thrown.what() );
		} catch ( ... ) {
			call.deferred = false;
			return fail( code::internalError, arrival.method + " failed with an unknown error" );
		}
	}

	void registerBuiltins() {
		clientsTopic_ =
			registry_.add( Topic{ "rpc.clients", "Sent when a client joins, leaves or names itself.",
								  schema::object( { { "clients", schema::list( schema::any() ) } } ) } );
		activityTopic_ = registry_.add(
			Topic{ "rpc.activity", "Sent after each call another client makes, with who called what.",
				   schema::object( { { "client", schema::anyNumber() },
									 { "name", schema::string() },
									 { "kind", schema::string() },
									 { "method", schema::string() },
									 { "ok", schema::boolean() },
									 { "micros", schema::anyNumber() } } ) } );

		registry_.add( Method{ "rpc.describe",
							   "Lists every method and topic with its schema, plus facts about this host.",
							   Access::Read, schema::nothing(), schema::any(), [this]( const Json&, Call& ) {
								   Json out = registry_.describe();
								   out.set( "about", about_ );
								   out.set( "clients", static_cast<int64_t>( clients_.size() ) );
								   return ok( std::move( out ) );
							   } } );

		registry_.add( Method{
			"rpc.hello", "Names the calling client so other clients can see who is attached.", Access::Write,
			schema::object( { { "name", described( schema::string(), "Short product name.", 64 ) },
							  { "kind", schema::choice( { "editor", "agent", "tool", "test" },
														"What sort of client this is." ) },
							  { "version", described( schema::string(), "Client version.", 32 ), false } } ),
			schema::any(), [this]( const Json& params, Call& call ) {
				Client* self = client( call.client );
				if ( !self )
					return fail( code::cancelled, "The calling client has left." );
				self->name = params.at( "name" ).string();
				self->kind = params.at( "kind" ).string();
				self->version = params.at( "version" ).string();
				announce();
				return ok( Json::object()
							   .set( "client", call.client )
							   .set( "protocol", kProtocolVersion )
							   .set( "about", about_ ) );
			} } );

		registry_.add( Method{
			"rpc.clients", "Lists the attached clients.", Access::Read, schema::nothing(), schema::any(),
			[this]( const Json&, Call& ) { return ok( Json::object().set( "clients", roster() ) ); } } );

		registry_.add( Method{
			"rpc.ping", "Answers from the host's main loop, so a reply proves it is turning.", Access::Read,
			schema::nothing(), schema::any(), []( const Json&, Call& ) { return ok(); } } );

		const Json topicList = schema::object(
			{ { "topics", schema::list( schema::string(), "Topic names from rpc.describe." ) } } );
		registry_.add(
			Method{ "rpc.subscribe", "Starts sending the named topics to the calling client.", Access::Write,
					topicList, schema::any(),
					[this]( const Json& params, Call& call ) { return follow( params, call, true ); } } );
		registry_.add(
			Method{ "rpc.unsubscribe", "Stops sending the named topics to the calling client.", Access::Write,
					topicList, schema::any(),
					[this]( const Json& params, Call& call ) { return follow( params, call, false ); } } );
	}

	[[nodiscard]] static Json described( Json value, std::string_view description, int64_t longest ) {
		value.set( "maxLength", longest );
		return schema::described( std::move( value ), description );
	}

	[[nodiscard]] Reply follow( const Json& params, Call& call, bool on ) {
		Client* self = client( call.client );
		if ( !self )
			return fail( code::cancelled, "The calling client has left." );
		const size_t count = registry_.topics().size();
		for ( const Json& name : params.at( "topics" ).items() ) {
			if ( registry_.topic( name.string() ) == kNoTopic ) {
				std::string known;
				for ( const Topic& topic : registry_.topics() ) {
					if ( !known.empty() )
						known += ", ";
					known += topic.name;
				}
				return fail( code::invalidParams,
							 "No topic is named " + std::string( name.string() ) + ". Topics are: " + known );
			}
		}
		self->subscribed.resize( count, 0 );
		listeners_.resize( count, 0 );
		for ( const Json& name : params.at( "topics" ).items() ) {
			const TopicId topic = registry_.topic( name.string() );
			if ( on && !self->subscribed[topic] ) {
				self->subscribed[topic] = 1;
				++listeners_[topic];
			} else if ( !on && self->subscribed[topic] ) {
				self->subscribed[topic] = 0;
				--listeners_[topic];
			}
		}
		Json active = Json::array();
		for ( size_t topic = 0; topic < count; ++topic ) {
			if ( self->subscribed[topic] )
				active.push( registry_.topics()[topic].name );
		}
		return ok( Json::object().set( "topics", std::move( active ) ) );
	}

	// --- Socket thread ------------------------------------------------------------------------------

	void serve() {
		(void)::pthread_setname_np( "engine.remote" );
		std::vector<pollfd> watched;
		while ( !stop_.load( std::memory_order_acquire ) ) {
			watched.clear();
			watched.push_back( pollfd{ wake_[0], POLLIN, 0 } );
			watched.push_back( pollfd{ listener_, POLLIN, 0 } );
			for ( const Peer& peer : peers_ ) {
				const short events =
					static_cast<short>( POLLIN | ( peer.sent < peer.out.size() ? POLLOUT : 0 ) );
				watched.push_back( pollfd{ peer.fd, events, 0 } );
			}
			if ( ::poll( watched.data(), static_cast<nfds_t>( watched.size() ), -1 ) < 0 ) {
				if ( errno == EINTR )
					continue;
				break;
			}
			if ( watched[0].revents & POLLIN ) {
				char sink[64];
				while ( ::read( wake_[0], sink, sizeof sink ) > 0 ) {
				}
			}
			collect();
			for ( size_t i = 2; i < watched.size(); ++i ) {
				Peer& peer = peers_[i - 2];
				if ( watched[i].revents & POLLIN )
					receive( peer );
				else if ( watched[i].revents & ( POLLHUP | POLLERR | POLLNVAL ) )
					peer.closing = true;
			}
			for ( Peer& peer : peers_ )
				transmit( peer );
			if ( watched[1].revents & POLLIN )
				admit();
			reap();
		}
	}

	void enqueue( Arrival arrival ) {
		const std::lock_guard<std::mutex> lock( inboxLock_ );
		inbox_.push_back( std::move( arrival ) );
		inboxReady_.store( true, std::memory_order_release );
	}

	void admit() {
		for ( ;; ) {
			const int fd = ::accept( listener_, nullptr, nullptr );
			if ( fd < 0 )
				return;
			uid_t user = 0;
			gid_t group = 0;
			if ( ::getpeereid( fd, &user, &group ) != 0 || user != ::geteuid() ||
				 peers_.size() >= config_.maxClients ) {
				::close( fd );
				continue;
			}
			const int on = 1;
			(void)::setsockopt( fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on );
			quiet( fd );
			Peer peer;
			peer.fd = fd;
			peer.id = nextPeer_++;
			peers_.push_back( std::move( peer ) );
			Arrival joined;
			joined.kind = Arrival::Kind::Joined;
			joined.client = peers_.back().id;
			enqueue( std::move( joined ) );
		}
	}

	void reap() {
		for ( size_t i = 0; i < peers_.size(); ) {
			if ( !peers_[i].closing ) {
				++i;
				continue;
			}
			::close( peers_[i].fd );
			Arrival left;
			left.kind = Arrival::Kind::Left;
			left.client = peers_[i].id;
			peers_.erase( peers_.begin() + static_cast<std::ptrdiff_t>( i ) );
			enqueue( std::move( left ) );
		}
	}

	void appendOutbox( Peer& peer, std::string_view line ) {
		if ( peer.closing )
			return;
		const size_t pending = peer.out.size() - peer.sent;
		if ( line.size() > config_.maxOutboxBytes || pending > config_.maxOutboxBytes - line.size() ) {
			// A client that stops reading is dropped rather than left to grow without bound.
			peer.closing = true;
			return;
		}
		peer.out.append( line.data(), line.size() );
	}

	void collect() {
		std::vector<Departure> taken;
		{
			const std::lock_guard<std::mutex> lock( outboxLock_ );
			taken.swap( outbox_ );
		}
		for ( Departure& departure : taken ) {
			for ( Peer& peer : peers_ ) {
				if ( peer.id != departure.client || peer.closing )
					continue;
				appendOutbox( peer, departure.line );
				if ( departure.close )
					peer.closing = true;
				break;
			}
		}
	}

	void transmit( Peer& peer ) {
		while ( peer.sent < peer.out.size() ) {
			const ssize_t wrote =
				::send( peer.fd, peer.out.data() + peer.sent, peer.out.size() - peer.sent, 0 );
			if ( wrote > 0 ) {
				peer.sent += static_cast<size_t>( wrote );
				continue;
			}
			if ( wrote < 0 && ( errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR ) ) {
				if ( peer.sent > 0 && ( peer.sent >= 65536u || peer.sent >= peer.out.size() / 2u ) ) {
					peer.out.erase( 0, peer.sent );
					peer.sent = 0;
				}
				return;
			}
			peer.closing = true;
			return;
		}
		peer.out.clear();
		peer.sent = 0;
	}

	[[nodiscard]] bool drainIncomingLines( Peer& peer ) {
		// The limit applies to every line, whether or not its end has arrived yet.
		size_t start = 0;
		for ( ;; ) {
			const size_t end = peer.in.find( '\n', start );
			const size_t length = ( end == std::string::npos ? peer.in.size() : end ) - start;
			if ( length > config_.maxRequestBytes ) {
				reject( peer, Json(), false, code::invalidRequest,
						"A request line may be at most " + std::to_string( config_.maxRequestBytes ) +
							" bytes." );
				peer.in.clear();
				peer.closing = true;
				return false;
			}
			if ( end == std::string::npos )
				break;
			std::string_view line( peer.in.data() + start, end - start );
			if ( !line.empty() && line.back() == '\r' )
				line.remove_suffix( 1 );
			if ( !line.empty() )
				take( peer, line );
			if ( peer.closing ) {
				peer.in.clear();
				return false;
			}
			start = end + 1;
		}
		peer.in.erase( 0, start );
		return true;
	}

	void receive( Peer& peer ) {
		char buffer[65536];
		const size_t maxInCap = static_cast<size_t>( config_.maxRequestBytes ) + 2u;
		for ( ;; ) {
			if ( peer.closing )
				return;
			const size_t avail = ( peer.in.size() < maxInCap ) ? ( maxInCap - peer.in.size() ) : 1u;
			const size_t toRead = std::min( sizeof buffer, avail );
			const ssize_t got = ::recv( peer.fd, buffer, toRead, 0 );
			if ( got > 0 ) {
				peer.in.append( buffer, static_cast<size_t>( got ) );
				if ( !drainIncomingLines( peer ) )
					return;
				continue;
			}
			if ( got < 0 && errno == EINTR )
				continue;
			if ( got < 0 && ( errno == EAGAIN || errno == EWOULDBLOCK ) )
				break;
			peer.closing = true;
			break;
		}
	}

	void reject( Peer& peer, const Json& id, bool hasId, int32_t why, std::string message ) {
		std::string line;
		writeError( id, hasId, Error{ why, std::move( message ), {} }, line );
		appendOutbox( peer, line );
	}

	void take( Peer& peer, std::string_view line ) {
		fx::Result<Json, JsonError> parsed = Json::parse( line );
		if ( !parsed ) {
			reject( peer, Json(), false, code::parseError,
					"Request is not valid JSON at byte " + std::to_string( parsed.error().offset ) + ": " +
						parsed.error().message );
			return;
		}
		const Json& message = parsed.value();
		const Json& id = message.at( "id" );
		const bool hasId = message.has( "id" );
		const bool goodId = !hasId || id.isString() || id.isInt();
		if ( !message.isObject() || message.at( "jsonrpc" ).string() != "2.0" || !goodId ) {
			reject( peer, Json(), false, code::invalidRequest,
					"A request is an object with \"jsonrpc\":\"2.0\", a string \"method\" and a string or "
					"integer \"id\"." );
			return;
		}
		// The host never sends requests, so a message without a method is a stray reply and is ignored.
		if ( !message.at( "method" ).isString() )
			return;
		const Json& params = message.at( "params" );
		if ( !params.isNull() && !params.isObject() ) {
			if ( hasId )
				reject( peer, id, true, code::invalidParams, "params must be an object." );
			return;
		}
		if ( queued_.load( std::memory_order_acquire ) >= config_.maxQueuedRequests ) {
			if ( hasId )
				reject( peer, id, true, code::busy, "The host has too many calls waiting. Try again." );
			return;
		}
		queued_.fetch_add( 1, std::memory_order_acq_rel );
		Arrival arrival;
		arrival.kind = Arrival::Kind::Request;
		arrival.client = peer.id;
		arrival.hasId = hasId;
		arrival.id = id;
		arrival.method = std::string( message.at( "method" ).string() );
		arrival.params = params.isNull() ? Json::object() : params;
		enqueue( std::move( arrival ) );
	}

	std::filesystem::path path_;
	ServerConfig config_;
	Json about_;
	Clock::time_point opened_;

	// Shared between the two threads.
	std::mutex inboxLock_;
	std::vector<Arrival> inbox_;
	std::atomic<bool> inboxReady_{ false };
	std::atomic<uint32_t> queued_{ 0 };
	std::mutex outboxLock_;
	std::vector<Departure> outbox_;
	std::atomic<bool> dirty_{ false };
	std::atomic<bool> stop_{ false };

	// Owner thread.
	Registry registry_;
	std::vector<Client> clients_;
	std::vector<uint32_t> listeners_;
	std::vector<Pending> pending_;
	std::vector<Arrival> working_;
	size_t cursor_ = 0;
	uint64_t nextTicket_ = 1;
	TopicId clientsTopic_ = kNoTopic;
	TopicId activityTopic_ = kNoTopic;

	// Socket thread.
	std::vector<Peer> peers_;
	uint64_t nextPeer_ = 1;
	std::thread thread_;
	int listener_ = -1;
	int wake_[2] = { -1, -1 };
	bool bound_ = false;
};

} // namespace engine::remote
