"""Provision a single ESP32-S3 over its physical USB connection."""
import sys
import time
import serial
import yaml
from serial.tools import list_ports


def packet(settings):
    def field(name, minimum, limit):
        raw = settings[name].encode("utf-8")
        if not minimum <= len(raw) <= limit or b"\0" in raw:
            raise ValueError(name)
        return raw.ljust(limit+1,b"\0")
    return field("wifi_ssid",1,32) + field("wifi_password",8,63)


def provision(path, device):
    port = next(p.device for p in list_ports.comports()
                if (p.vid,p.pid,p.serial_number)==(0x303A,0x1001,device))
    with open(path, encoding="utf-8-sig") as src:
        payload = packet(yaml.safe_load(src))
    with serial.Serial(port,115200,timeout=.4,write_timeout=2) as usb:
        time.sleep(.5)
        usb.reset_input_buffer()
        usb.write(b"W")
        deadline = time.monotonic()+5
        while time.monotonic()<deadline:
            if usb.readline().strip() in (b"EPAPER WIFI READY 97", b"AIRDESK WIFI READY 97"):
                break
        else:
            raise TimeoutError("no handshake")
        usb.write(payload)
        usb.flush()
        deadline = time.monotonic()+40
        while time.monotonic()<deadline:
            line = usb.readline()
            if b"USB WiFi accepted" in line:
                print("WiFi provisioning accepted",flush=True)
            if b"WiFi connected:" in line or b"WiFi OK" in line:
                print("WiFi connected")
                return
        raise TimeoutError("connection")


if __name__=="__main__":
    try:
        provision(*sys.argv[1:])
    except Exception as exc:
        sys.exit("WiFi setup failed: "+type(exc).__name__)
