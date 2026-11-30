"""Play two revisions of a race design and exchange the newer design with another installation."""
import argparse
from pathlib import Path
import tempfile
from exchange import pick_file
from harness import launch
from scenarios import close_dialog, open_dialog, play_library_race


def create_race(app):
    page = open_dialog(app, "New", "Custom Race Wizard - Step 1 of 6")
    original = app.view("race")
    close_dialog(app, page, "&Finish")
    source, = (app.directory.parent / "library").rglob("*.r1")
    return source, original


def edit_research(app):
    page = open_dialog(app, "Edit", "Custom Race Wizard - Step 1 of 6")
    for step in range(2, 7):
        page = open_dialog(app, "&Next >", f"Custom Race Wizard - Step {step} of 6", page)
    # Change the energy research cost from the opening design.
    item = app.wait(parent=page, controlId="271")
    if app.state(item)["checked"]:
        item = app.wait(parent=page, controlId="273")
    app.click(item)
    updated = app.view("race")
    app.click(app.button("&Finish", page))
    return updated, app.wait(dialog=True, text="Save Race Design")


def play(desktop):
    with tempfile.TemporaryDirectory(prefix="stars-race-exchange-") as tmp:
        transfer = Path(tmp) / "race.r2"
        with launch(desktop, args=("-s12345",)) as app:
            source, original = create_race(app)
            saved = source.read_bytes()
            updated, decision = edit_research(app)
            assert updated["stats"] != original["stats"]
            close_dialog(app, decision, "Cancel")
            assert source.read_bytes() == saved and not source.with_suffix(".r2").exists()
            page = app.wait(dialog=True, text="Custom Race Wizard - Step 1 of 6")
            assert app.view("race")["stats"] == updated["stats"]
            decision = open_dialog(app, "&Finish", "Save Race Design", page)
            close_dialog(app, decision, "Save New Version")
            revision = source.with_suffix(".r2")
            app.until(revision.is_file, "second race version")
            assert source.read_bytes() == saved and revision.read_bytes() != saved
            frame = play_library_race(app, source, original)
            app.menu(frame, "&File", "Return to &Main Screen")
            app.wait(**{"class": "starstitle"})
            listing, = [w for w in app.snapshot() if w["visible"] and w["controlKindName"] == "listbox"
                        and revision.name in app.items(w)]
            idx = app.items(listing).index(revision.name)
            app.click(listing, 5, 5)
            app.press(listing, "Home")
            for _ in range(idx):
                app.press(listing, "Down")
            assert app.state(listing)["selected"] == idx
            app.click(app.button("Export"))
            pick_file(app, transfer)
            app.until(transfer.is_file, "exported race design")
            assert transfer.read_bytes() == revision.read_bytes()
        with launch(desktop, args=("-s12456",)) as app:
            app.click(app.button("Import..."))
            pick_file(app, transfer)
            naming = app.wait(dialog=True, text="New Game Library Name")
            field = app.wait(parent=naming, controlKindName="edit")
            app.fill(field, "Visitors.r1")
            close_dialog(app, naming, "Create")
            root = app.directory.parent / "library"
            imported = app.until(lambda: next(root.rglob("Visitors.r1"), None), "imported race design")
            assert imported.read_bytes() == transfer.read_bytes()
            page = app.wait(dialog=True, text="Custom Race Wizard - Step 1 of 6")
            assert app.view("race")["stats"] == updated["stats"]
            close_dialog(app, page, "&Finish")
            play_library_race(app, imported, updated)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("desktop", type=Path)
    args = parser.parse_args()
    play(args.desktop.resolve())
