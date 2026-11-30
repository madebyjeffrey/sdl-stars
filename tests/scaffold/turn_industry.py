"""Generate native production, packet delivery and starbase repair turns."""
from copy import deepcopy
import json
import math

from host_workflows import read_game, run
from turn_campaigns import (FLEET, FREIGHTER, PLANET, SCRAP, UNLOAD, create_roster, diplomacy, extend_scout_roster,
                            generate, locate, messages, occupy_salvage_slots, record, run_campaigns, starting_game,
                            station_slots, transport, waypoints)

PACKET_PHYSICS = 6
INTERSTELLAR_TRAVELER = 7


def build_at(rows, site, entries):
    index = next(i for i, r in enumerate(rows) if r["data"] is site)
    assert rows[index + 1]["type"] != "productionQueue"
    rows.insert(index + 1, dict(type="productionQueue", data=dict(
        queue=[dict(count=count, item=item, objectType=kind, percent=0, reserved=0)
               for kind, item, count in entries])))


def prepare(host, world):
    game = starting_game(host, world)
    rows = game["segments"][0]["records"]
    diplomacy(rows)
    for row in rows:
        if row["type"] == "player":
            row["data"].update(technology=[26] * 6, researchPercent=0)
    sender, receiver = [record(rows, "planet", record(rows, "fleet", fid)["planet"]) for fid in (0, 512)]
    for p in (sender, receiver):
        p["minerals"] = [6000, 6000, 6000, 8000]
        p["installation"]["factories"] = 300
    return game, rows, sender, receiver


def launch(host, world, *, driver=9, catcher=9, warp=7, packet=14, major_trait=None, mixed=False, aim=True, batch=1, environment=None,
           immune_axes=(), salvage_slots=0, receiver_trait=None):
    game, rows, sender, receiver = prepare(host, world)
    player = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 0)
    if environment is not None:
        receiver["environment"] = list(environment)
    if major_trait is not None:
        player["attributes"][14] = major_trait
    if receiver_trait is not None:
        receiver_owner = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 1)
        receiver_owner["attributes"][14] = receiver_trait
    for axis in immune_axes:
        for key in ("environment", "environmentMinimum", "environmentMaximum"):
            player[key][axis] = -1
    for seat, item in enumerate((driver, catcher)):
        if item is not None:
            station_slots(rows, seat)[0].update(item=item, count=1)
    sender.update(packetTarget=receiver["id"] + 1 if aim else 0, packetWarp=warp - 4)
    purchases = [(PLANET, packet, batch)]
    if mixed:
        purchases.extend([(PLANET, 15, 1), (PLANET, 16, 1)])
    build_at(rows, sender, purchases)
    if salvage_slots:
        occupy_salvage_slots(rows, salvage_slots)
    main, private, foreign = generate(host, world, 1, game)
    return sender["id"], receiver["id"], main, private, foreign


def flying(rows):
    return [r["data"] for r in rows if r["type"] == "thing" and r["data"].get("kind") == 1
            and r["data"]["warp"] > 0]


def planet_messages(rows, pid):
    return {m["message"] for row in rows if row["type"] == "messages" for m in row["data"]["messages"]
            if m["goto"] == pid}


def packet_launch(host, work):
    # One year from the same opening isolates launch speed, decay and mixed cargo.
    cases = (
        ("iron", {}, [100, 0, 0], 0),
        ("boranium", dict(packet=15), [0, 100, 0], 0),
        ("germanium", dict(packet=16), [0, 0, 100], 0),
        ("mixed", dict(packet=17), [40, 40, 40], 0),
        ("generic", dict(packet=6), [40, 40, 40], 0),
        ("combined", dict(mixed=True), [100, 100, 100], 0),
        ("physics", dict(major_trait=PACKET_PHYSICS), [70, 0, 0], 0),
        ("physics-mixed", dict(major_trait=PACKET_PHYSICS, packet=17), [25, 25, 25], 0),
        ("one-over", dict(warp=8), [90, 0, 0], 1),
        ("two-over", dict(warp=9), [88, 0, 0], 2),
        ("three-over", dict(warp=10), [75, 0, 0], 3),
        ("below-minimum", dict(warp=4), [100, 0, 0], 0),
        ("above-driver-limit", dict(warp=11), [100, 0, 0], 0),
        ("interstellar", dict(major_trait=INTERSTELLAR_TRAVELER), [90, 0, 0], 1),
        ("interstellar-decay-cap", dict(major_trait=INTERSTELLAR_TRAVELER, warp=10), [75, 0, 0], 3),
        ("no-driver", dict(driver=None), None, 0),
        ("no-target", dict(aim=False), None, 0),
    )
    for name, options, minerals, decay in cases:
        source, dest, main, own, _ = launch(host, work / name, **options)
        notes = planet_messages(own, source)
        speed = 7 if name in ("below-minimum", "above-driver-limit") else options.get("warp", 7)
        for rows in (main, own):
            packets = flying(rows)
            if minerals is None:
                assert not packets and 0x129 in notes, name
            else:
                packet, = packets
                assert (packet["destinationPlanet"], packet["minerals"], packet["decay"]) == (dest, minerals, decay), name
                assert packet["warp"] + 4 == speed
                assert 0xd3 in notes
        if name == "combined":
            assert 0xd4 in notes

    for occupied in (511, 512):
        source, dest, main, own, _ = launch(host, work / f"packet-slots-{occupied}", salvage_slots=occupied)
        for packet in (main, own):
            flights = [(p["id"], p["destinationPlanet"], p["minerals"]) for p in flying(packet)]
            assert flights == ([(511, dest, [100, 0, 0])] if occupied == 511 else [])
        existing = [r["data"]["id"] for r in main if r["type"] == "thing"
                    and r["data"].get("kind") == 1 and not r["data"]["warp"]]
        assert sorted(existing) == list(range(occupied))
        assert (0xd3 in planet_messages(own, source)) == (occupied == 511)

    # Compare the mass limit for one large launch and for two launches that combine.
    for name, batches, mass in (("large-packet", (320,), 32000),
                                ("capped-packet", (330,), 32760),
                                ("capped-combined-packet", (160, 180), 32760)):
        world = work / name
        game, rows, sender, receiver = prepare(host, world)
        sender["minerals"] = [50000, 6000, 6000, 36000]
        sender["installation"]["factories"] = 1000
        sender.update(packetTarget=receiver["id"] + 1, packetWarp=3)
        station_slots(rows, 0)[0].update(item=9, count=1)
        build_at(rows, sender, [(PLANET, 14, batch) for batch in batches])
        main, own, _ = generate(host, world, 1, game)
        for packet in (main, own):
            flight, = flying(packet)
            assert (flight["destinationPlanet"], flight["minerals"]) == (receiver["id"], [mass, 0, 0]), (name, flight)
        assert (0xd4 in planet_messages(own, sender["id"])) == (len(batches) > 1)


def packet_launch_identity(host, work):
    # Put an old packet exactly one turn upstream of the launching planet.
    # It joins the new shipment only when every launch parameter matches and
    # the existing packet is small enough to combine.
    for name, warp, decay, mass, target_override in (
        ("matching", 7, 0, 100, None),
        ("different-warp", 8, 0, 100, None),
        ("different-target", 7, 0, 100, 70),
        ("different-decay", 7, 1, 100, None),
        ("already-large", 7, 0, 16300, None),
    ):
        world = work / name
        game, rows, source, destination = prepare(host, world)
        target = destination["id"] if target_override is None else target_override
        stars = read_game(host, world, "game.xy")["segments"][0]["stars"]
        target_x = 1000 + sum(s["dx"] for s in stars[:target + 1])
        anchor = record(rows, "fleet", 0)
        dx, dy = target_x - anchor["x"], stars[target]["y"] - anchor["y"]
        distance = math.hypot(dx, dy)

        station_slots(rows, 0)[0].update(item=9, count=1)
        source.update(packetWarp=3, packetTarget=destination["id"] + 1)
        build_at(rows, source, [(PLANET, 14, 1)])
        occupy_salvage_slots(rows, 1)
        record(rows, "thing", 0).update(
            warp=warp - 4, decay=decay, minerals=[mass, 0, 0], maximumMass=mass // 10,
            destinationPlanet=target, x=round(anchor["x"] - warp**2 * dx / distance),
            y=round(anchor["y"] - warp**2 * dy / distance),
        )
        main, own, _ = generate(host, world, 1, game)
        matching = name == "matching"
        for packet in (main, own):
            flights = {p["id"]: p for p in flying(packet)}
            assert set(flights) == ({0} if matching else {0, 1})
            existing = flights[0]
            assert (existing["x"], existing["y"]) == (anchor["x"], anchor["y"])
            assert (existing["destinationPlanet"], existing["warp"], existing["decay"], existing["minerals"]) == (
                target, warp - 4, decay, [mass + 100 * matching - 10 * decay, 0, 0])
            if not matching:
                launched = flights[1]
                assert (launched["destinationPlanet"], launched["warp"], launched["decay"], launched["minerals"]) == (
                    destination["id"], 3, 0, [100, 0, 0])
        assert planet_messages(own, source["id"]) & {0xd3, 0xd4} == {0xd4 if matching else 0xd3}


