#!/usr/bin/env python3
"""Plan a single Stars! mineral packet from launch through planetary impact."""

import argparse
from dataclasses import dataclass
import math
import struct
import sys


# Per-defense abilities in data/parts/planetary.yaml, in thousandths.
DEFENSES = {"sdi": 10, "missile": 20, "laser": 24, "planetary": 30, "neutron": 38}
# The production dialog caps the quantity in one queue entry (produceui.cpp).
MAX_QUEUE_LOADS = 1020


def driver_warp(slots):
    # IWarpMAFromLppl counts occupied slots matching the best driver.
    best = max(slots, default=0)
    return best + int(slots.count(best) >= 2)


def mineral_cargo(per_mineral, mixed):
    return [per_mineral] * 3 if mixed else [per_mineral, 0, 0]


def load_size(sender, mixed):
    if mixed:
        return 25 if sender == "pp" else 40
    return 70 if sender == "pp" else 100


def cargo_at_launch(args, sender):
    if args.loads is not None:
        if not 1 <= args.loads <= MAX_QUEUE_LOADS:
            raise ValueError(f"enter 1-{MAX_QUEUE_LOADS} production loads for one queue entry")
        # FBuildObject caps each mineral independently for one production entry.
        return mineral_cargo(min(32760, args.loads * load_size(sender, args.mixed)), args.mixed)
    if args.mixed:
        raise ValueError("use --mixed with --loads, or enter the three mineral masses with --mass")
    if len(args.mass) not in (1, 3) or any(w < 0 or w > 32767 for w in args.mass) or not sum(args.mass):
        raise ValueError("enter one positive mass or three mineral masses, each 0-32767 kT")
    return args.mass if len(args.mass) == 3 else [args.mass[0], 0, 0]


