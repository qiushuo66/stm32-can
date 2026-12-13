"""Check the STM32 external CAN demo through a candleLight CANable.

Run from the project root: python tools/canable_smoke_test.py
Requires gs_usb, pyusb and libusb-package. Reuses the local dependency cache
when present. Does not open the CH340 serial port or flash either device.
"""

import argparse
from pathlib import Path
import sys
import time


ROOT = Path(__file__).resolve().parents[1]
HEARTBEAT = bytes.fromhex("11 22 33 44 55 66 77 88")
PAYLOAD = bytes.fromhex("01 23 45 67 89 AB CD EF")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--seconds", type=int, default=10,
                        help="maximum wait, 1..60 seconds (default: 10)")
    args = parser.parse_args()
    if not 1 <= args.seconds <= 60:
        parser.error("--seconds must be between 1 and 60")

    cache = ROOT / "tests" / "build" / "can-deps"
    if cache.is_dir():
        sys.path.insert(0, str(cache))

    try:
        import libusb_package
        import usb.backend.libusb1
        import usb.core
        import usb.util
        from gs_usb.gs_usb import GsUsb
        from gs_usb.gs_usb_frame import GsUsbFrame, GS_USB_NONE_ECHO_ID
    except ImportError as error:
        print(f"DEPENDENCY ERROR: {error}")
        print("Install: python -m pip install gs_usb pyusb libusb-package")
        return 2

    device = None
    try:
        backend = usb.backend.libusb1.get_backend(
            find_library=libusb_package.find_library)
        if backend is None:
            print("USB ERROR: libusb backend unavailable")
            return 2
        devices = GsUsb.scan()
        if len(devices) != 1:
            print(f"USB ERROR: expected one CANable, found {len(devices)}")
            return 2
        device = devices[0]
        print(f"DEVICE: {device}", flush=True)
        device.stop()
        if not device.set_bitrate(125000):
            print("USB ERROR: device does not support the requested timing")
            return 2
        device.start()
        print("CAN START: normal mode, 125000 bit/s", flush=True)

        deadline = time.monotonic() + args.seconds
        next_send = time.monotonic()
        heartbeat_ok = False
        reply_ok = False
        request_sent = False
        error_frames = 0
        while time.monotonic() < deadline:
            now = time.monotonic()
            if now >= next_send and not reply_ok:
                device.send(GsUsbFrame(can_id=0x321, data=PAYLOAD))
                request_sent = True
                print("TX REQUEST: 321 [8] 01 23 45 67 89 AB CD EF",
                      flush=True)
                next_send = now + 1.0

            frame = GsUsbFrame()
            if not device.read(frame, 100):
                continue
            # USB transmit echoes are confirmations from the adapter, not
            # STM32 replies. Only actual bus RX frames count as proof.
            if frame.echo_id != GS_USB_NONE_ECHO_ID:
                continue
            if frame.is_error_frame:
                error_frames += 1
                if error_frames <= 3:
                    print(f"CAN ERROR: flags=0x{frame.can_id:08X} "
                          f"DATA={bytes(frame.data[:frame.can_dlc]).hex(' ')}",
                          flush=True)
                continue
            print(f"RX BUS: {frame}", flush=True)
            if (frame.is_extended_id or frame.is_remote_frame or
                    frame.can_dlc != 8):
                continue
            data = bytes(frame.data[:frame.can_dlc])
            if frame.arbitration_id == 0x123 and data == HEARTBEAT:
                heartbeat_ok = True
            if (request_sent and frame.arbitration_id == 0x322 and
                    data == PAYLOAD):
                reply_ok = True
            if heartbeat_ok and reply_ok:
                print(f"PASS: heartbeat and matching 0x322 only; error_frames={error_frames}")
                return 0

        print(f"NOT VERIFIED: heartbeat={heartbeat_ok}, reply={reply_ok}, "
              f"error_frames={error_frames}")
        print("Check STM32 normal-mode firmware, 125 kbit/s, power, H/L/G,")
        print("and the two 120-ohm terminations. This is not a wiring diagnosis.")
        return 1
    except (usb.core.USBError, OSError, ValueError) as error:
        print(f"USB ERROR: {error}")
        return 2
    finally:
        if device is not None:
            device.stop()
            usb.util.dispose_resources(device.gs_usb)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        print("Stopped by user")
        sys.exit(130)
