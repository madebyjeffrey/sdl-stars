"""Play a 16-race, 2,000-turn game through the CLI and SDL hosts and compare their saves."""
import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import shutil
import tempfile
from typing import NamedTuple
from zipfile import ZipFile

from regression import SAVE_NAME, compare_saves, digest
from turn_workflows import execute, segments

FIXTURES = Path(__file__).resolve().parent / "fixtures/endurance"
SEED = 2089
# Include both sides of the 10-bit boundary and the final consecutive generations.
CHECKPOINTS = (1, 25, 100, 250, 500, 750, 1000, 1023, 1024, 1025, 1250, 1500, 1750, 1999, 2000)
SEATS = range(16)


def records(segment, kind):
    return [r["data"] for r in segment["records"] if r["type"] == kind]


class Race(NamedTuple):
    name: str
    computer: int
    controller: int
    difficulty: int
    attributes: tuple
    growth: int
    traits: int


def identity(player):
    return Race(player["name"]["text"], player["ai"], player["aiType"], player["aiLevel"],
                tuple(player["attributes"]), player["growth"], player["traits"])


def describe_roster(roster):
    traits = ("Hyper-Expansion", "Super Stealth", "War Monger", "Claim Adjuster", "Inner-Strength",
              "Space Demolition", "Packet Physics", "Interstellar Traveler", "Alternate Reality", "Jack of All Trades")
    controllers = {0: "Robotoid", 1: "Turin Drone", 2: "Automitron", 3: "Rototill", 4: "Cybertron",
                   5: "Macinti", 7: "Housekeeping"}
    levels = ("Easy", "Standard", "Tough", "Expert")
    return [{"seat": i + 1, "name": race.name, "primary_trait": traits[race.attributes[14]],
             "growth_percent": race.growth, "controller": controllers[race.controller],
             "difficulty": levels[race.difficulty]} for i, race in sorted(roster.items())]


def inspect_world(host, directory, scratch, game_id, turn, roster):
    main = segments(host, directory / "game.hst", scratch)[-1]
    header = main["header"]
    assert (header["gameId"], header["turn"], header["fileType"]) == (game_id, turn, 2), header
    players = {p["player"]: p for p in records(main, "player")}
    assert set(players) == set(SEATS)
    assert {i: identity(p) for i, p in players.items()} == roster, (directory, turn)
    planets = records(main, "planet")
    owners = Counter(p["player"] for p in planets)
    fleets = records(main, "fleet")
    assert set(owners) <= {-1, *SEATS}
    assert all(f["player"] in SEATS for f in fleets)
    alive = [i for i in SEATS if not players[i]["dead"]]
    if turn == 0:
        assert len(alive) == 16
        homes = {p["id"]: p["player"] for p in planets if p["homeworld"]}
        assert all(homes[players[i]["homeworld"]] == i for i in SEATS)
    standings = None
    battle_reports = 0
    for i in SEATS:
        packet = segments(host, directory / f"game.m{i+1}", scratch)[-1]
        h = packet["header"]
        assert (h["gameId"], h["player"], h["fileType"]) == (game_id, i, 3), (directory, turn, h)
        assert h["turn"] == turn or (players[i]["dead"] and 0 < h["turn"] <= turn), (directory, turn, h)
        own, = [p for p in records(packet, "player") if p["player"] == i]
        assert identity(own) == roster[i], (directory, turn, i)
        if h["turn"] == turn:
            battle_reports += len(records(packet, "battle"))
        # Public scores open after twenty turns. Every current, living seat should
        # receive the same scores and winner flags, including eliminated opponents.
        if turn >= 20 and i in alive:
            board = {r["player"]: (r["score"], r["winner"], r["resources"]) for r in records(packet, "score") if not r["history"]}
            assert board.keys() == set(SEATS), (directory, turn, i, board)
            if standings is None:
                standings = board
            assert board == standings, (directory, turn, i, board, standings)
        if turn:
            h = segments(host, directory / f"game.h{i+1}", scratch)[-1]["header"]
            assert (h["gameId"], h["player"], h["fileType"]) == (game_id, i, 4), (directory, turn, h)
            if i in alive:
                assert h["submitted"], (directory, turn, i, h)
            # The AI submitted orders for the year preceding this delivery.
            assert h["turn"] == turn - 1 or (players[i]["dead"] and 0 <= h["turn"] < turn), (directory, turn, h)
    return {"colonies_per_seat": [owners[i] for i in SEATS],
            "research_spending_per_seat": [players[i]["lastYearResources"] for i in SEATS],
            "annual_resources_per_seat": [standings[i][2] for i in SEATS] if standings else None,
            "technology_per_seat": [sum(players[i]["technology"]) for i in SEATS],
            "winners": [i + 1 for i, (_, won, _) in sorted((standings or {}).items()) if won],
            "battle_reports": battle_reports, "living_seats": [i + 1 for i in alive], "owned_planets": sum(owners[i] for i in SEATS),
            "fleets": len(fleets), "technology_levels": sum(sum(p["technology"]) for p in players.values())}


