"""Scrap a colony ship in deep space and recover its minerals with a freighter."""
import argparse
from pathlib import Path
import shutil
import tempfile

from host_workflows import current_waypoint, read_game, run, write_game

FIXTURE = Path(__file__).resolve().parent / "fixtures/regression/native/oneai1/checkpoints/000"
DONOR, HAULER = 2, 3


def ship(rows, fid):
    return next(r["data"] for r in rows if r["type"] == "fleet" and r["data"]["id"] == fid)


def play(host, work):
    for name in ("game.xy", "game.hst"):
        shutil.copyfile(FIXTURE / name, work / name)
    setup = read_game(host, work, "game.hst")
    rows = setup["segments"][-1]["records"]
    for rec in rows:
        if rec["type"] == "player":
            rec["data"]["ai"] = 0
    donor, hauler = (ship(rows, fid) for fid in (DONOR, HAULER))
    x, y = donor["x"] + 18, donor["y"] + 16
    for fleet in (donor, hauler):
        wp = current_waypoint(rows, fleet)
        fleet.update(x=x, y=y, planet=-1)
        wp.update(id=-1, x=x, y=y, objectType=4, reservedTaskWords=[0] * 5)
        wp["task"] = 5 if fleet["id"] == DONOR else 0
    cargo = [8, 4, 2]
    donor["cargo"][:3] = cargo
    write_game(host, work, setup)

    def returned(world, year):
        def balances(name):
            packet = read_game(host, world, name)["segments"][-1]
            assert packet["header"]["turn"] == year
            rows = packet["records"]
            assert not any(r["type"] == "fleet" and r["data"]["id"] == DONOR for r in rows)
            salvage = [r["data"] for r in rows if r["type"] == "thing" and r["data"].get("kind") == 1
                       and (r["data"]["x"], r["data"]["y"]) == (x, y)]
            assert len(salvage) <= 1
            if salvage:
                assert salvage[0]["warp"] == 0
            return ship(rows, HAULER)["cargo"][:3], salvage[0] if salvage else None
        cargo, field = balances("game.hst")
        own, visible = balances("game.m1")
        assert own == cargo
        assert (visible and visible["minerals"]) == (field and field["minerals"])
        return cargo, field

    run(host, work, "-s12345", "-g1", "game.hst", expected=1)
    initial, field = returned(work, 1)
    assert initial == [0, 0, 0] and field and all(a >= b for a, b in zip(field["minerals"], cargo))
    assert sum(field["minerals"]) > sum(cargo)
    target = (field["kind"] << 13) | (field["player"] << 9) | field["id"]
    # Both copies start from the same new wreck. One recovers selected amounts;
    # the other drains the field, leaving no further cargo to collect.
    for label, actions, expected in (
        ("partial", [(3, 3), (3, 2), (0, 0)], [3, 2, 0]),
        ("complete", [(1, 0)] * 3, field["minerals"]),
    ):
        world = work / label
        world.mkdir()
        for source in work.glob("game.*"):
            shutil.copyfile(source, world / source.name)
        doc = read_game(host, world, "game.hst")
        rows = doc["segments"][-1]["records"]
        i = next(i for i, r in enumerate(rows) if r["type"] == "fleet" and r["data"]["id"] == HAULER)
        waypoint = rows[i + 1]
        assert waypoint["type"] in ("waypoint", "waypointPosition")
        wp = waypoint["data"]
        assert (wp["x"], wp["y"]) == (x, y)
        waypoint["type"] = "waypoint"
        wp.update(task=1, id=target, objectType=8, transport=[dict(action=a, quantity=q) for a, q in actions + [(0, 0)] * 2])
        write_game(host, world, doc)
        run(host, world, "-s12345", "-g1", "game.hst", expected=1)
        loaded, remaining = returned(world, 2)
        assert loaded == expected, (label, loaded, expected, field)
        if label == "complete":
            assert remaining is None or sum(remaining["minerals"]) == 0
        else:
            after_loading = [amount - taken for amount, taken in zip(field["minerals"], loaded)]
            # Stationary salvage loses 10% per year, with a 10 kT minimum for each mineral.
            after_decay = [max(0, amount - max(10, amount // 10)) for amount in after_loading]
            assert remaining and remaining["minerals"] == after_decay, (remaining, after_decay)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="stars-salvage-") as tmp:
        play(args.host.resolve(), Path(tmp))
