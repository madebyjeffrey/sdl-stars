"""Exercise host turn mechanics from native saves and inspect each player's returned turn."""
import argparse
from copy import deepcopy
from pathlib import Path
import shutil
import tempfile

from host_workflows import read_game, run, write_game
from utf8_fixtures import copy_utf8_fixture

FIXTURE = Path(__file__).resolve().parent / "fixtures/regression/native/oneai1/checkpoints/000"
PLANET, FLEET, SPACE, THING = 1, 2, 4, 8
IDLE, TRANSPORT, COLONIZE, MINE, MERGE, SCRAP = range(6)
LOAD, UNLOAD, LOAD_EXACT, UNLOAD_EXACT, FILL, WAIT, DUNNAGE, SET_AMOUNT, SET_WAYPOINT = range(1, 10)
FREIGHTER, SUPPLIER = 3, 1


def record(rows, kind, identity):
    return next(r["data"] for r in rows if r["type"] == kind and r["data"].get("id") == identity)


def create_roster(host, world, seats):
    world.mkdir()
    copy_utf8_fixture(Path(__file__).resolve().parent / "fixtures/newgame/tiny/humanoid.r1", world / "human.r1")
    lines = ["Campaign", "0 2 2 1304", "0 0 1 1 0 1 0", str(len(seats)), *seats,
             *(["0"] * 6), "1 30", "1 30", "game.xy"]
    (world / "game.def").write_text("\n".join(lines) + "\n", encoding="ascii")
    run(host, world, "-s1304", "-a", "game.def")


def starting_game(host, world, fixture=FIXTURE):
    world.mkdir()
    for name in ("game.hst", "game.xy"):
        shutil.copyfile(fixture / name, world / name)
    game = read_game(host, world, "game.hst")
    for row in game["segments"][-1]["records"]:
        if row["type"] == "player":
            row["data"]["ai"] = 0
    return game


def waypoints(rows, fleet):
    i = next(i for i, r in enumerate(rows) if r["type"] == "fleet" and r["data"] is fleet)
    result = rows[i + 1:i + 1 + fleet["orderCount"]]
    assert len(result) == fleet["orderCount"] and all(r["type"] in ("waypoint", "waypointPosition") for r in result)
    return result


def locate(rows, fleet, coords, planet=-1):
    fleet.update(x=coords[0], y=coords[1], planet=planet)
    wp = waypoints(rows, fleet)[0]
    wp["type"] = "waypoint"
    wp["data"].update(x=coords[0], y=coords[1], objectType=PLANET if planet >= 0 else SPACE,
                      id=planet, task=IDLE, reservedTaskWords=[0] * 5)
    return wp["data"]


def add_leg(rows, fleet, coords, warp, kind=SPACE, target=-1):
    previous = waypoints(rows, fleet)
    i = next(i for i, r in enumerate(rows) if r is previous[-1])
    order = dict(id=target, noAutoTrack=0, objectType=kind, reserved=0, task=IDLE,
                 validTask=1, warp=warp, x=coords[0], y=coords[1])
    rows.insert(i + 1, dict(type="waypointPosition", data=order))
    fleet["orderCount"] += 1


def transport(wp, kind, target, actions):
    wp.update(task=TRANSPORT, objectType=kind, id=target,
              transport=[dict(action=a, quantity=q) for a, q in actions])
    wp.pop("reservedTaskWords", None)