def set_opening_treaties(host, original, scratch):
    # The AI-alliance option influences target choice. Diplomatic stances
    # start neutral, so record each seat's mutual Friend declarations too.
    source = scratch / "treaties.json"
    binary = scratch / "treaties.bin"
    for name in ("game.hst", *(f"game.m{i+1}" for i in SEATS)):
        path = original / name
        execute(host, scratch, "--convert-save", path, source, "--save-format=json")
        document = json.loads(source.read_bytes())
        for player in records(document["segments"][-1], "player"):
            if "relations" in player:
                player["relations"] = [int(other != player["player"]) for other in SEATS]
                player["relationCount"] = len(SEATS)
        source.write_text(json.dumps(document), encoding="utf-8")
        execute(host, scratch, "--convert-save", source, binary, "--save-format=binary")
        binary.replace(path)


def compare_families(cli, directories, turn, diagnostics=None):
    expected = {"game.xy", "game.hst", *(f"game.{ext}{i+1}" for ext in ("m", "h") for i in SEATS)}
    rows = compare_saves(cli, directories, {"scenario": "endurance", "turn": turn})
    actual = {r["file"] for r in rows}
    # All seats are computerized. Submitted orders should have been consumed.
    assert actual == expected, (turn, "missing", sorted(expected - actual), "unexpected", sorted(actual - expected))
    mismatches = [r for r in rows if not r.get("match")]
    result = {"matching_files": len(rows) - len(mismatches),
              "unused_storage_warnings": sum(bool(r.get("warning")) for r in rows)}
    if mismatches:
        first = mismatches[0]
        detail = first.get("detail") or first.get("error", "")
        summary = {"file": first["file"], "detail": detail.splitlines()[:6]}
        if diagnostics is None:
            raise AssertionError((turn, summary))
        result.update(mismatched_files=[r["file"] for r in mismatches], first_difference=summary)
        path = diagnostics / "first-difference.txt"
        if not path.exists():
            path.write_text(f"Turn {turn}, {first['file']}\n{detail}", encoding="utf-8")
    return result


def keep_checkpoint(source, work, turn, suffix=""):
    snapshot = work / "checkpoints" / f"{turn:04}{suffix}"
    snapshot.mkdir(parents=True)
    for path in source.iterdir():
        if SAVE_NAME.fullmatch(path.name):
            shutil.copyfile(path, snapshot / path.name)


def reopen_on_other_host(host, desktop, cli, work, game_id, roster):
    # A crossed save must match a continuation from those same bytes on its
    # original host, even when the two campaigns have already diverged.
    turn = CHECKPOINTS[-1] + 1
    origins = {}
    for origin in ("host", "desktop"):
        directories = []
        for binary, name in ((host, "host"), (desktop, "desktop")):
            directory = work / f"{origin}-to-{name}"
            shutil.copytree(work / origin, directory)
            execute(binary, directory, f"-s{SEED}", "-g1", "game.hst", expected=1)
            directories.append(directory)
        comparison = compare_families(cli, directories, turn, work)
        states = [inspect_world(host, directory, work / "inspection", game_id, turn, roster) for directory in directories]
        origins[origin] = dict(**comparison, **states[0])
        if states[0] != states[1]:
            origins[origin]["desktop_state"] = states[1]
    return {"turn": turn, "origins": origins}


