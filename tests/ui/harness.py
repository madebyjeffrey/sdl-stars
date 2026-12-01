"""Drive either SDL Stars! desktop from Python. Each session owns its process and profile."""
from contextlib import contextmanager
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import time


class Desktop:
    def __init__(self, process, directory, timeout):
        self.process = process
        self.directory = directory
        self.timeout = timeout
        self.sequence = 0
        self.windows = []
        self.exited = False

    def _request(self, command):
        self.sequence += 1
        if command not in ("snapshot", "scanner"):
            op, _, args = command.partition(" ")
            if op == "text":
                args = args.split(" ", 1)[0]
            with (self.directory.parent / "trace.jsonl").open("a", encoding="utf-8") as trace:
                trace.write(json.dumps({"step": self.sequence, "action": op, "args": args}) + "\n")
        base = self.directory / str(self.sequence)
        pending = base.with_suffix(".new")
        pending.write_bytes(command.encode("utf-8"))
        pending.replace(base.with_suffix(".in"))
        response = base.with_suffix(".out")
        deadline = time.monotonic() + self.timeout
        while True:
            try:
                data = response.read_text(encoding="utf-8")
                response.unlink()
                break
            except (FileNotFoundError, PermissionError) as error:
                # A published response can still be briefly busy on Windows.
                if isinstance(error, PermissionError) and os.name != "nt":
                    raise
                status = self.process.poll()
                if status is not None and not response.exists():
                    raise RuntimeError(f"client exited with status {status} during {command.split()[0]}") from error
                if time.monotonic() >= deadline:
                    raise TimeoutError(f"client did not answer {command.split()[0]} in {self.timeout}s") from error
                time.sleep(0.01)
        base.with_suffix(".in").unlink()
        if data.startswith("ERROR "):
            raise RuntimeError(data[6:])
        return data

    def snapshot(self):
        self.windows = json.loads(self._request("snapshot"))["windows"]
        return self.windows

    def until(self, predicate, description):
        """Return the first truthy result, including for asynchronous file or app state."""
        deadline = time.monotonic() + self.timeout
        while True:
            result = predicate()
            if result:
                return result
            if self.process.poll() is not None:
                raise RuntimeError(f"client exited while waiting for {description}")
            if time.monotonic() >= deadline:
                raise TimeoutError(f"timed out waiting for {description}")
            time.sleep(0.025)

    def wait(self, *, parent=None, visible=True, **fields):
        """Wait for exactly one matching window. parent scopes to immediate children."""
        fields["visible"] = visible

        def match():
            matches = [w for w in self.snapshot() if (parent is None or w["parent"] == parent["id"])
                       and all(w[k] == v for k, v in fields.items())]
            if len(matches) > 1:
                raise AssertionError(f"ambiguous locator {fields} matched {len(matches)} controls")
            return next(iter(matches), None)

        return self.until(match, f"window matching {fields}")

    def gone(self, window):
        self.until(lambda: not any(w["id"] == window["id"] and w["visible"] for w in self.snapshot()),
                   f"window {window['id']} to close")

    def button(self, text, parent=None):
        return self.wait(controlKindName="button", text=text, parent=parent, enabled=True)

    def pointer(self, op, window, x, y, *values):
        self._request(" ".join(map(str, (op, window["id"], x, y, *values))))

    def click(self, window, x=None, y=None, *, button=1, count=1):
        left, top, right, bottom = window["clientRect"]
        x = (left + right) // 2 if x is None else x
        y = (top + bottom) // 2 if y is None else y
        for clicks in range(1, count + 1):
            self.pointer("down", window, x, y, button, clicks)
            self.pointer("up", window, x, y, button, clicks)

    def drag(self, window, start, end):
        self.pointer("down", window, *start, 1, 1)
        self.pointer("move", window, *end, 1)
        self.pointer("up", window, *end, 1, 1)

    def gesture(self, window, start, end, button=1):
        # Queue the whole drag before a game drag loop starts consuming mouse messages.
        self._request(f"gesture {window['id']} {start[0]} {start[1]} {end[0]} {end[1]} {button}")

    def wheel(self, window, x, y, dx, dy):
        self.pointer("wheel", window, x, y, dx, dy)

    @contextmanager
    def hold(self, window, modifier):
        """Hold one modifier across pointer events, e.g. Shift while assigning a waypoint."""
        masks = {"Left Shift": 1, "Left Ctrl": 64, "Left Alt": 256, "Left GUI": 1024}
        self._request(f"key {window['id']} 1 {masks[modifier]} {modifier}")
        try:
            yield
        finally:
            self._request(f"key {window['id']} 0 0 {modifier}")

    def press(self, window, scancode, *, ctrl=False, shift=False, alt=False, gui=False):
        # SDL left-hand modifier bits; the key name uses SDL's scancode spelling.
        mod = int(shift) | (int(ctrl) << 6) | (int(alt) << 8) | (int(gui) << 10)
        self._request(f"press {window['id']} 1 {mod} {scancode}")

    def type_text(self, window, text):
        if not text or any(c in text for c in "\0\r\n"):
            raise ValueError("type_text expects a non-empty line. Use Return for a newline.")
        self._request(f"text {window['id']} {text}")

    def expect_exit(self, code=0):
        status = self.process.wait(timeout=self.timeout)
        if status != code:
            raise AssertionError(f"expected client exit {code}, got {status}")
        self.exited = True

    def fill(self, window, text):
        self.click(window)
        self.press(window, "A", ctrl=True)
        if text:
            self.type_text(window, text)
        else:
            self.press(window, "Backspace")

    def close(self, window):
        self._request(f"close {window['id']}")

    def resize(self, window, width, height):
        self._request(f"resize {window['id']} {width} {height}")

    def view(self, name):
        return json.loads(self._request(name))

    def scanner(self):
        return self.view("scanner")

    def state(self, window):
        return json.loads(self._request(f"state {window['id']}"))

    def choose_row(self, combo, window, index):
        self.click(combo)
        self.press(window, "Home")
        for _ in range(index):
            self.press(window, "Down")
        self.press(window, "Return")
        assert self.state(combo)["selected"] == index

    def items(self, window):
        return [self._request(f"item-text {window['id']} {i}") for i in range(self.state(window)["count"])]

    def menu(self, window, *labels):
        """Follow menu captions including accelerator ampersands, omitting shortcut suffixes."""
        for i, label in enumerate(labels):
            old = {w["id"] for w in self.snapshot() if w["visible"] and w["class"] == "StarsCompatPopup"}
            x, y = map(int, self._request(f"menu-point {window['id']} {label}").split())
            self.click(window, x, y)
            if i + 1 < len(labels):
                def submenu():
                    new = [w for w in self.snapshot() if w["visible"] and w["class"] == "StarsCompatPopup"
                           and w["id"] not in old]
                    if len(new) > 1:
                        raise AssertionError(f"ambiguous submenu after {label!r}")
                    return next(iter(new), None)
                window = self.until(submenu, f"submenu after {label!r}")

    def screenshot(self, window, path):
        self._request(f"screenshot {window['id']}")
        shutil.move(self.directory / f"{self.sequence}.bmp", path)