def flight(cargo, warp, rated, sender, distance, offset):
    """MoveThings and ThingDecay. Turn 0 is the half move just after production."""
    level = min(3, max(0, warp - rated) + int(sender == "it"))
    rate = (0, 10, 25, 50)[level]
    minimum = 5 if sender == "pp" else 10
    if sender == "pp":
        rate //= 2

    turn = 0
    dx, dy = offset if offset is not None else (distance, 0)
    while True:
        remaining = math.sqrt(dx * dx + dy * dy)
        step = warp * warp if turn else warp * warp // 2
        arrived = int(remaining) <= step
        pct = 100
        if arrived:
            pct = (int(remaining) * 100 + step // 2) // step
        if turn == 0:
            pct //= 2
        if rate:
            cargo = [max(0, wt - max(minimum, wt * rate * pct // 10000)) for wt in cargo]
        if arrived or not any(cargo):
            return turn, cargo
        # Each axis rounds independently. Distance alone assumes axial travel.
        ratio = step / remaining
        dx -= int(ratio * dx + math.copysign(0.5, dx))
        dy -= int(ratio * dy + math.copysign(0.5, dy))
        turn += 1


def describe(args):
    rated = driver_warp(args.drivers)
    warp = args.warp if args.warp is not None else rated
    if not 5 <= warp <= max(args.drivers) + 3:
        raise ValueError(f"these drivers can launch at warp 5 through {max(args.drivers) + 3}")
    if args.distance is not None and not 0 < args.distance <= 32767:
        raise ValueError("distance must be greater than 0 and at most 32767 ly")
    if args.offset is not None and (max(map(abs, args.offset)) > 32767 or
                                    not 0 < math.hypot(*args.offset) <= 32767):
        raise ValueError("the two planets must be between 0 (exclusive) and 32767 ly apart")
    if args.population < 0 or args.population % 100:
        raise ValueError("enter target colonists in multiples of 100 (as shown by Stars!)")
    if not 0 <= args.defenses <= 100 or not -100 <= args.hab <= 100:
        raise ValueError("defenses must be 0-100 and habitability must be -100 to 100")
    # Only Packet Physics can build drivers other than the 7 and 10.
    exclusive_driver = any(slot not in (7, 10) for slot in args.drivers)
    if args.sender in ("standard", "it") and exclusive_driver:
        raise ValueError("launching drivers outside ratings 7 and 10 require Packet Physics")
    sender = args.sender or ("pp" if exclusive_driver else "standard")
    if args.wipeout:
        return minimum_packet(args, sender)
    return describe_shot(args, sender, warp, cargo_at_launch(args, sender))


def catcher_power(args):
    power = driver_warp(args.target_drivers) ** 2
    return power // 2 if args.target == "it" else power


def defense_survival(args):
    # CalcPctSurvive stores the survival factor as a float before MoveThings uses it.
    pop = args.population // 100
    active = min(args.defenses, (pop + 24) // 25, max(10, 4 * args.hab), 100)
    if args.target == "ar":
        active = 0
    survival, = struct.unpack("f", struct.pack("f", (1 - DEFENSES[args.defense_type] / 1000) ** active))
    return active, survival


def impact_damage(warp, catch_power, total, survival):
    return int((max(0, warp ** 2 - catch_power) * total // 160) * survival)


def colonists_killed(pop, damage):
    # MoveThings counts population in hundreds and widens the damage product.
    return min(pop, max(damage, pop * damage // 1000))


def describe_shot(args, sender, warp, cargo):
    rated = driver_warp(args.drivers)
    turn, arriving = flight(cargo, warp, rated, sender, args.distance, args.offset)
    timing = "launch turn" if turn == 0 else f"{turn} turn{'s' if turn != 1 else ''} after launch"
    total = sum(arriving)
    lines = [f"Launch: {sum(cargo):,} kT at warp {warp} (driver rating with slot bonus: {rated})"]
    if args.sender is None and sender == "pp":
        lines.append("Using Packet Physics for the sender based on the installed drivers.")
    if args.distance is not None:
        lines.append(f"Route: {args.distance:g} ly assuming axial travel. Use --offset DX DY for map rounding.")
    if total == 0:
        return lines + [f"Packet disintegrates ({timing}). No damage or minerals delivered."]
    lines.append(f"Impact: {timing}, {total:,} kT arriving ({sum(cargo) - total:,} kT lost in flight)")

    catch_warp = driver_warp(args.target_drivers)
    catch_power = catcher_power(args)
    speed_squared = warp ** 2
    caught = min(1000, catch_power * 1000 // speed_squared)
    keep = caught + (1000 - caught) // 9
    lines.append(f"Target catches {caught / 10:g}% with driver rating {catch_warp}. "
                 f"{sum(wt * keep // 1000 for wt in arriving):,} kT added to surface minerals.")

    pop = args.population // 100
    active, survival = defense_survival(args)
    damage = impact_damage(warp, catch_power, total, survival)
    if args.target == "ar":
        damage = 0
        lines.append("Alternate Reality colonists live on the starbase and are immune to packet impacts.")
    if args.defenses:
        lines.append(f"Planetary defenses: {active} of {args.defenses} operational, "
                     f"{100 * (1 - survival):.2f}% coverage.")
    killed = colonists_killed(pop, damage)
    lines.append(f"Colonists killed: {100 * killed:,} of {args.population:,}. "
                 f"Survivors: {100 * (pop - killed):,}.")
    if pop and killed == pop:
        lines.append(f"Colony wiped out. All {args.defenses} planetary defenses and any starbase are lost.")
    else:
        lost = min(args.defenses, max(args.defenses * damage // 1000, damage // 20)) if pop else 0
        if pop and damage and args.defenses and lost == 0:
            lines.append(f"Defenses destroyed: 0 or 1 ({damage * 5}% chance of losing one).")
        else:
            lines.append(f"Defenses destroyed: {lost} of {args.defenses}.")
    if sender == "pp" and any(wt * (1000 - caught) // 1000 for wt in arriving):
        lines.append("Packet Physics can also terraform the target at random. "
                     "Coverage uses the supplied habitability at impact.")
    return lines


@dataclass(frozen=True)
class PacketPlan:
    per_mineral: int
    mixed: bool
    warp: int
    loads: int = 0

    @property
    def mass(self):
        return self.per_mineral * (3 if self.mixed else 1)

    @property
    def composition(self):
        return "equal-mixed" if self.mixed else "single-mineral"

    def rank(self):
        return self.mass, -self.warp, self.mixed


def first_fatal_packet(args, sender, warp, mixed, catch_power, survival):
    rated = driver_warp(args.drivers)
    # In hundreds of colonists, max(damage, pop * damage // 1000) reaches
    # pop at min(pop, 1000). Compare impact damage directly to that threshold.
    threshold = min(args.population // 100, 1000)

    def fatal(per_mineral):
        cargo = mineral_cargo(per_mineral, mixed)
        _, arriving = flight(cargo, warp, rated, sender, args.distance, args.offset)
        return impact_damage(warp, catch_power, sum(arriving), survival) >= threshold

    lo, hi = 1, 32767
    if not fatal(hi):
        return None
    # Each decay step is nondecreasing in the starting mineral mass.
    while lo < hi:
        mid = (lo + hi) // 2
        if fatal(mid):
            hi = mid
        else:
            lo = mid + 1
    return PacketPlan(lo, mixed, warp)


def minimum_packet(args, sender):
    if args.population == 0:
        return ["No packet needed. The planet already has zero colonists."]
    if args.target == "ar":
        return ["No packet can wipe out an Alternate Reality colony. Its colonists live on the starbase."]
    warps = [args.warp] if args.warp is not None else range(5, max(args.drivers) + 4)
    catch_power = catcher_power(args)
    if max(warps) ** 2 <= catch_power:
        return ["No wipeout possible. The target fully catches packets at every selected warp."]
    _, survival = defense_survival(args)
    thresholds = []
    orders = []
    for warp in warps:
        if warp ** 2 <= catch_power:
            continue
        for mixed in ([True] if args.mixed else [False, True]):
            plan = first_fatal_packet(args, sender, warp, mixed, catch_power, survival)
            if plan is None:
                continue
            thresholds.append(plan)
            # Production caps each mineral independently, including a partial final load.
            unit = load_size(sender, mixed)
            if plan.per_mineral <= min(32760, MAX_QUEUE_LOADS * unit):
                loads = (plan.per_mineral + unit - 1) // unit
                orders.append(PacketPlan(min(32760, loads * unit), mixed, warp, loads))
    if not thresholds:
        return ["No wipeout possible within the per-mineral mass limit for the selected speeds and packet types."]
    threshold = min(thresholds, key=PacketPlan.rank)
    types = "equal-mixed packets" if args.mixed else "single-mineral and equal-mixed packets"
    limit = f"Minimum launch mass among {types}: {threshold.mass:,} kT {threshold.composition} at warp {threshold.warp}."
    if not orders:
        return [limit, "This exceeds what one production queue entry can launch."]
    order = min(orders, key=PacketPlan.rank)
    lines = [f"Smallest single-entry build order: {order.loads} {order.composition} "
             f"load{'s' if order.loads != 1 else ''} ({order.mass:,} kT) at warp {order.warp}.", limit]
    cargo = mineral_cargo(order.per_mineral, order.mixed)
    return lines + describe_shot(args, sender, order.warp, cargo)


def parser():
    cli = argparse.ArgumentParser(description=__doc__, epilog=(
        "Run without arguments for guided entry. PP = Packet Physics, IT = Interstellar Traveler, "
        "AR = Alternate Reality. All target values are for the moment of impact."))
    cli.add_argument("--drivers", type=int, choices=range(5, 14), metavar="RATING", nargs="+",
                     required=True, help="one warp rating per occupied launching driver slot, e.g. 7 7")
    cli.add_argument("--target-drivers", type=int, choices=range(5, 14), metavar="RATING", nargs="+",
                     default=[], help="one rating per receiving driver slot (default: no catcher)")
    cli.add_argument("--warp", type=int, help="firing warp (default: driver rating for a shot, all legal warps for --wipeout)")
    cli.add_argument("--sender", choices=("standard", "pp", "it"),
                     help="default: standard for ratings 7 and 10, PP for an exclusive driver")
    cli.add_argument("--target", choices=("standard", "ar", "it"), default="standard")
    route = cli.add_mutually_exclusive_group(required=True)
    route.add_argument("--distance", type=float, help="light-years, assuming an axis-aligned route")
    route.add_argument("--offset", type=int, nargs=2, metavar=("DX", "DY"),
                       help="target minus source map coordinates, for exact movement rounding")
    load = cli.add_mutually_exclusive_group(required=True)
    load.add_argument("--mass", nargs="+", type=int, metavar="KT",
                      help="actual launch mass, single mineral or three values (ironium boranium germanium)")
    load.add_argument("--loads", type=int, help="production units combined in one packet from one queue entry")
    load.add_argument("--wipeout", action="store_true",
                      help="find the smallest single packet and build order, comparing single and equal-mixed minerals")
    cli.add_argument("--mixed", action="store_true", help="use only equal-mixed loads with --loads or --wipeout")
    cli.add_argument("--population", type=int, required=True, help="colonists at impact, in multiples of 100")
    cli.add_argument("--defenses", type=int, default=0, help="installed planetary defenses (default: 0)")
    cli.add_argument("--defense-type", choices=DEFENSES, default="sdi", help="best available defense (default: SDI)")
    cli.add_argument("--hab", type=int, default=100, help="target owner's habitability percentage at impact (default: 100)")
    return cli


def guided(wipeout=False):
    print("Stars! mineral packet calculator. Press Enter to use a value in brackets.")
    print("Count one rating per occupied driver slot. Mass Drivers are 5-7, Super Drivers 8-9, Ultra Drivers 10-13.")
    slots = input("Launching driver ratings, e.g. 7 7 [7]: ").split() or ["7"]
    args = ["--drivers", *slots]
    for flag, prompt in [
        ("--sender", "Sender trait: pp (Packet Physics), it (Interstellar Traveler), standard, or Enter to infer from drivers: "),
        ("--warp", "Firing warp [driver rating for a shot, all legal speeds for a wipeout]: "),
        ("--target-drivers", "Receiving driver ratings [none]: "),
        ("--target", "Target trait: ar (Alternate Reality), it, or [standard]: "),
    ]:
        values = input(prompt).split()
        if values:
            args.extend([flag, *values])
    route = input("Distance in ly, or two map offsets DX DY: ").split()
    args.extend(["--offset" if len(route) == 2 else "--distance", *route])
    mass = [] if wipeout else input("Launched kT (one or three mineral amounts), 'min' for a wipeout, or Enter for loads: ").split()
    if wipeout or mass == ["min"]:
        args.append("--wipeout")
    elif mass:
        args.extend(["--mass", *mass])
    else:
        args.extend(["--loads", input("Number of loads built together in one queue entry: ").strip()])
        composition = input("Type of load, single or mixed [single]: ").strip().lower()
        if composition == "mixed":
            args.append("--mixed")
        elif composition not in ("", "single"):
            raise ValueError("load type must be single or mixed")
    args.extend(["--population", input("Target colonists at impact: ").strip().replace(",", "")])
    count = input("Installed defenses [0]: ").strip() or "0"
    args.extend(["--defenses", count])
    if count != "0":
        args.extend(["--defense-type", input("Defense type: sdi, missile, laser, planetary, neutron [sdi]: ").strip() or "sdi"])
        args.extend(["--hab", input("Target habitability at impact, percent [100]: ").strip() or "100"])
    return args


if __name__ == "__main__":
    cli = parser()
    try:
        arguments = sys.argv[1:]
        if not arguments or arguments == ["--wipeout"]:
            arguments = guided(wipeout=bool(arguments))
        print("\n".join(describe(cli.parse_args(arguments))))
    except ValueError as err:
        cli.error(str(err))
    except (EOFError, KeyboardInterrupt):
        sys.exit("\nPacket calculation cancelled.")