def occupy_salvage_slots(rows, count):
    marker = next(i for i, r in enumerate(rows) if r["type"] == "thing" and "count" in r["data"])
    rows[marker]["data"]["count"] += count
    for index in range(count):
        salvage = dict(id=index, player=0, kind=1, include=1, warp=0, decay=0, moved=0, turn=0,
                       destinationPlanet=1023, maximumMass=10, minerals=[80, 10, 10],
                       x=1008 + 16 * (index % 32), y=1008 + 16 * (index // 32))
        rows.insert(marker + 1 + index, dict(type="thing", data=salvage))


def generate(host, world, year, game=None, *, seed=12345):
    if game is not None:
        write_game(host, world, game)
    run(host, world, f"-s{seed}", "-g1", "game.hst", expected=1)
    packets = []
    for name, player in (("game.hst", -1), ("game.m1", 0), ("game.m2", 1)):
        segment = read_game(host, world, name)["segments"][-1]
        assert (segment["header"]["turn"], segment["header"]["player"]) == (year, player)
        packets.append(segment["records"])
    return packets


def messages(rows, fleet):
    return {m["message"] for r in rows if r["type"] == "messages"
            for m in r["data"]["messages"] if m["goto"] == 0x8000 | fleet}


def fuel_run(host, work, name, fuel, supply, legs, action=DUNNAGE, quantity=0, target=FLEET):
    world = work / name
    game = starting_game(host, world)
    rows = game["segments"][-1]["records"]
    hauler, donor = (record(rows, "fleet", fid) for fid in (FREIGHTER, SUPPLIER))
    start = (hauler["x"] + 8, hauler["y"] + 12)
    for ship, amount in ((hauler, fuel), (donor, supply)):
        locate(rows, ship, start)
        ship["cargo"][4] = amount
    end = start
    for dx, warp in legs:
        end = (end[0] + dx, end[1])
        add_leg(rows, hauler, end, warp)
    wp = waypoints(rows, hauler)[0]["data"]
    transport(wp, target, SUPPLIER if target == FLEET else -1, [(0, 0)] * 4 + [(action, quantity)])
    main, private, _ = generate(host, world, 1, game)
    def state(records):
        h, d = (record(records, "fleet", fid) for fid in (FREIGHTER, SUPPLIER))
        return (h["x"] - start[0], h["cargo"][4], d["cargo"][4], h["orderCount"])
    assert state(main) == state(private)
    return state(main), messages(private, FREIGHTER)


def fuel_policy(host, work):
    # A loaded Teamster supplies the reference cost of its first leg.
    route = [(20, 8)]
    reference, _ = fuel_run(host, work, "reference", 100, 0, route, 0)
    dx, left, donor, count = reference
    assert (dx, donor, count) == (20, 0, 1) and 0 < left < 100
    balanced, notices = fuel_run(host, work, "excess", 100, 0, route)
    assert balanced == (20, 0, left, 1) and 0x2d in notices
    full, _ = fuel_run(host, work, "donor-full", 100, 300, route)
    assert full == (20, left, 300, 1)
    for amount in (0, 100):
        parked, _ = fuel_run(host, work, f"parked-{amount}", amount, 0, [])
        assert parked == (0, 0, amount, 1)
    for name, distance, warp, target, message in (
        ("empty-supply", 20, 8, FLEET, 0x3c), ("empty-space", 20, 8, SPACE, 0x3c),
        ("beyond-capacity", 600, 10, FLEET, 0x3d)
    ):
        waiting, notices = fuel_run(host, work, name, 0, 0, [(distance, warp)], target=target)
        assert waiting == (0, 0, 0, 2) and message in notices, (name, waiting, notices)
    filled, _ = fuel_run(host, work, "wait-percent", 0, 300, route, WAIT, 50)
    assert filled == (20, 225 - (100 - left), 75, 1)
    empty, _ = fuel_run(host, work, "wait-empty", 0, 0, route, WAIT, 50)
    assert empty == (0, 0, 0, 2)
    # Warp zero leaves the pending leg in place even with all its fuel aboard.
    parked, notices = fuel_run(host, work, "paused-leg", 100, 0, [(20, 0)], 0)
    assert parked == (0, 100, 0, 2) and not notices & {0x27, 0x8b}

    # A warp-10 accident destroys the unsafe Fuel Transport. The surviving
    # Scout can cover its short leg for no fuel. The loaded Medium Freighter
    # keeps only its share of the fuel before spending it for the year's move.
    for name, distance, tender, expected_fuel, order_count in (
        ("light-scout-alone", 1, False, 0, 1), ("light-scout-survives", 1, True, 0, 1),
        ("freighter-one-year-leg", 100, True, 302, 1), ("freighter-long-leg", 660, True, 302, 2),
    ):
        world = work / name
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        player = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 0)
        player["technology"] = [26] * 6
        light = distance == 1
        mover = next(r["data"] for r in rows if r["type"] == "design" and r["data"]["name"]["text"] == "Teamster")
        mover.update(hull=4 if light else 1, slots=[dict(category=1, item=9 if light else 7, count=1)])
        ship = record(rows, "fleet", FREIGHTER)
        if tender:
            tanker = next(r["data"] for r in rows if r["type"] == "design" and r["data"]["name"]["text"] == "Armed Probe")
            tanker.update(hull=25, slots=[dict(category=1, item=6, count=1)], built=2, existing=2)
            ship["ships"][tanker["designId"]] = 1
        start = 1460, 1400
        locate(rows, ship, start)
        cargo = 0 if light else 210
        ship["cargo"] = [cargo, 0, 0, 0, 0 if light else 1200]
        add_leg(rows, ship, (start[0] + distance, start[1]), 10)
        main, private, _ = generate(host, world, 1, game, seed=11)
        for packet in (main, private):
            survivor = record(packet, "fleet", FREIGHTER)
            assert (survivor["x"], survivor["y"], survivor["orderCount"]) == (
                start[0] + min(distance, 100), start[1], order_count), (name, survivor)
            assert survivor["cargo"] == [cargo, 0, 0, 0, expected_fuel], (name, survivor)
            assert survivor["ships"][mover["designId"]] == sum(survivor["ships"]) == 1
        assert messages(private, FREIGHTER) & {0x27, 0x8b, 0xdf} == ({0xdf} if tender else set()), name


def optimal_pickup(host, work):
    route = [(20, 8), (16, 8)]
    control, _ = fuel_run(host, work, "exact", 0, 200, route, LOAD_EXACT, 100)
    assert control[0] == 20 and control[2:] == (100, 2)
    optimal, notices = fuel_run(host, work, "optimal", 0, 200, route)
    assert optimal[0] == control[0] and 0 < optimal[2] < 200 and optimal[3] == 2, (control, optimal, notices)


def cargo_policy(host, work):
    # The other fleet's hold and the freighter's hold are both visible to the owner.
    # The colony ship has room for 25 kT. Dunnage fills space left by explicit orders.
    cases = (
        ("reserve-load", [0, 0, 0], [19, 6, 0], [(SET_WAYPOINT, 6), (SET_AMOUNT, 4), (0, 0)], [13, 4, 0]),
        ("reserve-unload", [12, 4, 0], [0, 4, 0], [(SET_WAYPOINT, 7), (SET_AMOUNT, 1), (0, 0)], [5, 1, 0]),
        ("reserve-short", [3, 0, 0], [0, 0, 0], [(SET_WAYPOINT, 9), (0, 0), (0, 0)], [0, 0, 0]),
        ("short-stock", [0, 0, 0], [5, 0, 0], [(SET_AMOUNT, 12), (0, 0), (0, 0)], [5, 0, 0]),
        ("dunnage", [0, 0, 0], [25, 10, 0], [(DUNNAGE, 0), (LOAD_EXACT, 10), (0, 0)], [15, 10, 0]),
        ("dunnage-empty", [0, 0, 0], [0, 6, 0], [(DUNNAGE, 0), (LOAD_EXACT, 6), (0, 0)], [0, 6, 0]),
    )
    for name, initial, stock, actions, expected in cases:
        world = work / name
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        hauler, source = (record(rows, "fleet", fid) for fid in (2, FREIGHTER))
        coords = (hauler["x"] + 8, hauler["y"] + 12)
        wp = locate(rows, hauler, coords)
        locate(rows, source, coords)
        hauler["cargo"][:3], source["cargo"][:3] = initial, stock
        transport(wp, FLEET, FREIGHTER, actions + [(0, 0)] * 2)
        main, private, _ = generate(host, world, 1, game)
        for packet in (main, private):
            aboard = record(packet, "fleet", 2)["cargo"][:3]
            remaining = record(packet, "fleet", FREIGHTER)["cargo"][:3]
            assert aboard == expected, (name, aboard, expected)
            assert remaining == [s + a - b for s, a, b in zip(stock, initial, aboard)]
        if name == "short-stock":
            assert 0x121 in messages(private, 2)


def bulk_trip(host, world, ships, action, percent):
    game = starting_game(host, world)
    rows = game["segments"][-1]["records"]
    fleet = record(rows, "fleet", FREIGHTER)
    design = next(r["data"] for r in rows if r["type"] == "design" and r["data"]["name"]["text"] == "Teamster")
    fleet["ships"][design["designId"]] = ships
    design["built"] = design["existing"] = ships
    fleet["cargo"][4] = 450 * ships
    planet = record(rows, "planet", fleet["planet"])
    planet["minerals"][0] = 180000
    home = fleet["x"], fleet["y"]
    pickup = locate(rows, fleet, home, planet["id"])
    transport(pickup, PLANET, planet["id"], [(action, percent)] + [(0, 0)] * 4)
    add_leg(rows, fleet, (home[0] + 4, home[1]), 2)
    add_leg(rows, fleet, home, 2, PLANET, planet["id"])
    delivery = waypoints(rows, fleet)[-1]
    delivery["type"] = "waypoint"
    transport(delivery["data"], PLANET, planet["id"], [(UNLOAD, 0)] + [(0, 0)] * 4)
    balance = []
    for year in (1, 2):
        main, private, _ = generate(host, world, year, game if year == 1 else None)
        aboard = record(main, "fleet", FREIGHTER)
        for packet in (main, private):
            reported = record(packet, "fleet", FREIGHTER)
            assert (reported["x"], reported["y"]) == ((home[0] + 4, home[1]) if year == 1 else home)
            assert reported["cargo"] == aboard["cargo"] and reported["ships"] == fleet["ships"]
            assert record(packet, "planet", planet["id"])["minerals"] == record(main, "planet", planet["id"])["minerals"]
        balance.append((aboard["cargo"][0], record(main, "planet", planet["id"])["minerals"][0]))
    return balance


def bulk_freight(host, work):
    # The 210 kT Teamster crosses 65,535 kT at 313 hulls. Also check a large
    # fleet whose capacity is an exact multiple of 100 and a single-ship control.
    for ships in (1, 312, 320):
        idle = bulk_trip(host, work / f"idle-{ships}", ships, 0, 0)
        for action, percent in ((LOAD, 0), (FILL, 100), (WAIT, 50)):
            outbound, returned = bulk_trip(host, work / f"{ships}-{action}", ships, action, percent)
            expected = 210 * ships * (percent or 100) // 100
            assert outbound == (expected, idle[0][1] - expected)
            assert returned[0] == 0 and returned == idle[1]


def bulk_threshold(host, work):
    all_ore = bulk_trip(host, work / "all", 313, LOAD, 0)[0][0]
    assert all_ore == 313 * 210
    filled = bulk_trip(host, work / "fill", 313, FILL, 100)[0][0]
    waited = bulk_trip(host, work / "wait", 313, WAIT, 50)[0][0]
    assert (filled, waited) == (all_ore, all_ore // 2), (all_ore, filled, waited)


def extend_scout_roster(rows, total):
    player = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 0)
    first = player["fleetCount"]
    assert first == 6 and first < total <= 512
    scout = record(rows, "fleet", 0)
    waypoint, = waypoints(rows, scout)
    extra = []
    for fid in range(first, total):
        clone = deepcopy(scout)
        clone["id"] = fid
        extra.extend((dict(type="fleet", data=clone), deepcopy(waypoint)))
    insertion = next(i for i, r in enumerate(rows) if r["type"] == "fleet" and r["data"]["id"] == 512)
    rows[insertion:insertion] = extra
    design = next(r["data"] for r in rows if r["type"] == "design" and r["data"]["designId"] == 0)
    design["existing"] += total - first
    design["built"] += total - first
    player["fleetCount"] = total
    return list(range(first, total))


def convoy_positions(host, world, count, leader_first):
    game = starting_game(host, world)
    rows = game["segments"][-1]["records"]
    chain = extend_scout_roster(rows, 6 + count)
    if leader_first:
        chain.reverse()
    scout = record(rows, "fleet", 0)
    start = scout["x"] + 15, scout["y"] + 10
    finish = start[0] + 8, start[1]
    for i, fid in enumerate(chain):
        fleet = record(rows, "fleet", fid)
        wp = locate(rows, fleet, start)
        if i + 1 == len(chain):
            add_leg(rows, fleet, finish, 4)
        else:
            wp.update(id=chain[i + 1], objectType=FLEET)
    main, own, _ = generate(host, world, 1, game)

    def positions(packet):
        ships = (record(packet, "fleet", fid) for fid in chain)
        return [(fleet["x"], fleet["y"]) for fleet in ships]

    actual = positions(main)
    assert actual == positions(own) and actual[-1] == finish
    return [xy == finish for xy in actual]


def convoy_follow(host, work):
    for count in (4, 9):
        for first in (True, False):
            assert all(convoy_positions(host, work / f"{count}-{first}", count, first))


def long_convoy_follow(host, work):
    # Changing fleet ID order must not change a convoy's journey.
    by_id = [convoy_positions(host, work / str(first), 12, first) for first in (True, False)]
    assert all(all(arrived) for arrived in by_id), by_id

    # A closed loop has no lead waypoint to propagate.
    world = work / "cycle"
    game = starting_game(host, world)
    rows = game["segments"][-1]["records"]
    first, second = extend_scout_roster(rows, 8)
    scout = record(rows, "fleet", 0)
    coords = scout["x"] + 15, scout["y"] + 10
    for fid, target in ((first, second), (second, first)):
        locate(rows, record(rows, "fleet", fid), coords).update(id=target, objectType=FLEET)
    main, own, _ = generate(host, world, 1, game)
    for packet in (main, own):
        for fid in (first, second):
            follower = record(packet, "fleet", fid)
            assert (follower["x"], follower["y"], follower["orderCount"]) == (*coords, 1)


def pursuit_boundaries(host, work):
    start = (1450, 1400)
    destination = (1458, 1400)
    for name, target, explicit, move, fuel, notice in (
        ("missing-standing-target", 1023, False, False, 450, 0x138),
        ("stationary-target", 1, False, False, 450, 0x138),
        ("saved-coordinate", 1023, True, False, 444, 0x4e),
        ("moving-target", 1, False, True, 444, 0x137),
    ):
        world = work / name
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        ship = record(rows, "fleet", FREIGHTER)
        waypoint = locate(rows, ship, start)
        ship["cargo"][4] = 450
        if target == 1:
            leader = record(rows, "fleet", target)
            locate(rows, leader, start)
            if move:
                add_leg(rows, leader, destination, 4)
        if explicit:
            add_leg(rows, ship, destination, 4, FLEET, target)
        else:
            waypoint.update(objectType=FLEET, id=target)
        main, owner, _ = generate(host, world, 1, game, seed=11)
        expected = destination if explicit or move else start
        for packet in (main, owner):
            saved = record(packet, "fleet", FREIGHTER)
            assert (saved["x"], saved["y"], saved["orderCount"], saved["cargo"][4]) == (*expected, 1, fuel)
            order, = waypoints(packet, saved)
            assert order["data"]["objectType"] == SPACE
        assert messages(owner, FREIGHTER) & {0x4e, 0x137, 0x138} == {notice}

    for fuel in (1, 2):
        world = work / f"rounded-fuel-{fuel}"
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        ship = record(rows, "fleet", FREIGHTER)
        design = next(r["data"] for r in rows if r["type"] == "design" and r["data"]["name"]["text"] == "Teamster")
        design["slots"][0]["item"] = 1  # Quick Jump 5.
        ship["cargo"][4] = fuel
        locate(rows, ship, start)
        add_leg(rows, ship, (1455, 1400), 2)
        for year, x, count in ((1, 1454, 2), (2, 1455, 1)):
            main, owner, _ = generate(host, world, year, game if year == 1 else None)
            for packet in (main, owner):
                saved = record(packet, "fleet", FREIGHTER)
                assert (saved["x"], saved["y"], saved["orderCount"]) == (x, 1400, count)
            assert not messages(owner, FREIGHTER) & {0x27, 0x8b}

    for relay_id in (1, 4):
        world = work / f"radiating-pursuit-{relay_id}"
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        ship, relay, leader = (record(rows, "fleet", fid) for fid in (FREIGHTER, relay_id, 0))
        for fleet, x, fuel in ((ship, 1450, 450), (relay, 1456, 50), (leader, 1462, 50)):
            locate(rows, fleet, (x, 1400))
            fleet["cargo"][4] = fuel
        player = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 0)
        player["technology"] = [26] * 6
        for key, value in (("environment", 40), ("environmentMinimum", 25), ("environmentMaximum", 55)):
            player[key][2] = value
        design = next(r["data"] for r in rows if r["type"] == "design" and r["data"]["name"]["text"] == "Teamster")
        design["slots"][0]["item"] = 10  # Radiating Hydro Ram Scoop.
        ship["cargo"][3] = 100
        add_leg(rows, leader, (1532, 1400), 4)
        add_leg(rows, relay, (1462, 1400), 6, FLEET, 0)
        add_leg(rows, ship, (1456, 1400), 5, FLEET, relay_id)
        main, owner, _ = generate(host, world, 1, game)
        for packet in (main, owner):
            saved = record(packet, "fleet", FREIGHTER)
            assert (saved["x"], saved["y"], saved["cargo"][3], saved["orderCount"]) == (1475, 1400, 77, 2)
        notices = [m["parameters"] for r in owner if r["type"] == "messages" for m in r["data"]["messages"]
                   if m["message"] == 0x74 and m["goto"] == 0x8000 | FREIGHTER]
        assert notices == [[23, FREIGHTER]]

    # An ally's jump freezes pursuit at the departure gate. The normal
    # movement control keeps updating the same fleet waypoint.
    for gate in (False, True):
        world = work / ("gate-departure" if gate else "normal-departure")
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        diplomacy(rows)
        for row in rows:
            if row["type"] == "player":
                row["data"]["technology"] = [12] * 6
        for seat in range(2):
            station_slots(rows, seat)[0].update(item=2, count=1)
        ship, target, destination = (record(rows, "fleet", fid) for fid in (FREIGHTER, 512, 0))
        origin = target["x"], target["y"]
        locate(rows, ship, (origin[0] - 8, origin[1]))
        ship["cargo"][4] = 450
        if gate:
            target_dest = destination["x"], destination["y"]
            add_leg(rows, target, target_dest, 11, PLANET, destination["planet"])
        else:
            target_dest = origin[0] + 12, origin[1]
            target["cargo"][4] = 50
            add_leg(rows, target, target_dest, 4)
        add_leg(rows, ship, origin, 5, FLEET, target["id"])
        main, owner, _ = generate(host, world, 1, game)
        arrived = record(main, "fleet", target["id"])
        assert (arrived["x"], arrived["y"]) == target_dest
        for packet in (main, owner):
            saved = record(packet, "fleet", FREIGHTER)
            assert (saved["x"], saved["y"], saved["orderCount"]) == (*(origin if gate else target_dest), 1)
            assert saved["planet"] == (target["planet"] if gate else -1)


