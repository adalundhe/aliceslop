"""Bind a verified source movie and a new playback to one exact input tape.

python3 -B OrraMetal/tests/Playback.py Saved/OrraMetal/TapeAC16/street 240
"""
from argparse import ArgumentParser
from contextlib import redirect_stdout
from hashlib import sha256
from io import StringIO
import json
from pathlib import Path
import re
from struct import pack, unpack_from

import Movie


VERSION, HEADER, ROW, SEAL = 4, 304, 168, 32
MASK = (1 << 64) - 1
PLAYER_MARKS = {
    "promenade": 0, "footwork": 0, "retreat": 0, "lateral": 0,
    "crouch": 0, "crouch-pace": 0, "stow": 0, "guards": 0,
    "analog": 1, "turns": 1, "roll": 1, "standing-pace": 1, "phrasing": 1,
    "return": 2, "applause-none": 2, "applause-j": 2, "applause-k": 2,
    "applause-recall": 2, "applause-rest": 2, "applause-other": 2, "applause-release": 2,
    **dict.fromkeys(Movie.DIRECTIONAL_SECONDS, 1),
    "jump-up": 1, "backstep": 1, "vault-right": 3, "vault-close": 3,
    "vault": 3, "vault-free": 3, "hang": 4, "pull-up": 5, "climb": 6,
    "descend": 7, "lower": 8, "towpath": 9, "kerb": 9, "wharf": 10, "staith": 10,
}


def require(ok, why):
    if not ok:
        raise ValueError(why)


def read(path, limit):
    require(path.is_file() and not path.is_symlink(), f"missing or redirected {path}")
    with path.open("rb") as stream:
        data = stream.read(limit + 1)
    require(0 < len(data) <= limit, f"empty or oversized {path}")
    return data


def overview(path, pictures, options, ticks=None, *, on_receipt=None):
    """Keep ordinary records bounded separately from requested depth probes."""
    if "--contact-trace" not in options:
        return read(path, 1 << 20).decode()
    require(1 <= pictures <= 7200 and path.is_file() and not path.is_symlink(),
            f"invalid contact trace {path}")
    # Only the verified shot can enable this allowance. Burst size changes
    # with visibility, so budget over the entire sequence. Keep every normal
    # line through EOF, including any late or duplicate recording claim.
    remaining = 1 << 20
    probes = pictures * (64 << 10)
    kept = bytearray()
    next_frame = 0
    receipts = None
    labels = None
    boundary = -1
    numeric = r"-?[0-9]+(?:\.[0-9]+)?"
    frame = re.compile(rf"Witness frame ([0-9]+) boundary ([0-9]+) root(?: {numeric}){{3}} labels ([01]) events ([0-9]+)\n")
    field = re.compile(r"Witness field [0-9]+ particles [0-9]+ centres [0-9]+ potential [0-9]+ labels ([01])\n")
    samples = {"palm": "owner", "fragment": "key", "receipt": "time",
               "field": "particles", "carrier": "id", "departure": "id"}
    with path.open("rb") as stream:
        while data := stream.readline(16385):
            require(len(data) <= 16384, f"oversized trace line in {path}")
            row = data.decode()
            if row.startswith("Witness "):
                # A single native diagnostic is one line of printable ASCII.
                # Never hide a second record after a non-LF line separator.
                require(row.endswith("\n") and row[:-1].isascii() and row[:-1].isprintable(),
                        "malformed contact line")
            if row.startswith("Witness frame "):
                match = frame.fullmatch(row)
                require(receipts is None and match and match[1] == str(next_frame)
                        and next_frame < pictures, "invalid or out-of-order trace frame")
                step = int(match[2])
                require(boundary < step <= 2 * pictures, "invalid contact boundary")
                boundary = step
                labels = match[3]
                receipts = int(match[4])
            words = row.split(" ", 4) if row.startswith("Witness ") else []
            if words and words[1] in samples:
                require(receipts is not None and len(words) == 5 and words[2] == str(next_frame)
                        and words[3] == samples[words[1]] and words[4].strip(), "misplaced contact sample")
                if words[1] == "receipt":
                    receipts -= 1
                    if on_receipt is not None:
                        on_receipt(row)
                if words[1] == "field":
                    close = field.fullmatch(row)
                    require(close and close[1] == labels, "invalid contact field")
                    require(receipts == 0, "wrong contact receipt count")
                    receipts = None
                    next_frame += 1
                probes -= len(data)
                require(probes >= 0, f"oversized contact trace in {path}")
            else:
                remaining -= len(data)
                require(remaining >= 0, f"oversized source log in {path}")
                kept.extend(data)
    require(next_frame == pictures and receipts is None, "incomplete contact trace")
    require(ticks is None or ticks == boundary, "wrong final contact boundary")
    return kept.decode()


