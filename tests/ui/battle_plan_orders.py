"""A fleet uses a new plan for one year and reverts to its predecessor after deletion."""
import argparse
from pathlib import Path
import shutil
import tempfile

from convoy import FREIGHTER, fleets, generate, open_turn, select, setup
from endurance_player import read_save
from exchange import stage_player, submit
from harness import launch
from scenarios import close_dialog

NAME = "Survey escort"


def plans(app, frame):
    app.press(frame, "F6")
    return app.wait(dialog=True, text="Battle Plans")


def copy_plan(app, dialog, name):
    app.click(app.button("&Copy", dialog))
    edit = app.wait(dialog=True, text="Rename Battle Plan")
    app.fill(app.wait(parent=edit, controlKindName="edit"), name)
    close_dialog(app, edit, "OK")


def click_last_plan(app, popup):
    left, _, right, bottom = popup["clientRect"]
    app.click(popup, (left + right) // 2, bottom - 5)
    app.gone(popup)


def keyboard_assignment(desktop, host, work):
    opening = work / "opening"
    opening.mkdir()
    setup(host, opening, lambda records: None)
    observed = {}
    for method in ("pointer", "end", "down"):
        world = work / method
        shutil.copytree(opening, world)
        with launch(desktop, prepare=lambda path: stage_player(path, world / "game.hst", 1)) as app:
            frame = open_turn(app)
            if method == "end":
                app.resize(frame, 1250, 850)
            select(app, frame, FREIGHTER, close_report=method != "end")
            combo = app.wait(text="BattleDD")
            labels = app.items(combo)
            initial = app.state(combo)["selected"]
            assert labels[initial] == "Default" and labels[-1] == "Chicken"
            app.click(combo)
            popup = app.wait(**{"class": "StarsComboPopup"})
            if method == "pointer":
                click_last_plan(app, popup)
            else:
                if method == "end":
                    report = app.wait(**{"class": "starsreport"})
                    app.press(combo, "End")
                    app.press(combo, "Escape")
                    app.gone(popup)
                    assert app.wait(**{"class": "starsreport"})["id"] == report["id"]
                    assert app.state(combo)["selected"] == initial
                    app.click(combo)
                    popup = app.wait(**{"class": "StarsComboPopup"})
                    app.press(combo, "End")
                else:
                    for _ in range(len(labels) - initial - 1):
                        app.press(combo, "Down")
                app.press(combo, "Return")
                app.gone(popup)
            shown = labels[app.state(combo)["selected"]]
            shutil.copyfile(submit(app, 1, world), world / "game.x1")
        generate(host, world, conditional=False)
        observed[method] = [shown]
        for name in ("game.hst", "game.m1"):
            segment = read_save(host, world / name, world)["segments"][-1]
            assert segment["header"]["turn"] == 2
            plan_id = fleets(segment["records"])[FREIGHTER]["battlePlan"]
            observed[method].append(labels[plan_id + 1])
    assert all(result == ["Chicken"] * 3 for result in observed.values()), observed


def play(desktop, host, work):
    family = setup(host, work, lambda records: None)
    for turn in (1, 2):
        with launch(desktop, prepare=lambda path: stage_player(path, family, 1)) as app:
            frame = open_turn(app)
            app.resize(frame, 1250, 850)
            select(app, frame, FREIGHTER)
            combo = app.wait(text="BattleDD")
            if turn == 2:
                assert app.items(combo)[app.state(combo)["selected"]] == NAME
            dlg = plans(app, frame)
            selector = app.wait(parent=dlg, controlId="1054")
            if turn == 1:
                originals = app.items(selector)
                copy_plan(app, dlg, NAME)
                assert app.items(selector) == originals + [NAME]
                for control, choice in ((1055, 1), (1056, 2), (1057, 3), (1058, 4)):
                    app.choose_row(app.wait(parent=dlg, controlId=str(control)), dlg, choice)
                dump = app.button("D&ump Cargo", dlg)
                if not app.state(dump)["checked"]:
                    app.click(dump)
                assert app.state(dump)["checked"]
                close_dialog(app, dlg, "Close")
                app.click(combo)
                popup = app.wait(**{"class": "StarsComboPopup"})
                click_last_plan(app, popup)
                labels = app.items(combo)
                assert labels[app.state(combo)["selected"]] == NAME, (labels, app.state(combo))
            else:
                assert app.items(selector)[app.state(selector)["selected"]] == NAME
                for action in ("Cancel", "&OK"):
                    app.click(app.button("&Delete", dlg))
                    warning = app.wait(dialog=True, text="Stars!")
                    close_dialog(app, warning, action)
                    assert (NAME in app.items(selector)) == (action == "Cancel")
                close_dialog(app, dlg, "Close")
            delivery = work / str(turn)
            delivery.mkdir()
            shutil.copyfile(submit(app, 1, delivery), work / "game.x1")
        generate(host, work, conditional=False)
        for name in ("game.hst", "game.m1", "game.m2"):
            packet = read_save(host, work / name, work)["segments"][-1]
            assert packet["header"]["turn"] == turn + 1
            rows = packet["records"]
            active = [r["data"] for r in rows if r["type"] == "battlePlan" and r["data"]["player"] == 0]
            if name == "game.m2":
                assert all(p["name"]["text"] != NAME for p in active)
                continue
            titles = [p["name"]["text"] for p in active]
            assert titles == (originals + [NAME] if turn == 1 else originals)
            assigned = fleets(rows)[FREIGHTER]["battlePlan"]
            assert titles[assigned] == (NAME if turn == 1 else originals[-1])
            if turn == 1:
                rule = active[assigned]
                assert [rule[k] for k in ("primaryTarget", "secondaryTarget", "tactic", "attackPlayer", "dumpCargo")] == [1, 2, 3, 5, 1]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("desktop", type=Path)
    parser.add_argument("host", type=Path)
    parser.add_argument("--keyboard", action="store_true")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="stars-plan-orders-") as tmp:
        scenario = keyboard_assignment if args.keyboard else play
        scenario(args.desktop.resolve(), args.host.resolve(), Path(tmp))
