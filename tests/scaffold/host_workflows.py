"""Exercise documented host commands and their published outputs in an isolated game."""
import argparse
import csv
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

from utf8_fixtures import copy_utf8_fixture


def run(host, work, *args, expected=0, timeout=30):
    result = subprocess.run([host, *args], cwd=work, capture_output=True, timeout=timeout)
    if expected is not None:
        assert result.returncode == expected, (args, result.returncode, result.stderr)
    return result


def workflow(host, work):
    fixtures = Path(__file__).resolve().parent / "fixtures"
    version = run(host, work, "--version").stdout.decode().strip()
    assert version.startswith("stars-host ") and len(version.split()) >= 2, version
    shutil.copyfile(fixtures / "regression/noai.def", work / "game.def")
    copy_utf8_fixture(fixtures / "newgame/tiny/humanoid.r1", work / "human.r1")
    (work / "host.ini").write_text("[Files]\nSaveFormat=json\n", encoding="utf-8-sig")
    run(host, work, "--ini", "host.ini", "-s12345", "-a", "game.def")
    for suffix in ("xy", "hst", "m1"):
        doc = json.loads((work / f"game.{suffix}").read_bytes())
        assert doc["format"] == "sdl-stars" and doc["segments"][0]["header"]["turn"] == 0
    run(host, work, "--ini", "host.ini", "--save-format=cbor", "-s12345", "-g1", "game.hst", expected=1)
    assert (work / "game.hst").read_bytes().startswith(bytes.fromhex("d9d9f7"))
    run(host, work, "--convert-save", "game.hst", "check.hst", "--save-format=binary")
    header = (work / "check.hst").read_bytes()[:18]
    assert header[2:6] == b"J3J3" and int.from_bytes(header[12:14], "little") == 1
    run(host, work, "-dmpf", "game.m1")
    for suffix in ("map", "pla", "fle"):
        lines = (work / f"game.{suffix}").read_text(encoding="utf-8").splitlines()
        assert len(lines) > 1 and "\t" in lines[0], (suffix, lines[:2])
    ini = work / "reports.ini"
    ini.write_text("[Files]\nSaveFormat=cbor\n[Misc]\nNewReports=1\nNoHostNames=1\nBackups=1000\n",
                   encoding="utf-8")
    run(host, work, "--ini", ini.name, "-DMPF", "game.m1")
    for suffix, heading in (("p1", "Planet Name"), ("f1", "Fleet Name")):
        text = (work / f"game.{suffix}").read_text(encoding="utf-8")
        assert text.startswith(heading + "\t") and len(text.splitlines()) > 1
    run(host, work, "--ini", ini.name, "-v", "game.hst")
    check = work / "game.chk"
    hidden = check.read_text(encoding="utf-8")
    assert "Year: 2401" in hidden and '1: "' not in hidden and "1: " in hidden
    run(host, work, "-v", str(work / "game.hst"), "-pétoile")
    assert '1: "The Humanoids"' in check.read_text(encoding="utf-8")
    run(host, work, "-v", "game.hst", "-P")
    assert '1: "The Humanoids"' in check.read_text(encoding="utf-8")
    run(host, work, "-DH", "game.m1", "-v", "game.hst", "-HhXlCc?", "-p", "étoile", "-?")
    assert '1: "The Humanoids"' in check.read_text(encoding="utf-8")
    run(host, work, "-v", "game.hst", "-d")
    assert "Year: 2401" in check.read_text(encoding="utf-8")
    (work / "corrupt.hst").write_bytes(b"incomplete host save")
    for name in ("missing", "corrupt"):
        run(host, work, "-v", f"{name}.hst", expected=2)
        assert not (work / f"{name}.chk").exists()

    # An explicit JSON or binary override applies to the output of a hosted
    # turn. For conditional runs, even a very large count must wait for orders.
    for year, fmt in ((2, "json"), (3, "binary")):
        run(host, work, "--ini", ini.name, f"--save-format={fmt}", "-L", "-S12345", "game.hst", "-G1", expected=1)
        written = (work / "game.hst").read_bytes()
        assert (written.startswith(b"{") if fmt == "json" else written[2:6] == b"J3J3")
        assert read_game(host, work, "game.hst")["segments"][-1]["header"]["turn"] == year
    original = (work / "game.hst").read_bytes()
    for count in ("-g", "-g+ -s+", "-g123456", "-g123456 ", "-g123456x"):
        run(host, work, "-t", "game.hst", count)
        assert (work / "game.hst").read_bytes() == original
    waiting = run(host, work, "-W", "-s", "-g1", "game.hst", expected=2)
    assert b"need the Windows game" in waiting.stderr and (work / "game.hst").read_bytes() == original
    missing_definition = run(host, work, "-A", "absent.def", expected=2)
    assert b"absent.def" in missing_definition.stderr and not (work / "absent.hst").exists()
    run(host, work, "-b", "x" * 260, expected=2)
    for options in (("-p" + "p" * 40,), ("--save-format=other",), ("x" * 260,)):
        run(host, work, "game.hst", *options, expected=2)
        assert (work / "game.hst").read_bytes() == original
    if os.name == "posix":
        previous_report = check.read_bytes()
        run(host, work, "-v", "game.hst", b"-pbad-\xff", expected=2)
        assert (work / "game.hst").read_bytes() == original and check.read_bytes() == previous_report

    # Recover a detached AI history using the same layout its companion game supplies.
    checkpoint = work / "ai-history-source"
    checkpoint.mkdir()
    shutil.copyfile(fixtures / "regression/smallai6.def", checkpoint / "game.def")
    copy_utf8_fixture(fixtures / "newgame/tiny/humanoid.r1", checkpoint / "human.r1")
    run(host, checkpoint, "--save-format=binary", "-s12345", "-a", "game.def")
    run(host, checkpoint, "--save-format=binary", "-s12345", "-g80", "game.hst", expected=1, timeout=90)
    family, detached = work / "family", work / "detached"
    family.mkdir()
    detached.mkdir()
    shutil.copyfile(checkpoint / "game.hst", family / "game.hst")
    for ai in range(6):
        name = f"game.h{ai+2}"
        for directory in (family, detached):
            shutil.copyfile(checkpoint / name, directory / name)
        run(host, family, "--convert-save", name, "family.json", "--save-format=json")
        run(host, detached, "--convert-save", name, "detached.json", "--save-format=json", f"--ai-type={ai}")
        canonical = json.loads((family / "family.json").read_bytes())
        assert json.loads((detached / "detached.json").read_bytes()) == canonical
        layouts = [r["data"]["kind"] for seg in canonical["segments"] for r in seg["records"] if r["type"] == "aiHistory"]
        # The last seat has no AI continuation payload at this checkpoint.
        assert layouts == (["starbases"] if ai < 4 else ["planetary"] if ai == 4 else []), (name, layouts)
        if layouts:
            run(host, detached, "--convert-save", name, "no-hint.json", "--save-format=json", expected=1)
            assert not (detached / "no-hint.json").exists()
        run(host, detached, "--convert-save", "detached.json", "restored", "--save-format=binary")
        assert (detached / "restored").read_bytes() == (checkpoint / name).read_bytes()


