#!/bin/bash
# Builds the orra MCP server and Orra Studio and installs them under Saved/OrraMetal/Studio.
#
#   OrraMetal/Studio/build.sh              build and install everything
#   OrraMetal/Studio/build.sh --test       run the tests as well, before installing
#   OrraMetal/Studio/build.sh --app        everything but the bindings
#   OrraMetal/Studio/build.sh --bindings   only the bindings, from the sources the last build took
#   OrraMetal/Studio/build.sh --current    says whether the installed app was built from the package as it is now,
#                                          and builds nothing: "current" and exit 0, or "behind" and exit 1
#
# Like every build in this repository it takes the shared machine lock first, so it may wait behind
# another job. Only --bindings does not: it is many small compiles, two at a time and at low priority, and there
# is no need to keep everybody else from the machine for them. Products are replaced by rename, so a running copy
# is never half overwritten.
set -euo pipefail
cd "$(dirname "$0")/../.."
OUT=Saved/OrraMetal/Studio

# What the app is made from, as one digest of the Swift package: its sources, its manifest and its resources, by
# path and content. The app that is installed carries the digest it was built from, so whether it is current is
# asked of what was built and never of dates: a build that waited for the machine installs later than an edit it
# does not have, and by its date would pass for newer.
package_digest() {
	( cd "$1" && find Sources Package.swift Resources -type f ! -name .DS_Store -print0 | LC_ALL=C sort -z |
		xargs -0 shasum -a 256 | shasum -a 256 | cut -c1-64 )
}
APP="$OUT/Orra Studio.app"
BUILT_FROM="$APP/Contents/Resources/BuiltFrom"
if [[ "${1:-}" == "--current" ]]; then
	if [[ -x "$APP/Contents/MacOS/OrraStudio" && -f "$BUILT_FROM" && "$(cat "$BUILT_FROM")" == "$(package_digest OrraMetal/Studio)" ]]; then
		echo current
		exit 0
	fi
	echo behind
	exit 1
fi

install_product() {
	# What is installed is signed, which gives it the date of its installing. So one that is not older than what
	# was built is that build already, and is left as it is, with the date that says when it came.
	[[ "$1" -nt "$2" ]] || return 0
	cp -p "$1" "$2.installing"
	codesign --force --sign - "$2.installing" 2>/dev/null
	mv -f "$2.installing" "$2"
	echo "[studio] installed $2"
}

# The bindings run one subsystem of the engine at a time, for the page it has in Studio. Each file of them is
# compiled by itself and only when something it includes has changed. One that does not compile is left out, and
# the program says so; when none can be built the program installed before stays.
build_bindings() {
	echo "[studio] bindings start $(date +%T)"
	if nice -n 10 Tools/orra bind --source-dir "$OUT/source/Bench" --out-dir "$OUT/build" --jobs 2; then
		[[ ! "$OUT/build/orra-bind" -nt "$OUT/orra-bind" ]] || install_product "$OUT/build/orra-bind" "$OUT/orra-bind"
	else
		echo "[studio] the bindings were not built; the program installed before stays"
	fi
	echo "[studio] bindings done $(date +%T)"
}
if [[ "${1:-}" == "--bindings" ]]; then
	[[ -d "$OUT/source/Bench" ]] || { echo "[studio] nothing has been built yet; run OrraMetal/Studio/build.sh first" >&2; exit 2; }
	build_bindings
	exit
fi
if [[ -z "${ORRA_JOB_FD:-}" ]]; then
	exec Tools/orra lock -- /bin/bash "$0" "$@"
fi
PACKAGE=OrraMetal/Studio
mkdir -p "$OUT"
# What is built is a copy taken now, so that whoever edits the sources meanwhile cannot break the build or end
# up half in it. The copy keeps the files' dates, and with them what an earlier build already compiled.
mkdir -p "$OUT/source" "$OUT/build"
rsync -a --delete --exclude .build "$PACKAGE/" "$OUT/source/"
PACKAGE="$OUT/source"
DIGEST=$(package_digest "$PACKAGE")
# The engine's index of its own subsystems, which Studio and the orra tools read, is made again with every build:
# the engine gains headers by the day, and one that is not in the index is missing from every count of them.
Tools/orra index > "$OUT/build/index.log" 2>&1 || echo "[studio] the engine index was not refreshed; see $OUT/build/index.log"
build=(swift build --package-path "$PACKAGE" --scratch-path "$OUT/build" -c release)
echo "[studio] build start $(date +%T)"
"${build[@]}"
BIN=$("${build[@]}" --show-bin-path)
echo "[studio] build done $(date +%T)"

# Whether a C++ program is still what its sources make: nothing it was compiled from has changed since that compile
# began. Since it began, and not since it ended: what a header was when the compiler read it cannot be known of one
# that changed while the compiler ran.
is_current() { # <stamp of the compile's beginning> <the files it was compiled from>
	[[ -f "$1" && -f "$2" ]] || return 1
	local file
	for file in $(sed -e 's/^[^:]*://' -e 's/\\$//' "$2"); do
		[[ -e "$file" && ! "$file" -nt "$1" ]] || return 1
	done
}