def packet_arrival(host, work):
    # Same speed and cargo in each game. Only the receiving world's driver changes.
    balances = []
    for name, catcher, active in (("idle", 12, False), ("full", 12, True),
                                  ("partial", 9, True), ("unprotected", None, True),
                                  ("interstellar-idle", 12, False), ("interstellar", 12, True)):
        world = work / name
        receiver_trait = INTERSTELLAR_TRAVELER if name.startswith("interstellar") else None
        _, dest, main, own, other = launch(host, world, driver=12, catcher=catcher, warp=10,
                                           packet=17, batch=3, aim=active, receiver_trait=receiver_trait)
        for year in (2, 3, 4):
            main, own, other = generate(host, world, year)
            if active and not flying(main):
                break
        assert year == 4 and not flying(main), (name, year, flying(main))
        colony = record(main, "planet", dest)
        returned = record(other, "planet", dest)
        assert colony["minerals"] == returned["minerals"] and colony["player"] == 1
        balances.append(colony["minerals"])
        notes = planet_messages(other, dest)
        if active:
            allowed = {"full": {0xd5}, "partial": {0xd6, 0xd7}, "unprotected": {0xd8, 0xd9}, "interstellar": {0xd7}}[name]
            assert notes & allowed, (name, notes)
    idle, full, partial, unprotected, interstellar_idle, interstellar = balances
    assert [a - b for a, b in zip(full[:3], idle[:3])] == [120] * 3
    assert full[3] == idle[3] and full[3] > partial[3] >= unprotected[3]
    assert all(f > p > u >= i for f, p, u, i in zip(full[:3], partial[:3], unprotected[:3], idle[:3]))
    assert interstellar == [6109, 6110, 6110, 7641] and interstellar[3] < interstellar_idle[3]

    # An evacuation just before impact leaves no colonists to kill. Keep
    # a construction order to check that the abandoned site cannot fill it.
    world = work / "evacuated"
    _, dest, _, _, _ = launch(host, world, driver=12, catcher=None, warp=10, packet=17, batch=3)
    for year in (2, 3):
        main, _, _ = generate(host, world, year)
        assert flying(main)
    game = read_game(host, world, "game.hst")
    rows = game["segments"][-1]["records"]
    colony = record(rows, "planet", dest)
    colony["minerals"][3] = 0
    build_at(rows, colony, [(PLANET, 9, 1)])
    main, _, other = generate(host, world, 4, game)
    assert not flying(main)
    abandoned = record(main, "planet", dest)
    assert abandoned["player"] == -1 and abandoned["minerals"][3] == 0
    assert not queue_at(main, abandoned) and abandoned["installation"]["defenses"] == 0
    assert all(after > before for after, before in zip(abandoned["minerals"][:3], colony["minerals"][:3]))
    assert 0x181 in planet_messages(other, dest) and 0xda not in planet_messages(other, dest)

    # Resume three saved flights with the same destination and different payloads.
    world = work / "depleted-flights"
    game, rows, _, receiver = prepare(host, world)
    dock = record(rows, "fleet", 512)
    occupy_salvage_slots(rows, 3)
    for index, mass in enumerate((0, 5, 20)):
        flight = record(rows, "thing", index)
        flight.update(warp=3, decay=1, destinationPlanet=receiver["id"],
                      maximumMass=(mass + 9) // 10, minerals=[mass, 0, 0],
                      x=dock["x"] + 100, y=dock["y"])
    main, own, other = generate(host, world, 1, game)
    for packet in (main, own):
        flight, = flying(packet)
        assert (flight["id"], flight["minerals"], flight["x"], flight["y"]) == (
            2, [10, 0, 0], dock["x"] + 51, dock["y"])
    assert not planet_messages(other, receiver["id"]) & {0xd5, 0xd6, 0xd7, 0xd8, 0xd9}

    # Identical hits can leave a single defense intact or destroy it. An
    # Alternate Reality colony receives the minerals without losing colonists.
    ar_balances = []
    for name, seed, ar, arrives, defenses, expected_notice in (
        ("defense-survives", 12345, False, True, 1, 0xd8),
        ("defense-destroyed", 3, False, True, 0, 0xd9),
        ("orbital-control", 12345, True, False, 0, None),
        ("orbital-impact", 12345, True, True, 0, 0x146),
    ):
        world = work / name
        game, rows, _, receiver = prepare(host, world)
        if ar:
            player = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 1)
            player["attributes"][14] = 8
        receiver["installation"]["defenses"] = int(not ar)
        if arrives:
            dock = record(rows, "fleet", 512)
            occupy_salvage_slots(rows, 1)
            record(rows, "thing", 0).update(warp=1, destinationPlanet=receiver["id"], maximumMass=10,
                                           minerals=[100, 0, 0], x=dock["x"] + 4, y=dock["y"])
        main, _, private = generate(host, world, 1, game, seed=seed)
        assert not flying(main)
        colony, reported = (record(packet, "planet", receiver["id"]) for packet in (main, private))
        for planet in (colony, reported):
            assert planet["player"] == 1 and planet["installation"]["defenses"] == defenses
        assert reported["minerals"] == colony["minerals"]
        assert planet_messages(private, receiver["id"]) & {0xd8, 0xd9, 0x146} == (
            {expected_notice} if expected_notice is not None else set())
        if ar:
            ar_balances.append(colony["minerals"])
    assert [after - before for before, after in zip(*ar_balances)] == [11, 0, 0, 0]

    # Signed mass is representable in an old packet record. A negative
    # component must be treated as empty when the saved packet arrives.
    results = []
    for ironium in (-1, 0):
        world = work / f"signed-payload-{ironium}"
        game, rows, _, receiver = prepare(host, world)
        dock = record(rows, "fleet", 512)
        occupy_salvage_slots(rows, 1)
        record(rows, "thing", 0).update(warp=1, destinationPlanet=receiver["id"], maximumMass=10,
                                       minerals=[ironium, 100, 0], x=dock["x"] + 4, y=dock["y"])
        main, _, private = generate(host, world, 1, game)
        assert not flying(main)
        colony, reported = (record(packet, "planet", receiver["id"]) for packet in (main, private))
        assert colony["minerals"] == reported["minerals"]
        notes = planet_messages(private, receiver["id"])
        assert 0xd8 in notes
        results.append((colony["minerals"], notes))
    assert results[0] == results[1]


def physics_delivery(host, world, count):
    original = [60, 41, 65]
    _, dest, main, sender, receiver = launch(host, world, driver=13, catcher=None, warp=11,
                                              packet=17, batch=count, major_trait=PACKET_PHYSICS, environment=original)
    for year in (2, 3, 4):
        main, sender, receiver = generate(host, world, year)
    assert not flying(main)
    planet = record(main, "planet", dest)
    assert all(abs(new - 50) < abs(old - 50) for old, new in zip(original, planet["environment"]))
    return dest, planet, sender, receiver


def packet_terraform(host, work):
    for count in (10, 60):
        dest, planet, sender, receiver = physics_delivery(host, work / str(count), count)
        if count == 10:
            assert planet["player"] == 1
            assert record(receiver, "planet", dest)["environment"] == planet["environment"]
            assert 0x133 in planet_messages(sender, dest)
        else:
            assert planet["player"] == -1 and 0xda in planet_messages(receiver, dest)
            assert 0x131 in planet_messages(sender, dest)


def packet_notices(host, work):
    dest, planet, sender, receiver = physics_delivery(host, work / "notices", 10)
    assert planet["player"] == 1 and record(receiver, "planet", dest)["environment"] == planet["environment"]
    sent, received = planet_messages(sender, dest), planet_messages(receiver, dest)
    assert 0x133 in sent and 0x134 in received and 0x134 not in sent, (dest, sent, received)


def fleet_repair(host, work):
    for name, hull, inner_strength, initial_fuel, limit, repair in (
        ("unsupported", None, False, 0, 450, 10),
        ("fuel-transport", 25, False, 0, 750, 35),
        ("mixed-fuel-transport", 25, False, 0, 750, 35),
        ("super-fuel", 26, True, 0, 2250, 70),
        ("almost-full", 25, False, 740, 750, 35),
    ):
        world = work / name
        game, rows, _, _ = prepare(host, world)
        player = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 0)
        if inner_strength:
            player["attributes"][14] = 4
        design = next(r["data"] for r in rows if r["type"] == "design" and r["data"]["name"]["text"] == "Teamster")
        if hull is not None:
            # An ordinary empire can receive an Inner Strength fuel tender as a gift.
            design.update(hull=hull, gift=int(hull == 25 and not inner_strength), image=100 if hull == 25 else 104,
                          slots=[dict(category=1, item=3, count=1 if hull == 25 else 2),
                                 dict(category=4, item=0, count=1)])
            if hull == 26:
                design["slots"].append(dict(category=2, item=1, count=1))
        ship = record(rows, "fleet", FREIGHTER)
        if name == "mixed-fuel-transport":
            # A later ordinary hull must preserve the tender's repair bonus.
            escort = next(r["data"] for r in rows if r["type"] == "design" and r["data"]["name"]["text"] == "Stalwart Defender")
            escort["existing"] += 1
            escort["built"] += 1
            ship["ships"][escort["designId"]] = 1
        ship["damage"][3] = (160 << 7) | 100
        ship["cargo"][4] = initial_fuel
        locate(rows, ship, (ship["x"] + 10, ship["y"] + 15))
        fuel, damage = initial_fuel, 160
        for year in (1, 2, 3):
            main, own, _ = generate(host, world, year, game if year == 1 else None)
            fuel = min(limit, fuel + (200 if hull is not None else 0))
            damage = max(0, damage - repair)
            for received in (main, own):
                fleet = record(received, "fleet", FREIGHTER)
                assert fleet["cargo"][4] == fuel and fleet["damage"][3] >> 7 == damage, (name, year, fleet)


