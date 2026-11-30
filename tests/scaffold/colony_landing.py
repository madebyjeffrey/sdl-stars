"""Resolve competing colony landings and later reinforcement from the native player turns."""
import argparse
from pathlib import Path
import shutil
import tempfile

from host_workflows import current_waypoint, read_game, run, write_game

FIXTURE = Path(__file__).resolve().parent / "fixtures/regression/native/oneai1/checkpoints/000"
PIONEERS = (2, 513)


def fleet_map(rows):
    return {r["data"]["id"]: r["data"] for r in rows if r["type"] == "fleet"}


def site(rows, planet_id):
    return next(r["data"] for r in rows if r["type"] == "planet" and r["data"]["id"] == planet_id)


def opening(host, world):
    for name in ("game.xy", "game.hst"):
        shutil.copyfile(FIXTURE / name, world / name)
    stars = read_game(host, world, "game.xy")["segments"][0]["stars"]
    doc = read_game(host, world, "game.hst")
    rows = doc["segments"][-1]["records"]
    unowned = [r["data"] for r in rows if r["type"] == "planet" and r["data"]["player"] == -1]
    planet = min(unowned, key=lambda p: sum(abs(v - 50) for v in p["environment"]))
    planet_id = planet["id"]
    x = 1000 + sum(s["dx"] for s in stars[:planet_id + 1])
    y = stars[planet_id]["y"]
    for r in rows:
        if r["type"] == "player":
            r["data"]["ai"] = 0
            r["data"]["relations"][1 - r["data"]["player"]] = 1
    fleets = fleet_map(rows)
    for ship_id in PIONEERS:
        fleet = fleets[ship_id]
        order = current_waypoint(rows, fleet)
        fleet.update(planet=planet_id, x=x, y=y)
        order.update(id=planet_id, objectType=1, x=x, y=y, reservedTaskWords=[0] * 5)
    write_game(host, world, doc)
    return planet_id


def host_year(host, world, year, planet_id, owner):
    run(host, world, "-s12345", "-g1", "game.hst", expected=1)
    packets = [read_game(host, world, name)["segments"][-1] for name in ("game.hst", "game.m1", "game.m2")]
    assert [p["header"]["turn"] for p in packets] == [year] * 3
    assert [p["header"]["player"] for p in packets] == [-1, 0, 1]
    main, *personal = [p["records"] for p in packets]
    colony = site(main, planet_id)
    assert colony["player"] == owner, (year, owner, colony)
    if owner >= 0:
        returned = site(personal[owner], planet_id)
        assert (returned["player"], returned["minerals"]) == (owner, colony["minerals"])
        assert colony["minerals"][3] > 0
    else:
        assert not colony.get("minerals", [0] * 4)[3]
    ships = fleet_map(main)
    for seat, fid in enumerate(PIONEERS):
        copy = fleet_map(personal[seat])
        assert (fid in ships) == (fid in copy)
        if fid in ships:
            assert copy[fid]["cargo"] == ships[fid]["cargo"]
    return ships


def land(host, base, planet_id, populations, winner):
    world = base.parent / f"land-{populations[0]}-{populations[1]}"
    shutil.copytree(base, world)
    doc = read_game(host, world, "game.hst")
    rows = doc["segments"][-1]["records"]
    ships = fleet_map(rows)
    for n, fid in enumerate(PIONEERS):
        ships[fid]["cargo"][3] = populations[n]
        current_waypoint(rows, ships[fid]).update(task=2, reservedTaskWords=[0] * 5)
    write_game(host, world, doc)
    ships = host_year(host, world, 1, planet_id, winner)
    for fid, colonists in zip(PIONEERS, populations):
        assert (fid in ships) == (colonists == 0), (populations, fid, winner)


def reinforce(host, base, planet_id, settlers, visitors, final_owner):
    world = base.parent / f"reinforce-{settlers}-{visitors}"
    shutil.copytree(base, world)
    doc = read_game(host, world, "game.hst")
    rows = doc["segments"][-1]["records"]
    first, second = (fleet_map(rows)[fid] for fid in PIONEERS)
    first["cargo"][3], second["cargo"][3] = settlers, visitors
    current_waypoint(rows, first).update(task=2, reservedTaskWords=[0] * 5)
    write_game(host, world, doc)
    ships = host_year(host, world, 1, planet_id, 0)
    assert PIONEERS[0] not in ships and ships[PIONEERS[1]]["cargo"][3] == visitors
    doc = read_game(host, world, "game.hst")
    rows = doc["segments"][-1]["records"]
    visitor = fleet_map(rows)[PIONEERS[1]]
    current_waypoint(rows, visitor).update(task=2, reservedTaskWords=[0] * 5)
    write_game(host, world, doc)
    ships = host_year(host, world, 2, planet_id, 0)
    assert ships[PIONEERS[1]]["cargo"][3] == visitors
    # A colony module cannot found a second colony on an occupied world.
    # Issue a transport order to land the people from the surviving ship instead.
    doc = read_game(host, world, "game.hst")
    rows = doc["segments"][-1]["records"]
    visitor = fleet_map(rows)[PIONEERS[1]]
    current_waypoint(rows, visitor).update(task=1, transport=[dict(action=a, quantity=0) for a in (0, 0, 0, 2, 0)])
    write_game(host, world, doc)
    ships = host_year(host, world, 3, planet_id, final_owner)
    assert ships[PIONEERS[1]]["cargo"][3] == 0


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", type=Path)
    args = parser.parse_args()
    host = args.host.resolve()
    with tempfile.TemporaryDirectory(prefix="stars-settlers-") as tmp:
        base = Path(tmp) / "opening"
        base.mkdir()
        planet_id = opening(host, base)
        for pair, winner in (((8, 0), 0), ((0, 8), 1), ((8, 2), 0), ((2, 8), 1), ((8, 8), -1)):
            land(host, base, planet_id, pair, winner)
        reinforce(host, base, planet_id, 2, 10, 1)
        reinforce(host, base, planet_id, 10, 2, 0)
