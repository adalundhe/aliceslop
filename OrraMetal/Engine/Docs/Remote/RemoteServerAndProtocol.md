# OrraMetal Remote Server, JSON-RPC 2.0 Protocol & Schema Engine

> **Domain Ownership:** `OrraMetal/Engine/Remote/` (zero-dependency RFC 8259 JSON codec, self-describing JSON-RPC 2.0 schema registry, and owner-only `AF_UNIX` multi-client host server).
> **Grounded Sources (Verified Verbatim on Disk):**
> - Wire JSON Value, Parser & Serializer: [Json.hpp](../../Remote/Json.hpp) (653 lines)
> - JSON-RPC 2.0 Schema Engine, Access Tiers & `Registry`: [Protocol.hpp](../../Remote/Protocol.hpp) (416 lines)
> - Owner-Only `AF_UNIX` Server, `pump()`, Topics & `rpc.*` Built-Ins: [Server.hpp](../../Remote/Server.hpp) (758 lines)
> - Canonical Wire Value Encoders & Matching Schemas: [Values.hpp](../../Remote/Values.hpp) (94 lines)
> - Non-Intrusive ECS Component Inspection Catalog: [Inspect.hpp](../../Remote/Inspect.hpp) (348 lines)
> - Mirrored Engine Config: [server_config.json](../../Config/Remote/server_config.json) (8 lines)
> - Protocol, Limits, Zero-Alloc, Inspection & Config Test Suites: [RemoteProtocolTest.cpp](../../../tests/RemoteProtocolTest.cpp) (568 lines), [RemoteInspectTest.cpp](../../../tests/RemoteInspectTest.cpp)
> - Ecosystem Consumers (Read-Only Reference): `OrraMetal/Game/Runtime/Remote.hpp`, `OrraMetal/Studio/README.md` (`Orra Studio` native editor + `orra` MCP agent server)

---

## 1. Remote Control Architecture & Two-Thread Lock-Free Ownership Model

OrraMetal exposes **one unified, self-describing local IPC protocol** (`kProtocolVersion = 1`) over an owner-only POSIX Unix domain socket (`AF_UNIX`, `SOCK_STREAM`), carrying newline-delimited **JSON-RPC 2.0** messages. Every external client — **Orra Studio** (native macOS editor), **`orra`** (MCP agent bridge), automated CI harnesses, and ad-hoc Python/shell diagnostic tools — connects through this exact same socket and discovers every available command and event stream dynamically via **`rpc.describe`**.

Crucially, `OrraMetal/Engine/Remote/` contains **zero game dependencies** and **zero third-party libraries** (only C++20 stdlib + POSIX sockets/`poll`/`pipe` + Darwin `getpeereid`/`xlocale.h`). Game-specific bindings live in `OrraMetal/Game/Runtime/Remote.hpp` (activated only when launched with `ORRA_REMOTE=1`), keeping `Engine/` strictly decoupled from `Game/`.

### Five Core Design Invariants

1. **Zero Locks Inside Handlers (Strict Two-Thread Split):** A dedicated background socket thread (`"engine.remote"`) owns `::poll()`, `::accept()`, `::recv()`, `::send()`, line framing, `Json::parse()`, and queue-depth admission. Every registered method handler executes strictly on the **host's main simulation thread** inside `Server::pump()` between simulation ticks — so handlers read and mutate engine/world state directly without taking locks or racing simulation code.
2. **Zero-Allocation Idle Path:** When no requests are queued (`!inboxReady_.load(acquire) && cursor_ == working_.size()`), `Server::pump()` executes **one atomic load** and returns immediately with **zero heap allocations** (proven across 100,000 consecutive `pump()` + `wanted()` iterations using a global `operator new` counter in `RemoteProtocolTest.cpp:440-449`).
3. **Schema-First Pre-Validated Dispatch:** Every `Method` declares a JSON Schema `params` contract (`schema::object`, `integer`, `number`, `choice`, `list`, etc.) and an `Access` tier (`Read`, `Write`, `Destructive`). `Server::invoke()` validates incoming parameters via `mismatch()` **before** invoking the handler and returns actionable single-sentence diagnostics naming the exact offending field and valid alternatives.
4. **Non-Blocking Deferred Replies (`call.defer()`):** Operations that cannot complete synchronously inside one `pump()` slice (such as waiting for the next rendered Metal frame capture) call `uint64_t ticket = call.defer()`, allow subsequent calls to run unblocked, and reply later on the main thread via `server->resolve(ticket, reply)`.
5. **Defense-in-Depth Local Security & Bounded Memory:** Parent directories created by `Server::open()` are `chmod 0700`, the socket file is `chmod 0600`, every accepted connection is verified via `::getpeereid(fd, &uid, &gid)` against `::geteuid()`, and hard config-backed caps bound `max_clients`, `max_request_bytes` (checked *before* newline arrival), `max_queued_requests`, `max_outbox_bytes`, and `pump_budget_us`.

```mermaid
flowchart LR
    subgraph CLIENTS["Same-User Local Clients (UID == geteuid)"]
        STUDIO["Orra Studio (Native macOS Editor)"]
        MCP["orra MCP Server (Dynamic Agent Tools)"]
        TEST["CI / Python / Shell Tooling"]
    end

    subgraph IPC["Owner-Only AF_UNIX Socket (chmod 0600 + getpeereid)"]
        SOCK["SOCK_STREAM (1 JSON-RPC 2.0 Line per Message)"]
    end

    subgraph SOCKTH["Background Socket Thread (engine.remote)"]
        POLL["poll(wake_[0], listener_, peers_[])"]
        ADMIT["admit(): getpeereid + maxClients + SO_NOSIGPIPE"]
        PARSE["receive() + take(): maxRequestBytes + Json::parse + maxQueuedRequests"]
        SEND["collect() + transmit(): maxOutboxBytes slow-reader eviction"]
    end

    subgraph QUEUES["Thread Boundary"]
        INBOX["inbox_ (mutex + inboxReady_ atomic + queued_ atomic)"]
        OUTBOX["outbox_ (mutex + dirty_ atomic + wake_[1] self-pipe)"]
    end

    subgraph MAINTH["Host Main Thread (Between Simulation Steps)"]
        PUMP["Server::pump() (0-alloc idle fast path + pump_budget_us deadline)"]
        INVOKE["invoke(): Registry::find + mismatch() schema check + try/catch"]
        HAND["Method Handlers (Lock-Free Engine State Access / call.defer())"]
        PUB["publish(TopicId) (wanted() fast gate) & resolve(ticket, Reply)"]
    end

    STUDIO --> SOCK
    MCP --> SOCK
    TEST --> SOCK
    SOCK <--> POLL
    POLL --> ADMIT
    POLL --> PARSE
    PARSE -- "Valid Request / Joined / Left" --> INBOX
    PARSE -- "Immediate -32700 / -32600 / -32002" --> SEND
    INBOX --> PUMP
    PUMP --> INVOKE
    INVOKE --> HAND
    HAND --> OUTBOX
    PUB --> OUTBOX
    OUTBOX --> SEND
    SEND --> SOCK
```

---

## 2. `Json.hpp` — Mutable RFC 8259 Wire JSON Value, Strict Parser & Compact Serializer

Config files under `OrraMetal/Engine/Config/` use immutable, source-location-tagged values inside `engine::core::ConfigObject`. Because an RPC protocol must both parse untrusted wire lines and construct mutable response/event payloads dynamically, `engine::remote::Json` ([Json.hpp](../../Remote/Json.hpp)) provides a dedicated, zero-dependency RFC 8259 implementation.

### 2.1 Value Representation & Type Semantics

`Json` wraps a 7-alternative `std::variant<std::monostate, bool, int64_t, double, std::string, Array, Object>` (`Json::Kind`):

| `Json::Kind` (`uint8_t`) | Variant Index | Backing C++ Type | Predicate(s) | Serialization (`write()`) |
|---|---:|---|---|---|
| `Null` | `0` | `std::monostate` | `isNull()` | `"null"` |
| `Bool` | `1` | `bool` | `isBool()` | `"true"` / `"false"` |
| `Int` | `2` | `int64_t` | `isInt()`, `isNumber()`, `isWhole()` | Exact decimal via `std::to_chars` |
| `Number` | `3` | `double` | `isNumber()`, `isWhole()` *(conditional)* | Shortest round-trip via `std::to_chars`, or `"null"` if `!std::isfinite(v)` |
| `String` | `4` | `std::string` | `isString()` | Quoted UTF-8 with RFC 8259 escapes |
| `Array` | `5` | `std::vector<Json>` | `isArray()` | `[item0,item1,...]` |
| `Object` | `6` | `std::vector<std::pair<std::string, Json>>` | `isObject()` | `{"k0":v0,"k1":v1,...}` (preserves insertion order!) |

#### Key Safety & Ergonomic Properties
- **Deleted Arbitrary Pointer Constructor (`Json.hpp:54`):** `template <class T> Json(T*) = delete;` prevents C++'s infamous silent conversion of arbitrary raw pointers to `bool` (`Json(ptr)` fails to compile instead of writing `true`!). Explicit overloads exist for `std::nullptr_t`, `const char*`, `std::string_view`, and `std::string`.
- **Signed vs. Unsigned Integral Promotion (`Json.hpp:39-47`):** Signed integers always store as `Kind::Int` (`int64_t`). Unsigned integers `<= INT64_MAX` (`9,223,372,036,854,775,807`) store as `Kind::Int`; unsigned integers `> INT64_MAX` (e.g., `UINT64_MAX`) promote cleanly to `Kind::Number` (`double`).
- **Whole-Number Equivalence (`isWhole()` / `integer()`, `Json.hpp:80-96`):** A `Kind::Number` (`double`) with `std::isfinite(v) && std::floor(v) == v && std::fabs(v) < 9.0e18` satisfies `isWhole() == true` and returns `static_cast<int64_t>(v)` from `integer()`. Thus `4.0`, `1e3`, and `4` satisfy JSON Schema `"type": "integer"` identically, while the `9.0e18` bound guarantees zero undefined behavior casting `double` near `2^63` to `int64_t`.
- **Safe Chained Lookup (`at()`, `Json.hpp:171-175`):** `value.at("missing")` returns a static `Null` `Json` reference, enabling nil-safe chains like `msg.at("error").at("data").at("recording").boolean()` with zero null checks.
- **Fluent In-Place Builders (`set()` / `push()`):** Both lvalue (`&`) and rvalue (`&&`) overloads exist. `set(key, val)` auto-promotes non-objects to `Object`, updates existing keys **in-place** (preserving key order), or appends new keys; `push(val)` auto-promotes non-arrays to `Array`.

### 2.2 Strict RFC 8259 Parser & UTF-8 Validation Rules

`Json::parse(std::string_view text, uint32_t maxDepth = 64)` returns `fx::Result<Json, JsonError>` where `JsonError{ size_t offset; std::string message; }` records the exact byte offset of the first syntax violation:

| Grammar Domain | Accepted Forms | Rejected Forms (with Exact Behavior) |
|---|---|---|
| **Whitespace** | `' '`, `'\t'`, `'\n'`, `'\r'` (leading, trailing, and structural) | Any trailing non-whitespace token after root value (`"unexpected text after the value"`) |
| **Nesting Depth** | Objects & arrays up to `depth < maxDepth` (default `64` levels) | Nesting `>= maxDepth` (`"value is nested too deeply"`) — prevents stack exhaustion |
| **Strings (Raw UTF-8)** | Valid 1-, 2-, 3-, and 4-byte UTF-8 (`U+0020..U+10FFFF`) | Unescaped control chars `< 0x20` (`\t`, `\n`, `\x00`), invalid continuation bytes, overlong UTF-8 (e.g., `\xc0\xaf`), UTF-8-encoded surrogates (`\xed\xa0\x80`, `U+D800..U+DFFF`), codepoints `> U+10FFFF` |
| **Strings (Escapes)** | `\"`, `\\`, `\/`, `\b`, `\f`, `\n`, `\r`, `\t`, `\uXXXX`, valid UTF-16 surrogate pairs `\ud800..\udbff\udc00..\udfff` decoded to 4-byte UTF-8 | Unknown escapes (`\x`), incomplete `< 4` hex digits, unpaired high or low surrogates (`\ud800`, `\udc00`) |
| **Numbers** | RFC 8259 grammar: optional `-`, integer (`0` or `[1-9][0-9]*`), optional `.[0-9]+`, optional `[eE][+-]?[0-9]+`; parsed as `int64_t` via `std::from_chars` if whole and in range, else C-locale `strtod_l(..., nullptr)` | Leading zeros (`01`), trailing dot (`1.`), leading dot (`.5`), leading plus (`+1`), double minus (`--1`), empty exponent (`1e`), `NaN`/`Infinity`, overflow past finite `double` (`"number is out of range"`) |
| **Containers** | Empty `{}`/`[]`, comma-separated members/items; duplicate object keys overwrite in place (last wins) | Trailing commas (`[1,]`, `{"a":1,}`), missing `:` or `,`, unquoted keys |
| **Serializer (`write()`)** | Compact single-line JSON (zero newlines inside output — guaranteed wire-frame safe!); escapes `"`, `\`, `\n`, `\r`, `\t`, and all other bytes `< 0x20` as `\u00XX`; non-finite `double` $\to$ `null` | Never emits raw newlines or unescaped control bytes that could break newline-delimited framing |

### 2.3 `Json` Public API Reference

| Method | Signature | Behavior / Notes |
|---|---|---|
| `array` / `object` | `static Json array()`, `static Json object()` | Construct empty `Array` / `Object` |
| `parse` | `static fx::Result<Json, JsonError> parse(std::string_view text, uint32_t maxDepth = 64)` | Strict RFC 8259 parse; returns byte offset on failure |
| Type predicates | `kind()`, `isNull()`, `isBool()`, `isInt()`, `isNumber()`, `isWhole()`, `isString()`, `isArray()`, `isObject()` | `isNumber()` is true for both `Int` and `Number` |
| Typed getters | `boolean(fallback = false)`, `integer(fallback = 0)`, `number(fallback = 0.)`, `string()`, `items()`, `members()`, `size()` | `items()` / `members()` return empty static container on type mismatch |
| Object lookups | `find(key) -> const Json*`, `at(key) -> const Json&`, `has(key) -> bool` | Linear scan over `Object` vector (`at()` returns static `Null` on miss) |
| Mutators | `set(std::string key, Json value)` (`&` and `&&`), `push(Json value)` (`&` and `&&`) | Auto-converts non-container storage; `set()` replaces existing key in place |
| Serialization | `write(std::string& out) const`, `text() const -> std::string` | Appends compact single-line JSON with `std::to_chars` |

### 2.4 `JsonParser` State Machine, Escape Parity & Rejection Corpus

```mermaid
flowchart TD
    PV["JsonParser::parseValue(depth)"] --> WS["skipSpace(): space, tab, LF, CR"]
    WS --> CH{"Inspect text_[at_]"}
    CH -- "'{' " --> OBJ{"depth < maxDepth (64)?"}
    OBJ -- No --> ERR_D["fail: value is nested too deeply"]
    OBJ -- Yes --> OLOOP["parseObject: key string -> ':' -> parseValue(depth+1) -> out.set(key, val) -> ',' or '}'"]
    CH -- "'[' " --> ARR{"depth < maxDepth (64)?"}
    ARR -- No --> ERR_D
    ARR -- Yes --> ALOOP["parseArray: parseValue(depth+1) -> out.push(val) -> ',' or ']'"]
    CH -- "'\"' " --> STR["parseString: reject < 0x20; raw bytes -> copyUtf8() (no overlong / surrogate / >U+10FFFF); '\\u' -> hex4 + surrogate pair decode"]
    CH -- "'t'/'f'/'n'" --> LIT["literal('true'/'false'/'null')"]
    CH -- "'-' or '0'..'9'" --> NUM["parseNumber: RFC 8259 grammar -> whole? std::from_chars(int64) -> fallback C-locale strtod_l(..., nullptr) + std::isfinite"]
    CH -- "Other / EOF" --> ERR_C["fail: unexpected character / unexpected end of text"]
```

#### Complete String Escape Decode vs. Encode Parity Matrix (`Json.hpp:200-232, 475-525`)

| Character / Sequence | Decoded by `parseString()`? | Emitted by `writeJsonString()` | Notes |
|---|:---:|---|---|
| `"` (`0x22`) | `\"` $\to$ `"` | `\"` | Standard RFC 8259 quote escape |
| `\` (`0x5C`) | `\\` $\to$ `\` | `\\` | Standard backslash escape |
| `/` (`0x2F`) | `\/` $\to$ `/` | `/` (unescaped) | RFC 8259 allows unescaped `/` on output |
| `\b` (`0x08`) | `\b` $\to$ `0x08` | `\u0008` | Control byte `< 0x20` emitted as `\u00XX` |
| `\f` (`0x0C`) | `\f` $\to$ `0x0C` | `\u000c` | Control byte `< 0x20` emitted as `\u00XX` |
| `\n` (`0x0A`) | `\n` $\to$ `0x0A` | `\n` | Guaranteed zero raw `0x0A` inside serialized line! |
| `\r` (`0x0D`) | `\r` $\to$ `0x0D` | `\r` | Guaranteed zero raw `0x0D` inside serialized line |
| `\t` (`0x09`) | `\t` $\to$ `0x09` | `\t` | Standard tab escape |
| Other `< 0x20` (e.g. `0x01`) | Raw byte rejected; `\u00XX` decoded | `\u00XX` (lowercase hex) | Prevents unescaped control chars on wire |
| `\uXXXX` (BMP `U+0000..U+D7FF`, `U+E000..U+FFFF`) | Decoded via `appendUtf8()` to 1–3 UTF-8 bytes | Raw UTF-8 bytes | Validated against UTF-8 rules on re-parse |
| `\uD800..\uDBFF` + `\uDC00..\uDFFF` | Combined into `0x10000 + ((hi - 0xD800) << 10) + (lo - 0xDC00)` $\to$ 4-byte UTF-8 | Raw 4-byte UTF-8 | Unpaired high (`\ud800`) or low (`\udc00`) surrogate fails loudly |

#### Verified `RemoteProtocolTest.cpp` Malformed JSON Rejection Corpus (`lines 89-97`)

Every single malformed input below is asserted rejected by `Json::parse()`:

| Rejected Input | Failure Reason |
|---|---|
| `""` | `"unexpected end of text"` |
| `"{"`, `"\"a"` | `"unexpected end of text in an object"` / `"unterminated string"` |
| `"[1,]"`, `"{\"a\":1,}"` | Trailing comma rejected (`"unexpected character"` / `"expected a member name"`) |
| `"01"`, `"1."`, `".5"`, `"+1"`, `"1e"`, `"--1"` | Non-RFC-8259 number syntax rejected (`parseNumber` / trailing token check) |
| `"nul"` | `"unknown literal"` |
| `"\"\\x\""`, `"\"\t\""` | `"unknown escape in a string"` / `"control character in a string"` |
| `"\"\\ud800\""`, `"\"\\udc00\""` | `"unpaired surrogate in a string"` |
| `"[1] 2"`, `"{\"a\" 1}"` | `"unexpected text after the value"` / `"expected ':' after a member name"` |
| `"\"\xc3\x28\""` | Invalid UTF-8 continuation byte (`"invalid UTF-8 in a string"`) |
| `"\"\xed\xa0\x80\""` | UTF-8-encoded surrogate `U+D800` (`"invalid UTF-8 in a string"`) |
| `"\"\xc0\xaf\""` | Overlong 2-byte UTF-8 for `'/'` (`"invalid UTF-8 in a string"`) |
| `std::string(70, '[') + std::string(70, ']')` | Exceeds default `maxDepth = 64` (`"value is nested too deeply"`; 60 nested passes) |

#### C++ Constructor & Numeric Round-Trip Guarantees (`Json.hpp:36-55, 562-616`)

| C++ Input Expression | Stored `Json::Kind` | `isInt()` | `isWhole()` | `text()` Output |
|---|---|:---:|:---:|---|
| `Json()` / `Json(nullptr)` | `Null` | `false` | `false` | `"null"` |
| `Json(true)` / `Json(false)` | `Bool` | `false` | `false` | `"true"` / `"false"` |
| `Json(INT64_MIN)` (`-9223372036854775808`) | `Int` | `true` | `true` | `"-9223372036854775808"` |
| `Json(INT64_MAX)` (`9223372036854775807`) | `Int` | `true` | `true` | `"9223372036854775807"` |
| `Json::parse("9223372036854775808")` | `Number` (`double`) | `false` | `false` (`>= 9e18`) | Shortest IEEE-754 `double` |
| `Json(UINT64_MAX)` (`18446744073709551615ull`) | `Number` (`double`) | `false` | `false` (`>= 9e18`) | Shortest IEEE-754 `double` |
| `Json::parse("1e3")` / `Json(10.0)` | `Number` (`double`) | `false` | `true` | `"1000"` / `"10"` |
| `Json::parse("0.1")` | `Number` (`double`) | `false` | `false` | `"0.1"` (exact shortest round-trip via `std::to_chars`) |
| `Json(std::numeric_limits<double>::infinity())` | `Number` (`double`) | `false` | `false` | `"null"` (non-finite floats never break RFC 8259) |
| `Json(somePointer)` (`T*`) | *(compile error)* | — | — | `= delete` prevents accidental `T* -> bool` bug |

---

## 3. `Protocol.hpp` — JSON-RPC 2.0 Schema Engine, Access Tiers & `Registry`

`OrraMetal/Engine/Remote/Protocol.hpp` defines protocol version `kProtocolVersion = 1`, standardized error codes, composable JSON Schema builders, runtime validation (`mismatch()`), method access tiers, deferred call tickets, and the host's `Registry`.

### 3.1 Complete JSON-RPC 2.0 & OrraMetal Error Code Catalog (`namespace engine::remote::code`)

| Symbol | Code | Origin | Exact Semantics & Recovery Guidance |
|---|---:|---|---|
| `code::parseError` | `-32700` | JSON-RPC 2.0 | Request line failed `Json::parse()`; message includes exact byte offset and parser reason |
| `code::invalidRequest` | `-32600` | JSON-RPC 2.0 | Line exceeded `max_request_bytes` (closes peer!), root not object, `jsonrpc != "2.0"`, or `id` not `string`/`int` |
| `code::methodNotFound` | `-32601` | JSON-RPC 2.0 | `Registry::find(method)` returned `nullptr`; message directs client to call `rpc.describe` |
| `code::invalidParams` | `-32602` | JSON-RPC 2.0 | `params` was non-null non-object (e.g. array `[1]`), failed `mismatch(method->params, params)`, or unknown topic in `rpc.subscribe`/`rpc.unsubscribe` |
| `code::internalError` | `-32603` | JSON-RPC 2.0 | Handler threw a C++ exception (`std::exception` or `...`); caught inside `Server::invoke()` without crashing host; `call.deferred` forced `false` |
| `code::unavailable` | `-32001` | OrraMetal Host | Host cannot open socket (path `> 103 B`, already served by live host, POSIX syscall error) or cannot apply call in present state |
| `code::busy` | `-32002` | OrraMetal Host | `queued_ >= config_.maxQueuedRequests` (socket thread rejects immediately without running anything!) or handler already has an in-flight singleton operation (e.g., pending frame capture) |
| `code::refused` | `-32003` | OrraMetal Host | Host policy forbids the call (e.g., mutating while recording, or script calling an `Access::Destructive` method) |
| `code::cancelled` | `-32004` | OrraMetal Host | Caller disconnected before a call or deferred ticket completed, or host shut down |

Helpers:
- `using Reply = fx::Result<Json, Error>;`
- `ok(Json value = Json::object())` — constructs successful `Reply`.
- `fail(int32_t code, std::string message, Json data = {})` — constructs error `Reply`; `error.data` is omitted from wire JSON when `Null`.

### 3.2 `namespace schema` Builders & Complete `mismatch()` Validation Matrix

Because both Orra Studio's auto-generated Inspector forms and `orra`'s dynamic MCP tool definitions are synthesized directly from `rpc.describe`, every parameter schema is authored via `namespace engine::remote::schema`:

| Builder Function | Emitted JSON Schema Fragment |
|---|---|
| `schema::described(val, desc)` | Sets `"description": desc` if non-empty |
| `schema::boolean(desc = {})` | `{"type":"boolean", ...}` |
| `schema::string(desc = {})` | `{"type":"string", ...}` |
| `schema::integer(least, most, desc = {})` | `{"type":"integer","minimum":least,"maximum":most, ...}` |
| `schema::number(least, most, desc = {})` | `{"type":"number","minimum":least,"maximum":most, ...}` |
| `schema::anyNumber(desc = {})` | `{"type":"number", ...}` |
| `schema::choice({"a","b"}, desc = {})` | `{"type":"string","enum":["a","b"], ...}` |
| `schema::list(itemSchema, desc = {})` | `{"type":"array","items":itemSchema, ...}` |
| `schema::any(desc = {})` | `{...}` (unconstrained type) |
| `schema::object({Field{name, value, required=true}, ...}, desc = {})` | `{"type":"object","properties":{...},"required":[...],"additionalProperties":false, ...}` |
| `schema::nothing()` | `schema::object({})` (`additionalProperties: false`, zero fields allowed) |

#### All 11 JSON Schema Keywords Enforced by `mismatch(rule, value, root = "params")`

`mismatch()` stops at the **first** violation and returns a single actionable sentence naming the exact dotted/indexed path (`params.ticks`, `params.tags[1]`):

| Keyword | Checked On | Exact Failure Message Pattern |
|---|---|---|
| `type` | Any value (`object`, `array`, `string`, `boolean`, `number`, `integer`, `null`) | `"<path> must be of type <type>"` (`integer` requires `isNumber() && isWhole()`) |
| `enum` | Scalars (`string`, `number`, `bool`, `null` via `sameScalar`) | `"<path> must be one of: opt1, opt2"` |
| `minimum` / `maximum` | Numbers (`Int` or `Number`) | `"<path> must be at least <min> and at most <max>"` (omits absent bound) |
| `maxLength` | Strings (byte length `string().size()`) | `"<path> must be at most <N> bytes long"` *(note: set via `.set("maxLength", N)`, as in `Server::described`)* |
| `minItems` | Arrays | `"<path> must have at least <N> items"` |
| `maxItems` | Arrays | `"<path> must have at most <N> items"` |
| `items` | Each array element (recursively at `<path>[i]`) | First failing element diagnostic |
| `required` | Objects | `"<path>.<field> is required"` |
| `properties` | Known object members (recursively at `<path>.<field>`) | First failing property diagnostic |
| `additionalProperties` | Objects when `additionalProperties == false` | `"<path> has no field named <bad>; its fields are: f1, f2"` (or `"; it takes no fields"`) |

### 3.3 Access Tiers, Naming Grammar (`wellNamed`) & `Registry`

| `Access` Enum (`uint8_t`) | Wire String (`accessName`) | Meaning & Client Policy |
|---|---|---|
| `Access::Read` | `"read"` | Reports state and changes nothing (Studio renders read-outs) |
| `Access::Write` | `"write"` | Mutates live state reversibly (Studio renders `<owner>.set` fields / actions) |
| `Access::Destructive` | `"destructive"` | Ends, discards, or overwrites state (e.g., `orra` Code Mode scripts refuse destructive methods) |

#### Strict `owner.verb` Naming Grammar (`detail::wellNamed`, `Protocol.hpp:322-340`)
Every `Method::name` and `Topic::name` registered in `Registry` must satisfy:
- At least two dot-separated segments (`dotted == true`, no leading/trailing/consecutive dots).
- Every segment starts with lowercase ASCII `[a-z]`.
- Subsequent characters inside a segment must be ASCII letters or digits `[a-zA-Z0-9]` (no spaces, hyphens, or underscores!).
- **Valid:** `"rpc.describe"`, `"camera.setFov"`, `"sim.step2"`, `"demo.alpha"`.
- **Rejected (throws `std::logic_error` at startup):** `"demo"`, `"Demo.x"`, `".x"`, `"x."`, `"a..b"`, `"a.b c"`, `"a.1b"`, `"a.b_c"`.

#### `Registry` Public API (`Protocol.hpp:344-414`)
- `Registry& add(Method method)` — validates `wellNamed`, non-empty `handler`, uniqueness; inserts in sorted name order (`std::lower_bound`) so `find()` is $O(\log M)$ and `rpc.describe` is deterministic. Throws `std::logic_error` on programming errors.
- `TopicId add(Topic topic)` — validates `wellNamed` and uniqueness; appends to `topics_` and returns dense zero-based `TopicId` (`0, 1, 2, ...`, sentinel `kNoTopic = UINT32_MAX`).
- `const Method* find(std::string_view name) const noexcept` — $O(\log M)$ binary search.
- `TopicId topic(std::string_view name) const noexcept` — $O(T)$ linear scan.
- `methods()`, `topics()` — `std::span<const Method>` / `std::span<const Topic>`.
- `Json describe() const` — emits `{"protocol": 1, "methods": [...], "topics": [...]}`.

### 3.4 Architecture Class Diagram, Exact `mismatch()` Verification Corpus & Studio/MCP Projection

```mermaid
classDiagram
    class Json {
        +Kind kind()
        +parse(text, maxDepth) Result
        +write(out) void
        +text() string
        +at(key) Json
        +set(key, val) Json
        +push(val) Json
    }
    class Error {
        +int32_t code
        +string message
        +Json data
    }
    class Call {
        +uint64_t client
        +string_view clientName
        +uint64_t ticket
        +bool deferred
        +defer() uint64_t
    }
    class Method {
        +string name
        +string summary
        +Access access
        +Json params
        +Json result
        +Handler handler
    }
    class Topic {
        +string name
        +string summary
        +Json payload
    }
    class Registry {
        +add(Method) Registry
        +add(Topic) TopicId
        +find(name) Method*
        +topic(name) TopicId
        +describe() Json
    }
    class ServerConfig {
        +uint32_t maxClients
        +uint32_t maxRequestBytes
        +uint32_t maxQueuedRequests
        +uint32_t maxOutboxBytes
        +uint32_t pumpBudgetMicros
        +fromConfig(obj, path) ConfigResult
        +loadDefaultConfig(reg) ConfigResult
    }
    class Server {
        +open(path, cfg, about) Result
        +registry() Registry
        +clients() size_t
        +pump() void
        +wanted(TopicId) bool
        +publish(TopicId, payload) void
        +resolve(ticket, Reply) void
    }

    Server *-- Registry : owns on main thread
    Server *-- ServerConfig : bounds sockets and pump
    Registry *-- Method : sorted O(log M) lookup
    Registry *-- Topic : dense TopicId 0..T-1
    Method --> Json : params and result schemas
    Method --> Call : receives on pump()
    Method --> Error : returns via Reply
    Topic --> Json : payload schema