@contextmanager
def launch(executable, *, args=(), prepare=None, headed=False, timeout=5, artifacts=None):
    """prepare(work) may stage fixtures. Failing runs retain logs, hierarchy and available frames."""
    executable = Path(executable).resolve()
    work = Path(tempfile.mkdtemp(prefix="stars-ui-"))
    channel = work / "driver"
    process = None
    passed = False
    try:
        for name in ("driver", "settings", "library"):
            (work / name).mkdir()
        if prepare:
            prepare(work)
        env = dict(os.environ, STARS_UI_HARNESS_DIR=str(channel), STARS_SETTINGS_DIR=str(work / "settings"),
                   STARS_PROFILE_DIR=str(work / "settings"), STARS_LIBRARY_DIR=str(work / "library"),
                   STARS_FILE_DIALOG_BACKEND="compat")
        if not headed:
            env.update(SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", STARS_SDL_RENDERER="software")
        with (work / "client.log").open("wb") as log:
            process = subprocess.Popen([str(executable), "--ui-harness", *args], cwd=work, env=env,
                                       stdout=log, stderr=subprocess.STDOUT)
        app = Desktop(process, channel, timeout)
        try:
            yield app
            if not app.exited:
                app._request("quit")
                app.expect_exit()
            passed = True
        except Exception:
            if process.poll() is None:
                try:
                    app.snapshot()
                except (TimeoutError, RuntimeError, ValueError, OSError):
                    pass
            (work / "hierarchy.json").write_text(json.dumps(app.windows, indent=2, ensure_ascii=False), encoding="utf-8")
            if process.poll() is None:
                for w in app.windows:
                    if w["visible"] and w["parent"] == "0":
                        try:
                            app.screenshot(w, work / f"window-{w['id']}.bmp")
                        except (RuntimeError, TimeoutError, OSError):
                            break
            raise
    finally:
        if process is not None and process.poll() is None:
            process.kill()
            process.wait()
        if passed and not artifacts:
            shutil.rmtree(work)
        else:
            if artifacts:
                destination = Path(artifacts).resolve()
                destination.mkdir(parents=True, exist_ok=True)
                work = Path(shutil.move(str(work), destination / work.name))
            print(f"UI run artifacts in {work}", flush=True)
