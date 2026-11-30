"""Host the same offered shipment while the receiving player changes the space available."""
import argparse
from contextlib import nullcontext
from pathlib import Path
import shutil
import tempfile

from convoy import FREIGHTER, fleets, generate, open_turn, select, setup
from endurance_player import read_save
from exchange import stage_player, submit
from harness import launch

RECEIVER, HELPER = 513, 514


def arrange_rendezvous(records):
    ships = fleets(records)
    x, y = ships[FREIGHTER]["x"]+20, ships[FREIGHTER]["y"]+10
    for fid in (FREIGHTER, RECEIVER, HELPER):
        ship = ships[fid]
        ship.update(planet=-1, x=x, y=y)
        i = next(i for i, r in enumerate(records) if r["data"] is ship)
        records[i+1]["data"].update(id=-1, objectType=4, x=x, y=y)
    ships[FREIGHTER]["cargo"][0] = 30
    ships[HELPER]["cargo"][1] = 10


def give(app, frame, source, target, mineral, amount):
    select(app, frame, source)
    name, = [o["name"] for o in app.scanner()["objects"] if o["kind"] == 2 and o["id"] == target]
    box = app.wait(text="ShipDD")
    # The fleet selector prefixes a foreign ship with an ownership icon.
    i, = [i for i, s in enumerate(app.items(box)) if s[1:] == name]
    app.choose_row(box, frame, i)
    app.click(app.button("Cargo"))
    dialog = app.wait(dialog=True, text="Cargo Transfer")
    state = app.view("fleet-cargo")
    assert state["fleets"] == [source, target]
    xy, = [(x, y) for k, side, x, y in state["arrows"] if (k, side) == (mineral, 1)]
    with app.hold(dialog, "Left Shift") if amount == 10 else nullcontext():
        for _ in range(1 if amount == 10 else amount):
            app.gesture(dialog, xy, xy)
    assert app.view("fleet-cargo")["cargo"][mineral][0] == state["cargo"][mineral][0] - amount
    app.click(app.button("OK", dialog))
    app.gone(dialog)


def play(desktop, host):
    with tempfile.TemporaryDirectory(prefix="stars-allied-supplies-") as tmp:
        work = Path(tmp)
        opening = work / "opening"
        opening.mkdir()
        family = setup(host, opening, arrange_rendezvous)
        def player_orders(turn_file, seat, directory, shipment=None):
            with launch(desktop, prepare=lambda path: stage_player(path, turn_file, seat)) as app:
                frame = open_turn(app)
                app.resize(frame, 1280, 960)
                if shipment:
                    give(app, frame, *shipment)
                return submit(app, seat, directory)

        def inventories(world, year):
            results = {}
            for name in ("game.hst", "game.m1", "game.m2"):
                segment = read_save(host, world / name, world)["segments"][-1]
                assert segment["header"]["turn"] == year
                if name != "game.hst":
                    assert segment["header"]["player"] == int(name[-1])-1
                ships = fleets(segment["records"])
                results[name] = {fid: ships[fid]["cargo"][:2] for fid in (FREIGHTER, RECEIVER, HELPER) if fid in ships}
            main = results["game.hst"]
            assert results["game.m1"] == {FREIGHTER: main[FREIGHTER]}
            assert results["game.m2"] == {RECEIVER: main[RECEIVER], HELPER: main[HELPER]}
            assert [sum(v[i] for v in main.values()) for i in (0, 1)] == [30, 10], main
            return main

        shipment = (FREIGHTER, RECEIVER, 0, 10)
        pass_turn = player_orders(family, 1, work)
        for reserved in (0, 4, 10):
            world = work / f"reserved-{reserved}"
            shutil.copytree(opening, world)
            first = world / "first"
            first.mkdir()
            reserve = (HELPER, RECEIVER, 1, reserved) if reserved else None
            booking = player_orders(family, 2, first, reserve)
            shutil.copyfile(booking, world / "game.x2")
            shutil.copyfile(pass_turn, world / "game.x1")
            if reserved == 4:
                # Both players can order cargo into the same ten-kiloton hold
                # in one year. The host shuffles player order during generation.
                parallel = work / "simultaneous"
                shutil.copytree(world, parallel)
                offer = player_orders(family, 1, parallel, shipment)
                shutil.copyfile(offer, parallel / "game.x1")
                generate(host, parallel)
                cargo = inventories(parallel, 2)
                assert cargo[RECEIVER] in ([10, 0], [6, 4]), cargo
                assert cargo[FREIGHTER] == [30-cargo[RECEIVER][0], 0]
                assert cargo[HELPER] == [0, 10-cargo[RECEIVER][1]]
            generate(host, world)
            assert inventories(world, 2)[RECEIVER] == [0, reserved]
            # Now the reservation is present before either player opens the
            # next year. The sender has no access to the ally's private hold.
            for seat in (1, 2):
                orders = player_orders(world / "game.hst", seat, world, shipment if seat == 1 else None)
                shutil.copyfile(orders, world / f"game.x{seat}")
            generate(host, world)
            accepted = 10-reserved
            assert inventories(world, 3) == {FREIGHTER: [30-accepted, 0], RECEIVER: [accepted, reserved],
                                             HELPER: [0, 10-reserved]}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("desktop", type=Path)
    parser.add_argument("host", type=Path)
    args = parser.parse_args()
    play(args.desktop.resolve(), args.host.resolve())
