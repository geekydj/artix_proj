#!/usr/bin/env python3
"""Automated on-hardware test for the W5500 examples.

For each program:
  1. open the serial port (this resets the board through JP2/DTR)
  2. reset halt, load_image to 0x80000000, set PC, resume via OpenOCD telnet
  3. capture UART output and check for an expected marker

Run with the serial monitor (miniterm) CLOSED - the port must be free.

Requirements:
    openocd running with bsp/third_party/artix7_100t/ftdi.cfg
    pip install pyserial
    sudo (the serial device is root-owned)

Usage:
    sudo python3 docs/test_all.py
    sudo BOARD_IP=192.168.1.50 HOST_IP=192.168.1.10 python3 docs/test_all.py

Environment overrides:
    PORT, BAUD, BOARD_IP, HOST_IP, BIN_DIR, OCD_HOST, OCD_PORT
"""
import os
import socket
import subprocess
import sys
import time
from pathlib import Path

try:
    import serial
except ImportError:
    sys.exit("pyserial is missing: pip install pyserial")

REPO = Path(__file__).resolve().parent.parent
BIN_DIR = Path(os.environ.get("BIN_DIR", REPO / "shakti-sdk/software/examples/w5500"))
PORT = os.environ.get("PORT", "/dev/ttyUSB1")
BAUD = int(os.environ.get("BAUD", "19200"))
BOARD_IP = os.environ.get("BOARD_IP", "192.168.1.50")
HOST_IP = os.environ.get("HOST_IP", "192.168.1.10")
OCD_HOST = os.environ.get("OCD_HOST", "127.0.0.1")
OCD_PORT = int(os.environ.get("OCD_PORT", "4444"))

# (binary, seconds to capture, expected substring, send a UDP probe first)
PROGRAMS = [
    ("w5500_udp.bin", 7, "echoed back", True),
    ("sensor_app.bin", 6, "TX telemetry", False),
]


def ensure_binaries():
    """Create .bin images from the .shakti ELFs when objcopy/make are available."""
    for name, _, _, _ in PROGRAMS:
        binary = BIN_DIR / name
        elf = BIN_DIR / (name[: -len(".bin")] + ".shakti")
        if binary.exists():
            continue
        if not elf.exists():
            sys.exit(
                f"{binary} is missing and {elf.name} has not been built.\n"
                f"Build first:  make -C {BIN_DIR}"
            )
        objcopy = os.environ.get("OBJCOPY", "riscv64-unknown-elf-objcopy")
        try:
            subprocess.run([objcopy, "-O", "binary", str(elf), str(binary)], check=True)
            print(f"created {binary.name}")
        except (FileNotFoundError, subprocess.CalledProcessError):
            sys.exit(
                f"cannot create {binary.name}: {objcopy} not found on PATH.\n"
                "Run objcopy yourself or export OBJCOPY=/path/to/riscv64-unknown-elf-objcopy"
            )


def ocd_connect():
    for _ in range(10):
        try:
            sock = socket.create_connection((OCD_HOST, OCD_PORT), timeout=2)
            sock.settimeout(0.3)
            time.sleep(0.3)
            try:
                sock.recv(4096)
            except OSError:
                pass
            return sock
        except OSError:
            time.sleep(0.5)
    sys.exit(f"OpenOCD telnet not reachable on {OCD_HOST}:{OCD_PORT}")


def ocd_cmd(sock, cmd, wait=0.5):
    sock.sendall((cmd + "\n").encode())
    time.sleep(wait)
    out = b""
    try:
        while True:
            data = sock.recv(4096)
            if not data:
                break
            out += data
    except OSError:
        pass
    return out.decode(errors="ignore")


def udp_probe(reply_timeout=2.0):
    """Send one datagram to the board and wait for the echo."""
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.bind((HOST_IP, 0))
        s.settimeout(reply_timeout)
        s.sendto(b"TEST_FROM_TEST_ALL", (BOARD_IP, 5000))
        data, peer = s.recvfrom(256)
        s.close()
        return True, f"echo from {peer[0]}:{peer[1]}: {data!r}"
    except OSError as exc:
        return False, f"{HOST_IP} unreachable or no reply ({exc})"


def run_one(ocd, name, seconds, expect, probe):
    binary = BIN_DIR / name
    print("\n" + "=" * 70)
    print(f"TEST {name}  (expect: {expect!r})")
    print("=" * 70)

    try:
        ser = serial.Serial(PORT, BAUD, timeout=0.2)
    except Exception as exc:  # permission, missing device, busy
        print(f"  cannot open {PORT}: {exc}")
        return "PORTERR", ""

    time.sleep(1.0)  # let the boot ROM settle

    ocd_cmd(ocd, "reset halt", 0.6)
    print(ocd_cmd(ocd, f"load_image {binary} 0x80000000", 0.8).strip())
    ocd_cmd(ocd, "reg pc 0x80000000", 0.3)
    ocd_cmd(ocd, "resume", 0.3)

    captured = b""
    probe_result = ""
    end = time.time() + seconds
    probed = not probe
    while time.time() < end:
        data = ser.read(4096)
        if data:
            captured += data
        # give the firmware a moment to open the socket, then probe once
        if probe and not probed and time.time() > end - seconds + 1.5:
            ok, msg = udp_probe()
            probe_result = msg
            print("  udp probe:", msg)
            probed = True

    ser.close()
    text = captured.decode(errors="ignore")
    if text.strip():
        for line in text.strip().splitlines():
            print("  |", line)
    result = "PASS" if expect in text else "FAIL"
    return result, probe_result


def main():
    ensure_binaries()
    if not Path(PORT).exists():
        sys.exit(f"serial device {PORT} not found (is the board plugged in?)")

    ocd = ocd_connect()
    results = []
    for name, seconds, expect, probe in PROGRAMS:
        result, extra = run_one(ocd, name, seconds, expect, probe)
        results.append((name, result, extra))
    ocd.close()

    print("\n" + "=" * 70)
    print("SUMMARY")
    print("=" * 70)
    failures = 0
    for name, result, extra in results:
        print(f"  {result:8} {name}" + (f"  [{extra}]" if extra else ""))
        failures += result != "PASS"
    print(f"\n{len(results) - failures}/{len(results)} passed")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
