"""Choose a fixed rendezvous or a particular moving ally at the same map point."""
import argparse
from contextlib import ExitStack
from pathlib import Path
import shutil
import tempfile

from convoy import ESCORT, FREIGHTER, fleets, follow, generate, open_turn, point, select, setup
from endurance_player import read_save
from exchange import stage_player, submit
from harness import launch


def rendezvous(records):
    ships = fleets(records)
    x, y = point(ships[FREIGHTER])
    for fid in (ESCORT, ESCORT + 1):
        fleet = ships[fid]
        fleet.update(x=x + 24, y=y + 15, planet=-1)
        i = next(i for i, r in enumerate(records) if r["data"] is fleet)
        records[i + 1]["data"].update(id=-1, objectType=4, x=fleet["x"], y=fleet["y"])


def target(app, pane, caption, expected):
    app.click(pane, *app.view("waypoint-editor")["diamond"], button=3)
    menu = app.wait(**{"class": "StarsCompatPopup"})
    app.menu(menu, caption)
    app.gone(menu)
    assert app.view("waypoint-editor")["target"] == expected


def play(desktop, host, work, moving):
    family = setup(host, work, rendezvous)
    with ExitStack() as stack:
        a, b = [stack.enter_context(launch(desktop, prepare=lambda p, n=n: stage_player(p, family, n)))
                for n in (1, 2)]
        fa, fb = open_turn(a), open_turn(b)
        for app, frame in ((a, fa), (b, fb)):
            app.resize(frame, 1250, 850)
        select(a, fa, FREIGHTER)
        objects = a.scanner()["objects"]
        grouped = {o["id"]: o for o in objects if o["kind"] == 2 and o["id"] in (ESCORT, ESCORT + 1)}
        anchor = grouped[ESCORT]["universe"]
        assert grouped[ESCORT + 1]["universe"] == anchor
        follow(a, fa, grouped[ESCORT]["client"])
        editor = a.view("waypoint-editor")
        assert editor["index"] == 1
        pane = a.wait(**{"class": "StarsPlanetPane"})
        # Probe both endpoint warp choices, then set a speed that reaches this short route.
        left, top, right, bottom = editor["speedGauge"]
        y = (top + bottom) // 2
        for x, warp in ((left, 0), (right - 1, 11), (left + (right - left - 2) * 8 // 11, 8)):
            a.gesture(pane, (x, y), (x, y))
            assert a.view("waypoint-editor")["warp"] == warp
        for fid in (ESCORT, ESCORT + 1):
            target(a, pane, grouped[fid]["name"], [2, fid])
        target(a, pane, "Deep Space", [4, -1])
        if moving:
            target(a, pane, grouped[ESCORT + 1]["name"], [2, ESCORT + 1])
        wanted = [2, ESCORT + 1] if moving else [4, -1]
        orders_file = submit(a, 1, work)
        shutil.copyfile(orders_file, work / "game.x1")

        select(b, fb, ESCORT + 1)
        candidates = [o for o in b.scanner()["objects"] if o["kind"] == 1 and o["onScreen"] and not o["filtered"]]
        destination = min(candidates, key=lambda o: sum((v - w) ** 2 for v, w in zip(o["universe"], anchor)))
        follow(b, fb, destination["client"])
        shutil.copyfile(submit(b, 2, work), work / "game.x2")
        orders = read_save(host, orders_file, work)["segments"][-1]
        assert (orders["header"]["player"], orders["header"]["turn"], orders["header"]["submitted"]) == (0, 1, 1)
        recorded = [r["data"]["order"] for r in orders["records"] if r["data"].get("fleet") == FREIGHTER
                    and r["data"].get("waypoint") == 1 and "order" in r["data"]]
        assert recorded and [recorded[-1]["objectType"], recorded[-1]["id"]] == wanted, (wanted, recorded)
        assert recorded[-1]["warp"] == 8
        generate(host, work)
        def received(name):
            s = read_save(host, work / name, work)["segments"][-1]
            assert s["header"]["turn"] == 2
            return fleets(s["records"])
        world, first, second = (received(name) for name in ("game.hst", "game.m1", "game.m2"))
        arrived = point(world[FREIGHTER])
        assert point(first[FREIGHTER]) == arrived
        stayed, moved = (point(world[fid]) for fid in (ESCORT, ESCORT + 1))
        assert (stayed, moved) == (point(second[ESCORT]), point(second[ESCORT + 1]))
        assert stayed == tuple(anchor) and moved != stayed
        assert arrived == (moved if moving else stayed), (arrived, stayed, moved)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("desktop", type=Path)
    parser.add_argument("host", type=Path)
    parser.add_argument("destination", choices=("fixed", "moving"))
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="stars-rendezvous-") as tmp:
        play(args.desktop.resolve(), args.host.resolve(), Path(tmp), args.destination == "moving")
