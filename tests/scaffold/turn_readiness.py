"""Check orders received for a multiplayer game and the following conditional host run."""
import json
import os
import shutil
import sys

from host_workflows import read_game, run
from turn_campaigns import FREIGHTER, PLANET, SCRAP, UNLOAD, create_roster, generate, locate, record, run_campaigns, starting_game, transport
from turn_industry import remove_starbase
from turn_specialist import inventory, players


def orders(host, world, header, seat, commands=(), command_bytes=0, **changes):
    # Use the native command-log framing, even when a command cannot replay.
    current = dict(header, fileType=1, player=seat, submitted=1, multiTurn=0)
    current.update(changes)
    segment = dict(header=current, records=[dict(type="ordersHeader", data=dict(commandBytes=command_bytes, reserved=[0] * 15)),
                                            *commands, dict(type="end", data={})])
    (world / "orders.json").write_text(json.dumps(dict(format="sdl-stars", schemaVersion=2, segments=[segment])))
    name = f"game.x{seat + 1}"
    run(host, world, "--convert-save", "orders.json", name, "--save-format=binary")
    assert read_game(host, world, name)["segments"][-1]["header"] == current


def opening(host, world, ai=False):
    create_roster(host, world, ["human.r1", "#1 4" if ai else "human.r1"])
    generate(host, world, 1)
    header = read_game(host, world, "game.hst")["segments"][-1]["header"]
    orders(host, world, header, 0)
    return header


def receipt(host, world):
    run(host, world, "-v", "game.hst")
    lines = (world / "game.chk").read_text().splitlines()
    assert any("Year: 2401" in line for line in lines) and any('1: "The Humanoids" turned in' in line for line in lines)
    return next(line for line in lines if '2: "' in line)


def attempt(host, world):
    code = run(host, world, "-s12345", "-t", "-g1", "game.hst", expected=None).returncode
    after = read_game(host, world, "game.hst")["segments"][-1]["header"]["turn"]
    return code, after


def submission_receipts(host, work):
    for case, status in (("current", "turned in"), ("missing", "still out"), ("wrong-seat", "corrupted"),
                         ("wrong-universe", "not in the right game"), ("wrong-year", "not on the right year"),
                         ("wrong-generation", "not in the right game"), ("computer", "turned in")):
        world = work / case
        header = opening(host, world, ai=case == "computer")
        variants = {"current": {}, "wrong-seat": dict(player=0), "wrong-universe": dict(gameId=header["gameId"] + 1),
                    "wrong-year": dict(turn=0), "wrong-generation": dict(generation=(header["generation"] + 1) % 8)}
        if case in variants:
            orders(host, world, header, 1, **variants[case])
        before = (world / "game.hst").read_bytes()
        report = receipt(host, world)
        assert status in report and ("Error: 2:" in report) == case.startswith("wrong-"), (case, report)
        assert (world / "game.hst").read_bytes() == before
        if case in ("missing", "wrong-seat"):
            assert attempt(host, world) == (0, 1) and (world / "game.hst").read_bytes() == before
        if case not in ("computer", "current"):
            orders(host, world, header, 1)
            assert "turned in" in receipt(host, world)
        assert attempt(host, world) == (1, 2)
        for seat in (0, 1):
            output = read_game(host, world, f"game.m{seat + 1}")["segments"][-1]["header"]
            assert (output["gameId"], output["turn"], output["player"]) == (header["gameId"], 2, seat)


def draft_submission(host, work):
    world = work / "draft"
    header = opening(host, world)
    orders(host, world, header, 1, submitted=0)
    report = receipt(host, world)
    result = attempt(host, world)
    assert "partially done" in report and result == (0, 1), (report, result)

    orders(host, world, header, 1, submitted=0, generation=(header["generation"] + 1) % 8)
    assert "not in the right game" in receipt(host, world)
    assert attempt(host, world) == (0, 1)

    orders(host, world, header, 1)
    assert "turned in" in receipt(host, world)
    assert attempt(host, world) == (1, 2)
    for seat in (0, 1):
        output = read_game(host, world, f"game.m{seat + 1}")["segments"][-1]["header"]
        assert (output["gameId"], output["turn"], output["player"]) == (header["gameId"], 2, seat)


