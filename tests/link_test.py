#!/usr/bin/env python3
"""Host unit tests for the Gizmo Link transport adapter.

Exercises the transport abstraction, command sending and read-only refusal
logic with a mock transport, so no hardware is touched.
"""

import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "tools"))

import gizmo_link  # noqa: E402


class MockTransportTest(unittest.TestCase):
    def test_read_until_consumes_up_to_delimiter(self):
        transport = gizmo_link.MockTransport(b"hello gizmo> rest")
        self.assertEqual(transport.read_until(b"gizmo> "), b"hello gizmo> ")
        with self.assertRaises(TimeoutError):
            transport.read_until(b"gizmo> ")

    def test_missing_delimiter_raises_timeout(self):
        transport = gizmo_link.MockTransport(b"no prompt here")
        with self.assertRaises(TimeoutError):
            transport.read_until(b"gizmo> ")


class SendCommandTest(unittest.TestCase):
    def test_send_command_appends_cr_and_returns_response(self):
        transport = gizmo_link.MockTransport(b"Gizmo OS 0.1.0-dev\r\ngizmo> ")
        response = gizmo_link.send_command(transport, "version")
        self.assertEqual(transport.sent, [b"version\r"])
        self.assertIn("Gizmo OS 0.1.0-dev", response)


class RefusalTest(unittest.TestCase):
    def test_write_operations_are_refused(self):
        class Args:
            command_name = "put"

        self.assertEqual(gizmo_link.cmd_refuse(Args()), 2)


class OpenGizmoTest(unittest.TestCase):
    def test_missing_identity_is_refused(self):
        original = gizmo_link.gizmo_hw.collect_serial_devices
        gizmo_link.gizmo_hw.collect_serial_devices = lambda: []
        try:
            with self.assertRaises(gizmo_link.TransportError):
                gizmo_link.open_gizmo()
        finally:
            gizmo_link.gizmo_hw.collect_serial_devices = original

    def test_ambiguous_identity_is_refused(self):
        def two_devices():
            return [
                {"vendor_id": 0x2E8A, "product_id": 0x4001,
                 "serial": "278C67AA194403C6", "product": "RP6502 Console",
                 "location": "01132000", "callout": "/dev/cu.a"},
                {"vendor_id": 0x2E8A, "product_id": 0x4001,
                 "serial": "278C67AA194403C6", "product": "RP6502 Console",
                 "location": "01132000", "callout": "/dev/cu.b"},
            ]

        original = gizmo_link.gizmo_hw.collect_serial_devices
        gizmo_link.gizmo_hw.collect_serial_devices = two_devices
        try:
            with self.assertRaises(gizmo_link.TransportError):
                gizmo_link.open_gizmo()
        finally:
            gizmo_link.gizmo_hw.collect_serial_devices = original


if __name__ == "__main__":
    unittest.main(verbosity=2)
