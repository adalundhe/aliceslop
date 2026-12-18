import Foundation
import JavaScriptCore
import OrraKit

@_silgen_name("sandbox_init")
private func systemSandboxInit(
    _ profile: UnsafePointer<CChar>, _ flags: UInt64, _ error: UnsafeMutablePointer<UnsafeMutablePointer<CChar>?>
) -> Int32

@_silgen_name("sandbox_check")
private func systemSandboxCheck(_ pid: pid_t, _ operation: UnsafePointer<CChar>?, _ type: Int32) -> Int32

/// The child side of code mode.
///
/// It runs one script in a JavaScriptCore context that holds nothing but the values and functions
/// the host sends: no file system, no network, no timers, no process. Every effect a script can have
/// is a call the host receives over the pipe and decides whether to carry out. The process also puts
/// itself in a system sandbox that denies the network, file writes and starting other programs, so a
/// fault in the script engine has little to reach.
///
/// The pipe carries one JSON object per line. The host writes the request, then one `reply` for each
/// `call` it receives. The worker writes `ready`, then `call` and `log` lines, and finally `done`.
public enum ScriptWorker {
    /// Everything the script can see beyond the language itself is installed here. The four host
    /// functions are captured and removed from the global object, so a script reaches them only
    /// through `console` and the API object.
    static let prelude = #"""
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
        """#

    static let sandboxProfile =
        "(version 1)(allow default)(deny network*)(deny file-write*)(deny process-exec*)(deny process-fork)"

    /// Puts this process in the system sandbox. Returns how it ended up confined.
    static func confine() -> (state: String, detail: String) {
        var message: UnsafeMutablePointer<CChar>?
        if systemSandboxInit(sandboxProfile, 0, &message) == 0 { return ("applied", "") }
        let detail = message.map { String(cString: $0) } ?? "unknown error"
        // A process that is already sandboxed cannot take a second profile; it keeps the first.
        if systemSandboxCheck(getpid(), nil, 0) != 0 { return ("inherited", detail) }
        return ("none", detail)
    }

    public static func main() -> Never {
        guard let first = readLine(strippingNewline: true), let request = try? JSON.parse(first) else {
            exit(2)
        }
        let code = request["code"].stringValue ?? ""
        let globals = request["globals"].objectValue ?? JSONObject()
        let api = request["api"].arrayValue ?? []
        let apiName = request["apiName"].stringValue ?? ""
        let libraries = request["libraries"].objectValue ?? JSONObject()
        let seconds = request["seconds"].doubleValue ?? 60

        // The host stops a script that runs too long. If the host is gone, nothing would, so the
        // worker also ends itself when its parent changes or its own deadline passes.
        let parent = getppid()
        let deadline = Date().addingTimeInterval(seconds + 2)
        let guardian = Thread {
            while true {
                usleep(200_000)
                if getppid() != parent || Date() > deadline { _exit(3) }
            }
        }
        guardian.stackSize = 64 << 10
        guardian.start()

        let output = FileHandle.standardOutput
        let send: (String) -> Void = { line in
            output.write(Data((line + "\n").utf8))
        }
        let confined = confine()
        send(JSON(pairs: ["ready": JSON(pairs: ["sandbox": .string(confined.state), "detail": .string(confined.detail)])]).serialized())

        guard let context = JSContext() else { exit(2) }
        var nextCall: Int32 = 1
        var outstanding = 0
        var finished = false
        var thrown: String?
        context.exceptionHandler = { _, exception in
            thrown = exception?.toString() ?? "unknown error"
        }
        let failure: (String) -> String = { text in
            JSON(pairs: ["done": JSON(pairs: ["error": .string(text)])]).serialized()
        }

        let call: @convention(block) (String, String) -> Int32 = { method, parameters in
            let id = nextCall
            nextCall += 1
            outstanding += 1
            send("{\"call\":{\"id\":\(id),\"method\":\(JSON.string(method).serialized()),\"params\":\(parameters)}}")
            return id
        }
        let log: @convention(block) (String) -> Void = { text in
            send(JSON(pairs: ["log": .string(text)]).serialized())
        }
        let done: @convention(block) (String) -> Void = { text in
            finished = true
            send("{\"done\":{\"ok\":\(text)}}")
        }
        let fail: @convention(block) (String) -> Void = { text in
            finished = true
            send(failure(text))
        }
        context.setObject(unsafeBitCast(call, to: AnyObject.self), forKeyedSubscript: "__call" as NSString)
        context.setObject(unsafeBitCast(log, to: AnyObject.self), forKeyedSubscript: "__log" as NSString)
        context.setObject(unsafeBitCast(done, to: AnyObject.self), forKeyedSubscript: "__done" as NSString)
        context.setObject(unsafeBitCast(fail, to: AnyObject.self), forKeyedSubscript: "__fail" as NSString)
        context.evaluateScript(prelude)
        guard let settle = context.objectForKeyedSubscript("__settle"), settle.isObject,
            let start = context.objectForKeyedSubscript("__start"), start.isObject
        else {
            send(failure("The script engine could not be prepared: \(thrown ?? "unknown error")"))
            exit(0)
        }
        context.evaluateScript("delete globalThis.__settle;")

        thrown = nil
        start.call(withArguments: [
            code, apiName, JSON.array(api).serialized(), JSON.object(globals).serialized(), JSON.object(libraries).serialized(),
        ])
        if !finished, let thrown {
            send(failure(thrown))
            exit(0)
        }

        while !finished {
            if outstanding == 0 {
                // Nothing the host could answer is outstanding, so the script can never continue.
                send(failure("The script is waiting on a promise that nothing will settle. Only the provided API is asynchronous; there are no timers."))
                exit(0)
            }
            guard let line = readLine(strippingNewline: true) else { exit(1) }
            guard let message = try? JSON.parse(line), let id = message["reply"]["id"].intValue else { continue }
            outstanding -= 1
            let reply = message["reply"]
            if let problem = reply["error"].objectValue {
                settle.call(withArguments: [
                    NSNumber(value: id), NSNull(),
                    problem["message"]?.stringValue ?? "The call failed.",
                    problem["code"]?.intValue.map { NSNumber(value: $0) } ?? NSNull(),
                ])
            } else {
                settle.call(withArguments: [NSNumber(value: id), reply["ok"].serialized(), NSNull(), NSNull()])
            }
        }
        exit(0)
    }
}