def colony_rebuild(host, work):
    # The generic scanner order picks the best design the empire can currently build.
    for item in range(18, 28):
        world = work / f"scanner-{item}"
        game, rows, site, _ = prepare(host, world)
        site["installation"]["scanner"] = 31
        build_at(rows, site, [(PLANET, item, 1), (PLANET, item, 1)])
        main, own, _ = generate(host, world, 1, game)
        for packet in (main, own):
            assert record(packet, "planet", site["id"])["installation"]["scanner"] == min(8, item - 18)
        assert {0x7c, 0xb9} <= planet_messages(own, site["id"])

    world = work / "genesis"
    game, rows, site, _ = prepare(host, world)
    # Fund the rebuild from the freighter even when Genesis clears all surface minerals.
    record(rows, "fleet", FREIGHTER)["cargo"][:3] = [60, 60, 85]
    original = site["environment"][:]
    build_at(rows, site, [(PLANET, 13, 1)])
    for year in range(1, 11):
        main, own, foreign = generate(host, world, year, game if year == 1 else None)
        if 0x11b in planet_messages(own, site["id"]):
            break
        assert record(main, "planet", site["id"])["environment"] == original
    assert 1 < year < 10 and 0x11b in planet_messages(foreign, site["id"])
    for packet in (main, own):
        rebuilt = record(packet, "planet", site["id"])
        assert rebuilt["player"] == 0 and rebuilt["environment"] != original
        facilities = rebuilt.get("installation", {})
        assert all(facilities.get(key, 0) == 0 for key in ("mines", "factories", "defenses"))
        assert facilities.get("scanner", 31) == 31
    # Rebuild using the next year's real production after the Genesis Device.
    game = read_game(host, world, "game.hst")
    rows = game["segments"][-1]["records"]
    rebuilt = record(rows, "planet", site["id"])
    freighter = record(rows, "fleet", FREIGHTER)
    dock = locate(rows, freighter, (freighter["x"], freighter["y"]), rebuilt["id"])
    transport(dock, PLANET, rebuilt["id"], [(UNLOAD, 0)] * 3 + [(0, 0)] * 2)
    build_at(rows, rebuilt, [(PLANET, item, 1) for item in (7, 8, 9, 27)])
    main, own, _ = generate(host, world, year + 1, game)
    for packet in (main, own):
        assert record(packet, "fleet", FREIGHTER)["cargo"][:3] == [0] * 3
    for next_year in (year + 2, year + 3):
        main, own, _ = generate(host, world, next_year)
        for packet in (main, own):
            facilities = record(packet, "planet", site["id"])["installation"]
            assert [facilities[k] for k in ("mines", "factories", "defenses", "scanner")] == [1, 1, 1, 8]


def remove_starbase(planet):
    planet["starbase"] = 0
    for key in ("starbaseDesign", "starbaseDamage", "packetTarget", "packetWarp", "noHeal", "reservedStarbase"):
        planet.pop(key)


def recycling(host, work):
    def recover(name, starbase, recycler=False, gift=False, bleeding=False, scrap=True):
        game, rows, _, receiver = prepare(host, work / name)
        people = [r["data"] for r in rows if r["type"] == "player"]
        people[1]["traits"] &= ~(1 << 5)
        if recycler:
            people[1]["traits"] |= 1 << 5
        if bleeding:
            people[0]["traits"] |= 1 << 12
        if gift:
            design = next(r["data"] for r in rows if r["type"] == "design" and r["data"]["name"]["text"] == "Teamster")
            design["gift"] = 1
        if not starbase:
            remove_starbase(receiver)
        ship, dock = (record(rows, "fleet", fid) for fid in (FREIGHTER, 512))
        ship["ships"][3] = 12
        wp = locate(rows, ship, (dock["x"], dock["y"]), receiver["id"])
        if scrap:
            wp["task"] = SCRAP
        main, sender, ally = generate(host, work / name, 1, game)
        for packet in (main, sender):
            assert any(r["type"] == "fleet" and r["data"]["id"] == FREIGHTER for r in packet) != scrap
        minerals = record(main, "planet", receiver["id"])["minerals"][:3]
        assert record(ally, "planet", receiver["id"])["minerals"][:3] == minerals
        if scrap:
            assert (0x5c if recycler else 0x59) + starbase in planet_messages(sender, receiver["id"])
            assert (0x142 if recycler else 0x140) + starbase in planet_messages(ally, receiver["id"])
        return minerals

    profits = {}
    for base in (False, True):
        idle = recover(f"idle-{base}", base, scrap=False)
        for name, options in (("ordinary", {}), ("ultimate", dict(recycler=True)),
                              ("gift", dict(gift=True)), ("bleeding", dict(bleeding=True, recycler=True))):
            stock = recover(f"{name}-{base}", base, **options)
            assert all(new >= old for new, old in zip(stock, idle))
            profits[name, base] = sum(stock) - sum(idle)
        assert profits["ultimate", base] > profits["ordinary", base] > profits["gift", base] >= 0, profits
        assert profits["bleeding", base] > 0
    for name in ("ordinary", "ultimate", "gift", "bleeding"):
        assert profits[name, True] > profits[name, False]

    # Ultimate Recycling caps the resource input before converting it
    # against annual colony production. Minerals still scale with fleet size.
    for count, resources in ((3000, 1073), (6000, 1081), (9000, 1081)):
        world = work / f"recycling-{count}"
        game, rows, site, _ = prepare(host, world)
        player = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 0)
        player["traits"] |= 1 << 5
        design = next(r["data"] for r in rows if r["type"] == "design" and r["data"]["name"]["text"] == "Teamster")
        design.update(existing=count, built=count)
        ship = record(rows, "fleet", FREIGHTER)
        ship["ships"][3] = count
        locate(rows, ship, (ship["x"], ship["y"]), site["id"])["task"] = SCRAP
        main, own, _ = generate(host, world, 1, game)
        for packet in (main, own):
            assert all(r["type"] != "fleet" or r["data"]["id"] != FREIGHTER for r in packet)
            assert record(packet, "planet", site["id"])["minerals"][0] == 6009 + (36 * count // 5)
        notice, = [m["parameters"] for r in own if r["type"] == "messages"
                   for m in r["data"]["messages"] if m["message"] == 0x5d and m["goto"] == site["id"]]
        assert notice[1] + (notice[2] << 16) == 27 * count // 2 and notice[4] == resources


def refit_sequence(host, work):
    world = work / "shipyard"
    game, rows, home, _ = prepare(host, world)
    admiral = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 0)
    admiral["traits"] |= 1 << 3  # Improved Starbases gives access to the Space Dock.
    admiral["starbaseDesignCount"] += 2
    index = next(i for i, r in enumerate(rows) if r["type"] == "design" and r["data"]["designId"] == 16)
    template = rows[index]["data"]
    layouts = ((32, "Orbital Fort", (512, 48, 12, 48, 12)),
               (33, "Space Dock", (512, 48, 12, 48, 4, 2048, 2048, 48)))
    for offset, (hull, title, categories) in enumerate(layouts, 1):
        design = deepcopy(template)
        design.update(hull=hull, designId=16 + offset, image=128 + (hull - 32) * 4, built=0, existing=0,
                      armor=100 if hull == 32 else 250, name=dict(text=title))
        design["slots"] = [dict(category=category, item=0, count=0) for category in categories]
        if hull == 33:
            design["slots"][0].update(item=9, count=1)  # Warp 7 mass driver.
        rows.insert(index + offset, dict(type="design", data=design))

    year = 0
    notices = {}
    for design in (17, 18, 16):
        if year:
            game = read_game(host, world, "game.hst")
            rows = game["segments"][-1]["records"]
        site = record(rows, "planet", home["id"])
        build_at(rows, site, [(FLEET, design, 1)])
        for offset in range(5):
            year += 1
            main, owner, _ = generate(host, world, year, game if offset == 0 else None)
            if record(main, "planet", site["id"])["starbaseDesign"] == design - 16:
                break
        notices[design] = planet_messages(owner, site["id"]) & {0xcd, 0xce, 0xcf}
        for packet in (main, owner):
            base = record(packet, "planet", site["id"])
            assert base["starbase"] and base["starbaseDesign"] == design - 16
            if design == 18:
                assert base["packetWarp"] == 3
            plans = [r["data"] for r in packet if r["type"] == "design" and r["data"]["designId"] == design]
            assert plans[0]["existing"] == 1
        if design != 17:
            # Verify ship construction at the active dock before the next refit.
            game = read_game(host, world, "game.hst")
            rows = game["segments"][-1]["records"]
            previous = {r["data"]["id"] for r in rows if r["type"] == "fleet"}
            build_at(rows, record(rows, "planet", home["id"]), [(FLEET, FREIGHTER, 2)])
            year += 1
            main, owner, _ = generate(host, world, year, game)
            for packet in (main, owner):
                assert any(r["type"] == "fleet" and r["data"]["id"] not in previous and r["data"]["ships"][FREIGHTER] == 2
                           and r["data"]["planet"] == home["id"] for r in packet)
    return notices