```

#### Exact `mismatch()` Diagnostic Corpus (`RemoteProtocolTest.cpp:105-130`)

Given schema:
```cpp
schema::object({
    { "ticks", schema::integer(1, 600, "Steps to run.") },
    { "mode",  schema::choice({"travel", "portrait"}), /*required=*/false },
    { "tags",  schema::list(schema::string()), /*required=*/false }
})
```

| Input JSON | `mismatch()` Return String | Checked Rule |
|---|---|---|
| `{"ticks":10}` | `""` (valid) | Required integer within `[1, 600]` |
| `{"ticks":10.0,"mode":"portrait","tags":["a"]}` | `""` (valid) | Whole `double` satisfies `"integer"` |
| `{}` | `"params.ticks is required"` | `required` array |
| `{"ticks":0}` | `"params.ticks must be at least 1 and at most 600"` | `minimum` / `maximum` |
| `{"ticks":1.5}` | `"params.ticks must be of type integer"` | `!isWhole()` rejects fractional `double` |
| `{"ticks":1,"mode":"orbit"}` | `"params.mode must be one of: travel, portrait"` | `enum` scalar match |
| `{"ticks":1,"tags":["a",2]}` | `"params.tags[1] must be of type string"` | Recursive `items` + `[index]` path |
| `{"ticks":1,"tick":2}` | `"params has no field named tick; its fields are: ticks, mode, tags"` | `additionalProperties: false` typo guidance |
| `{"x":1}` against `schema::nothing()` | `"params has no field named x; it takes no fields"` | Empty-object `additionalProperties: false` |
| `[]` | `"params must be of type object"` | Root type mismatch |

#### How Orra Studio & the `orra` MCP Server Project `rpc.describe` Automatically

Because neither Orra Studio nor `orra` hardcodes engine methods, registering a single `Method` on `Server::registry()` automatically surfaces it in both tools (`OrraMetal/Studio/README.md` & `extending-the-remote-api/SKILL.md`):
- **Orra Studio (Scene & Agents Editors):** Groups methods by their `owner` prefix (`camera.*`, `render.*`, `weather.*`). Zero-argument `Access::Read` methods become live read-outs; `<owner>.set` methods become typed Inspector sliders/pickers honoring schema `minimum`/`maximum`/`enum`; all other methods become action buttons with parameter forms.
- **`orra` MCP Server:** Converts every registered `owner.verb` method into a live dynamic MCP tool (`owner_verb`, e.g., `weather.set` $\to$ `weather_set`) carrying the exact JSON Schema and summary, and exposes it inside Code Mode JavaScriptCore workers as `orra.<owner>.<verb>({...})` while blocking `Access::Destructive` methods inside scripts.

---

## 4. Wire Framing Specification & Built-In `rpc.*` Protocol Surface

### 4.1 Newline-Delimited JSON-RPC 2.0 Wire Frames

Every message in either direction is **one compact UTF-8 JSON object terminated by `\n`** (`0x0A`). Inbound lines tolerate trailing `\r\n` (`line.remove_suffix(1)` if `back() == '\r'`) and silently ignore blank lines. Because `Json::write()` escapes all literal newlines as `\n`, a JSON-RPC message never contains an embedded `0x0A` byte.

```text
OrraMetal Remote Wire Framing (AF_UNIX SOCK_STREAM, Byte-Exact Line Delimitation)
====================================================================================================
Direction: Client -> Server (max length = ServerConfig::maxRequestBytes, checked BEFORE '\n'!)

1. Request (expects a Reply matching `id`; `id` MUST be string or int64; `params` omitted/null or Object):
   {"jsonrpc":"2.0","id":42,"method":"demo.add","params":{"a":2,"b":0.5}}\n

2. Notification (no `id` member; handler runs, NO reply ever sent on success or error):
   {"jsonrpc":"2.0","method":"camera.nudge","params":{"dx":1.0}}\n

----------------------------------------------------------------------------------------------------
Direction: Server -> Client (buffered in Peer::out, capped at ServerConfig::maxOutboxBytes)

3. Success Reply:
   {"jsonrpc":"2.0","id":42,"result":{"sum":2.5}}\n

4. Error Reply (`id` is echoed if valid, else `null`; `data` omitted when Null):
   {"jsonrpc":"2.0","id":42,"error":{"code":-32003,"message":"Not while recording.","data":{"recording":true}}}\n

5. Server-Push Topic Event (JSON-RPC Notification — NO `id` member; sent ONLY to subscribed peers):
   {"jsonrpc":"2.0","method":"demo.tick","params":{"tick":7}}\n