def foreign_submission(host, work):
    outcomes = []
    for name, change in (("universe", "gameId"), ("regeneration", "generation")):
        world = work / name
        header = opening(host, world)
        wrong = header["gameId"] + 1 if change == "gameId" else (header["generation"] + 1) % 8
        orders(host, world, header, 1, **{change: wrong})
        assert "Error: 2:" in receipt(host, world)
        outcomes.append((name, attempt(host, world)))
    assert all(result == (0, 1) for _, result in outcomes), outcomes


def eliminate_seat(host, world):
    create_roster(host, world, ["human.r1"] * 7)
    game = read_game(host, world, "game.hst")
    rows = game["segments"][-1]["records"]
    people = players(rows)
    assert len(people) == 7
    for seat, data in people.items():
        data.update(relationCount=7, relations=[int(i != seat) for i in range(7)])
    marker = record(rows, "fleet", 512)
    site = record(rows, "planet", marker["planet"])
    remove_starbase(site)
    site["minerals"][3] = 5
    site["installation"]["defenses"] = 0
    for fleet in inventory(rows, 1).values():
        locate(rows, fleet, (fleet["x"], fleet["y"]), fleet["planet"])["task"] = SCRAP
    carrier = record(rows, "fleet", FREIGHTER)
    carrier["cargo"][3] = 170
    wp = locate(rows, carrier, (marker["x"], marker["y"]), site["id"])
    transport(wp, PLANET, site["id"], [(0, 0)] * 3 + [(UNLOAD, 0), (0, 0)])
    main, own, _ = generate(host, world, 1, game)
    assert not inventory(main, 1) and record(main, "planet", site["id"])["player"] == 0
    assert {i for i, p in players(main).items() if p["dead"]} == {1}
    assert any(m["message"] == 0xbb for r in own if r["type"] == "messages" for m in r["data"]["messages"])
    header = read_game(host, world, "game.hst")["segments"][-1]["header"]
    for seat in people:
        if seat != 1:
            orders(host, world, header, seat)
    assert not (world / "game.x2").exists()
    run(host, world, "-v", "game.hst")
    lines = (world / "game.chk").read_text().splitlines()
    assert sum("turned in" in s for s in lines) == 6 and any('2: "' in s and "dead" in s for s in lines)


def elimination_receipt(host, work):
    eliminate_seat(host, work / "last-colony")


def eliminated_submission(host, work):
    world = work / "last-colony"
    eliminate_seat(host, world)
    result = attempt(host, world)
    if result == (0, 1):
        run(host, world, "-s12345", "-g1", "game.hst", expected=1)
    for seat in (1, 3, 4, 5, 6, 7):
        output = read_game(host, world, f"game.m{seat}")["segments"][-1]["header"]
        assert (output["turn"], output["player"]) == (2, seat - 1)
    assert result == (1, 2), result


