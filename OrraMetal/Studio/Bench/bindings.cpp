// The bindings: one small program that runs whatever the files in Bindings/ bind, and serves it over the
// engine's remote protocol on a socket beside the bench's, the stage's and the game's.
//
//   orra-bind [socket path]        Saved/OrraMetal/Remote/bind.sock when left out
//
// It is two processes of the one program. The first keeps the socket. The second does the work, and is started
// again whenever it has been lost: a subsystem that is handed something it never expected may loop for ever, or
// end the process it is in, and that must cost a person one answer and not the rest of the bindings.
//
// Nothing is kept between calls, and it ends by itself ten minutes after the last client has gone.

#include "Run.hpp"

#include "Engine/Remote/Server.hpp"

#include <array>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <deque>
#include <exception>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <mach-o/dyld.h>
#include <poll.h>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

extern "C" {
extern char** environ;
void* objc_autoreleasePoolPush( void );
void objc_autoreleasePoolPop( void* );
}

namespace orra::bench {

std::vector<Domain>& bound() {
	static std::vector<Domain> all;
	return all;
}

// The files that are not in this program, and why, as the build found them: a list of {domain, file, problem,
// headers} in JSON. The build writes the source that says so.
extern const char* const missingDomains;

namespace {

std::atomic<bool> stopping{ false };

void stop( int ) {
	stopping.store( true );
}

// The line between the two processes. The one that works finds its end of it here.
constexpr int workersLink = 3;

[[nodiscard]] bool writeLine( int to, std::string line ) {
	line += '\n';
	for ( size_t at = 0; at < line.size(); ) {
		const ssize_t wrote = ::write( to, line.data() + at, line.size() - at );
		if ( wrote > 0 )
			at += size_t( wrote );
		else if ( wrote < 0 && ( errno == EAGAIN || errno == EINTR ) )
			std::this_thread::sleep_for( std::chrono::milliseconds( 1 ) );
		else
			return false;
	}
	return true;
}

// Takes the next whole line out of what has arrived, when there is one.
[[nodiscard]] bool takeLine( std::string& arrived, std::string& line ) {
	const size_t end = arrived.find( '\n' );
	if ( end == std::string::npos )
		return false;
	line = arrived.substr( 0, end );
	arrived.erase( 0, end + 1 );
	return true;
}

// What an Objective-C++ binding leaves for later is let go of after each request.
struct Pool {
	void* pool = objc_autoreleasePoolPush();
	Pool() = default;
	Pool( const Pool& ) = delete;
	Pool& operator=( const Pool& ) = delete;
	~Pool() { objc_autoreleasePoolPop( pool ); }
};

// --- The one that works ------------------------------------------------------------------------------

class Worker {
public:
	Worker() : project_( std::filesystem::current_path() ) {
		if ( auto read = Json::parse( missingDomains ); read && read.value().isArray() )
			missing_ = std::move( read ).value();
		for ( const Domain& domain : bound() ) {
			// "Physics.Fluid.cpp" is of the domain Physics.
			const std::string file = std::filesystem::path( domain.file ).filename().string();
			const std::string name = file.substr( 0, file.find( '.' ) );
			const size_t before = bindings_.all.size();
			try {
				domain.tell( bindings_ );
			} catch ( const std::exception& problem ) {
				// What it had said before that is not to be relied on.
				while ( bindings_.all.size() > before )
					bindings_.all.pop_back();
				missing_.push( Json::object().set( "domain", name ).set( "file", file ).set( "problem", problem.what() ) );
			}
			domains_.resize( bindings_.all.size(), name );
		}
	}

	[[nodiscard]] remote::Reply answer( const std::string& method, const Json& params ) {
		try {
			if ( method == "bind.list" )
				return remote::ok( list() );
			const std::string id( params.at( "id" ).string() );
			for ( const Binding& binding : bindings_.all ) {
				if ( idOf( binding.card() ) != id )
					continue;
				Runner runner( binding.card(), project_ );
				return remote::ok( method == "bind.describe" ? runner.described() : runner.run( params ) );
			}
			return remote::fail( remote::code::invalidParams, "There is no binding " + id );
		} catch ( const Wrong& problem ) {
			return remote::fail( remote::code::invalidParams, problem.what() );
		} catch ( const std::exception& problem ) {
			return remote::fail( remote::code::unavailable, problem.what() );
		}
	}

private:
	[[nodiscard]] Json list() {
		Json cards = Json::array();
		std::set<std::string> seen;
		for ( size_t i = 0; i < bindings_.all.size(); ++i ) {
			const Card& card = bindings_.all[i].card();
			Json each = Runner( card, project_ ).listed( domains_[i] );
			if ( !seen.insert( idOf( card ) ).second )
				each.set( "fault", "shares its id with another: give it a name of its own" );
			cards.push( std::move( each ) );
		}
		return Json::object().set( "bindings", std::move( cards ) ).set( "missing", missing_ );
	}

