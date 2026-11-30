"""End-to-end journeys against the unmodified player workflows in both SDL executables."""
import argparse
import json
import shutil
from pathlib import Path

from harness import launch


def open_dialog(app, button, title, parent=None):
    app.click(app.button(button, parent))
    return app.wait(dialog=True, text=title, enabled=True)


def close_dialog(app, dialog, button):
    app.click(app.button(button, dialog))
    app.gone(dialog)


def library(app):
    title = app.wait(**{"class": "starstitle"})
    app.click(app.button("Host Games", title))
    app.wait(parent=title, text="Import Orders...")
    app.click(app.button("Games", title))
    chooser = open_dialog(app, "Import...", "Open", title)
    close_dialog(app, chooser, "Cancel")
    page = open_dialog(app, "New", "Custom Race Wizard - Step 1 of 6", title)
    for i in range(2, 7):
        page = open_dialog(app, "&Next >", f"Custom Race Wizard - Step {i} of 6", page)
    close_dialog(app, page, "&Finish")
    app.wait(parent=title, text="Edit", enabled=True)
    page = open_dialog(app, "Edit", "Custom Race Wizard - Step 1 of 6", title)
    close_dialog(app, page, "Cancel")
    app.click(app.button("E&xit Stars!", title))
    app.expect_exit()


def stage_host(work):
    fixture = Path(__file__).resolve().parents[1] / "scaffold/fixtures/regression/native/oneai1/checkpoints/000"
    game = work / "library/Games/game"
    game.mkdir(parents=True)
    (game / ".library").write_text("2\ngame\n0\n1\ngame\n", encoding="utf-8")
    for name in ("game.xy", "game.hst", "game.m1"):
        shutil.copyfile(fixture / name, game / name)


