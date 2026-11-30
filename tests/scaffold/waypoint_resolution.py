"""Resolve interacting waypoint orders, then reopen the host and private turns."""
from copy import deepcopy

from host_workflows import read_game, run, write_game
from turn_campaigns import (COLONIZE, DUNNAGE, FLEET, FREIGHTER, IDLE, LOAD, LOAD_EXACT, MERGE, MINE, PLANET,
                            SCRAP, SET_AMOUNT, SET_WAYPOINT, SPACE, THING, TRANSPORT, UNLOAD, UNLOAD_EXACT, WAIT,
                            add_leg, create_roster, diplomacy, extend_scout_roster, generate, locate, messages, occupy_salvage_slots, record, run_campaigns,
                            starting_game, transport, waypoints)
from turn_industry import build_at, planet_messages, prepare, remove_starbase
from turn_readiness import eliminate_seat, orders
from turn_specialist import fields, gift_order, home_design, install_layer, inventory, players


def unowned(host, world, rows):
    planet = next(r["data"] for r in rows if r["type"] == "planet" and r["data"]["player"] == -1)
    stars = read_game(host, world, "game.xy")["segments"][0]["stars"]
    pid = planet["id"]
    return pid, (1000 + sum(s["dx"] for s in stars[:pid + 1]), stars[pid]["y"])


def manifest(rows, fid):
    fleet = record(rows, "fleet", fid)
    return (fleet["x"], fleet["y"]), fleet["cargo"], [r["data"] for r in waypoints(rows, fleet)]


def clone_fleet(rows, original, fid, design):
    seat = players(rows)[original["player"]]
    fleet = deepcopy(original)
    fleet["id"] = fid
    additions = [dict(type="fleet", data=fleet), *deepcopy(waypoints(rows, original))]
    i = next(i for i, r in enumerate(rows) if r["type"] == "fleet" and r["data"]["id"] > fid)
    rows[i:i] = additions
    seat["fleetCount"] += 1
    count = fleet["ships"][design["designId"]]
    assert count == sum(fleet["ships"])
    design["built"] += count
    design["existing"] += count
    return fleet


def landing_capacity(host, work):
    survivors = []
    for name, counts, winner in (("tie", (500, 500), -1), ("first-seat", (501, 500), 0),
                                 ("second-seat", (500, 501), 1)):
        world = work / name
        create_roster(host, world, ["human.r1"] * 3)
        game = read_game(host, world, "game.hst")
        rows = game["segments"][-1]["records"]
        pid, coords = unowned(host, world, rows)
        record(rows, "planet", pid)["environment"] = [50] * 3
        designs = [r["data"] for r in rows if r["type"] == "design" and r["data"]["name"]["text"] == "Santa Maria"]
        landings = []
        for seat, count in enumerate(counts):
            settler = record(rows, "fleet", 512 * seat + 2)
            settler["cargo"][3] = 25
            locate(rows, settler, coords, pid)["task"] = COLONIZE
            ids = [512 * seat + i for i in range(6, 6 + count - 1)]
            for fid in ids:
                clone_fleet(rows, settler, fid, designs[seat])
            landings.append({settler["id"], *ids})

        main, first, second = generate(host, world, 1, game)
        colony = record(main, "planet", pid)
        assert colony["player"] == winner, (counts, colony["player"])
        for seat, packet in enumerate((first, second)):
            for saved in (main, packet):
                assert not landings[seat].intersection(inventory(saved, seat))
            notice = 0x6 if winner == -1 else 0x8 if seat == winner else 0x9
            assert planet_messages(packet, pid) & {0x6, 0x8, 0x9} == {notice}
            if seat == winner:
                assert record(packet, "planet", pid)["minerals"] == colony["minerals"]
        survivors.append(colony["minerals"][3])
    assert survivors[0] == 0 and 0 < survivors[1] == survivors[2], survivors

    # On an uncontested landing the combat calculation should preserve the
    # population until the ordinary growth and overcrowding rules run.
    previous = 0
    for count in (1600, 2000, 3000):
        world = work / f"uncontested-{count}"
        create_roster(host, world, ["human.r1"] * 2)
        game = read_game(host, world, "game.hst")
        rows = game["segments"][-1]["records"]
        pid, coords = unowned(host, world, rows)
        record(rows, "planet", pid)["environment"] = [50] * 3
        settler = record(rows, "fleet", 2)
        design = home_design(rows, "Santa Maria")
        settler["ships"][design["designId"]] = count
        settler["cargo"][3] = count * 25
        design.update(built=count, existing=count)
        locate(rows, settler, coords, pid)["task"] = COLONIZE
        main, own, _ = generate(host, world, 1, game)
        population = record(main, "planet", pid)["minerals"][3]
        assert previous < population <= count * 25, (count, population)
        for packet in (main, own):
            colony = record(packet, "planet", pid)
            assert colony["player"] == 0 and colony["minerals"][3] == population
            assert settler["id"] not in inventory(packet, 0)
        assert 0xa in planet_messages(own, pid)
        previous = population


def replayed_colonist_landings(host, work):
    cases = (
        ("idle", (), 0, False, False, False, None),
        ("waypoint", (), 30, False, False, False, 0x0),
        ("same-fleet-and-world", (-20,), 10, False, False, False, 0x0),
        ("undo-before-hosting", (-30, 30), 0, False, False, False, None),
        ("unclaimed-world", (-30,), 0, True, False, False, 0x2),
        ("alternate-reality-unclaimed", (-30,), 0, True, True, False, 0x57),
        ("alternate-reality-colony", (-30,), 0, False, True, False, 0x57),
        ("defended-by-starbase", (-30,), 0, False, False, True, 0x58),
    )
    result = {}
    landings = {0x0, 0x2, 0x57, 0x58}
    for name, immediate, waypoint, unclaimed, alternate_reality, starbase, notice in cases:
        world = work / name
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        ship, dock = (record(rows, "fleet", fid) for fid in (FREIGHTER, 512))
        if unclaimed:
            pid, coords = unowned(host, world, rows)
        else:
            pid, coords = dock["planet"], (dock["x"], dock["y"])
            planet = record(rows, "planet", pid)
            planet["minerals"][3] = 100
            planet["installation"]["defenses"] = 0
            if not starbase:
                remove_starbase(planet)
        if alternate_reality:
            players(rows)[0]["attributes"][14] = 8
        ship["cargo"] = [0, 0, 0, 40, 0]
        transfer = locate(rows, ship, coords, pid)
        if waypoint:
            transport(transfer, PLANET, pid, [(0, 0)] * 3 + [(UNLOAD_EXACT, waypoint), (0, 0)])
        write_game(host, world, game)
        if immediate:
            commands = [dict(type="transferCargo8", data=dict(source=ship["id"], destination=pid, sourceType=FLEET,
                                                               destinationType=PLANET, quantities=[0, 0, 0, amount, 0]))
                        for amount in immediate]
            orders(host, world, game["segments"][-1]["header"], 0, commands=commands, command_bytes=9 * len(commands))

        main, owner, resident = generate(host, world, 1)
        remaining = 40 + sum(immediate) - waypoint
        for packet in (main, owner):
            position, cargo, route = manifest(packet, ship["id"])
            assert position == coords and cargo[:4] == [0, 0, 0, remaining]
            assert route[0]["task"] == IDLE
        site = record(main, "planet", pid)
        assert site["player"] == (-1 if unclaimed else 1)
        assert planet_messages(owner, pid) & landings == ({notice} if notice is not None else set())
        if not unclaimed:
            assert record(resident, "planet", pid)["minerals"] == site["minerals"]
            assert (0x3 in planet_messages(resident, pid)) == (notice == 0x0)
            result[name] = site["minerals"][3]
    # Identical attacking strength produces identical losses regardless of the
    # division between a player's submitted transfer and their waypoint order.
    assert result["waypoint"] == result["same-fleet-and-world"] < result["idle"]
    assert result["idle"] == result["undo-before-hosting"] == result["alternate-reality-colony"] == result["defended-by-starbase"]

    # A native save can retain an artifact while random events are disabled.
    # Settlement consumes the marker, and only an enabled world pays the award.
    for random_events in (False, True):
        world = work / ("artifact-enabled" if random_events else "artifact-disabled")
        create_roster(host, world, ["human.r1"] * 2)
        if random_events:
            definition = (world / "game.def").read_text().splitlines()
            definition[2] = "0 0 1 0 0 1 0"
            definition[-1] = "random.xy"
            (world / "random.def").write_text("\n".join(definition) + "\n")
            run(host, world, "-s1304", "-a", "random.def")
            for suffix in ("hst", "xy", "m1", "m2"):
                (world / f"random.{suffix}").replace(world / f"game.{suffix}")
        game = read_game(host, world, "game.hst")
        rows = game["segments"][-1]["records"]
        pid, coords = unowned(host, world, rows)
        record(rows, "planet", pid).update(artifact=1, environment=[50, 50, 50])
        settler = record(rows, "fleet", 2)
        settler["cargo"][3] = 25
        locate(rows, settler, coords, pid)["task"] = COLONIZE
        main, owner, _ = generate(host, world, 1, game)
        for packet in (main, owner):
            site = record(packet, "planet", pid)
            assert site["player"] == 0 and not site["artifact"] and site["minerals"][3] == 28
            assert settler["id"] not in inventory(packet, 0)
        research_awards = [m for r in owner if r["type"] == "messages" for m in r["data"]["messages"]
                           if m["message"] == 0x5e and m["parameters"][0] == pid]
        assert bool(research_awards) == random_events


