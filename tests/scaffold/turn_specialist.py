"""Resolve specialist empire orders and check the native host and private turns."""
from copy import deepcopy
from itertools import permutations
from math import dist

from host_workflows import read_game
from turn_campaigns import (COLONIZE, FIXTURE, FLEET, FREIGHTER, IDLE, PLANET, SPACE, add_leg, create_roster, diplomacy, extend_scout_roster, generate,
                            locate, messages, record, run_campaigns, starting_game, waypoints)
from turn_industry import PACKET_PHYSICS, build_at, flying, launch, planet_messages, prepare, queue_at, remove_starbase


def players(rows):
    return {r["data"]["player"]: r["data"] for r in rows if r["type"] == "player"}


def home_design(rows, title):
    return next(r["data"] for r in rows if r["type"] == "design" and r["data"]["name"]["text"] == title)


def colonization_contest(host, world, loads):
    create_roster(host, world, ["human.r1"] * 3)
    game = read_game(host, world, "game.hst")
    rows = game["segments"][-1]["records"]
    for seat, empire in players(rows).items():
        empire.update(relationCount=3, relations=[int(i != seat) for i in range(3)])
    site = next(r["data"] for r in rows if r["type"] == "planet" and r["data"]["player"] == -1)
    site["environment"] = [50] * 3
    pid = site["id"]
    stars = read_game(host, world, "game.xy")["segments"][0]["stars"]
    coords = (1000 + sum(s["dx"] for s in stars[:pid + 1]), stars[pid]["y"])
    for seat, colonists in enumerate(loads):
        ship = record(rows, "fleet", (seat << 9) + 2)
        ship["cargo"][3] = colonists
        locate(rows, ship, coords, pid)["task"] = COLONIZE
    winner = loads.index(max(loads)) if loads.count(max(loads)) == 1 else -1
    main, first, second = generate(host, world, 1, game)
    third = read_game(host, world, "game.m3")["segments"][-1]
    assert (third["header"]["turn"], third["header"]["player"]) == (1, 2)
    colony = record(main, "planet", pid)
    assert colony["player"] == winner
    for seat, packet in enumerate((first, second, third["records"])):
        fid = (seat << 9) + 2
        assert fid not in inventory(main, seat) and fid not in inventory(packet, seat)
        notices = planet_messages(packet, pid) & {0x6, 0x8, 0x9}
        assert notices == ({0x6} if winner == -1 else {0x8} if seat == winner else {0x9})
        if seat == winner:
            view = record(packet, "planet", pid)
            assert view["minerals"] == colony["minerals"] and view["player"] == seat
    population = colony["minerals"][3]
    assert (population > 0) == (winner >= 0)
    return population


def contested_settlement(host, work):
    for i, loads in enumerate(((25, 25, 10), (10, 25, 25), (25, 10, 25), (10, 20, 25))):
        colonization_contest(host, work / str(i), loads)


def settlement_casualties(host, work):
    results = {loads: colonization_contest(host, work / str(i), loads)
               for i, loads in enumerate(permutations((25, 20, 10)))}
    # Each replay lands the same three forces from identical race files. Even
    # holding the winning player fixed, exchanging the two losers must preserve
    # the surviving population on that same planet.
    assert len(set(results.values())) == 1, results


def colony_templates(host, work):
    cases = (
        ("regular", 9, [0, 1, 2, 4, 5], [0, 1, 2, 4, 5]),
        ("claim-adjuster", 3, [4, 0, 5, 1], [0, 1]),
        ("orbital-colony", 8, [0, 1, 2, 3, 5], [3, 5]),
        ("orbital-empty", 8, [0, 1, 2], []),
        ("adjuster-empty", 3, [4, 5], []),
    )
    for name, trait, template, expected in cases:
        world = work / name
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        seat = players(rows)[0]
        seat["attributes"][14] = trait
        plan = seat["productionTemplate"]
        plan.update(count=len(template), noResearch=1)
        for i, item in enumerate(template):
            plan["items"][i] = dict(item=item, count=10 + item)
        if trait == 8:
            settler = home_design(rows, "Santa Maria")
            module = next(s for s in settler["slots"] if s["category"] == 4096 and s["count"])
            module["item"] = 1
        site = min((r["data"] for r in rows if r["type"] == "planet" and r["data"]["player"] == -1),
                   key=lambda p: sum(abs(v - 50) for v in p["environment"]))
        stars = read_game(host, world, "game.xy")["segments"][0]["stars"]
        pid = site["id"]
        coords = (1000 + sum(s["dx"] for s in stars[:pid + 1]), stars[pid]["y"])
        ship = record(rows, "fleet", 2)
        ship["cargo"][3] = 25
        locate(rows, ship, coords, pid)["task"] = COLONIZE
        main, own, _ = generate(host, world, 1, game)
        for packet in (main, own):
            colony = record(packet, "planet", pid)
            assert colony["player"] == 0 and colony["minerals"][3] > 0
            assert bool(colony["starbase"]) == (trait == 8)
            assert colony["installation"]["noResearch"] == 1
            queue = queue_at(packet, colony)
            # Production runs later in the same year and can prepend a partially built installation.
            if queue and queue[0]["percent"]:
                assert 0 < queue[0]["percent"] < 100 and queue[0]["count"] == 1
                queue = queue[1:]
            assert [(q["objectType"], q["item"], q["count"]) for q in queue] == [
                (PLANET, item, 10 + item) for item in expected], (name, queue)
        assert (0xb if trait == 8 else 0xa) in planet_messages(own, pid)