def removed_mine_waypoint(host, work):
    # A fast scout exhausts a speed trap before a later freighter reaches
    # the saved object waypoint. The slower freighter still reaches its point.
    for exhausts in (False, True):
        world = work / ("exhausted" if exhausts else "intact")
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        diplomacy(rows, False)
        origin, center = (1450, 1400), (1455, 1400)
        scout, freighter = (record(rows, "fleet", fid) for fid in (1, FREIGHTER))
        locate(rows, freighter, origin)
        freighter["cargo"][4] = 450
        if exhausts:
            locate(rows, scout, origin)
            add_leg(rows, scout, (1531, 1400), 9)
        marker = next(i for i, r in enumerate(rows) if r["type"] == "thing" and "count" in r["data"])
        rows[marker]["data"]["count"] += 1
        rows.insert(marker + 1, dict(type="thing", data=dict(id=0, player=1, kind=0, x=center[0], y=center[1], mines=4,
                                                             playerMask=3, mineType=2, detonateFlag=0, currentPlayerMask=3, turn=0)))
        add_leg(rows, freighter, center, 3, THING, 512)
        main, owner, _ = generate(host, world, 1, game, seed=11)
        for packet in (main, owner):
            saved = record(packet, "fleet", FREIGHTER)
            assert (saved["x"], saved["y"], saved["orderCount"], saved["cargo"][4]) == (*center, 1, 448)
            assert saved["damage"] == freighter["damage"]
        assert any(r["type"] == "thing" and r["data"].get("kind") == 0 for r in main) == (not exhausts)
        assert (0xc5 in messages(owner, 1)) == exhausts
        assert 0x4e in messages(owner, FREIGHTER)


