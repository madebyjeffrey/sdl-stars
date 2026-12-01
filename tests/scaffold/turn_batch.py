"""Host a roster of independent multiplayer games and check each year's private returns."""
import argparse
from pathlib import Path
import tempfile

from host_workflows import read_game, write_game
from turn_campaigns import starting_game
from turn_workflows import execute


def year(host, game, name):
    return read_game(host, game, name)["segments"][-1]["header"]


def play(host, desktop, work):
    for program, binary in (("desktop", desktop), ("cli", host)):
        root = work / program
        root.mkdir()
        games = []
        for label in ("spring.v1", "winter"):
            game = root / label
            opening = starting_game(host, game)
            for r in opening["segments"][-1]["records"]:
                if r["type"] == "player":
                    r["data"]["passwordHash"] = 0
            write_game(host, game, opening)
            games.append(game)
        listing = root / "round.txt"
        for number, fmt in enumerate(("binary", "json", "cbor"), 1):
            listing.write_bytes(("\r\n" if number == 1 else "\n").join(
                path.name + "/game.hst" for path in games).encode())
            execute(binary, root, f"--save-format={fmt}", "-S12345", "-B", listing.name, expected=1)
            for game in games:
                assert any(game.glob("backup*/game.hst")), game
                for suffix, player in (("hst", -1), ("m1", 0), ("m2", 1)):
                    header = year(host, game, "game." + suffix)
                    assert (header["turn"], header["player"]) == (number, player)
                raw = (game / "game.hst").read_bytes()
                assert {"binary": raw[2:6] == b"J3J3", "json": raw.lstrip().startswith(b"{"),
                        "cbor": raw.startswith(bytes.fromhex("d9d9f7"))}[fmt]
                execute(binary, game, "-V", "game.hst")
                check = (game / "game.chk").read_text()
                assert f"Year: {2400 + number}" in check and "1:" in check and "2:" in check
                # A forced batch advances even with both turns outstanding. Conditional
                # single-game hosting should continue to wait and leave the save intact.
                execute(binary, game, "-T", "-G1", "game.hst")
                assert (game / "game.hst").read_bytes() == raw


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", type=Path)
    parser.add_argument("desktop", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="stars-host-round-") as tmp:
        play(args.host.resolve(), args.desktop.resolve(), Path(tmp))
