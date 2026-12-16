"""Cook typed, UUID-addressed static resources. The executable gets native
constant tables decoded from the same packed bytes used for the disk format.
"""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import re
import struct
import sys
import tempfile
import uuid
import zlib

ROOT = Path(__file__).resolve().parent
PORTABLE = ROOT.parent.parent / "AliceSlop/Source/AliceSlop/OrraResources"
# The schema identifier changes when the field order, layout or name changes.
FAMILY = uuid.UUID("9da8cb96-8dd6-4dd6-a9a4-8c15604e6a3d")
KIND = {"uint": ("I", "uint32_t"), "int": ("i", "int32_t"), "float": ("f", "float"),
        "bool": ("?", "bool"), "uuid": ("16s", "Uuid"), "float3": ("3f", "simd_float3")}
HEADER = struct.Struct("<4sIII16s")
RESERVED = set(("alignas alignof and asm auto bool break case catch char class const constexpr continue "
                "default delete do double else enum explicit export extern false float for friend goto if "
                "inline int long mutable namespace new noexcept not operator or private protected public "
                "register requires return short signed sizeof static static_assert struct switch template "
                "this throw true try typedef typeid typename union unsigned using virtual void volatile "
                "while xor all find records sortedKeys schema Data Resource Uuid Instance uint32_t int32_t "
                "float3 simd_float3 YES NO NULL EOF").split())


def require(ok, issue):
    if not ok:
        raise ValueError(issue)


def key(s):
    require(type(s) == str and re.fullmatch(r"[a-zA-Z][a-zA-Z_0-9]{0,62}", s) and
            s not in RESERVED and "__" not in s, f"invalid resource field or name {s!r}")
    return s


def unique(pairs):
    values = {}
    for k, v in pairs:
        require(k not in values, f"duplicate key {k}")
        values[k] = v
    return values


def identity(s):
    require(isinstance(s, str), "expected UUID string")
    u = uuid.UUID(s)
    require(s == str(u) and u.variant == uuid.RFC_4122, f"invalid UUID {s!r}")
    return u.bytes


def scalar(v):
    require(type(v) in (int, float) and abs(v) <= 3.4028234663852886e38 and math.isfinite(v),
            f"not a finite float {v!r}")
    require(not v or struct.unpack("<f", struct.pack("<f", v))[0], "float underflow")
    return v


def encode(kind, x):
    if kind == "float3":
        require(type(x) == list and len(x) == 3, "expected [x, y, z]")
        parts = [scalar(n) for n in x]
    elif kind == "uuid":
        parts = [identity(x)]
    elif kind == "float":
        parts = [scalar(x)]
    elif kind == "bool":
        require(type(x) == bool, "expected a boolean")
        parts = [x]
    else:
        lo = 0 if kind == "uint" else -(1 << 31)
        require(type(x) == int and lo <= x < lo + 2**32, f"invalid {kind} {x!r}")
        parts = [x]
    return struct.pack("<" + KIND[kind][0], *parts)


def uuid_expr(raw):
    return "Uuid{{" + ", ".join(f"0x{b:02x}" for b in raw) + "}}"


def float_expr(f):
    # Exactly reproduce the value that survived single-precision packing.
    return f.hex() + "f"


def cpp(kind, values):
    x = values[0]
    if kind == "float3":
        return "simd_float3{" + ", ".join(map(float_expr, values)) + "}"
    if kind == "uuid":
        return uuid_expr(x)
    if kind == "float":
        return float_expr(x)
    if kind == "bool":
        return "true" if x else "false"
    return str(x) + ("u" if kind == "uint" else "")