def wormhole_roundtrip(host, work):
    def pair(rows):
        holes = {r["data"]["id"]: r["data"] for r in rows
                 if r["type"] == "thing" and r["data"].get("kind") == 2}
        first = holes[0]
        second = holes[first["partner"] & 0x1ff]
        assert second["partner"] == (2 << 13) | first["id"]
        return first, second

    for name, navigate in (("object", True), ("coordinates", False)):
        world = work / name
        game = starting_game(host, world)
        years = (1, 2) if navigate else (1,)
        for year in years:
            if year == 2:
                game = read_game(host, world, "game.hst")
            rows = game["segments"][-1]["records"]
            entry, exit_hole = pair(rows)
            if year == 2:
                entry, exit_hole = exit_hole, entry
            ship = record(rows, "fleet", FREIGHTER)
            if year == 1:
                entry["playerMask"] |= 1
                locate(rows, ship, (entry["x"] - 2, entry["y"]))
            dest = entry["x"], entry["y"]
            target = (2 << 13) | entry["id"] if navigate else -1
            add_leg(rows, ship, dest, 8, THING if navigate else SPACE, target)
            expected = (exit_hole["x"], exit_hole["y"]) if navigate else dest
            main, private, _ = generate(host, world, year, game)
            for packet in (main, private):
                arrived = record(packet, "fleet", FREIGHTER)
                assert (arrived["x"], arrived["y"]) == expected and arrived["orderCount"] == 1, (name, year, arrived)
            for hole in pair(main):
                assert bool(hole["travelMask"] & 1) == navigate
            if navigate:
                # Later player segments contain updates to previously observed objects.
                reported = [r["data"] for r in private if r["type"] == "thing" and r["data"].get("kind") == 2]
                assert any(p["id"] == exit_hole["id"] and p["travelMask"] & 1 for p in reported)

    world = work / "nearby-partner"
    game = starting_game(host, world)
    entry, exit_hole = pair(game["segments"][-1]["records"])
    # Neither end can clear the 70-light-year partner separation within
    # a minor move. The host must retain the best position it sampled.
    entry.update(x=1300, y=1300, lastMove=0, stability=0)
    exit_hole.update(x=1331, y=1300, lastMove=0, stability=0)
    main, _, _ = generate(host, world, 1, game)
    assert [(hole["x"], hole["y"], hole["lastMove"]) for hole in pair(main)] == [(1292, 1298, 1), (1343, 1301, 1)]


