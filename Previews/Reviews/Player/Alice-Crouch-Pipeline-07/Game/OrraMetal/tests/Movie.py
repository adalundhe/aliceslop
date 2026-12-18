"""Inspect delivered timestamps and decode both tracks, including the final sample.

Usage: python3 OrraMetal/tests/Movie.py [--proof] Previews/Shot.mp4 480

Proof binds the build, assets and take to the finalized output bytes.
Use plain mode for timing and sound checks of earlier takes.
"""
from argparse import ArgumentParser
from array import array
from fractions import Fraction
from hashlib import sha256
from pathlib import Path
import json
from math import isfinite
import re
from subprocess import check_output


ROOT = Path(__file__).resolve().parents[2] / "Saved" / "OrraMetal"
SHA256 = r"[0-9a-f]{64}"


PLAYER_SECONDS = {"wharf":8, "staith":11, "towpath":6, "kerb":6, "promenade":24, "analog":9, "turns":8, "footwork":7, "roll":5, "retreat":5, "lateral":6,
                   "crouch":8, "crouch-pace":14, "standing-pace":11, "stow":6, "phrasing":10, "guards":7, "return":6, "vault":4,
                   "vault-free":5, "hang":7, "pull-up":5, "climb":8, "descend":9, "lower":6,
                   "applause-none":6, "applause-j":6, "applause-k":6,
                   "applause-recall":3, "applause-rest":3, "applause-other":3, "applause-release":3}


DIRECTIONAL_SECONDS = {
    f"{verb}-{direction}": seconds
    for verb, seconds in (("stride", 7), ("sneak", 7), ("burst", 5), ("jump-walk", 5),
                          ("jump-run", 5), ("dodge", 5), ("step", 5))
    for direction in ("front", "front-right", "right", "back-right",
                      "back", "back-left", "left", "front-left")
}
PLAYER_SECONDS.update(DIRECTIONAL_SECONDS)
PLAYER_SECONDS.update({"jump-up": 5, "backstep": 5, "vault-right": 5, "vault-close": 5})


def mp4_description(path):
    # AVAssetWriter's MPEG-4 description is a 3GPP FullBox. ffprobe skips
    # this tag. Walk the exact hierarchy and seek over media payloads.
    with path.open("rb") as movie:
        start, end = 0, movie.seek(0, 2)
        for wanted in (b"moov", b"udta", b"dscp"):
            found = None
            while start < end:
                movie.seek(start)
                header = movie.read(8)
                size = int.from_bytes(header[:4], "big")
                if size == 1:
                    extended = movie.read(8)
                    if len(extended) != 8:
                        raise ValueError("truncated movie box size")
                    size = int.from_bytes(extended, "big")
                elif size == 0:
                    size = end - start
                payload = movie.tell()
                if len(header) != 8 or not payload <= start + size <= end:
                    raise ValueError("invalid movie box boundary")
                start += size
                if header[4:] == wanted:
                    if found is not None:
                        raise ValueError("ambiguous movie description")
                    found = payload, start
            if found is None:
                raise ValueError(f"missing movie proof box {wanted.decode()}")
            start, end = found
        if not 7 < end - start <= 256:
            raise ValueError("invalid description size")
        movie.seek(start)
        body = movie.read(end - start)
        # Four version / flag bytes, two language bytes, UTF-8 and a terminator.
        if len(body) != end - start or body[:4] != bytes(4) or body[-1] != 0:
            raise ValueError("invalid MP4 description")
        return body[6:-1].decode("utf-8")


def unique_fields(pairs):
    result = dict(pairs)
    if len(result) != len(pairs):
        raise ValueError("duplicate record field")
    return result


def record(folder, digest, limit):
    # The movie supplies only lowercase hex identifiers. Asset and source
    # names in the records are data, never paths to open or commands to run.
    path = ROOT / folder / (digest + ".json")
    if path.resolve() != path or not path.is_file():
        raise ValueError(f"missing or redirected {folder} record {digest}")
    with path.open("rb") as stream:
        content = stream.read(limit + 1)
    if len(content) > limit or sha256(content).hexdigest() != digest:
        raise ValueError(f"invalid {folder} record size or SHA-256")
    value = json.loads(content, object_pairs_hook=unique_fields)
    if not isinstance(value, dict) or type(value.get("version")) is not int:
        raise ValueError(f"malformed {folder} record")
    return value


