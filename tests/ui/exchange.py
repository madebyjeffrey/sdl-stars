"""Deliver two players' actual orders to a host and open their resulting turns."""
from contextlib import ExitStack
from pathlib import Path
import argparse
import json
import os
import subprocess
import shutil
import tempfile

from harness import launch
from scenarios import open_dialog, close_dialog, create_solo


def create_host(app):
    page = open_dialog(app, "&New Game...", "New Game - Step 1 of 3")
    app.click(app.button("Tiny", page))
    roster = open_dialog(app, "&Next >", "New Game - Step 2 of 3", page)
    app.click(roster, 76, 30)
    app.menu(app.wait(**{"class": "StarsCompatPopup"}), "Predefined Race", "Rabbitoid")
    hosting = open_dialog(app, "&Finish", "Stars! Host Mode", roster)
    close_dialog(app, hosting, "&Close")
    app.click(app.button("Host Games"))
    return next((app.directory.parent / "library/Games").glob("*/*.hst"))


def stage_player(work, host, player):
    folder = work / "library/Games" / host.stem
    folder.mkdir(parents=True)
    for source in (host.with_suffix(".xy"), host.with_suffix(f".m{player}"), host.parent / ".library"):
        shutil.copyfile(source, folder / source.name)


def pick_file(app, path):
    field = app.wait(controlId=str(0x480), controlKindName="edit")
    app.fill(field, str(path))
    app.press(field, "Return")
    app.gone(field)


def read_published(path):
    try:
        return path.read_bytes()
    except FileNotFoundError:
        return None
    except PermissionError:
        # A published save can still be briefly busy on Windows.
        if os.name != "nt":
            raise
        return None


def wait_for_copy(app, destination, source):
    content = app.until(lambda: read_published(source), f"{source.name} to be readable")
    app.until(lambda: read_published(destination) == content,
              f"{destination.name} to match the delivered file")


def submit(app, player, exchange):
    frame = app.wait(**{"class": "starsframe"})
    app.menu(frame, "&File", "Save &And Submit")
    local = app.until(lambda: next((app.directory.parent / "library/Games").glob(f"*/*.x{player}"), None),
                      f"player {player} orders")
    # A saved draft may already exist while the asynchronous submit is publishing.
    app.until(lambda: bool(int.from_bytes((read_published(local) or b"")[17:18], "little") & 1),
              f"player {player} orders to be marked submitted")
    app.menu(frame, "&File", "Export Orders...")
    outgoing = exchange / f"sent.x{player}"
    pick_file(app, outgoing)
    wait_for_copy(app, outgoing, local)
    app.menu(frame, "&File", "Return to &Main Screen")
    return outgoing


