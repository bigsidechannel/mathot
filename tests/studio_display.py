"""Mutter beklemesini grafik sunucusu olmadan denetle."""
from pathlib import Path
import runpy
import unittest
from unittest.mock import Mock, patch

script = Path(__file__).resolve().parents[1] / "scripts/studyo-olcek.py"
wait_for_display = runpy.run_path(script)["wait_for_display"]


class DisplayTest(unittest.TestCase):
    def setUp(self):
        self.process = Mock()
        self.process.poll.return_value = None
        self.socket = Mock()
        self.socket.is_socket.return_value = True

    def test_service_after_socket(self):
        self.socket.is_socket.side_effect = [False, True, True]
        owns_name = Mock(side_effect=[False, True])
        with patch("time.sleep") as sleep:
            wait_for_display(self.process, self.socket, owns_name)
        self.assertEqual(owns_name.call_count, 2)
        self.assertEqual(sleep.call_count, 2)

    def test_missing_service_or_socket(self):
        for ready, message in [(False, "Wayland"), (True, "DisplayConfig")]:
            self.socket.is_socket.return_value = ready
            with self.assertRaisesRegex(TimeoutError, message):
                wait_for_display(self.process, self.socket, lambda: False, timeout=0)

    def test_process_stopped(self):
        self.process.poll.return_value = 7
        with self.assertRaisesRegex(RuntimeError, "çıkış kodu 7"):
            wait_for_display(self.process, self.socket, lambda: True)


if __name__ == "__main__":
    unittest.main()