def install_layer(rows, hull, pods):
    design = home_design(rows, "Armed Probe")
    # Mini and Super Mine Layers have two mine slots. Empty multipurpose slots
    # stay on the design so it can be read back as a normal player blueprint.
    slots = [dict(category=1, item=3, count=1 if hull == 27 else 3)]
    slots.extend(dict(category=256, item=pod, count=count) for pod, count in pods)
    extras = (6146,) if hull == 27 else (12, 6146, 256 | 6144)
    slots.extend(dict(category=category, item=0, count=0) for category in extras)
    design.update(hull=hull, image=hull * 4, slots=slots, armor=60 if hull == 27 else 1200)


def fields(packet):
    return [r["data"] for r in packet if r["type"] == "thing" and r["data"].get("kind") == 0]


def add_hazard_objects(rows, *objects):
    i = next(i for i, r in enumerate(rows) if r["type"] == "thing" and "count" in r["data"])
    rows[i]["data"]["count"] += len(objects)
    rows[i + 1:i + 1] = [dict(type="thing", data=thing) for thing in objects]


def minefield(coords, mine_type, mines, *, owner=1, detonate=False):
    return dict(id=0, player=owner, kind=0, x=coords[0], y=coords[1], mines=mines,
                playerMask=1 << owner, mineType=mine_type, detonateFlag=int(detonate),
                currentPlayerMask=1 << owner, turn=0)


