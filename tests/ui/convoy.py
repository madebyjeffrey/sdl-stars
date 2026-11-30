"""A freighter waits at home while another player splits and redirects its escort."""
import argparse
from contextlib import ExitStack
import json
from pathlib import Path
import shutil
import subprocess
import tempfile

from campaign import select_report_row
from endurance_player import read_save
from exchange import pick_file, stage_player, submit, wait_for_copy
from harness import launch

FIXTURE = Path(__file__).resolve().parents[1] / "scaffold/fixtures/regression/native/oneai1/checkpoints/000"
FREIGHTER, ESCORT = 3, 512


def fleets(records):
    return {r["data"]["id"]: r["data"] for r in records if r["type"] == "fleet"}


def point(fleet):
    return (fleet["x"], fleet["y"])


def arrange_convoy(records):
    freighter = fleets(records)[FREIGHTER]
    home, = [r["data"] for r in records if r["type"] == "planet" and r["data"]["id"] == freighter["planet"]]
    home["minerals"][:3] = [5, 3, 2]
    home["installation"]["mines"] = 0
    escort = fleets(records)[ESCORT]
    escort.update(planet=-1, x=freighter["x"] + 25, y=freighter["y"] + 15)
    escort["ships"][escort["ships"].index(1)] = 2
    index = next(i for i, r in enumerate(records) if r["data"] is escort)
    records[index + 1]["data"].update(id=-1, objectType=4, x=escort["x"], y=escort["y"])


def setup(host, work, arrange):
    for name in ("game.hst", "game.xy"):
        shutil.copyfile(FIXTURE / name, work / name)
    # This stock one-human regression game now has two player-controlled
    # empires. Enable multiplayer order exchange in its universe as well.
    universe = read_save(host, work / "game.xy", work)
    definition, = [r["data"] for r in universe["segments"][0]["records"] if r["type"] == "universe"]
    definition["singlePlayer"] = 0
    edited = work / "opening.json"
    edited.write_text(json.dumps(universe), encoding="utf-8")
    subprocess.run([host, "--convert-save", edited, work / "game.xy", "--save-format=binary"], cwd=work, check=True)
    family = work / "game.hst"
    doc = read_save(host, family, work)
    records = doc["segments"][-1]["records"]
    for r in records:
        if r["type"] == "player":
            p = r["data"]
            p.update(ai=0, passwordHash=0)
            p["relations"][1 - p["player"]] = 1
    arrange(records)
    edited.write_text(json.dumps(doc), encoding="utf-8")
    subprocess.run([host, "--convert-save", edited, family, "--save-format=binary"], cwd=work, check=True)
    generate(host, work, conditional=False)
    (work / ".library").write_text("2\ngame\n1\n1\ngame\n", encoding="utf-8")
    return family


def generate(host, work, conditional=True):
    args = ["-t"] if conditional else []
    result = subprocess.run([host, "-s12345", *args, "-g1", "game.hst"], cwd=work, timeout=30)
    assert result.returncode == 1, result.returncode


def open_turn(app):
    app.click(app.button("Open Game"))
    return app.wait(**{"class": "starsframe"})


def select(app, frame, fid, *, close_report=True):
    app.menu(frame, "&Report", "&Fleets...")
    report = app.wait(**{"class": "starsreport"})
    state = app.view("report")
    select_report_row(app, report, state, state["rows"].index(fid), close_report=close_report)
    assert app.view("route")["fleet"] == fid


def follow(app, frame, xy):
    with app.hold(frame, "Left Shift"):
        app.click(app.wait(**{"class": "starsscan"}), *xy)


def task_picker(app):
    combos = [c for c in app.snapshot() if c["visible"] and c["controlKindName"] == "combobox"]
    task, = [c for c in combos if "Transport" in app.items(c)]
    return task


def transport(app, frame, setting):
    task = task_picker(app)
    app.choose_row(task, frame, app.items(task).index("Transport"))
    pane = app.wait(**{"class": "StarsPlanetPane"})
    app.click(pane, *app.view("transport")["point"], button=3)
    menu = app.wait(**{"class": "StarsCompatPopup"})
    app.menu(menu, setting)
    app.gone(menu)
    return app.view("transport")["actions"]