====================================================================================================
```

> **Stray Reply Suppression (`Server.hpp:698-700`):** Because the host never initiates JSON-RPC *requests* to clients, any valid `"jsonrpc":"2.0"` object sent by a client that lacks a string `"method"` field is treated as a stray reply and silently ignored.

### 4.2 Built-In `rpc.*` Methods & Topics Registered Automatically by `Server`

Every `Server` instance registers **2 built-in topics** (at `TopicId` `0` and `1`) and **6 built-in methods** in its constructor (`registerBuiltins()`, `Server.hpp:409-469`):

#### Built-In Methods

| Method | Access | Parameters Schema | Result Payload Shape | Behavior |
|---|---|---|---|---|
| **`rpc.describe`** | `Read` | `schema::nothing()` | `{"protocol": 1, "methods": [...], "topics": [...], "about": <about_>, "clients": <count>}` | Full live catalog of built-in + host methods & topics with full JSON Schemas and host metadata |
| **`rpc.hello`** | `Write` | `name` (`string`, `maxLength: 64`, req), `kind` (`enum: "editor"\|"agent"\|"tool"\|"test"`, req), `version` (`string`, `maxLength: 32`, opt) | `{"client": <id>, "protocol": 1, "about": <about_>}` | Names the calling client in the roster and broadcasts `rpc.clients` topic to subscribers |
| **`rpc.clients`** | `Read` | `schema::nothing()` | `{"clients": [{"id", "name", "kind", "version", "joinedMillis"}, ...]}` | Lists all attached clients (`joinedMillis` is ms elapsed since `Server::open()`) |
| **`rpc.ping`** | `Read` | `schema::nothing()` | `{}` | Executes inside `Server::pump()` on host main thread — a reply proves the main simulation loop is turning |
| **`rpc.subscribe`** | `Write` | `topics` (`array` of `string`, req) | `{"topics": [<all currently subscribed topic names>]}` | Validates EVERY topic name before mutating; fails atomically with `-32602` listing all known topics if any name is unknown; increments `listeners_[topic]` |
| **`rpc.unsubscribe`** | `Write` | `topics` (`array` of `string`, req) | `{"topics": [<remaining subscribed topic names>]}` | Validates all names first; decrements `listeners_[topic]` so `Server::wanted(topic)` returns `false` when zero clients listen |

#### Built-In Topics

| `TopicId` | Topic Name | Payload Schema | Emission Trigger |
|---:|---|---|---|
| `0` | **`rpc.clients`** | `{"clients": [<roster array>]}` | Automatically published on client join (`Arrival::Kind::Joined`), disconnect (`Arrival::Kind::Left`), and `rpc.hello` rename |
| `1` | **`rpc.activity`** | `{"client": u64, "name": str, "kind": str, "method": str, "ok": bool, "micros": i64}` | Published after every **non-`rpc.*`** method finishes (immediately or via `Server::resolve()`), allowing Orra Studio's Agents panel to display live call telemetry without infinite loops |

### 4.3 Complete Annotated Multi-Client Wire Transcript

The transcript below shows byte-exact newline-delimited frames exchanged over `/tmp/orra.sock` during a real multi-client session (matching `RemoteProtocolTest.cpp:testServer()`):

```text
# 1. Client 1 ("Studio") connects (getpeereid == geteuid) and identifies itself via rpc.hello
C1 -> S: {"jsonrpc":"2.0","id":1,"method":"rpc.hello","params":{"name":"Studio","kind":"editor"}}
S -> C1: {"jsonrpc":"2.0","id":1,"result":{"client":1,"protocol":1,"about":{"host":"test"}}}

# 2. Client 1 inspects the live self-describing method & topic catalog
C1 -> S: {"jsonrpc":"2.0","id":2,"method":"rpc.describe","params":{}}
S -> C1: {"jsonrpc":"2.0","id":2,"result":{"protocol":1,"methods":[{"name":"demo.add","summary":"Adds two numbers.","access":"read","params":{"type":"object","properties":{"a":{"type":"number","description":"First."},"b":{"type":"number","description":"Second."}},"required":["a","b"],"additionalProperties":false},"result":{}}, ...],"topics":[{"name":"rpc.clients", ...},{"name":"rpc.activity", ...},{"name":"demo.tick", ...}],"about":{"host":"test"},"clients":1}}

# 3. Client 2 ("Agent") connects, identifies itself, and subscribes to 3 topics
C2 -> S: {"jsonrpc":"2.0","id":10,"method":"rpc.hello","params":{"name":"Agent","kind":"agent"}}
S -> C2: {"jsonrpc":"2.0","id":10,"result":{"client":2,"protocol":1,"about":{"host":"test"}}}
C2 -> S: {"jsonrpc":"2.0","id":11,"method":"rpc.subscribe","params":{"topics":["demo.tick","rpc.clients","rpc.activity"]}}
S -> C2: {"jsonrpc":"2.0","id":11,"result":{"topics":["rpc.clients","rpc.activity","demo.tick"]}}

# 4. Atomic topic validation failure: unknown topic returns -32602 listing ALL valid topics
C2 -> S: {"jsonrpc":"2.0","id":12,"method":"rpc.subscribe","params":{"topics":["demo.none"]}}
S -> C2: {"jsonrpc":"2.0","id":12,"error":{"code":-32602,"message":"No topic is named demo.none. Topics are: rpc.clients, rpc.activity, demo.tick"}}

# 5. Client 1 invokes demo.add -> receives result AND triggers rpc.activity push to Client 2!
C1 -> S: {"jsonrpc":"2.0","id":3,"method":"demo.add","params":{"a":2,"b":0.5}}
S -> C1: {"jsonrpc":"2.0","id":3,"result":{"sum":2.5}}
S -> C2: {"jsonrpc":"2.0","method":"rpc.activity","params":{"client":1,"name":"Studio","kind":"editor","method":"demo.add","ok":true,"micros":4}}

# 6. Deferred call (demo.later) does NOT block subsequent rpc.ping; replies arrive out-of-order by id!
C1 -> S: {"jsonrpc":"2.0","id":"wait","method":"demo.later"}
C1 -> S: {"jsonrpc":"2.0","id":"now","method":"rpc.ping"}
S -> C1: {"jsonrpc":"2.0","id":"now","result":{}}
# ... later, on main thread, host calls server->resolve(ticket, ok({"done":true})) ...
S -> C1: {"jsonrpc":"2.0","id":"wait","result":{"done":true}}
S -> C2: {"jsonrpc":"2.0","method":"rpc.activity","params":{"client":1,"name":"Studio","kind":"editor","method":"demo.later","ok":true,"micros":16420}}

# 7. Notification (no "id"): handler runs (even if it throws), ZERO reply sent to Client 1
C1 -> S: {"jsonrpc":"2.0","method":"demo.throw"}
# (no reply emitted for C1; if C2 subscribed to rpc.activity, C2 receives {"ok":false,...})

# 8. Host refuses call with structured error.data
C1 -> S: {"jsonrpc":"2.0","id":4,"method":"demo.refuse"}
S -> C1: {"jsonrpc":"2.0","id":4,"error":{"code":-32003,"message":"Not while recording.","data":{"recording":true}}}

# 9. Client 1 disconnects -> pending tickets dropped, listeners decremented, Client 2 notified via rpc.clients
S -> C2: {"jsonrpc":"2.0","method":"rpc.clients","params":{"clients":[{"id":2,"name":"Agent","kind":"agent","version":"","joinedMillis":12}]}}
```

---

## 5. `Server.hpp` — `AF_UNIX` Lifecycle, Pump Scheduling, Deferred Calls & Backpressure

`engine::remote::Server` ([Server.hpp](../../Remote/Server.hpp)) is a self-contained, RAII-managed Unix domain socket host server (`~Server()` sets `stop_`, nudges the wake pipe, joins `"engine.remote"`, closes all peer/listener/wake file descriptors, and unlinks the bound socket file).

### 5.1 Socket Open, Stale Recovery & Security Handshake (`Server::open`)

`Server::open(socketPath, config, about)` performs six defensive steps before spawning `"engine.remote"`:
1. **Path Length Guard:** Validates `1 <= socketPath.size() < sizeof(sockaddr_un::sun_path)` (1 to 103 bytes on macOS; returns `code::unavailable` if too long).
2. **Owner-Only Parent Directory Creation:** If `create_directories(parent)` creates a new directory, immediately sets `chmod(parent, 0700)` (`S_IRWXU`).
3. **Live vs. Stale Socket Probe:** Opens a probe `AF_UNIX` socket and calls `::connect()`.
   - If `::connect() == 0`: another live host owns that path $\Rightarrow$ returns `fail(code::unavailable, "Another host is already serving ...")` **without** disturbing the live host!
   - If `::connect() != 0`: the file is a dead crash remnant $\Rightarrow$ `::unlink()` removes the stale socket safely.
4. **Owner-Only Socket Binding:** Calls `::socket()`, `::bind()`, `::chmod(path, 0600)` (`S_IRUSR | S_IWUSR`), and `::listen(listener_, 16)`.
5. **Non-Blocking Wake Pipe:** Creates `::pipe(wake_)` and sets `O_NONBLOCK | FD_CLOEXEC` (`quiet()`) on `listener_`, `wake_[0]`, and `wake_[1]`.
6. **Peer Admission (`admit()`):** On every `::accept()`, checks `::getpeereid(fd, &user, &group) == 0 && user == ::geteuid()` AND `peers_.size() < config_.maxClients`, sets `SO_NOSIGPIPE` (preventing broken-pipe `SIGPIPE` host crashes on macOS) and `O_NONBLOCK | FD_CLOEXEC`, assigns a monotonic `uint64_t` peer `id`, and pushes `Arrival::Kind::Joined` to `inbox_`.

### 5.2 Peer, Request & Deferred-Ticket State Machine

```mermaid
stateDiagram-v2
    [*] --> Accepted: ::accept() on listener_
    Accepted --> ClosedImmediate: getpeereid != geteuid OR peers_.size() >= maxClients
    Accepted --> Connected: SO_NOSIGPIPE + O_NONBLOCK -> enqueue(Joined)

    state Connected {
        [*] --> ReadingLine
        ReadingLine --> OversizedClose: line len > maxRequestBytes (even pre-newline) -> -32600 + closing=true
        ReadingLine --> FastReject: Parse error (-32700) / Bad envelope (-32600) / Non-object params (-32602) / queued_ >= maxQueuedRequests (-32002)
        FastReject --> ReadingLine: Append error to Peer::out (zero pump needed!)

        ReadingLine --> QueuedInInbox: Valid JSON-RPC 2.0 Request -> queued_++ + enqueue(Request)
        QueuedInInbox --> DispatchingOnMain: Server::pump() swaps inbox_ -> working_ (within pump_budget_us)
        DispatchingOnMain --> MethodNotFound: Registry::find == nullptr -> -32601
        DispatchingOnMain --> SchemaMismatch: mismatch(params) != "" -> -32602
        DispatchingOnMain --> HandlerRunning: Execute handler(params, call) inside try/catch

        HandlerRunning --> Replied: Sync ok()/fail() or caught exception (-32603) -> respond() + record(rpc.activity)
        HandlerRunning --> DeferredPending: Handler called call.defer() -> store Pending{ticket, client, id, began}
        DeferredPending --> Replied: Host calls Server::resolve(ticket, reply) -> respond() + record(rpc.activity)
        DeferredPending --> OrphanDropped: Peer disconnects -> Left erases matching pending_ entries

        Replied --> OutboxFlushing: post() -> dirty_=true + wake_[1] -> collect() + transmit()
        OutboxFlushing --> SlowReaderEvict: peer.out.size() - peer.sent > maxOutboxBytes -> closing=true
        OutboxFlushing --> ReadingLine: Buffer drained cleanly
    }

    Connected --> Reaping: EOF / recv error / POLLHUP / OversizedClose / SlowReaderEvict
    Reaping --> [*]: ::close(fd) + erase Peer + enqueue(Left) -> decrement listeners_ + announce(rpc.clients)
    ClosedImmediate --> [*]
