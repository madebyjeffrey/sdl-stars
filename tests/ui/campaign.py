"""Open a late-game test turn with colonies, observed fleets and recorded battles."""
import argparse
import json
import hashlib
import re
from collections import defaultdict
from pathlib import Path
import shutil
import subprocess

from harness import launch


def stage_campaign(work, host):
    checkpoint = Path(__file__).resolve().parents[1] / "scaffold/fixtures/regression/native/smallai6/checkpoints/080"
    game = work / "library/Games/campaign"
    game.mkdir(parents=True)
    shutil.copyfile(checkpoint / "game.xy", game / "campaign.xy")
    source = work / "observer.json"
    original = work / "game.m2"
    shutil.copyfile(checkpoint / "game.m2", original)
    subprocess.run([host, "--convert-save", original, source, "--save-format=json"], check=True)
    doc = json.loads(source.read_bytes())
    for segment in doc["segments"]:
        for record in segment["records"]:
            if record["type"] == "player" and record["data"]["player"] == 1:
                # Make the frozen AI observer a playable test seat in the private copy.
                record["data"].update(ai=0, passwordHash=0)
    source.write_text(json.dumps(doc), encoding="utf-8")
    subprocess.run([host, "--convert-save", source, game / "campaign.m2", "--save-format=binary"], check=True)
    (game / ".library").write_text("2\ncampaign\n1\n1\ngame\n", encoding="utf-8")


def enter(app):
    app.click(app.button("Open Game"))
    frame = app.wait(**{"class": "starsframe"})
    scan = app.scanner()
    assert (scan["player"], scan["turn"]) == (1, 80)
    return frame


def technology(app, frame):
    app.press(frame, "F2")
    dialog = app.wait(text="Technology Browser", dialog=True)
    category = app.wait(parent=dialog, controlKindName="combobox")
    available = app.button("Show Only Available Technology", dialog)
    forward = app.button("Next ->", dialog)
    back = app.button("<- Prev", dialog)
    groups = {}
    for filtered in (False, True):
        if bool(app.state(available)["checked"]) != filtered:
            app.click(available)
        for index in range(1, app.state(category)["count"]):
            app.choose_row(category, dialog, index)
            start = app.view("browser")
            items = []
            current = start
            if current["present"]:
                for _ in range(128):
                    assert current["slot"] == start["slot"] and current["item"] not in items
                    items.append(current["item"])
                    app.click(forward)
                    current = app.view("browser")
                    if current == start:
                        break
                assert current == start, (index, items)
                app.click(back)
                assert app.view("browser")["item"] == items[-1]
            if filtered:
                assert set(items) <= groups[index], (index, items, groups[index])
            else:
                assert items, index
                groups[index] = set(items)
    assert len(groups) >= 15
    app.click(app.button("Close", dialog))
    assert app.scanner()["turn"] == 80


def designer(app, frame):
    app.press(frame, "F4")
    window = app.wait(text="Ship & Starbase Designer", dialog=True)
    combo = app.wait(parent=window, controlKindName="combobox")
    copy = app.wait(parent=window, text="&Copy Selected Design")
    for kind in ("Ships", "Starbases"):
        app.click(app.button(kind, window))
        for mode in ("Existing Designs", "Available Hull Types", "Enemy Hulls", "Components"):
            radio = app.button(mode, window)
            app.click(radio)
            assert app.state(radio)["checked"]
            labels = app.items(combo)
            assert len(labels) >= 2 and all(labels), (kind, mode, labels)
            for i, label in enumerate(labels):
                app.choose_row(combo, window, i)
                if mode == "Components":
                    parts = app.wait(parent=window, controlKindName="listbox")
                    choices = app.items(parts)
                    if i == 0:
                        all_parts = set(choices)
                        assert all_parts
                    else:
                        assert set(choices) <= all_parts, (kind, label)
            if kind == "Ships" and mode == "Available Hull Types":
                app.click(copy)
                app.click(app.button("OK", window))
                warning = app.wait(dialog=True, text="Stars!")
                app.wait(parent=warning, **{"class": "StarsMessageText"})
                app.click(app.button("&OK", warning))
                app.click(app.button("Cancel", window))
            if mode == "Existing Designs" and kind == "Starbases":
                assert len(labels) == 10 and not app.wait(id=copy["id"])["enabled"]
    app.click(app.button("Done", window))
    assert app.scanner()["turn"] == 80


