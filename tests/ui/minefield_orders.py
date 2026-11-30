"""Lay two kinds of minefield, then compare detonating the standard field with standing down."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import tempfile

from campaign import submit_search
from convoy import generate, open_turn, select, task_picker
from endurance_player import read_save
from exchange import stage_player, submit
from harness import launch

FIXTURES = Path(__file__).resolve().parents[1] / "scaffold/fixtures"


def new_world(host, world):
    definition = (FIXTURES / "regression/noai.def").read_text().splitlines()
    definition[:2] = ["Minefield patrol", "1 1 1 2089"]
    definition[3:5] = ["2", "race06.r1", "race08.r1"]
    for race in definition[4:6]:
        shutil.copyfile(FIXTURES / "endurance" / race, world / race)
    (world / "game.def").write_bytes(("\r\n".join(definition) + "\r\n").encode("ascii"))
    subprocess.run([host, "-s2089", "-a", "game.def"], cwd=world, check=True)
    family = world / "game.hst"
    for path in (family, world / "game.xy", world / "game.m1"):
        game = read_save(host, path, world)
        for segment in game["segments"]:
            for rec in segment["records"]:
                if rec["type"] == "player" and rec["data"]["player"] == 0:
                    rec["data"].update(ai=0, passwordHash=0)
                elif rec["type"] == "universe":
                    rec["data"]["singlePlayer"] = 0
        edited = world / "opening.json"
        edited.write_text(json.dumps(game), encoding="utf-8")
        subprocess.run([host, "--convert-save", edited, path, "--save-format=binary"], cwd=world, check=True)
    (world / ".library").write_text("2\ngame\n1\n1\ngame\n", encoding="utf-8")
    return family


def receipts(host, world, year):
    def read(name):
        turn = read_save(host, world / name, world)["segments"][-1]
        assert turn["header"]["turn"] == year
        if name == "game.m1":
            assert turn["header"]["player"] == 0
        records = [r["data"] for r in turn["records"] if r["data"].get("player") == 0]
        ships = {s["id"]: (s["x"], s["y"], tuple(s["ships"]), tuple(s["damage"])) for s in records if "ships" in s}
        fields = {s["mineType"]: (s["id"], s["x"], s["y"], s["mines"], s["detonateFlag"])
                  for s in records if "mines" in s and "mineType" in s}
        return ships, fields
    authoritative = read("game.hst")
    assert read("game.m1") == authoritative
    return authoritative


def play(desktop, host, world):
    family = new_world(host, world)
    opening, fields = receipts(host, world, 0)
    assert not fields
    with launch(desktop, prepare=lambda path: stage_player(path, family, 1)) as app:
        frame = open_turn(app)
        app.resize(frame, 1250, 850)
        for fid in (2, 3):  # The Space Demolition starter fleets, Little Hen and Speed Turtle.
            select(app, frame, fid)
            task = task_picker(app)
            app.choose_row(task, frame, app.items(task).index("Lay Mine Field"))
            assert app.view("route")["tasks"] == [6]
        shutil.copyfile(submit(app, 1, world), world / "game.x1")
    generate(host, world, conditional=False)
    ships, fields = receipts(host, world, 1)
    assert ships == opening and set(fields) == {0, 2}
    for kind, fid in ((0, 2), (2, 3)):
        assert fields[kind][1:3] == ships[fid][:2] and fields[kind][3] > 0 and fields[kind][4] == 0

    def detonate(app, frame, standard):
        pane = app.wait(**{"class": "starsmine"})
        app.menu(frame, "&Report", "&Fleets...")
        report = app.wait(**{"class": "starsreport"})
        font_height = app.view("report")["rowHeight"] - 4
        app.close(report)
        objects = app.scanner()["objects"]
        home, = [o for o in objects if o["kind"] == 1 and tuple(o["universe"]) == standard[1:3]]
        app.gone(submit_search(app, frame, home["name"]))
        field, = [o for o in objects if o["kind"] == 8 and o["id"] == standard[0] and o["owner"] == 0]
        app.click(pane, pane["clientRect"][2] - 8, font_height, button=3)
        popup = app.wait(**{"class": "StarsCompatPopup"})
        app.menu(popup, field["name"])
        app.gone(popup)
        button = app.button("Detonate Mine Field Next Year", pane)
        assert not app.state(button)["checked"]
        app.click(button)
        assert app.state(button)["checked"]

    # Play from the same generated fields twice. Only one player issues the detonation.
    for armed in (False, True):
        branch = world / ("armed" if armed else "quiet")
        branch.mkdir()
        for src in (*world.glob("game.*"), world / ".library"):
            shutil.copyfile(src, branch / src.name)
        with launch(desktop, prepare=lambda path: stage_player(path, family, 1)) as app:
            frame = open_turn(app)
            app.resize(frame, 1250, 850)
            if armed:
                detonate(app, frame, fields[0])
            shutil.copyfile(submit(app, 1, branch), branch / "game.x1")
        generate(host, branch, conditional=False)
    quiet_ships, quiet = receipts(host, world / "quiet", 2)
    armed_ships, armed = receipts(host, world / "armed", 2)
    assert quiet_ships == ships and quiet[0][4] == 0 and armed[0][4] == 1
    assert armed[0][:3] == quiet[0][:3] and armed[0][3] < quiet[0][3]
    assert armed[2] == quiet[2]
    assert armed_ships[2] == quiet_ships[2] and armed_ships[3] == quiet_ships[3]
    assert 0 in quiet_ships and 0 not in armed_ships


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("desktop", type=Path)
    parser.add_argument("host", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="stars-mine-orders-") as tmp:
        play(args.desktop.resolve(), args.host.resolve(), Path(tmp))