def report_orders(host, work, case):
    fixture = Path(__file__).resolve().parent / "fixtures/regression/native/noai/checkpoints/000"
    shutil.copyfile(fixture / "game.xy", work / "game.xy")
    shutil.copyfile(fixture / "game.m1", work / "original.m1")
    run(host, work, "--convert-save", "original.m1", "original.json", "--save-format=json")
    doc = json.loads((work / "original.json").read_bytes())
    records = doc["segments"][-1]["records"]
    player, = [r["data"] for r in records if r["type"] == "player"]
    player.update(ai=0, passwordHash=0)
    # (cargo slot, action, amount, expected Task column). Each row belongs to
    # a different starting fleet. Supply slots 0-4 are minerals, colonists and fuel.
    controls = [(0, 1, 0, "Load All Available"), (1, 2, 0, "Unload All"),
                (2, 4, 42, "Unload Exactly 42kT"), (3, 8, 15, "Set Amount to 15kT"),
                (4, 7, 0, "Load Optimal"), (4, 9, 73, "Set Waypoint to 73mg")]
    cases = controls.copy()
    if case == "report_exact_load":
        cases[0] = (0, 3, 42, "Load Exactly 42kT")
        cases[4] = (4, 3, 16, "Load Exactly 16mg")
    elif case == "report_percent":
        cases[0] = (0, 5, 42, "Fill Up to 42%")
        cases[1] = (1, 6, 75, "Wait for 75%")
    elif case == "report_fuel_wait":
        cases[0] = (0, 6, 60, "Wait for")
        cases[1] = (4, 6, 60, "Wait for")
    fleets = [r["data"] for r in records if r["type"] == "fleet"]
    orders = [r for r in records if r["type"] == "waypointPosition"]
    assert len(fleets) == len(orders) == len(cases) and all(f["orderCount"] == 1 for f in fleets)
    expected = {}
    for fleet, order, (slot, action, quantity, label) in zip(fleets, orders, cases):
        expected[fleet["id"] + 1] = label
        transfer = [dict(action=0, quantity=0) for _ in range(5)]
        transfer[slot] = dict(action=action, quantity=quantity)
        order["type"] = "waypoint"
        order["data"].update(task=1, transport=transfer)
        if case == "report_fuel_wait" and label == "Wait for":
            fleet["orderCount"] = 2
            next_order = dict(order["data"])
            del next_order["transport"]
            next_order.update(x=next_order["x"] + 30, id=-1, objectType=0, task=7, warp=5,
                              patrolWarp=6, patrolDistance=2, reservedTaskWords=[0, 0, 0])
            index = next(i for i, r in enumerate(records) if r is order)
            records.insert(index + 1, dict(type="waypoint", data=next_order))
    (work / "orders.json").write_text(json.dumps(doc), encoding="utf-8")
    run(host, work, "--convert-save", "orders.json", "game.m1", "--save-format=binary")
    run(host, work, "--convert-save", "game.m1", "verified.json", "--save-format=json")
    verified = json.loads((work / "verified.json").read_bytes())["segments"][-1]["records"]
    assert [r for r in verified if r["type"] == "waypoint"] == [r for r in records if r["type"] == "waypoint"]
    (work / "reports.ini").write_text("[Misc]\nNewReports=1\n", encoding="utf-8")
    run(host, work, "--ini", "reports.ini", "-df", "game.m1")
    with (work / "game.f1").open(encoding="utf-8", newline="") as stream:
        rows = list(csv.DictReader(stream, delimiter="\t"))
    actual = {int(row["Fleet Name"].rsplit("#", 1)[1]): row["Task"] for row in rows}
    assert len(rows) == len(fleets) and actual.keys() == expected.keys()
    if case == "report_fuel_wait":
        for row in rows:
            number = int(row["Fleet Name"].rsplit("#", 1)[1])
            if expected[number] == "Wait for":
                assert row["Destination"] == "(Delayed)" and row["ETA"].strip() == "--", row
                # The percent-placeholder regression is checked separately.
                assert row["Task"].startswith("Wait for") and row["Task"].endswith("60%"), (number, row["Task"])
                actual[number] = "Wait for"
    differences = [(n, expected[n], actual[n]) for n in expected if actual[n] != expected[n]]
    assert not differences, differences