def starbase_refits(host, work):
    refit_sequence(host, work)


def shipyard_notices(host, work):
    actual = refit_sequence(host, work)
    assert actual == {17: {0xcd}, 18: {0xce}, 16: {0xcf}}, actual

    for name, item in (("deleted-ship", 15), ("deleted-base", 25), ("unavailable-ship", 3),
                       ("unavailable-base", 17), ("lost-yard", 3)):
        stocks = []
        for queued in (False, True):
            world = work / f"{name}-{int(queued)}"
            game, rows, site, _ = prepare(host, world)
            if name.startswith("unavailable"):
                player = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 0)
                player["technology"] = [0] * 6
            if name == "unavailable-base":
                # Use a hull technology requirement. Host loading can strip
                # unavailable installed parts before checking the queued design.
                player["starbaseDesignCount"] += 1
                index = next(i for i, r in enumerate(rows) if r["type"] == "design" and r["data"]["designId"] == 16)
                design = deepcopy(rows[index]["data"])
                design.update(hull=35, designId=17, image=140, built=0, existing=0, armor=1000,
                              name=dict(text="Uninstalled Ultra Station"),
                              slots=[dict(category=0, item=0, count=0) for _ in range(16)])
                rows.insert(index + 1, dict(type="design", data=design))
            if name == "unavailable-ship":
                design = next(r["data"] for r in rows if r["type"] == "design" and r["data"]["name"]["text"] == "Teamster")
                design["slots"][0]["item"] = 9
            if name == "lost-yard":
                remove_starbase(site)
            orders = [(PLANET, 9, 1)]
            if queued:
                orders.insert(0, (FLEET, item, 1))
            build_at(rows, site, orders)
            if queued:
                # Compare the current year's spending after the prerequisite
                # disappeared while this job was partly paid.
                queue_at(rows, site)[0]["percent"] = 37
            main, own, _ = generate(host, world, 1, game)
            for packet in (main, own):
                colony = record(packet, "planet", site["id"])
                assert colony["starbase"] == site["starbase"]
                assert colony.get("starbaseDesign") == site.get("starbaseDesign")
                assert colony["installation"]["defenses"] == site["installation"]["defenses"] + 1
                assert not queue_at(packet, colony)
                assert [r["data"]["id"] for r in packet if r["type"] == "fleet" and r["data"]["player"] == 0] == list(range(6))
            if name in ("deleted-ship", "unavailable-ship"):
                assert (0x4f in planet_messages(own, site["id"])) == queued
            stocks.append(record(main, "planet", site["id"])["minerals"])
        assert stocks[0] == stocks[1], (name, stocks)


def crowded_shipyard(host, work):
    # At the 512-fleet limit the shipyard can only deliver ships to a local fleet.
    for name, local, damaged, count in (("no-berth", False, 0, 4), ("undamaged", True, 0, 4),
                                        ("damaged", True, 100, 4), ("one-damaged", True, 1, 4),
                                        ("round-down-damage", True, 100, 2),
                                        ("diluted-damage", True, 100, 120)):
        world = work / name
        game, rows, home, _ = prepare(host, world)
        scout = record(rows, "fleet", 0)
        home_xy = scout["x"], scout["y"]
        away = home_xy[0] + 8, home_xy[1] + 12
        for fid in range(6):
            locate(rows, record(rows, "fleet", fid), away)
        extend_scout_roster(rows, 512)
        if local:
            locate(rows, scout, home_xy, home["id"])
            scout["damage"][0] = (200 << 7) | damaged if damaged else 0
        if name == "diluted-damage":
            home["minerals"][3] = 30000
            home["installation"]["factories"] = 1000
        build_at(rows, home, [(FLEET, 0, count)])
        main, own, _ = generate(host, world, 1, game)
        for packet in (main, own):
            roster = [r["data"] for r in packet if r["type"] == "fleet" and r["data"]["id"] < 512]
            assert {f["id"] for f in roster} == set(range(512))
            delivered = record(packet, "fleet", 0)
            assert delivered["ships"][0] == (1 + count if local else 1)
            assert sum(sum(f["ships"]) for f in roster) == 512 + (count if local else 0)
            if damaged:
                assert 0 < delivered["damage"][0] >> 7 <= 200
                assert 0 < delivered["damage"][0] & 127 < 100
            if name == "diluted-damage":
                assert delivered["damage"][0] & 127 == 1
            if name == "round-down-damage":
                assert delivered["damage"][0] & 127 == 33
        if local:
            assert 0x139 in messages(own, 0)
        else:
            assert 0xba in planet_messages(own, home["id"])


def crowded_shipyard_selection(host, work):
    world = work / "later-seat"
    create_roster(host, world, ["human.r1"] * 2)
    game = read_game(host, world, "game.hst")
    rows = game["segments"][0]["records"]
    diplomacy(rows)
    players = [r["data"] for r in rows if r["type"] == "player"]
    for player in players:
        player.update(technology=[26] * 6, researchPercent=0)

    saturated, remote, local = (record(rows, "fleet", fid) for fid in (512, 513, 514))
    home = record(rows, "planet", saturated["planet"])
    x, y = saturated["x"], saturated["y"]
    home["minerals"] = [6000, 6000, 6000, 8000]
    saturated["ships"][0] = 32765
    locate(rows, remote, (x, y + 5))
    locate(rows, local, (x, y), home["id"])
    waypoint, = waypoints(rows, remote)
    first_free = 512 + players[1]["fleetCount"]
    last = record(rows, "fleet", first_free - 1)
    for fid in range(515, first_free):
        locate(rows, record(rows, "fleet", fid), (x, y + 5))
    insertion = next(i for i, r in enumerate(rows) if r["data"] is last) + 1 + last["orderCount"]
    clones = []
    for fid in range(first_free, 1024):
        clones.extend((dict(type="fleet", data=dict(deepcopy(remote), id=fid)), deepcopy(waypoint)))
    rows[insertion:insertion] = clones
    players[1]["fleetCount"] = 512
    for design_id, additional in ((0, 32764), (1, 1024 - first_free)):
        design = [r["data"] for r in rows if r["type"] == "design" and r["data"]["designId"] == design_id][1]
        design["built"] += additional
        design["existing"] += additional
    build_at(rows, home, [(FLEET, 0, 1)])

    main, _, own = generate(host, world, 1, game)
    for packet in (main, own):
        roster = {r["data"]["id"] for r in packet if r["type"] == "fleet" and r["data"]["player"] == 1}
        assert roster == set(range(512, 1024))
        assert record(packet, "fleet", saturated["id"])["ships"] == saturated["ships"]
        assert record(packet, "fleet", remote["id"])["ships"] == remote["ships"]
        assert record(packet, "fleet", local["id"])["ships"] == [1, *local["ships"][1:]]
    assert 0x139 in messages(own, local["id"])

    # Moving that fleet away leaves the last seat with no eligible berth.
    game = read_game(host, world, "game.hst")
    rows = game["segments"][-1]["records"]
    home = record(rows, "planet", home["id"])
    local = record(rows, "fleet", local["id"])
    locate(rows, local, (x, y + 5))
    build_at(rows, home, [(FLEET, 0, 1)])
    main, _, own = generate(host, world, 2, game)
    for packet in (main, own):
        roster = {r["data"]["id"] for r in packet if r["type"] == "fleet" and r["data"]["player"] == 1}
        assert roster == set(range(512, 1024))
        assert record(packet, "fleet", saturated["id"])["ships"] == saturated["ships"]
        assert record(packet, "fleet", local["id"])["ships"] == local["ships"]
    assert 0xba in planet_messages(own, home["id"])


def routed_construction(host, work):
    # One engine cannot route the Battleship with its fuel tank capacity.
    for engines, count, warp, notice in ((1, 1, 0, 0x33), (1, 2, 0, 0x34),
                                         (4, 1, 6, 0x31), (4, 2, 6, 0x32)):
        world = work / f"engines-{engines}-ships-{count}"
        game, rows, home, target = prepare(host, world)
        player = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 0)
        design_id = player["designCount"]
        previous = next(i for i, r in enumerate(rows) if r["type"] == "design" and r["data"]["designId"] == design_id - 1)
        design = deepcopy(rows[previous]["data"])
        design.update(designId=design_id, hull=9, image=36, armor=2000, built=0, existing=0,
                      name=dict(text="Route Battleship"), gift=0, slots=[dict(category=1, item=3, count=engines)] +
                      [dict(category=0, item=0, count=0) for _ in range(10)])
        rows.insert(previous + 1, dict(type="design", data=design))
        player["designCount"] += 1
        home.update(routing=1, route=target["id"] + 1, reservedRoute=0)
        build_at(rows, home, [(FLEET, design_id, count)])

        before = {r["data"]["id"] for r in rows if r["type"] == "fleet" and r["data"]["player"] == 0}
        main, own, _ = generate(host, world, 1, game)
        for packet in (main, own):
            fleet, = [r["data"] for r in packet if r["type"] == "fleet" and
                      r["data"]["player"] == 0 and r["data"]["id"] not in before]
            parked, route = (r["data"] for r in waypoints(packet, fleet))
            assert (fleet["planet"], fleet["ships"][design_id], sum(fleet["ships"])) == (home["id"], count, count)
            assert (parked["id"], route["objectType"], route["id"], route["warp"]) == (home["id"], PLANET, target["id"], warp)
        assert messages(own, fleet["id"]) & {0x31, 0x32, 0x33, 0x34} == {notice}


