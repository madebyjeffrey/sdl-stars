"""Fly a scout through the same mined corridor under different passage conditions."""
import argparse
from pathlib import Path
import shutil
import tempfile

from host_workflows import read_game, run, write_game

FIXTURE = Path(__file__).resolve().parent / "fixtures/regression/native/oneai1/checkpoints/000"


def fly(host, work, mine_type, heading, warp, friendly):
    for name in ("game.xy", "game.hst"):
        shutil.copyfile(FIXTURE / name, work / name)
    doc = read_game(host, work, "game.hst")
    records = doc["segments"][-1]["records"]
    for r in records:
        if r["type"] == "player":
            player = r["data"]
            player["ai"] = 0
            player["relations"][1-player["player"]] = 1 if friendly else 2
    index = next(i for i, r in enumerate(records) if r["type"] == "fleet" and r["data"]["id"] == 1)
    scout = records[index]["data"]
    origin = (scout["x"], scout["y"])
    dx, dy = heading
    destination = (origin[0]+81*dx, origin[1]+81*dy)
    scout["orderCount"] = 2
    next_order = dict(records[index+1]["data"], id=-1, objectType=4, warp=warp, x=destination[0], y=destination[1])
    records.insert(index+2, dict(type="waypointPosition", data=next_order))
    if mine_type is not None:
        count = next(i for i, r in enumerate(records) if r["type"] == "thing" and "count" in r["data"])
        records[count]["data"]["count"] += 1
        field = dict(id=0, player=1, kind=0, x=origin[0]+40*dx, y=origin[1]+40*dy, mines=10000,
                     playerMask=2, mineType=mine_type, detonateFlag=0, currentPlayerMask=2, turn=0)
        records.insert(count+1, dict(type="thing", data=field))
    write_game(host, work, doc)
    run(host, work, "-s12345", "-g1", "game.hst", expected=1)

    def position(name, turn):
        s = read_game(host, work, name)["segments"][-1]
        assert s["header"]["turn"] == turn
        ships = [r["data"] for r in s["records"] if r["type"] == "fleet" and r["data"]["id"] == 1]
        if not ships:
            return None
        ship, = ships
        assert sum(ship["ships"]) == 1
        return (ship["x"], ship["y"])

    after = position("game.hst", 1)
    assert position("game.m1", 1) == after
    if mine_type is None or friendly or warp <= 3:
        assert after == (origin[0]+warp**2*dx, origin[1]+warp**2*dy), (mine_type, heading, after)
    elif mine_type == 2:
        assert after and after != destination
        distance = (after[0]-origin[0])*dx + (after[1]-origin[1])*dy
        assert 0 <= distance < 81 and after == (origin[0]+distance*dx, origin[1]+distance*dy)
        # The field owner grants passage. Continue the interrupted order from
        # exactly where the first year's host and player files put the ship.
        doc = read_game(host, work, "game.hst")
        owner, = [r["data"] for r in doc["segments"][-1]["records"] if r["type"] == "player" and r["data"]["player"] == 1]
        owner["relations"][0] = 1
        write_game(host, work, doc)
        run(host, work, "-s12345", "-g1", "game.hst", expected=1)
        assert position("game.hst", 2) == position("game.m1", 2) == destination
    else:
        assert after is None, (mine_type, heading, after)


def play(host, work):
    cases = [(None, (1, 0), 9, False), (2, (1, 0), 9, True), (2, (1, 0), 3, False),
             (0, (1, 0), 9, False), (1, (1, 0), 9, False)]
    cases.extend((2, heading, 9, False) for heading in ((1, 0), (-1, 0), (0, 1), (0, -1)))
    for i, case in enumerate(cases):
        scenario = work / str(i)
        scenario.mkdir()
        fly(host, scenario, *case)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="stars-mines-") as tmp:
        play(args.host.resolve(), Path(tmp))