def read_game(host, world, name):
    run(host, world, "--convert-save", name, "inspect.json", "--save-format=json")
    return json.loads((world / "inspect.json").read_bytes())


def write_game(host, world, doc):
    (world / "orders.json").write_text(json.dumps(doc), encoding="utf-8")
    run(host, world, "--convert-save", "orders.json", "game.hst", "--save-format=binary")


def current_waypoint(records, fleet):
    index = next(i for i, r in enumerate(records) if r["type"] == "fleet" and r["data"] is fleet)
    order = records[index + 1]
    assert order["type"] in ("waypointPosition", "waypoint") and order["data"]["id"] == fleet["planet"]
    order["type"] = "waypoint"
    return order["data"]


def order_minerals(order, iron, boron):
    order.update(task=1, transport=[dict(action=action, quantity=amount)
                                    for action, amount in (iron, boron, (0, 0), (0, 0), (0, 0))])


def freight_cycle(host, work):
    fixture = Path(__file__).resolve().parent / "fixtures/regression/native/noai/checkpoints/000"
    trading, idle = work / "trading", work / "idle"
    for world in (trading, idle):
        world.mkdir()
        for source in fixture.glob("game.*"):
            shutil.copyfile(source, world / source.name)

    def freighter(records):
        return next(r["data"] for r in records if r["type"] == "fleet"
                    and (r["data"]["player"], r["data"]["id"]) == (0, 3))

    def balances(document, turn):
        segment = document["segments"][-1]
        assert segment["header"]["turn"] == turn
        records = segment["records"]
        fleet = freighter(records)
        planet, = [r["data"] for r in records if r["type"] == "planet" and r["data"]["homeworld"]
                   and r["data"]["id"] == fleet["planet"] and r["data"]["player"] == 0]
        return fleet["cargo"][:2], planet["minerals"][:2]

    # The Teamster stays in orbit. Compare the stockpile with an otherwise
    # identical idle game so annual mining and production are accounted for.
    load_exact, unload_exact, set_amount, unload_all = 3, 4, 8, 2
    years = [((load_exact, 20), (load_exact, 12), [20, 12]),
             ((unload_exact, 7), (set_amount, 4), [13, 4]),
             ((unload_all, 0), (unload_exact, 10), [0, 0])]
    for turn, (iron, boron, expected) in enumerate(years, 1):
        doc = read_game(host, trading, "game.hst")
        records = doc["segments"][-1]["records"]
        order_minerals(current_waypoint(records, freighter(records)), iron, boron)
        write_game(host, trading, doc)
        for world in (trading, idle):
            run(host, world, "-s12345", "-g1", "game.hst", expected=1)
        for save in ("game.hst", "game.m1"):
            cargo, stock = balances(read_game(host, trading, save), turn)
            idle_cargo, idle_stock = balances(read_game(host, idle, save), turn)
            assert idle_cargo == [0, 0] and cargo == expected, (turn, save, cargo, idle_cargo)
            assert [a - b for a, b in zip(idle_stock, stock)] == cargo, (turn, save, stock, idle_stock)


