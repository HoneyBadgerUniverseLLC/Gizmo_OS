#!/usr/bin/env python3
"""Host unit tests for the Gizmo hardware identity safeguards.

Exercises the matching and refusal logic without touching any real device,
so the safeguards can be verified in CI and on machines without hardware.
"""

import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "tools"))

import gizmo_hw  # noqa: E402


def device(vendor_id=0x2E8A, product_id=0x4001,
           serial="278C67AA194403C6", callout="/dev/cu.usbmodem113201"):
    return {
        "vendor_id": vendor_id,
        "product_id": product_id,
        "serial": serial,
        "product": "RP6502 Console",
        "location": "01132000",
        "callout": callout,
    }


class MatchesGizmoTest(unittest.TestCase):
    def test_exact_match(self):
        self.assertTrue(gizmo_hw.matches_gizmo(device()))

    def test_wrong_vendor(self):
        self.assertFalse(gizmo_hw.matches_gizmo(device(vendor_id=0x1A86)))

    def test_wrong_product(self):
        self.assertFalse(gizmo_hw.matches_gizmo(device(product_id=0x7523)))

    def test_wrong_serial(self):
        self.assertFalse(gizmo_hw.matches_gizmo(device(serial="0000000000000000")))

    def test_missing_serial(self):
        self.assertFalse(gizmo_hw.matches_gizmo(device(serial=None)))

    def test_serial_case_insensitive(self):
        self.assertTrue(gizmo_hw.matches_gizmo(
            device(serial="278c67aa194403c6")))

    def test_picocalc_never_matches(self):
        self.assertFalse(gizmo_hw.matches_gizmo(
            device(vendor_id=0x1A86, product_id=0x7523,
                   serial=None, callout="/dev/cu.usbserial-11220")))


class ResolveGizmoTest(unittest.TestCase):
    def test_unique_match_resolves(self):
        ok, _msg, path = gizmo_hw.resolve_gizmo([device()])
        self.assertTrue(ok)
        self.assertEqual(path, "/dev/cu.usbmodem113201")

    def test_no_match_refused(self):
        ok, msg, path = gizmo_hw.resolve_gizmo([])
        self.assertFalse(ok)
        self.assertIsNone(path)
        self.assertIn("Refusing", msg)

    def test_ambiguous_refused(self):
        ok, msg, path = gizmo_hw.resolve_gizmo(
            [device(callout="/dev/cu.a"), device(callout="/dev/cu.b")])
        self.assertFalse(ok)
        self.assertIsNone(path)
        self.assertIn("Ambiguous", msg)

    def test_unrelated_device_not_selected(self):
        ok, msg, path = gizmo_hw.resolve_gizmo(
            [device(vendor_id=0x1A86, product_id=0x7523,
                    serial=None, callout="/dev/cu.usbserial-11220")])
        self.assertFalse(ok)
        self.assertIn("Refusing", msg)


if __name__ == "__main__":
    unittest.main(verbosity=2)