def launch_defaults(shot):
    """Read the host's typed projection. Never replay a C++ merge in Python."""
    d = shot["defaults"]
    if (not isinstance(d, dict) or set(d) != {"width", "height", "samples", "preferred_fps", "rays", "lighting", "zoom_min", "zoom_max"}
            or not all(type(d[k]) is int for k in ("width", "height", "samples", "preferred_fps"))
            or not 320 <= d["width"] <= 8192 or not 180 <= d["height"] <= 8192
            or d["samples"] not in (1, 2, 4, 8) or not 24 <= d["preferred_fps"] <= 240
            or d["rays"] not in ("off", "software", "hardware") or d["lighting"] not in ("hybrid", "dynamic")
            or not all(type(d[k]) in (int, float) and isfinite(d[k]) for k in ("zoom_min", "zoom_max"))
            or d["zoom_min"] >= d["zoom_max"]):
        raise ValueError("invalid resolved session defaults")
    return d


def verify_proof(path, metadata, video, pictures):
    if path.suffix.lower() == ".mp4":
        note = mp4_description(path)
    elif path.suffix.lower() == ".mov":
        note = metadata.get("tags", {}).get("com.apple.quicktime.description", "")
    else:
        raise ValueError("expected an MP4 or MOV for proof")
    match = re.fullmatch(rf"Saint Orra build ({SHA256}) shot ({SHA256}) take ({SHA256})", note)
    if not match:
        raise ValueError("missing or malformed build, shot and take identifiers")
    build_id, shot_id, take_id = match.groups()
    take = record("Takes", take_id, 4096)
    if (take["version"] != 1 or take.get("launch") != note.rsplit(" take ", 1)[0]
            or any(type(take.get(key)) is not int for key in
                   ("pictures", "width", "height", "start_tick", "input_ticks"))
            or take["start_tick"] < 0 or take["pictures"] != pictures
            or take["width"] != int(video["width"]) or take["height"] != int(video["height"])
            or not isinstance(take.get("stamps"), str) or not re.fullmatch(SHA256, take["stamps"])):
        raise ValueError("inconsistent recording receipt")
    shot = record("Shots", shot_id, 65536)
    build = record("Builds", build_id, 1 << 20)
    if shot["version"] != 1 or shot.get("build") != build_id:
        raise ValueError("shot does not identify the embedded build")
    compiler = build.get("compile_sha256")
    if build["version"] != 2 or not isinstance(compiler, str) or not re.fullmatch(SHA256, compiler):
        raise ValueError("expected a verified build record")
    products, assets = build.get("sha256"), shot.get("assets")
    for hashes in (products, assets):
        if not isinstance(hashes, dict) or not hashes or not all(
                name and isinstance(h, str) and re.fullmatch(SHA256, h) for name, h in hashes.items()):
            raise ValueError("invalid build or asset digest table")
    if not {"Saved/OrraMetal/SaintOrra", "Saved/OrraMetal/Glass.metallib"} <= products.keys():
        raise ValueError("missing engine or shader library digest")
    options = shot.get("options")
    if (not isinstance(options, list) or not all(isinstance(v, str) and v for v in options)
            or type(shot.get("scripted")) is not bool or not isinstance(shot.get("gpu"), str)
            or not shot["gpu"] or "--movie" in options or "--capture" in options):
        raise ValueError("invalid shot settings")
    # Keep the last value for repeated options, as Runtime does.
    settings = {}
    i = 0
    while i < len(options):
        flag = options[i]
        if not flag.startswith("--"):
            raise ValueError("unexpected shot argument")
        i += 1
        settings[flag] = True
        if i < len(options) and not options[i].startswith("--"):
            settings[flag] = options[i]
            i += 1
    if "--contact-trace" in settings and (options.count("--contact-trace") != 1
            or settings["--contact-trace"] is not True or not shot["scripted"]
            or "--profile" in settings or any(flag.startswith("--live-") for flag in settings)):
        raise ValueError("invalid contact trace")
    if "--climate" in settings and (options.count("--climate") != 1
            or not re.fullmatch(r"[+]?[0-9]+", str(settings["--climate"]))
            or not 0 <= int(settings["--climate"]) < 4320 or {"--rain-test", "--play-tape"} & settings.keys()):
        raise ValueError("invalid climate phase")
    defaults = launch_defaults(shot)
    backend = shot["ray_mode"]
    if "--rays" not in settings and backend != defaults["rays"]:
        raise ValueError("ray backend disagrees with configured selection")
    if (backend not in ("off", "software", "hardware") or options.count("--rays") > 1 or
            ("--rays" in settings and ("ray_mode" not in shot or
             (settings["--rays"] != backend and not (settings["--rays"] == "auto" and backend != "off"))))):
        raise ValueError("invalid or inconsistent ray backend")
    if "--bake" in settings and (options.count("--bake") != 1 or not re.fullmatch(SHA256, str(settings["--bake"]))
                                  or settings.get("--lighting", defaults["lighting"]) != "hybrid"):
        raise ValueError("invalid light atlas")
    if (options.count("--lighting") > 1 or settings.get("--lighting", defaults["lighting"]) not in ("hybrid", "dynamic")
            or options.count("--samples") > 1 or settings.get("--samples", str(defaults["samples"])) not in ("1", "2", "4", "8")):
        raise ValueError("invalid lighting or sampling mode")
    if "--zoom" in settings and (settings["--zoom"] is True or not defaults["zoom_min"] <= float(settings["--zoom"]) <= defaults["zoom_max"]
            or {"--study", "--orbit", "--play-tape", "--choir-test", "--tour", "--bestiary"} & settings.keys()):
        raise ValueError("invalid camera distance")
    views = {"--wrist", "--palm", "--nails"} & settings.keys()
    if views and (len(views) != 1 or settings.get("--creature") != "21" or "--study" not in settings
                  or "--detail" in settings or settings[next(iter(views))] not in ("1", "2")):
        raise ValueError("invalid hand study")
    if "--detail" in settings and ("--creature" not in settings or "--study" not in settings):
        raise ValueError("detail camera requires a creature study")
    width = int(settings.get("--width", defaults["width"]))
    height = width * 9 // 16 if "--width" in settings else defaults["height"]
    if (options.count("--width") > 1 or not 320 <= width <= 8192
            or (take["width"], take["height"]) != (width, height)):
        raise ValueError("movie dimensions disagree with launch settings")
    # Interactive takes have no requested duration.
    requested = {"--frames": pictures, "--width": int(video["width"]),
                 "--live-test": Fraction(pictures, 60), "--replay-test": Fraction(pictures, 60),
                 "--live-rest": Fraction(pictures, 60), "--live-returns": Fraction(pictures, 60)}
    for flag, expected in requested.items():
        if flag in settings:
            if settings[flag] is True or int(settings[flag]) != expected:
                raise ValueError(f"movie does not match shot setting {flag}")
            settings[flag] = int(settings[flag])
    timed_modes = ("--live-test", "--live-rest", "--live-returns", "--replay-test")
    if sum(options.count(k) for k in timed_modes)>1:
        raise ValueError("mixed test routes")
    for k in timed_modes:
        if k in settings and (not shot["scripted"] or not (6 if k=="--live-returns" else 3)<=settings[k]<=120):
            raise ValueError("invalid timed route")
    # A live R edge or saved tape can end on either half of a picture.
    # Timed routes must account for every tick. Camera sweeps have no input.
    timed = any(flag in settings for flag in
                ("--jump", "--stride-test", "--live-test", "--live-rest", "--live-returns", "--replay-test", "--choir-test", "--stair-return", "--assize-test", "--applause-test", "--parry-route", "--live-player", "--player-route"))
    routes = {"--choir-test": 1620, "--stair-return": 1440, "--assize-test": 340, "--applause-test": 340}
    if route := routes.keys() & settings.keys():
        minimum = routes[next(iter(route))]
        if pictures < minimum or not shot["scripted"] or sum(options.count(r) for r in routes) != 1 or any(
                key in settings for key in ("--jump", "--stride-test", "--live-test", "--live-rest", "--live-returns", "--replay-test", "--site",
                                             "--yaw", "--walk", "--hold", "--traverse", "--tour", "--bestiary",
                                             "--orbit", "--portrait-arc", "--creature", "--write-tape", "--study")):
            raise ValueError("invalid encounter take")
    if player := {"--player-route", "--live-player"} & settings.keys():
        name = settings[next(iter(player))]
        conflict = {"--jump", "--stride-test", "--site", "--walk", "--hold", "--traverse",
                    "--tour", "--bestiary", "--orbit", "--portrait-arc", "--creature", "--play-tape",
                    "--study", "--parry-route", *timed_modes, *routes}
        if (sum(options.count(k) for k in player) != 1 or not shot["scripted"] or
                PLAYER_SECONDS.get(name, -1) * 60 != pictures or conflict.intersection(settings) or
                ("--zoom" in settings and float(settings["--zoom"]) < .5)):
            raise ValueError("inconsistent player take")
    if "--parry-route" in settings:
        disallowed = {"--jump", "--stride-test", "--live-test", "--live-rest", "--live-returns", "--replay-test", "--site", "--walk",
                      "--hold", "--traverse", "--tour", "--bestiary", "--orbit", "--portrait-arc",
                      "--creature", "--play-tape", "--study", *routes}
        if (pictures < 346 or not shot["scripted"] or options.count("--parry-route") != 1 or
                settings["--parry-route"] is not True or disallowed.intersection(settings)):
            raise ValueError("invalid parry take")
    playback = "--play-tape" in settings
    if playback:
        if not re.fullmatch(SHA256, str(settings["--play-tape"])):
            raise ValueError("missing replay digest")
        if timed or not shot["scripted"] or options.count("--play-tape") != 1:
            raise ValueError("incompatible replay settings")
    if "--stride-test" in settings and not 120 <= int(settings["--stride-test"]) <= 204:
        raise ValueError("invalid sprint release tick")
    ticks = take["input_ticks"]
    if timed:
        allowed = (2 * pictures,)
    elif shot["scripted"] and not playback:
        allowed = (0,)
    else:
        allowed = (2 * pictures - 1, 2 * pictures)
    if ticks not in allowed:
        raise ValueError("input tape length does not match take")
    summary = {"gpu": shot["gpu"], "ray_mode": backend, "options": settings, "scripted": shot["scripted"],
               "start_tick": take["start_tick"], "input_ticks": ticks}
    return note, f"{note}\nSettings {json.dumps(summary, sort_keys=True)}  {len(assets)} assets"