```

### 5.3 Multi-Client Request, Deferred Frame-Capture & Topic Event Sequence

```mermaid
sequenceDiagram
    participant Studio as Client 1 (Orra Studio)
    participant Agent as Client 2 (orra MCP)
    participant Sock as Socket Thread (engine.remote)
    participant Main as Main Thread (Server::pump)

    Studio->>Sock: {"jsonrpc":"2.0","id":1,"method":"rpc.hello","params":{"name":"Studio","kind":"editor"}}
    Sock->>Main: enqueue(Request: rpc.hello)
    Main->>Main: pump() -> update Client 1 name/kind -> announce(rpc.clients)
    Main->>Sock: outbox_ reply(id=1) + wake_[1] nudge
    Sock-->>Studio: {"jsonrpc":"2.0","id":1,"result":{"client":1,"protocol":1,"about":{...}}}

    Agent->>Sock: {"jsonrpc":"2.0","id":10,"method":"rpc.subscribe","params":{"topics":["demo.tick","rpc.activity"]}}
    Sock->>Main: enqueue(Request: rpc.subscribe)
    Main->>Main: pump() -> listeners_[tick]++, listeners_[activity]++
    Main-->>Agent: {"jsonrpc":"2.0","id":10,"result":{"topics":["rpc.activity","demo.tick"]}}

    Note over Studio,Main: Deferred Multi-Frame Call (does NOT block subsequent RPCs!)
    Studio->>Sock: {"jsonrpc":"2.0","id":"cap","method":"frame.capture"}
    Studio->>Sock: {"jsonrpc":"2.0","id":"p","method":"rpc.ping"}
    Sock->>Main: enqueue(frame.capture), enqueue(rpc.ping)
    Main->>Main: pump(): frame.capture calls call.defer() -> stores Pending(ticket=42)
    Main->>Main: pump(): rpc.ping finishes immediately!
    Main-->>Studio: {"jsonrpc":"2.0","id":"p","result":{}}

    Note over Main: Next Metal frame renders & completes readback on Main Thread
    Main->>Main: server->resolve(42, ok(pngResult))
    Main->>Sock: outbox_ reply(id="cap") + rpc.activity notification + wake_[1]
    Sock-->>Studio: {"jsonrpc":"2.0","id":"cap","result":{"path":"..."}}
    Sock-->>Agent: {"jsonrpc":"2.0","method":"rpc.activity","params":{"client":1,"name":"Studio","kind":"editor","method":"frame.capture","ok":true,"micros":16400}}

    Main->>Main: if (server->wanted(tick)) server->publish(tick, {"tick":7})
    Sock-->>Agent: {"jsonrpc":"2.0","method":"demo.tick","params":{"tick":7}}
```

### 5.4 Two-Thread Synchronization, Budgeted `pump()` & Backpressure Mechanics

| Mechanism | Live Implementation (`Server.hpp`) | Engineering Consequence |
|---|---|---|
| **Zero-Alloc Idle `pump()`** | `if (!inboxReady_.load(acquire) && cursor_ == working_.size()) return;` (`lines 144-145`) | Costs 1 atomic load when idle; never acquires `inboxLock_`, never calls `Clock::now()`, allocates `0` bytes |
| **Batched Swap & Time-Slicing** | When `cursor_ == working_.size()`, swaps `inbox_` into `working_` under `inboxLock_` and runs handlers until `working_` empties OR `Clock::now() >= deadline` (`pumpBudgetMicros`, default `2000 µs = 2 ms`) | Guarantees a burst of slow calls cannot drop a 60 fps (`16.6 ms`) game frame; remaining items in `working_` resume in strict FIFO order on the next frame's `pump()` |
| **Coalesced Wake Pipe (`nudge()`)** | `if (wake_[1] >= 0 && dirty_.exchange(false, acq_rel)) ::write(wake_[1], &byte, 1);` (`lines 255-260`) | Multiple replies and topic publishes during one `pump()` coalesce into a single 1-byte wake write to unblock `::poll(..., -1)` |
| **Queue Saturation Fast-Fail** | Socket thread checks `queued_.load(acquire) >= config_.maxQueuedRequests` BEFORE enqueueing (`line 707`) and immediately writes `code::busy (-32002)` to `peer.out` | Even if the main thread is frozen or paused at a breakpoint, callers get immediate `busy` backpressure without unbounded memory growth |
| **Pre-Newline Line Cap** | `receive()` measures `(end == npos ? in.size() : end) - start > config_.maxRequestBytes` BEFORE `'\n'` arrives (`line 654`), sends `-32600`, clears `peer.in`, sets `peer.closing = true` | A malicious or runaway client sending gigabytes without a newline is terminated immediately after 1 MiB (default) |
| **Slow-Reader Outbox Cap** | `collect()` checks `peer.out.size() - peer.sent > config_.maxOutboxBytes` (`line 612`) and sets `peer.closing = true` | A client subscribed to high-rate topics that stops reading its socket is evicted rather than growing server RAM past 16 MiB |
| **Handler Exception Sandbox** | `invoke()` wraps `method->handler(...)` in `try/catch(std::exception)` and `catch(...)`, resetting `call.deferred = false` and returning `code::internalError (-32603)` | A buggy tool handler can never crash a live game or Studio session |

### 5.5 `ServerConfig` Reference (`OrraMetal/Engine/Config/Remote/server_config.json`)

Logical config path: `"Remote/Server"` (`ServerConfig::loadDefaultConfig(registry)`). Verified 100% identical to C++ struct defaults by `RemoteProtocolTest.cpp:testConfig()`.

| JSON Key | C++ Field | Type | Default | Valid Range | Purpose |
|---|---|---|---:|---|---|
| `schema_version` | *(checked)* | `uint32_t` | `1` | `1` | Strict schema check (`requireSchemaVersion(1u)`) |
| `max_clients` | `maxClients` | `uint32_t` | `16` | `[1, 64]` | Max concurrent same-UID `AF_UNIX` peers accepted before extra connections are closed immediately |
| `max_request_bytes` | `maxRequestBytes` | `uint32_t` | `1048576` (1 MiB) | `[1024, 67108864]` (`1 KiB .. 64 MiB`) | Max bytes per incoming JSON-RPC request line (checked before `'\n'`) |
| `max_queued_requests` | `maxQueuedRequests` | `uint32_t` | `256` | `[1, 65536]` | Max queued `Arrival::Kind::Request` items awaiting `pump()`; overflow returns `code::busy (-32002)` |
| `max_outbox_bytes` | `maxOutboxBytes` | `uint32_t` | `16777216` (16 MiB) | `[65536, 1073741824]` (`64 KiB .. 1 GiB`) | Max unsent buffered reply/event bytes per peer before slow-reader disconnect |
| `pump_budget_us` | `pumpBudgetMicros` | `uint32_t` | `2000` (2 ms) | `[50, 1000000]` (`50 µs .. 1 s`) | Per-frame main-thread wall-clock budget for `Server::pump()` |

```mermaid
xychart-beta
    title "ServerConfig Shipped Defaults vs Configurable Maximums (Normalized KiB / Count)"
    x-axis ["max_clients (cnt)", "max_req (MiB)", "max_outbox (MiB)", "pump_budget (ms)"]
    y-axis "Shipped Default Value" 0 --> 20
    bar [16, 1, 16, 2]
```

*(Verified configurable upper bounds from `Server.hpp:44-48`: `max_clients <= 64`, `max_request_bytes <= 64 MiB`, `max_queued_requests <= 65,536`, `max_outbox_bytes <= 1 GiB`, `pump_budget_us <= 1,000 ms`.)*

### 5.6 Internal Threading, Atomic Memory Ordering, `poll()` Loop & Memory Budget Analysis

#### Atomic Synchronization & Lock-Ordering Proof (`Server.hpp:728-736`)

`Server` shares exactly **two mutexes** (`inboxLock_`, `outboxLock_`) and **four atomics** (`inboxReady_`, `queued_`, `dirty_`, `stop_`) between the host owner thread and `"engine.remote"`:

| Shared Primitive | Writer(s) | Reader(s) | Memory Order | Invariant / Purpose |
|---|---|---|---|---|
| `inboxLock_` + `inbox_` | Socket thread (`enqueue`), Owner thread (`pump` swap) | Owner thread (`pump` swap) | `std::lock_guard` (never nested with `outboxLock_`) | Transfers `Joined`, `Left`, and `Request` `Arrival` batches in $O(1)$ `std::vector::swap()` |
| `inboxReady_` (`atomic<bool>`) | Socket (`store(true, release)` inside `inboxLock_`); Owner (`store(false, release)` after swap) | Owner (`load(acquire)` before touching mutex!) | Release / Acquire | Enables **0-lock, 0-alloc idle `pump()`** fast path |
| `queued_` (`atomic<uint32_t>`) | Socket (`fetch_add(1, acq_rel)` on Request enqueue); Owner (`fetch_sub(1, acq_rel)` on Request handle) | Socket (`load(acquire)` vs `maxQueuedRequests`) | Acquire / Acq_Rel | Counts ONLY `Arrival::Kind::Request` so `Joined`/`Left` lifecycle events can never be blocked by a full queue |
| `outboxLock_` + `outbox_` | Owner thread (`post`), Socket thread (`collect` swap) | Socket thread (`collect` swap) | `std::lock_guard` (never nested with `inboxLock_`) | Transfers serialized reply/event `Departure` lines in $O(1)$ `std::vector::swap()` |
| `dirty_` (`atomic<bool>`) | Owner (`store(true, release)` in `post()`; `~Server()`) | Owner (`exchange(false, acq_rel)` in `nudge()`) | Release / Acq_Rel | Coalesces N replies/events into **1** self-pipe wake byte per `pump()` / `publish()` / `resolve()` |
| `stop_` (`atomic<bool>`) | Owner (`~Server()` `store(true, release)`) | Socket thread (`serve()` loop `load(acquire)`) | Release / Acquire | Clean thread shutdown without busy polling |

> **Deadlock-Freedom Proof:** `inboxLock_` is held ONLY during `inbox_.push_back()` (socket thread) or `working_.swap(inbox_)` (owner thread). `outboxLock_` is held ONLY during `outbox_.push_back()` (owner thread) or `taken.swap(outbox_)` (socket thread). Neither lock is ever acquired while the other is held, and no handler or POSIX I/O syscall executes while holding either lock!

#### Socket Thread `serve()` Exact `poll()` Cycle (`Server.hpp:515-551`)

Each iteration of `"engine.remote"` executes in strictly fixed order:
1. **Build `watched` `pollfd` table:**
   - `watched[0] = { wake_[0], POLLIN, 0 }` (self-pipe wakeup from `nudge()` / `~Server()`).
   - `watched[1] = { listener_, POLLIN, 0 }` (incoming `AF_UNIX` connections).
   - `watched[2 + i] = { peers_[i].fd, POLLIN | (peers_[i].sent < peers_[i].out.size() ? POLLOUT : 0), 0 }` (never polls `POLLOUT` when a peer has nothing to write $\Rightarrow$ zero CPU spin when idle!).
2. **Block in `::poll(..., -1)`** (retrying cleanly on `EINTR`).
3. **Drain `wake_[0]`** (`char sink[64]` non-blocking loop) if `watched[0].revents & POLLIN`.
4. **`collect()`:** Swaps `outbox_` into local vector, appends lines to matching `peer.out`, and marks `peer.closing = true` if `departure.close` or `peer.out.size() - peer.sent > config_.maxOutboxBytes`.
5. **Receive phase:** For each peer `i`, if `POLLIN`, runs `receive(peer)` (drains `::recv` in `64 KiB` stack chunks, enforces `maxRequestBytes` BEFORE `'\n'`, strips `\r`, parses JSON-RPC envelopes via `take()`). Else if `POLLHUP | POLLERR | POLLNVAL`, marks `peer.closing = true`.
6. **Transmit phase:** Runs `transmit(peer)` on every peer (writes non-blocking `::send`, handles `EAGAIN`/`EWOULDBLOCK`/`EINTR`, clears `peer.out` and resets `peer.sent = 0` once fully flushed).
7. **Accept phase:** If `watched[1].revents & POLLIN`, runs `admit()` (`accept` loop $\to$ `getpeereid` UID check $\to$ `maxClients` check $\to$ `SO_NOSIGPIPE` $\to$ `enqueue(Joined)`).
8. **`reap()`:** Closes `fd`, erases `Peer`, and calls `enqueue(Left)` for every peer marked `closing == true`.

#### Worst-Case Server Memory Bound Formula

$$\text{Max Server RAM} \le \text{maxClients} \times \left(\text{maxRequestBytes} + \text{maxOutboxBytes}\right) + \text{maxQueuedRequests} \times \text{maxRequestBytes}$$

With shipped `server_config.json` defaults (`16` clients, `1 MiB` request cap, `16 MiB` outbox cap, `256` queued requests):
- Idle memory footprint with 0 queued requests: **~few KiB** (empty vectors + 1 listener fd + 2 pipe fds + 1 thread stack).
- Hard upper bound against pathological runaway clients: **`<= 16 × 17 MiB + 256 × 1 MiB = 528 MiB`** (impossible for a misbehaving local client to OOM a 128 GiB Apple Silicon workstation).

### 5.7 `RemoteProtocolTest.cpp` Verification Matrix (All 6 Suites)

| Suite (`RemoteProtocolTest.cpp`) | Lines | Exact Behaviors & Edge Cases Proven |
|---|---|---|
| `testJson()` | `61–103` | Round-trip stability, member order preservation, `1e3` whole-number coercion, UTF-16 surrogate pair `\ud83d\ude00` $\to$ 4-byte UTF-8, `\x01` $\to$ `\u0001`, `Inf` $\to$ `"null"`, `INT64_MIN`/`INT64_MAX`/`INT64_MAX+1`/`UINT64_MAX`, shortest `0.1` round-trip, all 21 malformed inputs, `maxDepth = 64` (60 ok / 70 rejected), in-place `set()` |
| `testSchema()` | `105–130` | All 10 `mismatch()` cases (required, range, whole-float integer, fractional rejection, enum choices, array element index path, unknown-field hint, `schema::nothing()`, root type) |
| `testRegistry()` | `132–166` | Sorted `methods_` order, dense `TopicId` (`0..T-1`), `kNoTopic`, `describe()` catalog JSON, `std::logic_error` on duplicate name, null handler, and all 7 malformed `wellNamed()` names (`demo`, `Demo.x`, `.x`, `x.`, `a..b`, `a.b c`, `a.1b`) |
| `testServer()` | `293–453` | `0600` socket & `0700` dir `stat()` permissions, second-host refusal, `rpc.hello`/`rpc.describe`/`rpc.ping`/`rpc.clients`/`rpc.subscribe`/`rpc.unsubscribe`, unknown method/params/refused+`data`/thrown exception, parse/envelope/fractional-id/array-params errors, notification silence, non-blocking deferred `call.defer()` + `resolve()`, topic delivery & `rpc.activity` audit, orphan ticket cleanup on disconnect, **0 heap allocations across 100,000 idle `pump()` + `wanted()` iterations** |
| `testLimits()` | `455–530` | Stale dead-host socket automatic replacement, immediate socket-thread `code::busy (-32002)` on 10 calls with `maxQueuedRequests=4` (without calling `pump()`!), `pump_budget_us=50` executing exactly 1 `300 µs` slow call per `pump()` while preserving FIFO order, oversized `6,000 B` line (`> 4096`) emitting `-32600` and closing connection, `> 103 B` socket path refusal |
| `testConfig()` | `532–552` | Verifies shipped `Engine/Config/Remote/server_config.json` matches C++ `ServerConfig{}` defaults field-for-field and rejects out-of-range `"max_clients": 0` |

---

## 6. Connection, Auth, Error & Reconnect Triage Decision Tree

```mermaid
flowchart TD
    ERR["Remote IPC Failure / Disconnect / Error Reply"] --> STAGE{"Where Did Failure Occur?"}

    STAGE -- "Host Server::open() Failed" --> O1{"Inspect Error.message"}
    O1 -- "Socket path must be 1 to 103 bytes" --> O_LEN["Shorten socketPath (macOS sun_path is 104 B including NUL; avoid deep nested dirs)"]
    O1 -- "Another host is already serving" --> O_LIVE["Live Orra host is already running on that socket -> connect as client or choose distinct slot path"]
    O1 -- "bind / listen / pipe failed" --> O_SYS["Check parent dir permissions/existence and ulimit -n open file descriptors"]

    STAGE -- "Client Connect Closed Immediately (EOF)" --> C1{"Why Did Server Close Immediately?"}
    C1 -- "Different macOS UID / sudo / sandbox" --> C_UID["getpeereid() rejected UID != host geteuid() -> run client under the exact same user account"]
    C1 -- "Too many attached tools" --> C_MAX["peers_.size() >= max_clients (default 16) -> close idle clients or raise max_clients (up to 64)"]

    STAGE -- "JSON-RPC Error Reply Received" --> R1{"Check error.code"}
    R1 -- "-32700 parseError" --> E_PARSE["Fix malformed JSON / unescaped control chars / invalid UTF-8 at exact byte offset reported in message"]
    R1 -- "-32600 invalidRequest" --> E_REQ{"Did socket close right after?"}
    E_REQ -- Yes --> E_BIG["Line exceeded max_request_bytes (1 MiB) -> chunk payload or raise max_request_bytes"]
    E_REQ -- No --> E_ENV["Ensure root object has jsonrpc='2.0' and integer/string id (no fractional/null/bool id)"]
    R1 -- "-32601 methodNotFound" --> E_METH["Call rpc.describe to discover exact live owner.verb methods"]
    R1 -- "-32602 invalidParams" --> E_PAR["Ensure params is a JSON Object (never array) and fix exact field/range/enum named in error.message"]
    R1 -- "-32603 internalError" --> E_INT["Host C++ handler threw exception -> inspect error.message and fix host handler"]
    R1 -- "-32002 busy" --> E_BUSY["Host inbox saturated (max_queued_requests) or singleton op in flight -> exponential backoff and retry"]
    R1 -- "-32001 / -32003 / -32004" --> E_HOST["Read actionable message: unavailable (host state), refused (policy/destructive), cancelled (disconnect/shutdown)"]

    STAGE -- "Connected Client Dropped Mid-Session" --> D1{"Was client subscribed to topics?"}
    D1 -- Yes --> D_SLOW["Slow reader exceeded max_outbox_bytes (16 MiB) -> drain socket asynchronously or unsubscribe unused topics"]
    D1 -- No --> D_HOST["Host process exited or ~Server() ran -> poll for socket reconnect & re-run rpc.hello + rpc.subscribe"]