def report_columns(first_id, count):
    catalog = Path(__file__).resolve().parents[2] / "text/strings.txt"
    values = {}
    start = None
    for line in catalog.read_text(encoding="utf-8").splitlines():
        match = re.match(r'^(0x[0-9a-fA-F]+) (\w+) "(.*)"$', line)
        if match:
            key, symbol, title = match.groups()
            values[int(key, 16)] = title
            if symbol == first_id:
                start = int(key, 16)
    assert start is not None, first_id
    return [values[start + i] for i in range(count)]


REPORTS = {
    "planets": ("&Planets...", "idsPlanetName"),
    "fleets": ("&Fleets...", "idsFleetName"),
    "contacts": ("&Others' Fleets...", "idsFleetName2"),
    "battles": ("&Battles...", "idsLocation4"),
}


def header_menu(app, report, x, *items):
    app.click(report, x, 6, button=3)
    popup = app.wait(**{"class": "StarsCompatPopup"})
    app.menu(popup, *items)
    app.gone(popup)


def sort_report(app, frame, name):
    entry, first = REPORTS[name]
    app.menu(frame, "&Report", entry)
    report = app.wait(**{"class": "starsreport"})
    state = app.view("report")
    members = sorted(state["rows"])
    assert len(members) > 1 and len(members) == len(set(members))
    columns = report_columns(first, len(state["widths"]))
    x = 10
    original = state["visible"]
    for i, title in enumerate(columns):
        if not original & (1 << i):
            header_menu(app, report, 10, "Show the " + title + " column")
        directions = []
        for reverse in (False, True):
            command = ("Reverse Sort by " if reverse else "Sort by ") + title
            mineral = (name == "planets" and i in (9, 10, 11)) or (name == "fleets" and title == "Cargo")
            header_menu(app, report, x, *([command, "Ironium"] if mineral else [command]))
            state = app.view("report")
            assert (state["sort"], bool(state["ascending"])) == (i, not reverse), (title, state)
            assert sorted(state["rows"]) == members, title
            directions.append(state["rows"])
        if i == 0 and name == "planets":
            names = {o["id"]: o["name"] for o in app.scanner()["objects"] if o["kind"] == 1}
            ordered = [names[planet] for planet in directions[0]]
            assert ordered == sorted(ordered), ordered
            assert directions[0] == directions[1][::-1], title
        if i:
            header_menu(app, report, x, "Hide the " + title + " column")
            assert not app.view("report")["visible"] & (1 << i)
        x = 4 + state["widths"][0]
    # Restore the user's original visible columns through the header menu.
    for i in range(1, len(columns)):
        if original & (1 << i):
            header_menu(app, report, 10, "Show the " + columns[i] + " column")
    assert app.view("report")["visible"] == original
    app.close(report)
    app.gone(report)