def fleet_gift(host, work):
    fixture = Path(__file__).resolve().parent / "fixtures/regression/native/smallai6/checkpoints/000"
    for source in fixture.glob("game.*"):
        shutil.copyfile(source, work / source.name)
    doc = read_game(host, work, "game.hst")
    records = doc["segments"][-1]["records"]
    fleet, = [r["data"] for r in records if r["type"] == "fleet"
              and (r["data"]["player"], r["data"]["id"]) == (0, 3)]
    home = fleet["planet"]
    original, = [r["data"] for r in records if r["type"] == "design" and r["data"]["name"]["text"] == "Teamster"]
    design = (original["hull"], original["slots"])
    # Give control of both empires to players. First try a gift while the
    # recipient is hostile, retry after peace, then send the same ship back.
    for turn, expected_owner in enumerate((0, 0, 1, 0), 1):
        records = doc["segments"][-1]["records"]
        players = {r["data"]["player"]: r["data"] for r in records if r["type"] == "player"}
        order = current_waypoint(records, fleet)
        if turn == 1:
            players[0]["ai"] = players[1]["ai"] = 0
            players[1]["relations"][0] = 2
            players[0]["relations"][1] = 1
            order_minerals(order, (3, 17), (0, 0))
        else:
            if turn == 3:
                players[1]["relations"][0] = 1
            # Each recipient list omits the current player. Seats 0 and 1
            # therefore each select the first entry when giving to each other.
            order.update(task=9, recipient=0, reservedTaskWords=[0] * 4)
            order.pop("transport", None)
        write_game(host, work, doc)
        run(host, work, "-s12345", "-g1", "game.hst", expected=1)
        doc = read_game(host, work, "game.hst")
        segment = doc["segments"][-1]
        assert segment["header"]["turn"] == turn
        fleet, = [r["data"] for r in segment["records"] if r["type"] == "fleet" and r["data"]["planet"] == home
                  and r["data"]["cargo"][0] == 17]
        assert (fleet["player"], sum(fleet["ships"])) == (expected_owner, 1), (turn, fleet)
        for seat in (0, 1):
            packet = read_game(host, work, f"game.m{seat+1}")["segments"][-1]
            assert (packet["header"]["turn"], packet["header"]["player"]) == (turn, seat)
            own = [r["data"] for r in packet["records"] if r["type"] == "fleet" and r["data"]["player"] == seat
                   and r["data"]["planet"] == home and r["data"]["cargo"][0] == 17]
            if seat == expected_owner:
                ship, = own
                assert ship["ships"] == fleet["ships"] and ship["cargo"] == fleet["cargo"]
                slot = ship["ships"].index(1)
                assert any(r["type"] == "design" and r["data"]["designId"] == slot
                           and (r["data"]["hull"], r["data"].get("slots")) == design for r in packet["records"])
            else:
                assert not own, (turn, seat, own)


