"""Measure passing SDL-Stars tests against test-disabled production binaries."""
import argparse
import csv
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import sys
import subprocess
import xml.etree.ElementTree as ET

from turn_workflows import WORLDS

ROOT = Path(__file__).resolve().parents[2]
METRICS = ("lines", "branches", "functions", "regions")


def run_tests(build, args, work):
    test_filter = ["-R", args.tests]
    if args.player_campaigns:
        test_filter += ["-L", "^player-campaign$"]
    if args.exclude_label:
        test_filter += ["-LE", args.exclude_label]
    ctest = ["ctest", "--test-dir", str(build)]
    inventory = json.loads(subprocess.check_output([*ctest, "--show-only=json-v1", *test_filter]))
    if not inventory["tests"]:
        raise ValueError(f"No tests selected in {build}")
    results = {}
    profiles = []
    for test in inventory["tests"]:
        name = test["name"]
        case = work / name
        case.mkdir(parents=True)
        env = dict(os.environ, LLVM_PROFILE_FILE=str(case / "%m.profraw"))
        junit = case / "result.xml"
        with (case / "ctest.log").open("w") as log:
            result = subprocess.run([*ctest, "-R", "^" + re.escape(name) + "$",
                                     "--output-on-failure", "--output-junit", str(junit)], env=env, stdout=log, stderr=log)
        node = next((t for t in ET.parse(junit).iter("testcase") if t.get("name") == name), None) if junit.exists() else None
        if node is None or result.returncode or node.find("failure") is not None or node.find("error") is not None:
            status = "failed"
        elif node.find("skipped") is not None or node.get("status") != "run":
            status = "skipped"
        else:
            status = "passed"
            profiles.extend(sorted(case.glob("*.profraw")))
        results[name] = status
        print(f"{status:7} {name}", flush=True)
    return profiles, results


def run_workflows(products, cli, work, campaigns_only):
    binaries = {p.stem: p.resolve(strict=True) for p in products}
    if not {"stars-sdl", "stars-host"} <= binaries.keys():
        raise ValueError("--workflow-cli requires both the stars-sdl and stars-host products")
    cli = cli.resolve(strict=True)
    host, desktop = binaries["stars-host"], binaries["stars-sdl"]
    scripts = Path(__file__).resolve().parent
    baseline = scripts / "fixtures/regression/native"
    profiles, results = [], {}

    def run_case(name, commands):
        case = work / name
        case.mkdir(parents=True)
        env = dict(os.environ, LLVM_PROFILE_FILE=str(case / "%m.profraw"), SDL_VIDEODRIVER="dummy",
                   SDL_AUDIODRIVER="dummy", STARS_SDL_RENDERER="software")
        with (case / "run.log").open("w") as log:
            for script, *arguments in commands:
                proc = subprocess.run([sys.executable, scripts / script, *arguments], stdout=log,
                                      stderr=subprocess.STDOUT, env=env)
                if proc.returncode:
                    break
        raw = sorted(case.glob("*.profraw"))
        status = "passed" if proc.returncode == 0 and raw else "failed"
        if status == "passed":
            profiles.extend(raw)
        results[name] = status
        print(f"{status:7} {name}", flush=True)

    for name, binary in (("regression-sdl", desktop), ("regression-host", host)):
        world = work / name / "world"
        run_case(name, [("regression.py", "prepare", "--exe", binary, "--work", world),
                        ("regression.py", "run", "--cli", cli, "--work", world),
                        ("regression.py", "compare", "--cli", cli, world, baseline, "--report", world.parent / "report.json")])
    for case in WORLDS:
        run_case("turn-" + case, [("turn_workflows.py", host, desktop, cli, case)])
    for mode in ("allied", "competitive", "stewardship"):
        name = "turn-endurance-" + mode
        run_case(name, [("endurance.py", host, desktop, cli, "--mode", mode, "--work", work / name / "world")])
    if not campaigns_only:
        run_case("turn-endurance-parity", [("endurance.py", host, desktop, cli, "--mode", "replay",
                                            "--replay-from", "169", "--through", "170", "--replay-runs", "8", "--work", work / "turn-endurance-parity/world")])
        # Opening a save for conversion may create transaction state beside the input.
        corpus = work / "format-corpus"
        shutil.copytree(baseline, corpus, ignore=shutil.ignore_patterns("save-transactions"))
        run_case("roundtrip", [("save_formats.py", "roundtrip", "--host", host, "--corpus", corpus,
                                "--report", work / "roundtrip" / "report.json", "--jobs", "1")])
    for fmt in ("json", "cbor"):
        run_case("gameplay-" + fmt, [("save_formats.py", "regression", "--host", host, "--cli", cli,
                                     "--work", work / ("gameplay-" + fmt) / "world", "--format", fmt, "--through", "10")])
    return profiles, results


def cov_inputs(objects, profile):
    # LLVM uses its primary object to resolve overlapping core mappings. Keep
    # the same SDL, host, Battle Lab order as the recorded product baseline.
    order = {"stars-sdl": 0, "stars-host": 1, "stars-battle-lab": 2}
    objects = sorted(objects, key=lambda path: (order.get(path.stem, 3), str(path)))
    flags = ["--empty-profile"] if profile is None else ["-instr-profile=" + str(profile)]
    cmd = [*flags, objects[0]]
    for obj in objects[1:]:
        cmd += ["-object", obj]
    return cmd