```

---

## 7. Production Integration Recipes (C++20 Host, Deferred Async Calls, Python & CLI Clients)

### Recipe 1: Opening `Server` from `ConfigRegistry`, Registering Methods/Topics & Zero-Alloc Main-Loop Pumping

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Remote/Server.hpp"

#include <cstdio>
#include <filesystem>
#include <memory>

struct HostRemoteBridge {
    std::unique_ptr<engine::remote::Server> server;
    engine::remote::TopicId tickTopic = engine::remote::kNoTopic;

    bool start( engine::core::ConfigRegistry& configs,
                const std::filesystem::path& socketPath,
                float& liveRainMmPerHour )
    {
        using namespace engine::remote;

        // 1. Load mirrored Engine/Config/Remote/server_config.json (with any studio override patches).
        auto cfgRes = ServerConfig::loadDefaultConfig( configs );
        if ( !cfgRes )
            return false;

        // 2. Open owner-only AF_UNIX socket (0700 parent if created, 0600 socket, stale-socket recovery).
        Json about = Json::object()
                         .set( "engine", "OrraMetal" )
                         .set( "platform", "macOS-arm64" );
        auto openRes = Server::open( socketPath, *cfgRes.value(), std::move( about ) );
        if ( !openRes ) {
            std::fprintf( stderr, "Remote Server::open failed (%d): %s\n",
                          openRes.error().code, openRes.error().message.c_str() );
            return false;
        }
        server = std::move( openRes ).value();

        // 3. Register methods (owner.verb, strict JSON Schema, explicit Access tier).
        Registry& reg = server->registry();
        reg.add( Method{
            "weather.get",
            "Returns the current precipitation rate in millimetres per hour.",
            Access::Read,
            schema::nothing(),
            schema::object( { { "rain", schema::number( 0.0, 80.0, "Millimetres per hour." ) } } ),
            [&liveRainMmPerHour]( const Json&, Call& ) {
                return ok( Json::object().set( "rain", static_cast<double>( liveRainMmPerHour ) ) );
            } } );

        reg.add( Method{
            "weather.set",
            "Sets the rain rate for the current place, in millimetres per hour.",
            Access::Write,
            schema::object( { { "rain", schema::number( 0.0, 80.0, "Millimetres per hour." ) } } ),
            schema::object( { { "rain", schema::number( 0.0, 80.0, "Applied millimetres per hour." ) } } ),
            [&liveRainMmPerHour]( const Json& params, Call& ) {
                // params.rain is ALREADY verified to be a number in [0.0, 80.0] by Server::invoke()!
                liveRainMmPerHour = static_cast<float>( params.at( "rain" ).number() );
                return ok( Json::object().set( "rain", static_cast<double>( liveRainMmPerHour ) ) );
            } } );

        // 4. Register an opt-in event topic (zero serialization cost when zero clients subscribe!).
        tickTopic = reg.add( Topic{
            "sim.tick",
            "Periodic simulation heartbeat published at ~10 Hz while subscribed.",
            schema::object( { { "tick", schema::integer( 0, INT64_MAX, "Monotonic simulation tick." ) } } ) } );
        return true;
    }

    // Call once per frame on the host's main thread between simulation steps (0 allocs when idle!).
    void frameStep( uint64_t simTick ) {
        if ( !server )
            return;
        server->pump();
        if ( ( simTick % 6u ) == 0u && server->wanted( tickTopic ) ) {
            server->publish( tickTopic, Json::object().set( "tick", simTick ) );
        }
    }
};
```

### Recipe 2: Deferred Multi-Frame Handler (`call.defer()` + `server->resolve()`) with Timeout Protection

```cpp
#include "Engine/Remote/Server.hpp"

#include <chrono>
#include <utility>

struct PendingFrameCapture {
    uint64_t ticket = 0;
    std::chrono::steady_clock::time_point requestedAt{};

    void registerMethod( engine::remote::Server& server ) {
        using namespace engine::remote;
        server.registry().add( Method{
            "frame.capture",
            "Captures the next rendered Metal frame to a PNG file and returns its path.",
            Access::Read,
            schema::nothing(),
            schema::object( { { "path", schema::string( "Absolute path to saved PNG." ) } } ),
            [this]( const Json&, Call& call ) {
                if ( ticket != 0u )
                    return fail( code::busy, "A frame capture is already waiting for the next frame." );
                ticket = call.defer();
                requestedAt = std::chrono::steady_clock::now();
                return ok(); // Dropped automatically because call.deferred == true
            } } );
    }

    // Invoked on the main thread once Metal readback completes (safe even if caller disconnected!).
    void onFramePngReady( engine::remote::Server& server, std::string_view pngPath ) {
        if ( ticket == 0u )
            return;
        const uint64_t t = std::exchange( ticket, 0u );
        server.resolve( t, engine::remote::ok( engine::remote::Json::object().set( "path", pngPath ) ) );
    }

    // Invoked periodically on the main thread so tickets never hang forever if rendering is paused.
    void checkTimeout( engine::remote::Server& server ) {
        if ( ticket == 0u )
            return;
        const auto elapsed = std::chrono::steady_clock::now() - requestedAt;
        if ( elapsed > std::chrono::seconds( 2 ) ) {
            const uint64_t t = std::exchange( ticket, 0u );
            server.resolve( t, engine::remote::fail(
                engine::remote::code::unavailable,
                "No rendered frame arrived within 2 seconds; resume presentation and try again." ) );
        }
    }
};
```

### Recipe 3: Zero-Dependency Python 3 `AF_UNIX` JSON-RPC 2.0 Client (Demultiplexing Replies & Push Events)