def mineral_packet(coords, minerals, warp, target, *, packet_id=0):
    mass_units = sum((amount + 9) // 10 for amount in minerals)
    return dict(id=packet_id, player=0, kind=1, include=1, warp=warp, decay=0, moved=0, turn=0,
                destinationPlanet=target, maximumMass=mass_units, minerals=minerals, x=coords[0], y=coords[1])


def mine_run(host, world, duration, moving, equipped, saturated=False):
    game = starting_game(host, world)
    rows = game["segments"][-1]["records"]
    seat = players(rows)[0]
    seat["attributes"][14] = 5
    seat["technology"] = [26] * 6
    if equipped:
        install_layer(rows, 27, [(1, 2), (7, 1)])
    ship = record(rows, "fleet", 0)
    start = (ship["x"] + 30, ship["y"] + 30)
    wp = locate(rows, ship, start)
    if saturated:
        # Start above the one-million-mine merge limit even after decay.
        i = next(i for i, r in enumerate(rows) if r["type"] == "thing" and "count" in r["data"])
        rows[i]["data"]["count"] += 1
        rows.insert(i + 1, dict(type="thing", data=dict(
            id=0, player=0, kind=0, x=start[0], y=start[1], mines=2400000,
            playerMask=1, mineType=0, detonateFlag=0, currentPlayerMask=1, turn=0)))
    if moving:
        add_leg(rows, ship, (start[0] + 40, start[1]), 4)
        leg = waypoints(rows, ship)[1]
        leg["type"] = "waypoint"
        wp = leg["data"]
    wp.update(task=6, years=duration, previousYears=duration, reservedTaskWords=[0] * 3)
    for year in (1, 2, 3):
        main, own, _ = generate(host, world, year, game if year == 1 else None)
        main_fields = [(f["id"], f["mineType"], f["x"], f["y"], f["mines"]) for f in fields(main)]
        assert main_fields == [(f["id"], f["mineType"], f["x"], f["y"], f["mines"]) for f in fields(own)]
        fleet = record(main, "fleet", 0)
        private = record(own, "fleet", 0)
        distance = min(16 * year, 40) if moving else 0
        assert fleet["x"] == private["x"] == start[0] + distance and fleet["y"] == private["y"] == start[1]
        order = waypoints(main, fleet)[-1]["data"]
        assert order == waypoints(own, private)[-1]["data"]
        notes = [m for r in own if r["type"] == "messages" for m in r["data"]["messages"]
                 if m["goto"] == 0x8000 and m["message"] in (0xbf, 0xc3, 0xc4)]
        yield year, main_fields, order, notes


def mine_schedule(host, work):
    for name, duration, moving, equipped in (
        ("once", 0, False, True), ("two-years", 1, False, True), ("continuous", 5, False, True),
        ("moving", 5, True, True), ("no-pods", 0, False, False),
    ):
        previous_mass = {}
        for year, fs, order, notices in mine_run(host, work / name, duration, moving, equipped):
            laying = equipped and (duration == 5 or year <= 1 + duration)
            assert (order["task"] == 6) == (equipped and (duration == 5 or year <= duration))
            if order["task"] == 6:
                assert order["years"] == (5 if duration == 5 else duration - year)
            mass = {kind: sum(amount for _, field_type, _, _, amount in fs if field_type == kind) for kind in (0, 2)}
            if laying:
                # Two standard pods and one speed trap lay half as much while travelling.
                amounts = [20, 100] if moving else [40, 200]
                assert sorted(m["parameters"][1] for m in notices) == amounts
                assert all(mass[k] > previous_mass.get(k, 0) for k in mass)
                if year == 1:
                    assert sorted(mass.values()) == amounts
            elif equipped:
                assert not notices and all(0 < mass[k] < previous_mass[k] for k in mass)
            else:
                assert not fs and [m["message"] for m in notices] == ([0xbf] if year == 1 else [])
            previous_mass = mass

    year, fs, order, notices = next(mine_run(host, work / "saturated-field", 0, False, True, saturated=True))
    assert year == 1 and order["task"] == IDLE
    small, large, trap = sorted((kind, amount) for _, kind, _, _, amount in fs)
    assert small == (0, 200) and trap == (2, 40)
    assert large[0] == 0 and 1000000 < large[1] <= 1200000
    assert sorted(m["parameters"][1] for m in notices) == [40, 200]


def mine_notices(host, work):
    previous = set()
    for year, fs, _, notices in mine_run(host, work / "overlap", 5, True, True):
        ids = {fid for fid, _, _, _, _ in fs}
        new_fields = len(ids - previous)
        created = sum(m["message"] == 0xc3 for m in notices)
        increased = sum(m["message"] == 0xc4 for m in notices)
        assert (created, increased) == (new_fields, 2 - new_fields), (year, previous, fs, notices)
        previous = ids


def minefield_corridor_limits(host, work):
    # Keep the nearest field first while ordering the other eight from
    # either end of the corridor. Each pair of fields is disjoint.
    for name, order in (("ascending", range(9)), ("reversed-tail", (0, *range(8, 0, -1))),
                        ("demolition", range(9))):
        world = work / name
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        diplomacy(rows, False)
        if name == "demolition":
            players(rows)[1]["attributes"][14] = 5
        scout = record(rows, "fleet", 1)
        scout_design = home_design(rows, "Long Range Scout")
        locate(rows, scout, (1450, 1400))
        add_leg(rows, scout, (1531, 1400), 9)
        marker = next(i for i, r in enumerate(rows) if r["type"] == "thing" and "count" in r["data"])
        rows[marker]["data"]["count"] += len(order)
        for mine_id, distance in enumerate(order):
            minefield = dict(id=mine_id, player=1, kind=0, x=1455 + distance * 8, y=1400, mines=4,
                             playerMask=2, mineType=2, detonateFlag=0, currentPlayerMask=2, turn=0)
            rows.insert(marker + 1 + mine_id, dict(type="thing", data=minefield))
        main, own, foreign = generate(host, world, 1, game, seed=11)
        for packet in (main, own):
            stopped = record(packet, "fleet", 1)
            assert (stopped["x"], stopped["y"], stopped["orderCount"]) == (1453, 1400, 2)
            assert stopped["ships"] == scout["ships"] and stopped["damage"] == scout["damage"]
        assert sorted(field["x"] for field in fields(main)) == list(range(1463, 1520, 8))
        assert 0xc5 in messages(own, 1)
        revealed = [r["data"]["name"] for r in foreign if r["type"] == "design"]
        assert (scout_design["name"] in revealed) == (name == "demolition")


def detonation_result(host, world, hull, owners, scouts=0, count=1, active=True):
    game = starting_game(host, world)
    rows = game["segments"][-1]["records"]
    for p in players(rows).values():
        p["attributes"][14] = 5
    if hull in (27, 28):
        install_layer(rows, hull, [(1, 1), (7, 1)])
    ship = record(rows, "fleet", 0)
    ship["ships"][0] = count
    ship["ships"][1] = scouts
    for title, added in (("Armed Probe", count - 1), ("Long Range Scout", scouts)):
        design = home_design(rows, title)
        design["built"] += added
        design["existing"] += added
    coords = (ship["x"] + 43, ship["y"] - 27)
    locate(rows, ship, coords)
    i = next(i for i, r in enumerate(rows) if r["type"] == "thing" and "count" in r["data"])
    rows[i]["data"]["count"] += len(owners)
    for j, owner in enumerate(owners):
        item = dict(id=owners[:j].count(owner), player=owner, kind=0, x=coords[0], y=coords[1], mines=144,
                    playerMask=3, mineType=0, detonateFlag=int(active), currentPlayerMask=3, turn=0)
        rows.insert(i + 1 + j, dict(type="thing", data=item))
    main, own, foreign = generate(host, world, 1, game)
    def state(packet):
        survivors = [r["data"] for r in packet if r["type"] == "fleet" and r["data"]["id"] == 0]
        return (survivors[0]["ships"][:2], survivors[0]["damage"][:2]) if survivors else ([], [])
    assert state(main) == state(own)
    field_counts = [(f["player"], f["mines"]) for f in fields(main)]
    notices = [{m["message"] for r in packet if r["type"] == "messages" for m in r["data"]["messages"]}
               for packet in (own, foreign)]
    return state(main), field_counts, notices


def mine_detonation(host, work):
    cases = (
        # Each expected pair counts surviving layers (or scouts in the ordinary scout case) and escorts.
        ("idle", 27, [1], 0, 1, False, [1, 0], False, None, None),
        ("immune", 27, [0], 0, 1, True, [1, 0], False, None, None),
        ("overlap", 27, [0, 1], 0, 1, True, [], False, 0x15f, 0xcc),
        ("own-scout", 4, [0], 0, 1, True, [], False, 0x162, None),
        ("single-heavy", 28, [1], 0, 1, True, [], False, 0x15f, 0xcc),
        ("destroyed-before-second-field", 28, [1, 1], 0, 1, True, [], False, 0x15f, 0xcc),
        ("heavy-wing", 28, [1], 0, 5, True, [5, 0], True, 0x160, 0x163),
        ("mixed", 28, [1], 1, 1, True, [1, 0], True, 0x161, 0x164),
        ("own-mixed", 28, [0], 1, 5, True, [5, 0], False, 0x164, None),
    )
    for name, hull, owners, scouts, count, active, expected, damaged, own_notice, foreign_notice in cases:
        (ships, damage), counts, (own, foreign) = detonation_result(
            host, work / name, hull, owners, scouts, count, active)
        assert ships == expected and bool(any(damage)) == damaged, (name, ships, damage)
        assert counts == [(owner, 106 if active else 134) for owner in owners]
        impact_notices = {0xcc, 0x15f, 0x160, 0x161, 0x162, 0x163, 0x164}
        for seen, notice in ((own, own_notice), (foreign, foreign_notice)):
            assert seen & impact_notices == ({notice} if notice is not None else set()), (name, seen)

    single, _, _ = detonation_result(host, work / "one-hit", 28, [1], count=5)
    paired, counts, _ = detonation_result(host, work / "second-field", 28, [1, 1], count=5)
    assert paired == single and counts == [(1, 106), (1, 106)]


def minefield_collision_edges(host, work):
    # Four conventional-engine hulls hit the heavy minefield minimum exactly.
    # Compare an own detonation, plus damage of less than one recorded step on armor.
    for name, count, engines, armor, owner, expected_damage, damage_steps, own_code, foreign_code in (
        ("heavy-minimum", 4, 3, False, 1, 6000, 100, 0xc6, 0xca),
        ("own-detonation", 4, 3, False, 0, 1500, 18, 0x163, None),
        ("armor-floor", 5, 1, True, 1, 500, 1, 0x160, 0x163),
        ("armor-control", 5, 3, True, 1, 1500, 1, 0x160, 0x163),
    ):
        world = work / name
        game, rows, _, _ = prepare(host, world)
        diplomacy(rows, False)
        moving = name == "heavy-minimum"
        if not moving:
            players(rows)[owner]["attributes"][14] = 5
        ship = record(rows, "fleet", 0)
        ship["ships"][0] = count
        ship["cargo"][4] = 4000
        design = home_design(rows, "Armed Probe")
        # Compare the fully equipped Nubian with a saved design that has one engine per hull.
        slots = [dict(category=1, item=3, count=engines), dict(category=4, item=9, count=1)]
        armor_slot = dict(category=8, item=11, count=3) if armor else dict(category=0, item=0, count=0)
        slots.extend(dict(armor_slot) for _ in range(11))
        design.update(hull=29, image=124, armor=54500 if armor else 5000, slots=slots,
                      existing=count, built=count)
        origin = (1450, 1400)
        locate(rows, ship, origin)
        field_coords = (1490, 1400) if moving else origin
        if moving:
            add_leg(rows, ship, (1531, 1400), 9)
        add_hazard_objects(rows, minefield(field_coords, int(moving), 10000, owner=owner, detonate=not moving))
        main, own, foreign = generate(host, world, 1, game, seed=1 if moving else 12345)
        position = (1476, 1400) if moving else origin
        for packet in (main, own):
            survivor = record(packet, "fleet", 0)
            assert (survivor["x"], survivor["y"]) == position and survivor["ships"] == ship["ships"]
            assert survivor["damage"][0] >> 7 == damage_steps
        notices = {0xc6, 0xca, 0x160, 0x163}
        for packet, code in ((own, own_code), (foreign, foreign_code)):
            reports = [m for r in packet if r["type"] == "messages" for m in r["data"]["messages"] if m["message"] in notices]
            assert [(m["message"], m["parameters"][-1]) for m in reports] == (
                [(code, expected_damage)] if code is not None else [])

    # An in-flight mineral packet and a minefield at the crash site are distinct
    # from the old salvage. Merge into a wreck only when one already exists.
    for old_wreck in (False, True):
        world = work / ("reuse-wreck" if old_wreck else "new-wreck")
        game, rows, _, colony = prepare(host, world)
        diplomacy(rows, False)
        ship = record(rows, "fleet", FREIGHTER)
        ship["cargo"][0] = 140
        locate(rows, ship, (1450, 1400))
        add_leg(rows, ship, (1531, 1400), 9)
        crash = (1476, 1400)
        things = [minefield(crash, 0, 10000), mineral_packet((1471, 1425), [0, 100, 0], 1, colony["id"])]
        if old_wreck:
            things.append(mineral_packet(crash, [20, 0, 0], 0, 1023, packet_id=1))
        add_hazard_objects(rows, *things)
        main, own, _ = generate(host, world, 1, game, seed=1)
        for packet in (main, own):
            assert FREIGHTER not in inventory(packet, 0)
            flight, wreck = [r["data"] for r in packet if r["type"] == "thing" and r["data"].get("kind") == 1]
            assert (flight["warp"], flight["minerals"], flight["destinationPlanet"]) == (1, [0, 100, 0], colony["id"])
            assert (wreck["warp"], wreck["minerals"], wreck["destinationPlanet"]) == (0, [160 if old_wreck else 140, 0, 0], 1023)
            assert all((thing["x"], thing["y"]) == crash for thing in (flight, wreck))
        notices = [m for r in own if r["type"] == "messages" for m in r["data"]["messages"] if m["message"] == 0xc8]
        assert len(notices) == 1 and notices[0]["parameters"][-2:] == list(crash)

    # A larger allied speed trap overlaps the enemy trap. Only the enemy
    # interrupts the scout, even when both fields cover the hit location.
    fixture = FIXTURE.parents[2] / "smallai4" / "checkpoints" / "000"
    for overlap in (False, True):
        world = work / ("allied-overlap" if overlap else "enemy-only")
        game = starting_game(host, world, fixture)
        rows = game["segments"][-1]["records"]
        for seat, empire in players(rows).items():
            relation = [0] * 5
            if seat == 0:
                relation[1:3] = [2, 1]
            elif seat in (1, 2):
                relation[0] = 2 if seat == 1 else 1
            empire.update(relationCount=5, relations=relation)
        scout = record(rows, "fleet", 1)
        locate(rows, scout, (1450, 1400))
        add_leg(rows, scout, (1531, 1400), 9)
        things = [minefield((1455, 1400), 2, 4)]
        if overlap:
            things.append(minefield((1455, 1400), 2, 160, owner=2))
        add_hazard_objects(rows, *things)
        main, own, enemy = generate(host, world, 1, game, seed=11)
        for packet in (main, own):
            stopped = record(packet, "fleet", 1)
            assert (stopped["x"], stopped["y"], stopped["orderCount"]) == (1456, 1400, 2)
            assert stopped["ships"] == scout["ships"] and stopped["damage"] == scout["damage"]
        assert 0xc5 in messages(own, 1) and 0xc9 in messages(enemy, 1)
        assert [(field["player"], field["mines"]) for field in fields(main)] == ([(2, 157)] if overlap else [])


def mine_sweep_diplomacy(host, work):
    # A stationary base is the only armed design. Its single Laser sweeps
    # 40 hostile mines per turn. Natural decay still applies for both relations.
    for friendly in (False, True):
        world = work / ("allied-field" if friendly else "hostile-field")
        game, rows, home, _ = prepare(host, world)
        diplomacy(rows, friendly)
        ship = record(rows, "fleet", 0)
        for r in rows:
            if r["type"] == "design":
                for slot in r["data"]["slots"]:
                    if slot["category"] == 16:
                        slot["count"] = 0
        station = next(r["data"] for r in rows if r["type"] == "design" and r["data"]["designId"] == 16)
        next(slot for slot in station["slots"] if slot["category"] == 16).update(count=1, item=0)
        add_hazard_objects(rows, minefield((ship["x"], ship["y"]), 0, 1000))
        main, own, foreign = generate(host, world, 1, game, seed=1)
        assert all([(field["player"], field["mines"]) for field in fields(packet)] == [(1, 940 if friendly else 900)]
                   for packet in (main, own, foreign))
        for packet, code in ((own, 0xf4), (foreign, 0xbe)):
            notices = [m for r in packet if r["type"] == "messages" for m in r["data"]["messages"] if m["message"] == code]
            assert [m["parameters"][1] for m in notices] == ([] if friendly else [40])
        assert (0xf4 in planet_messages(own, home["id"])) == (not friendly)
        assert 0xc2 not in messages(own, 0)


def mine_sweep_power_limit(host, work):
    # Each Nubian has 36 Big Mutha Cannons. The fleet's aggregate sweeping
    # power crosses the signed 32-bit range between the two cases.
    for count in (18000, 19000):
        world = work / str(count)
        game, rows, _, _ = prepare(host, world)
        for seat, empire in players(rows).items():
            empire["relations"][1 - seat] = 2
        ship = record(rows, "fleet", 0)
        ship["ships"][0] = count
        ship["cargo"][4] = 4000
        design = home_design(rows, "Armed Probe")
        slots = [dict(category=1, count=3, item=3)]
        slots.extend(dict(category=16, count=3, item=21) for _ in range(12))
        design.update(hull=29, image=124, armor=5000, slots=slots, existing=count, built=count)
        coords = (1450, 1400)
        locate(rows, ship, coords)
        add_hazard_objects(rows, minefield(coords, 0, 1000))
        main, own, foreign = generate(host, world, 1, game)
        for packet in (main, own):
            fleet = record(packet, "fleet", 0)
            assert (fleet["x"], fleet["y"]) == coords and fleet["ships"] == ship["ships"]
        assert all(not fields(packet) for packet in (main, own, foreign))
        for packet, code in ((own, 0xc2), (foreign, 0xbe)):
            reports = [m["parameters"] for r in packet if r["type"] == "messages" for m in r["data"]["messages"]
                       if m["message"] == code]
            assert len(reports) == 1 and reports[0][1:3] == [940, 0]


def gift_order(rows, ship):
    wp = locate(rows, ship, (ship["x"], ship["y"]), ship["planet"])
    wp.update(task=9, recipient=0, reservedTaskWords=[0] * 4)


def inventory(packet, seat):
    return {r["data"]["id"]: r["data"] for r in packet if r["type"] == "fleet" and r["data"]["player"] == seat}


def gift_capacity(host, work):
    for name in ("passengers", "hostile", "full-fleet", "one-slot-short", "reuse-last", "full-designs"):
        world = work / name
        game = starting_game(host, world)
        rows = game["segments"][-1]["records"]
        diplomacy(rows)
        people = players(rows)
        sender = int(name == "full-fleet")
        receiver = 1 - sender
        if name == "full-fleet":
            extend_scout_roster(rows, 512)
        ship = record(rows, "fleet", 513 if sender else FREIGHTER)
        ship["cargo"][:4] = [3, 4, 1, 4 if name == "passengers" else 0]
        if name == "hostile":
            people[receiver]["relations"][sender] = 2
        if name in ("one-slot-short", "reuse-last", "full-designs"):
            # This seat begins with two designs. Reserve one slot for a mixed fleet
            # or fill the rack and make its last design a matching former gift.
            blueprint = home_design(rows, "Spore Cloud")
            index = next(i for i, r in enumerate(rows) if r["data"] is blueprint)
            total = 15 if name == "one-slot-short" else 16
            for slot in range(2, total):
                source = home_design(rows, "Teamster") if slot == 15 and name == "reuse-last" else blueprint
                new = deepcopy(source)
                new.update(designId=slot, built=0, existing=0, gift=int(source is not blueprint))
                new["name"] = dict(text=f"Reserve {slot}")
                rows.insert(index + slot - 1, dict(type="design", data=new))
            people[receiver]["designCount"] = total
            if name == "one-slot-short":
                # Move a real scout into the offered fleet and remove its original empty fleet.
                escort = record(rows, "fleet", 1)
                ship["ships"][1] = 1
                j = next(i for i, r in enumerate(rows) if r["data"] is escort)
                del rows[j:j + 1 + escort["orderCount"]]
                people[sender]["fleetCount"] -= 1
        gift_order(rows, ship)
        original = inventory(rows, receiver)
        main, m1, m2 = generate(host, world, 1, game)
        sent, received = (m1, m2) if sender == 0 else (m2, m1)
        dest = inventory(main, receiver)
        initial_designs = people[receiver]["designCount"]
        assert players(main)[receiver]["designCount"] == players(received)[receiver]["designCount"] == initial_designs
        if name == "reuse-last":
            new_ids = set(dest) - set(original)
            assert len(new_ids) == 1 and ship["id"] not in inventory(main, sender)
            fid, = new_ids
            for packet in (main, received):
                result = record(packet, "fleet", fid)
                assert result["ships"][15] == sum(result["ships"]) == 1 and result["cargo"][:4] == [3, 4, 1, 0]
            assert 0x14d in messages(sent, fid) and 0x14e in messages(received, fid)
        else:
            notice = {"passengers": 0x149, "hostile": 0x14c}.get(name, 0x14a)
            assert notice in messages(sent, ship["id"]), (name, messages(sent, ship["id"]))
            assert set(dest) == set(original) == set(inventory(received, receiver))
            for packet in (main, sent):
                remaining = record(packet, "fleet", ship["id"])
                assert remaining["ships"] == ship["ships"] and remaining["cargo"][:4] == ship["cargo"][:4]
                assert waypoints(packet, remaining)[0]["data"]["task"] == IDLE
            if notice == 0x14a:
                assert any(m["message"] == 0x14b for r in received if r["type"] == "messages" for m in r["data"]["messages"])


def packet_immunity(host, work):
    # Gravity and temperature immunity push those axes away from the midpoint.
    # Radiation still moves towards the sender's ideal. Check temporary and
    # permanent changes separately, including both ends of the habitable scale.
    for initial, batch, current, permanent in (
        ([45, 55, 65], 10, [44, 55, 64], [45, 55, 65]),
        ([45, 55, 65], 60, [42, 58, 56], [45, 56, 64]),
        ([2, 98, 65], 60, [1, 99, 56], [2, 99, 64]),
        ([1, 99, 65], 60, [1, 99, 56], [1, 99, 64]),
        ([98, 2, 65], 60, [99, 1, 56], [98, 1, 64]),
        ([50, 49, 65], 60, [53, 46, 56], [50, 48, 64]),
    ):
        world = work / f"impact-{initial[0]}-{batch}"
        _, dest, main, _, _ = launch(host, world, driver=13, catcher=None, warp=11, packet=17,
                                     batch=batch, major_trait=PACKET_PHYSICS, environment=initial, immune_axes=(0, 1))
        for year in (2, 3, 4):
            assert len(flying(main)) == 1
            main, sender, receiver = generate(host, world, year)
        assert not flying(main)
        colony = record(main, "planet", dest)
        assert (colony["environment"], colony["environmentOriginal"]) == (current, permanent)
        assert 0x133 in planet_messages(sender, dest)
        if batch == 10:
            returned = record(receiver, "planet", dest)
            assert colony["player"] == returned["player"] == 1
            assert (returned["environment"], returned["environmentOriginal"]) == (current, permanent)
        else:
            assert colony["player"] == -1 and 0xda in planet_messages(receiver, dest)
            assert 0x131 in planet_messages(sender, dest)

    # A permanent improvement can reach the sender's optimum in one hit,
    # even if the impact rolls enough improvements to overshoot it.
    world = work / "permanent-ideal-cap"
    _, dest, main, _, _ = launch(host, world, driver=13, catcher=None, warp=11, packet=17,
                                 batch=60, major_trait=PACKET_PHYSICS, environment=[49] * 3)
    for year in (2, 3, 4):
        assert len(flying(main)) == 1
        main, sender, receiver = generate(host, world, year)
    assert not flying(main)
    colony = record(main, "planet", dest)
    assert (colony["environment"], colony["environmentOriginal"]) == ([50] * 3, [49, 50, 50])
    for packet, message in ((sender, 0x131), (receiver, 0x132)):
        changes = [m["parameters"] for r in packet if r["type"] == "messages" for m in r["data"]["messages"]
                   if m["message"] == message and m["goto"] == dest]
        assert changes == [[1, 1, dest, 1], [1, 2, dest, 1]]


def packet_impact_edges(host, work):
    # A large Packet Physics payload rolls enough lasting changes to overshoot
    # the sender's ideal. The permanent defaults can advance only one point.
    world = work / "permanent-impact-limit"
    game, rows, _, colony = prepare(host, world)
    players(rows)[0]["attributes"][14] = PACKET_PHYSICS
    colony["environment"] = [49] * 3
    colony["installation"]["defenses"] = 0
    remove_starbase(colony)
    dock = record(rows, "fleet", 512)
    pid = colony["id"]
    add_hazard_objects(rows, mineral_packet((dock["x"] + 4, dock["y"]), [25000, 25000, 0], 8, pid))
    main, own, foreign = generate(host, world, 1, game)
    assert not flying(main)
    planet = record(main, "planet", pid)
    assert planet["player"] == -1 and planet["environment"] == [50, 50, 49]
    assert planet.get("environmentOriginal", planet["environment"]) == [50, 50, 49]
    assert 0xda in planet_messages(foreign, pid)
    for packet, code in ((own, 0x131), (foreign, 0x132)):
        changes = [m["parameters"] for r in packet if r["type"] == "messages" for m in r["data"]["messages"]
                   if m["message"] == code and m["goto"] == pid]
        assert changes == [[1, 0, pid, 1], [1, 1, pid, 1]]


def packet_overcrowded_impact(host, work):
    # Four light-years from the same undefended colony, a Warp 12 impact has
    # enough energy to kill the entire population even in the crowded case.
    for population in (8000, 50000):
        world = work / ("overcrowded" if population == 50000 else "ordinary")
        game, rows, _, colony = prepare(host, world)
        colony["minerals"][3] = population
        colony["installation"]["defenses"] = 0
        remove_starbase(colony)
        dock = record(rows, "fleet", 512)
        pid = colony["id"]
        add_hazard_objects(rows, mineral_packet((dock["x"] + 4, dock["y"]), [25000, 25000, 0], 8, pid))
        main, _, foreign = generate(host, world, 1, game)
        impact = record(main, "planet", pid)
        assert not flying(main) and impact["player"] == -1 and impact["minerals"][3] == 0
        assert 0xda in planet_messages(foreign, pid)


def route_handoff(host, work):
    for case in ("routed", "no-route", "foreign", "space", "explicit-waypoint", "empty-tank", "fuel-starved", "single-build", "new-build"):
        world = work / case
        game, rows, home, dest = prepare(host, world)
        ship, other = record(rows, "fleet", FREIGHTER), record(rows, "fleet", 512)
        start, target = (ship["x"], ship["y"]), (other["x"], other["y"])
        planet = home["id"]
        if case != "no-route":
            home.update(routing=1, route=dest["id"] + 1, reservedRoute=0)
        if case == "foreign":
            start, planet = target, dest["id"]
            dest.update(routing=1, route=home["id"] + 1, reservedRoute=0)
        elif case == "space":
            start, planet = (start[0] + 18, start[1] + 24), -1
        elif case in ("empty-tank", "fuel-starved"):
            remove_starbase(home)
            ship["cargo"][4] = 0
            if case == "fuel-starved":
                home_design(rows, "Teamster").update(hull=3, slots=[dict(category=1, item=6, count=1),
                                                                  dict(category=2, item=1, count=2),
                                                                  dict(category=8, item=7, count=5),
                                                                  dict(category=0, item=0, count=0)])
        locate(rows, ship, start, planet)["task"] = 8  # Follow the colony's fleet route.
        if case == "explicit-waypoint":
            add_leg(rows, ship, (start[0] + 4, start[1]), 2)
        built = {"single-build": 1, "new-build": 2}.get(case, 0)
        if built:
            build_at(rows, home, [(FLEET, 3, built)])
        initial_ids = set(inventory(rows, 0))
        previous = start
        for year in (1, 2):
            main, private, _ = generate(host, world, year, game if year == 1 else None)
            if built:
                fid, = set(inventory(main, 0)) - initial_ids
            else:
                fid = FREIGHTER
            fleet, reported = record(main, "fleet", fid), record(private, "fleet", fid)
            legs = [r["data"] for r in waypoints(main, fleet)]
            position = (fleet["x"], fleet["y"])
            assert position == (reported["x"], reported["y"])
            assert legs == [r["data"] for r in waypoints(private, reported)]
            if case in ("no-route", "space", "foreign", "explicit-waypoint"):
                expected = (start[0] + 4, start[1]) if case == "explicit-waypoint" else start
                assert len(legs) == 1 and position == expected and 0x127 not in messages(private, fid)
            elif case == "fuel-starved":
                assert position == start and fleet["cargo"][4] == 0
                assert len(legs) == 2 and legs[-1]["id"] == dest["id"] and legs[-1]["warp"] == 0
                assert (0x128 in messages(private, fid)) == (year == 1)
            else:
                last = legs[-1]
                assert (len(legs), last["objectType"], last["id"], last["warp"]) == (
                    2, PLANET, dest["id"], 1 if case == "empty-tank" else 6)
                if built:
                    assert fleet["ships"][3] == sum(fleet["ships"]) == built and reported["ships"] == fleet["ships"]
                if year == 1:
                    expected_notice = {0: 0x127, 1: 0x31, 2: 0x32}[built]
                    assert expected_notice in messages(private, fid)
                if built and year == 1:
                    assert position == start and fleet["planet"] == planet
                else:
                    assert dist(position, target) < dist(previous, target)
                previous = position


def mystery_trader_offers(host, work):
    # These launches exercise the normal random-event lottery. Seed 255
    # rolls a Jump Gate on both sides of its early-offer restriction.
    for age, seed, offer, warp in ((39, 5, None, None), (49, 5, 0x80, 10),
                                   (49, 114, 0x1000, 8), (118, 371, 0x80, 11),
                                   (148, 183, 0x400, 12), (178, 255, 0, 10),
                                   (180, 255, 0x800, 10), (250, 8, 0x4, 9)):
        world = work / f"{age}-{seed}"
        game = starting_game(host, world)
        game["segments"][-1]["header"]["turn"] = age
        main, own, other = generate(host, world, age + 1, game, seed=seed)
        traders = [r["data"] for r in main if r["type"] == "thing" and r["data"].get("kind") == 3]
        assert [(t["gifts"], t["warp"]) for t in traders] == ([(offer, warp)] if offer is not None else [])
        if traders:
            trader, = traders
            assert trader["x"] != trader["destinationX"] and trader["y"] != trader["destinationY"]
            assert ({trader["x"], trader["destinationX"]} == {1020, 1780}
                    or {trader["y"], trader["destinationY"]} == {1020, 1780})
        for packet in (own, other):
            notices = [m["parameters"] for r in packet if r["type"] == "messages"
                       for m in r["data"]["messages"] if m["message"] == 0x12b]
            assert notices == ([[(3 << 13) | trader["id"]]] if traders else [])

    world = work / "full-trader-roster"
    game = starting_game(host, world)
    segment = game["segments"][-1]
    segment["header"]["turn"] = 250
    rows = segment["records"]
    marker = next(i for i, r in enumerate(rows) if r["type"] == "thing" and "count" in r["data"])
    rows[marker]["data"]["count"] += 512
    for index in range(512):
        trader = dict(id=index, kind=3, player=0, include=1, playerMask=0, reserved=0, turn=0, warp=13,
                      gifts=0, x=1020 + index % 32, y=1020 + index // 32, destinationX=1770, destinationY=1240)
        rows.insert(marker + 1 + index, dict(type="thing", data=trader))
    main, own, other = generate(host, world, 251, game, seed=8)
    traders = [r["data"] for r in main if r["type"] == "thing" and r["data"].get("kind") == 3]
    assert sorted(t["id"] for t in traders) == list(range(512))
    assert all(t["warp"] == 13 and t["gifts"] == 0 and t["x"] > 1020 + t["id"] % 32 for t in traders)
    for packet in (own, other):
        assert all(m["message"] != 0x12b for r in packet if r["type"] == "messages" for m in r["data"]["messages"])


if __name__ == "__main__":
    scenarios = (colony_templates, mine_schedule, mine_notices, minefield_corridor_limits, mine_detonation, gift_capacity,
                 packet_immunity, packet_impact_edges, packet_overcrowded_impact, minefield_collision_edges,
                 mine_sweep_diplomacy, mine_sweep_power_limit, route_handoff, contested_settlement,
                 settlement_casualties, mystery_trader_offers)
    run_campaigns({case.__name__: case for case in scenarios})