def export(cov, objects, profile=None):
    data = json.loads(subprocess.check_output([cov, "export", "-summary-only", *cov_inputs(objects, profile)]))
    rows = {}
    for row in data["data"][0]["files"]:
        path = Path(row["filename"])
        if path.is_relative_to(ROOT):
            rel = path.relative_to(ROOT).as_posix()
            if rel.startswith(("src/", "compat/win32/")):
                rows[rel] = row["summary"]
    if not rows:
        raise ValueError("No SDL-Stars source mappings. Check the instrumented product build and checkout path.")
    return rows


TURN_FILES = ("src/core/turn.cpp", "src/core/turn2.cpp", "src/core/turn3.cpp")


def turn_outcomes(cov, objects, profile, files, destination, uncovered_lines):
    # The JSON branch counters record folded outcomes as zero. The text view explicitly
    # marks them Folded, matching the denominator LLVM uses for its summary.
    branch = re.compile(r"Branch \((\d+):(\d+)\): \[(.+?)\]")
    uncovered = re.compile(r"^\s*(\d+)\|\s*0\|", re.M)
    with (destination.open("w", encoding="utf-8", newline="") as stream,
          uncovered_lines.open("w", encoding="utf-8", newline="") as line_stream):
        output = csv.writer(stream)
        lines_output = csv.writer(line_stream)
        output.writerow(("source", "line", "column", "outcome", "covered", "source_line"))
        lines_output.writerow(("source", "line", "source_line"))
        for name in TURN_FILES:
            path = ROOT / name
            source = path.read_text(encoding="utf-8").splitlines()
            view = subprocess.check_output([cov, "show", "-show-branches=count", "-use-color=false",
                                            *cov_inputs(objects, profile), "-sources", path], text=True)
            missed_lines = list(map(int, uncovered.findall(view)))
            covered_lines, total_lines = files[name]["lines"]
            if len(missed_lines) != total_lines - covered_lines:
                # LLVM's per-function summary can count lambdas on shared source lines.
                print(f"{name}: {len(missed_lines)} uncovered source lines in the CSV, "
                      f"{total_lines - covered_lines} uncovered mapped lines in the LLVM summary")
            for line in missed_lines:
                lines_output.writerow((name, line, source[line - 1].strip()))
            covered = total = 0
            for line, column, outcomes in branch.findall(view):
                for entry in outcomes.split(", "):
                    if entry == "Folded":
                        continue
                    side, count = entry.split(": ")
                    hit = count != "0"
                    covered += hit
                    total += 1
                    output.writerow((name, line, column, side.lower(), int(hit), source[int(line) - 1].strip()))
            if [covered, total] != files[name]["branches"]:
                raise ValueError(f"Branch inventory for {name} differs from the LLVM summary: {covered}/{total}")


def turn_totals(files):
    if not all(name in files for name in TURN_FILES):
        raise ValueError("Turn coverage requires mappings for all three turn-generation files")
    return {metric: [sum(files[name][metric][i] for name in TURN_FILES) for i in (0, 1)]
            for metric in ("lines", "branches")}