def claims(log):
    # Capture.hpp reports the completed audio mix independently of the
    # input tape. Only its exact native format is exempt from the tape count.
    rows = []
    audio_seen = False
    for row in log.splitlines():
        if row.startswith("Recorded audio "):
            require(not audio_seen, "duplicate audio summary")
            require(re.fullmatch(r"Recorded audio [0-9]+ stereo frames, [0-9]+ spatial commands, "
                                 r"peak [0-9]+\.[0-9]{8}", row), "malformed audio summary")
            audio_seen = True
        elif row.startswith("Recorded "):
            rows.append(row)
    require(len(rows) == 1, "expected a single recording claim")
    match = re.fullmatch(rf"Recorded ([0-9]+) ticks, tape SHA-256 ({Movie.SHA256})", rows[0])
    require(match, "malformed recording claim")
    return [match.groups()]


def tape_header(data):
    require(len(data) >= HEADER + ROW + SEAL and sha256(data[:-SEAL]).digest() == data[-SEAL:],
            "invalid tape seal")
    magic, version, lane, reserved, rate, ticks = unpack_from("<4sBBHII", data)
    require((magic, version, reserved, rate) == (b"ORTP", VERSION, 0, 120)
            and lane <= max(PLAYER_MARKS.values()) and 1 <= ticks <= 14400
            and len(data) == HEADER + ticks * ROW + SEAL, "invalid tape header")
    return lane, ticks


def render_size(shot):
    defaults = Movie.launch_defaults(shot)
    options = shot["options"]
    if "--width" not in options:
        return defaults["width"], defaults["height"]
    i = options.index("--width") + 1
    require(options.count("--width") == 1 and i < len(options)
            and re.fullmatch(r"[+]?[0-9]+", options[i]) and 320 <= int(options[i]) <= 8192,
            "invalid recording width")
    width = int(options[i])
    return width, width * 9 // 16


def check_replay(original, again, digest, take):
    # The playback owns the camera and tick range. Carry only the explicit
    # render width, otherwise use the same resolved session dimensions.
    size = render_size(original)
    require(size == render_size(again) == (take["width"], take["height"]), "wrong replay dimensions")
    require(original["defaults"] == again["defaults"], "different replay defaults")
    expected = ["--play-tape", digest]
    if "--width" in original["options"]:
        expected.extend(("--width", original["options"][original["options"].index("--width") + 1]))
    require(again["options"] == expected, "wrong playback tape or render width")


def opening_mark(options):
    if "--player-route" in options:
        i = options.index("--player-route") + 1
        require(i < len(options) and options[i] in PLAYER_MARKS, "unknown player opening")
        return PLAYER_MARKS[options[i]]
    if "--parry-route" in options:
        return 2
    if "--jump" in options:
        i = options.index("--jump") + 1
        require(i < len(options), "missing jump route")
        return int(options[i] == "dash")
    return int("--stride-test" in options)


def stamps(data, start, ticks):
    # Rebuild Shot.hpp's take digest independently from the ORTP wire layout.
    # Use float bits, including signed zero. Signed encounter IDs extend to u64.
    result = sha256()

    def words(*values):
        result.update(pack(f"<{len(values)}Q", *(v & MASK for v in values)))

    words(*unpack_from("<4Q", data, 208))
    words(*unpack_from("<QQibbBBi9I", data, 240))
    for i in range(ticks):
        row = HEADER + i * ROW
        x, y, yaw, pitch, zoom, level = unpack_from("<6I", data, row)
        sprint, jump, dash, cut, active, linked, answers = unpack_from("<6Bi", data, row + 24)
        motor, witness, stamp, pose = unpack_from("<4Q", data, row + 66)
        command = 14695981039346656037
        parry, focus, actions = unpack_from("<BBI", data, row + 162)
        require(parry in (0, 1), f"bad parry flag at tick {start + i}")
        require(focus in (0, 1), f"bad focus flag at tick {start + i}")
        require(not (actions & 0xf000f000), f"bad action at tick {start + i}")
        fields = (start + i, x, y, sprint, jump, dash, answers, yaw, pitch, zoom, cut, parry, focus, actions)
        for field in fields:
            command = ((command ^ field) * 1099511628211) & MASK
        require(command == stamp, f"bad command at tick {start + i}")
        words(stamp, motor, pose, witness, active, linked)
        words(*unpack_from("<QQibbBBi9I", data, row + 98))
        words(level)
        root = unpack_from("<4I", data, row + 34)
        gait = unpack_from("<4I", data, row + 50)
        for pair in zip(root, gait):
            words(*pair)
    return result.hexdigest()