def freight_relay(host, work):
    for resupply in (False, True):
        world = work / ("delivery" if resupply else "waiting")
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        ship, supplier = (record(rows, "fleet", fid) for fid in (FREIGHTER, 2))
        home = ship["planet"]
        site = record(rows, "planet", home)
        site["minerals"][:3] = [6, 6, 3]
        site["installation"]["mines"] = 0
        supplier["cargo"][:3] = [15, 0, 0]
        start = ship["x"], ship["y"]
        finish = start[0] + 12, start[1]
        wp = locate(rows, ship, start, home)
        transport(wp, PLANET, home, [(WAIT, 10), (SET_WAYPOINT, 4), (DUNNAGE, 0)] + [(0, 0)] * 2)
        add_leg(rows, ship, finish, 4)
        add_leg(rows, ship, start, 4, PLANET, home)
        back = waypoints(rows, ship)[-1]
        back["type"] = "waypoint"
        transport(back["data"], PLANET, home, [(UNLOAD, 0)] * 3 + [(0, 0)] * 2)
        for year in range(1, 5):
            if resupply and year == 2:
                game = read_game(host, world, "game.hst")
                rows = game["segments"][-1]["records"]
                supplier = record(rows, "fleet", 2)
                transport(locate(rows, supplier, start, home), PLANET, home, [(UNLOAD, 0)] + [(0, 0)] * 4)
            main, owner, _ = generate(host, world, year, game)
            game = None
            waiting = not resupply or year == 1
            away = resupply and year == 2
            if waiting:
                expected, stock = ([6, 2, 0], start, 3), [0, 4, 3]
            elif away:
                expected, stock = ([21, 2, 3], finish, 2), [0, 4, 0]
            else:
                expected, stock = ([0, 0, 0], start, 1), [21, 6, 3]
            for packet in (main, owner):
                fleet = record(packet, "fleet", FREIGHTER)
                assert (fleet["cargo"][:3], (fleet["x"], fleet["y"]), fleet["orderCount"]) == expected
                surface = record(packet, "planet", home)["minerals"][:3]
                assert surface == stock
                if waiting:
                    assert waypoints(packet, fleet)[0]["data"]["task"] == TRANSPORT


def named_supplier_wait(host, work):
    world = work / "fleet-depot"
    game = starting_game(host, world)
    rows = game["segments"][-1]["records"]
    ship, supplier = (record(rows, "fleet", fid) for fid in (FREIGHTER, 2))
    supplier["cargo"][:3] = [6, 0, 0]
    start = ship["x"], ship["y"]
    wp = locate(rows, ship, start, ship["planet"])
    transport(wp, FLEET, 2, [(WAIT, 10)] + [(0, 0)] * 4)
    add_leg(rows, ship, (start[0] + 12, start[1]), 4)
    first, owner, _ = generate(host, world, 1, game)
    for packet in (first, owner):
        assert record(packet, "fleet", FREIGHTER)["cargo"][0] == 6
        assert record(packet, "fleet", 2)["cargo"][0] == 0
    current = waypoints(first, record(first, "fleet", FREIGHTER))[0]["data"]
    assert current["task"] == TRANSPORT and current["transport"][0] == {"action": WAIT, "quantity": 10}
    main, private, _ = generate(host, world, 2)
    for packet in (main, private):
        fleet = record(packet, "fleet", FREIGHTER)
        observed = (current["objectType"], current["id"], fleet["cargo"][0], (fleet["x"], fleet["y"]))
        assert observed == (FLEET, 2, 6, start), observed


def orbital_depot(host, work):
    # The fleet named in the order is a stationary scout with no cargo hold.
    # At its owner's world, minerals and passengers are exchanged with the planet.
    balances = {}
    for name, action in (("idle", IDLE), ("load", LOAD_EXACT), ("unload", UNLOAD_EXACT)):
        world = work / name
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        hauler = record(rows, "fleet", FREIGHTER)
        home = hauler["planet"]
        hauler["cargo"][:4] = [10, 0, 0, 10]
        main, _, _ = generate(host, world, 1, game)
        scout = record(main, "fleet", 0)
        assert scout["planet"] == home and scout["hereAllTurn"]
        game = read_game(host, world, "game.hst")
        rows = game["segments"][-1]["records"]
        hauler = record(rows, "fleet", FREIGHTER)
        wp = locate(rows, hauler, (hauler["x"], hauler["y"]), home)
        if action != IDLE:
            transport(wp, FLEET, 0, [(action, 6), (0, 0), (0, 0), (action, 8), (0, 0)])
        main, owner, _ = generate(host, world, 2, game)
        sign = {"load": 1, "unload": -1, "idle": 0}[name]
        for packet in (main, owner):
            ship = record(packet, "fleet", FREIGHTER)
            assert ship["cargo"][:4] == [10 + sign * 6, 0, 0, 10 + sign * 8], (name, ship["cargo"])
            assert record(packet, "fleet", 0)["cargo"][:4] == [0] * 4
        balances[name] = record(main, "planet", home)["minerals"]
        assert record(owner, "planet", home)["minerals"] == balances[name]
        if action != IDLE:
            expected = {0x2b, 0x2c} if action == LOAD_EXACT else {0x2d, 0x2e}
            assert expected <= messages(owner, FREIGHTER)
    assert balances["load"][0] + 6 == balances["idle"][0] == balances["unload"][0] - 6
    assert balances["load"][3] < balances["idle"][3] < balances["unload"][3]


