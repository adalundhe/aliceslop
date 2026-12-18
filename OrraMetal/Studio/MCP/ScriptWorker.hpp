#pragma once

#include "Json.hpp"
#include "Workspace.hpp"

#include <JavaScriptCore/JavaScriptCore.h>

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <unistd.h>
#include <utility>

extern "C" {
int sandbox_init( const char* profile, uint64_t flags, char** errorbuf );
void sandbox_free_error( char* errorbuf );
int sandbox_check( pid_t pid, const char* operation, int type, ... );
}

namespace orra::mcp {

// Pure C++20 JavaScriptCore sandboxed child worker (--script-worker).
// Speaks the exact JSON-line pipe protocol expected by both C++ ScriptRunner and Swift OrraScript.
class ScriptWorker {
	static constexpr const char* kSandboxProfile =
		"(version 1)(allow default)(deny network*)(deny file-write*)(deny process-exec*)(deny process-fork)";

	static constexpr const char* kPrelude = R"JS(
(() => {
  const call = globalThis.__call, log = globalThis.__log, done = globalThis.__done, fail = globalThis.__fail;
  for (const name of ['__call', '__log', '__done', '__fail']) delete globalThis[name];
  const describe = (problem) => {
    if (!(problem instanceof Error)) return show(problem);
    let text = (problem.name || 'Error') + ': ' + problem.message;
    if (problem.method === undefined && typeof problem.line === 'number') text += ' (line ' + problem.line + ')';
    return text;
  };
  const show = (value) => {
    if (typeof value === 'string') return value;
    if (value instanceof Error) return describe(value);
    try {
      const text = JSON.stringify(value);
      return text === undefined ? String(value) : text;
    } catch (problem) {
      return String(value);
    }
  };
  const console = {};
  for (const level of ['log', 'info', 'warn', 'error', 'debug']) {
    console[level] = (...parts) => { log(parts.map(show).join(' ')); };
  }
  globalThis.console = console;
  const pending = new Map();
  const invoke = (method, params) => new Promise((resolve, reject) => {
    const text = JSON.stringify(params === undefined || params === null ? {} : params);
    if (text === undefined || text[0] !== '{') {
      throw new TypeError(method + ' takes one object of named parameters, such as { ticks: 12 }.');
    }
    pending.set(call(String(method), text), { method, resolve, reject });
  });
  globalThis.__settle = (id, okText, message, code) => {
    const entry = pending.get(id);
    if (!entry) return;
    pending.delete(id);
    if (message === null || message === undefined) {
      entry.resolve(JSON.parse(okText));
      return;
    }
    const problem = new Error(entry.method + ': ' + message);
    problem.method = entry.method;
    if (code !== null && code !== undefined) problem.code = code;
    entry.reject(problem);
  };
  globalThis.__start = (source, apiName, namesText, globalsText, librariesText) => {
    delete globalThis.__start;
    const values = JSON.parse(globalsText);
    for (const key of Object.keys(values)) globalThis[key] = values[key];
    const libraries = JSON.parse(librariesText);
    for (const name of Object.keys(libraries)) {
      const library = {};
      for (const each of libraries[name]) library[each] = (params) => invoke(name + '.' + each, params);
      globalThis[name] = Object.freeze(library);
    }
    if (apiName) {
      const root = { call: (method, params) => invoke(method, params) };
      for (const name of JSON.parse(namesText)) {
        const parts = name.split('.');
        let at = root;
        for (let i = 0; i + 1 < parts.length; i += 1) at = at[parts[i]] = at[parts[i]] || {};
        at[parts[parts.length - 1]] = (params) => invoke(name, params);
      }
      globalThis[apiName] = root;
    }
    let entry;
    try {
      entry = (0, eval)('(' + source + '\n)');
    } catch (problem) {
      fail(describe(problem));
      return;
    }
    if (typeof entry !== 'function') {
      fail('The code must be one function, for example: async () => { return 1; }');
      return;
    }
    Promise.resolve().then(() => entry()).then(
      (value) => {
        let text;
        try {
          text = JSON.stringify(value === undefined ? null : value);
        } catch (problem) {
          fail('The returned value cannot be written as JSON. ' + describe(problem));
          return;
        }
        done(text === undefined ? 'null' : text);
      },
      (problem) => { fail(describe(problem)); }
    );
  };
})();
)JS";

	struct State {
		int32_t nextCall = 1;
		int outstanding = 0;
		bool finished = false;
	};

	static State& state() noexcept {
		static State s{};
		return s;
	}

	static void sendLine( const std::string& line ) noexcept {
		std::string framed = line + "\n";
		(void)writeAllFd( STDOUT_FILENO, framed.data(), framed.size() );
	}

	static std::string failureLine( const std::string& text ) {
		return Json::pairs( { { "done", Json::pairs( { { "error", text } } ) } } ).serialize();
	}