def movie(base, pictures, save):
    report = StringIO()
    with redirect_stdout(report):
        note = Movie.verify(Path(base + ".mp4"), pictures, proof=True)
    if save:
        with Path(base + ".proof").open("x", encoding="utf-8") as stream:
            stream.write(report.getvalue())
    build, shot, take = re.fullmatch(
        rf"Saint Orra build ({Movie.SHA256}) shot ({Movie.SHA256}) take ({Movie.SHA256})", note
    ).groups()
    return build, shot, Movie.record("Shots", shot, 65536), Movie.record("Takes", take, 4096)


def bind(data, source, replay, recorded):
    build, shot, original, take = source
    again_build, again_shot, again, repeat = replay
    lane, ticks = tape_header(data)
    options = original["options"]
    require(lane == opening_mark(options), "wrong tape opening")
    require(data[16:80] == build.encode() and build == again_build, "wrong recording build")
    require(data[80:144] == shot.encode(), "false recording shot")
    require(shot != again_shot and "--play-tape" not in original["options"], "expected distinct launches")
    require(original["assets"] == again["assets"], "different replay assets")
    # Preserve the key order in the sealed Foundation JSON and escape its path separators.
    assets = json.dumps(original["assets"], separators=(",", ":")).replace("/", "\\/").encode()
    require(data[144:208] == sha256(assets).hexdigest().encode(), "wrong tape assets")
    digest = sha256(data).hexdigest()
    require(recorded == [(str(ticks), digest)], "recording log differs from tape")
    check_replay(original, again, digest, take)
    start, = unpack_from("<Q", data, 208)
    require(start == take["start_tick"] == 0 and ticks == take["input_ticks"], "wrong source tick range")
    require(all(take[k] == repeat[k] for k in ("width", "height", "pictures", "start_tick", "input_ticks",
                                                "stamps")), "replay and recording take differ")
    require(stamps(data, start, ticks) == take["stamps"], "tape differs from recorded commands or state")
    return digest


def verify(base, pictures, save):
    source = movie(base + "-source", pictures, save)
    replay = movie(base + "-again", pictures, save)
    log = overview(Path(base + "-source.log"), pictures, source[2]["options"], source[3]["input_ticks"])
    recorded = claims(log)
    data = read(Path(base + ".ortp"), HEADER + 14400 * ROW + SEAL)
    digest = bind(data, source, replay, recorded)
    # Replace the source ID with a different, valid shot. Renew the checksum
    # and require rejection specifically at the independent origin check.
    false = bytearray(data)
    false[80:144] = replay[1].encode()
    false[-SEAL:] = sha256(false[:-SEAL]).digest()
    try:
        bind(false, source, replay, recorded)
    except ValueError as error:
        if str(error) != "false recording shot":
            raise
    else:
        raise ValueError("accepted a re-sealed false origin")
    print(f"Verified {source[3]['input_ticks']} ticks, tape SHA-256 {digest}, rejected false recording shot")
    return data, source[2], replay[2]


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("base", help="pair path prefix without -source or -again")
    parser.add_argument("pictures", type=int)
    parser.add_argument("--save-proofs", action="store_true", help="write new per-movie proof reports")
    args = parser.parse_args()
    if not 1 <= args.pictures <= 7200:
        parser.error("expected 1 to 7200 pictures")
    try:
        verify(args.base, args.pictures, args.save_proofs)
    except (ValueError, OSError) as error:
        parser.error(str(error))