def ground_assault(host, work):
    for name, attacker, defender, defenses, landing, garrison, winner, attacker_notice, defender_notice in (
        ("repelled", 9, 9, 0, 10, 100, 1, 0, 3),
        ("shielded", 2, 4, 100, 60, 100, 1, 1, 4),
        ("conquered", 2, 9, 0, 120, 5, 0, 0xc, 7),
        ("alternate-reality", 8, 9, 0, 120, 5, 1, 0x56, None),
    ):
        game, rows, _, site = prepare(host, work / name)
        for r in rows:
            if r["type"] == "player":
                seat = r["data"]
                seat["attributes"][14] = (attacker, defender)[seat["player"]]
        remove_starbase(site)
        site["installation"]["defenses"] = defenses
        site["minerals"][3] = garrison
        ship, marker = (record(rows, "fleet", fid) for fid in (FREIGHTER, 512))
        ship["cargo"][3] = landing
        wp = locate(rows, ship, (marker["x"], marker["y"]), site["id"])
        transport(wp, PLANET, site["id"], [(0, 0)] * 3 + [(UNLOAD, 0), (0, 0)])
        main, invader, resident = generate(host, work / name, 1, game)
        for packet in (main, (invader, resident)[winner]):
            planet = record(packet, "planet", site["id"])
            assert planet["player"] == winner and planet["minerals"][3] > 0, (name, planet)
        for packet in (main, invader):
            assert record(packet, "fleet", FREIGHTER)["cargo"][3] == (landing if attacker == 8 else 0)
        if attacker == 8:
            assert attacker_notice in messages(invader, FREIGHTER)
        else:
            assert attacker_notice in planet_messages(invader, site["id"]), (name, planet_messages(invader, site["id"]))
            assert defender_notice in planet_messages(resident, site["id"]), (name, planet_messages(resident, site["id"]))

    # Five million ordinary attackers have the strength of 5.5 million
    # defenders. A seven-million garrison should start growth at 1.5 million.
    populations = []
    for landing, garrison in ((0, 15000), (50000, 70000)):
        world = work / ("large-assault" if landing else "survivors-control")
        game, rows, _, site = prepare(host, world)
        remove_starbase(site)
        site["installation"]["defenses"] = 0
        site["minerals"][3] = garrison
        ship, dock = (record(rows, "fleet", fid) for fid in (FREIGHTER, 512))
        design = next(r["data"] for r in rows if r["type"] == "design" and r["data"]["name"]["text"] == "Teamster")
        ship["ships"][design["designId"]] = 250
        design.update(built=250, existing=250)
        ship["cargo"][3] = landing
        waypoint = locate(rows, ship, (dock["x"], dock["y"]), site["id"])
        if landing:
            transport(waypoint, PLANET, site["id"], [(0, 0)] * 3 + [(UNLOAD, 0), (0, 0)])
        main, invader, resident = generate(host, world, 1, game)
        colony, returned = (record(packet, "planet", site["id"]) for packet in (main, resident))
        assert colony["player"] == returned["player"] == 1 and colony["minerals"] == returned["minerals"]
        assert record(invader, "fleet", FREIGHTER)["cargo"][3] == 0
        assert (0 in planet_messages(invader, site["id"])) == bool(landing)
        assert (3 in planet_messages(resident, site["id"])) == bool(landing)
        populations.append(colony["minerals"][3])
    assert populations[0] == populations[1] > 0


def orbital_bombing(host, work):
    conventional, retro, smart = 1, 9, 10  # Black Cat, Retro and Smart Bomb catalog indices.
    environment, original = [42, 9, 11], [40, 20, 11]
    installations = {"mines": 10, "factories": 300, "defenses": 0}
    results = {}
    for name, bomb, defenses, population, notice_ids in (
        ("friendly", conventional, 0, 8000, ()),
        ("conventional", conventional, 0, 8000, (0x64, 0x6e)),
        ("defended", conventional, 100, 8000, (0x69, 0x73)),
        ("retro", retro, 0, 8000, (0x12e, 0x12e)),
        ("smart", smart, 0, 8000, (0x60, 0x6a)),
        ("wiped", conventional, 0, 5, (0x8f, 0x90)),
    ):
        world = work / name
        game, rows, _, site = prepare(host, world)
        diplomacy(rows, friendly=name == "friendly")
        remove_starbase(site)
        site["installation"].update(installations, defenses=defenses)
        site["minerals"][3] = population
        site.update(environment=environment.copy(), originalEnvironment=1, environmentOriginal=original.copy())
        bomber, defender = (record(rows, "fleet", fid) for fid in (0, 512))
        locate(rows, bomber, (defender["x"], defender["y"]), site["id"])
        design = next(r["data"] for r in rows if r["type"] == "design" and r["data"]["name"]["text"] == "Armed Probe")
        # A Mini Bomber carries one engine and two bombs.
        design.update(hull=16, image=64, armor=50, existing=16, built=16,
                      slots=[dict(category=1, item=3, count=1), dict(category=64, item=bomb, count=2)])
        bomber["ships"][0] = 16
        main, attacker, resident = generate(host, world, 1, game)
        colony = record(main, "planet", site["id"])
        if name == "wiped":
            assert (colony["player"], colony["minerals"][3]) == (-1, 0)
            assert all(r["data"].get("id") != site["id"] or r["data"]["player"] != 1
                       for r in resident if r["type"] == "planet")
        else:
            saved = record(resident, "planet", site["id"])
            for key in ("player", "minerals", "installation", "environment"):
                assert saved[key] == colony[key], (name, key)
            assert colony["player"] == 1

        if notice_ids:
            paired = []
            for packet, notice, target in zip((attacker, resident), notice_ids, (0x8000, site["id"])):
                entry, = [m["parameters"] for r in packet if r["type"] == "messages" for m in r["data"]["messages"]
                          if (m["message"], m["goto"]) == (notice, target)]
                assert entry[:2] == [bomber["id"], site["id"]]
                paired.append(entry[2:])
            assert paired[0] == paired[1], (name, paired)
            results[name] = colony, paired[0]
        else:
            assert not messages(attacker, bomber["id"])
            results[name] = colony, []

    control, _ = results["friendly"]
    for name in ("conventional", "defended", "smart"):
        colony, (casualties, *details) = results[name]
        assert control["minerals"][3] - colony["minerals"][3] == casualties > 0, name
        assert colony["environment"] == environment, name
        damage = sum(n - colony["installation"][k] for k, n in installations.items())
        if name == "defended":
            assert 0 < details[1] < 10000 and casualties < results["conventional"][1][0]
            damage += 100  # Count the defenses present at the start of this case.
        assert damage == (details[0] if details else 0), name
    colony, (undone,) = results["retro"]
    assert colony["environment"] == original and undone == sum(abs(a - b) for a, b in zip(environment, original))
    assert colony["minerals"] == control["minerals"] and colony["installation"] == control["installation"]


def passenger_growth(host, work):
    # With a full hold, Inner Strength colonists can settle on their own world.
    # Compare matching host generations to account for normal planetary growth.
    surplus = {}
    for name, planet_owner, starting, inner_strength in (
        ("idle", 0, 0, True), ("full", 0, 210, True), ("room", 0, 100, True),
        ("deep", -1, 210, True), ("foreign", 1, 210, True), ("ordinary", 0, 100, False)
    ):
        world = work / name
        game, rows, home, other = prepare(host, world)
        seat = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 0)
        if inner_strength:
            seat["attributes"][14] = 4
        hauler = record(rows, "fleet", FREIGHTER)
        hauler["cargo"][3] = starting
        if planet_owner == -1:
            locate(rows, hauler, (hauler["x"] + 12, hauler["y"] + 13))
        elif planet_owner == 1:
            dock = record(rows, "fleet", 512)
            locate(rows, hauler, (dock["x"], dock["y"]), other["id"])
        main, private, _ = generate(host, world, 1, game)
        for returned in (main, private):
            passengers = record(returned, "fleet", FREIGHTER)["cargo"][3]
            if name == "room":
                assert starting < passengers < 210
            else:
                assert passengers == starting, (name, passengers)
        notices = messages(private, FREIGHTER)
        assert (0xfb in notices) == (name == "room")
        assert (0x158 in notices) == (name == "full")
        surplus[name] = record(main, "planet", home["id"])["minerals"][3]
    assert surplus["full"] > surplus["idle"] == surplus["deep"]


def queue_at(rows, site):
    idx = next(i for i, row in enumerate(rows) if row["data"] is site)
    following = rows[idx + 1]
    return following["data"]["queue"] if following["type"] == "productionQueue" else []


