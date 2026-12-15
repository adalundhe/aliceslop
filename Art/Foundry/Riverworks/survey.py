"""Bind each closed Foundry shell, its joint controls and its measured UUID.

Survey slots are one-based shell numbers on Flotsam.mb. A catalog reorder
must never silently change a mesh, areal mass or joint assignment.
"""
import json
from pathlib import Path
from uuid import UUID


def placements(registry):
    assets = json.loads(Path(registry).read_text())["resources"]
    records = {UUID(row["uuid"]): row for row in assets}
    visits = json.loads(Path(__file__).with_name("Stations.json").read_text())
    ids = {UUID(r["uuid"]) for r in visits}
    if (ids != set(records) or len(visits) != len(ids) or
            len(assets) != len(records) or
            len({a["id"] for a in assets}) != len(assets)):
        raise ValueError("Unpaired or repeated fitting in the tissue register")
    for i, row in enumerate(sorted(visits, key=lambda s: s["shell"]), 1):
        record = records[UUID(row["uuid"])]
        if row["shell"] != i or record["id"] != row["transform"]:
            raise ValueError(f"Binding differs for surveyed shell {i}")
        yield record, row