```python
#!/usr/bin/env python3
"""Minimal zero-dependency Python 3 client for OrraMetal's Engine/Remote AF_UNIX JSON-RPC 2.0 server."""
from __future__ import annotations

import json
import socket
from typing import Any, Dict, List, Optional


class OrraRemoteClient:
    def __init__(self, socket_path: str, timeout_s: float = 5.0) -> None:
        self._sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self._sock.settimeout(timeout_s)
        self._sock.connect(socket_path)
        self._buf = bytearray()
        self._next_id = 1
        self.events: List[Dict[str, Any]] = []

    def close(self) -> None:
        self._sock.close()

    def _send_line(self, obj: Dict[str, Any]) -> None:
        wire = (json.dumps(obj, separators=(",", ":"), allow_nan=False) + "\n").encode("utf-8")
        self._sock.sendall(wire)

    def _recv_message(self) -> Dict[str, Any]:
        while True:
            nl = self._buf.find(b"\n")
            if nl != -1:
                line = bytes(self._buf[:nl]).decode("utf-8")
                del self._buf[: nl + 1]
                return json.loads(line)
            chunk = self._sock.recv(65536)
            if not chunk:
                raise ConnectionError("OrraMetal remote host closed the AF_UNIX socket")
            self._buf.extend(chunk)

    def call(self, method: str, params: Optional[Dict[str, Any]] = None) -> Dict[str, Any]:
        req_id = self._next_id
        self._next_id += 1
        req: Dict[str, Any] = {"jsonrpc": "2.0", "id": req_id, "method": method}
        if params is not None:
            req["params"] = params
        self._send_line(req)
        while True:
            msg = self._recv_message()
            # Server-push notifications have "method" and no "id"; buffer them cleanly!
            if "method" in msg and "id" not in msg:
                self.events.append(msg)
                continue
            if msg.get("id") != req_id:
                raise RuntimeError(f"Mismatched JSON-RPC id: expected {req_id}, got {msg.get('id')}")
            if "error" in msg:
                err = msg["error"]
                raise RuntimeError(f"RPC error {err['code']}: {err['message']}")
            return msg["result"]


# Example usage against a running ORRA_REMOTE=1 host:
# client = OrraRemoteClient("/path/to/orra.sock")
# hello  = client.call("rpc.hello", {"name": "AutoQA", "kind": "tool", "version": "1.0"})
# spec   = client.call("rpc.describe")
# client.call("rpc.subscribe", {"topics": ["rpc.clients", "rpc.activity"]})
# client.call("rpc.ping")
```

### Recipe 4: Terminal Diagnostics & Running `RemoteProtocolTest`

```bash
# 1. Inspect a live OrraMetal remote socket directly from zsh using BSD nc (-U for AF_UNIX)
printf '{"jsonrpc":"2.0","id":1,"method":"rpc.describe"}\n' | nc -U -w 2 /path/to/orra.sock

# 2. Verify host main loop is turning & inspect attached Studio/Agent roster
printf '{"jsonrpc":"2.0","id":1,"method":"rpc.ping"}\n{"jsonrpc":"2.0","id":2,"method":"rpc.clients"}\n' \
  | nc -U -w 2 /path/to/orra.sock

# 3. Build & execute the full RemoteProtocolTest suite (JSON, Schema, Registry, Server, Limits, Zero-Alloc, Config)
make -s -f OrraMetal/Makefile Saved/OrraMetal/RemoteProtocolTest
./Saved/OrraMetal/RemoteProtocolTest OrraMetal
# Expected stdout: RemoteProtocolTest: ALL PASSED
```

### Recipe 5: Production C++20 Non-Blocking `AF_UNIX` Client Helper (Reply & Event Demultiplexer)

```cpp
#include "Engine/Remote/Protocol.hpp"

#include <chrono>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

class RemoteUnixClient {
    int fd_ = -1;
    int64_t nextId_ = 1;
    std::string rxBuf_;
    std::vector<engine::remote::Json> queuedEvents_;

public:
    ~RemoteUnixClient() { close(); }

    bool connect( const std::filesystem::path& socketPath ) {
        close();
        const std::string p = socketPath.string();
        sockaddr_un addr{};
        if ( p.empty() || p.size() >= sizeof( addr.sun_path ) )
            return false;
        addr.sun_family = AF_UNIX;
        std::memcpy( addr.sun_path, p.data(), p.size() );
        fd_ = ::socket( AF_UNIX, SOCK_STREAM, 0 );
        if ( fd_ < 0 )
            return false;
        const int on = 1;
        (void)::setsockopt( fd_, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof( on ) );
        if ( ::connect( fd_, reinterpret_cast<const sockaddr*>( &addr ), sizeof( addr ) ) != 0 ) {
            close();
            return false;
        }
        return true;
    }

    void close() noexcept {
        if ( fd_ >= 0 )
            ::close( fd_ );
        fd_ = -1;
        rxBuf_.clear();
    }

    bool sendRawLine( std::string_view compactJson ) const {
        std::string frame( compactJson );
        frame.push_back( '\n' );
        size_t sent = 0u;
        while ( sent < frame.size() ) {
            const ssize_t n = ::write( fd_, frame.data() + sent, frame.size() - sent );
            if ( n < 0 ) {
                if ( errno == EINTR )
                    continue;
                return false;
            }
            if ( n == 0 )
                return false;
            sent += static_cast<size_t>( n );
        }
        return true;
    }

    std::optional<engine::remote::Json> readMessage( int timeoutMs = 2000 ) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds( timeoutMs );
        for ( ;; ) {
            if ( const size_t nl = rxBuf_.find( '\n' ); nl != std::string::npos ) {
                auto parsed = engine::remote::Json::parse( std::string_view( rxBuf_.data(), nl ) );
                rxBuf_.erase( 0u, nl + 1u );
                return parsed ? std::optional<engine::remote::Json>( std::move( parsed ).value() )
                              : std::nullopt;
            }
            const auto now = std::chrono::steady_clock::now();
            if ( now >= deadline )
                return std::nullopt;
            const int remMs = static_cast<int>(
                std::chrono::duration_cast<std::chrono::milliseconds>( deadline - now ).count() );
            pollfd pfd{ fd_, POLLIN, 0 };
            const int rc = ::poll( &pfd, 1, std::max( 1, remMs ) );
            if ( rc < 0 ) {
                if ( errno == EINTR )
                    continue;
                return std::nullopt;
            }
            if ( rc == 0 )
                continue;
            char chunk[16384];
            const ssize_t got = ::read( fd_, chunk, sizeof( chunk ) );
            if ( got <= 0 )
                return std::nullopt;
            rxBuf_.append( chunk, static_cast<size_t>( got ) );
        }
    }

    engine::remote::Reply call( std::string_view method,
                                const engine::remote::Json& params = engine::remote::Json::object(),
                                int timeoutMs = 2000 ) {
        using namespace engine::remote;
        const int64_t id = nextId_++;
        const std::string line = Json::object()
                                     .set( "jsonrpc", "2.0" )
                                     .set( "id", id )
                                     .set( "method", method )
                                     .set( "params", params )
                                     .text();
        if ( !sendRawLine( line ) )
            return fail( code::unavailable, "Failed to write request to AF_UNIX socket." );
        for ( ;; ) {
            auto msg = readMessage( timeoutMs );
            if ( !msg )
                return fail( code::unavailable, "Timed out or disconnected waiting for RPC reply." );
            if ( msg->has( "method" ) && !msg->has( "id" ) ) {
                queuedEvents_.push_back( std::move( *msg ) );
                continue;
            }
            if ( msg->has( "error" ) ) {
                const Json& e = msg->at( "error" );
                return fail( static_cast<int32_t>( e.at( "code" ).integer( code::internalError ) ),
                             std::string( e.at( "message" ).string() ), e.at( "data" ) );
            }
            return ok( msg->at( "result" ) );
        }
    }

    std::vector<engine::remote::Json>& events() noexcept { return queuedEvents_; }
};
```

### Recipe 6: Scaling Remote Server Limits via Partial JSON Config Override (`Remote/Server`)

To support high-volume multi-agent CI farms (up to 64 concurrent clients, 16 MiB inline mesh/graph payloads, and 64 MiB per-peer outboxes) without modifying `OrraMetal/Engine/Config/Remote/server_config.json`, place a partial override patch in your project's `ORRA_CONFIG_OVERRIDES` directory (or call `ConfigRegistry::setEngineOverrideJson`):

```json
// MyOverrides/Remote/server_config.json (partial patch merged over Engine/Config/Remote/server_config.json)
{
  "max_clients": 48,
  "max_request_bytes": 16777216,
  "max_queued_requests": 1024,
  "max_outbox_bytes": 67108864,
  "pump_budget_us": 4000
}
```

Verify config mirroring & Engine/Game boundary isolation in CI after any Remote API changes:

```bash
Tools/orra mirror
```

---

## 8. Complete Public API Summary (`Server.hpp` & `Protocol.hpp`)

### 8.1 `Server` Public Methods (`Server.hpp`)

| Method | Thread Affinity | Allocates? | Description |
|---|---|---|---|
| `static Server::open(socketPath, config = {}, about = {})` | Startup (owner) | Yes (init) | Validates path (`1..103 B`), creates `0700` dir, probes live vs. stale socket, binds `0600` socket, spawns `"engine.remote"` thread |
| `~Server()` | Owner | No | Signals `stop_`, nudges wake pipe, joins socket thread, closes all fds, unlinks bound socket file |
| `registry()` | Owner | No | Returns `Registry&` for registering methods/topics (must be called only on owner thread!) |
| `path()` | Any (immutable) | No | Returns `const std::filesystem::path&` bound socket path |
| `clients()` | Owner | No | Returns `clients_.size()` currently tracked on owner thread (updated as `Joined`/`Left` arrivals are pumped) |
| `pump()` | Owner | **0 when idle** | Drains `inbox_` into `working_` and executes handlers up to `config_.pumpBudgetMicros`, then nudges socket thread |
| `wanted(TopicId)` | Owner | No | $O(1)$ check `topic < listeners_.size() && listeners_[topic] != 0`; always gate payload construction behind this! |
| `publish(TopicId, const Json& payload)` | Owner | Only if `wanted` | Serializes JSON-RPC 2.0 notification once and posts to every subscribed client, then nudges socket thread |
| `resolve(uint64_t ticket, Reply)` | Owner | Yes (reply str) | Completes a deferred call; safe no-op if client disconnected or ticket already resolved |

### 8.2 `Protocol.hpp` Core Structures

| Struct / Alias | Fields | Notes |
|---|---|---|
| `Error` | `int32_t code = code::internalError`, `std::string message`, `Json data` | Returned inside `Reply` on failure; `data` omitted on wire if `Null` |
| `Call` | `uint64_t client`, `std::string_view clientName`, `uint64_t ticket`, `bool deferred`; `uint64_t defer() noexcept` | Passed to every `Handler`; calling `defer()` discards the synchronous `Reply` |
| `Method` | `std::string name`, `std::string summary`, `Access access = Access::Read`, `Json params = schema::nothing()`, `Json result = schema::any()`, `Handler handler` | Registered via `Registry::add(Method)` (throws `std::logic_error` on bad name/duplicate/null handler) |
| `Topic` | `std::string name`, `std::string summary`, `Json payload = schema::any()` | Registered via `Registry::add(Topic) -> TopicId` |

---

## 9. Audited Subtleties, Edge Cases & Troubleshooting Playbook

### 9.1 Live Code Subtleties & Nuances Audited on Disk