def campaign_areas(files):
    areas = {area: {metric: [0, 0] for metric in ("lines", "branches")}
             for area in ("UI", "Other game logic")}
    for name, row in files.items():
        if name in TURN_FILES:
            continue
        elif name.startswith("src/core/"):
            area = "Other game logic"
        elif name.startswith("src/ui/"):
            area = "UI"
        else:
            continue
        for metric, counts in areas[area].items():
            counts[0] += row[metric][0]
            counts[1] += row[metric][1]
    areas["Turn generation"] = turn_totals(files)
    if any(not total for metrics in areas.values() for covered, total in metrics.values()):
        raise ValueError("Campaign coverage requires mapped UI, turn generation and other game logic")
    return areas


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--test-build", type=Path, action="append", default=[], help="instrumented CTest tree; repeat for host")
    parser.add_argument("--product", type=Path, action="append", required=True, help="test-disabled instrumented executable; repeat for union")
    parser.add_argument("--extra-profile", type=Path, action="append", default=[], help="successful external run or matching baseline .profdata")
    parser.add_argument("--out", type=Path, required=True, help="fresh directory for logs, raw profiles and report")
    parser.add_argument("--workflow-cli", type=Path, help="include full regressions, alternate worlds and save formats using this stars-save executable")
    parser.add_argument("--tests", default=".", help="CTest name regex")
    parser.add_argument("--player-campaigns", action="store_true", help="select player-campaign CTests and seeded game workflows; apply thresholds separately to UI, turn generation and other core code")
    parser.add_argument("--turn-outcomes", action="store_true",
                        help="write CSVs for turn-generation branch outcomes and uncovered lines; apply thresholds to turn generation alone")
    parser.add_argument("--exclude-label", help="optional CTest label regex")
    parser.add_argument("--jobs", type=int, default=1, help="parallel build trees and external workflows; tests sharing a tree run serially")
    parser.add_argument("--llvm-bin", type=Path, help="directory containing llvm-cov and llvm-profdata matching the compiler")
    parser.add_argument("--min-lines", type=int, choices=range(101), metavar="0..100", default=0)
    parser.add_argument("--min-branches", type=int, choices=range(101), metavar="0..100", default=0)
    args = parser.parse_args()
    if not (args.test_build or args.extra_profile or args.workflow_cli):
        parser.error("supply a --test-build, --workflow-cli or --extra-profile")
    builds = [b.resolve() for b in args.test_build]
    if args.jobs < 1 or len(set(builds)) != len(builds):
        parser.error("--jobs must be positive and each --test-build must name a different tree")
    work = args.out.resolve()
    work.mkdir(parents=True, exist_ok=False)
    profiles = [p.resolve(strict=True) for p in args.extra_profile]
    results = {}
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        suites = {str(build): pool.submit(run_tests, build, args, work / f"suite-{i}")
                  for i, build in enumerate(builds)}
        if args.workflow_cli:
            suites["workflows"] = pool.submit(run_workflows, args.product, args.workflow_cli, work / "workflows", args.player_campaigns)
        for name, future in suites.items():
            raw, results[name] = future.result()
            profiles.extend(raw)
    (work / "tests.json").write_text(json.dumps(results, indent=2) + "\n")
    profdata = str(args.llvm_bin / "llvm-profdata") if args.llvm_bin else "llvm-profdata"
    cov = str(args.llvm_bin / "llvm-cov") if args.llvm_bin else "llvm-cov"
    manifest = work / "inputs.txt"
    manifest.write_text("".join(str(p) + "\n" for p in profiles), encoding="utf-8")
    denominator = export(cov, args.product)
    measured = {}
    if profiles:
        merged = work / "passing.profdata"
        subprocess.run([profdata, "merge", "-sparse", "-input-files=" + str(manifest), "-o", merged], check=True)
        measured = export(cov, args.product, merged)
    else:
        print(f"No passing profiles collected. Reporting zero covered lines and branches. Check test results and instrumentation in {work}.")
    files = {}
    for name, baseline in sorted(denominator.items()):
        counts = {"sha256": hashlib.sha256((ROOT / name).read_bytes()).hexdigest()}
        for metric in METRICS:
            covered = measured.get(name, {}).get(metric, {}).get("covered", 0)
            total = baseline[metric]["count"]
            if covered > total:
                raise ValueError(f"Incompatible mappings for {name}, {metric}")
            counts[metric] = [covered, total]
        files[name] = counts
    totals = {m: [sum(v[m][i] for v in files.values()) for i in range(2)] for m in METRICS}
    report = {"count_pairs": ["covered", "mapped_total"],
              "product_sha256": {str(p.resolve()): hashlib.sha256(p.read_bytes()).hexdigest() for p in args.product},
              "extra_profiles": [str(p.resolve()) for p in args.extra_profile], "totals": totals, "files": files}
    if args.player_campaigns:
        report["campaign_areas"] = campaign_areas(files)
    gate_areas = report.get("campaign_areas", {"Product": totals})
    if args.turn_outcomes:
        gate_areas = {"Turn generation": turn_totals(files)}
        report["turn_generation"] = gate_areas["Turn generation"]
        report["turn_outcomes_file"] = "turn-outcomes.csv"
        report["turn_uncovered_lines_file"] = "turn-uncovered-lines.csv"
        turn_outcomes(cov, args.product, merged if profiles else None, files, work / report["turn_outcomes_file"],
                      work / report["turn_uncovered_lines_file"])
    (work / "coverage.json").write_text(json.dumps(report, indent=2) + "\n")
    if args.turn_outcomes:
        for name in TURN_FILES:
            lines, branches = files[name]["lines"], files[name]["branches"]
            print(f"{name}: {lines[0]}/{lines[1]} lines, {branches[0]}/{branches[1]} branch outcomes")
    else:
        for metric, (covered, total) in totals.items():
            percentage = f"{covered/total:.2%}" if total else "unmapped"
            print(f"{metric}: {covered}/{total} ({percentage})")
        for name in sorted(files, key=lambda n: files[n]["branches"][1] - files[n]["branches"][0], reverse=True)[:10]:
            covered, total = files[name]["branches"]
            print(f"{total-covered:6} missed branch outcomes  {name}")
    statuses = Counter(status for suite in results.values() for status in suite.values())
    print(str(dict(statuses)), work)
    missed = False
    for area, metrics in gate_areas.items():
        for metric, target in (("lines", args.min_lines), ("branches", args.min_branches)):
            covered, total = metrics[metric]
            required = (total * target + 99) // 100
            if args.player_campaigns or args.turn_outcomes:
                print(f"{area} {metric}: {covered:,}/{total:,} ({covered/total:.2%})")
            if covered < required:
                missed = True
                print(f"{area} {metric} below {target}%: {required-covered:,} more needed ({covered:,}/{total:,})")
    return int(not profiles or bool(statuses["failed"]) or missed)


if __name__ == "__main__":
    raise SystemExit(main())