def exchange_turn(executable, host_executable, read_inbox, second_year=False, stale_year=False, auto_host=False):
    with tempfile.TemporaryDirectory(prefix="stars-exchange-") as directory, ExitStack() as sessions:
        delivery = Path(directory)
        host = sessions.enter_context(launch(executable, args=("-s12345",)))
        family = create_host(host)
        players = []
        # The private player libraries receive only their universe and own turn.
        for number in (1, 2):
            app = sessions.enter_context(launch(executable, prepare=lambda work: stage_player(work, family, number)))
            players.append(app)
            app.click(app.button("Open Game"))
            app.wait(**{"class": "starsframe"})
            snap = app.scanner()
            assert snap["player"] == number - 1 and snap["turn"] == 0
            if number == 1:
                original_game = snap["game"]
                scout, start, target = order_move(app, snap)
                send_message(app)
            else:
                assert snap["game"] == original_game
                initial_ships = scout_count(records(host_executable, family.with_suffix(".m2"), delivery))
                order_production(app)
            orders = submit(app, number, delivery)
            if auto_host and number == 2:
                # Deliver the late file while the real desktop host timer is waiting.
                pending = family.with_suffix(".incoming")
                shutil.copyfile(orders, pending)
                pending.replace(family.with_suffix(".x2"))
            else:
                host.click(host.button("Import Orders..."))
                pick_file(host, orders)
                wait_for_copy(host, family.with_suffix(f".x{number}"), orders)
            if number == 1:
                assert not family.with_suffix(".x2").exists()
                if auto_host:
                    hosting = open_dialog(host, "Open Game", "Stars! Host Mode")
                    host.click(host.button("&Auto Generate", hosting))
                    host.gone(hosting)
                    assert int.from_bytes(family.read_bytes()[12:14], "little") == 0
        if auto_host:
            # The desktop host polls incoming orders every ten seconds.
            host.timeout = 25

            def generated():
                # Generation moves the old save into backup before publishing its replacement.
                header = (read_published(family) or b"")[:18]
                return len(header) == 18 and int.from_bytes(header[12:14], "little") == 1

            host.until(generated, "automatic generation after the second submission")
        else:
            hosting = open_dialog(host, "Open Game", "Stars! Host Mode")
            host.wait(parent=hosting, text="2401")
            host.click(host.button("&Generate Now", hosting))
            host.wait(text="2402")
        for number, app in enumerate(players, 1):
            incoming = delivery / f"turn.m{number}"
            shutil.copyfile(family.with_suffix(f".m{number}"), incoming)
            app.click(app.button("Import Game..."))
            pick_file(app, incoming)
            base = app.directory.parent / "library/Games" / family.stem / family.name
            wait_for_copy(app, base.with_suffix(f".m{number}"), incoming)
            assert not base.with_suffix(f".x{number}").exists()
            assert not base.with_suffix(f".m{3-number}").exists()
            app.click(app.button("Open Game"))
            app.wait(**{"class": "starsframe"})
            snap = app.scanner()
            assert (snap["player"], snap["game"], snap["turn"]) == (number - 1, original_game, 1)
            if number == 1:
                moved = next(o for o in snap["objects"] if (o["kind"], o["id"]) == (2, scout))
                assert distance(moved["universe"], target) < distance(start, target), (start, moved, target)
            else:
                verify_production(app)
                received = records(host_executable, incoming, delivery)
                messages = [r["data"] for r in received if r["type"] == "playerMessage"]
                delivered = [(m["from"], m["to"], m["text"]) for m in messages]
                assert delivered == [(0, 2, MESSAGE)], delivered
                assert scout_count(received) == initial_ships + 1, "B’s ship order did not complete"
                if read_inbox:
                    read_message(app)
        if second_year or stale_year:
            host.click(host.button("&Close", host.wait(dialog=True, text="Stars! Host Mode")))
            host.expect_exit()
            conditional_year(players, family, host_executable, delivery, original_game, stale_year)


def conditional_year(players, family, host, delivery, game_id, stale_year):
    host_copy = delivery / "year-two-host"
    host_copy.mkdir()
    # The documented legacy command parser takes a single-word game basename.
    saved_host = host_copy / "game.hst"
    for source in family.parent.glob(family.stem + ".*"):
        if source.is_file():
            shutil.copyfile(source, saved_host.with_suffix(source.suffix))
    previous = saved_host.read_bytes()
    for name in ("early", "late"):
        (delivery / name).mkdir()
    for number, player in enumerate(players, 1):
        outgoing = submit(player, number, delivery / ("early" if number == 1 else "late"))
        destination = saved_host.with_suffix(f".x{number}")
        shutil.copyfile(outgoing, destination)
        if number == 1:
            # Re-delivery of the same player's orders cannot satisfy the missing seat.
            shutil.copyfile(outgoing, destination)
            if stale_year:
                shutil.copyfile(delivery / "sent.x2", saved_host.with_suffix(".x2"))
            wait = subprocess.run([host, "-t", "-g1", saved_host.name], cwd=host_copy, timeout=30)
            current = saved_host.read_bytes()
            assert wait.returncode == 0 and current == previous, (
                "conditional hosting while current orders are missing", wait.returncode,
                int.from_bytes(previous[12:14], "little"), int.from_bytes(current[12:14], "little"),
                int.from_bytes((delivery / "sent.x2").read_bytes()[12:14], "little"))
    generated = subprocess.run([host, "-s12345", "-t", "-g1", saved_host.name], cwd=host_copy, timeout=30)
    assert generated.returncode == 1, f"conditional host exited {generated.returncode}"
    after = saved_host.read_bytes()
    assert int.from_bytes(after[12:14], "little") == 2
    for number, player in enumerate(players, 1):
        incoming = saved_host.with_suffix(f".m{number}")
        player.click(player.button("Import Game..."))
        pick_file(player, incoming)
        player.click(player.button("Open Game"))
        snap = player.scanner()
        assert (snap["game"], snap["turn"], snap["player"]) == (game_id, 2, number - 1)
    check = subprocess.run([host, "-t", "-g1", saved_host.name], cwd=host_copy, timeout=30)
    assert check.returncode == 0 and saved_host.read_bytes() == after


