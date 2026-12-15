"""Optional physical assertions for the three controlled Recall recordings.

The renderer samples the actor's effect immediately and the player's committed
response one interval later. A single crossing can straddle two pictures.
Neither a centre ray nor an actor mask can verify the physical transfer.
"""
from dataclasses import dataclass
import math
import re

from Playback import require


_DECIMAL = r"-?[0-9]+\.[0-9]+"
_VIEW = rf"(?:{_DECIMAL}|-?nan)"
_VECTOR = rf"{_DECIMAL} {_DECIMAL} {_DECIMAL}"
_RECEIPT = re.compile(
    rf"Witness receipt ([0-9]+) time ({_DECIMAL}) serial ([0-9]+) from ([0-9]+) to ([0-9]+) "
    rf"part ([0-9]+) worldCm ({_VECTOR}) px {_VIEW} {_VIEW} zCm {_VIEW} zGapCm {_VIEW} "
    rf"mask {_VIEW} group {_VIEW} approachMps ({_DECIMAL}) relPxS {_VIEW} {_VIEW} "
    rf"impulseNs ({_VECTOR}) J ({_DECIMAL}) rootCm {_VECTOR}\n"
)


@dataclass(frozen=True)
class Receipt:
    frame: int
    instant: float
    serial: int
    source: int
    receiver: int
    part: int
    point: tuple
    approach: float
    impulse: tuple
    energy: float


def parse(row):
    m = _RECEIPT.fullmatch(row)
    require(m, "malformed receipt")
    r = Receipt(int(m[1]), float(m[2]), int(m[3]), int(m[4]), int(m[5]), int(m[6]),
                tuple(map(float, m[7].split())), float(m[8]),
                tuple(map(float, m[9].split())), float(m[10]))
    player = (1 << 32) - 1
    require(0 < min(r.source, r.receiver) < player == max(r.source, r.receiver)
            and 0 < r.serial < 1 << 64 and r.part < 255, "invalid contact owner, serial or site")
    require(all(map(math.isfinite, (r.instant, *r.point, r.approach, *r.impulse, r.energy)))
            and r.approach > 0 and r.energy >= 0 and math.hypot(*r.impulse) > 0,
            "missing contact motion")
    # Both ends are inclusive because the printed fraction can round to 0 or 1.
    begin = 2 * r.frame - int(r.receiver == player)
    require(0 <= r.frame < 180 and 0 <= r.instant and begin <= r.instant <= begin + 2,
            "contact outside publication interval")
    return r


class Episode:
    def __init__(self):
        self.reports = []

    def observe(self, row):
        require(len(self.reports) < 3, "unexpected extra contact report")
        self.reports.append(parse(row))

    def check(self, *, reciprocal):
        require(len(self.reports) == 2 + int(reciprocal), "incomplete or repeated contact")
        first, *second = self.reports
        last = second[-1]
        require(first.source == (1 << 32) - 1 and first.receiver == last.source
                and first.instant < last.instant and first.serial < last.serial,
                "different caller or contact order")
        if reciprocal:
            direct, delayed = second
            require((direct.source, direct.receiver) == (delayed.receiver, delayed.source)
                    and direct.frame <= delayed.frame <= direct.frame + 1, "repeated or late direction")
            require(direct.serial == delayed.serial and direct.instant == delayed.instant
                    and direct.point == delayed.point, "different physical crossing")
            require(direct.approach == delayed.approach and direct.energy == delayed.energy
                    and all(x == -y for x, y in zip(direct.impulse, delayed.impulse)),
                    "unequal or unmatched transfer")
        return first, second
