"""Rename a played campaign, export it, and continue it from a fresh game library."""
import argparse
from pathlib import Path
import tempfile
from zipfile import ZipFile

from exchange import pick_file
from harness import launch
from scenarios import close_dialog, create_solo


def play(desktop):
    with tempfile.TemporaryDirectory(prefix="stars-campaign-export-") as tmp:
        archive = Path(tmp) / "handoff.zip"
        with launch(desktop, args=("-s12345",)) as app:
            frame = create_solo(app)
            game_id = app.scanner()["game"]
            app.press(frame, "F9")
            app.until(lambda: app.scanner()["turn"] == 1, "turn 1 to open")
            app.press(frame, "F5")
            research = app.wait(dialog=True, text="Research")
            state = app.view("research")
            app.gesture(research, state["up"], state["up"])
            expected = state["budget"] + 1
            assert app.view("research")["budget"] == expected
            close_dialog(app, research, "Done")
            app.menu(frame, "&File", "&Save")
            app.menu(frame, "&File", "Return to &Main Screen")
            title = app.wait(**{"class": "starstitle"})
            games = app.directory.parent / "library/Games"
            original, = games.glob("*/*.m1")
            originals = {s: original.with_suffix(s).read_bytes() for s in (".xy", ".hst", ".m1", ".x1")}
            app.click(app.button("Rename", title))
            rename = app.wait(dialog=True, text="New Game Library Name")
            app.fill(app.wait(parent=rename, controlKindName="edit"), "Voyage Ω")
            close_dialog(app, rename, "Create")
            managed = games / "Voyage Ω/Voyage Ω.m1"
            app.until(managed.is_file, "renamed campaign to be published")
            assert not original.parent.exists()
            for ext, contents in originals.items():
                assert managed.with_suffix(ext).read_bytes() == contents

            app.click(app.button("Export Game...", title))
            prompt = app.wait(dialog=True, text="Export Game")
            close_dialog(app, prompt, "Cancel")
            assert not archive.exists()
            app.click(app.button("Export Game...", title))
            prompt = app.wait(dialog=True, text="Export Game")
            app.click(app.button("&Yes", prompt))
            pick_file(app, archive)
            app.until(archive.is_file, "campaign archive to be published")
            with ZipFile(archive) as exported:
                assert exported.testzip() is None
                for ext, contents in originals.items():
                    member, = [n for n in exported.namelist() if len(Path(n).parts) == 1 and Path(n).suffix == ext]
                    assert exported.read(member) == contents
        with launch(desktop) as app:
            app.click(app.button("Import Game..."))
            pick_file(app, archive)
            naming = app.wait(dialog=True, text="New Game Library Name")
            app.fill(app.wait(parent=naming, controlKindName="edit"), "Restored")
            close_dialog(app, naming, "Create")
            app.click(app.button("Open Game"))
            frame = app.wait(**{"class": "starsframe"})
            scan = app.scanner()
            assert (scan["game"], scan["turn"], scan["player"]) == (game_id, 1, 0)
            app.press(frame, "F5")
            research = app.wait(dialog=True, text="Research")
            assert app.view("research")["budget"] == expected
            close_dialog(app, research, "Done")
            app.press(frame, "F9")
            app.until(lambda: app.scanner()["turn"] == 2, "imported game to generate the next turn")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("desktop", type=Path)
    args = parser.parse_args()
    play(args.desktop.resolve())