def records(host_executable, turn, directory):
    output = directory / "inspect.json"
    subprocess.run([host_executable, "--convert-save", turn, output, "--save-format=json"], check=True)
    return [r for segment in json.loads(output.read_text(encoding="utf-8"))["segments"] for r in segment["records"]]


def scout_count(records):
    return sum(r["data"]["ships"][0] for r in records if r["type"] == "fleet" and r["data"]["player"] == 1)


def distance(a, b):
    return sum((x-y)**2 for x, y in zip(a, b))


def order_move(app, snap):
    scanner = app.wait(**{"class": "starsscan"})
    fleets = [o for o in snap["objects"] if o["kind"] == 2 and o["owner"] == 0 and o["onScreen"]]
    fleet = fleets[0]
    # A homeworld and its fleets share a map point; cycle until the fleet is selected.
    for _ in range(len(fleets) + 2):
        app.click(scanner, *fleet["client"])
        selected = next((o for o in app.scanner()["objects"] if o["kind"] == 2 and o["mainSelected"]), None)
        if selected:
            break
    assert selected, "could not select a starting fleet at its homeworld"
    targets = [o for o in snap["objects"] if o["kind"] == 1 and o["onScreen"] and not o["filtered"]
               and distance(o["client"], selected["client"]) > 100]
    target = min(targets, key=lambda o: distance(o["universe"], selected["universe"]))
    with app.hold(app.wait(**{"class": "starsframe"}), "Left Shift"):
        app.click(scanner, *target["client"])
    return selected["id"], selected["universe"], target["universe"]


def edit_route(app):
    frame = create_solo(app)
    scanner = app.wait(**{"class": "starsscan"})
    fleet, start, first = order_move(app, app.scanner())
    route = app.view("route")
    assert (route["fleet"], route["waypoints"]) == (fleet, [start, first])
    planets = {tuple(o["universe"]): o for o in app.scanner()["objects"] if o["kind"] == 1 and o["onScreen"]}
    one = planets[tuple(first)]
    two = next(o for o in planets.values() if o["universe"] not in (start, first)
               and distance(o["client"], one["client"]) > 225)
    app.gesture(scanner, one["client"], two["client"])
    assert app.view("route")["waypoints"] == [start, two["universe"]]
    # Dragging the last waypoint onto its predecessor removes the redundant leg.
    for answer in ("&No", "&Yes"):
        app.gesture(scanner, two["client"], planets[tuple(start)]["client"])
        prompt = app.wait(dialog=True, text="Stars!")
        app.click(app.button(answer, prompt))
        app.gone(prompt)
        expected = [start] if answer == "&Yes" else [start, two["universe"]]
        assert app.view("route")["waypoints"] == expected
    with app.hold(frame, "Left Shift"):
        app.click(scanner, *one["client"])
    app.menu(frame, "&File", "&Save")
    app.menu(frame, "&File", "Return to &Main Screen")
    app.click(app.button("Open Game"))
    app.wait(**{"class": "starsframe"})
    snap = app.scanner()
    assert snap["turn"] == 0 and snap["player"] == 0
    # The game may reopen on the homeworld; a fleet report can select it again.
    if not any(o["kind"] == 2 and o["id"] == fleet and o["mainSelected"] for o in snap["objects"]):
        here = next(o for o in snap["objects"] if o["kind"] == 2 and o["id"] == fleet)
        for _ in range(10):
            app.click(app.wait(**{"class": "starsscan"}), *here["client"])
            if any(o["kind"] == 2 and o["id"] == fleet and o["mainSelected"] for o in app.scanner()["objects"]):
                break
    restored = app.view("route")
    assert (restored["fleet"], restored["waypoints"]) == (fleet, [start, first])


