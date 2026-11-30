"""Recover newly mined ore from an uncolonized planet through either waypoint target."""
import argparse
from pathlib import Path
import shutil
import tempfile

from host_workflows import current_waypoint, read_game, run, write_game

FIXTURE = Path(__file__).resolve().parent / "fixtures/regression/native/oneai1/checkpoints/000"
FREIGHTER, MINER = 3, 5


def record(rows, kind, identity):
    return next(r["data"] for r in rows if r["type"] == kind and r["data"]["id"] == identity)


def opening(host, world):
    for name in ("game.xy", "game.hst"):
        shutil.copyfile(FIXTURE / name, world / name)
    stars = read_game(host, world, "game.xy")["segments"][0]["stars"]
    doc = read_game(host, world, "game.hst")
    rows = doc["segments"][-1]["records"]
    planet = next(r["data"] for r in rows if r["type"] == "planet" and r["data"]["player"] == -1
                  and min(r["data"]["mineralConcentrations"]) >= 50)
    planet_id = planet["id"]
    assert not planet["surfaceMinerals"]
    x = 1000 + sum(s["dx"] for s in stars[:planet_id + 1])
    y = stars[planet_id]["y"]
    for row in rows:
        if row["type"] == "player":
            row["data"]["ai"] = 0
    for fid in (MINER, FREIGHTER):
        fleet = record(rows, "fleet", fid)
        order = current_waypoint(rows, fleet)
        fleet.update(x=x, y=y, planet=planet_id)
        order.update(id=planet_id, x=x, y=y, objectType=1, task=3 if fid == MINER else 0,
                     reservedTaskWords=[0] * 5)
    write_game(host, world, doc)
    run(host, world, "-s12345", "-g1", "game.hst", expected=1)
    return planet_id


def collect(host, base, planet_id, target):
    world = base.parent / target
    shutil.copytree(base, world)
    doc = read_game(host, world, "game.hst")
    rows = doc["segments"][-1]["records"]
    surface = record(rows, "planet", planet_id)["minerals"][:3]
    assert min(surface) > 0, surface
    request = [min(4, v) for v in surface]
    if target == "departed":
        miner = record(rows, "fleet", MINER)
        wp = current_waypoint(rows, miner)
        miner.update(x=miner["x"] + 10, planet=-1)
        wp.update(x=miner["x"], id=-1, objectType=4, task=0, reservedTaskWords=[0] * 5)
    if target != "idle":
        by_fleet = target == "miner"
        order = current_waypoint(rows, record(rows, "fleet", FREIGHTER))
        order.update(id=MINER if by_fleet else planet_id, objectType=2 if by_fleet else 1, task=1,
                     transport=[dict(action=3, quantity=q) for q in request] + [dict(action=0, quantity=0)] * 2)
    write_game(host, world, doc)
    run(host, world, "-s12345", "-g1", "game.hst", expected=1)
    def returned(name):
        segment = read_game(host, world, name)["segments"][-1]
        assert segment["header"]["turn"] == 2
        return segment["records"]
    main, own = returned("game.hst"), returned("game.m1")
    planet = record(main, "planet", planet_id)
    assert planet["player"] == -1
    cargo = request if target in ("miner", "planet") else [0] * 3
    for rows in (main, own):
        hauler = record(rows, "fleet", FREIGHTER)
        assert hauler["planet"] == planet_id and hauler["cargo"][:3] == cargo, (target, hauler)
        miner = record(rows, "fleet", MINER)
        assert miner["planet"] == (-1 if target == "departed" else planet_id)
    if target == "departed":
        assert planet["minerals"][:3] == surface
    return [ore + aboard for ore, aboard in zip(planet["minerals"][:3], cargo)]



if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", type=Path)
    host = parser.parse_args().host.resolve()
    with tempfile.TemporaryDirectory(prefix="stars-remote-mining-") as tmp:
        base = Path(tmp) / "opening"
        base.mkdir()
        site = opening(host, base)
        idle = collect(host, base, site, "idle")
        for target in ("planet", "miner"):
            assert collect(host, base, site, target) == idle
        assert all(a > b for a, b in zip(idle, collect(host, base, site, "departed")))