def depleted_fleets(host, work):
    world = work / "shipyards"
    game = starting_game(host, world)
    rows = game["segments"][-1]["records"]
    home = record(rows, "fleet", FREIGHTER)["planet"]
    for row in rows:
        if row["type"] == "fleet":
            f = row["data"]
            locate(rows, f, (f["x"], f["y"]), f["planet"])["task"] = SCRAP
    for year in (1, 2):
        main, p1, p2 = generate(host, world, year, game if year == 1 else None)
        for seat, packet in enumerate((p1, p2)):
            assert not inventory(main, seat) and not inventory(packet, seat)
            assert players(main)[seat]["fleetCount"] == 0 and not players(main)[seat]["dead"]
    game = read_game(host, world, "game.hst")
    rows = game["segments"][-1]["records"]
    yard = record(rows, "planet", home)
    yard["minerals"] = [6000, 6000, 6000, 8000]
    yard["installation"]["factories"] = 300
    players(rows)[0].update(technology=[26] * 6, researchPercent=0)
    build_at(rows, yard, [(FLEET, 3, 1)])
    main, own, _ = generate(host, world, 3, game)
    for packet in (main, own):
        ship, = inventory(packet, 0).values()
        assert ship["planet"] == home and ship["ships"][3] == sum(ship["ships"]) == 1


def colony_equipment(host, work):
    for name in ("freighter", "empty-slot", "equipped"):
        world = work / name
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        pid, coords = unowned(host, world, rows)
        ship = record(rows, "fleet", FREIGHTER if name == "freighter" else 2)
        ship["cargo"][3] = 20
        if name == "empty-slot":
            module = next(s for s in home_design(rows, "Santa Maria")["slots"] if s["category"] == 4096 and s["count"])
            module["count"] = 0
        locate(rows, ship, coords, pid)["task"] = COLONIZE
        main, own, _ = generate(host, world, 1, game)
        for packet in (main, own):
            if name == "equipped":
                site = record(packet, "planet", pid)
                assert site["player"] == 0 and site["minerals"][3] > 0 and ship["id"] not in inventory(packet, 0)
            else:
                assert record(main, "planet", pid)["player"] == -1 and manifest(packet, ship["id"])[1][3] == 20
                assert manifest(packet, ship["id"])[2][0]["task"] == IDLE and 0x54 in messages(own, ship["id"])


def miner_rendezvous(host, work):
    # An arriving miner with Auto Route joins a mining fleet already working
    # the same uncolonized world. Without a partner it starts mining on its own.
    for join in (False, True):
        world = work / ("pair" if join else "solo")
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        target, coords = unowned(host, world, rows)
        miner = record(rows, "fleet", 5)
        if join:
            partner = clone_fleet(rows, miner, 6, home_design(rows, "Cotton Picker"))
            locate(rows, partner, coords, target)["task"] = MINE
        start = (coords[0] + 4, coords[1])
        locate(rows, miner, start)
        add_leg(rows, miner, coords, 2, PLANET, target)
        waypoints(rows, miner)[-1]["data"]["task"] = 8
        for year in (1, 2):
            main, own, _ = generate(host, world, year, game if year == 1 else None)
            fid = 6 if join else 5
            for packet in (main, own):
                miners = record(packet, "fleet", fid)
                assert miners["ships"][5] == 1 + int(join) and miners["planet"] == target
                assert waypoints(packet, miners)[0]["data"]["task"] == MINE
                if join:
                    assert 5 not in inventory(packet, 0)
            if join and year == 1:
                assert 0xf7 in messages(own, fid)
            surface = record(main, "planet", target).get("minerals", [0] * 4)[:3]
            if year == 2:
                assert sum(surface) > sum(previous)
            previous = surface


def inhabited_mining(host, work):
    # Alternate Reality mines an inhabited homeworld from orbit during annual
    # planetary mining. An ordinary race's equivalent order is canceled.
    stock = {}
    for name, race, task in (("ordinary", 9, MINE), ("orbital", 8, MINE), ("orbital-idle", 8, IDLE)):
        world = work / name
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        players(rows)[0]["attributes"][14] = race
        home = record(rows, "fleet", 0)
        miner = record(rows, "fleet", 5)
        locate(rows, miner, (home["x"], home["y"]), home["planet"])["task"] = task
        main, own, _ = generate(host, world, 1, game)
        for packet in (main, own):
            returned = record(packet, "fleet", miner["id"])
            assert returned["planet"] == home["planet"] and returned["cargo"][:3] == [0, 0, 0]
            expected = task if race == 8 else IDLE
            assert waypoints(packet, returned)[0]["data"]["task"] == expected
        assert (0x76 in messages(own, miner["id"])) == (race != 8)
        stock[name] = record(main, "planet", home["planet"])["minerals"][:3]
        assert stock[name] == record(own, "planet", home["planet"])["minerals"][:3]
    assert all(mined > idle for mined, idle in zip(stock["orbital"], stock["orbital-idle"])), stock


def merge_targets(host, work):
    for name in ("healthy", "scrapped", "self"):
        world = work / name
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        donor, other = (record(rows, "fleet", i) for i in (FREIGHTER, 2))
        coords = donor["x"] + 14, donor["y"] + 8
        wp = locate(rows, donor, coords)
        locate(rows, other, coords)["task"] = SCRAP if name == "scrapped" else IDLE
        donor["cargo"][:4] = [2, 3, 5, 7]
        wp.update(task=MERGE, objectType=FLEET, id=FREIGHTER if name == "self" else 2)
        main, own, _ = generate(host, world, 1, game)
        for packet in (main, own):
            if name == "healthy":
                assert FREIGHTER not in inventory(packet, 0)
                survivor = record(packet, "fleet", 2)
                assert sum(survivor["ships"]) == 2 and survivor["cargo"][:4] == [2, 3, 5, 7]
                assert 0xf7 in messages(own, 2)
            else:
                pos, cargo, orders = manifest(packet, FREIGHTER)
                assert pos == coords and cargo[:4] == [2, 3, 5, 7] and orders[0]["task"] == IDLE
                assert (2 in inventory(packet, 0)) == (name == "self")
                if name == "scrapped":
                    assert 0xf5 in messages(own, FREIGHTER)