# A long message uses the scrollable, readable text control in the recipient's pane.
MESSAGE = "Fleet report Ω. " + "The scout is en route to the rendezvous. " * 10


def send_message(app):
    pane = app.wait(**{"class": "starsmessage"})
    # Envelope icon in the message pane title bar.
    app.click(pane, pane["clientRect"][2] - 34, 10)
    recipient = app.wait(parent=pane, controlKindName="combobox")
    app.click(recipient)
    frame = app.wait(**{"class": "starsframe"})
    app.press(frame, "End")
    app.press(frame, "Return")
    assert app.state(recipient)["selected"] == 2, "message must be addressed to player B"
    edit = app.wait(parent=pane, controlKindName="edit")
    app.click(edit)
    app.type_text(edit, "Draft to replace")
    app.wait(parent=pane, controlKindName="edit", text="Draft to replace")
    app.press(edit, "A", ctrl=True)
    assert app.state(recipient)["selected"] == 2, "recipient changed on Ctrl+A"
    assert not any((app.directory.parent / "library/Games").glob("*/*.x1")), "Ctrl+A submitted orders from the message editor"
    app.type_text(edit, MESSAGE)
    app.wait(parent=pane, controlKindName="edit", text=MESSAGE)
    assert app.state(recipient)["selected"] == 2, "recipient changed while editing"
    app.click(app.button("Done", pane))
    app.gone(edit)


def read_message(app):
    pane = app.wait(**{"class": "starsmessage"})

    def shows_report(windows):
        return any(w["parent"] == pane["id"] and w["visible"] and MESSAGE.strip() in w["text"] for w in windows)

    for _ in range(32):
        windows = app.snapshot()
        if shows_report(windows):
            app.click(app.button("Prev", pane))
            assert not shows_report(app.snapshot()), "Prev must leave the private report"
            app.click(app.button("Next", pane))
            assert shows_report(app.snapshot()), "Next must return to the complete report"
            return
        next_message = next((w for w in windows if w["parent"] == pane["id"] and w["text"] == "Next" and w["enabled"]), None)
        assert next_message, "the recipient reached the end of the message list without A's report"
        app.click(next_message)
    raise AssertionError("message navigation failed to reach the delivered report")