def terraform_queue(host, work):
    # A minimum order improves an inhospitable colony; a maximum order keeps
    # improving a habitable world. A one-off order clears after its requested work.
    for item, initial, count, expected in (
        (4, 98, 5, (97, 95)), (4, 58, 3, (58, 58)), (5, 58, 3, (55, 52)),
        (5, 42, 3, (45, 48)), (5, 50, 3, (50, 50)), (12, 58, 3, (55, 55)),
        (12, 50, 3, (50, 50)),
    ):
        world = work / f"terraform-{item}-{initial}"
        game, rows, site, _ = prepare(host, world)
        site["environment"] = [50, 50, initial]
        site["environmentOriginal"] = site["environment"][:]
        site["originalEnvironment"] = 1
        build_at(rows, site, [(PLANET, item, count)])
        before = initial
        for year, radiation in enumerate(expected, 1):
            main, own, _ = generate(host, world, year, game if year == 1 else None)
            for packet in (main, own):
                planet = record(packet, "planet", site["id"])
                assert planet["environment"] == [50, 50, radiation]
                assert planet.get("environmentOriginal", planet["environment"]) == [50, 50, initial]
                queue = queue_at(packet, planet)
                if item == 12:
                    assert not queue
                else:
                    assert (queue[-1]["item"], queue[-1]["count"]) == (item, count)
            notes = planet_messages(own, site["id"])
            assert (0x7b in notes) == (radiation != before)
            assert (0x12f in notes) == (item == 12 and initial == 50 and year == 1)
            before = radiation

    # This saved race has a positive-width gravity range with optimum zero.
    # At gravity one, the clamped lower endpoint no longer offers any work.
    for gravity, expected, notice in ((2, [1, 51, 1], [0, 0, 1]),
                                      (1, [1, 50, 1], [0, 1, 256 + 50])):
        world = work / f"terraform-gravity-{gravity}"
        game, rows, site, _ = prepare(host, world)
        empire = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 0)
        empire.update(environment=[0, 50, 60], environmentMinimum=[0, 45, 50], environmentMaximum=[1, 55, 70])
        initial = [gravity, 51, 1]
        site.update(environment=initial[:], environmentOriginal=initial[:], originalEnvironment=1)
        build_at(rows, site, [(PLANET, 12, 1)])
        main, own, _ = generate(host, world, 1, game)
        for packet in (main, own):
            colony = record(packet, "planet", site["id"])
            assert colony["environment"] == expected
            assert colony["environmentOriginal"] == initial and not queue_at(packet, colony)
        reported = [m["parameters"] for r in own if r["type"] == "messages" for m in r["data"]["messages"]
                    if m["goto"] == site["id"] and m["message"] == 0x7b]
        assert reported == [[site["id"], *notice]]

    for total_terraform in (False, True):
        world = work / ("instaform-with-tech" if total_terraform else "instaform-without-tech")
        game, rows, site, _ = prepare(host, world)
        empire = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 0)
        empire["attributes"][14] = 3  # Claim Adjuster.
        empire["technology"] = [0] * 6
        empire["traits"] = (empire["traits"] & ~(1 << 1)) | (int(total_terraform) << 1)
        site.update(environment=[50, 50, 58], environmentOriginal=[50, 50, 58], originalEnvironment=1)
        main, own, _ = generate(host, world, 1, game)
        for packet in (main, own):
            assert record(packet, "planet", site["id"])["environment"] == [50, 50, 55 if total_terraform else 58]
        assert (0x156 in planet_messages(own, site["id"])) == total_terraform


def standing_production(host, work):
    # Defenses continue to build while the packet order waits for a driver or
    # a target. When the missing prerequisite arrives, both orders work together.
    for missing in ("target", "driver"):
        world = work / missing
        game, rows, site, dest = prepare(host, world)
        pid = site["id"]
        site["installation"]["defenses"] = 0
        site.update(packetWarp=3, packetTarget=0 if missing == "target" else dest["id"] + 1)
        if missing == "target":
            station_slots(rows, 0)[0].update(item=9, count=1)
        orders = [(PLANET, 2, 3), (PLANET, 6, 1)]
        # A one-off ironium packet at the tail is canceled while the two
        # standing orders stay in the queue.
        build_at(rows, site, [*orders, (PLANET, 14, 1)])
        for year in (1, 2, 3):
            if year == 2:
                game = read_game(host, world, "game.hst")
                rows = game["segments"][-1]["records"]
                if missing == "driver":
                    station_slots(rows, 0)[0].update(item=9, count=1)
                else:
                    record(rows, "planet", pid)["packetTarget"] = dest["id"] + 1
            main, own, _ = generate(host, world, year, game if year <= 2 else None)
            for packet in (main, own):
                colony = record(packet, "planet", pid)
                assert colony["installation"]["defenses"] == year * 3
                assert [(q["item"], q["count"]) for q in queue_at(packet, colony)] == [(2, 3), (6, 1)]
                shipments = flying(packet)
                assert len(shipments) == year - 1
                assert all(p["destinationPlanet"] == dest["id"] and p["minerals"] == [40, 40, 40] for p in shipments)
            notes = planet_messages(own, pid)
            assert 0x3a in notes and (0xd3 in notes) == (year > 1)
            assert (0x129 in notes) == (year == 1)

    # With no germanium or active mines, standing factory construction can
    # resume only in the colony that makes its own minerals.
    for alchemy in (False, True):
        world = work / ("alchemy" if alchemy else "mineral-shortage")
        game, rows, site, _ = prepare(host, world)
        site["minerals"][:3] = [3000, 3000, 0]
        site["installation"].update(factories=0, mines=0)
        orders = [(PLANET, 1, 4)]
        if alchemy:
            orders.insert(0, (PLANET, 3, 1))
        build_at(rows, site, orders)
        main, own, _ = generate(host, world, 1, game)
        for packet in (main, own):
            colony = record(packet, "planet", site["id"])
            assert colony["installation"]["factories"] == int(alchemy)
            assert colony["minerals"][:3] == ([3007, 3007, 3] if alchemy else [3000, 3000, 0])
            queue = queue_at(packet, colony)
            assert [(q["item"], q["count"]) for q in queue] == ([(11, 1), (3, 1), (1, 4)] if alchemy else [(1, 4)])
            assert queue[0]["percent"] == (90 if alchemy else 0)
        assert (0x8c in planet_messages(own, site["id"])) == alchemy

    for population, growth in ((200, 0), (4000, 4)):
        world = work / f"operable-{population}"
        game, rows, site, _ = prepare(host, world)
        site["minerals"][3] = population
        site["installation"].update(factories=300, mines=300, defenses=100)
        build_at(rows, site, [(PLANET, item, 4) for item in (1, 0, 2)])
        main, own, _ = generate(host, world, 1, game)
        for packet in (main, own):
            colony = record(packet, "planet", site["id"])
            installation = colony["installation"]
            assert [installation[key] for key in ("factories", "mines", "defenses")] == [300 + growth, 300 + growth, 100]
            assert [(q["item"], q["count"], q["percent"]) for q in queue_at(packet, colony)] == [
                (1, 4, 0), (0, 4, 0), (2, 4, 0)]


def production_queue_boundaries(host, work):
    # A saved zero-count order must not prevent the next order from building.
    results = {}
    for name, orders in (("no-queue", None), ("empty-queue", []),
                         ("one-defense", [(PLANET, 9, 1)]),
                         ("zero-count", [(PLANET, 7, 0), (PLANET, 9, 1)])):
        world = work / name
        game, rows, site, _ = prepare(host, world)
        site["installation"]["factories"] = 0
        site["environment"] = [50] * 3
        if orders is not None:
            build_at(rows, site, orders)
        main, own, _ = generate(host, world, 1, game)
        for packet in (main, own):
            colony = record(packet, "planet", site["id"])
            assert not queue_at(packet, colony) and colony["installation"]["factories"] == 0
            assert colony["installation"]["defenses"] == 10 + int(bool(orders))
        results[name] = record(main, "planet", site["id"])["minerals"]
    assert results["no-queue"] == results["empty-queue"]
    assert results["one-defense"] == results["zero-count"]

    # The save codec can represent unused queue values. None of these old
    # entries should spend stock or hold up the defense behind it.
    for name, invalid in (
        ("wrong-object", (4, 7, 1)), ("reserved-legacy", (PLANET, 10, 1)),
        ("reserved-planet", (PLANET, 28, 1)), ("unknown-design", (FLEET, 26, 1)),
    ):
        world = work / name
        game, rows, site, _ = prepare(host, world)
        site["installation"]["factories"] = 0
        site["environment"] = [50] * 3
        build_at(rows, site, [invalid, (PLANET, 9, 1)])
        main, own, _ = generate(host, world, 1, game)
        for packet in (main, own):
            colony = record(packet, "planet", site["id"])
            assert not queue_at(packet, colony)
            assert colony["installation"]["factories"] == 0 and colony["installation"]["defenses"] == 11
            assert colony["minerals"] == results["one-defense"]

    # If alchemy spends the year's last resource, it makes no partial order.
    # Give the comparison colony one extra resource to start another unit.
    for population, partial in ((1000, False), (1010, True)):
        world = work / f"alchemy-{population}"
        game, rows, site, _ = prepare(host, world)
        site["minerals"] = [0, 0, 0, population]
        site["installation"].update(factories=0, mines=0)
        build_at(rows, site, [(PLANET, 3, 1), (PLANET, 1, 4)])
        main, own, _ = generate(host, world, 1, game)
        for packet in (main, own):
            colony = record(packet, "planet", site["id"])
            assert colony["minerals"][:3] == [1, 1, 1] and colony["installation"]["factories"] == 0
            queue = [(q["item"], q["count"], q["percent"]) for q in queue_at(packet, colony)]
            assert queue == ([(11, 1, 1)] if partial else []) + [(3, 1, 0), (1, 4, 0)]
        assert 0x8c in planet_messages(own, site["id"])