def play(desktop, host):
    with tempfile.TemporaryDirectory(prefix="stars-convoy-") as tmp, ExitStack() as stack:
        work = Path(tmp)
        family = setup(host, work, arrange_convoy)
        idle = work / "idle"
        idle.mkdir()
        for source in work.glob("game.*"):
            shutil.copyfile(source, idle / source.name)
        apps = [stack.enter_context(launch(desktop, prepare=lambda path, n=n: stage_player(path, family, n)))
                for n in (1, 2)]
        a, b = apps
        fa, fb = [open_turn(app) for app in apps]
        for app, frame in zip(apps, (fa, fb)):
            app.resize(frame, 1250, 850)
        select(a, fa, FREIGHTER)
        assert [action for action, _ in transport(a, fa, "WaitLoad")] == [6, 6, 6, 0, 7]
        a.menu(fa, "&File", "&Save")
        a.menu(fa, "&File", "Return to &Main Screen")
        fa = open_turn(a)
        select(a, fa, FREIGHTER)
        assert a.view("route")["tasks"] == [1]
        assert [action for action, _ in a.view("transport")["actions"]] == [6, 6, 6, 0, 7]
        target, = [o for o in a.scanner()["objects"] if o["kind"] == 2 and o["id"] == ESCORT and o["onScreen"]]
        follow(a, fa, target["client"])
        a.choose_row(task_picker(a), fa, 0)
        planned = a.view("route")
        assert planned["tasks"] == [1, 0] and planned["waypoints"][1] == target["universe"], planned
        shutil.copyfile(submit(a, 1, work), work / "game.x1")
        select(b, fb, ESCORT)
        b.click(b.button("Split All"))
        group = [o for o in b.scanner()["objects"] if o["kind"] == 2 and o["owner"] == 1
                 and o["universe"] == target["universe"]]
        assert len(group) == 2 and ESCORT in {o["id"] for o in group}, group
        select(b, fb, ESCORT)
        objects = b.scanner()["objects"]
        escort = next(o for o in objects if o["kind"] == 2 and o["id"] == ESCORT)
        def distance(o):
            return sum((x-y)**2 for x, y in zip(o["universe"], escort["universe"]))
        destination = min((o for o in objects if o["kind"] == 1 and o["onScreen"] and not o["filtered"]
                           and distance(o) > 225), key=distance)
        follow(b, fb, destination["client"])
        redirected = b.view("route")["waypoints"]
        assert len(redirected) == 2 and redirected[0] != redirected[1], redirected
        shutil.copyfile(submit(b, 2, work), work / "game.x2")
        submitted = read_save(host, work / "game.x1", work)["segments"][-1]
        assert (submitted["header"]["player"], submitted["header"]["turn"], submitted["header"]["submitted"]) == (0, 1, 1)
        targets = [r["data"]["order"] for r in submitted["records"]
                   if r["data"].get("fleet") == FREIGHTER and "order" in r["data"]]
        assert any((o["objectType"], o["id"]) == (2, ESCORT) for o in targets), targets
        generate(host, work)
        shutil.copyfile(work / "sent.x2", idle / "game.x2")
        generate(host, idle, conditional=False)
        home = tuple(planned["waypoints"][0])
        split_id, = {o["id"] for o in group} - {ESCORT}

        def returned(turn):
            segments = [read_save(host, work / name, work)["segments"][-1] for name in ("game.hst", "game.m1", "game.m2")]
            assert all(s["header"]["turn"] == turn for s in segments)
            assert [s["header"]["player"] for s in segments[1:]] == [0, 1]
            main, sender, receiver = (s["records"] for s in segments)
            ship, own = fleets(main)[FREIGHTER], fleets(sender)[FREIGHTER]
            assert (point(own), own["cargo"], own["ships"]) == (point(ship), ship["cargo"], ship["ships"])
            observed = {r["data"]["id"]: r["data"] for r in sender if r["type"] == "observedFleet"}
            for fid in (ESCORT, split_id):
                authoritative, personal = fleets(main)[fid], fleets(receiver)[fid]
                assert point(authoritative) == point(personal) == point(observed[fid])
                assert sum(authoritative["ships"]) == sum(personal["ships"]) == 1
            for n, app in enumerate(apps, 1):
                packet = family.with_suffix(f".m{n}")
                app.click(app.button("Import Game..."))
                pick_file(app, packet)
                local = app.directory.parent / "library/Games/game"
                wait_for_copy(app, local / packet.name, packet)
                assert not (local / f"game.x{n}").exists()
                open_turn(app)
                snapshot = app.scanner()
                assert (snapshot["player"], snapshot["game"], snapshot["turn"]) == (n-1, segments[n]["header"]["gameId"], turn)
            return main, sender

        main, sender = returned(2)
        ship = fleets(main)[FREIGHTER]
        cargo = ship["cargo"][:3]
        assert point(ship) == home and all(amount > 0 for amount in cargo)
        planet_id = ship["planet"]
        def surface(records):
            return next(r["data"]["minerals"][:3] for r in records if r["type"] == "planet" and r["data"]["id"] == planet_id)
        control = read_save(host, idle / "game.hst", idle)["segments"][-1]["records"]
        assert [a-b for a, b in zip(surface(control), surface(main))] == cargo, (surface(control), surface(main), cargo)
        assert point(fleets(main)[ESCORT]) != tuple(target["universe"])
        waiting_at = point(fleets(main)[split_id])
        assert waiting_at == tuple(target["universe"])
        for records in (main, sender):
            index = next(i for i, r in enumerate(records) if r["type"] == "fleet" and r["data"]["id"] == FREIGHTER)
            current, next_stop = (r["data"] for r in records[index+1:index+3])
            assert [v["action"] for v in current["transport"]] == [6, 6, 6, 0, 7]
            assert (next_stop["objectType"], next_stop["id"]) == (2, split_id)

        # Release the hold in the returned turn. The moving original and the
        # detached ship now have different positions, so the arrival is observable.
        fa = a.wait(**{"class": "starsframe"})
        select(a, fa, FREIGHTER)
        assert all(action == 0 for action, quantity in transport(a, fa, "Clear"))
        delivery = work / "second"
        delivery.mkdir()
        for n, app in enumerate(apps, 1):
            shutil.copyfile(submit(app, n, delivery), work / f"game.x{n}")
        generate(host, work)
        main, sender = returned(3)
        ship = fleets(main)[FREIGHTER]
        assert point(ship) == point(fleets(main)[split_id]) == waiting_at
        assert point(ship) != point(fleets(main)[ESCORT]) and ship["cargo"][:3] == cargo


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("desktop", type=Path)
    parser.add_argument("host", type=Path)
    args = parser.parse_args()
    play(args.desktop.resolve(), args.host.resolve())