def transport_presets(app):
    frame = create_solo(app)
    app.resize(frame, 1250, 850)
    order_move(app, app.scanner())
    pane = app.wait(**{"class": "StarsPlanetPane"})
    task, = [w for w in app.snapshot() if w["visible"] and w["controlKindName"] == "combobox" and "Transport" in app.items(w)]
    app.choose_row(task, frame, app.items(task).index("Transport"))

    def preset(label):
        app.click(pane, *app.view("transport")["point"], button=3)
        popup = app.wait(**{"class": "StarsCompatPopup"})
        app.menu(popup, label)
        app.gone(popup)

    for label, actions in (("QuikLoad", [1, 1, 1, 0, 7]), ("QuikDrop", [2, 2, 2, 2, 7]),
                           ("Clear", [0, 0, 0, 0, 0]), ("WaitLoad", [6, 6, 6, 0, 7])):
        preset(label)
        instructions = app.view("transport")["actions"]
        assert [action for action, quantity in instructions] == actions, (label, instructions)
    assert [quantity for action, quantity in instructions[:3]] == [100] * 3
    preset("<Customize>")
    custom = app.wait(text="Customize Zip Orders", dialog=True)
    edit_name = open_dialog(app, "&Import", "Rename Zip Order", custom)
    field = app.wait(parent=edit_name, controlKindName="edit")
    app.fill(field, "Supply Ω")
    close_dialog(app, edit_name, "OK")
    app.wait(parent=custom, text="Supply Ω")
    close_dialog(app, custom, "OK")
    preset("Clear")
    preset("Supply Ω")
    assert app.view("transport")["actions"] == instructions
    preset("<Customize>")
    custom = app.wait(text="Customize Zip Orders", dialog=True)
    renamed = open_dialog(app, "&Rename", "Rename Zip Order", custom)
    app.fill(app.wait(parent=renamed, controlKindName="edit"), "Discarded")
    close_dialog(app, renamed, "Cancel")
    app.wait(parent=custom, text="Supply Ω")
    app.click(app.button("&Delete", custom))
    close_dialog(app, custom, "Cancel")
    preset("Clear")
    preset("Supply Ω")
    assert app.view("transport")["actions"] == instructions

    original_route = app.view("route")
    labels = app.items(task)
    assert len(labels) == 10
    for i, label in enumerate(labels):
        app.choose_row(task, frame, i)
        updated = app.view("route")
        assert updated["tasks"][:-1] == original_route["tasks"][:-1]
        assert updated["tasks"][-1] == i and updated["waypoints"] == original_route["waypoints"], label
    app.choose_row(task, frame, labels.index("Patrol"))
    app.menu(frame, "&File", "&Save")
    app.menu(frame, "&File", "Return to &Main Screen")
    app.click(app.button("&Continue Game"))
    scanner = app.wait(**{"class": "starsscan"})
    fleet = original_route["fleet"]
    after = app.scanner()
    home = next(o for o in after["objects"] if (o["kind"], o["id"]) == (2, fleet))
    # Fleet and homeworld share the same map point; clicking cycles through the stack.
    for _ in range(len([o for o in after["objects"] if o["client"] == home["client"]]) + 1):
        app.click(scanner, *home["client"])
        if any(o["kind"] == 2 and o["id"] == fleet and o["mainSelected"] for o in app.scanner()["objects"]):
            break
    restored = app.view("route")
    assert (restored["fleet"], restored["waypoints"]) == (fleet, original_route["waypoints"])
    assert restored["tasks"][-1] == labels.index("Patrol")


def select_production_row(app, dialog, listing, index):
    app.click(listing, 10, 6)
    app.press(dialog, "Home")
    for _ in range(index):
        app.press(dialog, "Down")
    assert app.state(listing)["selected"] == index