def gate_transit(host, work):
    fixtures = Path(__file__).resolve().parent / "fixtures"
    shutil.copyfile(fixtures / "endurance/race08.r1", work / "traveler.r1")
    definition = (fixtures / "regression/noai.def").read_text().splitlines()
    definition[0:2] = ["Gate transit", "1 1 1 2089"]
    definition[4] = "traveler.r1"
    (work / "game.def").write_bytes(("\r\n".join(definition) + "\r\n").encode("ascii"))
    run(host, work, "-s2089", "-a", "game.def")
    doc = read_game(host, work, "game.hst")
    records = doc["segments"][-1]["records"]
    race, = [r["data"] for r in records if r["type"] == "player"]
    race["ai"] = 0
    home, = [r["data"]["id"] for r in records if r["type"] == "planet" and r["data"]["homeworld"]]
    colony, = [r["data"]["id"] for r in records if r["type"] == "planet" and r["data"]["player"] == 0
               and r["data"]["id"] != home and r["data"]["starbase"]]
    orbits = {r["data"]["planet"]: (r["data"]["x"], r["data"]["y"]) for r in records if r["type"] == "fleet"}
    home_x, home_y = orbits[home]
    # A 100/250 gate can safely carry this single Mayflower between the
    # original colonies. Interstellar Travelers keep their mineral cargo.
    def freighter(records):
        return next(r["data"] for r in records if r["type"] == "fleet" and r["data"]["id"] == 1)

    ships = freighter(records)["ships"]
    for turn, expected_planet in enumerate((home, colony, colony, home), 1):
        records = doc["segments"][-1]["records"]
        ship = freighter(records)
        if turn == 1:
            order_minerals(current_waypoint(records, ship), (3, 10), (0, 0))
        else:
            destination = {2: colony, 3: -1, 4: home}[turn]
            x, y = (home_x + 1, home_y + 1) if destination == -1 else orbits[destination]
            waypoint = dict(id=destination, x=x, y=y, task=0, warp=11, objectType=int(destination != -1),
                            validTask=1, noAutoTrack=0, reserved=0)
            index = next(i for i, r in enumerate(records) if r["data"] is ship)
            previous_orders = records[index+1:index+1+ship["orderCount"]]
            assert previous_orders and all(r["type"] in ("waypoint", "waypointPosition") for r in previous_orders)
            records[index+2:index+1+ship["orderCount"]] = [dict(type="waypointPosition", data=waypoint)]
            ship["orderCount"] = 2
        write_game(host, work, doc)
        run(host, work, "-s2089", "-g1", "game.hst", expected=1)
        doc = read_game(host, work, "game.hst")
        for result in (doc, read_game(host, work, "game.m1")):
            segment = result["segments"][-1]
            actual = freighter(segment["records"])
            assert segment["header"]["turn"] == turn
            assert (actual["planet"], actual["x"], actual["y"]) == (expected_planet, *orbits[expected_planet]), (turn, actual)
            assert actual["ships"] == ships and actual["cargo"][0] == 10, (turn, actual)


