"""Take over two seats in a mature endurance game, submit orders and play the returned year."""
import argparse
from contextlib import ExitStack
import json
import re
from pathlib import Path
import shutil
import subprocess
import tempfile
from zipfile import ZipFile

from exchange import pick_file, stage_player, submit, wait_for_copy
from harness import launch

FIXTURE = Path(__file__).resolve().parents[1] / "scaffold/fixtures/endurance-turn169.zip"
STANCES = ("&Neutral", "&Enemy")


def read_save(host, path, scratch):
    output = scratch / "inspection.json"
    subprocess.run([host, "--convert-save", path, output, "--save-format=json"], cwd=scratch, check=True)
    return json.loads(output.read_bytes())


def make_playable(host, family):
    directory = family.parent
    names = ["game.hst", "game.xy", *(f"game.{ext}{n}" for n in range(1, 17) for ext in ("h", "m"))]
    with ZipFile(FIXTURE) as archive:
        for name in names:
            (directory / name).write_bytes(archive.read(name))
    game_ids = set()
    for path in (family, family.with_suffix(".m1"), family.with_suffix(".m2")):
        doc = read_save(host, path, directory)
        game_ids.add(doc["segments"][-1]["header"]["gameId"])
        for segment in doc["segments"]:
            for rec in segment["records"]:
                if rec["type"] == "player" and rec["data"]["player"] in (0, 1):
                    rec["data"]["ai"] = 0
                    if "passwordHash" in rec["data"]:
                        rec["data"]["passwordHash"] = 0
        edited = directory / "playable.json"
        edited.write_text(json.dumps(doc), encoding="utf-8")
        subprocess.run([host, "--convert-save", edited, path, "--save-format=binary"], cwd=directory, check=True)
    (directory / ".library").write_text("2\ngame\n1\n1\ngame\n", encoding="utf-8")
    game_id, = game_ids
    return game_id


def command_policy(app, frame, seat, returned_budget=None):
    app.press(frame, "F7")
    diplomacy = app.wait(dialog=True, text="Player Relations")
    opponents = app.wait(parent=diplomacy, controlKindName="listbox")
    assert len(app.items(opponents)) == 15 and app.state(opponents)["selected"] == 0
    # For seats one and two, the other human is the first opponent in the list.
    target = app.button(STANCES[seat], diplomacy)
    if returned_budget is None:
        assert app.state(app.button("&Friend", diplomacy))["checked"]
        app.click(target)
    assert app.state(target)["checked"]
    app.click(app.button("Close", diplomacy))
    app.gone(diplomacy)

    app.press(frame, "F5")
    research = app.wait(dialog=True, text="Research")
    state = app.view("research")
    if returned_budget is None:
        direction = "up" if state["budget"] < 100 else "down"
        app.gesture(research, state[direction], state[direction])
        expected = state["budget"] + (1 if direction == "up" else -1)
    else:
        expected = returned_budget
    assert app.view("research")["budget"] == expected
    app.click(app.button("Done", research))
    app.gone(research)
    return expected


def play(desktop, host):
    with tempfile.TemporaryDirectory(prefix="stars-player-campaign-") as tmp, ExitStack() as sessions:
        work = Path(tmp)
        family = work / "game.hst"
        game_id = make_playable(host, family)
        players, budgets = [], []
        opening = family.read_bytes()
        for seat in range(2):
            n = seat + 1
            app = sessions.enter_context(launch(desktop, prepare=lambda path, number=n: stage_player(path, family, number)))
            players.append(app)
            app.click(app.button("Open Game"))
            frame = app.wait(**{"class": "starsframe"})
            snap = app.scanner()
            assert (snap["game"], snap["turn"], snap["player"]) == (game_id, 169, seat)
            budgets.append(command_policy(app, frame, seat))
            candidate = submit(app, n, work)
            shutil.copyfile(candidate, family.with_suffix(f".x{n}"))
            subprocess.run([host, "-v", family.name], cwd=work, check=True, timeout=30)
            report = (work / "game.chk").read_text(encoding="utf-8")
            assert '"Endurance" Year: 2569' in report
            seats = {int(i): status for i, status in re.findall(r' - (\d+): "[^"]+" (turned in|still out)$', report, re.M)}
            expected = {i: "turned in" for i in range(1, 17)}
            if n == 1:
                expected[2] = "still out"
            assert seats == expected, (n, seats)
            if n == 1:
                wait = subprocess.run([host, "-s2089", "-t", "-g1", family.name], cwd=work, timeout=30)
                assert wait.returncode == 0 and family.read_bytes() == opening, "advanced before seat two submitted"
        generated = subprocess.run([host, "-s2089", "-t", "-g1", family.name], cwd=work, timeout=30)
        assert generated.returncode == 1
        main = read_save(host, family, work)["segments"][-1]
        assert (main["header"]["gameId"], main["header"]["turn"]) == (game_id, 170)
        roster = {r["data"]["player"]: r["data"] for r in main["records"] if r["type"] == "player"}
        assert len(roster) == 16 and {i for i, p in roster.items() if not p["ai"]} == {0, 1}
        for seat, app in enumerate(players):
            n = seat + 1
            assert roster[seat]["relations"][1 - seat] == (0, 2)[seat]
            assert roster[seat]["researchPercent"] == budgets[seat]
            incoming = family.with_suffix(f".m{n}")
            app.click(app.button("Import Game..."))
            pick_file(app, incoming)
            local = app.directory.parent / "library/Games/game"
            wait_for_copy(app, local / incoming.name, incoming)
            assert not (local / f"game.x{n}").exists()
            app.click(app.button("Open Game"))
            frame = app.wait(**{"class": "starsframe"})
            snap = app.scanner()
            assert (snap["game"], snap["turn"], snap["player"]) == (game_id, 170, seat)
            command_policy(app, frame, seat, budgets[seat])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("desktop", type=Path)
    parser.add_argument("host", type=Path)
    args = parser.parse_args()
    play(args.desktop.resolve(), args.host.resolve())
