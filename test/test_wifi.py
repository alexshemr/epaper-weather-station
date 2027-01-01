import unittest
from provision import packet

class TestPacket(unittest.TestCase):
    def test_padding(self):
        frame = packet({"wifi_ssid": "test", "wifi_password": "demo1234", "wifi_ap_password": "unused"})
        self.assertEqual(frame, b"test".ljust(33,b"\0")+b"demo1234".ljust(64,b"\0"))

    def test_invalid(self):
        for name in ("", "я"*17, "bad\0name"):
            with self.assertRaises(ValueError):
                packet({"wifi_ssid":name,"wifi_password":"demo1234"})