def batch_games(work):
    fixtures = Path(__file__).resolve().parent / "fixtures/regression/native"
    games = []
    for scenario in ("noai", "oneai1"):
        game = work / scenario
        game.mkdir()
        for source in (fixtures / scenario / "checkpoints/000").glob("game.*"):
            shutil.copyfile(source, game / source.name)
        games.append(game)
    batchfile = work / "games.txt"
    batchfile.write_bytes("".join(str((game / "game.hst").relative_to(work)) + "\r\n" for game in games).encode("ascii"))
    return games, batchfile


def batch(host, work):
    games, batchfile = batch_games(work)
    before = [(game / "game.hst").read_bytes() for game in games]
    run(host, work, "-s85", "-b", batchfile.name, expected=1)
    for game, original in zip(games, before):
        updated = (game / "game.hst").read_bytes()
        assert updated[6:10] == original[6:10] and int.from_bytes(updated[12:14], "little") == 1
        run(host, game, "--convert-save", "game.m1", "player.json", "--save-format=json")
        header = json.loads((game / "player.json").read_bytes())["segments"][-1]["header"]
        assert (header["turn"], header["player"]) == (1, 0)

    # The first hosted game commits before the bad row. The caller still
    # needs a failure status and the trailing game must remain at turn zero.
    for name, entry, diagnostic in (("blank-entry", "", b"Can't open file"),
                                    ("long-entry", "x" * 260, b"filename is too long")):
        case = work / name
        case.mkdir()
        games, batchfile = batch_games(case)
        first, last = [str((g / "game.hst").relative_to(case)) for g in games]
        untouched = (games[1] / "game.hst").read_bytes()
        batchfile.write_text(f"{first}\n{entry}\n{last}", encoding="ascii")
        result = run(host, case, f"-b{batchfile.name}", "-s85", expected=None)
        assert diagnostic in result.stderr and result.returncode == 2, (name, result.returncode, result.stderr)
        assert read_game(host, games[0], "game.hst")["segments"][-1]["header"]["turn"] == 1
        assert (games[1] / "game.hst").read_bytes() == untouched
    (work / "empty-batch.txt").write_bytes(b"")
    (work / "blank-first-entry.txt").write_bytes(b"\n")
    (work / "invalid-path.txt").write_bytes(b"bad-\xff.hst\n")
    for invalid in ("missing-batch.txt", "empty-batch.txt", "blank-first-entry.txt", "invalid-path.txt"):
        run(host, work, "-b", invalid, expected=2)
    run(host, work, "-b", expected=2)


def conditional_batch(host, work):
    games, batchfile = batch_games(work)
    for game in games:
        document = read_game(host, game, "game.hst")
        player, = [record["data"] for record in document["segments"][-1]["records"]
                   if record["type"] == "player" and record["data"]["player"] == 0]
        # The native regression replay assigns this seat to AI at checkpoint zero.
        player["ai"] = 0
        write_game(host, game, document)
    before = [(game / "game.hst").read_bytes() for game in games]
    for game, original in zip(games, before):
        control = work / ("single-" + game.name)
        shutil.copytree(game, control)
        run(host, control, "-t", "-g1", "game.hst")
        assert (control / "game.hst").read_bytes() == original
        assert not (game / "game.x1").exists()
    result = run(host, work, "-t", "-b", batchfile.name, expected=None)
    after = [(game / "game.hst").read_bytes() for game in games]
    turns = {game.name: int.from_bytes(data[12:14], "little") for game, data in zip(games, after)}
    assert after == before and result.returncode == 0, f"Outstanding orders in both games: exit {result.returncode}, turns {turns}"
    run(host, work, "-t", "-g1", "missing.hst", expected=2)