def verify(path, pictures, proof=False):
    def probe(*options):
        return json.loads(check_output(["ffprobe", "-v", "error", *demux, *options,
                                        "-of", "json", path]))

    def require(ok, message):
        if not ok:
            raise ValueError(f"{path} — {message}")

    demux = ["-f", "mov", "-protocol_whitelist", "file"] if proof else []
    if proof:
        before = path.stat()
    details = probe("-count_frames", "-show_streams", "-show_format")
    tracks = details["streams"]
    require(len(tracks) == 2, "need video and sound")
    video = next(t for t in tracks if t["codec_type"] == "video")
    sound = next(t for t in tracks if t["codec_type"] == "audio")
    if proof:
        note, receipt = verify_proof(path, details["format"], video, pictures)
    for track in tracks:
        require(int(track["start_pts"]) == 0, "initial sample offset")
        require(int(track["duration_ts"]) * Fraction(track["time_base"]) == Fraction(pictures, 60),
                "track length mismatch")
    require(int(video["nb_read_frames"]) == pictures, "missing picture")
    require(Fraction(video["avg_frame_rate"]) == 60, "unexpected rate")
    packets = probe("-select_streams", "v", "-show_packets", "-show_entries",
                    "packet=pts,duration")["packets"]
    tick = Fraction(video["time_base"])
    require(len(packets) == pictures, "packet count")
    for frame, item in enumerate(sorted(packets, key=lambda p: int(p["pts"]))):
        require(int(item["pts"]) * tick == Fraction(frame, 60) and
                int(item["duration"]) * tick == Fraction(1, 60), f"picture {frame} timing")
    require(int(sound["sample_rate"]) == 48000 and int(sound["channels"]) == 2, "stereo format")
    # AAC can have trailing encoder padding past the track's end.
    raw = check_output(["ffmpeg", "-v", "error", "-xerror", *demux, "-i", path, "-map", "0:a:0", "-af",
                        f"atrim=end_sample={pictures * 800}", "-f", "f32le", "-"])
    samples = array("f", raw)
    require(len(samples) == pictures * 1600, "short audio")
    require(all(map(isfinite, samples)), "invalid audio")
    peak = max(map(abs, samples))
    require(0 < peak < 1, "silent or clipped track")
    if proof:
        digest = sha256()
        with path.open("rb") as stream:
            for chunk in iter(lambda: stream.read(1 << 20), b""):
                digest.update(chunk)
        after = path.stat()
        require((before.st_ino, before.st_size, before.st_ctime_ns) ==
                (after.st_ino, after.st_size, after.st_ctime_ns), "movie changed while checking proof")
        seal = ROOT / "Movies" / (digest.hexdigest() + ".txt")
        require(seal.resolve() == seal and seal.is_file(), "no export record matches these bytes")
        with seal.open("rb") as stream:
            require(stream.read(257) == note.encode("utf-8"), "wrong export record for take")
        print(f"{receipt}\nMovie SHA-256 {digest.hexdigest()}")
    print(f"{path}  {video['width']} × {video['height']} {video['codec_name']} "
          f"{pictures} consecutive pictures at 60 Hz, "
          f"{sound['codec_name']} {len(samples)//2} stereo frames, peak {peak:.5f}")
    return note if proof else None


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("path", type=Path)
    parser.add_argument("pictures", type=int)
    parser.add_argument("--proof", action="store_true", help="check build, assets, take and sealed output bytes")
    args = parser.parse_args()
    try:
        verify(args.path, args.pictures, args.proof)
    except (ValueError, OSError) as error:
        parser.error(str(error))