def play(host, desktop, cli, work, mode, easy_packets=False, through=2000):
    original = work / "start"
    shutil.copytree(FIXTURES, original)
    definition = original / "game.def"
    lines = definition.read_text(encoding="ascii").splitlines()
    with_treaties = mode != "competitive"
    if with_treaties:
        # Use the same roster, starting map and victory rules; make the AIs
        # allies and turn random events off for the full-roster control.
        lines[2] = "0 0 1 1 1 1 0"
        if easy_packets or mode == "stewardship":
            lines[lines.index("race07.r1")] = "packet-easy.r1"
        definition.write_text("\n".join(lines) + "\n", encoding="ascii")
    inspection = work / "inspection"
    inspection.mkdir()
    roster = {}
    for i, filename in enumerate(lines[4:4 + len(SEATS)]):
        race = segments(host, original / filename, inspection)[0]
        player, = records(race, "player")
        roster[i] = identity(player)
    assert len({r.name for r in roster.values()}) == 16
    assert len({(r.attributes, r.growth, r.traits) for r in roster.values()}) == 16
    assert all(r.computer == 1 for r in roster.values())
    assert {r.controller for r in roster.values()} == set(range(6))
    assert {r.difficulty for r in roster.values()} == set(range(4))
    assert {r.attributes[14] for r in roster.values()} == set(range(10))
    execute(host, original, f"-s{SEED}", "-a", "game.def")
    xy = segments(host, original / "game.xy", inspection)[0]
    universe, = records(xy, "universe")
    assert universe["name"] == "Endurance" and universe["playerCount"] == 16
    assert universe["planetCount"] == len(xy["stars"]) == 128
    assert universe["publicScores"]
    assert bool(universe["alliedAis"]) == bool(universe["noRandomEvents"]) == with_treaties
    assert all(v & 128 for v in universe["victoryConditions"][:8])
    game_id = xy["header"]["gameId"]
    if with_treaties:
        set_opening_treaties(host, original, inspection)
        players = records(segments(host, original / "game.hst", inspection)[0], "player")
        assert all(p["relations"] == [int(j != p["player"]) for j in SEATS] for p in players)
    if mode == "stewardship":
        # The native housekeeping AI manages a player's economy. Assign it
        # before the first turn, while no strategic AI history exists.
        for i in SEATS:
            execute(cli, original, "save", "update", "game.hst", "--ai", "maid", "--player", str(i + 1))
            execute(cli, original, "save", "update", f"game.m{i+1}", "--ai", "maid")
            roster[i] = roster[i]._replace(controller=7)
    opening = inspect_world(host, original, inspection, game_id, 0, roster)
    clients = [(host, work / "host"), (desktop, work / "desktop")]
    for _, directory in clients:
        shutil.copytree(original, directory)
    report = {"mode": mode, "easy_packets": easy_packets, "through": through, "seed": SEED,
              "game_id": game_id, "opening_host_sha256": digest(original / "game.hst"),
              "planet_count": universe["planetCount"], "roster": describe_roster(roster),
              "executables_sha256": {p.name: digest(p) for p in (host, desktop, cli)},
              "opening": opening, "checkpoints": []}
    keep_checkpoint(original, work, 0)
    run_checkpoints(host, desktop, cli, work, game_id, roster, mode, report, 0)


def replay(host, desktop, cli, work, through, from_turn, runs):
    # A new universe gets a clock-derived game ID. Keep the original family,
    # including its private AI histories, to reproduce the reported divergence.
    original = work / "start"
    original.mkdir()
    inspection = work / "inspection"
    inspection.mkdir()
    fixture = FIXTURES.parent / f"endurance-turn{from_turn}.zip"
    with ZipFile(fixture) as archive:
        names = {"game.xy", "game.hst", *(f"game.{ext}{i+1}" for ext in ("m", "h") for i in SEATS)}
        assert len(archive.namelist()) == len(names) and set(archive.namelist()) == names
        for name in names:
            (original / name).write_bytes(archive.read(name))
    state = segments(host, original / "game.hst", inspection)[0]
    game_id = state["header"]["gameId"]
    roster = {p["player"]: identity(p) for p in records(state, "player")}
    assert len(roster) == 16 and roster[6].name == "Garnet" and roster[6].difficulty == 0
    opening = inspect_world(host, original, inspection, game_id, from_turn, roster)
    for lane in ("host", "desktop"):
        shutil.copytree(original, work / lane)
    report = {"mode": "replay", "seed": SEED, "start_turn": from_turn, "through": through, "game_id": game_id,
              "runs_per_executable": runs, "fixture_sha256": digest(fixture),
              "roster": describe_roster(roster), "opening": opening, "checkpoints": [],
              "executables_sha256": {p.name: digest(p) for p in (host, desktop, cli)}}
    run_checkpoints(host, desktop, cli, work, game_id, roster, "replay", report, from_turn)