# Compiles one of Studio's C++ programs when it is not current, and says whether there is now one that is. They
# include engine headers, and the engine is worked on all day: while one of those does not compile, the program
# built before stays, and the rest of Studio is built. The engine's headers are taken as they are (a warning in
# one is for whoever is working on it); a program's own code is held to the project's rules.
compile_program() { # <program> <what it is called> <source> <compiler arguments...>
	local program=$1 title=$2 source=$3
	shift 3
	local product="$OUT/build/$program" depends="$OUT/build/$program.d" stamp="$OUT/build/$program.built"
	if [[ -x "$product" ]] && is_current "$stamp" "$depends"; then return 0; fi
	echo "[studio] $program start $(date +%T)"
	local made=0
	touch "$stamp.next"
	if xcrun clang++ -std=c++20 -O2 -Wall -Wextra -Werror "$@" -MD -MF "$depends.next" "$source" -o "$product.next"; then
		mv -f "$product.next" "$product"
		mv -f "$depends.next" "$depends"
		mv -f "$stamp.next" "$stamp"
	else
		rm -f "$stamp.next" "$product.next"
		echo "[studio] $title did not compile; the one installed before stays"
		made=1
	fi
	echo "[studio] $program done $(date +%T)"
	return $made
}
# Where the engine is found. The server names its headers from the engine's own folder as well.
ENGINE=(-isystem OrraMetal/Engine/Compat -isystem AliceSlop/Source/AliceSlop -isystem OrraMetal)
CORE=(-isystem OrraMetal/Engine/Core)
SERVER=(-isystem OrraMetal/Engine "${CORE[@]}" -framework JavaScriptCore -framework ImageIO -framework CoreGraphics -framework CoreFoundation -lcompression -lz)

# The orra MCP server: pure C++20, with only macOS system frameworks.
compile_program orra-mcp "the server" "$PACKAGE/MCP/main.cpp" -I"$PACKAGE/MCP" "${ENGINE[@]}" "${SERVER[@]}" || MCP_BEHIND=1
# The bench runs engine code in its labs.
compile_program orra-bench "the bench" "$PACKAGE/Bench/main.cpp" -I"$PACKAGE/Bench" "${ENGINE[@]}" "${CORE[@]}" || true
# The stage host performs a stage with the engine's own automation, camera and light systems. It is a program of its
# own, so that a header of theirs that does not compile today leaves the bench standing, and the other way about.
compile_program orra-stage "the stage host" "$PACKAGE/Stage/main.cpp" -I"$PACKAGE/Stage" "${ENGINE[@]}" "${CORE[@]}" || true
# Studio's own checks of those programs and of the server, native, on the engine's test runner. This build only makes
# them; Tools/orra test run --binary Saved/OrraMetal/Studio/studio-checks runs them.
compile_program studio-checks "the checks" "$PACKAGE/Checks/main.mm" -x objective-c++ -fobjc-arc -I"$PACKAGE" "${ENGINE[@]}" \
	-isystem OrraMetal/Engine "${CORE[@]}" -framework Foundation -lz -lcompression || true

if [[ "${1:-}" == "--test" ]]; then
	echo "[studio] tests start $(date +%T)"
	# The server's own test is of the server as it is in the tree, so it is run only when that compiled.
	if [[ -z "${MCP_BEHIND:-}" ]]; then
		xcrun clang++ -std=c++20 -O2 -Wall -Wextra -Werror -I"$PACKAGE/MCP" "${ENGINE[@]}" "${SERVER[@]}" \
			OrraMetal/tests/OrraMcpServerTest.cpp -o "$OUT/build/OrraMcpServerTest"
		"$OUT/build/OrraMcpServerTest"
	fi
	# By its whole path: the tests run from the package's own folder, where a path from here leads nowhere.
	ORRA_MCP_BINARY="$PWD/$OUT/build/orra-mcp" swift test --package-path "$PACKAGE" --scratch-path "$OUT/build" -c release
	echo "[studio] tests done $(date +%T)"
fi

for program in orra-mcp orra-bench orra-stage studio-checks; do
	[[ ! -x "$OUT/build/$program" ]] || install_product "$OUT/build/$program" "$OUT/$program"
done
if [[ -f "$BIN/libOrraStudioOverlay.dylib" ]]; then
	install_product "$BIN/libOrraStudioOverlay.dylib" "$OUT/libOrraStudioOverlay.dylib"
fi
if [[ -f "$BIN/OrraStudio" ]]; then
	mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"
	cp -p "$PACKAGE/Resources/Info.plist" "$APP/Contents/Info.plist"
	[[ -f "$PACKAGE/Resources/OrraStudio.icns" ]] && cp -p "$PACKAGE/Resources/OrraStudio.icns" "$APP/Contents/Resources/"
	cp -p "$BIN/OrraStudio" "$APP/Contents/MacOS/OrraStudio.installing"
	mv -f "$APP/Contents/MacOS/OrraStudio.installing" "$APP/Contents/MacOS/OrraStudio"
	# Which package this app is, for whoever asks whether it is current.
	printf '%s\n' "$DIGEST" > "$BUILT_FROM"
	codesign --force --sign - "$APP" 2>/dev/null
	echo "[studio] installed $APP from ${DIGEST:0:12}"
fi
[[ "${1:-}" == "--app" ]] || build_bindings
echo "[studio] finished $(date +%T)"