	Project project_;
	Bindings bindings_;
	// Which file each binding came from.
	std::vector<std::string> domains_;
	Json missing_ = Json::array();
};

[[noreturn]] void work() {
	// The game and the editor come first on this machine.
	(void)::nice( 5 );
	{
		Worker worker;
		std::string arrived, line;
		std::array<char, 1 << 16> chunk{};
		for ( ;; ) {
			const ssize_t count = ::read( workersLink, chunk.data(), chunk.size() );
			if ( count < 0 && errno == EINTR )
				continue;
			if ( count <= 0 )
				break;
			arrived.append( chunk.data(), size_t( count ) );
			while ( takeLine( arrived, line ) ) {
				const Pool pool;
				const auto asked = Json::parse( line );
				const remote::Reply reply =
					asked ? worker.answer( std::string( asked.value().at( "method" ).string() ), asked.value().at( "params" ) )
						  : remote::fail( remote::code::internalError, "A request arrived damaged" );
				const Json told = reply ? Json::object().set( "ok", reply.value() )
										: Json::object().set( "code", reply.error().code ).set( "message", reply.error().message );
				if ( !writeLine( workersLink, told.text() ) )
					::_exit( 0 );
			}
		}
	}
	// Some subsystems keep threads of their own, which nothing here could wait for.
	::_exit( 0 );
}

// --- The one that keeps the socket -------------------------------------------------------------------

// Hands requests to the process that works, one after another, and gives its answers back.
class Workshop {
public:
	Workshop() = default;
	Workshop( const Workshop& ) = delete;
	Workshop& operator=( const Workshop& ) = delete;
	~Workshop() { end(); }

	void ask( uint64_t ticket, const std::string& method, const Json& params ) {
		waiting_.push_back( { ticket, Json::object().set( "method", method ).set( "params", params ).text() } );
		send();
	}
	[[nodiscard]] bool busy() const noexcept { return !waiting_.empty(); }

	// Waits a moment for what the other says, and passes it on.
	void attend( remote::Server& server, int milliseconds ) {
		if ( !pid_ ) {
			std::this_thread::sleep_for( std::chrono::milliseconds( milliseconds ) );
			return;
		}
		std::array<pollfd, 2> ends{ { { link_, POLLIN, 0 }, { errors_, POLLIN, 0 } } };
		(void)::poll( ends.data(), ends.size(), milliseconds );
		bool gone = false;
		std::array<char, 1 << 16> chunk{};
		for ( ;; ) {
			const ssize_t count = ::read( errors_, chunk.data(), chunk.size() );
			if ( count <= 0 )
				break;
			std::fwrite( chunk.data(), 1, size_t( count ), stderr );
			said_.append( chunk.data(), size_t( count ) );
			if ( said_.size() > 4096 )
				said_.erase( 0, said_.size() - 4096 );
		}
		for ( ;; ) {
			const ssize_t count = ::read( link_, chunk.data(), chunk.size() );
			if ( count > 0 ) {
				arrived_.append( chunk.data(), size_t( count ) );
				continue;
			}
			gone = count == 0;
			break;
		}
		std::string line;
		while ( takeLine( arrived_, line ) )
			heard( server, line );
		if ( gone )
			lost( server, ended() );
		else if ( sent_ && Clock::now() > deadline_ )
			lost( server, "It did not finish, and was stopped after " + std::to_string( int( patience ) ) + " seconds" );
	}

private:
	struct Asked {
		uint64_t ticket;
		std::string line;
	};
	// A run stops itself after two seconds. One that is still silent a while after that never will.
	static constexpr double patience = 5., longPatience = 90.;

	void send() {
		if ( sent_ || waiting_.empty() )
			return;
		if ( !pid_ )
			begin();
		sent_ = pid_ && writeLine( link_, waiting_.front().line );
		deadline_ = Clock::now() + std::chrono::milliseconds( int( 1000. * patience ) );
	}

	void heard( remote::Server& server, const std::string& line ) {
		auto read = Json::parse( line );
		if ( !read || waiting_.empty() )
			return;
		Json told = std::move( read ).value();
		if ( told.has( "busy" ) ) {
			deadline_ = Clock::now() + std::chrono::milliseconds( int( 1000. * longPatience ) );
			return;
		}
		finish( server, told.has( "ok" ) ? remote::ok( told.at( "ok" ) )
										 : remote::fail( int32_t( told.at( "code" ).integer( remote::code::internalError ) ),
														 std::string( told.at( "message" ).string() ) ) );
	}

