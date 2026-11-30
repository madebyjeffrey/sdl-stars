"""Compare SDL and CLI generation from identical worlds with non-default game options."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

from regression import compare_saves
from utf8_fixtures import copy_utf8_fixture


# Columns on line three of the universe definition, in disk schema order.
FLAGS = ("extraFuel", "slowTechnology", "accelerated", "noRandomEvents", "alliedAis", "publicScores", "clumping")
WORLDS = {
    "accelerated": (7109, "0 2 0", (1, 0, 1, 1, 0, 0, 0)),
    "alliances": (173, "1 1 2", (0, 1, 0, 0, 1, 1, 1)),
    "dense": (32117, "1 3 3", (1, 1, 1, 0, 1, 0, 1)),
    "contested": (953, "0 3 0", (1, 0, 1, 0, 0, 1, 0)),
    "frontier": (17939, "1 0 3", (0, 1, 0, 0, 0, 1, 1)),
    "league": (2089, "1 3 1", (0, 0, 1, 0, 0, 1, 0)),
}
CAMPAIGN_CHECKPOINTS = (1, 40, 80, 120, 160, 200)


def execute(executable, directory, *args, expected=0, timeout=90):
    result = subprocess.run([executable, *args], cwd=directory, capture_output=True, timeout=timeout,
                            env=dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy",
                                     STARS_SDL_RENDERER="software"))
    assert result.returncode == expected, (args, directory, result.returncode, result.stderr[-1500:])


def segments(host, source, work):
    output = work / "inspect.json"
    execute(host, work, "--convert-save", source, output, "--save-format=json")
    value = json.loads(output.read_text(encoding="utf-8"))
    return value["segments"]


def compare_world(host, desktop, cli, work, case):
    seed, geometry, flags = WORLDS[case]
    fixture = Path(__file__).resolve().parent / "fixtures"
    original = work / "start"
    original.mkdir()
    copy_utf8_fixture(fixture / "newgame/tiny/humanoid.r1", original / "human.r1")
    lines = (fixture / "regression/smallai6.def").read_text().splitlines()
    lines[:3] = [case, f"{geometry} {seed}", " ".join(map(str, flags))]
    campaign = case in ("contested", "frontier", "league")
    seats = 16 if case == "league" else 7
    if campaign:
        # Keep a human observer and put the six AI personalities on different skill levels.
        lines[3] = str(seats)
        lines[5:11] = [f"#{1 + (i - 1) % 6} {1 + i % 4}" for i in range(1, seats)]
    if case == "league":
        # All victory rules are active from the earliest supported evaluation year.
        lines[-9:-1] = ["1 20", "1 8 2", "1 1000", "1 20", "1 10", "1 10", "1 30", "1 30"]
    (original / "game.def").write_bytes(("\r\n".join(lines) + "\r\n").encode("ascii"))
    execute(host, original, f"-s{seed}", "-a", "game.def")
    documentation = segments(host, original / "game.xy", work)[0]
    universe = next(r["data"] for r in documentation["records"] if r["type"] == "universe")
    assert tuple(universe[k] for k in FLAGS) == flags
    assert universe["name"] == case and universe["playerCount"] == seats
    assert universe["planetCount"] == len(documentation["stars"])
    assert tuple(universe[k] for k in ("size", "density", "startDistance")) == tuple(map(int, geometry.split()))
    if case == "league":
        assert all(v & 128 for v in universe["victoryConditions"][:8])
    game_id = documentation["header"]["gameId"]
    clients = [(host, work / "host"), (desktop, work / "desktop")]
    for _, directory in clients:
        shutil.copytree(original, directory)
    last = 0
    for turn in CAMPAIGN_CHECKPOINTS if campaign else (1, 10, 40):
        for executable, directory in clients:
            execute(executable, directory, f"-s{seed}", f"-g{turn-last}", "game.hst", expected=1, timeout=300)
        left, right = clients[0][1], clients[1][1]
        results = compare_saves(cli, (left, right), {"scenario": case, "turn": turn})
        for result in results:
            assert result.get("match"), result
        warnings = sum(bool(result.get("warning")) for result in results)
        print(f"{case} turn {turn}: {len(results)} matching files ({warnings} unused-storage warnings)", flush=True)
        for directory in (left, right):
            # Every player receives a turn. AI players also maintain their own histories.
            for player in range(2, universe["playerCount"] + 1):
                assert (directory / f"game.h{player}").is_file(), (directory, player)
            paths = [directory / "game.hst", *(directory / f"game.m{i}" for i in range(1, universe["playerCount"] + 1))]
            for path in paths:
                # Unsubmitted human turns can contain earlier years as appended segments.
                header = segments(host, path, work)[-1]["header"]
                assert (header["gameId"], header["turn"]) == (game_id, turn), (case, path, header)
                if path.suffix.startswith(".m"):
                    assert header["player"] == int(path.suffix[2:]) - 1, path
        last = turn


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", type=Path)
    parser.add_argument("desktop", type=Path)
    parser.add_argument("cli", type=Path)
    parser.add_argument("case", choices=WORLDS)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="stars-turns-") as directory:
        compare_world(args.host.resolve(), args.desktop.resolve(), args.cli.resolve(), Path(directory), args.case)