	static std::string jsToUtf8( JSContextRef ctx, JSValueRef val ) {
		if ( !val ) return "";
		JSStringRef jsStr = JSValueToStringCopy( ctx, val, nullptr );
		if ( !jsStr ) return "";
		size_t maxBytes = JSStringGetMaximumUTF8CStringSize( jsStr );
		std::string out( maxBytes, '\0' );
		size_t written = JSStringGetUTF8CString( jsStr, out.data(), maxBytes );
		JSStringRelease( jsStr );
		if ( written > 0 ) out.resize( written - 1 );
		else out.clear();
		return out;
	}

	static JSValueRef makeJsString( JSContextRef ctx, const std::string& s ) {
		JSStringRef ref = JSStringCreateWithUTF8CString( s.c_str() );
		JSValueRef val = JSValueMakeString( ctx, ref );
		JSStringRelease( ref );
		return val;
	}

	static void setGlobalFunction( JSContextRef ctx, JSObjectRef global, const char* name, JSObjectCallAsFunctionCallback cb ) {
		JSStringRef fnName = JSStringCreateWithUTF8CString( name );
		JSObjectRef fn = JSObjectMakeFunctionWithCallback( ctx, fnName, cb );
		JSObjectSetProperty( ctx, global, fnName, fn, kJSPropertyAttributeNone, nullptr );
		JSStringRelease( fnName );
	}

	static JSValueRef cbCall( JSContextRef ctx, JSObjectRef, JSObjectRef, size_t argc, const JSValueRef argv[], JSValueRef* ) {
		std::string method = ( argc > 0 ) ? jsToUtf8( ctx, argv[0] ) : "";
		std::string params = ( argc > 1 ) ? jsToUtf8( ctx, argv[1] ) : "{}";
		auto& st = state();
		int32_t id = st.nextCall++;
		st.outstanding += 1;
		sendLine( "{\"call\":{\"id\":" + std::to_string( id ) +
				  ",\"method\":" + Json::string( method ).serialize() +
				  ",\"params\":" + params + "}}" );
		return JSValueMakeNumber( ctx, static_cast<double>( id ) );
	}

	static JSValueRef cbLog( JSContextRef ctx, JSObjectRef, JSObjectRef, size_t argc, const JSValueRef argv[], JSValueRef* ) {
		std::string text = ( argc > 0 ) ? jsToUtf8( ctx, argv[0] ) : "";
		sendLine( Json::pairs( { { "log", text } } ).serialize() );
		return JSValueMakeUndefined( ctx );
	}

	static JSValueRef cbDone( JSContextRef ctx, JSObjectRef, JSObjectRef, size_t argc, const JSValueRef argv[], JSValueRef* ) {
		std::string text = ( argc > 0 ) ? jsToUtf8( ctx, argv[0] ) : "null";
		state().finished = true;
		sendLine( "{\"done\":{\"ok\":" + text + "}}" );
		return JSValueMakeUndefined( ctx );
	}

	static JSValueRef cbFail( JSContextRef ctx, JSObjectRef, JSObjectRef, size_t argc, const JSValueRef argv[], JSValueRef* ) {
		std::string text = ( argc > 0 ) ? jsToUtf8( ctx, argv[0] ) : "unknown error";
		state().finished = true;
		sendLine( failureLine( text ) );
		return JSValueMakeUndefined( ctx );
	}