	void finish( remote::Server& server, remote::Reply reply ) {
		const uint64_t ticket = waiting_.front().ticket;
		waiting_.pop_front();
		sent_ = false;
		server.resolve( ticket, std::move( reply ) );
		send();
	}

	void lost( remote::Server& server, const std::string& why ) {
		end();
		if ( waiting_.empty() )
			return;
		if ( !sent_ ) {
			send();
			return;
		}
		finish( server, remote::fail( remote::code::unavailable, why ) );
	}

	// How it ended, with the last thing it said, which for a failed assertion is the assertion.
	[[nodiscard]] std::string ended() {
		int status = 0;
		std::string out = "It ended the program it runs in";
		if ( ::waitpid( pid_, &status, 0 ) == pid_ ) {
			pid_ = 0;
			if ( WIFSIGNALED( status ) )
				out += std::string( ": " ) + ::strsignal( WTERMSIG( status ) );
		}
		while ( !said_.empty() && said_.back() == '\n' )
			said_.pop_back();
		const size_t last = said_.rfind( '\n' );
		const std::string line = last == std::string::npos ? said_ : said_.substr( last + 1 );
		return line.empty() ? out : out + ". " + line;
	}

	void begin() {
		int pair[2] = { -1, -1 }, errors[2] = { -1, -1 };
		if ( ::socketpair( AF_UNIX, SOCK_STREAM, 0, pair ) || ::pipe( errors ) )
			return;
		std::array<char, 4096> self{};
		uint32_t size = uint32_t( self.size() );
		(void)_NSGetExecutablePath( self.data(), &size );
		char flag[] = "--work";
		char* arguments[] = { self.data(), flag, nullptr };
		posix_spawn_file_actions_t files;
		posix_spawn_file_actions_init( &files );
		posix_spawn_file_actions_adddup2( &files, pair[1], workersLink );
		// Whatever a subsystem prints is for the log, and must not get into the answers.
		posix_spawn_file_actions_adddup2( &files, errors[1], STDOUT_FILENO );
		posix_spawn_file_actions_adddup2( &files, errors[1], STDERR_FILENO );
		posix_spawn_file_actions_addopen( &files, STDIN_FILENO, "/dev/null", O_RDONLY, 0 );
		posix_spawnattr_t how;
		posix_spawnattr_init( &how );
		posix_spawnattr_setflags( &how, POSIX_SPAWN_CLOEXEC_DEFAULT );
		const int failed = ::posix_spawn( &pid_, self.data(), &files, &how, arguments, environ );
		posix_spawn_file_actions_destroy( &files );
		posix_spawnattr_destroy( &how );
		::close( pair[1] );
		::close( errors[1] );
		if ( failed ) {
			pid_ = 0;
			::close( pair[0] );
			::close( errors[0] );
			std::fprintf( stderr, "The part that works did not start: %s\n", std::strerror( failed ) );
			return;
		}
		link_ = pair[0];
		errors_ = errors[0];
		(void)::fcntl( link_, F_SETFL, O_NONBLOCK );
		(void)::fcntl( errors_, F_SETFL, O_NONBLOCK );
		arrived_.clear();
		said_.clear();
	}

	void end() {
		if ( pid_ ) {
			(void)::kill( pid_, SIGKILL );
			int status = 0;
			(void)::waitpid( pid_, &status, 0 );
			pid_ = 0;
		}
		for ( int* each : { &link_, &errors_ } ) {
			if ( *each >= 0 )
				::close( *each );
			*each = -1;
		}
	}

	pid_t pid_ = 0;
	int link_ = -1, errors_ = -1;
	std::string arrived_, said_;
	std::deque<Asked> waiting_;
	bool sent_ = false;
	Clock::time_point deadline_;
};

} // namespace

void busy( std::string_view with ) {
	wasBusy = true;
	(void)writeLine( workersLink, Json::object().set( "busy", with ).text() );
}

} // namespace orra::bench

