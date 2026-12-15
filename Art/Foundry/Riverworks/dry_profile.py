"""Bind dry areal estimates and a geometry-limited water mass per stock."""
import json
import sys
from math import isfinite, floor
from pathlib import Path
from survey import placements

# Reference for the stock's storage capacity, not the density of an
# encountered fluid. Runtime immersion uses the actual receiver density.
FRESH_G_PER_CM3 = .99820715


def positive(n):
    if type(n) not in (int, float) or not isfinite(n) or n <= 0:
        raise ValueError("Invalid physical measurement")
    return n


def storage(mass, closed, solid_density, limit):
    available = positive(closed) - positive(mass) / positive(solid_density)
    if not available > 0:
        raise ValueError("Dry solid exceeds the closed volume")
    # Conservatively round to 10 micrograms, keeping room for float
    # storage of the shape and mass and between-pose rounding.
    grams = min(positive(limit) * mass, available * FRESH_G_PER_CM3)
    return positive((floor(grams * 100000) - 1) / 100000)


def profile(catalogue, readback):
    document = json.loads(catalogue.read_text())
    measure = json.loads(readback.read_text())["FlotsamNear"]
    domains = json.loads(readback.with_name("Closed.json").read_text())
    from_scene = list(placements(catalogue))
    if (set(measure) != {str(item["shell"]) for _, item in from_scene} or
            set(domains) != {item["uuid"] for _, item in from_scene}):
        raise ValueError("Tissue inventory differs from the survey")
    for data, item in from_scene:
        m = measure[str(item["shell"])]
        fields = data["values"]
        block = domains[item["uuid"]]
        if (block["id"] != data["id"] or len(block["controls"]) != 8 or
                any(len(q) != 4 for q in block["controls"])):
            raise ValueError("Unexpected tissue fold count or identity")
        for name in ("lengthCm", "widthCm", "areaCm2", "displacedCm3"):
            fields[name] = round(positive(m[name]), 6)
        quads = block["controls"]
        if (abs(quads[0][0] - m["displacedCm3"]) > .00001 or
                abs(block["area"] - m["trueAreaCm2"]) > .0001 or
                any(x[3] != y[0] for x, y in zip(quads, quads[1:]))):
            raise ValueError("Tissue section and dry measurement disagree")
        volume = min(positive(v) for q in quads for v in q)
        mass = round(positive(m["trueAreaCm2"]) * positive(item["arealGPerCm2"]), 6)
        fields["dryMassG"] = mass
        fields["waterCapacityG"] = storage(mass, volume, item["solidGPerCm3"], item["waterGPerDryG"])
    document["resources"] = [data for data, _ in from_scene]
    return document


if __name__ == "__main__":
    source, readback, output = map(Path, sys.argv[1:4])
    output.write_text(json.dumps(profile(source, readback), indent=2) + "\n")
