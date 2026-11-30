"""Resolve a conflicting player turn between independent copies of a played game."""
import argparse
from pathlib import Path
import shutil

from exchange import pick_file
from harness import launch
from scenarios import close_dialog, create_solo


def choose(app, window, listing, name):
    labels = app.items(listing)
    i, = [i for i, label in enumerate(labels) if label == name or label.startswith(name + " ")]
    app.click(listing, 6, 6)
    app.press(window, "Home")
    for _ in range(i):
        app.press(window, "Down")
    assert app.state(listing)["selected"] == i, (name, labels)


def restore(app):
    frame = create_solo(app)
    opening = app.scanner()
    games = app.directory.parent / "library/Games"
    original, = games.glob("*/*.m1")
    older = app.directory.parent / "delivery" / "game.m1"
    older.parent.mkdir()
    shutil.copyfile(original, older)
    app.press(frame, "F9")
    app.until(lambda: app.scanner()["turn"] == 1, "second player turn")
    app.press(frame, "F5")
    research = app.wait(dialog=True, text="Research")
    state = app.view("research")
    app.gesture(research, state["up"], state["up"])
    budget = app.view("research")["budget"]
    assert budget == state["budget"] + 1
    close_dialog(app, research, "Done")
    app.menu(frame, "&File", "&Save")
    app.menu(frame, "&File", "Return to &Main Screen")
    title = app.wait(**{"class": "starstitle"})
    newer, orders = original.read_bytes(), original.with_suffix(".x1").read_bytes()
    assert newer != older.read_bytes()

    def named_copy(dialog, name):
        app.fill(app.wait(parent=dialog, controlKindName="edit"), name)
        close_dialog(app, dialog, "Create")

    app.click(app.button("Duplicate", title))
    named_copy(app.wait(dialog=True, text="New Game Library Name"), "Working")
    working = games / "Working/Working.m1"
    app.until(working.is_file, "duplicate game files")
    assert working.read_bytes() == newer and working.with_suffix(".x1").read_bytes() == orders

    def import_old():
        app.click(app.button("Import Game...", title))
        pick_file(app, older)
        target = app.wait(dialog=True, text="Choose Game to Update")
        choose(app, target, app.wait(parent=target, controlKindName="listbox"), "Working")
        close_dialog(app, target, "Update")
        return app.wait(dialog=True, text="Conflicting Player Turn")

    close_dialog(app, import_old(), "Cancel")
    assert working.read_bytes() == newer and working.with_suffix(".x1").read_bytes() == orders
    close_dialog(app, import_old(), "Import as Separate Copy")
    named_copy(app.wait(dialog=True, text="New Game Library Name"), "Earlier")
    earlier = games / "Earlier/Earlier.m1"
    app.until(earlier.is_file, "separate player turn")
    assert earlier.read_bytes() == older.read_bytes()
    assert working.read_bytes() == newer and working.with_suffix(".x1").read_bytes() == orders
    close_dialog(app, import_old(), "Replace")
    app.until(lambda: working.read_bytes() == older.read_bytes(), "replacement to be published")
    backups = [p for p in working.parent.rglob("*.m1") if p != working and p.read_bytes() == newer]
    assert len(backups) == 1 and backups[0].with_suffix(".x1").read_bytes() == orders, backups
    assert original.read_bytes() == newer and original.with_suffix(".x1").read_bytes() == orders
    lists = [w for w in app.snapshot() if w["visible"] and w["controlKindName"] == "listbox"]
    listing, = [w for w in lists if any("Working" in s for s in app.items(w))]
    for name, year in (("Earlier", 0), ("Working", 0), (original.stem, 1)):
        choose(app, title, listing, name)
        app.click(app.button("Open Game", title))
        frame = app.wait(**{"class": "starsframe"})
        snap = app.scanner()
        assert (snap["game"], snap["player"], snap["turn"]) == (opening["game"], 0, year)
        app.press(frame, "F5")
        research = app.wait(dialog=True, text="Research")
        expected = budget if year == 1 else state["budget"]
        assert app.view("research")["budget"] == expected, (name, year, app.view("research")["budget"], expected)
        close_dialog(app, research, "Done")
        app.menu(frame, "&File", "Return to &Main Screen")
        title = app.wait(**{"class": "starstitle"})
        listing, = [w for w in app.snapshot() if w["visible"] and w["controlKindName"] == "listbox"
                    and any("Working" in s for s in app.items(w))]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("desktop", type=Path)
    args = parser.parse_args()
    with launch(args.desktop.resolve(), args=("-s12345",)) as app:
        restore(app)