def generation_recovery(host, work):
    for case in ("missing-host", "family-lock", "backup-player", "backup-orders"):
        world = work / case
        create_roster(host, world, ["human.r1", "human.r1"])
        header = read_game(host, world, "game.hst")["segments"][-1]["header"]
        if case == "backup-orders":
            orders(host, world, header, 0)
        original = {p.name: p.read_bytes() for p in world.glob("game.*") if p.suffix != ".def"}
        ini = world / "qualification.ini"
        ini.write_text("[Misc]\nBackups=1\n", encoding="ascii")
        flags = ("--ini", ini.name, "-s12345", "-g1", "game.hst")

        if case == "missing-host":
            blocked = world / "game.hst"
            preserved = world / "held.hst"
            blocked.rename(preserved)
            run(host, world, "-v", "game.hst", expected=2)
            assert not (world / "game.chk").exists()
            run(host, world, "-t", *flags, expected=2)
        elif case == "family-lock":
            blocked = world / "save-transactions/game/lock"
            blocked.unlink(missing_ok=True)
            blocked.mkdir(parents=True)
            run(host, world, "-t", *flags, expected=2)
            failed = run(host, world, *flags[:-1], "game", expected=2)
            assert b"Can't open file" in failed.stderr
        else:
            blocked = world / "backup"
            blocked.write_bytes(b"Keep this unrelated file intact\n")

        run(host, world, *flags, expected=2)
        for name, before in original.items():
            path = preserved if case == "missing-host" and name == "game.hst" else world / name
            assert path.read_bytes() == before, (case, name)
        assert {p.name for p in world.glob("game.*") if p.suffix != ".def"} == (
            original.keys() - {"game.hst"} if case == "missing-host" else original.keys())
        if case == "missing-host":
            preserved.rename(blocked)
        elif case == "family-lock":
            blocked.rmdir()
        else:
            assert blocked.read_bytes() == b"Keep this unrelated file intact\n"
            blocked.unlink()

        waited = run(host, world, "-w", *flags, expected=2)
        assert b"nothing to do" in waited.stderr
        assert (world / "game.hst").read_bytes() == original["game.hst"]
        run(host, world, *flags, expected=1)
        for name, seat in (("game.hst", -1), ("game.m1", 0), ("game.m2", 1)):
            returned = read_game(host, world, name)["segments"][-1]["header"]
            assert (returned["gameId"], returned["turn"], returned["player"]) == (header["gameId"], 1, seat)
            assert (world / "backup" / name).read_bytes() == original[name]
        if case == "backup-orders":
            assert (world / "backup/game.x1").read_bytes() == original["game.x1"]
            assert not (world / "game.x1").exists()

    for case in ("unreplayable-orders", "truncated-orders"):
        world = work / case
        header = opening(host, world)
        if case == "unreplayable-orders":
            deleted_fleet = dict(type="deleteWaypoint", data=dict(fleet=1023, value=1))
            orders(host, world, header, 1, commands=[deleted_fleet], command_bytes=6)
        else:
            orders(host, world, header, 1)
            submission = world / "game.x2"
            submission.write_bytes(submission.read_bytes()[:-1])
        assert "corrupted" in receipt(host, world)
        conditional_status = 2 if case == "unreplayable-orders" else 0
        assert attempt(host, world) == (conditional_status, 1)
        original = {name: (world / name).read_bytes() for name in ("game.hst", "game.m1", "game.m2", "game.x1", "game.x2")}
        failed = run(host, world, "-s12345", "game.hst", "-g1", expected=2)
        assert b"appears to be corrupt" in failed.stderr
        assert all((world / name).read_bytes() == before for name, before in original.items())
        orders(host, world, header, 1)
        assert attempt(host, world) == (1, 2)

    world = work / "combined-switches"
    create_roster(host, world, ["human.r1", "human.r1"])
    original = (world / "game.hst").read_bytes()
    for generation in ("-g1w", "-g10001w"):
        waited = run(host, world, generation, "game.hst", expected=2)
        assert b"nothing to do" in waited.stderr
    run(host, world, "-s12345V", "game.hst")
    report = (world / "game.chk").read_text()
    assert "Year: 2400" in report and report.count("still out") == 2
    assert (world / "game.hst").read_bytes() == original


def generation_player_limits(host, work):
    # These fit the on-disk signed fields. Hosting must normalize them before
    # processing population growth and spending or repairing an over-budget race.
    for name, growth, percent, expected in (
        ("below-zero", -1, -1, (1, 15, 0)),
        ("above-cap", 127, 101, (16, 15, 1)),
        ("zero-growth", 0, 100, (1, 100, 1)),
    ):
        world = work / name
        game = starting_game(host, world)
        player = players(game["segments"][-1]["records"])[0]
        player.update(growth=growth, researchPercent=percent)
        main, private, foreign = generate(host, world, 1, game)
        for packet in (main, private):
            result = players(packet)[0]
            assert (result["growth"], result["researchPercent"], result["hacker"]) == expected
            assert result["attributes"][0] == (25 if name == "above-cap" else player["attributes"][0])
        for packet, notice in ((private, 0x117), (foreign, 0x182)):
            notices = [m for row in packet if row["type"] == "messages" for m in row["data"]["messages"]]
            assert any(m["message"] == notice for m in notices) == bool(expected[2]), (name, notice, notices)


def backup_rotation(host, work):
    for retained, names in ((2, ("backup0", "backup1", "backup0")),
                            (100, ("backup.000", "backup.001", "backup.002"))):
        world = work / str(retained)
        create_roster(host, world, ["human.r1", "human.r1"])
        ini = world / "qualification.ini"
        ini.write_text(f"[Misc]\nBackups={retained}\n", encoding="ascii")
        expected = {}
        for turn, name in enumerate(names, 1):
            expected[name] = {file.name: file.read_bytes() for file in world.glob("game.*")
                              if file.suffix in (".hst", ".m1", ".m2")}
            run(host, world, "--ini", ini.name, "-s12345", "-g1", "game.hst", expected=1)
            assert read_game(host, world, "game.hst")["segments"][-1]["header"]["turn"] == turn
            for directory, files in expected.items():
                for member, original in files.items():
                    assert (world / directory / member).read_bytes() == original, (turn, directory, member)
        if retained == 2:
            assert not (world / "backup2").exists()