| # | Location | Verified Live Behavior | Practical Guidance |
|---|---|---|---|
| **1** | `Server.hpp:84-86` | `chmod(parent, S_IRWXU)` (`0700`) runs ONLY when `std::filesystem::create_directories()` returns `true` (directory newly created); pre-existing parent directories keep their existing mode (while the socket file itself is ALWAYS `chmod 0600`). | Place sockets inside a dedicated per-session or `Saved/OrraMetal/` subdirectory owned by the user; rely on `0600` + `getpeereid()` for peer isolation. |
| **2** | `Server.hpp:108` vs `Server.hpp:44` | Kernel `::listen(listener_, 16)` backlog is fixed at `16`, while `ServerConfig::maxClients` is configurable up to `64`. | Simultaneous burst connects > 16 before `accept()` drains could experience kernel listen-queue delay; steady-state concurrency still scales cleanly to 64 clients. |
| **3** | `Server.hpp:691, 701-706` | Stricter than baseline JSON-RPC 2.0: `"id"` (when present) MUST be `isString() || isInt()` (fractional numbers like `1.5` or `null`/`bool` fail with `-32600`), and `"params"` (when non-null) MUST be a JSON Object (positional array params like `[1]` fail with `-32602`). | Always send string or integer `"id"` values and named JSON Object `"params"` (or omit `"params"` for `schema::nothing()` methods). |
| **4** | `Server.hpp:122-136` vs `Protocol.hpp:37` | `~Server()` stops the socket thread and drops `pending_` without transmitting `code::cancelled (-32004)` replies over sockets; clients instead observe EOF on socket close. | If graceful shutdown notices are desired for deferred tickets, explicitly call `server->resolve(ticket, fail(code::cancelled, ...))` and let the socket drain before destroying `Server`. |
| **5** | `Server.hpp:330` | `record()` intentionally suppresses `rpc.activity` notifications for any method whose name starts with `"rpc."`. | Prevents infinite telemetry storms from `rpc.ping`/`rpc.clients`/`rpc.subscribe`; only host-domain methods (`camera.*`, `sim.*`, `weather.*`, etc.) appear on `rpc.activity`. |
| **6** | `Protocol.hpp:201-218` vs `58-131` | `mismatch()` enforces `maxLength` (in UTF-8 **bytes**), `minItems`, and `maxItems`, even though `namespace schema` has no public convenience wrappers for those three keywords (`Server.hpp:471` attaches `"maxLength"` manually via `.set("maxLength", N)`). | Attach `.set("maxLength", N)`, `.set("minItems", N)`, or `.set("maxItems", N)` onto `schema::string()` / `schema::list()` objects whenever bounded lengths are needed. |
| **7** | `Protocol.hpp:150, 171-184` | `typeMatches()` returns `true` for unrecognized `"type"` strings, and `sameScalar()` only compares scalars (`string`, `number`, `bool`, `null`) inside `"enum"`. | Stick to the 7 standard JSON Schema types (`object`, `array`, `string`, `boolean`, `number`, `integer`, `null`) and scalar `enum` lists. |
| **8** | `Protocol.hpp:322-340` | `wellNamed()` requires at least one `.`, lowercase `[a-z]` start per segment, and `[a-zA-Z0-9]` body — underscores (`_`) and hyphens (`-`) are **forbidden** and throw `std::logic_error`. | Name methods in camelCase segments like `render.setExposure` (note: MCP tools transform `.` to `_` on the client side, e.g. `render_setExposure`). |
| **9** | `Json.hpp:85, 95, 563-577, 607-610` | Integers `> INT64_MAX` become `Kind::Number` (`double`); `isWhole()` caps `double` at `< 9.0e18` to prevent UB; `write()` serializes `NaN`/`±Inf` as `"null"` and encodes `\b`/`\f` as `\u0008`/`\u000c`. | Keep exact integer IDs/timestamps within signed 64-bit range (and `< 9e18` if round-tripping through floating-point clients like JavaScript!). |
| **10** | `Server.hpp:566` (Platform Portability) | `Server.hpp` uses macOS/BSD `::getpeereid()`, `SO_NOSIGPIPE`, `::pthread_setname_np(const char*)`, and `Json.hpp` uses Darwin `<xlocale.h>` `strtod_l(..., nullptr)`. | Engineered natively for macOS / Apple Silicon; porting to Linux requires swapping `getpeereid` $\to$ `SO_PEERCRED`, `SO_NOSIGPIPE` $\to$ `MSG_NOSIGNAL`, and `strtod_l` locale handle. |

---

### 9.2 Troubleshooting Playbook

| Symptom | Root Cause | Diagnostic Check | Fix |
|---|---|---|---|
| `Server::open()` fails with `"Socket path must be 1 to 103 bytes"` | `AF_UNIX` `sockaddr_un::sun_path` is strictly 104 bytes on macOS (`103 + NUL`). | Measure `socketPath.string().size()`. | Store sockets under a short deterministic path (e.g., `/tmp/orra-<pid>.sock` or short workspace path). |
| `Server::open()` fails with `"Another host is already serving ..."` | Another live OrraMetal process is actively listening on `socketPath` (the `::connect()` probe succeeded). | Run `lsof -U \| grep <sockname>` to locate the active PID. | Attach to the live host as a client, stop the previous instance cleanly, or assign a distinct socket filename. |
| Client connects via `AF_UNIX`, then immediately reads EOF (`0` bytes) | Either (a) `getpeereid()` rejected a different UID (e.g. client ran under `sudo`), or (b) active connections reached `max_clients` (default `16`). | Verify `id -u` matches host process UID; query `rpc.clients` from an existing client. | Run client as the exact same macOS user, disconnect idle tools, or raise `max_clients` (up to `64`) via partial override on `"Remote/Server"`. |
| Client receives `code::busy (-32002)` without waiting for a frame | Host main thread stopped calling `Server::pump()` (paused/hung/heavy load) and `queued_` hit `max_queued_requests` (default `256`). | Send `rpc.ping` to confirm whether host main loop is turning; check host thread stack. | Back off and retry when `busy` is returned; avoid flooding fire-and-forget notifications faster than `pump_budget_us` can drain them. |
| Client gets `-32600` (`"A request line may be at most ..."`) and socket closes | Single JSON line exceeded `max_request_bytes` (default `1 MiB`), or client forgot the trailing `\n` across multiple writes. | Check outgoing payload byte length and verify `\n` termination after every JSON object. | Always terminate every frame with `\n`; pass large assets by file path rather than inline Base64, or override `max_request_bytes` (up to `64 MiB`). |
| Subscribed client suddenly disconnected mid-session | Client failed to drain socket fast enough, causing `Peer::out` to exceed `max_outbox_bytes` (default `16 MiB`). | Check topic emission rate and client read loop blocking calls. | Read socket on a dedicated reader loop/thread, rate-limit custom host topics (~10 Hz), or increase `max_outbox_bytes`. |
| `Registry::add()` throws `std::logic_error` at startup | Method/topic name violated `wellNamed()` (missing dot, uppercase start, underscore, space), duplicate name, or empty `Handler`. | Read exception message (`"Remote method name is malformed: ..."`). | Rename to `owner.verb` (lowercase segment starts, alphanumeric only) and ensure every method has a non-null `Handler`. |
| Client calls a method but receives another JSON message without `"id"` first | A subscribed topic event (`demo.tick`, `rpc.clients`, `rpc.activity`) arrived ahead of the RPC reply on the shared stream. | Check `"method" in msg and "id" not in msg`. | Demultiplex incoming lines: dispatch notifications (no `"id"`) to an event handler/queue and match replies strictly by `"id"`. |

---

## 10. Wire Value Encoders (`Values.hpp`) & Non-Intrusive ECS Inspection (`Inspect.hpp`)

Two companion headers in `OrraMetal/Engine/Remote/` layer standardized wire formatting and read-only ECS inspection directly on top of `Protocol.hpp` and `Engine/Core/{Entity,Resource,Scene}.hpp`, keeping every host method and Orra Studio / `orra` MCP Inspector view consistent across the codebase.

### 10.1 Canonical Wire Value Encoders & Schemas (`OrraMetal/Engine/Remote/Values.hpp`)

- **Why It Exists:** Without a shared value encoder, independent RPC methods emit inconsistent floating-point noise (e.g., `-0.7200000286102295`), drop bits from 64-bit IDs/seeds inside JavaScript/double-backed clients (exact only up to $2^{53}$), or diverge in UUID formatting. `OrraMetal/Engine/Remote/Values.hpp` (`namespace engine::remote` & `namespace engine::remote::schema`) centralizes wire encoding and matching JSON Schema phrasing in one place (used by `Inspect.hpp`, `Game/Runtime/RemoteValues.hpp`, `Game/Runtime/RemotePhysics.hpp`, and `Game/Runtime/RemoteSession.hpp`).

| Function (`engine::remote`) | Exact Wire Behavior & Precision Invariant |
|---|---|
| `rounded(double value, double scale = 1.e4) -> Json` | Rounds finite values via `std::round(value * scale) / scale` (default `1e-4` precision) and emits `Json()` (`null`) for `NaN`/`±Inf` so non-finite floats never violate RFC 8259. |
| `vector(core::V2 / V3 / V4, double scale = 1.e4) -> Json` | Serializes 2-, 3-, or 4-component arrays via `rounded()`. Kept under a separate name from scalar `rounded()` to eliminate overload ambiguity with whole numbers. |
| `centimetres(core::V3 v) -> Json` | Delegates to `vector(v, 100.)` (`0.01 cm` = `0.1 mm` resolution for world positions). |
| `wide(uint64_t value) -> Json` | Serializes 64-bit identities, seeds, and serials as exact decimal strings (`std::to_string(value)`) so IEEE-754 double clients never lose the low 11 bits. |
| `uuidText(const core::Uuid& id) -> std::string` | Formats 16 raw UUID bytes into canonical lowercase 36-character hyphenated hex (`8-4-4-4-12`) matching authored resource tables. |
| `schema::wide(desc)` / `schema::uuid(desc)` / `schema::vector(length, desc)` | Emits matching JSON Schema fragments (`string` with standardized decimal-64-bit or resource-table UUID suffix; fixed-length numeric array via `list(anyNumber())` with `minItems = maxItems = length`). |

### 10.2 Non-Intrusive ECS Component Inspection Catalog (`OrraMetal/Engine/Remote/Inspect.hpp`)

- **Why It Exists:** `engine::ecs::Registry` stores components strictly by C++ type with zero runtime reflection, no type names, no field lists, and no master entity list. `OrraMetal/Engine/Remote/Inspect.hpp` (`namespace engine::remote`, tested in `OrraMetal/tests/RemoteInspectTest.cpp` and consumed by `Game/Runtime/{Inspect,RemoteCharacter,RemotePhysics}.hpp`) lets a host register read-only component descriptions once at startup without modifying `ecs::Registry` or any component struct.
- **Generational Wire Entity IDs & Resource Identity:**
  - `entityId(ecs::Entity)` encodes `"index:generation"` so a handle held by a remote client after destruction reads as absent and can never alias the slot's next occupant.
  - `parseEntityId(std::string_view)` parses `"index:generation"` strictly via `std::from_chars`, returning the invalid generation-0 entity `{}` on any malformed text or trailing garbage.
  - `resourceIdentity<Data>(std::string_view family, const core::Resource<Data>* base)` emits `{"uuid": uuidText(base->uuid), "family": family}` (or `null` if `base == nullptr`) so clients holding authored resource tables can resolve the backing record.
- **Compile-Time Struct Drift Pinning (`hasMembers<T, Count>` & `ORRA_INSPECT_PINS`):**
  - `template <class T, int Count> inline constexpr bool hasMembers` uses structured bindings (`detail::bound(value, Members<Count>)` supporting `1..16` data members) so a host can `static_assert(hasMembers<MyComp, N>)` beside a manual description — adding or removing a field stops the build immediately at its out-of-date description.
  - `ComponentCatalog::tag<T>(name, summary)` describes empty marker components; when compiled with `-DORRA_INSPECT_PINS`, it enforces `static_assert(std::is_empty_v<T>)` so a tag that later gains fields cannot silently hide them.
- **`ComponentCatalog` Runtime Architecture:**

| Symbol (`ComponentCatalog`) | Behavior & Guarantees |
|---|---|
| `add<T>(name, summary) -> Described<T>&` | Registers a described component type once at startup (throws `std::logic_error` on duplicate type name). Fluent `Described<T>` supports `.field(name, schema, Reader)` (throws `std::logic_error` on null reader or duplicate field name) and `.resource(family, pick)` (attaches `resourceIdentity` to `read()`). |
| `tag<T>(name, summary)` | Registers a zero-field tag component (`static_assert(std::is_empty_v<T>)` under `ORRA_INSPECT_PINS`). |
| `types()` / `find(name)` | Returns `std::span<const std::unique_ptr<Type>>` in registration order or looks up a single polymorphic `Type*`. |
| `describe(const ecs::Registry& world) -> Json` | Emits `{"types": [{"name", "summary", "count", "fields": [{"name", "schema"}]}]}` in registration order with live per-type entity counts. |
| `entities(const ecs::Registry& world, const Type* only = nullptr) -> std::vector<ecs::Entity>` | Unions all described pools (or a single `only` type) using a dense `generations[entity.index]` table, deduplicating multi-component entities into ascending index order in $O(N)$ without sorting. *(Entities carrying zero described components are omitted.)* |
| `names(world, entity)` / `components(world, entity)` | Lists described component names or deep-copied `{"type", "resource"?, "fields": {...}}` objects carried by `entity`; no pointer into `ecs::Registry` ever outlives the call. |