def select_report_row(app, report, state, i, *, close_report=True):
    height = state["rowHeight"]
    while i >= state["topRow"] + state["visibleRows"]:
        previous = state["topRow"]
        app.wheel(report, 20, height * 2, 0, -1)
        state = app.view("report")
        assert previous < state["topRow"] <= i
    app.click(report, 20, 2 + (i - state["topRow"] + 1) * height + height // 2)
    if close_report:
        app.close(report)
        app.gone(report)


def colony_transfer(app, frame):
    records = json.loads((app.directory.parent / "observer.json").read_bytes())["segments"][-1]["records"]
    colonies = {r["data"]["id"] for r in records if r["type"] == "planet" and r["data"]["player"] == 1}
    fleet = next(r["data"] for r in records if r["type"] == "fleet" and r["data"]["player"] == 1
                 and r["data"]["planet"] in colonies and min(r["data"]["cargo"][:2]) >= 10)
    app.menu(frame, "&Report", "&Fleets...")
    report = app.wait(**{"class": "starsreport"})
    state = app.view("report")
    select_report_row(app, report, state, state["rows"].index(fleet["id"]))

    def open_transfer():
        app.click(app.button("X&fer"))
        return app.wait(dialog=True, text="Cargo Transfer")

    def move(dialog, mineral, side):
        point, = [(x, y) for item, recipient, x, y in app.view("colony-transfer")["arrows"]
                  if (item, recipient) == (mineral, side)]
        app.gesture(dialog, point, point)

    dialog = open_transfer()
    source = app.view("colony-transfer")
    assert (source["fleet"], source["planet"]) == (fleet["id"], fleet["planet"])
    assert [row[0] for row in source["cargo"]] == fleet["cargo"][:4]
    for decision in ("Cancel", "OK"):
        for mineral in (0, 1):
            with app.hold(dialog, "Left Shift"):
                move(dialog, mineral, 1)
            move(dialog, mineral, 0)
        changed = app.view("colony-transfer")["cargo"]
        expected = [[aboard - 9, surface + 9] if i < 2 else [aboard, surface]
                    for i, (aboard, surface) in enumerate(source["cargo"])]
        assert changed == expected, (source, changed)
        app.click(app.button(decision, dialog))
        app.gone(dialog)
        dialog = open_transfer()
        assert app.view("colony-transfer")["cargo"] == (source["cargo"] if decision == "Cancel" else expected)
    app.click(app.button("Cancel", dialog))
    app.menu(frame, "&File", "&Save")
    app.menu(frame, "&File", "Return to &Main Screen")
    frame = enter(app)
    app.menu(frame, "&Report", "&Fleets...")
    report = app.wait(**{"class": "starsreport"})
    state = app.view("report")
    select_report_row(app, report, state, state["rows"].index(fleet["id"]))
    dialog = open_transfer()
    assert app.view("colony-transfer")["cargo"] == expected
    app.click(app.button("Cancel", dialog))


def owned_fleets(app):
    source = json.loads((app.directory.parent / "observer.json").read_bytes())
    return {r["data"]["id"]: r["data"] for r in source["segments"][-1]["records"]
            if r["type"] == "fleet" and r["data"]["player"] == 1}


def select_fleet_pair(app, frame, donor, recipient, action):
    app.resize(frame, 1280, 960)
    app.menu(frame, "&Report", "&Fleets...")
    report = app.wait(**{"class": "starsreport"})
    state = app.view("report")
    select_report_row(app, report, state, state["rows"].index(donor["id"]))
    name = next(o["name"] for o in app.scanner()["objects"] if o["kind"] == 2 and o["id"] == recipient["id"])
    combo = app.wait(text="ShipDD")
    index = [v.strip() for v in app.items(combo)].index(name)
    if app.state(combo)["selected"] != index:
        app.choose_row(combo, frame, index)
    cargo = app.button("Cargo")
    if action == "Cargo":
        return cargo
    merge, = [w for w in app.snapshot() if w["visible"] and w["parent"] == cargo["parent"]
              and w["text"] == "Merge" and w["windowRect"][1] == cargo["windowRect"][1]]
    return merge


def exchange_ships(app, frame):
    fleets = owned_fleets(app)
    # Both fleets must survive each exchange so their saved identities can be checked.
    donor, recipient = next((a, b) for a in fleets.values() for b in fleets.values()
                            if a["id"] != b["id"] and (a["x"], a["y"]) == (b["x"], b["y"])
                            and sum(a["ships"]) > 1 and sum(b["ships"]) > 1
                            and any(n and not m for n, m in zip(a["ships"], b["ships"]))
                            and any(m and not n for n, m in zip(a["ships"], b["ships"])))
    original = [list(pair) for pair in zip(donor["ships"], recipient["ships"])]
    forward = next(i for i, (a, b) in enumerate(original) if a and not b)
    back = next(i for i, (a, b) in enumerate(original) if b and not a)

    button = select_fleet_pair(app, frame, donor, recipient, "Merge")
    for decision in ("Cancel", "OK"):
        app.click(button)
        dialog = app.wait(text="Ship Transfer", dialog=True)
        state = app.view("fleet-transfer")
        assert state["fleets"] == [donor["id"], recipient["id"]] and state["ships"] == original
        expected = [pair.copy() for pair in original]
        for design, side in ((forward, 1), (back, 0)):
            x, y = next((x, y) for hull, dest, x, y in state["arrows"] if (hull, dest) == (design, side))
            app.gesture(dialog, (x, y), (x, y))
            expected[design][side] += 1
            expected[design][1 - side] -= 1
        assert app.view("fleet-transfer")["ships"] == expected
        app.click(app.button(decision, dialog))
        app.gone(dialog)
    app.menu(frame, "&File", "&Save")
    app.menu(frame, "&File", "Return to &Main Screen")
    frame = enter(app)
    app.click(select_fleet_pair(app, frame, donor, recipient, "Merge"))
    dialog = app.wait(text="Ship Transfer", dialog=True)
    assert app.view("fleet-transfer")["ships"] == expected
    app.click(app.button("Cancel", dialog))
    app.gone(dialog)


def exchange_cargo(app, frame):
    fleets = owned_fleets(app).values()
    # Equal designs have equal capacity. The first fleet has spare fuel space
    # and the second has spare passenger space in the original player turn.
    donor, tanker = next((a, b) for a in fleets for b in fleets
                         if (a["x"], a["y"], a["ships"]) == (b["x"], b["y"], b["ships"])
                         and a["cargo"][3] >= b["cargo"][3] + 10 and b["cargo"][4] >= a["cargo"][4] + 10)
    original = [list(pair) for pair in zip(donor["cargo"], tanker["cargo"])]
    expected = [pair.copy() for pair in original]
    expected[3] = [original[3][0] - 10, original[3][1] + 10]
    expected[4] = [original[4][0] + 10, original[4][1] - 10]

    def open_cargo(frame):
        app.click(select_fleet_pair(app, frame, donor, tanker, "Cargo"))
        return app.wait(text="Cargo Transfer", dialog=True)

    for decision in ("Cancel", "OK"):
        dialog = open_cargo(frame)
        state = app.view("fleet-cargo")
        assert state["fleets"] == [donor["id"], tanker["id"]] and state["cargo"] == original, state
        for supply, side in ((3, 1), (4, 0)):
            x, y = next((x, y) for i, dest, x, y in state["arrows"] if (i, dest) == (supply, side))
            with app.hold(dialog, "Left Shift"):
                app.gesture(dialog, (x, y), (x, y))
        assert app.view("fleet-cargo")["cargo"] == expected
        app.click(app.button(decision, dialog))
        app.gone(dialog)
    app.menu(frame, "&File", "&Save")
    app.menu(frame, "&File", "Return to &Main Screen")
    frame = enter(app)
    dialog = open_cargo(frame)
    state = app.view("fleet-cargo")
    assert state["fleets"] == [donor["id"], tanker["id"]] and state["cargo"] == expected, state
    app.click(app.button("Cancel", dialog))
    app.gone(dialog)


def fleet_reorganization(app, frame):
    fleets = owned_fleets(app)
    app.menu(frame, "&Report", "&Fleets...")
    report = app.wait(**{"class": "starsreport"})
    state = app.view("report")
    rows = state["rows"]
    assert set(rows) == set(fleets)
    # Choose a visible multi-ship fleet alone at its location. Recombination
    # should then restore exactly this group, even after a cancelled merge.
    for i, fid in enumerate(rows):
        f = fleets[fid]
        if 2 <= sum(f["ships"]) <= 24 and sum((o["x"], o["y"]) == (f["x"], f["y"])
                                               for o in fleets.values()) == 1:
            break
    else:
        raise AssertionError("fixture needs an isolated fleet with multiple ships")
    select_report_row(app, report, state, i)
    assert app.view("route")["fleet"] == fid

    def orbit():
        return [o for o in app.scanner()["objects"] if o["kind"] == 2 and o["owner"] == 1
                and o["universe"] == [f["x"], f["y"]]]

    assert len(orbit()) == 1
    split = app.button("Split All")
    app.click(split)
    assert len(orbit()) == sum(f["ships"])
    # The Cargo tile also has a Merge button. Use the button next to Split All.
    merge_button, = [w for w in app.snapshot() if w["parent"] == split["parent"] and w["visible"]
                     and w["text"] == "Merge" and w["windowRect"][1] == split["windowRect"][1]]
    app.click(merge_button)
    merge = app.wait(dialog=True, text="Merge Fleets")
    app.click(app.button("&Unselect All", merge))
    app.click(app.button("Cancel", merge))
    assert len(orbit()) == sum(f["ships"])
    app.click(merge_button)
    merge = app.wait(dialog=True, text="Merge Fleets")
    app.click(app.button("Select &All", merge))
    app.click(app.button("OK", merge))
    app.gone(merge)
    assert [o["id"] for o in orbit()] == [fid]
    app.click(app.button("Rename"))
    rename = app.wait(dialog=True, text="Rename Fleet")
    edit = app.wait(parent=rename, controlKindName="edit")
    app.fill(edit, "Orion Ω")
    app.click(app.button("OK", rename))
    app.gone(rename)
    assert "Orion Ω" in orbit()[0]["name"]
    app.menu(frame, "&File", "&Save")
    app.menu(frame, "&File", "Return to &Main Screen")
    enter(app)
    assert [(o["id"], o["name"]) for o in orbit()] == [(fid, "Orion Ω")]


def colony_panel(app, frame):
    source = json.loads((app.directory.parent / "observer.json").read_bytes())
    planet = next(r["data"] for r in source["segments"][-1]["records"] if r["type"] == "planet"
                  and r["data"]["player"] == 1 and r["data"]["homeworld"])
    app.resize(frame, 1280, 960)
    app.menu(frame, "&Report", "&Planets...")
    report = app.wait(**{"class": "starsreport"})
    state = app.view("report")
    select_report_row(app, report, state, state["rows"].index(planet["id"]))
    window = app.wait(**{"class": "starsplanet"})
    panel = app.view("colony-panel")
    assert panel["planet"] == planet["id"]
    details = []
    for rect, count in zip(panel["rects"], (3, 2, 1, 1, 1, 1)):
        left, top, right, bottom = rect
        assert left < right and top < bottom, rect
        for row in range(count):
            app.pointer("down", window, (left + right) // 2, top + row * panel["height"] + panel["height"] // 2, 1, 1)
            popup = app.wait(**{"class": "starspopup"})
            details.append(app.view("colony-popup"))
            app.pointer("up", popup, 2, 2, 1, 1)
            app.gone(popup)
    for i, data in enumerate(details[:3]):
        assert data == dict(type=1, mineral=i, stock=planet["minerals"][i], concentration=planet["mineralConcentrations"][i]), data
    for i, field in enumerate(("mines", "factories")):
        assert details[3+i] == dict(type=8, planet=planet["id"], factories=i, installed=planet["installation"][field])
    resources, population, defense, scanner = details[5:]
    assert resources["type"] == 12 and resources["planet"] == planet["id"] and 0 < resources["available"] <= resources["total"]
    assert population == dict(type=7, planet=planet["id"])
    # This turn's Energy 11 and Electronics 10 unlock the Laser Battery and Snooper 320X.
    catalog = Path(__file__).resolve().parents[2] / "data/parts/planetary.yaml"
    names = re.findall(r"^- name: (\w+)", catalog.read_text(), re.MULTILINE)
    assert defense["type"] == scanner["type"] == 9 and defense["category"] == scanner["category"]
    assert [names[info["item"]] for info in (defense, scanner)] == ["iplanetaryLaserBattery", "iplanetarySnooper320X"]


def colony_details(app, frame):
    app.menu(frame, "&Report", "&Planets...")
    report = app.wait(**{"class": "starsreport"})
    state = app.view("report")
    columns = report_columns("idsPlanetName", len(state["widths"]))
    original = state["visible"]
    height = state["rowHeight"]
    # Keep the requested column next to the name so it fits even on a narrow report.
    for i in range(1, len(columns)):
        if original & (1 << i):
            header_menu(app, report, 4 + state["widths"][0], "Hide the " + columns[i] + " column")
    images = {}
    for i in (2, 4, 6, 7, 9, 10, 11, 12):
        header_menu(app, report, 10, "Show the " + columns[i] + " column")
        widths = app.view("report")["widths"]
        for sector in range(3 if i in (9, 10, 11) else 1):
            x = 2 + widths[0] + (2 * sector + 1) * widths[i] // 6
            y = 2 + height + height // 2
            app.pointer("down", report, x, y, 1, 1)
            popup = app.wait(**{"class": "starspopup"})
            path = app.directory.parent / "detail.bmp"
            app.screenshot(popup, path)
            images[i, sector] = hashlib.sha256(path.read_bytes()).digest()
            app.pointer("up", popup, 2, 2, 1, 1)
            app.gone(popup)
            assert any(o["kind"] == 1 and o["id"] == state["rows"][state["topRow"]] and o["mainSelected"]
                       for o in app.scanner()["objects"])
        header_menu(app, report, x, "Hide the " + columns[i] + " column")
    assert images[2, 0] == images[4, 0], "Population and Value open the same colony detail"
    assert images[6, 0] != images[7, 0], "Mines and factories must show different detail"
    assert len({images[9, sector] for sector in range(3)}) == 3, "Each mineral has its own detail"
    for i in range(1, len(columns)):
        if original & (1 << i):
            header_menu(app, report, 10, "Show the " + columns[i] + " column")
    assert app.view("report")["visible"] == original
    app.close(report)
    app.gone(report)
    colony_panel(app, frame)


def replay_battles(app, frame):
    source = json.loads((app.directory.parent / "observer.json").read_bytes())
    battles = [r for r in source["segments"][-1]["records"] if r["type"] == "battle"]
    app.menu(frame, "&Report", "&Battles...")
    report = app.wait(**{"class": "starsreport"})
    state = app.view("report")
    assert len(battles) == len(state["rows"]) == 9
    assert sorted(state["rows"]) == list(range(len(battles)))
    for i, row in enumerate(state["rows"]):
        battle_id = battles[row]["data"]["id"]
        y = 2 + (i + 1) * state["rowHeight"] + state["rowHeight"] // 2
        app.click(report, 30, y, count=2)
        replay = app.wait(dialog=True, text="Battle VCR")
        initial = app.view("replay")
        assert (initial["id"], initial["step"]) == (battle_id, -1)
        if initial["steps"] > -1:
            app.click(app.button(">", replay))
            assert app.view("replay")["step"] == 0
            if initial["steps"] > 0:
                app.click(app.button(">>|", replay))
            assert app.view("replay")["step"] == initial["steps"]
            app.click(app.button("|<<", replay))
            assert app.view("replay")["step"] == -1
        app.click(app.button("&Done", replay))
        app.gone(replay)
    app.close(report)
    assert app.scanner()["turn"] == 80


def scanner_layers(app, frame):
    bar = app.wait(controlKindName="toolbar")
    initial = app.scanner()

    def buttons():
        return {b["button"]: b for b in app.state(bar)["buttons"]}

    def toggle(index):
        b = buttons()[index]
        app.click(bar, b["x"], b["y"])

    original = buttons()
    active = next(i for i in range(6) if original[i]["checked"])
    for i in (*range(6), active):
        toggle(i)
        state = buttons()
        assert [j for j in range(6) if state[j]["checked"]] == [i]
    for index in (6, 7, 9, 10, 11, 12, 14, 17):
        initial_state = buttons()[index]["checked"]
        toggle(index)
        assert buttons()[index]["checked"] != initial_state, index
        app.scanner()
        toggle(index)
        assert buttons()[index]["checked"] == initial_state, index
    for _ in range(2):
        app.menu(frame, "&View", "Player &Colors")
    measure_map(app, frame, middle=False)
    final = app.scanner()
    assert [(o["kind"], o["id"], o["universe"]) for o in initial["objects"]] == [
        (o["kind"], o["id"], o["universe"]) for o in final["objects"]]


def measure_map(app, frame, middle):
    scanner = app.wait(**{"class": "starsscan"})
    visible = [o for o in app.scanner()["objects"] if o["onScreen"] and not o["filtered"] and o["kind"] == 1]
    assert len(visible) >= 2
    start, end = visible[0]["client"], visible[-1]["client"]
    if middle:
        app.gesture(scanner, start, end, button=2)
    else:
        with app.hold(frame, "Left Shift"):
            app.gesture(scanner, start, end, button=3)
    # A completed measurement releases input back to the main window.
    app.press(frame, "F5")
    research = app.wait(dialog=True, text="Research")
    app.click(app.button("Done", research))
    app.gone(research)


def submit_search(app, frame, query):
    app.menu(frame, "&View", "&Find...")
    dialog = app.wait(text="Find Planet or Fleet", dialog=True)
    edit = app.wait(parent=dialog, controlKindName="edit")
    app.fill(edit, query)
    app.click(app.button("OK", dialog))
    return dialog


def find_objects(app, frame, scan):
    planets = [o for o in scan["objects"] if o["kind"] == 1]
    planet = next(o for o in planets if len(o["name"]) >= 5 and
                  sum(p["name"].casefold().startswith(o["name"][:-2].casefold()) for p in planets) == 1)
    fleet = next(o for o in scan["objects"] if o["kind"] == 2 and o["owner"] == scan["player"]
                 and 10 <= (o["id"] & 511) + 1 <= 99)
    number = str((fleet["id"] & 511) + 1)
    for query, expected in ((planet["name"].swapcase(), planet), (planet["name"][:-2], planet),
                            (number, fleet), ("# " + number, fleet), ("Fleet #" + number, fleet),
                            (fleet["name"].lower(), fleet), ("Uncharted nebula", planet)):
        dialog = submit_search(app, frame, query)
        if query == "Uncharted nebula":
            warning = app.wait(text="Stars!", dialog=True)
            app.click(app.button("&OK", warning))
            app.fill(app.wait(parent=dialog, controlKindName="edit"), expected["name"])
            app.click(app.button("OK", dialog))
        app.gone(dialog)
        selected = [(o["kind"], o["id"]) for o in app.scanner()["objects"] if o["scanSelected"]]
        assert selected == [(expected["kind"], expected["id"])], (query, selected)


def inspect_orbit(app, frame, scan, pane, font_height):
    locations = defaultdict(list)
    for obj in scan["objects"]:
        locations[tuple(obj["universe"])].append(obj)
    orbit = next(group for group in locations.values() if {o["kind"] for o in group} == {1, 2, 8}
                 and len({o["name"] for o in group}) == len(group) <= 8)
    planet = next(o for o in orbit if o["kind"] == 1)
    app.gone(submit_search(app, frame, planet["name"]))

    def selection():
        obj, = [o for o in app.scanner()["objects"] if o["scanSelected"]]
        return obj["kind"], obj["id"]

    x = pane["clientRect"][2] - 8
    seen = set()
    for _ in orbit:
        app.click(pane, x, font_height)
        seen.add(selection())
    assert selection() == (1, planet["id"]) and seen == {(o["kind"], o["id"]) for o in orbit}
    images = {}
    for obj in orbit:
        app.click(pane, x, font_height, button=3)
        popup = app.wait(**{"class": "StarsCompatPopup"})
        app.menu(popup, obj["name"])
        app.gone(popup)
        assert selection() == (obj["kind"], obj["id"])
        if obj["kind"] in (2, 8) and obj["kind"] not in images:
            app.pointer("down", pane, 32, 2 * font_height + 24, 1, 1)
            details = app.wait(**{"class": "starspopup"})
            path = app.directory.parent / "orbit-detail.bmp"
            app.screenshot(details, path)
            images[obj["kind"]] = hashlib.sha256(path.read_bytes()).digest()
            app.pointer("up", details, 2, 2, 1, 1)
            app.gone(details)
    assert images[2] != images[8], "Fleet composition and mine type must display different detail"


def survey(app, frame):
    scanner = app.wait(**{"class": "starsscan"})
    pane = app.wait(**{"class": "starsmine"})
    app.menu(frame, "&View", "&Zoom", "50%")
    initial = app.scanner()
    # A planet report selects an actual owned colony and centers its map location.
    app.menu(frame, "&Report", "&Planets...")
    report = app.wait(**{"class": "starsreport"})
    state = app.view("report")
    app.click(report, 10, state["rowHeight"] * 2)
    app.close(report)
    chosen = next(o for o in app.scanner()["objects"] if o["kind"] == 1 and o["mainSelected"])
    app.click(scanner, *chosen["client"])
    selected = next(o for o in app.scanner()["objects"] if o["scanSelected"])
    assert selected["id"] == chosen["id"] and selected["kind"] == 1
    left, top, right, bottom = pane["clientRect"]
    font_height = state["rowHeight"] - 4
    y_first = font_height * 4 - 4
    step = ((bottom - (2 * font_height - 4) - 4 * font_height - 2) // 6 + 1) & ~1
    rows = [2 * font_height] + [y_first + step * i + step // 2 for i in range(3)]
    rows += [y_first + step * i + step // 2 + font_height // 2 + 1 for i in range(3, 6)]
    images = []
    for y in rows:
        app.pointer("down", pane, right // 2, y, 1, 1)
        popup = app.wait(**{"class": "starspopup"})
        path = app.directory.parent / "survey.bmp"
        app.screenshot(popup, path)
        images.append(hashlib.sha256(path.read_bytes()).digest())
        app.pointer("up", popup, 2, 2, 1, 1)
        app.gone(popup)
    assert len(set(images)) == 7, "Population, three environments and three minerals each have their own detail"
    find_objects(app, frame, initial)
    inspect_orbit(app, frame, initial, pane, font_height)
    assert app.scanner()["turn"] == initial["turn"]


def research_budget(app, frame):
    app.press(frame, "F5")
    dialog = app.wait(text="Research", dialog=True)
    combo = app.wait(parent=dialog, controlKindName="combobox")
    initial = app.view("research")
    for i in range(6):
        radio = app.wait(parent=dialog, controlId=str(1073 + i))
        app.click(radio)
        assert app.state(radio)["checked"] and app.view("research")["field"] == i
    for i in range(app.state(combo)["count"]):
        app.choose_row(combo, dialog, i)
    following = app.state(combo)["selected"]
    current = initial["budget"]
    spending = initial["spending"]
    for direction, sign in (("down", -1), ("up", 1)):
        with app.hold(dialog, "Left Shift"):
            for _ in range(11):
                at = initial[direction]
                app.gesture(dialog, at, at)
                current = max(0, min(100, current + 10 * sign))
                state = app.view("research")
                assert state["budget"] == current, (direction, current, state)
                # Colonies with empty queues can fund research at either endpoint.
                assert sign * (state["spending"] - spending) >= 0
                spending = state["spending"]
    app.gesture(dialog, initial["down"], initial["down"])
    assert app.view("research")["budget"] == 99
    app.click(app.button("Done", dialog))
    app.menu(frame, "&File", "&Save")
    app.menu(frame, "&File", "Return to &Main Screen")
    frame = enter(app)
    app.press(frame, "F5")
    dialog = app.wait(text="Research", dialog=True)
    restored = app.view("research")
    assert restored["budget"] == 99 and restored["field"] == 5
    assert app.state(app.wait(parent=dialog, controlKindName="combobox"))["selected"] == following
    app.click(app.button("Done", dialog))


def layout(app, frame):
    initial = app.scanner()
    for index, title in enumerate(("&Large Screen", "&Medium Screen", "&Small Screen")):
        app.menu(frame, "&View", "&Window Layout", title)
        state = app.view("layout")
        assert state["mode"] == index
        for kind in ("vertical", "messages", "lower"):
            before = app.view("layout")
            x, y1, y2 = (before[k] for k in ("x", "y1", "y2"))
            frame = app.wait(**{"class": "starsframe"})
            if kind == "vertical":
                start, shift, field = (x + 3, y1 + 25), (30 if x < 330 else -30, 0), "x"
            elif kind == "messages":
                start, shift, field = (x // 2, y1 + 3), (0, 24 if y1 < 180 else -24), "y1"
            else:
                start, shift, field = (x // 2 if index == 0 else x + 38, y2 + 3), (0, 24 if y2 < 185 else -24), "y2"
            app.gesture(frame, start, (start[0] + shift[0], start[1] + shift[1]))
            after = app.view("layout")
            assert after[field] != before[field], (title, kind, before, after)
            assert 0 < after["x"] < frame["clientRect"][2] and 0 < after["y1"] < frame["clientRect"][3]
    final = app.scanner()
    assert (initial["game"], initial["turn"], initial["player"]) == (final["game"], final["turn"], final["player"])


def scores(app, frame, select_charts):
    app.press(frame, "F10")
    dialog = app.wait(dialog=True, text="Player Scores")
    for title in ("Victory Conditions", "Progress Timeline"):
        app.click(app.button("&Switch", dialog))
        dialog = app.wait(dialog=True, text=title)
    if select_charts:
        charts = []
        image = app.directory.parent / "chart.bmp"
        for title in report_columns("idsPlanets", 8)[1:]:
            app.click(dialog, 100, 10)
            popup = app.wait(**{"class": "StarsCompatPopup"})
            app.menu(popup, "History of " + title.rstrip(":"))
            app.gone(popup)
            app.screenshot(dialog, image)
            charts.append(hashlib.sha256(image.read_bytes()).digest())
        app.click(dialog, 100, 10)
        popup = app.wait(**{"class": "StarsCompatPopup"})
        app.press(dialog, "Home")
        app.press(dialog, "Return")
        app.gone(popup)
        app.screenshot(dialog, image)
        charts.append(hashlib.sha256(image.read_bytes()).digest())
        assert len(set(charts)) == 8
    app.click(app.button("&Switch", dialog))
    app.wait(dialog=True, text="Player Scores")
    app.click(app.button("Done", dialog))
    app.gone(dialog)
    assert app.scanner()["turn"] == 80


if __name__ == "__main__":
    journeys = {"technology": technology, "replay": replay_battles, "scores": lambda app, frame: scores(app, frame, False),
                "score_chart": lambda app, frame: scores(app, frame, True), "colony": colony_details,
                "scanner": scanner_layers, "layout": layout, "survey": survey, "reorganize": fleet_reorganization,
                "research": research_budget, "designer": designer, "transfer": colony_transfer, "exchange_ships": exchange_ships,
                "exchange_cargo": exchange_cargo, "middle_ruler": lambda app, frame: measure_map(app, frame, middle=True)}
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("desktop", type=Path)
    parser.add_argument("host", type=Path)
    parser.add_argument("case", choices=[*REPORTS, *journeys])
    options = parser.parse_args()
    with launch(options.desktop.resolve(), prepare=lambda work: stage_campaign(work, options.host.resolve())) as client:
        frame = enter(client)
        if options.case in REPORTS:
            sort_report(client, frame, options.case)
        else:
            journeys[options.case](client, frame)