def build_design(app, host, interrupted=False, routed=False):
    frame = create_solo(app)
    origin = app.scanner()
    home = next(o for o in origin["objects"] if o["kind"] == 1 and o["mainSelected"])
    if routed:
        scanner = app.wait(**{"class": "starsscan"})
        targets = [o for o in origin["objects"] if o["kind"] == 1 and o["onScreen"] and not o["filtered"]
                   and distance(o["client"], home["client"]) > 100]
        destination = min(targets, key=lambda o: distance(o["universe"], home["universe"]))
        with app.hold(frame, "Left Ctrl"):
            app.click(scanner, *destination["client"])
    app.press(frame, "F4")
    designer = app.wait(dialog=True, text="Ship & Starbase Designer")
    combo = app.wait(parent=designer, controlKindName="combobox")
    original_names = app.items(combo)
    design_name = "Surveyor Ω"
    assert design_name not in original_names
    for accept in (False, True):
        app.click(app.button("&Copy Selected Design", designer))
        field = app.wait(parent=designer, controlKindName="edit")
        app.fill(field, design_name)
        app.click(app.button("OK" if accept else "Cancel", designer))
        names = app.items(combo)
        assert sorted(names) == sorted(original_names + ([design_name] if accept else []))
    close_dialog(app, designer, "Done")
    app.click(app.button("Change"))
    queue = app.wait(dialog=True)
    source = app.wait(parent=queue, controlId="1046")
    index, = [i for i, label in enumerate(app.items(source)) if label.endswith(design_name)]
    select_production_row(app, queue, source, index)
    app.click(app.button("&Add ->", queue))
    orders = app.items(app.wait(parent=queue, controlId="1047"))
    assert any(design_name in label for label in orders), orders
    close_dialog(app, queue, "OK")
    app.menu(frame, "&File", "&Save")
    app.menu(frame, "&File", "Return to &Main Screen")
    app.click(app.button("&Continue Game"))
    frame = app.wait(**{"class": "starsframe"})
    app.press(frame, "F9")
    app.until(lambda: app.scanner()["turn"] == 1, "construction year")
    turn, = (app.directory.parent / "library/Games").glob("*/*.m1")
    app.menu(frame, "&File", "Return to &Main Screen")
    app.wait(**{"class": "starstitle"})
    copied = app.directory.parent / "built.m1"
    shutil.copyfile(turn, copied)
    received = records(host, copied, app.directory.parent)
    ship, = [r["data"] for r in received if r["type"] == "design" and r["data"]["name"].get("text") == design_name]
    original = next(r["data"] for r in received if r["type"] == "design" and r["data"]["name"].get("text") == original_names[0])
    assert ship["designId"] != original["designId"] and ship["hull"] == original["hull"] and ship["slots"] == original["slots"]
    assert (ship["built"], ship["existing"]) == (1, 1)
    built = [r["data"] for r in received if r["type"] == "fleet" and r["data"]["player"] == origin["player"]
             and r["data"]["ships"][ship["designId"]]]
    fleet, = built
    assert fleet["ships"][ship["designId"]] == 1 and fleet["planet"] == home["id"]
    assert (fleet["x"], fleet["y"]) == tuple(home["universe"])

    if routed:
        colony, = [r["data"] for r in received if r["type"] == "planet" and r["data"]["id"] == home["id"]]
        assert colony["routing"] and colony["route"] == destination["id"] + 1
        i = next(i for i, r in enumerate(received) if r["type"] == "fleet" and r["data"]["id"] == fleet["id"])
        route = [r["data"] for r in received[i+1:i+1+fleet["orderCount"]] if r["type"] in ("waypoint", "waypointPosition")]
        assert len(route) == fleet["orderCount"] == 2, (fleet, route)
        last = route[-1]
        assert last["objectType"] == 1 and last["id"] == destination["id"] and [last["x"], last["y"]] == destination["universe"], route
        notices = [m for r in received if r["type"] == "messages" for m in r["data"]["messages"] if m["message"] == 0x31]
        assert any(m["parameters"] == [home["id"], ship["designId"], destination["id"]] for m in notices), notices
        app.click(app.button("&Continue Game"))
        frame = app.wait(**{"class": "starsframe"})
        map_state = app.scanner()
        source, = [o for o in map_state["objects"] if o["kind"] == 1 and o["id"] == home["id"]]
        assert source["mainSelected"]
        with app.hold(frame, "Left Ctrl"):
            app.click(app.wait(**{"class": "starsscan"}), *source["client"])
        app.press(frame, "F9")
        app.until(lambda: app.scanner()["turn"] == 2, "routed fleet's next year")
        app.menu(frame, "&File", "Return to &Main Screen")
        app.wait(**{"class": "starstitle"})
        shutil.copyfile(turn, copied)
        next_turn = records(host, copied, app.directory.parent)
        colony, = [r["data"] for r in next_turn if r["type"] == "planet" and r["data"]["id"] == home["id"]]
        moved, = [r["data"] for r in next_turn if r["type"] == "fleet" and r["data"]["id"] == fleet["id"]]
        assert not colony["routing"] and moved["ships"] == fleet["ships"]
        assert distance([moved["x"], moved["y"]], destination["universe"]) < distance(home["universe"], destination["universe"])
    if interrupted:
        interrupt_batch(app, host, turn, ship)
    return turn, ship, original["designId"], fleet["id"]