def research_limit(host, work):
    # Compare the same seat just below or at the restricted cap, with enough
    # banked research for multiple increases on each field under ordinary rules.
    for restricted in (False, True):
        world = work / ("restricted" if restricted else "normal")
        game, rows, _, _ = prepare(host, world)
        player = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 0)
        player.update(technology=[9, 10, 26, 26, 26, 26], researchSpent=[500000, 500000, 0, 0, 0, 0],
                      crippled=int(restricted))
        main, private, _ = generate(host, world, 1, game)
        hosted, returned = (next(r["data"] for r in packet if r["type"] == "player" and r["data"]["player"] == 0)
                            for packet in (main, private))
        assert hosted["crippled"] == returned["crippled"] == int(restricted)
        assert hosted["technology"] == returned["technology"] and returned["technology"][2:] == [26] * 4
        if restricted:
            assert returned["technology"][:2] == [10, 10]
        else:
            assert min(returned["technology"][:2]) > 10

    for slow, general, level, spent in (
        (False, False, 8, [0, 740, 0, 0, 0, 0]),
        (False, True, 8, [165, 190, 165, 165, 165, 165]),
        (True, False, 8, [0, 190, 0, 0, 0, 0]),
        (True, True, 7, [82, 2725, 82, 82, 82, 82]),
    ):
        world = work / f"switch-at-cap-{int(slow)}-{int(general)}"
        game, rows, _, _ = prepare(host, world)
        if slow:
            xy = read_game(host, world, "game.xy")
            universe, = [r["data"] for r in xy["segments"][0]["records"] if r["type"] == "universe"]
            universe["slowTechnology"] = 1
            (world / "universe.json").write_text(json.dumps(xy), encoding="utf-8")
            run(host, world, "--convert-save", "universe.json", "game.xy", "--save-format=binary")
        player = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 0)
        player.update(technology=[25, 0, 26, 26, 26, 26], researchCurrent=0, researchNext=6,
                      researchSpent=[100000, 0, 0, 0, 0, 0], researchPercent=50)
        if general:
            player["traits"] |= 1 << 4  # Generalized Research
        main, own, _ = generate(host, world, 1, game)
        for packet in (main, own):
            returned = next(r["data"] for r in packet if r["type"] == "player" and r["data"]["player"] == 0)
            assert returned["researchCurrent"] == 1
            assert returned["technology"] == [26, level, 26, 26, 26, 26]
            assert returned["researchSpent"] == spent
        notes = {m["message"] for r in own if r["type"] == "messages" for m in r["data"]["messages"]}
        assert notes & {0x50, 0x136} == {0x136 if general else 0x50}


def research_unlock_notices(host, work):
    # The Genesis Device requires both the Trader's plans and the breakthrough.
    for has_plans in (False, True):
        world = work / ("trader-plans" if has_plans else "breakthrough-only")
        game, rows, _, _ = prepare(host, world)
        player = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 0)
        player.update(technology=[19, 10, 10, 20, 10, 20], researchSpent=[50000, 0, 0, 0, 0, 0], researchCurrent=0)
        if has_plans:
            player["traderGifts"] |= 0x0400  # Genesis Device plans from the Mystery Trader.
        main, own, _ = generate(host, world, 1, game)
        for packet in (main, own):
            result = next(r["data"] for r in packet if r["type"] == "player" and r["data"]["player"] == 0)
            assert result["technology"] == [20, 10, 10, 20, 10, 20]
        research_notices = [(m["message"], m["parameters"]) for r in own if r["type"] == "messages"
                            for m in r["data"]["messages"] if m["message"] in (0x50, 0x5f, 0x145, 0x157)]
        assert research_notices == [(0x50, [20, 0, 0])] + ([(0x5f, [0, 0x8000, 14])] if has_plans else [])

    # Energy caps and shifts the focus to Weapons. Banked Electronics research
    # can break through independently without changing the selected focus.
    for banked in (False, True):
        world = work / ("two-breakthroughs" if banked else "energy-only")
        game, rows, _, _ = prepare(host, world)
        player = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 0)
        player.update(technology=[25, 0, 26, 26, 25, 26], researchCurrent=0, researchNext=6,
                      researchSpent=[100000, 0, 0, 0, 100000 if banked else 0, 0])
        main, own, _ = generate(host, world, 1, game)
        for packet in (main, own):
            saved = next(r["data"] for r in packet if r["type"] == "player" and r["data"]["player"] == 0)
            assert saved["researchCurrent"] == 1
            assert saved["technology"] == [26, 8, 26, 26, 25 + int(banked), 26]
        reports = [m["parameters"] for r in own if r["type"] == "messages" for m in r["data"]["messages"]
                   if m["message"] == 0x50 and m["parameters"][0] == 26]
        assert reports == [[26, 0, 1]] + ([[26, 4, 1]] if banked else [])

    # Complete a partly built device at each type of colony.
    climates = []
    for orbital in (False, True):
        world = work / ("orbital-genesis" if orbital else "surface-genesis")
        game, rows, site, _ = prepare(host, world)
        player = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 0)
        player["traderGifts"] |= 0x0400
        if orbital:
            player["attributes"][14] = 8  # Alternate Reality.
        site["installation"].update(factories=20, mines=10, defenses=10, scanner=0)
        build_at(rows, site, [(PLANET, 13, 1)])
        queue_at(rows, site)[0]["percent"] = 99
        main, own, foreign = generate(host, world, 1, game)
        for packet in (main, own):
            changed = record(packet, "planet", site["id"])
            assert changed["player"] == 0 and changed["environment"] != site["environment"]
            assert not queue_at(packet, changed)
            facilities = changed.get("installation", {})
            assert [facilities.get(k, 0) for k in ("factories", "mines", "defenses")] == (
                [20, 10, 10] if orbital else [0, 0, 0])
            assert facilities.get("scanner", 31) == (0 if orbital else 31)
        climates.append(record(main, "planet", site["id"])["environment"])
        assert all(0x11b in planet_messages(packet, site["id"]) for packet in (own, foreign))
    assert climates[0] == climates[1]