class Collection:
    def __init__(self, data, used):
        required = {"version", "name", "fields", "resources"}
        require(isinstance(data, dict) and required <= data.keys() <= required | {"portable", "about", "metal"},
                "expected version, name, fields and resources")
        require(type(data["version"]) == int and data["version"] == 1, "invalid resource version")
        self.name = key(data["name"])
        require(self.name[0].isupper(), "collection begins with a capital")
        self.portable = data.get("portable", False)
        require(type(self.portable) == bool, "portable must be boolean")
        self.metal = data.get("metal", False)
        require(type(self.metal) == bool and not (self.metal and self.portable),
                "metal must be boolean and uses the native layout")
        self.fields = data["fields"]
        require(type(self.fields) == dict and 1 <= len(self.fields) <= 256, "invalid field table")
        for name, kind in self.fields.items():
            key(name)
            require(isinstance(kind, str) and kind in KIND, f"{name} needs a supported type")
            require(not (self.portable and kind == "float3"), "portable records use separate axes")
            require(not self.metal or kind in ("float", "float3"), "Metal constants need float or float3")
        self.records = data["resources"]
        require(type(self.records) == list and 1 <= len(self.records) <= 65535, "invalid record count")
        self.stride = 16 + sum(struct.calcsize("<" + KIND[k][0]) for k in self.fields.values())
        desc = json.dumps([self.name, list(self.fields.items())], separators=(",", ":"))
        self.schema = uuid.uuid5(FAMILY, desc).bytes
        self.names = {}
        payload = bytearray(HEADER.pack(b"ORR1", len(self.records), self.stride, 1, self.schema))
        for record in self.records:
            require(isinstance(record, dict) and {"id", "uuid", "values"} <= record.keys()
                    <= {"id", "uuid", "values", "note"}, "expected id, uuid and values")
            name = key(record["id"])
            require(name not in self.names, f"duplicate record {name}")
            uid = identity(record["uuid"])
            require(uid not in used, f"UUID for {name} repeated from {used.get(uid)}")
            used[uid] = self.name + "." + name
            self.names[name] = uid
            values = record["values"]
            require(type(values) == dict and values.keys() == self.fields.keys(),
                    f"field mismatch in {name}")
            payload.extend(uid)
            for field, kind in self.fields.items():
                try:
                    payload.extend(encode(kind, values[field]))
                except ValueError as exc:
                    raise ValueError(f"{name}.{field}  {exc}") from exc
        payload.extend(struct.pack("<I", zlib.crc32(payload)))
        self.binary = bytes(payload)

    def native(self):
        b = self.binary
        magic, count, stride, version, schema = HEADER.unpack_from(b)
        require(magic == b"ORR1" and version == 1 and schema == self.schema and count == len(self.names)
                and stride == self.stride and len(b) == HEADER.size + stride * count + 4 and
                zlib.crc32(b[:-4]) == struct.unpack("<I", b[-4:])[0], "broken compiled collection")
        out = ["#pragma once", f"// Compiled {self.name}.orr  " + hashlib.sha256(b).hexdigest(),
               '#include "OrraResource.h"' if self.portable else '#include "Resource.hpp"']
        if "float3" in self.fields.values():
            out.append("#include <simd/simd.h>")
        out += [f"namespace orra::resources::{self.name} {{", "struct Data {"]
        for field, kind in self.fields.items():
            out.append(f"    {KIND[kind][1]} {field};")
        out += ["};", f"inline constexpr Uuid schema = {uuid_expr(schema)};",
                f"inline constexpr std::array<Resource<Data>, {count}> all{{{{"]
        if self.metal:
            metal = ["#ifdef __METAL_VERSION__", "namespace orra { namespace resources {",
                     f"namespace {self.name} {{", "struct Data {"]
            for field, kind in self.fields.items():
                metal.append(f"    {kind} {field};")
            metal += ["};", "struct Entry { Data data; };"]
        pos = HEADER.size
        for name, uid in self.names.items():
            require(b[pos:pos+16] == uid, f"bad resource address {name}")
            pos += 16
            fields = []
            for field, kind in self.fields.items():
                fmt = "<" + KIND[kind][0]
                fields.append(cpp(kind, struct.unpack_from(fmt, b, pos)))
                pos += struct.calcsize(fmt)
            out.append(f"    {{{uuid_expr(uid)}, Data{{" + ", ".join(fields) + "}},")
            if self.metal:
                # Both representations decode exactly the same ORR1 payload above.
                values = ", ".join(fields).replace("simd_float3", "float3")
                metal.append(f"constant Entry {name} = " + "{Data{" + values + "}};")
        out.append("}};")
        for i, name in enumerate(self.names):
            out.append(f"inline constexpr const Resource<Data>& {name} = all[{i}];")
        order = sorted(range(count), key=list(self.names.values()).__getitem__)
        out += [f"inline constexpr std::array<uint16_t, {count}> sortedKeys{{" + 
                ", ".join(map(str, order)) + "};",
                "constexpr const Resource<Data>* find(Uuid id) {",
                "    size_t lo=0, hi=all.size();",
                "    while(lo < hi) {",
                "        const auto mid=lo+(hi-lo)/2;",
                "        const auto& item=all[sortedKeys[mid]];",
                "        if(id==item.uuid) return &item;",
                "        if(id<item.uuid) hi=mid; else lo=mid+1;",
                "    }",
                "    return nullptr;", "}", "}"]
        if self.metal:
            out = out[:2] + metal + ["} } }", "#else"] + out[2:] + ["#endif"]
        return ("\n".join(out) + "\n").encode()


def write_file(path, contents, check):
    require(not path.is_symlink(), f"redirected resource {path}")
    if path.is_file() and path.read_bytes() == contents:
        return
    require(not check, f"stale resource {path.name}")
    path.parent.mkdir(exist_ok=True, parents=True)
    with tempfile.NamedTemporaryFile("wb", dir=path.parent, delete=False) as f:
        f.write(contents)
        temp = Path(f.name)
    os.replace(temp, path)
    print("Cooked", path.name)


def produce(names=(), check=False, root=ROOT, common=PORTABLE, used=None):
    gen = root / "Generated"
    require(not gen.is_symlink() and not common.is_symlink(), "redirected output directory")
    used = {} if used is None else used
    requested = set(map(key, names))
    batch = {}
    for p in sorted(root.glob("*.json")):
        require(not p.is_symlink() and p.stat().st_size <= 16 << 20, f"invalid resource path {p}")
        try:
            collection = Collection(json.loads(p.read_text(), object_pairs_hook=unique), used)
        except ValueError as error:
            raise ValueError(f"{p.name}  {error}") from error
        n = collection.name
        require(p.stem == n, f"expected file named {n}.json")
        if names and n not in requested:
            continue
        requested.discard(n)
        batch[gen / (n + ".orr")] = collection.binary
        native = collection.native()
        if collection.portable:
            batch[common / (n + ".h")] = native
            native = f'#pragma once\n#include "OrraResources/{n}.h"\n'.encode()
        batch[gen / (n + ".hpp")] = native
    require(not requested, f"missing collections {requested}")
    if not names:
        for p in gen.glob("*"):
            if p.suffix in (".orr", ".hpp"):
                require(p in batch, f"orphaned resource {p.name}")
    for path, content in batch.items():
        write_file(path, content, check)
    return len(batch)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("collections", nargs="*")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    try:
        produce(args.collections, args.check)
    except (ValueError, TypeError, OverflowError, OSError, RecursionError) as error:
        sys.exit("Resource rejected  " + str(error))