def retire_design(app, host):
    turn, design, original_id, fleet_id = build_design(app, host)
    name, design_id = design["name"]["text"], design["designId"]
    app.click(app.button("&Continue Game"))
    frame = app.wait(**{"class": "starsframe"})

    app.click(app.button("Change"))
    queue = app.wait(dialog=True)
    available = app.wait(parent=queue, controlId="1046")
    index, = [i for i, label in enumerate(app.items(available)) if label.endswith(name)]
    select_production_row(app, queue, available, index)
    app.click(app.button("&Add ->", queue))
    assert any(name in label for label in app.items(app.wait(parent=queue, controlId="1047")))
    close_dialog(app, queue, "OK")

    for decision in ("&No", "&Yes"):
        app.press(frame, "F4")
        designer = app.wait(dialog=True, text="Ship & Starbase Designer")
        designs = app.wait(parent=designer, controlKindName="combobox")
        app.choose_row(designs, designer, app.items(designs).index(name))
        app.click(app.button("&Delete Selected Design", designer))
        confirm = app.wait(dialog=True, text="Delete Design")
        close_dialog(app, confirm, decision)
        retained = decision == "&No"
        assert (name in app.items(designs)) == retained
        close_dialog(app, designer, "Done")
        assert any(obj["kind"] == 2 and obj["id"] == fleet_id for obj in app.scanner()["objects"]) == retained
        app.click(app.button("Change"))
        queue = app.wait(dialog=True)
        queued = app.wait(parent=queue, controlId="1047")
        assert any(name in label for label in app.items(queued)) == retained
        close_dialog(app, queue, "Cancel")

    app.menu(frame, "&File", "&Save")
    app.menu(frame, "&File", "Return to &Main Screen")
    app.click(app.button("&Continue Game"))
    frame = app.wait(**{"class": "starsframe"})
    app.click(app.button("Change"))
    queue = app.wait(dialog=True)
    for control in ("1046", "1047"):
        assert all(name not in label for label in app.items(app.wait(parent=queue, controlId=control)))
    close_dialog(app, queue, "Cancel")
    app.press(frame, "F9")
    app.until(lambda: app.scanner()["turn"] == 2, "year after design retirement")
    app.menu(frame, "&File", "Return to &Main Screen")
    app.wait(**{"class": "starstitle"})

    evidence = app.directory.parent / "retirement"
    evidence.mkdir()
    for source in (turn.with_suffix(".hst"), turn):
        copy = evidence / source.name
        shutil.copyfile(source, copy)
        returned = records(host, copy, evidence)
        fleets = [r["data"] for r in returned if r["type"] == "fleet" and r["data"]["player"] == 0]
        assert all(fleet["ships"][design_id] == 0 for fleet in fleets), source.name
        assert sum(fleet["ships"][original_id] for fleet in fleets) > 0, source.name
        assert all(r["data"]["name"].get("text") != name for r in returned if r["type"] == "design"), source.name
        assert all((order["objectType"], order["item"]) != (2, design_id)
                   for r in returned if r["type"] == "productionQueue" for order in r["data"]["queue"]), source.name


