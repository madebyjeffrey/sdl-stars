"""A player who misses the deadline can import the host's combined turn and rejoin."""
import argparse
from contextlib import ExitStack
from pathlib import Path
import shutil
import tempfile

from convoy import generate, open_turn
from endurance_player import read_save
from exchange import create_host, pick_file, stage_player, submit
from harness import launch


def play(desktop, host, work):
    with ExitStack() as stack:
        lobby = stack.enter_context(launch(desktop, args=("-s12345",)))
        family = create_host(lobby)
        players = [stack.enter_context(launch(desktop, prepare=lambda path, n=n: stage_player(path, family, n)))
                   for n in (1, 2)]
        for src in family.parent.glob(family.stem + ".*"):
            if src.is_file():
                shutil.copyfile(src, work / ("game" + src.suffix))
        for seat, app in enumerate(players, 1):
            frame = open_turn(app)
            state = app.scanner()
            assert (state["player"], state["turn"]) == (seat - 1, 0)
            if seat == 1:
                game_id = state["game"]
                shutil.copyfile(submit(app, seat, work), work / "game.x1")
            else:
                assert state["game"] == game_id and not (work / "game.x2").exists()
                app.menu(frame, "&File", "Return to &Main Screen")
        generate(host, work, conditional=False)
        for seat, app in enumerate(players, 1):
            packet = work / f"game.m{seat}"
            segments = read_save(host, packet, work)["segments"]
            assert all((s["header"]["gameId"], s["header"]["player"]) == (game_id, seat-1) for s in segments)
            years = [s["header"]["turn"] for s in segments]
            assert years == ([1] if seat == 1 else [0, 1]), (seat, years)
            app.click(app.button("Import Game..."))
            pick_file(app, packet)
            local = app.directory.parent / "library/Games" / family.stem / family.with_suffix(f".m{seat}").name
            contents = packet.read_bytes()
            def published():
                if local.read_bytes() == contents:
                    return True
                alerts = [w["text"] for w in app.snapshot() if w["visible"] and w["dialog"]]
                assert not alerts, f"Seat {seat} could not import native turns {years}. Dialogs: {alerts}"
                return False
            app.until(published, f"seat {seat} to receive native turns {years}")
            if len(years) > 1:
                app.click(app.button("Open Game"))
                # Opening a combined turn reports how many years were read.
                notice = app.wait(dialog=True, text="Stars!")
                app.click(app.button("&OK", notice))
                app.wait(**{"class": "starsframe"})
            else:
                open_turn(app)
            result = app.scanner()
            assert (result["game"], result["player"], result["turn"]) == (game_id, seat-1, 1)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("desktop", type=Path)
    parser.add_argument("host", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="stars-missed-turn-") as tmp:
        play(args.desktop.resolve(), args.host.resolve(), Path(tmp))