def race_design(app):
    title = app.wait(**{"class": "starstitle"})
    first = open_dialog(app, "New", "Custom Race Wizard - Step 1 of 6", title)

    def advance(page, n):
        return open_dialog(app, "&Next >", f"Custom Race Wizard - Step {n} of 6", page)

    primary = advance(first, 2)
    traits = ["Hyper-Expansion", "Super Stealth", "War Monger", "Claim Adjuster", "Inner-Strength",
              "Space Demolition", "Packet Physics", "Interstellar Traveler", "Alternate Reality", "Jack of All Trades"]
    for i, name in enumerate(traits):
        app.click(app.button(name, primary))
        assert app.view("race")["stats"][14] == i
    lesser = advance(primary, 3)
    for i in range(291, 305):
        option = app.wait(parent=lesser, controlId=str(i))
        before = app.state(option)["checked"]
        app.click(option)
        assert app.state(option)["checked"] != before
        app.click(option)
        assert app.state(option)["checked"] == before
    habit = advance(lesser, 4)
    for i in range(3):
        check = app.wait(parent=habit, controlId=str(291 + i))
        app.click(check)
        assert app.view("race")["ranges"][i] == [-1, -1]
        app.click(check)
        original = app.view("race")
        lo, hi = original["ranges"][i]
        left, top, right, bottom = original["rects"][i * 5 + 1]
        y = (top + bottom) // 2
        for x in (left, right):
            app.gesture(habit, ((left + right) // 2, y), (x, y))
            bounds = app.view("race")["ranges"][i]
            assert bounds[1] - bounds[0] == hi - lo and 0 <= bounds[0] <= bounds[1] <= 100
            assert bounds[0] == 0 if x == left else bounds[1] == 100
    economy = advance(habit, 5)
    def center(rect):
        left, top, right, bottom = rect
        return ((left + right) // 2, (top + bottom) // 2)
    for i in range(7):
        initial = app.view("race")
        up, down = (center(r) for r in initial["rects"][2*i:2*i+2])
        app.gesture(economy, up, up)
        assert initial["stats"] != app.view("race")["stats"], i
        app.gesture(economy, down, down)
        assert app.view("race")["stats"] == initial["stats"], i
    costs = advance(economy, 6)
    for field in range(6):
        for rate in (2, 1, 0):
            btn = app.wait(parent=costs, controlId=str(271 + 3*field + rate))
            app.click(btn)
            assert app.state(btn)["checked"] and app.view("race")["stats"][8 + field] == rate
    designed = app.view("race")
    close_dialog(app, costs, "&Finish")
    page = open_dialog(app, "Edit", "Custom Race Wizard - Step 1 of 6", title)
    restored = app.view("race")
    assert (restored["stats"], restored["ranges"]) == (designed["stats"], designed["ranges"])
    close_dialog(app, page, "Cancel")
    return designed


def custom_race_campaign(app):
    designed = race_design(app)
    race_file, = (app.directory.parent / "library").rglob("*.r1")
    play_library_race(app, race_file, designed)


def play_library_race(app, race_file, designed):
    first = open_dialog(app, "&New Game...", "New Game - Step 1 of 3")
    app.click(app.button("Tiny", first))
    roster = open_dialog(app, "&Next >", "New Game - Step 2 of 3", first)
    app.click(roster, 76, 13)
    app.menu(app.wait(**{"class": "StarsCompatPopup"}), "Race Library", race_file.name)
    app.click(app.button("&Finish", roster))
    frame = app.wait(**{"class": "starsframe"})
    game_id = app.scanner()["game"]
    for turn in range(2):
        snap = app.scanner()
        assert (snap["game"], snap["turn"], snap["player"]) == (game_id, turn, 0)
        app.press(frame, "F8")
        page = app.wait(dialog=True, text="View Race - Page 1 of 6")
        actual = app.view("race")
        assert (actual["stats"], actual["ranges"]) == (designed["stats"], designed["ranges"])
        close_dialog(app, page, "Cancel")
        if turn == 0:
            app.press(frame, "F9")
    return frame


def host(app):
    title = app.wait(**{"class": "starstitle"})
    prompt = open_dialog(app, "Open Game", "Stars!", title)
    password = app.wait(parent=prompt, text="[password]")
    app.click(password)
    app.type_text(password, "test credential")
    assert app.wait(id=password["id"])["text"] == "[password]"
    close_dialog(app, prompt, "Cancel")
    app.click(app.button("Host Games", title))
    hosting = open_dialog(app, "Open Game", "Stars! Host Mode", title)
    app.wait(parent=hosting, text="2401")
    change = open_dialog(app, "&Password...", "Change Host Password", hosting)
    close_dialog(app, change, "Cancel")
    app.click(app.button("&Close", hosting))
    app.expect_exit()


def create_solo(app):
    page = open_dialog(app, "&New Game...", "New Game - Step 1 of 3")
    tiny = app.button("Tiny", page)
    app.click(tiny)
    assert app.state(tiny)["checked"] == 1
    for i in (2, 3):
        page = open_dialog(app, "&Next >", f"New Game - Step {i} of 3", page)
    close_dialog(app, page, "&Finish")
    frame = app.wait(**{"class": "starsframe"})
    return frame


def game(app):
    frame = create_solo(app)
    scanner = app.wait(**{"class": "starsscan"})
    app.wheel(scanner, 50, 50, 0, 1)
    app.wait(**{"class": "StarsPlanetPane"})
    app.click(app.button("Change"))
    production = app.wait(dialog=True)
    assert production["text"].startswith("Production Queue for "), production["text"]
    available = app.wait(parent=production, controlId="1046")
    assert app.state(available)["count"] > 0
    close_dialog(app, production, "Cancel")
    first_turn = app.scanner()
    app.menu(frame, "&View", "&Zoom", "50%")
    zoomed = app.scanner()
    assert zoomed["zoom"] == -2
    # Choose an isolated planet so a click cannot cycle through a fleet in the same orbit.
    targets = [o for o in zoomed["objects"] if o["onScreen"] and not o["filtered"]]
    planet = next(o for o in targets if o["kind"] == 1 and not o["scanSelected"]
                  and all(other is o or max(abs(a-b) for a, b in zip(o["client"], other["client"])) > 10
                          for other in targets))
    app.click(scanner, *planet["client"])
    assert any(o["kind"] == 1 and o["id"] == planet["id"] and o["scanSelected"] for o in app.scanner()["objects"])
    app.menu(frame, "&View", "&Find...")
    find = app.wait(text="Find Planet or Fleet", dialog=True)
    close_dialog(app, find, "Cancel")
    for key, title, explore, close in (
        ("F2", "Technology Browser", "Next ->", "Close"),
        ("F4", "Ship & Starbase Designer", "Starbases", "Done"),
        ("F5", "Research", "Weapons", "Done"),
        ("F6", "Battle Plans", None, "Close"),
        ("F8", "View Race - Page 1 of 6", None, "Cancel"),
        ("F10", "Player Scores", "&Switch", "Done"),
    ):
        app.press(frame, key)
        dialog = app.wait(text=title, dialog=True)
        if explore:
            app.click(app.button(explore, dialog))
        close_dialog(app, dialog, close)
    app.menu(frame, "&Help", "&About Stars!...")
    about = app.wait(text="About Stars!", dialog=True)
    close_dialog(app, about, "OK")
    app.press(frame, "F3")
    report = app.wait(**{"class": "starsreport"})
    assert "Planet Summary Report" in report["text"], report["text"]
    app.close(report)
    app.gone(report)
    app.menu(frame, "&File", "&Save")
    app.press(frame, "F9")
    next_turn = app.scanner()
    assert next_turn["game"] == first_turn["game"] and next_turn["turn"] == first_turn["turn"] + 1
    app.menu(frame, "&File", "Return to &Main Screen")
    title = app.wait(**{"class": "starstitle"})
    app.click(app.button("&Continue Game", title))
    app.wait(**{"class": "starsscan"})
    assert app.scanner()["turn"] == next_turn["turn"]


def multiplayer(app):
    page = open_dialog(app, "&New Game...", "New Game - Step 1 of 3")
    app.click(app.button("Tiny", page))
    roster = open_dialog(app, "&Next >", "New Game - Step 2 of 3", page)
    # Player two's diamond is custom-drawn in dialog client coordinates.
    app.click(roster, 76, 30)
    popup = app.wait(**{"class": "StarsCompatPopup"})
    app.menu(popup, "Predefined Race", "Rabbitoid")
    hosting = open_dialog(app, "&Finish", "Stars! Host Mode", roster)
    close_dialog(app, hosting, "&Close")
    app.click(app.button("Open Game"))
    frame = app.wait(**{"class": "starsframe"})
    app.press(frame, "F7")
    relations = app.wait(dialog=True, text="Player Relations")
    players = app.wait(parent=relations, controlKindName="listbox")
    assert app.state(players) == {"count": 1, "selected": 0}
    app.click(app.button("&Friend", relations))
    close_dialog(app, relations, "Close")
    app.press(frame, "F7")
    relations = app.wait(dialog=True, text="Player Relations")
    assert app.state(app.button("&Friend", relations))["checked"] == 1
    close_dialog(app, relations, "Close")
    app.menu(frame, "&File", "Save &And Submit")
    orders = app.until(lambda: next((app.directory.parent / "library/Games").glob("*/*.x1"), None),
                       "the submitted player-one orders file")
    # The binary record header puts the submitted flag at byte 17.
    assert orders.read_bytes()[17] & 1


def map_reports(app):
    frame = create_solo(app)
    start = app.scanner()
    world = {o["id"]: o["universe"] for o in start["objects"] if o["kind"] == 1}
    for zoom, label in enumerate(("25%", "38%", "50%", "75%", "100%", "125%", "150%", "200%", "400%"), -4):
        app.menu(frame, "&View", "&Zoom", label)
        snap = app.scanner()
        assert snap["zoom"] == zoom
        assert {o["id"]: o["universe"] for o in snap["objects"] if o["kind"] == 1} == world
    for entry, heading in (("&Planets...", "Planet"), ("&Fleets...", "Fleet"),
                           ("&Others' Fleets...", "Others' Fleets"), ("&Battles...", "Battle")):
        app.menu(frame, "&Report", entry)
        report = app.wait(**{"class": "starsreport"})
        assert report["text"].startswith(heading + " Summary Report"), report["text"]
        app.close(report)
        app.gone(report)
    assert app.scanner()["turn"] == start["turn"]


def save_formats(app):
    frame = create_solo(app)
    original = app.scanner()
    for label, fmt, field in (("JSON (editable text)", "json", "Weapons"),
                              ("CBOR (binary JSON)", "cbor", "Electronics"),
                              ("Binary (2.85)", "binary", "Construction")):
        app.menu(frame, "&File", "Save &Format", label)
        app.press(frame, "F5")
        research = app.wait(dialog=True, text="Research")
        app.click(app.button(field, research))
        close_dialog(app, research, "Done")
        app.menu(frame, "&File", "&Save")
        prefix = {"json": b"{", "cbor": bytes.fromhex("d9d9f7"), "binary": b"\x10\x20J3J3"}[fmt]

        def saved():
            orders = next((app.directory.parent / "library/Games").glob("*/*.x1"), None)
            if orders:
                raw = orders.read_bytes()
                if raw.startswith(prefix):
                    return raw
            return None

        raw = app.until(saved, f"{fmt} orders to be published")
        if fmt == "json":
            assert json.loads(raw)["segments"]
        app.menu(frame, "&File", "Return to &Main Screen")
        app.click(app.button("&Continue Game"))
        frame = app.wait(**{"class": "starsframe"})
        restored = app.scanner()
        assert (restored["game"], restored["turn"], restored["player"]) == (original["game"], original["turn"], original["player"])
        app.press(frame, "F5")
        research = app.wait(dialog=True, text="Research")
        assert app.state(app.button(field, research))["checked"] == 1, (fmt, field)
        close_dialog(app, research, "Done")


def tutorial_assisted(app):
    app.click(app.button("Start &Tutorial"))
    frame = app.wait(**{"class": "starsframe"})
    initial = app.scanner()
    assert initial["turn"] == 0 and initial["player"] == 0
    panic_title = "Something's Really Gone Wrong!"
    dialog = open_dialog(app, "Panic!", panic_title)
    close_dialog(app, dialog, "&Never Mind")
    dialog = open_dialog(app, "Panic!", panic_title)
    close_dialog(app, dialog, "&Redo Turn")
    app.menu(frame, "&Help", "&Tutorial")
    assert app.scanner()["turn"] == 0
    last_page = 1
    for year in range(1, 38):
        dialog = open_dialog(app, "Panic!", panic_title)
        close_dialog(app, dialog, "&Complete Turn")
        app.press(frame, "F9")
        app.until(lambda: app.scanner()["turn"] == year, f"tutorial year {2400 + year}")
        current = app.scanner()
        assert (current["game"], current["player"]) == (initial["game"], 0)
        if year < 37:
            def page():
                for window in app.snapshot():
                    if window["visible"] and window["text"].startswith("Stars! Tutor - Page "):
                        return int(window["text"].split()[4])
            reached = app.until(page, "next tutorial page")
            assert last_page <= reached <= 80
            last_page = reached
    assert last_page == 80
    completion = app.wait(dialog=True, text="Stars!")
    close_dialog(app, completion, "&OK")
    assert not any(w["visible"] and w["text"].startswith("Stars! Tutor") for w in app.snapshot())
    assert app.scanner()["turn"] == 37


def battlelab(app):
    frame = app.wait(**{"class": "StarsBattleLab"})
    app.wait(parent=frame, text="Replay last battle", enabled=False)
    app.click(app.wait(parent=frame, controlId="3200"))
    edit = app.wait(parent=frame, controlId="3064")
    app.fill(edit, "Battle Ω")
    app.wait(id=edit["id"], text="Battle Ω")
    app.screenshot(frame, app.directory.parent / "battle-lab.bmp")
    app.click(app.button("Save battle", frame))
    app.button("Open battle", frame)
    for button, title, close in (
        ("Generate…", "Generate fleet", "Cancel"),
        ("Fleet program…", "Fleet — programmable tactics", "Cancel"),
        ("Batch…", "Repeatable experiments", "Close"),
        ("Compare…", "Compare tactics — paired trials", "Close"),
    ):
        dialog = open_dialog(app, button, title, frame)
        close_dialog(app, dialog, close)
    app.click(app.button("Run battle", frame))
    app.button("Replay last battle", frame)
    dialog = open_dialog(app, "Decisions…", "Last battle — decisions", frame)
    close_dialog(app, dialog, "Close")
    app.click(app.button("Replay last battle", frame))
    replay = app.wait(dialog=True, text="Battle VCR")
    app.click(app.button(">>|", replay))
    app.click(app.button("|<<", replay))
    close_dialog(app, replay, "&Done")


def battlelab_pairs(app):
    frame = app.wait(**{"class": "StarsBattleLab"})
    title = "Compare tactics — paired trials"
    dialog = open_dialog(app, "Compare…", title, frame)
    name = app.wait(parent=dialog, controlId="2658")
    count = app.wait(parent=dialog, controlId="2659")
    app.fill(name, "Fleet control")
    app.fill(count, "0")
    app.click(app.button("Start new", dialog))
    app.wait(parent=dialog, text="Enter 1–100 pairs and a positive seed step.")
    app.wait(parent=dialog, text="Export text", enabled=False)

    # Identical programs on both sides of a paired trial must give identical outcomes.
    total = 20
    step = 7
    app.fill(count, str(total))
    app.fill(app.wait(parent=dialog, controlId="2660"), str(step))
    app.click(app.button("Start new", dialog))
    trials = app.wait(parent=dialog, controlId="2665")
    app.until(lambda: app.state(trials)["count"] >= 1, "first trial")
    app.click(app.button("Stop", dialog))
    app.click(app.button("Save report", dialog))
    library = app.directory.parent / "library/Battle Lab/library.json"
    app.until(library.is_file, "saved partial comparison")
    partial, = json.loads(library.read_bytes())["comparisons"]
    assert partial["name"] == "Fleet control" and 0 < len(partial["a"]["trials"]) < total
    close_dialog(app, dialog, "Close")

    dialog = open_dialog(app, "Compare…", title, frame)
    app.click(app.button("Open report", dialog))
    app.click(app.button("Resume", dialog))
    app.button("Replay B", dialog)
    trials = app.wait(parent=dialog, controlId="2665")
    assert app.state(trials)["count"] == total
    app.wait(parent=dialog, text="Resume", enabled=False)
    app.fill(app.wait(parent=dialog, controlId="2658"), "Completed control")
    app.click(app.button("Save report", dialog))
    app.until(lambda: len(json.loads(library.read_bytes())["comparisons"]) == 2,
              "second comparison to be published")
    previous, completed = json.loads(library.read_bytes())["comparisons"]
    assert previous == partial and completed["name"] == "Completed control"
    outcomes = completed["a"]["trials"]
    assert outcomes == completed["b"]["trials"] and outcomes[:len(partial["a"]["trials"])] == partial["a"]["trials"]
    first = completed["setup"]["seed"]
    assert [trial["seed"] for trial in outcomes] == [first + i * step for i in range(total)]
    app.click(app.button("Export text", dialog))
    exported = library.with_suffix(".json.comparison.txt")
    app.until(exported.is_file, "readable comparison report")
    report = exported.read_text(encoding="utf-8")
    assert "20 / 20 complete pairs" in report and "survivor difference 0..0" in report
    for variant in ("A", "B"):
        replay = open_dialog(app, "Replay " + variant, "Battle VCR", dialog)
        app.click(app.button(">>|", replay))
        close_dialog(app, replay, "&Done")
    close_dialog(app, dialog, "Close")


if __name__ == "__main__":
    cases = {case.__name__: case for case in (library, host, game, multiplayer, battlelab, battlelab_pairs, map_reports, save_formats, tutorial_assisted, race_design, custom_race_campaign)}
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("case", choices=cases)
    parser.add_argument("--headed", action="store_true")
    parser.add_argument("--artifacts", type=Path, help="keep the isolated run under this directory")
    options = parser.parse_args()
    with launch(options.executable, args=("-s12345",) if options.case in ("game", "multiplayer", "map_reports", "save_formats", "custom_race_campaign") else (),
                prepare=stage_host if options.case == "host" else None, headed=options.headed, artifacts=options.artifacts) as app:
        cases[options.case](app)
    print(f"Passed {options.case}")