def interrupt_batch(app, host, turn, design):
    name = design["name"]["text"]
    ish = design["designId"]
    requested = 25

    def open_game():
        app.click(app.button("&Continue Game"))
        return app.wait(**{"class": "starsframe"})

    def generate(frame, year):
        app.press(frame, "F9")
        app.until(lambda: app.scanner()["turn"] == year, f"production year {year}")
        app.menu(frame, "&File", "Return to &Main Screen")
        app.wait(**{"class": "starstitle"})
        directory = app.directory.parent / f"year-{year}"
        directory.mkdir()
        saved = directory / "campaign.m1"
        shutil.copyfile(turn, saved)
        returned = records(host, saved, directory)
        built, = [r["data"] for r in returned if r["type"] == "design" and r["data"]["name"].get("text") == name]
        aboard = sum(r["data"]["ships"][ish] for r in returned if r["type"] == "fleet" and r["data"]["player"] == 0)
        assert built["designId"] == ish and built["built"] == built["existing"] == aboard
        queues = [order for r in returned if r["type"] == "productionQueue" for order in r["data"]["queue"]]
        return aboard, queues

    frame = open_game()
    app.click(app.button("Change"))
    queue = app.wait(dialog=True)
    source = app.wait(parent=queue, controlId="1046")
    index, = [i for i, label in enumerate(app.items(source)) if label.endswith(name)]
    select_production_row(app, queue, source, index)
    add = app.button("&Add ->", queue)
    for _ in range(requested):
        app.click(add)
    close_dialog(app, queue, "OK")
    count, orders = generate(frame, 2)
    assert 1 < count < requested + 1, (count, orders)
    outstanding = requested + 1 - count
    active, = [o for o in orders if o["item"] == ish and o["count"] == outstanding]

    frame = open_game()
    for decision in ("Cancel", "OK"):
        app.click(app.button("Change"))
        queue = app.wait(dialog=True)
        current = app.wait(parent=queue, controlId="1047")
        index, = [i for i, label in enumerate(app.items(current)) if name in label]
        select_production_row(app, queue, current, index)
        remove = app.button("<- &Remove", queue)
        for _ in range(outstanding):
            app.click(remove)
        assert all(name not in label for label in app.items(current))
        close_dialog(app, queue, decision)
    app.menu(frame, "&File", "&Save")
    app.menu(frame, "&File", "Return to &Main Screen")
    final_count, final_orders = generate(open_game(), 3)
    assert final_count == count
    assert all((o["objectType"], o["item"]) != (active["objectType"], ish) for o in final_orders)


def order_production(app):
    app.click(app.button("Change"))
    queue = app.wait(dialog=True)
    option = app.button("Contribute only &leftover resources to research", queue)
    assert not app.state(option)["checked"]
    app.click(option)
    items = app.wait(parent=queue, controlId="1047")
    initial_count = app.state(items)["count"]
    app.click(app.button("&Add ->", queue))
    assert app.state(items)["count"] > initial_count, "no production order was added"
    close_dialog(app, queue, "OK")


def verify_production(app):
    app.click(app.button("Change"))
    queue = app.wait(dialog=True)
    option = app.button("Contribute only &leftover resources to research", queue)
    assert app.state(option)["checked"] == 1, "host did not apply B's colony production order"
    close_dialog(app, queue, "Cancel")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("host_executable", type=Path)
    parser.add_argument("--read-inbox", action="store_true")
    parser.add_argument("--second-year", action="store_true")
    parser.add_argument("--stale-year", action="store_true")
    parser.add_argument("--route", action="store_true")
    parser.add_argument("--auto-host", action="store_true")
    parser.add_argument("--construction", action="store_true")
    parser.add_argument("--retire-design", action="store_true")
    parser.add_argument("--interrupted", action="store_true")
    parser.add_argument("--routed", action="store_true")
    parser.add_argument("--transport", action="store_true")
    args = parser.parse_args()
    if args.transport:
        with launch(args.executable.resolve(), args=("-s12345",)) as client:
            transport_presets(client)
    elif args.retire_design:
        with launch(args.executable.resolve(), args=("-s12345",)) as client:
            retire_design(client, args.host_executable.resolve())
    elif args.construction or args.interrupted or args.routed:
        with launch(args.executable.resolve(), args=("-s12345",)) as client:
            build_design(client, args.host_executable.resolve(), args.interrupted, args.routed)
    elif args.route:
        with launch(args.executable.resolve(), args=("-s12345",)) as client:
            edit_route(client)
    else:
        exchange_turn(args.executable.resolve(), args.host_executable.resolve(), args.read_inbox, args.second_year, args.stale_year, args.auto_host)