def merge_after_departure(host, work):
    for track in (True, False):
        world = work / ("tracking" if track else "coordinates")
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        ship, target = (record(rows, "fleet", fid) for fid in (FREIGHTER, 2))
        dest = ship["x"] + 42, ship["y"] + 34
        locate(rows, target, dest)["task"] = SCRAP
        locate(rows, ship, (dest[0] - 24, dest[1]))
        ship["cargo"][0] = 4
        add_leg(rows, ship, dest, 4, FLEET, target["id"])
        leg = waypoints(rows, ship)[1]
        leg["type"] = "waypoint"
        leg["data"].update(noAutoTrack=int(not track), task=MERGE, reservedTaskWords=[0] * 5)
        for year in (1, 2, 3):
            main, own, _ = generate(host, world, year, game if year == 1 else None)
            for packet in (main, own):
                assert target["id"] not in inventory(packet, 0)
                pos, cargo, orders = manifest(packet, FREIGHTER)
                assert pos == (dest[0] - 8 if year == 1 else dest[0], dest[1]) and cargo[0] == 4
                assert [leg["task"] for leg in orders] == ([IDLE, MERGE] if year == 1 else [IDLE])
                if year == 1:
                    assert (orders[1]["x"], orders[1]["y"]) == dest and orders[1]["objectType"] == SPACE
            assert (0xf5 in messages(own, FREIGHTER)) == (year == 2)


def vanished_waypoint_targets(host, work):
    cases = (
        ("healthy-supplier", FLEET, 2, False, False, 8),
        ("missing-salvage", THING, (1 << 13) | 511, False, False, 12),
        ("missing-supplier", FLEET, 12, False, False, 12),
        ("scrapped-supplier", FLEET, 2, True, False, 12),
        ("missing-merge-target", FLEET, 12, False, True, 12),
        ("scrapped-merge-target", FLEET, 2, True, True, 12),
        ("unrecognized-target-kind", 0, 0, False, False, 12),
    )
    for name, kind, target, scrap, merge, ironium in cases:
        world = work / name
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        ship, donor = (record(rows, "fleet", fid) for fid in (FREIGHTER, 2))
        start = (ship["x"] + 42, ship["y"] + 34)
        destination = (start[0] + 8, start[1])
        ship["cargo"] = [12, 0, 0, 0, 200]
        donor["cargo"] = [7, 0, 0, 0, 50]
        relocate = locate(rows, ship, start)
        locate(rows, donor, start)["task"] = SCRAP if scrap else IDLE
        if merge:
            relocate.update(task=MERGE, objectType=kind, id=target)
        else:
            action = (LOAD, 0) if kind == 0 else (UNLOAD_EXACT, 4)
            transport(relocate, kind, target, [action] + [(0, 0)] * 4)
        add_leg(rows, ship, destination, 4)

        main, owner, _ = generate(host, world, 1, game)
        for packet in (main, owner):
            position, cargo, route = manifest(packet, ship["id"])
            assert (position, cargo[:4], [order["task"] for order in route]) == (destination, [ironium, 0, 0, 0], [IDLE]), name
            assert (donor["id"] in inventory(packet, 0)) == (not scrap), name
            if not scrap:
                assert manifest(packet, donor["id"])[1] == [7 + 12 - ironium, 0, 0, 0, 50]
        notices = messages(owner, ship["id"])
        assert (0xf5 in notices) == merge, name
        assert (0x2d in notices) == (ironium < 12), name


def gift_recipients(host, work):
    for name in ("computer", "eliminated", "unknown-seat", "negative-seat"):
        world = work / name
        if name == "eliminated":
            eliminate_seat(host, world)
        else:
            create_roster(host, world, ["human.r1", "#1 4" if name == "computer" else "human.r1"])
            generate(host, world, 1)
        game = read_game(host, world, "game.hst")
        rows = game["segments"][-1]["records"]
        ship = record(rows, "fleet", FREIGHTER)
        ship["cargo"][:4] = [3, 4, 1, 0]
        gift_order(rows, ship)
        if name in ("unknown-seat", "negative-seat"):
            waypoints(rows, ship)[0]["data"]["recipient"] = 1 if name == "unknown-seat" else 0xffff
        main, own, _ = generate(host, world, 2, game)
        assert (0x14c if name == "computer" else 0x148) in messages(own, FREIGHTER)
        for packet in (main, own):
            result = record(packet, "fleet", FREIGHTER)
            assert result["ships"] == ship["ships"] and result["cargo"][:4] == [3, 4, 1, 0]
            assert waypoints(packet, result)[0]["data"]["task"] == IDLE


def depot_transfer(host, world, *, place, donor_id, onboard, stock, supply, action, quantity, slot=0):
    game = starting_game(host, world)
    rows = game["segments"][-1]["records"]
    diplomacy(rows)
    anchor = record(rows, "fleet", 512 if place == "foreign" else 0)
    pid, coords = unowned(host, world, rows) if place == "unowned" else (anchor["planet"], (anchor["x"], anchor["y"]))
    if place != "unowned":
        remove_starbase(record(rows, "planet", pid))
    donor = record(rows, "fleet", donor_id)
    locate(rows, donor, coords, pid)
    locate(rows, record(rows, "fleet", FREIGHTER), coords, pid)
    if donor_id == 5 and slot != 4:
        # The colony ship joins the mining fleet to give it a real cargo hold.
        companion = record(rows, "fleet", 2)
        locate(rows, companion, coords, pid).update(task=MERGE, objectType=FLEET, id=donor_id)
    main, _, _ = generate(host, world, 1, game)
    assert record(main, "fleet", donor_id)["hereAllTurn"]
    if donor_id == 5 and slot != 4:
        assert record(main, "fleet", donor_id)["ships"][2] == 1 and 2 not in inventory(main, 0)
    game = read_game(host, world, "game.hst")
    rows = game["segments"][-1]["records"]
    site = record(rows, "planet", pid)
    if place == "unowned":
        site.update(surfaceMinerals=1, minerals=[0] * 4)
    site["minerals"][0] = stock
    if "installation" in site:
        site["installation"]["mines"] = 0
    ship, donor = record(rows, "fleet", FREIGHTER), record(rows, "fleet", donor_id)
    ship["cargo"][slot], donor["cargo"][slot] = onboard, supply
    actions = [(0, 0)] * 5
    actions[slot] = (action, quantity)
    transport(locate(rows, ship, coords, pid), FLEET, donor_id, actions)
    main, own, foreign = generate(host, world, 2, game)
    for fid in (FREIGHTER, donor_id):
        assert manifest(main, fid) == manifest(own, fid)
    surface = record(main, "planet", pid).get("minerals", [0] * 4)[0]
    if place != "unowned":
        owner = foreign if place == "foreign" else own
        assert record(owner, "planet", pid)["minerals"][0] == surface
    return (record(main, "fleet", FREIGHTER)["cargo"][slot], record(main, "fleet", donor_id)["cargo"][slot],
            surface, messages(own, FREIGHTER))


def orbital_suppliers(host, work):
    for name, place, donor, supply, expected, receipts in (
        ("miner-at-home", "home", 5, 0, (8, 0, 10), {0x7d}),
        ("miner-at-frontier", "unowned", 5, 4, (8, 0, 14), {0x2b, 0x7d}),
        ("stocked-miner", "home", 5, 8, (8, 0, 18), {0x2b}),
        ("miner-abroad", "foreign", 5, 4, (4, 0, 18), {0x2b}),
        ("cargo-ship", "home", 2, 4, (4, 0, 18), {0x2b}),
        ("scout-abroad", "foreign", 0, 0, (0, 0, 18), set()),
    ):
        loaded, remaining, surface, notes = depot_transfer(host, work / name, place=place, donor_id=donor,
            onboard=0, stock=18, supply=supply, action=LOAD_EXACT, quantity=8)
        assert (loaded, remaining, surface) == expected, (name, loaded, remaining, surface)
        assert loaded + remaining + surface == 18 + supply
        assert notes & {0x2b, 0x7d} == receipts
    for donor_id, action, expected in ((0, UNLOAD_EXACT, (13, 12)), (5, LOAD_EXACT, (25, 0))):
        loaded, remaining, surface, notes = depot_transfer(host, work / f"fuel-{donor_id}", place="home",
            donor_id=donor_id, onboard=20, stock=18, supply=5, action=action, quantity=7, slot=4)
        assert (loaded, remaining) == expected and surface == 18
        assert (0x2d if action == UNLOAD_EXACT else 0x2b) in notes