def definitions(host, work):
    fixtures = Path(__file__).resolve().parent / "fixtures"
    copy_utf8_fixture(fixtures / "newgame/tiny/humanoid.r1", work / "human.r1")
    template = (fixtures / "regression/noai.def").read_text().splitlines()

    def define(lines):
        (work / "input.def").write_bytes(("\r\n".join(lines) + "\r\n").encode("utf-8"))

    # Each broken definition must leave the destination available for a corrected retry.
    invalid = {1: ("-1", "5", "1 4", "1 2 4"), 2: ("-1", "0 0 2"), 3: ("0", "17"),
               4: ("absent.r1",), 5: ("1 19", "1 101"), 6: ("1 7 6", "1 26 7"),
               7: ("1 999", "1 20001"), 8: ("1 19", "1 301"), 9: ("1 9", "1 501"),
               10: ("1 9", "1 301"), 11: ("1 29", "1 901"), 12: ("8 50", "1 501")}
    for row, variants in invalid.items():
        for value in variants:
            lines = template.copy()
            lines[row] = value
            define(lines)
            run(host, work, "-s456", "-a", "input.def", expected=2)
            assert not (work / "game.xy").exists() and not (work / "game.hst").exists(), (row, value)

    # Cover each map size, the two victory-condition boundaries and the maximum roster.
    for size, seats in enumerate((1, 2, 4, 8, 16)):
        folder = work / f"size-{size}"
        folder.mkdir()
        shutil.copyfile(work / "human.r1", folder / "human.r1")
        criteria = (["1 20", "1 8 2", "1 1000", "1 20", "1 10", "1 10", "1 30", "1 30"]
                    if size % 2 == 0 else
                    ["1 100", "1 26 6", "1 20000", "1 300", "1 500", "1 300", "1 900", "7 500"])
        name = "Victory league " + str(size)
        geometry = [size, size % 4, (size + 1) % 4]
        lines = [name, " ".join(map(str, [*geometry, 456])), template[2], str(seats),
                 *(["human.r1"] * seats), *criteria, "league.xy"]
        (folder / "input.def").write_bytes(("\r\n".join(lines) + "\r\n").encode("utf-8"))
        run(host, folder, "-s456", "-a", "input.def")
        run(host, folder, "--convert-save", "league.xy", "universe.json", "--save-format=json")
        section = json.loads((folder / "universe.json").read_bytes())["segments"][0]
        universe = next(r["data"] for r in section["records"] if r["type"] == "universe")
        assert [universe[k] for k in ("size", "density", "startDistance")] == geometry
        assert universe["name"] == name and universe["playerCount"] == seats
        assert universe["planetCount"] == len(section["stars"]) > seats
        victory = universe["victoryConditions"]
        assert all(v & 128 for v in victory[:8])
        assert [v & 127 for v in victory[:10]] == (
            [0, 0, 0, 0, 0, 0, 0, 0, 1, 0] if size % 2 == 0
            else [16, 18, 4, 19, 28, 49, 29, 87, 7, 47]), victory
        run(host, folder, "--convert-save", "league.hst", "host.json", "--save-format=json")
        records = json.loads((folder / "host.json").read_bytes())["segments"][-1]["records"]
        homes = [r["data"] for r in records if r["type"] == "planet" and r["data"]["homeworld"]]
        assert sorted(p["player"] for p in homes) == list(range(seats))
        assert len({p["id"] for p in homes}) == seats
        assert all((folder / f"league.m{i}").is_file() for i in range(1, seats + 1))


