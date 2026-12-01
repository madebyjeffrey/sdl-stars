"""Recover from a conflicting orders export and play the next turn."""
import argparse
from pathlib import Path

from exchange import distance, order_move, pick_file, records, wait_for_copy
from harness import launch
from scenarios import close_dialog, create_solo


def export_orders(app, frame, path):
    app.menu(frame, "&File", "Export Orders...")
    pick_file(app, path)


def save_family(turn):
    return {path.name: path.read_bytes() for path in turn.parent.glob(turn.stem + ".*") if path.is_file()}


def recover(app, host):
    frame = create_solo(app)
    opening = app.scanner()
    work = app.directory.parent
    turn, = (work / "library/Games").glob("*/*.m1")
    local_orders = turn.with_suffix(".x1")
    delivery = work / "delivery"
    delivery.mkdir()
    outgoing = delivery / "dispatch.x1"
    notes = outgoing.with_suffix(".txt")
    notes.write_bytes(b"Rendezvous notes for the host\n")

    export_orders(app, frame, outgoing)
    wait_for_copy(app, outgoing, local_orders)
    previous_export = outgoing.read_bytes()
    managed_before = save_family(turn)
    delivery_before = {path.name: path.read_bytes() for path in delivery.iterdir()}

    fleet, start, destination = order_move(app, opening)
    route = app.view("route")
    assert (route["fleet"], route["waypoints"]) == (fleet, [start, destination])
    # The orders exporter applies the player extension after the chooser closes.
    export_orders(app, frame, notes)
    conflict = app.wait(dialog=True, text="Stars!")
    close_dialog(app, conflict, "&No")
    assert save_family(turn) == managed_before
    assert {path.name: path.read_bytes() for path in delivery.iterdir()} == delivery_before
    assert app.view("route") == route

    export_orders(app, frame, outgoing)
    conflict = app.wait(dialog=True, text="Stars!")
    close_dialog(app, conflict, "&Yes")
    app.until(lambda: outgoing.read_bytes() != previous_export, "corrected export to replace the old orders")
    updated = outgoing.read_bytes()
    assert updated == local_orders.read_bytes()
    assert not updated[17] & 1, "export marked the draft as submitted"
    assert {path.name for path in delivery.iterdir()} == {outgoing.name, notes.name}
    assert notes.read_bytes() == delivery_before[notes.name]
    for ext in (".xy", ".hst", ".m1", ".m2"):
        path = turn.with_suffix(ext)
        assert path.read_bytes() == managed_before[path.name], path

    proof = work / "exported.x1"
    proof.write_bytes(updated)
    saved_orders = records(host, proof, work)
    waypoint, = [r["data"] for r in saved_orders if r["type"] == "insertWaypoint"]
    assert (waypoint["fleet"], waypoint["waypoint"]) == (fleet, 1)
    assert [waypoint["order"]["x"], waypoint["order"]["y"]] == destination

    app.menu(frame, "&File", "Return to &Main Screen")
    app.click(app.button("Open Game"))
    frame = app.wait(**{"class": "starsframe"})
    reopened = app.scanner()
    assert (reopened["game"], reopened["player"], reopened["turn"]) == (opening["game"], 0, 0)
    app.press(frame, "F9")
    app.until(lambda: app.scanner()["turn"] == 1, "the returned turn to open")
    advanced = app.scanner()
    assert (advanced["game"], advanced["player"]) == (opening["game"], 0)
    moved, = [obj for obj in advanced["objects"] if (obj["kind"], obj["id"]) == (2, fleet)]
    assert distance(moved["universe"], destination) < distance(start, destination), (start, moved, destination)

    # Decode copies because the desktop still holds the managed family's lock.
    app.menu(frame, "&File", "Return to &Main Screen")
    app.wait(**{"class": "starstitle"})
    for path in (turn, turn.with_suffix(".hst")):
        returned = work / f"returned{path.suffix}"
        contents = path.read_bytes()
        assert int.from_bytes(contents[12:14], "little") == 1, path
        returned.write_bytes(contents)
        saved, = [r["data"] for r in records(host, returned, work)
                  if r["type"] == "fleet" and r["data"]["id"] == fleet]
        assert [saved["x"], saved["y"]] == moved["universe"], (path, saved)
    assert outgoing.read_bytes() == updated
    assert notes.read_bytes() == delivery_before[notes.name]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("desktop", type=Path)
    parser.add_argument("host", type=Path)
    args = parser.parse_args()
    with launch(args.desktop, args=("-s12345",)) as app:
        recover(app, args.host.resolve())