def mined_cargo_balance(host, work):
    # Miners can supply their fleet's cargo and the surface below. An order to
    # load eight kT must preserve all existing ore even if only four are available.
    balances = {}
    for onboard in (0, 3, 6):
        loaded, remaining, surface, _ = depot_transfer(host, work / f"aboard-{onboard}", place="unowned",
            donor_id=5, onboard=onboard, stock=0, supply=4, action=LOAD_EXACT, quantity=8)
        balances[onboard] = (loaded, remaining, surface)
    assert all(balance == (onboard + 4, 0, 0) for onboard, balance in balances.items()), balances


def freight_leg(host, world, cargo, stock, actions, kind=FLEET, hostile=False):
    game = starting_game(host, world)
    rows = game["segments"][-1]["records"]
    diplomacy(rows)
    ship = record(rows, "fleet", FREIGHTER)
    fid = 513 if hostile else 2
    donor = record(rows, "fleet", fid)
    coords = ship["x"] + 17, ship["y"] + 33
    if hostile:
        players(rows)[1]["relations"][0] = 2
    ship["cargo"] = list(cargo)
    donor["cargo"] = list(stock)
    locate(rows, donor, coords)
    transport(locate(rows, ship, coords), kind, fid if kind == FLEET else -1, actions)
    add_leg(rows, ship, (coords[0] + 8, coords[1]), 4)
    for year in (1, 2):
        main, own, other = generate(host, world, year, game if year == 1 else None)
        pos, aboard, orders = manifest(main, FREIGHTER)
        assert manifest(own, FREIGHTER) == (pos, aboard, orders)
        assert manifest(main, fid) == manifest(other if hostile else own, fid)
        yield pos[0] - coords[0], aboard, record(main, "fleet", fid)["cargo"], orders[0]["task"], messages(own, FREIGHTER)


def freight_constraints(host, work):
    none = (0, 0)
    cases = (
        # Full holds end an ore wait. A fuel supplier may be unable to receive
        # surplus fuel even though cargo can be transferred.
        ("full-hold", [190, 20, 0, 0, 200], [5, 0, 0, 0, 50], [(WAIT, 100)] + [none] * 4,
         FLEET, False, (8, [190, 20, 0, 0], [5, 0, 0, 0], IDLE), set()),
        ("reserve-and-unload", [2, 3, 4, 0, 45], [0] * 5,
         [(SET_AMOUNT, 0), (SET_WAYPOINT, 5), (UNLOAD, 0), none, (DUNNAGE, 0)],
         FLEET, False, (8, [0] * 4, [2, 3, 4, 0], IDLE), {0x2d}),
        ("hostile-refuses", [10, 0, 0, 0, 200], [0, 0, 0, 0, 30], [(UNLOAD_EXACT, 5)] + [none] * 4,
         FLEET, True, (8, [10, 0, 0, 0], [0] * 4, IDLE), set()),
        # The native waypoint record can carry reserved action values.
        ("reserved-action", [10, 0, 0, 0, 200], [5, 0, 0, 0, 30], [(15, 5)] + [none] * 4,
         FLEET, False, (8, [10, 0, 0, 0], [5, 0, 0, 0], IDLE), set()),
        ("deep-space", [0, 0, 0, 0, 200], [0] * 5, [(LOAD_EXACT, 5)] + [none] * 4,
         SPACE, False, (0, [0] * 4, [0] * 4, IDLE), {0x123}),
        ("hostile-fuel", [0] * 5, [0, 0, 0, 0, 30], [none] * 4 + [(DUNNAGE, 0)],
         FLEET, True, (0, [0] * 4, [0] * 4, TRANSPORT), {0x3c}),
        ("passenger-shortage", [0, 0, 0, 0, 35], [0, 1, 0, 2, 0],
         [none, (DUNNAGE, 0), none, (SET_AMOUNT, 10), (DUNNAGE, 0)],
         FLEET, False, (0, [0, 0, 0, 2], [0, 1, 0, 0], TRANSPORT), {0x122}),
    )
    for name, cargo, stock, actions, kind, hostile, expected, required in cases:
        first, second = freight_leg(host, work / name, cargo, stock, actions, kind, hostile)
        dx, aboard, donor, task, notes = first
        assert (dx, aboard[:4], donor[:4], task) == expected and required <= notes, (name, first)
        assert all(a + b == c + d for a, b, c, d in zip(aboard[:4], donor[:4], cargo[:4], stock[:4]))
        if name == "deep-space":
            assert second[0] == 8 and second[1][:4] == [0] * 4
        if name == "hostile-fuel":
            assert second[:3] == first[:3] and aboard[4] == 0 and donor[4] == 30


