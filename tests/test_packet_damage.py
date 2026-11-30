"""Exercise the player-facing CLI, including outcomes checked against MoveThings."""

from pathlib import Path
import os
import subprocess
import sys
import unittest


SCRIPT = Path(__file__).resolve().parents[1] / "tools" / "packet_damage.py"


def run(*args, inputs=None):
    return subprocess.run([sys.executable, str(SCRIPT), *args], input=inputs,
                          capture_output=True, text=True)


class PacketDamageTest(unittest.TestCase):
    def shot(self, args):
        result = run(*args.split())
        self.assertEqual(result.returncode, 0, result.stderr)
        return result.stdout

    def test_partial_capture_and_laser_batteries(self):
        args = "--drivers 7 7 --warp 9 --distance 100 --loads 10 --population 250000 --defenses 20 --defense-type laser"
        report = self.shot(args + " --target-drivers 7")
        for expected in ("880 kT arriving", "570 kT added", "Survivors: 223,000", "Defenses destroyed: 5 of 20"):
            self.assertIn(expected, report)
        self.assertIn("Survivors: 235,800", self.shot(args + " --target-drivers 7 7"))

    def test_full_catch_and_alternate_reality(self):
        args = "--drivers 7 --mass 1000 --distance 20 --population 250000"
        self.assertIn("1,000 kT added", self.shot(args + " --target-drivers 7"))
        report = self.shot(args + " --target ar")
        self.assertIn("Survivors: 250,000", report)
        self.assertIn("111 kT added", report)

    def test_overcrowded_colony_impact_matches_move_things(self):
        report = self.shot("--drivers 10 --warp 12 --distance 4 --mass 25000 25000 0 --population 5000000")
        self.assertIn("Colonists killed: 5,000,000 of 5,000,000", report)
        self.assertIn("Survivors: 0", report)

    def test_offset_rounding_at_arrival_boundary(self):
        args = "--drivers 7 --warp 8 --mass 1000 --population 250000"
        self.assertIn("1 turn after launch, 855 kT", self.shot(args + " --offset -14 96"))
        self.assertIn("2 turns after launch, 845 kT", self.shot(args + " --distance 97.015"))

    def test_mixed_packet_physics_and_it_catcher(self):
        report = self.shot("--drivers 7 --warp 9 --loads 3 --mixed --sender pp --target it --target-drivers 7 "
                           "--offset 51 -100 --population 250000 --defenses 20 --defense-type laser")
        for expected in ("225 kT at warp 9", "189 kT arriving", "69 kT added", "Survivors: 239,800", "terraform"):
            self.assertIn(expected, report)
        report = self.shot("--drivers 13 --loads 1 --distance 20 --population 10000")
        self.assertIn("70 kT at warp 13", report)
        self.assertIn("Using Packet Physics", report)

    def test_it_minimum_decay_and_disintegration(self):
        args = "--drivers 7 --sender it --loads 1 --mixed --population 20000"
        self.assertIn("30 kT arriving", self.shot(args + " --offset 80 65"))
        self.assertIn("disintegrates", self.shot(args + " --distance 250"))

    def test_staffing_habitability_and_defense_loss(self):
        args = "--drivers 7 --mass 10 --distance 20 --population 10000"
        self.assertIn("0 or 1 (10% chance", self.shot(args + " --defenses 1"))
        self.assertIn("4 of 50 operational", self.shot(args + " --defenses 50"))
        self.assertIn("10 of 50 operational", self.shot(args.replace("10000", "250000") + " --defenses 50 --hab -10"))
        self.assertIn("Colony wiped out", self.shot(args.replace("--mass 10", "--mass 1000")))

    def test_guided_entry_and_invalid_speed(self):
        result = run(inputs="7 7\n\n9\n7\n\n100\n1000\n250,000\n20\nlaser\n\n")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("Survivors: 223,000", result.stdout)
        result = run("--drivers", "7", "--warp", "11", "--mass", "100", "--distance", "10", "--population", "0")
        self.assertEqual(result.returncode, 2)
        self.assertIn("warp 5 through 10", result.stderr)

    def test_launch_obeys_queue_and_driver_limits(self):
        args = ["--drivers", "5", "--warp", "5", "--mixed", "--distance", "1", "--population", "500000"]
        maximum = run(*args, "--sender", "pp", "--loads", "1020")
        self.assertEqual(maximum.returncode, 0, maximum.stderr)
        self.assertIn("76,500 kT at warp 5", maximum.stdout)
        overflow = run(*args, "--sender", "pp", "--loads", "1021")
        self.assertNotEqual(overflow.returncode, 0)
        self.assertIn("1-1020 production loads", overflow.stderr)
        for sender in ("standard", "it"):
            forbidden = run(*args, "--sender", sender, "--loads", "1")
            self.assertNotEqual(forbidden.returncode, 0)
            self.assertIn("require Packet Physics", forbidden.stderr)

    def test_wipeout_mass_and_whole_load_minima(self):
        args = "--drivers 7 7 --distance 100 --target-drivers 7 --population 250000 --defenses 20 --defense-type laser"
        report = self.shot(args + " --wipeout")
        self.assertIn("67 single-mineral loads (6,700 kT) at warp 10", report)
        self.assertIn("6,660 kT equal-mixed at warp 10", report)
        self.assertIn("Survivors: 0.", report)
        for payload, survivors in [("--loads 66", "2,500"), ("--mass 2220 2220 2220", "0"),
                                   ("--mass 2219 2219 2219", "300")]:
            self.assertIn(f"Survivors: {survivors}.", self.shot(f"{args} --warp 10 {payload}"))
        self.assertIn("77 equal-mixed loads (9,240 kT) at warp 9", self.shot(args + " --wipeout --warp 9"))

    def test_wipeout_range_and_small_colony(self):
        args = "--drivers 7 --population 5000 --distance 10 --warp 7"
        self.assertIn("164 kT single-mineral", self.shot(args + " --wipeout"))
        self.assertIn("Survivors: 100.", self.shot(args + " --mass 163"))
        self.assertIn("3,300 kT) at warp 7", self.shot("--wipeout --drivers 7 --distance 2000 --population 500000"))

    def test_wipeout_traits_and_production_limits(self):
        args = "--wipeout --drivers 7 --distance 10 --population 250000"
        self.assertIn("fully catches", self.shot(args + " --target-drivers 10"))
        self.assertIn("Alternate Reality", self.shot(args + " --target ar"))
        self.assertIn("No packet needed", self.shot(args.replace("250000", "0")))
        self.assertIn("No wipeout possible", self.shot(args + " --warp 7 --defenses 100 --defense-type neutron"))
        self.assertIn("exceeds what one production queue entry can launch", self.shot(
            args.replace("--drivers 7", "--drivers 5") + " --warp 5 --defenses 66 --defense-type neutron --mixed"))
        report = self.shot("--wipeout --mixed --drivers 7 --warp 10 --sender pp --target it --target-drivers 10 "
                           "--offset -10 6 --population 16700 --defenses 60 --defense-type laser")
        self.assertIn("9 equal-mixed loads (675 kT)", report)

    def test_guided_wipeout(self):
        inputs = "7 7\n\n\n7\n\n100\n250,000\n20\nlaser\n\n"
        result = run("--wipeout", inputs=inputs)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("67 single-mineral loads (6,700 kT) at warp 10", result.stdout)
        redirected = subprocess.run([sys.executable, str(SCRIPT), "--wipeout"], input=inputs,
                                    capture_output=True, encoding="cp932",
                                    env={**os.environ, "PYTHONIOENCODING": "cp932"})
        self.assertEqual(redirected.returncode, 0, redirected.stderr)
        self.assertIn("67 single-mineral loads (6,700 kT) at warp 10", redirected.stdout)


if __name__ == "__main__":
    unittest.main()