def backup_permissions(host, work):
    # Directory modes preserve readable snapshots while blocking removal and
    # renaming. This fixture requires a POSIX user without a root override.
    if os.name != "posix" or os.geteuid() == 0:
        raise SystemExit(77)
    for case, prior_backup in (("orders", "game.x1"), ("player", "game.m1"), ("host", None)):
        world = work / case
        create_roster(host, world, ["human.r1", "human.r1"])
        if case == "orders":
            header = read_game(host, world, "game.hst")["segments"][-1]["header"]
            orders(host, world, header, 0)
        if case == "host":
            # Without private turn files, the host rename is the first write
            # to the backup directory.
            for name in ("game.m1", "game.m2"):
                (world / name).unlink()
        original = {member.name: member.read_bytes() for member in world.glob("game.*")}
        backup = world / "backup"
        backup.mkdir()
        if prior_backup:
            (backup / prior_backup).write_bytes(b"previous backup")
        backup.chmod(0o500)
        try:
            run(host, world, "-s12345", "-g1", "game.hst", expected=2)
            assert {p.name: p.read_bytes() for p in world.glob("game.*")} == original
            assert {p.name: p.read_bytes() for p in backup.iterdir()} == (
                {prior_backup: b"previous backup"} if prior_backup else {})
        finally:
            backup.chmod(0o700)
        run(host, world, "-s12345", "-g1", "game.hst", expected=1)
        for name, seat in (("game.hst", -1), ("game.m1", 0), ("game.m2", 1)):
            header = read_game(host, world, name)["segments"][-1]["header"]
            assert (header["turn"], header["player"]) == (1, seat)
        assert (backup / "game.hst").read_bytes() == original["game.hst"]


def publication_file_limit(host, work):
    if os.name != "posix":
        raise SystemExit(77)

    world = work / "limited"
    create_roster(host, world, ["human.r1", "human.r1"])
    # An accumulated private history is larger than an LLVM profile. The
    # limit can reject the appended segment and still let coverage flush.
    # Durable turn publication makes fixture generation slower on disk.
    run(host, world, "--save-format=binary", "-s12345", "-g700", "game.hst", expected=1, timeout=300)
    control = work / "control"
    shutil.copytree(world, control)
    expected = generate(host, control, 701)

    def snapshot():
        return {p.relative_to(world): p.read_bytes()
                for folder in (world, world / "backup") for p in folder.glob("game.*")}

    original = snapshot()
    limit = max(map(len, original.values()))
    members = ["game.m1", "game.m2"]
    assert any((control / member).stat().st_size > limit for member in members)
    wrapper = """import os, resource, signal, sys
limit = int(sys.argv[1])
_, hard = resource.getrlimit(resource.RLIMIT_FSIZE)
if hard != resource.RLIM_INFINITY and hard < limit:
    sys.exit(77)
resource.setrlimit(resource.RLIMIT_FSIZE, (limit, hard))
signal.signal(signal.SIGXFSZ, signal.SIG_IGN)
os.execv(sys.argv[2], sys.argv[2:])
"""
    result = run(sys.executable, world, "-c", wrapper, str(limit), str(host),
                 "--save-format=binary", "-s12345", "-g1", "game.hst", expected=None)
    if result.returncode == 77:
        raise SystemExit(77)
    assert result.returncode == 2 and b"Unable to update turn file game.m" in result.stderr, result
    assert snapshot() == original

    # Both the original and previous backups survive the failure byte for
    # byte. The ordinary retry can then publish the same game state.
    actual = generate(host, world, 701)
    assert actual == expected


if __name__ == "__main__":
    scenarios = (submission_receipts, draft_submission, foreign_submission, elimination_receipt, eliminated_submission,
                 generation_recovery, generation_player_limits, backup_rotation, backup_permissions, publication_file_limit)
    run_campaigns({case.__name__: case for case in scenarios})
