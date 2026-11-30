#!/usr/bin/env python3
"""Exercise the production save adapters against real saves and gameplay.

roundtrip compares exact bytes, including cipher salts and chunk boundaries.
regression runs the ordinary fixed-seed suite with JSON or CBOR on both sides of every
host launch, converting checkpoints back to binary for the independent CLI.
All generated files stay in a fresh work directory or temporary directories.
"""
import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

import regression


def convert(host, source, target, fmt):
    subprocess.run([str(host), "--convert-save", str(source), str(target),
                    "--save-format=" + fmt], check=True, capture_output=True, text=True)


def json_launch(host, arguments, fmt="json"):
    """Called by the generated executable wrapper, in a scenario directory."""
    files = lambda: sorted(p for p in Path.cwd().iterdir()
                           if regression.SAVE_NAME.fullmatch(p.name) or p.name == "human.r1")
    try:
        for path in files():
            convert(host, path, path, fmt)
        process = subprocess.run([str(host), "--save-format=" + fmt, *arguments], check=False)
        if process.returncode not in (0, 1):
            return process.returncode
        for path in files():
            # A legacy binary output here would conceal an unsupported selected writer.
            if fmt == "json":
                json.loads(path.read_text(encoding="utf-8"))
            elif not path.read_bytes().startswith(bytes.fromhex("d9d9f7")):
                raise ValueError("expected a CBOR save: " + str(path))
            convert(host, path, path, "binary")
        return process.returncode
    except subprocess.CalledProcessError as error:
        print(error.stderr, file=sys.stderr)
        return 2


def roundtrip(args):
    files = sorted(p for p in args.corpus.rglob("*") if p.is_file() and
                   (regression.SAVE_NAME.fullmatch(p.name) or p.suffix.lower() == ".r1"))
    if not files:
        raise ValueError("corpus contains no save files")

    def check(path, source):
        types = Counter()
        original = source.read_bytes()
        with tempfile.TemporaryDirectory(prefix="stars-save-formats-") as directory:
            text = Path(directory) / "save.json"
            binary = Path(directory) / "save.bin"
            try:
                convert(args.host, source, text, "json")
                document = json.loads(text.read_text(encoding="utf-8"))
                for segment in document["segments"]:
                    types.update(record["type"] for record in segment["records"])
                convert(args.host, text, binary, "binary")
                if binary.read_bytes() != original:
                    return str(path), "JSON binary bytes differ", types
                cbor = Path(directory) / "save.cbor"
                convert(args.host, text, cbor, "cbor")
                if not cbor.read_bytes().startswith(bytes.fromhex("d9d9f7")):
                    return str(path), "missing CBOR tag", types
                convert(args.host, cbor, binary, "binary")
                if binary.read_bytes() != original:
                    return str(path), "CBOR binary bytes differ", types
            except subprocess.CalledProcessError as error:
                return str(path), error.stderr.strip(), types
        return str(path), None, types

    families = {}
    for path in files:
        families.setdefault((path.parent, path.stem.casefold()), []).append(path)

    def check_family(family):
        # Histories need companion saves, and conversion locks the entire family.
        with tempfile.TemporaryDirectory(prefix="stars-save-family-") as directory:
            staged = Path(directory)
            for path in family:
                shutil.copyfile(path, staged / path.name)
            return [check(path, staged / path.name) for path in family]

    results = []
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for family_results in pool.map(check_family, families.values()):
            results.extend(family_results)
    counts = Counter()
    for _, _, types in results:
        counts.update(types)
    failures = [{"path": path, "error": error} for path, error, _ in results if error]
    report = {"files": len(files), "passed": len(files) - len(failures),
              "record_types": dict(sorted(counts.items())), "failures": failures}
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + "\n")
    print(f"{report['passed']}/{len(files)} byte-exact round trips; {len(failures)} failures. {args.report}")
    return bool(failures)


def gameplay(args):
    wrapper = args.work.with_name(args.work.name + "-launcher")
    if args.work.exists() or wrapper.exists():
        raise ValueError("choose a fresh work directory")
    wrapper.parent.mkdir(parents=True, exist_ok=True)
    wrapper.write_text(f"#!{sys.executable}\nimport sys\n"
                       f"sys.path.insert(0, {str(Path(__file__).resolve().parent)!r})\n"
                       "from save_formats import json_launch\n"
                       f"raise SystemExit(json_launch({str(args.host.resolve())!r}, sys.argv[1:], {args.format!r}))\n")
    wrapper.chmod(0o755)
    command = [sys.executable, str(Path(__file__).with_name("regression.py"))]
    subprocess.run([*command, "prepare", "--exe", str(wrapper), "--work", str(args.work)], check=True)
    subprocess.run([*command, "run", "--cli", str(args.cli), "--work", str(args.work),
                    "--through", str(args.through)], check=True)
    subprocess.run([*command, "compare", str(args.baseline), str(args.work), "--through", str(args.through),
                    "--cli", str(args.cli), "--report", str(args.work.with_name(args.work.name + "-comparison.json"))], check=True)
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="mode", required=True)
    rt = sub.add_parser("roundtrip")
    rt.add_argument("--host", type=Path, required=True)
    rt.add_argument("--corpus", type=Path, required=True)
    rt.add_argument("--report", type=Path, required=True)
    rt.add_argument("--jobs", type=int, default=1)
    gp = sub.add_parser("regression")
    gp.add_argument("--format", choices=("json", "cbor"), default="json")
    gp.add_argument("--host", type=Path, required=True)
    gp.add_argument("--cli", type=Path, required=True)
    gp.add_argument("--work", type=Path, required=True)
    gp.add_argument("--baseline", type=Path, default=regression.ROOT / "tests/scaffold/fixtures/regression/native")
    gp.add_argument("--through", type=int, choices=regression.CHECKPOINTS, default=150)
    args = parser.parse_args()
    args.host = args.host.resolve()
    if args.mode == "roundtrip":
        if args.jobs < 1:
            parser.error("--jobs must be positive")
        return roundtrip(args)
    return gameplay(args)


if __name__ == "__main__":
    raise SystemExit(main())