def fleet_tasks(host, work):
    cases = (
        ("colonize-empty-space", 2, SPACE, COLONIZE, 0x51),
        ("mine-empty-space", 5, SPACE, MINE, 0x77),
        ("mine-without-robots", FREIGHTER, PLANET, MINE, 0x75),
        ("mine-inhabited", 5, PLANET, MINE, 0x76),
        ("merge-at-planet", FREIGHTER, PLANET, MERGE, 0xf5),
        ("merge-foreign", FREIGHTER, FLEET, MERGE, 0xf6),
        ("merge-own", FREIGHTER, FLEET, MERGE, 0xf7),
        ("colonists-to-space", FREIGHTER, SPACE, TRANSPORT, 0x165),
        ("set-colonists-in-space", FREIGHTER, SPACE, TRANSPORT, 0x165),
        ("colonists-to-foreign-fleet", FREIGHTER, FLEET, TRANSPORT, 0x155),
        ("colonists-to-fortified-world", FREIGHTER, PLANET, TRANSPORT, 0x135),
        ("load-foreign-fleet", FREIGHTER, FLEET, TRANSPORT, 0x120),
        ("load-foreign-planet", FREIGHTER, PLANET, TRANSPORT, 0x11f),
        ("load-from-wormhole", FREIGHTER, THING, TRANSPORT, 0x11e),
    )
    for name, fid, kind, task, notice in cases:
        world = work / name
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        ship = record(rows, "fleet", fid)
        target_fleet = SUPPLIER if name == "merge-own" else 512
        other = record(rows, "fleet", target_fleet)
        x, y = ship["x"] + 8, ship["y"] + 12
        planet = ship["planet"] if kind == PLANET else -1
        if name in ("colonists-to-fortified-world", "load-foreign-planet"):
            planet = other["planet"]
        if planet >= 0:
            mark = next(r["data"] for r in rows if r["type"] == "fleet" and r["data"]["planet"] == planet)
            x, y = mark["x"], mark["y"]
        target = planet if kind == PLANET else -1
        if kind == THING:
            worm = next(r["data"] for r in rows if r["type"] == "thing" and r["data"].get("kind") == 2)
            x, y, target = worm["x"], worm["y"], (2 << 13) | worm["id"]
        if kind == FLEET:
            target = target_fleet
            locate(rows, other, (x, y))
        wp = locate(rows, ship, (x, y), planet)
        if task == TRANSPORT:
            ship["cargo"][:4] = [0, 0, 0, 5]
            action = SET_AMOUNT if name == "set-colonists-in-space" else UNLOAD
            actions = [(LOAD_EXACT, 5), (0, 0), (0, 0), (0, 0), (0, 0)] if name.startswith("load-") else [
                (0, 0), (0, 0), (0, 0), (action, 0), (0, 0)]
            transport(wp, kind, target, actions)
        else:
            wp.update(task=task, objectType=kind, id=target)
        main, private, _ = generate(host, world, 1, game)
        recipient = target if name == "merge-own" else fid
        assert notice in messages(private, recipient), (name, notice, messages(private, recipient))
        for packet in (main, private):
            if name == "merge-own":
                assert not any(r["type"] == "fleet" and r["data"]["id"] == fid for r in packet)
                assert sum(record(packet, "fleet", target)["ships"]) == 2
            else:
                surviving = record(packet, "fleet", fid)
                assert surviving["ships"] == ship["ships"] and surviving["cargo"][:4] == ship["cargo"][:4]
                assert waypoints(packet, surviving)[0]["data"]["task"] == IDLE, name


def diplomacy(rows, friendly=True):
    for r in rows:
        if r["type"] == "player":
            p = r["data"]
            relation = int(friendly)
            p.update(relationCount=2, relations=[0, relation] if p["player"] == 0 else [relation, 0])


def station_slots(rows, player):
    bases = [r["data"] for r in rows if r["type"] == "design" and r["data"]["designId"] == 16]
    assert len(bases) == 2
    return [s for s in bases[player]["slots"] if s["category"] == 512]


def gate_network(host, work):
    # Two 150/600 gates link the homeworlds. Non-Traveler fleets leave cargo behind.
    cases = (
        ("own-minerals", False, [8, 2, 1, 0], True, 0xec),
        ("own-colonists", False, [0, 0, 0, 4], True, 0xed),
        ("own-mixed", False, [8, 2, 1, 4], True, 0xee),
        ("friendly-minerals", True, [8, 2, 1, 0], True, 0xec),
        ("friendly-traveler", True, [8, 2, 1, 4], True, None),
        ("friendly-colonists", True, [0, 0, 0, 4], False, 0x15e),
        ("blocked-source", True, [0] * 4, False, 0xe6),
        ("blocked-arrival", False, [0] * 4, False, 0xe5),
        ("no-source-gate", False, [0] * 4, False, 0xde),
        ("no-arrival-gate", False, [0] * 4, False, 0xe2),
        ("overweight", False, [0] * 4, False, 0xe4),
        ("coordinates", False, [0] * 4, True, None),
        ("empty-space", False, [0] * 4, False, 0x147),
    )
    for name, foreign_start, cargo, travels, notice in cases:
        world = work / name
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        diplomacy(rows, not name.startswith("blocked"))
        for seat in (0, 1):
            for r in rows:
                if r["type"] == "player" and r["data"]["player"] == seat:
                    r["data"]["technology"] = [26 if name == "overweight" else 12] * 6
                    if seat == 0 and name == "friendly-traveler":
                        r["data"]["attributes"][14] = 7  # Interstellar Traveler.
            slot = station_slots(rows, seat)[0]
            missing = "no-source-gate" if seat == 0 else "no-arrival-gate"
            slot.update(item=0 if name == "overweight" else 2, count=int(name != missing))
        homes = [record(rows, "fleet", i) for i in (0, 512)]
        src, dst = homes[::-1] if foreign_start else homes
        coords = (dst["x"], dst["y"] + int(name == "empty-space"))
        ship = record(rows, "fleet", FREIGHTER)
        if name == "overweight":
            design = next(r["data"] for r in rows if r["type"] == "design" and r["data"]["name"]["text"] == "Teamster")
            # A 510 kT Super Freighter exceeds five times the gate's rating.
            design.update(hull=3, slots=[dict(category=1, item=6, count=3),
                                         dict(category=2, item=1, count=2),
                                         dict(category=8, item=7, count=5),
                                         dict(category=0, item=0, count=0)])
        ship["cargo"][:4] = cargo
        locate(rows, ship, (src["x"], src["y"]), src["planet"])
        fixed = name in ("coordinates", "empty-space")
        add_leg(rows, ship, coords, 11, SPACE if fixed else PLANET, -1 if fixed else dst["planet"])
        main, private, foreign = generate(host, world, 1, game)
        for packet in (main, private):
            returned = record(packet, "fleet", FREIGHTER)
            assert returned["planet"] == (dst["planet"] if travels else src["planet"]), (name, returned)
            assert returned["cargo"][:4] == ([0] * 4 if travels and name != "friendly-traveler" else cargo), (name, returned)
        if notice:
            assert notice in messages(private, FREIGHTER), (name, messages(private, FREIGHTER))
        if name == "friendly-minerals":
            delivered = record(foreign, "planet", src["planet"])["minerals"]
            assert delivered == record(main, "planet", src["planet"])["minerals"]
            assert notice in {m["message"] for r in foreign if r["type"] == "messages"
                              for m in r["data"]["messages"] if m["goto"] == src["planet"]}
        elif name == "friendly-traveler":
            assert not messages(private, FREIGHTER) & {0xec, 0xed, 0xee, 0x15e}