int main( int count, char** arguments ) {
	using namespace orra::bench;
	std::signal( SIGPIPE, SIG_IGN );
	if ( count > 1 && std::string_view( arguments[1] ) == "--work" )
		work();
	std::error_code ignored;
	const std::filesystem::path root = std::filesystem::current_path( ignored );
	const std::filesystem::path socket = count > 1 ? std::filesystem::path( arguments[1] )
												   : root / "Saved" / "OrraMetal" / "Remote" / "bind.sock";
	std::signal( SIGINT, stop );
	std::signal( SIGTERM, stop );

	auto opened = remote::Server::open( socket, remote::ServerConfig{},
										Json::object()
											.set( "engine", "OrraMetal" )
											.set( "game", "Bindings" )
											.set( "bindings", true )
											.set( "pid", int64_t( ::getpid() ) )
											.set( "root", root.string() )
											.set( "socket", socket.string() ) );
	if ( !opened ) {
		std::fprintf( stderr, "The bindings did not open: %s\n", opened.error().message.c_str() );
		return 1;
	}
	const std::unique_ptr<remote::Server> server = std::move( opened ).value();
	Registry& methods = server->registry();
	Workshop workshop;
	const auto handed = [&workshop]( const char* method ) {
		return [&workshop, method]( const Json& params, Call& call ) {
			workshop.ask( call.defer(), method, params );
			return remote::ok();
		};
	};

	methods.add( Method{ "bind.list",
						 "Lists the subsystems that can be run by themselves: the engine's id and header of each, one "
						 "sentence on what is seen, whether it moves over time, and what its first chart runs along. "
						 "Also the domains whose file did not compile, each with its first error.",
						 Access::Read, schema::nothing(), schema::any(), handed( "bind.list" ) } );
	methods.add( Method{
		"bind.describe",
		"Says what a binding is made of. Its inputs and its config are rules, as stage.kinds gives a kind's: every "
		"field with its type, usual value, limits, unit and choices, read from the engine as built. The answer is "
		"described the same way. The config's values are the project's own, its limits are the loader's, and the "
		"presets that change it are listed.",
		Access::Read, schema::object( { { "id", schema::string( "As bind.list gives it." ) } } ), schema::any(),
		handed( "bind.describe" ) } );
	const Json number = schema::anyNumber();
	methods.add( Method{
		"bind.run",
		"Runs a subsystem once and answers with everything that came out, in the names of the engine's own types. With "
		"along, also every number of the answer as a curve over that input, and with against as well, one number as a "
		"grid over two. Something that moves over time is run for a while, and its curves are over the seconds. "
		"Nothing is kept: the same request gives the same answer. A run is stopped after two seconds and says how "
		"far it got. What the engine would not do is said in its own words under faults.",
		Access::Read,
		schema::object(
			{ { "id", schema::string( "As bind.list gives it." ) },
			  { "input", schema::any( "The inputs that differ from their usual values, as bind.describe names them." ), false },
			  { "config", schema::any( "The config values to try, by the keys of its file, over the project's own." ), false },
			  { "preset", schema::string( "A preset to lay under them, by its id." ), false },
			  { "along", schema::string( "A number of the input, or of the config as config.<key>, to draw every number "
										 "of the answer along." ),
				false },
			  { "from", number, false },
			  { "to", number, false },
			  { "points", schema::integer( 2, mostPoints, "How many places along it. 160 when left out." ), false },
			  { "against", schema::string( "A second one, for a grid." ), false },
			  { "fromAgainst", number, false },
			  { "toAgainst", number, false },
			  { "columns", schema::integer( 2, mostCells, "48 when left out." ), false },
			  { "rows", schema::integer( 2, mostCells, "48 when left out." ), false },
			  { "number", schema::string( "Which number of the answer the grid is of." ), false },
			  { "seconds", schema::number( 0., 36000., "How long a performance lasts." ), false },
			  { "rate", schema::number( 0., 100000., "Its steps a second." ), false },
			  { "over", schema::any( "Inputs that change during a performance: for each name, a list of {at, value}. "
									 "Left out, they are the binding's own." ),
				false },
			  { "at", schema::anyNumber( "The second whose whole answer is wanted. The last one when left out." ), false },
			  { "timed", schema::boolean( "Also say how long the engine's calls took here, which is the one thing that "
										  "differs from one asking to the next." ),
				false } } ),
		schema::any(), handed( "bind.run" ) } );
	methods.add( Method{ "bind.quit", "Ends the program.", Access::Destructive, schema::nothing(), schema::any(),
						 []( const Json&, Call& ) {
							 stop( 0 );
							 return remote::ok( Json::object().set( "quitting", true ) );
						 } } );
	std::fprintf( stderr, "Bindings listening on %s\n", socket.c_str() );

	auto alone = Clock::now();
	while ( !stopping.load() ) {
		const auto now = Clock::now();
		server->pump();
		if ( server->clients() )
			alone = now;
		else if ( now - alone > std::chrono::minutes( 10 ) )
			break;
		// While something is being worked out this wakes as soon as there is an answer.
		workshop.attend( *server, workshop.busy() ? 2 : 10 );
	}
	// An answer already on its way out, such as the one to bind.quit, is given a moment to leave.
	std::this_thread::sleep_for( std::chrono::milliseconds( 60 ) );
	return 0;
}
