"""An orbital adjuster visits another empire and responds to its owner's diplomacy."""
import argparse
from pathlib import Path
import shutil
import tempfile

from host_workflows import current_waypoint, read_game, run, write_game

FIXTURES = Path(__file__).resolve().parent / "fixtures"


def create(host, world):
    lines = (FIXTURES / "regression/noai.def").read_text().splitlines()
    lines[3:5] = ["2", "race04.r1", "race10.r1"]
    for race in lines[4:6]:
        shutil.copyfile(FIXTURES / "endurance" / race, world / race)
    (world / "game.def").write_bytes(("\r\n".join(lines) + "\r\n").encode("ascii"))
    run(host, world, "-s12345", "-a", "game.def")
    doc = read_game(host, world, "game.hst")
    rows = doc["segments"][-1]["records"]
    players = [r["data"] for r in rows if r["type"] == "player"]
    for p in players:
        p.update(ai=0, relationCount=2)
    players[0]["relations"] = [0, 1]
    players[1]["relations"] = [1, 0]
    design, = [r["data"] for r in rows if r["type"] == "design" and r["data"]["name"]["text"] == "Change of Heart"]
    ships = [r["data"] for r in rows if r["type"] == "fleet"]
    visitor, = [s for s in ships if s["player"] == 0 and s["ships"][design["designId"]]]
    home = next(s for s in ships if s["player"] == 1)
    wp = current_waypoint(rows, visitor)
    visitor.update(planet=home["planet"], x=home["x"], y=home["y"])
    wp.update(id=home["planet"], x=home["x"], y=home["y"], reservedTaskWords=[0] * 5)
    planet = next(r["data"] for r in rows if r["type"] == "planet" and r["data"]["id"] == home["planet"])
    # One axis can improve. Both empires' ideal values for all three axes are 50.
    planet["environment"] = [58, 50, 50]
    write_game(host, world, doc)
    return planet["id"], visitor["id"]


def visit(host, base, planet_id, adjuster, station):
    world = base.parent / ("protected" if station else "open")
    shutil.copytree(base, world)
    earlier = [58, 50, 50]
    for year, friendly in enumerate((True, False, True, True), 1):
        doc = read_game(host, world, "game.hst")
        rows = doc["segments"][-1]["records"]
        owner = next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == 0)
        owner.update(relationCount=2, relations=[0, int(friendly)])
        planet = next(r["data"] for r in rows if r["type"] == "planet" and r["data"]["id"] == planet_id)
        if year == 1 and not station:
            planet["starbase"] = 0
            for key in ("starbaseDesign", "starbaseDamage", "packetTarget", "packetWarp", "noHeal", "reservedStarbase"):
                del planet[key]
        if year == 4:
            # A visiting ally has no work once the colony reaches its optimum.
            earlier = [50, 50, 50]
            planet["environment"] = earlier[:]
        write_game(host, world, doc)
        run(host, world, "-s12345", "-g1", "game.hst", expected=1)
        def returned(name):
            s = read_game(host, world, name)["segments"][-1]
            assert s["header"]["turn"] == year
            return s["records"]
        host_rows, adjuster_rows, colony_rows = (returned(name) for name in ("game.hst", "game.m1", "game.m2"))
        actual = next(r["data"]["environment"] for r in host_rows if r["type"] == "planet" and r["data"]["id"] == planet_id)
        personal = next(r["data"] for r in colony_rows if r["type"] == "planet" and r["data"]["id"] == planet_id)
        assert personal["environment"] == actual and personal["player"] == 1
        for records in (host_rows, adjuster_rows):
            fleet = next(r["data"] for r in records if r["type"] == "fleet" and r["data"]["id"] == adjuster)
            assert fleet["planet"] == planet_id and sum(fleet["ships"]) == 1
        before, after = [sum(abs(v - 50) for v in env) for env in (earlier, actual)]
        if year == 4:
            assert actual == earlier
            for records, expected in ((adjuster_rows, {0x12d}), (colony_rows, set())):
                notes = {m["message"] for r in records if r["type"] == "messages" for m in r["data"]["messages"]
                         if m["goto"] in (planet_id, 0x8000 | adjuster)}
                assert notes & {0x12c, 0x12d, 0x15a, 0x15b} == expected
        elif friendly:
            assert after < before, (year, station, earlier, actual)
        elif station:
            assert actual == earlier, (year, station, earlier, actual)
        else:
            assert after > before, (year, station, earlier, actual)
        earlier = actual


def climate_limits(host, base, planet_id, adjuster):
    for name, initial, expected, friendly in (
        ("hostile-low", [2, 50, 50], [1, 50, 50], False),
        ("hostile-high", [98, 50, 50], [99, 50, 50], False),
        ("friendly-clamped-endpoint", [1, 51, 31], [1, 50, 31], True),
    ):
        world = base.parent / name
        shutil.copytree(base, world)
        doc = read_game(host, world, "game.hst")
        rows = doc["segments"][-1]["records"]
        actor, owner = (next(r["data"] for r in rows if r["type"] == "player" and r["data"]["player"] == seat)
                        for seat in range(2))
        actor["relations"] = [0, int(friendly)]
        original = initial[:]
        if friendly:
            actor["technology"] = [26] * 6
            owner.update(environment=[0, 50, 60], environmentMinimum=[0, 45, 50],
                         environmentMaximum=[1, 55, 70])
            # Radiation is already at its reachable limit and keeps the
            # habitability percentage the same across either candidate.
            original[2] = 1
        else:
            owner.update(environment=[50, -1, -1], environmentMinimum=[20, -1, -1],
                         environmentMaximum=[80, -1, -1])
        colony = next(r["data"] for r in rows if r["type"] == "planet" and r["data"]["id"] == planet_id)
        colony.update(starbase=0, environment=initial[:], originalEnvironment=1, environmentOriginal=original)
        colony["minerals"][3] = 8000
        for key in ("starbaseDesign", "starbaseDamage", "packetTarget", "packetWarp", "noHeal", "reservedStarbase"):
            colony.pop(key)
        write_game(host, world, doc)
        # A hostile adjuster can reach either hard limit. A friendly one can
        # improve temperature even when gravity has no remaining legal step.
        for year in (1, 2):
            run(host, world, "-s12345", "-g1", "game.hst", expected=1)
            for file_name in ("game.hst", "game.m2"):
                segment = read_game(host, world, file_name)["segments"][-1]
                assert segment["header"]["turn"] == year
                colony = next(r["data"] for r in segment["records"]
                              if r["type"] == "planet" and r["data"]["id"] == planet_id)
                assert colony["player"] == 1 and colony["environment"] == expected, (name, year, colony["environment"])
                assert colony["environmentOriginal"] == original
            visiting_turn = read_game(host, world, "game.m1")["segments"][-1]
            assert visiting_turn["header"]["turn"] == year
            notices = {m["message"] for r in visiting_turn["records"] if r["type"] == "messages" for m in r["data"]["messages"]
                       if m["goto"] == 0x8000 | adjuster}
            assert notices & {0x12c, 0x12d, 0x15a, 0x15b} == {0x12d if friendly else 0x15b}, (name, year, notices)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", type=Path)
    args = parser.parse_args()
    host = args.host.resolve()
    with tempfile.TemporaryDirectory(prefix="stars-orbital-adjuster-") as tmp:
        base = Path(tmp) / "opening"
        base.mkdir()
        target, adjuster = create(host, base)
        for station in (True, False):
            visit(host, base, target, adjuster, station)
        climate_limits(host, base, target, adjuster)