def field_run(host, world, count, overlap, wormholes=True):
    game = starting_game(host, world)
    rows = game["segments"][-1]["records"]
    players(rows)[0]["technology"] = [26] * 6
    players(rows)[0]["attributes"][14] = 5
    install_layer(rows, 27, [(1, 2), (7, 0)])
    ship = record(rows, "fleet", 0)
    coords = (1431, 1477)
    locate(rows, ship, coords).update(task=6, years=0, previousYears=0, reservedTaskWords=[0] * 3)
    marker = next(i for i, r in enumerate(rows) if r["type"] == "thing" and "count" in r["data"])
    if not wormholes:
        rows[:] = [r for r in rows if r["type"] != "thing" or r["data"].get("kind") != 2]
        rows[marker]["data"]["count"] = sum(r["type"] == "thing" and "kind" in r["data"] for r in rows)
    rows[marker]["data"]["count"] += count
    for fid in range(count):
        x, y = coords if overlap and fid == 7 else (1008 + 16 * (fid % 32), 1008 + 16 * (fid // 32))
        item = dict(id=fid, player=0, kind=0, x=x, y=y, mines=100, playerMask=1,
                    mineType=0, detonateFlag=0, currentPlayerMask=1, turn=0)
        rows.insert(marker + 1 + fid, dict(type="thing", data=item))
    main, own, _ = generate(host, world, 1, game)
    def observed(packet):
        return {f["id"]: (f["x"], f["y"], f["mines"]) for f in fields(packet) if f["player"] == 0}
    result = observed(main)
    assert result == observed(own)
    near = {fid: amount for fid, (x, y, amount) in result.items() if (x, y) == coords}
    return len(result), near, messages(own, 0) & {0xc3, 0xc4, 0x17e}


def field_capacity(host, work):
    for count, overlap, expected in ((510, False, (511, {510: 200}, {0xc3})), (512, False, (512, {}, {0x17e})),
                                     (512, True, (512, {7: 290}, {0xc4}))):
        assert field_run(host, work / f"{count}-{overlap}", count, overlap) == expected


def last_field_slot(host, work):
    isolated = field_run(host, work / "isolated", 511, False, wormholes=False)
    populated = field_run(host, work / "wormholes", 511, False)
    assert isolated == (512, {511: 200}, {0xc3}) and populated == isolated, (isolated, populated)


def salvage_accounts(host, world, action, orbit):
    game = starting_game(host, world)
    rows = game["segments"][-1]["records"]
    ship, donor = record(rows, "fleet", FREIGHTER), record(rows, "fleet", 2)
    coords = (ship["x"], ship["y"]) if orbit else (ship["x"] + 24, ship["y"] + 40)
    pid = ship["planet"] if orbit else -1
    locate(rows, donor, coords, pid)["task"] = SCRAP
    donor["cargo"][:3] = [10, 3, 4]
    ship["cargo"][0] = 12
    wp = locate(rows, ship, coords, pid)
    if action:
        transport(wp, FLEET, donor["id"], [(action, 10)] + [(0, 0)] * 4)
    main, own, _ = generate(host, world, 1, game)
    def balances(packet):
        assert donor["id"] not in inventory(packet, 0)
        if orbit:
            deposited = record(packet, "planet", pid)["minerals"][0]
        else:
            wreck, = (r["data"] for r in packet if r["type"] == "thing" and r["data"].get("kind") == 1
                      and (r["data"]["x"], r["data"]["y"]) == coords)
            deposited = wreck["minerals"][0]
        return record(packet, "fleet", FREIGHTER)["cargo"][0], deposited
    assert balances(main) == balances(own)
    return balances(main)


def retired_supplier(host, work):
    outcomes = {}
    for orbit in (False, True):
        control = salvage_accounts(host, work / f"control-{orbit}", IDLE, orbit)
        for action in (LOAD_EXACT, UNLOAD_EXACT):
            actual = salvage_accounts(host, work / f"{action}-{orbit}", action, orbit)
            outcomes[orbit, action] = (control, actual)
    assert all(sum(a) == sum(b) for a, b in outcomes.values()), outcomes


def tanker_delivery(host, world, amount):
    game = starting_game(host, world)
    rows = game["segments"][-1]["records"]
    ship, depot, tanker = (record(rows, "fleet", fid) for fid in (FREIGHTER, 2, 1))
    base = ship["x"] + 27, ship["y"] + 13
    ship["cargo"][4] = depot["cargo"][4] = 0
    tanker["cargo"][4] = 250
    locate(rows, depot, base)
    transport(locate(rows, ship, base), FLEET, 2, [(0, 0)] * 4 + [(WAIT, 25)])
    add_leg(rows, ship, (base[0] + 8, base[1]), 4)
    locate(rows, tanker, (base[0] + 16, base[1]))
    add_leg(rows, tanker, base, 4, FLEET, FREIGHTER)
    leg = waypoints(rows, tanker)[-1]
    leg["type"] = "waypoint"
    transport(leg["data"], FLEET, FREIGHTER, [(0, 0)] * 4 + [(UNLOAD_EXACT, amount)])
    result = []
    for year in (1, 2, 3):
        main, own, _ = generate(host, world, year, game if year == 1 else None)
        assert manifest(main, FREIGHTER) == manifest(own, FREIGHTER)
        assert manifest(main, 1) == manifest(own, 1)
        pos, cargo, orders = manifest(main, FREIGHTER)
        assert record(main, "fleet", 2)["cargo"][4] == 0
        if year == 1:
            assert pos == base and cargo[4] == amount and 0x2d in messages(own, 1)
            assert record(own, "fleet", 1)["cargo"][4] == 248 - amount
        result.append((pos[0] - base[0], cargo[4], orders[0]["task"]))
    return result


def tanker_release(host, work):
    for amount in (112, 150):
        results = tanker_delivery(host, work / str(amount), amount)
        assert results == [(0, amount, IDLE), (8, amount - 6, IDLE), (8, amount - 6, IDLE)]


def tanker_shortfall(host, work):
    results = tanker_delivery(host, work / "short", 40)
    assert results == [(0, 40, TRANSPORT)] * 3, results


def fuel_and_dunnage(host, work):
    none = (0, 0)
    optimal = (DUNNAGE, 0)
    # Each row gives the initial manifests and expected year-one balances.
    for name, cargo, stock, actions, excess, expected, fuel in (
        ("exact-range", [0, 0, 0, 0, 6], [2, 0, 0, 0, 0], [none] * 4 + [optimal],
         0, [0] * 4, 0),
        ("combined", [0, 0, 0, 0, 220], [5, 8, 0, 0, 0], [optimal, (LOAD_EXACT, 8), none, none, optimal],
         200, [5, 8, 0, 0], 14),
        ("full-hold", [0, 210, 0, 0, 20], [5, 0, 0, 0, 0], [optimal] + [none] * 4,
         0, [0, 210, 0, 0], 6),
        ("full-hold-and-fuel", [0, 210, 0, 0, 45], [5, 0, 0, 0, 0], [optimal, none, none, none, optimal],
         31, [0, 210, 0, 0], 0),
        ("no-room-at-destination", [7, 2, 0, 0, 50], [25, 0, 0, 0, 0], [(UNLOAD_EXACT, 5)] + [none] * 4,
         0, [7, 2, 0, 0], 44),
    ):
        first, second = freight_leg(host, work / name, cargo, stock, actions)
        for dx, aboard, donor, task, _ in (first, second):
            assert dx == 8 and task == IDLE and aboard == expected + [fuel]
            assert donor[4] == excess
            assert all(a + b == c + d for a, b, c, d in zip(aboard[:4], donor[:4], cargo[:4], stock[:4]))
    # Enough fuel for the flight does not resolve the outstanding mineral wait.
    first, _ = freight_leg(host, work / "partial-ore", [2, 4, 0, 0, 45], [3, 0, 0, 0, 0],
                           [(WAIT, 5), none, none, none, optimal])
    assert first[:4] == (0, [5, 4, 0, 0, 6], [0, 0, 0, 0, 39], TRANSPORT)


def optimal_fuel_boundaries(host, work):
    # An ordinary tanker can fund the leg. A ship cannot take fuel from its
    # own hold or use cargo-stealing scanners to siphon another player's fuel.
    # Sufficient fuel does not release a remaining Set Amount mineral order.
    cases = (
        ("own-tanker", 2, None, 8, 12, 0, 44, IDLE),
        ("own-hold", FREIGHTER, None, 0, 12, 0, 50, TRANSPORT),
        ("foreign-tanker", 513, None, 0, 12, 0, 50, TRANSPORT),
        ("ore-target-met", 2, 18, 8, 18, 0, 44, IDLE),
        ("ore-target-pending", 2, 25, 0, 18, 6, 44, TRANSPORT),
    )
    for name, target, set_amount, dx, ironium, fuel, tanker_fuel, task in cases:
        world = work / name
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        diplomacy(rows)
        foreign = target == 513
        ship, tanker = (record(rows, "fleet", fid) for fid in (FREIGHTER, 513 if foreign else 2))
        if foreign:
            player = players(rows)[0]
            player["attributes"][14] = 1  # Super Stealth.
            player["technology"] = [18] * 6
            scanner, = (s for s in home_design(rows, "Teamster")["slots"] if s["category"] == 2)
            scanner["item"] = 14  # Robber Baron Scanner.
        start = (ship["x"] + 42, ship["y"] + 34)
        ship["cargo"] = [12, 0, 0, 0, 0]
        tanker["cargo"] = [6, 0, 0, 0, 50]
        locate(rows, tanker, start)
        ore_order = (0, 0) if set_amount is None else (SET_AMOUNT, set_amount)
        transport(locate(rows, ship, start), FLEET, target, [ore_order] + [(0, 0)] * 3 + [(DUNNAGE, 0)])
        add_leg(rows, ship, (start[0] + 8, start[1]), 4)

        main, owner, visitor = generate(host, world, 1, game)
        for packet in (main, owner):
            position, cargo, route = manifest(packet, ship["id"])
            assert (position, cargo, route[0]["task"]) == ((start[0] + dx, start[1]), [ironium, 0, 0, 0, fuel], task), name
            if set_amount == 25:
                assert route[0]["transport"][4]["action"] == DUNNAGE
        for packet in (main, visitor if foreign else owner):
            assert manifest(packet, tanker["id"])[1] == [18 - ironium, 0, 0, 0, tanker_fuel]
        notices = messages(owner, ship["id"])
        assert (0x2b in notices) == (tanker_fuel < 50)
        assert (0x3c in notices) == (name in ("own-hold", "foreign-tanker"))


def delayed_salvage(host, work):
    world = work / "wreck"
    game = starting_game(host, world)
    rows = game["segments"][-1]["records"]
    scrapper, hauler = record(rows, "fleet", 2), record(rows, "fleet", FREIGHTER)
    target = scrapper["x"] + 38, scrapper["y"] + 28
    scrapper["cargo"][:3] = [10, 5, 4]
    locate(rows, scrapper, (target[0] - 4, target[1]))
    add_leg(rows, scrapper, target, 2)
    waypoints(rows, scrapper)[-1]["data"]["task"] = SCRAP
    locate(rows, hauler, target)
    second = clone_fleet(rows, hauler, 6, home_design(rows, "Teamster"))
    locate(rows, second, (target[0] + 20, target[1]))
    def wrecks(packet):
        return [r["data"] for r in packet if r["type"] == "thing" and r["data"].get("kind") == 1
                and (r["data"]["x"], r["data"]["y"]) == target]
    arrived, owner, _ = generate(host, world, 1, game)
    for packet in (arrived, owner):
        assert manifest(packet, 2)[0] == target and manifest(packet, 2)[2][0]["task"] == SCRAP and not wrecks(packet)
    main, owner, _ = generate(host, world, 2)
    assert 2 not in inventory(main, 0) and 2 not in inventory(owner, 0)
    wreck, = wrecks(main)
    assert wrecks(owner)[0]["minerals"] == wreck["minerals"] and min(wreck["minerals"]) > 0
    tid = (wreck["kind"] << 13) | (wreck["player"] << 9) | wreck["id"]
    game = read_game(host, world, "game.hst")
    rows = game["segments"][-1]["records"]
    hauler, second = record(rows, "fleet", FREIGHTER), record(rows, "fleet", 6)
    hauler["cargo"][3] = 4
    transport(locate(rows, hauler, target), THING, tid, [(LOAD, 0)] * 3 + [(UNLOAD, 0)] * 2)
    add_leg(rows, second, target, 4, THING, tid)
    leg = waypoints(rows, second)[-1]
    leg["type"] = "waypoint"
    transport(leg["data"], THING, tid, [(LOAD_EXACT, 1)] + [(0, 0)] * 4)
    for year in (3, 4):
        main, owner, _ = generate(host, world, year, game if year == 3 else None)
        for packet in (main, owner):
            assert not wrecks(packet)
            assert manifest(packet, FREIGHTER)[1] == wreck["minerals"] + [4, 450]
            pos, aboard, orders = manifest(packet, 6)
            assert aboard[:4] == [0] * 4
            if year == 3:
                assert pos != target and (orders[-1]["x"], orders[-1]["y"]) == target
            else:
                assert pos == target and len(orders) == 1 and orders[0]["task"] == IDLE
                assert 0x123 in messages(owner, 6)

    world = work / "arrive-at-salvage"
    game = starting_game(host, world)
    rows = game["segments"][-1]["records"]
    occupy_salvage_slots(rows, 1)
    wreck = next(r["data"] for r in rows if r["type"] == "thing" and r["data"].get("kind") == 1)
    ship = record(rows, "fleet", FREIGHTER)
    target = ship["x"] + 30, ship["y"] + 40
    wreck.update(x=target[0], y=target[1])
    locate(rows, ship, (target[0] - 4, target[1]))
    add_leg(rows, ship, target, 2, THING, 1 << 13)
    arrival = waypoints(rows, ship)[-1]
    arrival["type"] = "waypoint"
    transport(arrival["data"], THING, 1 << 13, [(LOAD, 0)] * 3 + [(0, 0)] * 2)
    main, own, _ = generate(host, world, 1, game)
    for packet in (main, own):
        position, aboard, _ = manifest(packet, FREIGHTER)
        assert position == target and aboard[:3] == [70, 0, 0]


def trader_recycling(host, work):
    for recycler in (False, True):
        world = work / ("ultimate" if recycler else "ordinary")
        game, rows, _, site = prepare(host, world)
        admiral, ally = players(rows)[0], players(rows)[1]
        enigma = 1 << 9
        admiral["traderGifts"] |= enigma
        assert not (ally["traderGifts"] & enigma)
        ally["traits"] &= ~(1 << 5)
        if recycler:
            ally["traits"] |= 1 << 5
        design = home_design(rows, "Teamster")
        design["gift"] = 1
        design["slots"][0]["item"] = 8  # Enigma Pulsar from the Mystery Trader.
        dock, first = record(rows, "fleet", 512), record(rows, "fleet", FREIGHTER)
        locate(rows, first, (dock["x"], dock["y"]), site["id"])["task"] = SCRAP
        for fid in range(6, 160):
            clone_fleet(rows, first, fid, design)
        main, sender, receiver = generate(host, world, 1, game)
        assert all(fid not in inventory(main, 0) for fid in [FREIGHTER, *range(6, 160)])
        assert players(main)[1]["traderGifts"] == players(receiver)[1]["traderGifts"] == ally["traderGifts"] | enigma
        learn = 0x13e if recycler else 0x13c
        reports = [msg for r in receiver if r["type"] == "messages" for msg in r["data"]["messages"] if msg["message"] == learn]
        assert len(reports) == 1 and reports[0]["parameters"][3] == site["id"]
        if recycler:
            assert reports[0]["parameters"][4] > 0
        assert all(m["message"] != learn for r in sender if r["type"] == "messages" for m in r["data"]["messages"])

    for name, scrap, recycler in (("research-control", False, False), ("ordinary-research", True, False),
                                   ("ultimate-research", True, True)):
        world = work / name
        game, rows, _, site = prepare(host, world)
        ally = players(rows)[1]
        ally["technology"] = [26, 2, 26, 26, 26, 26]
        ally["traits"] = (ally["traits"] & ~(1 << 5)) | (int(recycler) << 5)
        design = home_design(rows, "Armed Probe")
        next(s for s in design["slots"] if s["category"] == 16).update(item=1, count=1)  # X-Ray Laser.
        dock, probe = record(rows, "fleet", 512), record(rows, "fleet", 0)
        locate(rows, probe, (dock["x"], dock["y"]), site["id"])["task"] = SCRAP if scrap else IDLE
        for fid in range(6, 20):
            clone_fleet(rows, probe, fid, design)
        main, sender, receiver = generate(host, world, 1, game)
        for packet in (main, receiver):
            assert players(packet)[1]["technology"] == [26, 2 + int(scrap), 26, 26, 26, 26]
        assert players(main)[1]["traderGifts"] == ally["traderGifts"]
        scrappers = {0, *range(6, 20)}
        for packet in (main, sender):
            assert scrappers.intersection(inventory(packet, 0)) == (set() if scrap else scrappers)
        reports = [m for r in receiver if r["type"] == "messages" for m in r["data"]["messages"]
                   if m["message"] in (0x13d, 0x13f)]
        if scrap:
            report, = reports
            assert report["message"] == (0x13f if recycler else 0x13d)
            assert (report["parameters"][3], report["parameters"][-1]) == (site["id"], 1)
        else:
            assert not reports


def battle_gifts(host, world, count):
    create_roster(host, world, ["human.r1"] * 3)
    game = read_game(host, world, "game.hst")
    rows = game["segments"][-1]["records"]
    for i, empire in players(rows).items():
        empire.update(relationCount=3, relations=[0 if n == i else 1 if 2 in (i, n) else 2 for n in range(3)])
    ids = set(extend_scout_roster(rows, 6 + count))
    scout = home_design(rows, "Long Range Scout")
    scout["built"] += count
    scout["existing"] += count
    anchor = record(rows, "fleet", 0)
    coords = anchor["x"] + 33, anchor["y"] + 48
    for fid in sorted(ids):
        fleet = record(rows, "fleet", fid)
        fleet["ships"][1] = 1
        locate(rows, fleet, coords)
        gift_order(rows, fleet)
        waypoints(rows, fleet)[0]["data"]["recipient"] = 1  # Third player, an ally.
    locate(rows, record(rows, "fleet", 512), coords)
    initial = inventory(rows, 2)
    delayed = set()
    for year in (1, 2):
        main, own, _ = generate(host, world, year, game if year == 1 else None)
        recv = read_game(host, world, "game.m3")["segments"][-1]
        assert (recv["header"]["turn"], recv["header"]["player"]) == (year, 2)
        remaining = ids & inventory(main, 0).keys()
        assert remaining == ids & inventory(own, 0).keys()
        assert all(manifest(own, fid)[2][0]["task"] == 9 for fid in remaining)
        gained = inventory(main, 2).keys() - initial.keys()
        assert gained == inventory(recv["records"], 2).keys() - initial.keys()
        assert len(gained) + len(remaining) == count
        for fid in gained:
            assert sum(record(recv["records"], "fleet", fid)["ships"]) == 2
        if year == 1:
            delayed = set(remaining)
            assert len(delayed) == max(0, count - 127)
            notices = [m for r in own if r["type"] == "messages" for m in r["data"]["messages"] if m["message"] == 0x180]
        else:
            assert not remaining
    return delayed, notices


def battle_orders(host, work):
    for n in (6, 132):
        battle_gifts(host, work / str(n), n)


def battle_delay_notice(host, work):
    delayed, reports = battle_gifts(host, work / "oversubscribed", 132)
    assert any((m["goto"] & 0x7fff) in delayed for m in reports), (sorted(delayed), reports)


def mining_fuel(host, work):
    world = work / "mining-depot"
    game = starting_game(host, world)
    rows = game["segments"][-1]["records"]
    pid, coords = unowned(host, world, rows)
    locate(rows, record(rows, "fleet", 5), coords, pid)["task"] = MINE
    locate(rows, record(rows, "fleet", FREIGHTER), coords, pid)
    generate(host, world, 1, game)
    game = read_game(host, world, "game.hst")
    rows = game["segments"][-1]["records"]
    ship = record(rows, "fleet", FREIGHTER)
    ship["cargo"][4] = 0
    miner = record(rows, "fleet", 5)
    miner["cargo"][4] = 0
    wp = locate(rows, ship, coords, pid)
    transport(wp, PLANET, pid, [(0, 0)] * 4 + [(DUNNAGE, 0)])
    add_leg(rows, ship, (coords[0] + 8, coords[1]), 4)
    for year in (2, 3):
        main, own, _ = generate(host, world, year, game if year == 2 else None)
        for packet in (main, own):
            pos, cargo, orders = manifest(packet, FREIGHTER)
            assert pos == coords and cargo[4] == 0 and len(orders) == 2
            assert (orders[0]["objectType"], orders[0]["id"], orders[0]["task"]) == (PLANET, pid, TRANSPORT)
            assert record(packet, "fleet", 5)["cargo"][4] == 0
        shortage, = (msg for r in own if r["type"] == "messages" for msg in r["data"]["messages"]
                     if msg["message"] == 0x3c and msg["goto"] == (0x8000 | FREIGHTER))
        assert shortage["parameters"] == [0xffff, pid, FREIGHTER, 6, 0]


def dispatch(host, world, late, reserve=False):
    game = starting_game(host, world)
    rows = game["segments"][-1]["records"]
    lower = record(rows, "fleet", FREIGHTER)
    design = home_design(rows, "Teamster")
    ship = clone_fleet(rows, lower, 6, design)
    higher = clone_fleet(rows, lower, 7, design)
    incoming, receiver = (higher, lower) if late else (lower, higher)
    coords = ship["x"] + 31, ship["y"] + 24
    for fleet in (ship, higher, lower):
        locate(rows, fleet, coords)
    def order(fleet, target, action, quantity):
        wp = waypoints(rows, fleet)[0]["data"]
        transport(wp, FLEET, target["id"], [(action, quantity)] + [(0, 0)] * 4)
    if reserve:
        receiver["cargo"][0] = 10
        order(ship, receiver, SET_WAYPOINT, 6)
        order(incoming, receiver, LOAD_EXACT, 8)
    else:
        incoming["cargo"][0] = 10
        order(ship, receiver, SET_AMOUNT, 4)
        order(incoming, ship, UNLOAD_EXACT, 8)
    add_leg(rows, ship, (coords[0] + 8, coords[1]), 4)
    result = []
    for year in (1, 2):
        main, own, _ = generate(host, world, year, game if year == 1 else None)
        ore = []
        for fleet in (ship, incoming, receiver):
            state = manifest(main, fleet["id"])
            assert state == manifest(own, fleet["id"])
            ore.append(state[1][0])
        assert sum(ore) == 10
        result.append((manifest(main, ship["id"])[0][0] - coords[0], *ore))
    assert result[0] == result[1]
    return result[0]


def dispatch_ledger(host, work):
    assert dispatch(host, work / "early-delivery", late=False) == (8, 4, 2, 4)
    # A second freighter collects eight of the depot's ten kT before this one
    # can collect surplus. Its empty hold cannot top the depot back up to six.
    assert dispatch(host, work / "shared-depot", late=False, reserve=True) == (8, 0, 8, 2)


def dispatch_amount(host, work):
    early = dispatch(host, work / "lower-id", late=False)
    late = dispatch(host, work / "higher-id", late=True)
    assert early == (8, 4, 2, 4) and late == early, (early, late)

    for case in ("relay-first", "dispatch-first", "cycle"):
        world = work / case
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        original = record(rows, "fleet", FREIGHTER)
        design = home_design(rows, "Teamster")
        depot, relay, supplier = (clone_fleet(rows, original, fid, design) for fid in (6, 7, 8))
        ship = original
        if case == "relay-first":
            ship, relay = relay, ship
        coords = ship["x"] + 31, ship["y"] + 24
        for fleet, ironium in ((ship, 4), (relay, 4), (depot, 0), (supplier, 12)):
            locate(rows, fleet, coords)
            fleet["cargo"][0] = ironium
        target = relay if case == "cycle" else depot
        for fleet, recipient, action, amount in ((ship, target, SET_AMOUNT, 4),
                                                 (relay, ship, SET_AMOUNT, 4),
                                                 (supplier, relay, UNLOAD_EXACT, 8)):
            transport(waypoints(rows, fleet)[0]["data"], FLEET, recipient["id"], [(action, amount)] + [(0, 0)] * 4)
        if case != "cycle":
            add_leg(rows, ship, (coords[0] + 8, coords[1]), 4)
        main, own, _ = generate(host, world, 1, game)
        ids = [fleet["id"] for fleet in (ship, relay, depot, supplier)]
        observed = [manifest(main, fid) for fid in ids]
        assert observed == [manifest(own, fid) for fid in ids]
        balances = [state[1][0] for state in observed]
        assert sum(balances) == 20 and balances[-1] == 4
        if case == "cycle":
            assert all(state[0] == coords for state in observed) and balances[2] == 0
        else:
            assert observed[0][0] == (coords[0] + 8, coords[1]) and balances == [4, 4, 8, 4]

    # Both inbound transfers must reach the relay before its own surplus
    # goes to the last depot, whether that depot is a fleet or a colony.
    for to_planet in (False, True):
        world = work / ("colony-depot" if to_planet else "fleet-depot")
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        relay = record(rows, "fleet", FREIGHTER)
        pid = relay["planet"]
        site = record(rows, "planet", pid)
        site["minerals"][0] = site["installation"]["mines"] = 0
        coords = (relay["x"], relay["y"]) if to_planet else (relay["x"] + 30, relay["y"] + 30)
        design = home_design(rows, "Teamster")
        first, second, depot = (clone_fleet(rows, relay, fid, design) for fid in (6, 7, 8))
        for ship, ironium in ((relay, 4), (first, 8), (second, 9), (depot, 0)):
            ship["cargo"][0] = ironium
            locate(rows, ship, coords, pid if to_planet else -1)
        for ship, target, kind in ((first, relay["id"], FLEET), (second, relay["id"], FLEET),
                                   (relay, pid if to_planet else depot["id"], PLANET if to_planet else FLEET)):
            transport(waypoints(rows, ship)[0]["data"], kind, target, [(SET_AMOUNT, 4)] + [(0, 0)] * 4)
        main, own, _ = generate(host, world, 1, game)
        for packet in (main, own):
            cargo = [manifest(packet, ship["id"])[1][0] for ship in (relay, first, second, depot)]
            assert cargo == [4, 4, 4, 0 if to_planet else 9]
            assert record(packet, "planet", pid)["minerals"][0] == (9 if to_planet else 0)


def dispatch_after_resupply(host, work):
    world = work / "colony"
    game = starting_game(host, world)
    rows = game["segments"][-1]["records"]
    ship = record(rows, "fleet", FREIGHTER)
    design = home_design(rows, "Teamster")
    feeder = clone_fleet(rows, ship, 6, design)
    tender = clone_fleet(rows, ship, 7, design)
    pid, home = ship["planet"], (ship["x"], ship["y"])
    site = record(rows, "planet", pid)
    site["minerals"][:2] = [0, 0]
    site["installation"]["mines"] = 0
    feeder["cargo"][0], tender["cargo"][1] = 10, 2
    transport(locate(rows, ship, home, pid), PLANET, pid, [(SET_AMOUNT, 4), (WAIT, 1)] + [(0, 0)] * 3)
    add_leg(rows, ship, (home[0] + 8, home[1]), 4)
    transport(locate(rows, feeder, home, pid), FLEET, ship["id"], [(UNLOAD_EXACT, 8)] + [(0, 0)] * 4)
    locate(rows, tender, (home[0] + 32, home[1]))
    add_leg(rows, tender, home, 4, PLANET, pid)
    delivery = waypoints(rows, tender)[1]
    delivery["type"] = "waypoint"
    transport(delivery["data"], PLANET, pid, [(0, 0), (UNLOAD_EXACT, 2)] + [(0, 0)] * 3)
    for year in (1, 2, 3):
        main, own, _ = generate(host, world, year, game if year == 1 else None)
        for packet in (main, own):
            pos, cargo, orders = manifest(packet, ship["id"])
            boranium = 0 if year == 1 else 2
            assert cargo[:2] == [4, boranium] and record(packet, "planet", pid)["minerals"][:2] == [4, 0]
            assert manifest(packet, feeder["id"])[1][:2] == [2, 0]
            assert manifest(packet, tender["id"])[1][:2] == [0, 2 - boranium]
            assert pos == (home[0] + (8 if year == 3 else 0), home[1])
            assert orders[0]["task"] == (TRANSPORT if year == 1 else IDLE)
            if year == 1:
                assert (orders[0]["objectType"], orders[0]["id"]) == (PLANET, pid)


def dispatch_target_boundaries(host, work):
    cases = (
        ("self-target", (0, 0), False, 8, (12, 16), IDLE),
        ("east-of-rendezvous", (5, 0), False, 0, (12, 16), TRANSPORT),
        ("north-of-rendezvous", (0, 6), False, 0, (12, 16), TRANSPORT),
        ("hostile-recipient", (0, 0), True, 8, (12, 6), IDLE),
        ("allied-recipient", (0, 0), True, 8, (8, 10), IDLE),
    )
    for name, offset, foreign, dx, ironium, task in cases:
        world = work / name
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        diplomacy(rows)
        ship = record(rows, "fleet", FREIGHTER)
        if name == "hostile-recipient":
            players(rows)[1]["relations"][0] = 2
        if foreign:
            depot = record(rows, "fleet", 513)
        else:
            depot = clone_fleet(rows, ship, 6, home_design(rows, "Teamster"))
        coords = (ship["x"] + 42, ship["y"] + 34)
        depot_coords = (coords[0] + offset[0], coords[1] + offset[1])
        ship["cargo"] = [12, 0, 0, 0, 200]
        depot["cargo"] = [6 if foreign else 16, 0, 0, 0, 50]
        target = ship["id"] if name == "self-target" else depot["id"]
        transport(locate(rows, ship, coords), FLEET, target, [(SET_AMOUNT, 8)] + [(0, 0)] * 4)
        # Keep the depot's own pending Set Amount in the snapshot. Its old
        # wreck target no longer exists, so its cargo stays available here.
        transport(locate(rows, depot, depot_coords), THING, (1 << 13) | 511,
                  [(SET_AMOUNT, depot["cargo"][0])] + [(0, 0)] * 4)
        add_leg(rows, ship, (coords[0] + 8, coords[1]), 4)
        main, owner, visitor = generate(host, world, 1, game)
        for packet in (main, owner):
            position, cargo, route = manifest(packet, ship["id"])
            assert (position, cargo[0], route[0]["task"]) == ((coords[0] + dx, coords[1]), ironium[0], task), name
            if task == TRANSPORT:
                assert route[0]["id"] == depot["id"] and route[0]["transport"][0] == {"action": SET_AMOUNT, "quantity": 8}
        for packet in (main, visitor if foreign else owner):
            position, cargo, route = manifest(packet, depot["id"])
            assert position == depot_coords and cargo[0] == ironium[1] and route[0]["task"] == IDLE, name
        if name in ("hostile-recipient", "allied-recipient"):
            assert (0x2d in messages(owner, ship["id"])) == (name == "allied-recipient")


def scout_recycling(host, work):
    for gift in (False, True):
        world = work / ("gift" if gift else "ordinary")
        game, rows, _, site = prepare(host, world)
        players(rows)[1]["traits"] |= 1 << 5
        design = home_design(rows, "Armed Probe")
        design["gift"] = int(gift)
        design["slots"][0]["item"] = 1  # A basic Quick Jump 5 scout at maximum miniaturization.
        for slot in design["slots"][1:]:
            slot["count"] = 0
        scout, anchor = record(rows, "fleet", 0), record(rows, "fleet", 512)
        locate(rows, scout, (anchor["x"], anchor["y"]), site["id"])["task"] = SCRAP
        main, own, receiver = generate(host, world, 1, game)
        assert 0 not in inventory(main, 0) and 0 not in inventory(own, 0)
        assert record(main, "planet", site["id"])["minerals"] == record(receiver, "planet", site["id"])["minerals"]
        for packet, message in ((own, 0x5d), (receiver, 0x143)):
            report, = (msg for r in packet if r["type"] == "messages" for msg in r["data"]["messages"]
                       if msg["message"] == message and msg["parameters"][3] == site["id"])
            minerals, resources = report["parameters"][1], report["parameters"][4]
            assert (minerals, resources) == ((0, 0) if gift else (2, 2))


def scrap_capacity(host, work):
    for name, occupied, large in (("last-slot", 511, False), ("no-slots", 512, False),
                                  ("partial-salvage", 511, True)):
        game = starting_game(host, work / name)
        rows = game["segments"][-1]["records"]
        fid = FREIGHTER if large else 2
        ship = record(rows, "fleet", fid)
        if large:
            ship["ships"][3] = 400
            home_design(rows, "Teamster").update(built=400, existing=400)
        ship["cargo"][:3] = [31000, 0, 0] if large else [10, 3, 4]
        coords = ship["x"] + 24, ship["y"] + 40
        locate(rows, ship, coords)["task"] = SCRAP
        occupy_salvage_slots(rows, occupied)

        main, own, _ = generate(host, work / name, 1, game)
        assert {r["data"]["id"] for r in main if r["type"] == "thing" and r["data"].get("kind") == 1} == set(range(512))
        for packet in (main, own):
            debris = [r["data"] for r in packet if r["type"] == "thing" and r["data"].get("kind") == 1]
            here = [item["minerals"] for item in debris if (item["x"], item["y"]) == coords]
            if occupied == 512:
                pos, cargo, orders = manifest(packet, fid)
                assert pos == coords and cargo == ship["cargo"] and orders[0]["task"] == IDLE
                assert not here
            else:
                assert fid not in inventory(packet, 0)
                assert here == ([[30000, 0, 0]] if large else [[18, 6, 11]])
        notes = {m["message"] for r in own if r["type"] == "messages" for m in r["data"]["messages"]}
        assert notes & {0x5b, 0x183} == {0x183 if occupied == 512 else 0x5b}


if __name__ == "__main__":
    scenarios = (depleted_fleets, colony_equipment, miner_rendezvous, merge_targets, gift_recipients,
                 orbital_suppliers, mined_cargo_balance, freight_constraints, field_capacity, last_field_slot,
                 retired_supplier, tanker_release, tanker_shortfall, fuel_and_dunnage, delayed_salvage,
                 trader_recycling, battle_orders, battle_delay_notice, mining_fuel, dispatch_ledger, dispatch_amount,
                 scout_recycling, merge_after_departure, dispatch_after_resupply, inhabited_mining, scrap_capacity,
                 landing_capacity, dispatch_target_boundaries, vanished_waypoint_targets,
                 optimal_fuel_boundaries, replayed_colonist_landings)
    run_campaigns({case.__name__: case for case in scenarios})