def score_victory(host, work):
    fixture = Path(__file__).resolve().parent / "fixtures/newgame/tiny/humanoid.r1"
    for label, opponent, minimum in (("tied", "human.r1", 30), ("leader", "#1 4", 30), ("deferred", "#1 4", 40)):
        tied = opponent == "human.r1"
        game = work / label
        game.mkdir()
        copy_utf8_fixture(fixture, game / "human.r1")
        # The sole condition is highest score after 30 years. A host may defer declaration.
        lines = ["Score victory", "0 2 2 1304", "0 0 1 1 0 1 0", "2", "human.r1", opponent,
                 *(["0"] * 6), "1 30", f"1 {minimum}", "game.xy"]
        (game / "game.def").write_text("\n".join(lines) + "\n", encoding="ascii")
        run(host, game, "-s1304", "-a", "game.def")
        previous = 0
        for year in sorted({29, 30, minimum - 1, minimum, minimum + 1}):
            run(host, game, "-s1304", f"-g{year-previous}", "game.hst", expected=1)
            previous = year
            reported = []
            for player in (0, 1):
                run(host, game, "--convert-save", f"game.m{player+1}", "turn.json", "--save-format=json")
                turn = json.loads((game / "turn.json").read_bytes())["segments"][-1]
                assert (turn["header"]["turn"], turn["header"]["player"]) == (year, player)
                scores = {r["data"]["player"]: r["data"] for r in turn["records"] if r["type"] == "score"}
                assert scores.keys() == {0, 1}
                assert (scores[0]["score"] == scores[1]["score"]) == tied
                leader = max(scores, key=lambda i: scores[i]["score"])
                expected = set() if tied or year < minimum else {leader}
                assert {i for i, s in scores.items() if s["winner"]} == expected
                reported.append([scores[i]["score"] for i in (0, 1)])
                if player == 0 or tied:
                    notices = [m for r in turn["records"] if r["type"] == "messages" for m in r["data"]["messages"]
                               if m["message"] in (0xb5, 0xb6, 0xb7)]
                    if expected:
                        assert len(notices) == 1
                        if player == leader:
                            assert notices[0]["message"] == 0xb6
                        else:
                            assert notices[0]["message"] == 0xb5 and notices[0]["parameters"] == [1 << leader]
                    else:
                        assert not notices
            assert reported[0] == reported[1]


def rejects(host, work):
    (work / "bad.ini").write_bytes(b"[Files]\nSaveFormat=\xff\n")
    (work / "broken.hst").write_bytes(b"broken")
    for args, expected, message in [
        ([], 2, b"usage:"),
        (["x" * 1024], 2, b"command line too long"),
        (["-w", "game.hst"], 2, b"nothing to do"),
        (["-dmpf", "broken.hst"], 2, b"needs a player's turn"),
        (["--ini", "bad.ini", "-g1", "game.hst"], 2, b"can't read"),
        (["--ini", "missing.ini", "-g1", "game.hst"], 2, b"can't read"),
        (["--convert-save"], 2, b"usage:"),
        (["--convert-save", "broken.hst", "out", "--save-format=xml"], 2, b"usage:"),
        (["--convert-save", "broken.hst", "out", "--save-format=json", "--ai-type=6"], 2, b"invalid AI type"),
        (["--convert-save", "broken.hst", "out", "--save-format=json"], 1, b"conversion failed"),
    ]:
        assert message in run(host, work, *args, expected=expected).stderr, args
        assert not (work / "out").exists() and (work / "broken.hst").read_bytes() == b"broken"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", type=Path)
    cases = {"workflow": workflow, "definitions": definitions, "score_victory": score_victory, "rejects": rejects, "batch": batch, "conditional_batch": conditional_batch}
    cases.update(freight_cycle=freight_cycle, fleet_gift=fleet_gift, gate_transit=gate_transit)
    report_cases = ("report_orders", "report_exact_load", "report_percent", "report_fuel_wait")
    parser.add_argument("case", choices=[*cases, *report_cases])
    options = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="stars-host-workflow-") as folder:
        if options.case in report_cases:
            report_orders(options.host.resolve(), Path(folder), options.case)
        else:
            cases[options.case](options.host.resolve(), Path(folder))