def deep_space_jumpgate(host, work):
    for equipped in (False, True):
        world = work / ("mobile-gate" if equipped else "ordinary-scout")
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        diplomacy(rows)
        for r in rows:
            if r["type"] == "player":
                r["data"]["technology"] = [26] * 6
        station_slots(rows, 1)[0].update(item=2, count=1)  # 150 kT / 600 ly.
        scout, destination = (record(rows, "fleet", i) for i in (0, 512))
        if equipped:
            design = next(r["data"] for r in rows if r["type"] == "design" and r["data"]["name"]["text"] == "Armed Probe")
            design["slots"][2].update(category=4096, item=9, count=1)  # Jump Gate in the Scout's general-purpose bay.
        start = (destination["x"] + 10, destination["y"] + 10)
        locate(rows, scout, start)
        add_leg(rows, scout, (destination["x"], destination["y"]), 11, PLANET, destination["planet"])
        main, private, _ = generate(host, world, 1, game)
        for packet in (main, private):
            arrived = record(packet, "fleet", scout["id"])
            assert arrived["planet"] == (destination["planet"] if equipped else -1), (equipped, arrived)
            assert [arrived["x"], arrived["y"]] == ([destination["x"], destination["y"]] if equipped else list(start))
            assert arrived["ships"] == scout["ships"] and arrived["orderCount"] == (1 if equipped else 2)
        assert (0xde in messages(private, scout["id"])) == (not equipped)


def engine_hazards(host, work):
    # Safe warp-ten engines preserve all ships. The radiating scoop harms
    # susceptible passengers, with high-radiation and immune controls.
    for name, engine, warp, radiation, casualties in (
        ("interspace", 7, 10, (50, 25, 75), 0), ("trans-star", 9, 10, (50, 25, 75), 0),
        ("enigma", 8, 10, (50, 25, 75), 0), ("mizer-scoop", 14, 10, (50, 25, 75), 0),
        ("galaxy-scoop", 15, 10, (50, 25, 75), 0),
        ("susceptible", 10, 6, (40, 25, 55), 23), ("high", 10, 6, (89, 80, 98), 0),
        ("single-passenger", 10, 6, (40, 25, 55), 1),
        ("immune", 10, 6, (-1, -1, -1), 0),
    ):
        world = work / name
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        player = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 0)
        player["technology"] = [26] * 6
        for key, value in zip(("environment", "environmentMinimum", "environmentMaximum"), radiation):
            player[key][2] = value
        design = next(r["data"] for r in rows if r["type"] == "design" and r["data"]["name"]["text"] == "Teamster")
        design["slots"][0]["item"] = engine
        ship = record(rows, "fleet", FREIGHTER)
        start = ship["x"] + 6, ship["y"] + 10
        end = start[0] + 12, start[1]
        locate(rows, ship, start)
        passengers = 1 if name == "single-passenger" else 100
        ship["cargo"][3:5] = [passengers, 450]
        add_leg(rows, ship, end, warp)
        main, private, _ = generate(host, world, 1, game)
        for packet in (main, private):
            arrived = record(packet, "fleet", FREIGHTER)
            assert (arrived["x"], arrived["y"], arrived["orderCount"]) == (*end, 1), (name, arrived)
            assert arrived["ships"] == ship["ships"] and arrived["cargo"][3] == passengers - casualties, (name, arrived)
        notices = [m["parameters"] for r in private if r["type"] == "messages" for m in r["data"]["messages"]
                   if m["message"] == 0x74 and m["goto"] == 0x8000 | FREIGHTER]
        assert notices == ([[casualties, FREIGHTER]] if casualties else []), (name, notices)

    for name, seed, count, warp, cheap, remaining, notice in (
        ("reactor-loss", 11, 1, 10, False, 0, 0xe1),
        ("one-ship-lost", 5, 20, 10, False, 19, 0xdf),
        ("two-ships-lost", 1, 20, 10, False, 18, 0xe0),
        ("no-ship-lost", 4, 20, 10, False, 20, None),
        ("balky-engines", 11, 1, 8, True, 1, 0xf2),
        ("engines-engage", 1, 1, 8, True, 1, None),
    ):
        world = work / name
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        player = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 0)
        player["technology"] = [26] * 6
        if cheap:
            player["traits"] |= 1 << 8  # Cheap Engines.
        design = next(r["data"] for r in rows if r["type"] == "design" and r["data"]["name"]["text"] == "Teamster")
        design["slots"][0]["item"] = 6  # Trans-Galactic Drive, rated for warp 9.
        design.update(built=count, existing=count)
        ship = record(rows, "fleet", FREIGHTER)
        ship["ships"][3], ship["cargo"][4] = count, 450 * count
        start = ship["x"] + 6, ship["y"] + 10
        end = start[0] + 12, start[1]
        locate(rows, ship, start)
        add_leg(rows, ship, end, warp)
        main, private, _ = generate(host, world, 1, game, seed=seed)
        for packet in (main, private):
            survivors = [r["data"] for r in packet if r["type"] == "fleet" and r["data"]["id"] == FREIGHTER]
            assert len(survivors) == bool(remaining), (name, survivors)
            if survivors:
                returned, = survivors
                expected = (*start, 2) if notice == 0xf2 else (*end, 1)
                assert (returned["x"], returned["y"], returned["orderCount"]) == expected
                assert sum(returned["ships"]) == remaining
        assert messages(private, FREIGHTER) & {0xdf, 0xe0, 0xe1, 0xf2} == ({notice} if notice else set())

    for engines, distance, notice in ((1, 0, 0x27), (3, 28, 0x8b)):
        world = work / f"fuel-starved-{engines}"
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        player = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 0)
        player["technology"] = [26] * 6
        design = next(r["data"] for r in rows if r["type"] == "design" and r["data"]["name"]["text"] == "Teamster")
        # The loaded Super Freighter can be short of engines. Unlike the
        # complete design, it has no warp that can operate without fuel.
        design.update(hull=3, slots=[dict(category=1, item=6, count=engines),
                                     dict(category=2, item=1, count=2), dict(category=8, item=7, count=5),
                                     dict(category=0, item=0, count=0)])
        ship = record(rows, "fleet", FREIGHTER)
        start = ship["x"] + 10, ship["y"] + 10
        locate(rows, ship, start)
        ship["cargo"][4] = 50
        add_leg(rows, ship, (start[0] + 40, start[1]), 6)
        main, private, _ = generate(host, world, 1, game)
        for packet in (main, private):
            returned = record(packet, "fleet", FREIGHTER)
            assert (returned["x"], returned["y"], returned["cargo"][4]) == (start[0] + distance, start[1], 0)
        assert messages(private, FREIGHTER) & {0x27, 0x8b} == {notice}


    # The loader should restore the required engine when a saved first slot
    # has no engines or contains an incompatible component.
    for name, replacement in (
        ("no-engine-count", dict(category=1, item=3, count=0)),
        ("incompatible-first-slot", dict(category=4, item=0, count=1)),
    ):
        world = work / name
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        design = next(r["data"] for r in rows if r["type"] == "design" and r["data"]["name"]["text"] == "Teamster")
        design["slots"][0] = replacement
        ship = record(rows, "fleet", FREIGHTER)
        ship["cargo"][4] = 300
        locate(rows, ship, (1460, 1400))
        add_leg(rows, ship, (1470, 1400), 5)
        main, own, _ = generate(host, world, 1, game)
        for packet in (main, own):
            ship = record(packet, "fleet", FREIGHTER)
            assert (ship["x"], ship["y"], ship["cargo"][4]) == (1470, 1400, 293)
            restored = next(r["data"] for r in packet if r["type"] == "design" and r["data"]["name"]["text"] == "Teamster")
            assert restored["slots"][0] == dict(category=1, item=1, count=1)  # Quick Jump 5.

    # Zero declared slots skipped the loader's ordinary per-slot repair.
    # Compare two successive legs with a correctly specified engine-only ship.
    control_slots = [dict(category=1, item=1, count=1)] + [dict(category=0, item=0, count=0) for _ in range(2)]
    fuel_by_case = []
    for empty in (False, True):
        world = work / ("zero-slots" if empty else "engine-only-control")
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        design = next(r["data"] for r in rows if r["type"] == "design" and r["data"]["name"]["text"] == "Teamster")
        design["slots"] = [] if empty else control_slots
        ship = record(rows, "fleet", FREIGHTER)
        locate(rows, ship, (1460, 1400))
        ship["cargo"][4] = 300
        add_leg(rows, ship, (1470, 1400), 5)
        add_leg(rows, ship, (1480, 1400), 5)
        fuel_by_year = []
        for year, x in ((1, 1470), (2, 1480)):
            main, own, _ = generate(host, world, year, game if year == 1 else None)
            for packet in (main, own):
                returned = record(packet, "fleet", FREIGHTER)
                assert (returned["x"], returned["y"], returned["orderCount"]) == (x, 1400, 3 - year)
                restored = next(r["data"] for r in packet if r["type"] == "design" and r["data"]["name"]["text"] == "Teamster")
                assert restored["slots"] == control_slots
                fuel_by_year.append(returned["cargo"][4])
        fuel_by_case.append(fuel_by_year)
    assert fuel_by_case[0] == fuel_by_case[1]