def elimination_score(host, work):
    # The same invasion eliminates the opponent regardless of their tech score.
    for opponent_tech in (3, 26):
        world = work / f"last-rival-{opponent_tech}"
        game, rows, _, site = prepare(host, world)
        players = [r["data"] for r in rows if r["type"] == "player"]
        players[0]["technology"] = [3] * 6
        players[1]["technology"] = [opponent_tech] * 6
        remove_starbase(site)
        site["minerals"][3] = 5
        site["installation"]["defenses"] = 0
        carrier, dock = (record(rows, "fleet", fid) for fid in (FREIGHTER, 512))
        for r in rows:
            if r["type"] == "fleet" and r["data"]["player"] == 1:
                fleet = r["data"]
                locate(rows, fleet, (fleet["x"], fleet["y"]), fleet["planet"])["task"] = SCRAP
        carrier["cargo"][3] = 170
        landing = locate(rows, carrier, (dock["x"], dock["y"]), site["id"])
        transport(landing, PLANET, site["id"], [(0, 0)] * 3 + [(UNLOAD, 0), (0, 0)])
        main, own, foreign = generate(host, world, 1, game)
        assert record(main, "planet", site["id"])["player"] == record(own, "planet", site["id"])["player"] == 0
        assert all(r["data"]["player"] != 1 for r in main if r["type"] == "fleet")
        assert [(p["dead"], p["score"]) for p in (r["data"] for r in main if r["type"] == "player")] == [(0, 1), (1, 2)]
        for packet, expected in ((own, {0xbb, 0xbc}), (foreign, {0xb8})):
            messages = {m["message"] for r in packet if r["type"] == "messages" for m in r["data"]["messages"]}
            assert messages & {0xb8, 0xbb, 0xbc} == expected
        main, own, _ = generate(host, world, 2)
        assert [(p["dead"], p["score"]) for p in (r["data"] for r in main if r["type"] == "player")] == [(0, 1), (1, 2)]
        assert all(m["message"] != 0xbb for r in own if r["type"] == "messages" for m in r["data"]["messages"])

    world = work / "capital-ship-survivor"
    game, rows, _, site = prepare(host, world)
    remove_starbase(site)
    site["environment"] = [99] * 3
    site["minerals"][3] = 1
    rival = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 1)
    rival.update(environment=[50] * 3, environmentMaximum=[65] * 3, environmentMinimum=[35] * 3)
    capital = next(r["data"] for r in rows if r["type"] == "design" and r["data"]["name"]["text"] == "Smaugarian Peeping Tom")
    # Nubian with two banks of Streaming Pulverizers.
    capital.update(hull=29, image=124, armor=5000,
                   slots=[dict(category=1, item=3, count=3)] + [dict(category=16, item=22, count=3) for _ in range(2)])
    for r in rows:
        if r["type"] == "fleet" and r["data"]["player"] == 1:
            ship = r["data"]
            if ship["id"] == 512:
                locate(rows, ship, (ship["x"] + 12, ship["y"] + 13))
            else:
                locate(rows, ship, (ship["x"], ship["y"]), ship["planet"])["task"] = SCRAP
    main, own, foreign = generate(host, world, 1, game)
    assert record(main, "planet", site["id"])["player"] == -1
    assert [r["data"]["id"] for r in main if r["type"] == "fleet" and r["data"]["player"] == 1] == [512]
    rival_score, = [r["data"] for r in foreign if r["type"] == "score" and r["data"]["player"] == 1]
    assert rival_score["planets"] == 0 and rival_score["shipCounts"] == [0, 0, 1]
    assert next(r["data"]["dead"] for r in main if r["type"] == "player" and r["data"]["player"] == 1) == 0
    assert all(m["message"] not in (0xb8, 0xbb, 0xbc) for packet in (own, foreign) for r in packet if r["type"] == "messages"
               for m in r["data"]["messages"])

    for survivor in (None, 0, 1):
        world = work / ("mutual-extinction" if survivor is None else f"zero-score-survivor-{survivor}")
        game, rows, first, second = prepare(host, world)
        for colony in (first, second):
            remove_starbase(colony)
            colony["minerals"][3] = 1
            colony["environment"] = [99] * 3
        scout = None if survivor is None else (1, 512)[survivor]
        for r in rows:
            if r["type"] == "player":
                r["data"].update(technology=[0] * 6, environment=[50] * 3,
                                 environmentMaximum=[65] * 3, environmentMinimum=[35] * 3)
            elif r["type"] == "fleet":
                fleet = r["data"]
                if fleet["id"] == scout:
                    locate(rows, fleet, (fleet["x"] + 12, fleet["y"] + 13))
                else:
                    locate(rows, fleet, (fleet["x"], fleet["y"]), fleet["planet"])["task"] = SCRAP
        main, own, foreign = generate(host, world, 1, game)
        seats = [r["data"] for r in main if r["type"] == "player"]
        assert [p["dead"] for p in seats] == [int(i != survivor) for i in range(2)]
        assert [r["data"]["id"] for r in main if r["type"] == "fleet"] == ([] if scout is None else [scout])
        assert all(record(main, "planet", p["id"])["player"] == -1 for p in (first, second))
        for i, packet in enumerate((own, foreign)):
            assert [r["data"]["score"] for r in packet if r["type"] == "score"] == [0, 0]
            notices = {m["message"] for r in packet if r["type"] == "messages" for m in r["data"]["messages"]}
            assert notices & {0xb8, 0xbc} == ({0xbc} if i == survivor else {0xb8})

    # Two living empires keep the ordinary victory rules in effect, even with
    # an eliminated seat in the game. Check the earliest declaration year.
    world = work / "victory-criteria"
    create_roster(host, world, ["human.r1"] * 3)
    universe_doc = read_game(host, world, "game.xy")
    universe = next(r["data"] for r in universe_doc["segments"][0]["records"] if r["type"] == "universe")
    # Require 20% of worlds, a score of 1,000, and a 20% lead.
    universe["victoryConditions"] = [0x80, 0, 0, 0x80, 0x80, 0, 0, 0, 3, 0, 0, 0]
    (world / "universe.json").write_text(json.dumps(universe_doc), encoding="utf-8")
    run(host, world, "--convert-save", "universe.json", "game.xy", "--save-format=binary")
    game = read_game(host, world, "game.hst")
    segment = game["segments"][-1]
    segment["header"]["turn"] = 28
    rows = segment["records"]
    for row in rows:
        if row["type"] == "player":
            empire = row["data"]
            empire.update(technology=[26 if empire["player"] == 0 else 3] * 6, researchPercent=0,
                          environment=[50] * 3, environmentMaximum=[65] * 3, environmentMinimum=[35] * 3,
                          relationCount=3, relations=[int(i != empire["player"]) for i in range(3)])
        elif row["type"] == "fleet":
            fleet = row["data"]
            coords = (fleet["x"], fleet["y"])
            if fleet["id"] == 512:
                locate(rows, fleet, (coords[0] + 12, coords[1] + 13))
            elif fleet["player"] != 0:
                locate(rows, fleet, coords, fleet["planet"])["task"] = SCRAP
    home = next(r["data"] for r in rows if r["type"] == "planet" and r["data"]["player"] == 0)
    for row in rows:
        if row["type"] != "planet":
            continue
        colony = row["data"]
        if colony["player"] == -1:
            replacement = deepcopy(home)
            remove_starbase(replacement)
            replacement.update(id=colony["id"], homeworld=0, minerals=[10000, 10000, 10000, 8000])
            replacement["installation"].update(factories=300, mines=0, defenses=0)
            colony.clear()
            colony.update(replacement)
        elif colony["player"] != 0:
            remove_starbase(colony)
            colony.update(environment=[99] * 3)
            colony["minerals"][3] = 1
    for year in (29, 30):
        main, own, rival = generate(host, world, year, game if year == 29 else None)
        eliminated = read_game(host, world, "game.m3")["segments"][-1]["records"]
        assert [r["data"]["dead"] for r in main if r["type"] == "player"] == [0, 0, 1]
        for seat, packet in enumerate((own, rival, eliminated)):
            scores = {r["data"]["player"]: r["data"] for r in packet if r["type"] == "score"}
            assert scores[0]["victoryConditions"] & 0x0d == 0x0d
            assert scores[1]["planets"] == 0 and scores[1]["shipCounts"] == [0, 1, 0]
            assert [p for p, s in scores.items() if s["winner"]] == ([0] if year == 30 else [])
            notices = {m["message"] for r in packet if r["type"] == "messages" for m in r["data"]["messages"]}
            assert notices & {0xb5, 0xb6, 0xb8} == ({(0xb6, 0xb5, 0xb8)[seat]} if year == 30 else set())


def random_events(host, work):
    # Reuse the same impact seed before and after the mature colony loses
    # its early-game protection. The climate case uses a different seed.
    for name, age, seed, pid, inhabited, initial, environment, notice in (
        ("empty-impact", 18, 18, 2, False, [99, 99, 1], [99, 89, 1], 0x86),
        ("protected-colony", 18, 18, 2, True, [99, 99, 1], [99, 99, 1], None),
        ("colony-impact", 20, 18, 2, True, [99, 99, 1], [99, 89, 1], 0x8a),
        ("climate-change", 20, 3, 35, True, [48, 22, 4], [48, 22, 1], 0xfd),
    ):
        world = work / name
        game = starting_game(host, world)
        segment = game["segments"][-1]
        segment["header"]["turn"] = age
        rows = segment["records"]
        site = record(rows, "planet", pid)
        if inhabited:
            colony = deepcopy(record(rows, "planet", record(rows, "fleet", 0)["planet"]))
            remove_starbase(colony)
            colony.update(id=pid, homeworld=0, firstYear=0)
            colony["installation"].update(mines=0, factories=0, defenses=0, scanner=31)
            site.clear()
            site.update(colony)
            build_at(rows, site, [(PLANET, 7, 2), (PLANET, 2, 3)])
        site.update(environment=initial, originalEnvironment=1, environmentOriginal=initial,
                    mineralConcentrations=[170] * 3, surfaceMinerals=1, minerals=[0, 0, 0, 400 if inhabited else 0])
        main, own, foreign = generate(host, world, age + 1, game, seed=seed)
        affected = record(main, "planet", pid)
        assert affected["environment"] == affected.get("environmentOriginal", affected["environment"]) == environment
        assert planet_messages(own, pid) & {*range(0x83, 0x8b), 0xfd} == ({notice} if notice else set())
        impact = notice in (0x86, 0x8a)
        assert (0x86 in planet_messages(foreign, pid)) == impact
        assert affected["mineralConcentrations"] == [200 if impact else 170] * 3
        assert affected["minerals"][:3] == ([1092, 890, 621] if impact else [0, 0, 0])
        if inhabited:
            assert affected["player"] == 0 and affected["minerals"][3] == {None: 383, 0x8a: 58, 0xfd: 395}[notice]
            assert [(q["item"], q["count"]) for q in queue_at(main, affected)] == (
                [(7, 2), (2, 3)] if notice is None else [(2, 3)])
            returned = record(own, "planet", pid)
            for key in ("environment", "minerals", "mineralConcentrations"):
                assert returned[key] == affected[key]
            assert queue_at(own, returned) == queue_at(main, affected)

    for concentration in (179, 180):
        world = work / f"mineral-discovery-{concentration}"
        game = starting_game(host, world)
        segment = game["segments"][-1]
        segment["header"]["turn"] = 12
        rows = segment["records"]
        for row in rows:
            if row["type"] == "planet":
                row["data"]["mineralConcentrations"] = [179] * 3
        record(rows, "planet", 75)["mineralConcentrations"][0] = concentration
        main, _, _ = generate(host, world, 13, game, seed=26)
        assert record(main, "planet", 75)["mineralConcentrations"] == [187 if concentration == 179 else 180, 179, 179]


if __name__ == "__main__":
    scenarios = (packet_launch, packet_launch_identity, packet_arrival, packet_terraform, packet_notices, fleet_repair,
                 colony_rebuild, passenger_growth, recycling, ground_assault, orbital_bombing, crowded_shipyard,
                 crowded_shipyard_selection, routed_construction, starbase_refits, shipyard_notices, terraform_queue, standing_production,
                 production_queue_boundaries, research_limit, research_unlock_notices, elimination_score, random_events)
    run_campaigns({case.__name__: case for case in scenarios})