	static std::pair<std::string, std::string> confine() {
		char* errBuf = nullptr;
		if ( sandbox_init( kSandboxProfile, 0, &errBuf ) == 0 ) {
			if ( errBuf ) sandbox_free_error( errBuf );
			return { "applied", "" };
		}
		std::string detail = errBuf ? std::string( errBuf ) : "unknown error";
		if ( errBuf ) sandbox_free_error( errBuf );
		if ( sandbox_check( ::getpid(), nullptr, 0 ) != 0 ) {
			return { "inherited", detail };
		}
		return { "none", detail };
	}

public:
	[[noreturn]] static void runMain() {
		::signal( SIGPIPE, SIG_IGN );
		LineReader reader( STDIN_FILENO );
		auto firstLine = reader.next();
		if ( !firstLine ) std::_Exit( 2 );
		auto request = Json::tryParse( *firstLine );
		if ( !request || !request->isObject() ) std::_Exit( 2 );

		std::string code = ( *request )["code"].stringValue().value_or( "" );
		Json globals = ( *request )["globals"].isObject() ? ( *request )["globals"] : Json::object();
		Json api = ( *request )["api"].isArray() ? ( *request )["api"] : Json::array();
		std::string apiName = ( *request )["apiName"].stringValue().value_or( "" );
		Json libraries = ( *request )["libraries"].isObject() ? ( *request )["libraries"] : Json::object();
		double seconds = ( *request )["seconds"].doubleValue().value_or( 60.0 );

		// Guardian thread exits immediately if parent dies or hard deadline passes.
		pid_t parent = ::getppid();
		auto deadline = std::chrono::steady_clock::now() +
						std::chrono::milliseconds( static_cast<int64_t>( ( seconds + 2.0 ) * 1000.0 ) );
		std::thread guardian( [parent, deadline]() {
			while ( true ) {
				::usleep( 200000 );
				if ( ::getppid() != parent || std::chrono::steady_clock::now() > deadline ) {
					::_exit( 3 );
				}
			}
		} );
		guardian.detach();

		auto [sandboxState, sandboxDetail] = confine();
		sendLine( Json::pairs( {
			{ "ready", Json::pairs( { { "sandbox", sandboxState }, { "detail", sandboxDetail } } ) },
		} ).serialize() );

		JSGlobalContextRef ctx = JSGlobalContextCreate( nullptr );
		if ( !ctx ) std::_Exit( 2 );
		JSObjectRef global = JSContextGetGlobalObject( ctx );

		setGlobalFunction( ctx, global, "__call", &ScriptWorker::cbCall );
		setGlobalFunction( ctx, global, "__log", &ScriptWorker::cbLog );
		setGlobalFunction( ctx, global, "__done", &ScriptWorker::cbDone );
		setGlobalFunction( ctx, global, "__fail", &ScriptWorker::cbFail );

		JSStringRef preludeStr = JSStringCreateWithUTF8CString( kPrelude );
		JSValueRef exception = nullptr;
		(void)JSEvaluateScript( ctx, preludeStr, nullptr, nullptr, 1, &exception );
		JSStringRelease( preludeStr );
		if ( exception ) {
			sendLine( failureLine( "The script engine could not be prepared: " + jsToUtf8( ctx, exception ) ) );
			std::_Exit( 0 );
		}

		JSStringRef settleKey = JSStringCreateWithUTF8CString( "__settle" );
		JSStringRef startKey = JSStringCreateWithUTF8CString( "__start" );
		JSValueRef settleVal = JSObjectGetProperty( ctx, global, settleKey, nullptr );
		JSValueRef startVal = JSObjectGetProperty( ctx, global, startKey, nullptr );
		if ( !settleVal || !JSValueIsObject( ctx, settleVal ) || !startVal || !JSValueIsObject( ctx, startVal ) ) {
			sendLine( failureLine( "The script engine could not be prepared: missing bootstrap functions" ) );
			std::_Exit( 0 );
		}
		JSObjectRef settleFn = JSValueToObject( ctx, settleVal, nullptr );
		JSObjectRef startFn = JSValueToObject( ctx, startVal, nullptr );
		JSValueProtect( ctx, settleFn );
		JSObjectDeleteProperty( ctx, global, settleKey, nullptr );
		JSStringRelease( settleKey );
		JSStringRelease( startKey );

		JSValueRef startArgs[5] = {
			makeJsString( ctx, code ),
			makeJsString( ctx, apiName ),
			makeJsString( ctx, api.serialize() ),
			makeJsString( ctx, globals.serialize() ),
			makeJsString( ctx, libraries.serialize() ),
		};
		exception = nullptr;
		(void)JSObjectCallAsFunction( ctx, startFn, nullptr, 5, startArgs, &exception );
		if ( !state().finished && exception ) {
			sendLine( failureLine( jsToUtf8( ctx, exception ) ) );
			std::_Exit( 0 );
		}

		while ( !state().finished ) {
			if ( state().outstanding == 0 ) {
				sendLine( failureLine(
					"The script is waiting on a promise that nothing will settle. Only the provided API is asynchronous; there are no timers." ) );
				std::_Exit( 0 );
			}
			auto line = reader.next();
			if ( !line ) std::_Exit( 1 );
			auto msg = Json::tryParse( *line );
			if ( !msg ) continue;
			auto idOpt = ( *msg )["reply"]["id"].intValue();
			if ( !idOpt ) continue;
			state().outstanding -= 1;
			const Json& reply = ( *msg )["reply"];
			JSValueRef args[4];
			args[0] = JSValueMakeNumber( ctx, static_cast<double>( *idOpt ) );
			if ( const auto* prob = reply["error"].objectPtr() ) {
				args[1] = JSValueMakeNull( ctx );
				args[2] = makeJsString( ctx, prob->atOrNull( "message" ).stringValue().value_or( "The call failed." ) );
				if ( auto c = prob->atOrNull( "code" ).intValue() ) {
					args[3] = JSValueMakeNumber( ctx, static_cast<double>( *c ) );
				} else {
					args[3] = JSValueMakeNull( ctx );
				}
			} else {
				args[1] = makeJsString( ctx, reply["ok"].serialize() );
				args[2] = JSValueMakeNull( ctx );
				args[3] = JSValueMakeNull( ctx );
			}
			exception = nullptr;
			(void)JSObjectCallAsFunction( ctx, settleFn, nullptr, 4, args, &exception );
			if ( !state().finished && exception ) {
				sendLine( failureLine( jsToUtf8( ctx, exception ) ) );
				std::_Exit( 0 );
			}
		}

		JSValueUnprotect( ctx, settleFn );
		JSGlobalContextRelease( ctx );
		std::_Exit( 0 );
	}
};

} // namespace orra::mcp