def fuel_generator(host, work):
    # The generator adds 200 mg of capacity to the Teamster's 450 mg tank.
    for fuel, expected in ((25, 75), (630, 650)):
        world = work / str(fuel)
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        player = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 0)
        player["technology"] = [26] * 6
        design = next(r["data"] for r in rows if r["type"] == "design" and r["data"]["name"]["text"] == "Teamster")
        design["slots"][1].update(category=2048, item=16, count=1)  # Anti-Matter Generator.
        ship = record(rows, "fleet", FREIGHTER)
        start = ship["x"] + 6, ship["y"] + 10
        locate(rows, ship, start)
        ship["cargo"][4] = fuel
        main, private, _ = generate(host, world, 1, game)
        for packet in (main, private):
            fleet = record(packet, "fleet", FREIGHTER)
            assert (fleet["x"], fleet["y"], fleet["cargo"][4]) == (*start, expected), (fuel, fleet)


def scanner_theft(host, work):
    for kind in (FLEET, PLANET):
        for scanner in (1, 5, 14):  # Rhino, Pick Pocket and Robber Baron
            world = work / f"{kind}-{scanner}"
            game = starting_game(host, world)
            rows = game["segments"][-1]["records"]
            diplomacy(rows)
            player = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 0)
            player["attributes"][14] = 1  # Super Stealth
            player["technology"] = [18] * 6
            design = next(r["data"] for r in rows if r["type"] == "design" and r["data"]["name"]["text"] == "Teamster")
            slot, = [s for s in design["slots"] if s["category"] == 2]
            slot["item"] = scanner
            ship, victim = (record(rows, "fleet", fid) for fid in (FREIGHTER, 513))
            planet = victim["planet"] if kind == PLANET else -1
            coords = (victim["x"], victim["y"] + (0 if kind == PLANET else 12))
            if kind == FLEET:
                locate(rows, victim, coords)
                victim["cargo"][:4] = [8, 0, 0, 4]
            ship["cargo"][4] = 5
            wp = locate(rows, ship, coords, planet)
            transport(wp, kind, planet if kind == PLANET else victim["id"],
                      [(LOAD_EXACT, 4), (0, 0), (0, 0), (LOAD_EXACT, 2), (LOAD_EXACT, 2)])
            main, private, foreign = generate(host, world, 1, game)
            allowed = scanner == 14 or (scanner == 5 and kind == FLEET)
            for packet in (main, private):
                cargo = record(packet, "fleet", FREIGHTER)["cargo"]
                assert cargo[:4] == [4 if allowed else 0, 0, 0, 0], (kind, scanner, cargo)
                if kind == FLEET:
                    assert cargo[4] == 5
            notices = messages(private, FREIGHTER)
            if kind == FLEET:
                for packet in (main, foreign):
                    assert record(packet, "fleet", victim["id"])["cargo"] == [
                        4 if allowed else 8, 0, 0, 4, victim["cargo"][4]]
                assert ({0x119, 0x124, 0x125} <= notices if allowed else 0x120 in notices), notices
            else:
                assert (0x124 if allowed else 0x11f) in notices, notices


def run_campaigns(cases):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", type=Path)
    parser.add_argument("scenario", choices=cases)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="stars-turn-") as tmp:
        cases[args.scenario](args.host.resolve(), Path(tmp))


if __name__ == "__main__":
    scenarios = (fuel_policy, optimal_pickup, cargo_policy, freight_relay, named_supplier_wait, orbital_depot,
                 wormhole_roundtrip, convoy_follow, long_convoy_follow, pursuit_boundaries, removed_mine_waypoint,
                 fleet_tasks, gate_network, scanner_theft,
                 bulk_freight, bulk_threshold, deep_space_jumpgate, engine_hazards, fuel_generator)
    run_campaigns({case.__name__: case for case in scenarios})
