"""Select a scrap field beside a stationary scout and bring the recovered minerals aboard."""
import argparse
from pathlib import Path
import shutil
import tempfile

from convoy import FREIGHTER, fleets, follow, generate, open_turn, point, select, setup, transport
from endurance_player import read_save
from exchange import stage_player, submit
from harness import launch
from waypoint_target import target

DONOR, MARKER = 2, 1


def arrange(rows):
    ships = fleets(rows)
    x, y = point(ships[FREIGHTER])
    for fid in (DONOR, MARKER):
        ship = ships[fid]
        ship.update(x=x + 14, y=y + 12, planet=-1)
        i = next(i for i, row in enumerate(rows) if row["data"] is ship)
        order = rows[i + 1]
        order["type"] = "waypoint"
        order["data"].update(x=ship["x"], y=ship["y"], objectType=4, id=-1,
                             task=5 if fid == DONOR else 0, reservedTaskWords=[0] * 5)
    ships[DONOR]["cargo"][:3] = [8, 8, 8]


def play(desktop, host, world):
    def packet(name, turn):
        segment = read_save(host, world / name, world)["segments"][-1]
        assert segment["header"]["turn"] == turn
        return segment["records"]

    family = setup(host, world, arrange)
    rows = packet("game.m1", 1)
    field, = [r["data"] for r in rows if r["type"] == "thing" and r["data"].get("kind") == 1
              and r["data"]["warp"] == 0]
    cargo = field["minerals"]
    assert min(cargo) > 0 and DONOR not in fleets(rows)
    coords = (field["x"], field["y"])
    idle = world / "idle"
    idle.mkdir()
    for name in ("game.hst", "game.xy"):
        shutil.copyfile(world / name, idle / name)
    generate(host, idle, conditional=False)
    idle_rows = read_save(host, idle / "game.hst", idle)["segments"][-1]["records"]
    residual, = [r["data"]["minerals"] for r in idle_rows if r["type"] == "thing"
                 and r["data"].get("kind") == 1 and (r["data"]["x"], r["data"]["y"]) == coords]
    # The year’s decay occurs before the hauler reaches the salvage.
    assert all(0 < after < before for before, after in zip(cargo, residual))
    full_id = (field["kind"] << 13) | (field["player"] << 9) | field["id"]
    with launch(desktop, prepare=lambda path: stage_player(path, family, 1)) as app:
        frame = open_turn(app)
        app.resize(frame, 1250, 850)
        select(app, frame, FREIGHTER)
        objects = [o for o in app.scanner()["objects"] if tuple(o["universe"]) == coords]
        marker, = [o for o in objects if o["kind"] == 2 and o["id"] == MARKER]
        wreck, = [o for o in objects if o["kind"] == 8]
        follow(app, frame, marker["client"])
        pane = app.wait(**{"class": "StarsPlanetPane"})
        target(app, pane, marker["name"], [2, MARKER])
        target(app, pane, wreck["name"], [8, full_id])
        actions = transport(app, frame, "QuikLoad")
        assert [a for a, _ in actions][:3] == [1] * 3
        shutil.copyfile(submit(app, 1, world), world / "game.x1")
    records = packet("game.x1", 1)
    orders = [r["data"]["order"] for r in records if r["data"].get("fleet") == FREIGHTER
              and r["data"].get("waypoint") == 1 and "order" in r["data"]]
    assert (orders[-1]["objectType"], orders[-1]["id"], orders[-1]["task"]) == (8, full_id, 1)
    generate(host, world, conditional=False)
    for name in ("game.hst", "game.m1"):
        rows = packet(name, 2)
        hauler = fleets(rows)[FREIGHTER]
        assert point(hauler) == coords and hauler["cargo"][:3] == residual, (hauler, residual)
        assert all(r["data"]["minerals"] == [0] * 3 for r in rows if r["type"] == "thing"
                   and r["data"].get("kind") == 1 and (r["data"]["x"], r["data"]["y"]) == coords)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("desktop", type=Path)
    parser.add_argument("host", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="stars-salvage-pickup-") as tmp:
        play(args.desktop.resolve(), args.host.resolve(), Path(tmp))