def repeat_frozen_game(host, desktop, cli, work, report):
    def repeat(binary, lane):
        directory = work / lane
        first = work / f"{lane}-first"
        directory.rename(first)
        comparisons = []
        try:
            for run in range(2, report["runs_per_executable"] + 1):
                # Launch at the exact same path, with the same flags and initial bytes.
                shutil.copytree(work / "start", directory)
                last = report["start_turn"]
                for checkpoint in report["checkpoints"]:
                    turn = checkpoint["turn"]
                    execute(binary, directory, f"-s{SEED}", f"-g{turn-last}", "game.hst", expected=1, timeout=3600)
                    last = turn
                comparison = compare_families(cli, [first, directory], last, directory)
                comparisons.append(dict(run=run, **comparison))
                directory.rename(work / f"{lane}-repeat-{run}")
        finally:
            if directory.exists():
                directory.rename(work / f"{lane}-interrupted")
            first.rename(directory)
        return comparisons

    with ThreadPoolExecutor(max_workers=2) as workers:
        jobs = {lane: workers.submit(repeat, binary, lane) for lane, binary in (("host", host), ("desktop", desktop))}
        return {lane: job.result() for lane, job in jobs.items()}


def run_checkpoints(host, desktop, cli, work, game_id, roster, mode, report, last):
    clients = [(host, work / "host"), (desktop, work / "desktop")]
    inspection = work / "inspection"
    starting_map = segments(host, work / "start/game.xy", inspection)[0]
    prior = report["checkpoints"][-1] if report["checkpoints"] else report["opening"]
    previous = [set(prior["living_seats"]), set(prior.get("desktop_state", prior)["living_seats"])]
    errors = report.setdefault("failures", [])
    through = report.get("through", CHECKPOINTS[-1])
    checkpoints = sorted({t for t in CHECKPOINTS if t <= through} | {through})
    with ThreadPoolExecutor(max_workers=2) as workers:
        for turn in (t for t in checkpoints if t > last):
            tasks = [workers.submit(execute, exe, path, f"-s{SEED}", f"-g{turn-last}", "game.hst",
                                    expected=1, timeout=3600) for exe, path in clients]
            for task in tasks:
                task.result()
            comparison = compare_families(cli, [d for _, d in clients], turn, work)
            states = []
            for _, path in clients:
                universe = segments(host, path / "game.xy", inspection)[0]
                assert universe["header"]["gameId"] == game_id, (path, turn)
                assert universe["stars"] == starting_map["stars"], (path, turn, "planet coordinates changed")
                states.append(inspect_world(host, path, inspection, game_id, turn, roster))
            result = dict(turn=turn, **comparison, **states[0])
            if states[0] != states[1]:
                result["desktop_state"] = states[1]
            if comparison.get("mismatched_files") or states[0] != states[1]:
                if not any(item["check"] == "SDL/CLI comparison" for item in errors):
                    keep_checkpoint(clients[1][1], work, turn, "-desktop")
                errors.append({"turn": turn, "check": "SDL/CLI comparison"})
            for i, state in enumerate(states):
                alive = set(state["living_seats"])
                if not alive <= previous[i]:
                    errors.append({"turn": turn, "check": "eliminated seat reappeared", "host": clients[i][1].name})
                previous[i] = alive
                if mode in ("allied", "stewardship") and len(alive) != len(SEATS):
                    errors.append({"turn": turn, "check": "16 living seats", "host": clients[i][1].name})
                if mode == "stewardship":
                    # Annual production appears on the public scoreboard. A developed
                    # empire can legally spend none of those resources on research.
                    if min(state["colonies_per_seat"]) < 1 or (turn >= 25 and min(state["annual_resources_per_seat"]) <= 0):
                        errors.append({"turn": turn, "check": "16 productive empires", "host": clients[i][1].name})
                    if turn == 100:
                        start_levels = report["opening"]["technology_per_seat"]
                        assert all(state["technology_per_seat"][j] > start_levels[j] for j in SEATS), state
                if turn == 100:
                    opening = report["opening"]
                    assert state["technology_levels"] > opening["technology_levels"], state
                    if mode != "stewardship":
                        assert state["owned_planets"] > opening["owned_planets"], state
            keep_checkpoint(clients[0][1], work, turn)
            report["checkpoints"].append(result)
            (work / "report.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
            print(f"endurance turn {turn}: {comparison['matching_files']}/34 matching files, "
                  f"{len(states[0]['living_seats'])}/{len(states[1]['living_seats'])} living CLI/SDL players",
                  flush=True)
            last = turn
    if through == CHECKPOINTS[-1]:
        handoff = reopen_on_other_host(host, desktop, cli, work, game_id, roster)
        report["cross_host_continuation"] = handoff
        for source, result in handoff["origins"].items():
            if result.get("mismatched_files") or "desktop_state" in result:
                errors.append({"turn": handoff["turn"], "check": "cross-host continuation", "source": source})
            for receiver, state in (("host", result), ("desktop", result.get("desktop_state", result))):
                if mode in ("allied", "stewardship") and len(state["living_seats"]) != len(SEATS):
                    errors.append({"turn": handoff["turn"], "check": "16 living seats after exchange", "source": source, "receiver": receiver})
                if mode == "stewardship" and (min(state["colonies_per_seat"]) < 1 or min(state["annual_resources_per_seat"]) <= 0):
                    errors.append({"turn": handoff["turn"], "check": "16 productive empires after exchange", "source": source, "receiver": receiver})
    if mode == "replay":
        repeats = repeat_frozen_game(host, desktop, cli, work, report)
        report["same_executable_replay"] = repeats
        for lane, comparisons in repeats.items():
            for result in comparisons:
                if result.get("mismatched_files"):
                    errors.append({"turn": through, "check": "same-executable repeatability", "host": lane, "run": result["run"]})
            matches = [result["matching_files"] for result in comparisons]
            print(f"{lane} matching files against its first run (34 per repeat): {matches}", flush=True)
    report["status"] = "failed" if errors else "passed"
    (work / "report.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    if errors:
        raise AssertionError(f"{len(errors)} failed checkpoint checks. First: {errors[0]}. See {work / 'report.json'}")
    print(f"{mode.capitalize()} campaign passed through turn {through}.", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("host", "desktop", "cli"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--mode", choices=("allied", "competitive", "stewardship", "replay"), default="allied")
    parser.add_argument("--through", type=int, default=2000, help="stop at this turn for a shorter diagnostic run (1–2000)")
    parser.add_argument("--replay-from", type=int, choices=(100, 169), help="opening turn of the frozen archive")
    parser.add_argument("--replay-runs", type=int, help="identical launches per executable in replay mode (default 2)")
    parser.add_argument("--easy-packets", action="store_true", help="use the Easy Cybertron race in the allied campaign")
    parser.add_argument("--work", type=Path, help="new directory for the save families and checkpoint report")
    args = parser.parse_args()
    if not 1 <= args.through <= 2000:
        parser.error("--through must be between 1 and 2000")
    if args.mode != "replay" and (args.replay_from is not None or args.replay_runs is not None):
        parser.error("--replay-from and --replay-runs require --mode replay")
    if args.mode == "replay" and args.through <= (args.replay_from or 100):
        parser.error("--through must be later than the frozen opening turn")
    if args.replay_runs is not None and args.replay_runs < 2:
        parser.error("--replay-runs must be at least 2")
    if args.easy_packets and args.mode != "allied":
        parser.error("--easy-packets requires --mode allied")
    products = [p.resolve(strict=True) for p in (args.host, args.desktop, args.cli)]
    work = args.work
    if work:
        work = work.resolve()
        work.mkdir(parents=True, exist_ok=False)
    else:
        work = Path(tempfile.mkdtemp(prefix="stars-endurance-"))
    print(f"{args.mode.capitalize()} endurance campaign files: {work}", flush=True)
    if args.mode == "replay":
        replay(*products, work, args.through, args.replay_from or 100, args.replay_runs or 2)
    else:
        play(*products, work, args.mode, args.easy_packets, args.through)
    if not args.work:
        shutil.rmtree(work)
