"""Bounds and episode ordering for the source log of a verified recording."""
from pathlib import Path
from tempfile import TemporaryDirectory

from Playback import claims, overview


def check(path):
    digest = "f" * 64
    claim = f"Recorded 36 ticks, tape SHA-256 {digest}\n".encode()
    traced = ["--contact-trace"]

    def episode(i, size=60):
        return (f"Witness frame {i} boundary {2*i+2} root 0.0 1.0 0.0 labels 0 events 1\n"
                f"Witness receipt {i} time {2*i+1}.80\n").encode() + (
                    f"Witness palm {i} owner 8 ".encode() + b"." * 1000 + b"\n"
                ) * size + f"Witness field {i} particles 0 centres 0 potential 0 labels 0\n".encode()

    def reject(data, why, count=1, options=traced):
        path.write_bytes(data)
        try:
            claims(overview(path, count, options))
        except ValueError as error:
            if why not in str(error):
                raise
        else:
            raise AssertionError(f"accepted {why}")

    path.write_bytes(claim)
    assert claims(overview(path, 18, [])) == [("36", digest)]
    complete = b"".join(episode(i) for i in range(18))
    assert len(complete) > 1 << 20
    path.write_bytes(claim + complete)
    report = overview(path, 18, traced)
    assert claims(report) == [("36", digest)]
    assert report.count("Witness frame ") == 18 and "Witness palm " not in report
    reject(claim + complete, "oversized", 18, [])
    reject(claim + complete + claim, "single recording", 18)
    reject(claim + complete + b"Recorded bad\n", "single recording", 18)
    reject(complete + b"Recorded bad\n", "malformed recording", 18)
    reject(complete, "single recording", 18)
    reject(claim + episode(0) + episode(0), "out-of-order", 2)
    reject(claim + episode(1), "out-of-order", 2)
    reject(claim + episode(0), "incomplete", 2)
    reject(claim + episode(0).rsplit(b"Witness field ", 1)[0], "incomplete")
    reject(claim + episode(0).replace(b"events 1", b"events 0"), "receipt count")
    reject(claim + episode(0).replace(b"events 1", b"events 2"), "receipt count")
    reject(claim + episode(0).replace(b"palm 0", b"palm 1"), "misplaced")
    reject(claim + episode(0) + b"Witness receipt 0 time 0\n", "misplaced")
    reject(claim + episode(0).replace(b"boundary 2", b"boundary 3"), "contact boundary")
    reject(claim + episode(0).replace(b"root 0.0", b"root nan"), "invalid or out-of-order")
    reject(claim + episode(0).replace(b"potential 0 labels 0", b"potential 0 labels 1"), "contact field")
    reject(claim + episode(0).replace(b"centres 0 ", b""), "contact field")
    reject(claim + episode(0).replace(b"palm 0 owner", b"palm 0 bogus"), "misplaced")
    for br in (b"\r", b"\v", b"\f", b"\x1c", "\u2028".encode(), "\u0085".encode()):
        reject(claim + episode(0).replace(b"owner 8 ", b"owner 8 " + br + claim, 1), "malformed contact line")
    path.write_bytes(claim + episode(0))
    try:
        overview(path, 1, traced, 1)
    except ValueError as error:
        assert "final contact boundary" in str(error)
    else:
        raise AssertionError("accepted a mismatched final sample")
    reject(claim + episode(0, 75), "oversized contact trace")
    reject(claim + episode(0) + b"." * 16385, "oversized trace line")
    reject(claim + episode(0) + (b"." * 1023 + b"\n") * 1024, "oversized source log")
    reject(claim + episode(0) + b"\xff", "decode")
    reject(claim, "invalid contact trace", 0)
    reject(claim, "invalid contact trace", 7201)
    path.write_bytes(claim + episode(0))
    redirect = path.with_suffix(".link")
    redirect.symlink_to(path)
    try:
        overview(redirect, 1, traced)
    except ValueError as error:
        assert "invalid contact trace" in str(error)
    else:
        raise AssertionError("accepted redirected trace")


def check_contacts():
    from RecallContacts import Episode

    def row(frame, time, serial, sender, recipient, impulse):
        return (f"Witness receipt {frame} time {time} serial {serial} from {sender} to {recipient} "
                "part 5 worldCm -3.0 4.0 2.0 px 32.0 2.0 zCm 19.0 zGapCm nan mask nan group nan "
                f"approachMps 2.25 relPxS nan nan impulseNs {impulse} J 4.0 rootCm 0.0 0.0 0.0\n")

    player = 4294967295
    first = row(2, "4.5", 3, player, 42, "3.0 0.0 -2.0")
    direct = row(5, "11.4", 7, player, 42, "2.0 -1.0 0.0")
    delayed = row(6, "11.4", 7, 42, player, "-2.0 1.0 0.0").replace(
        "part 5", "part 20").replace("px 32.0", "px 47.0")

    def trial(*reports, reciprocal=True):
        e = Episode()
        for r in reports:
            e.observe(r)
        return e.check(reciprocal=reciprocal)

    trial(first, direct, delayed)
    trial(first, direct.replace("11.4", "10.7"), delayed.replace("11.4", "10.7").replace(
        "receipt 6", "receipt 5"))
    trial(first, delayed, reciprocal=False)
    bad = [(first, direct), (first, delayed), (first, delayed, direct),
           (first, direct, direct), (first, direct, delayed, delayed)]
    for old, new in (("11.4", "11.6"), ("serial 7", "serial 8"), ("from 42", "from 43"),
                     ("receipt 6", "receipt 7"), ("worldCm -3", "worldCm -2"),
                     ("-2.0 1.0", "2.0 -1.0"), ("J 4", "J 5"), ("J 4.0", "J nan"),
                     ("2.25", "2.26"), ("from 42", "from 0"), ("part 20", "part 255")):
        assert old in delayed
        bad.append((first, direct, delayed.replace(old, new)))
    for reports in bad:
        try:
            trial(*reports)
        except ValueError:
            continue
        raise AssertionError(f"accepted invalid contacts {reports}")
    print(f"Matching and split transfers passed, {len(bad)} invalid sequences refused")


if __name__ == "__main__":
    check_contacts()
    with TemporaryDirectory() as directory:
        check(Path(directory) / "pair.log")
    print("Recording summaries, optional contact traces, order, bounds and late duplicate claims passed")
