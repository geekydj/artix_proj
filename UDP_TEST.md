# UDP Test — W5500 Echo (Arty A7-100T)

**Date:** 2026-12-01
**Board:** Arty A7-100T + W5500 (HR911105A), Shakti Vajra
**Board IP:** 192.168.1.50  |  **UDP port:** 5000  |  **Host:** 192.168.1.10

## Test command

```bash
python3 -c '
import socket
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.settimeout(4)
try:
    s.sendto(b"TEST_FROM_PC", ("192.168.1.50", 5000))
    data, addr = s.recvfrom(100)
    print(f"UDP OK: Got echo from {addr}: {data}")
    s.close()
    raise SystemExit(0)
except socket.timeout:
    print("UDP FAIL: No response")
    raise SystemExit(1)
'
```

## Result

✅ **PASS — UDP echo round-trip confirmed**

```
UDP OK: Got echo from ('192.168.1.50', 5000): b'TEST_FROM_PC'
```

The W5500 hardware UDP stack echoes back the datagram sent to port 5000,
confirming the SPI→MAC→W5500 path is functional after FPGA reprogramming and
loading of the `w5500_udp` example.

## Details

- Board core was running the `w5500_udp` example (loaded via OpenOCD + GDB).
- FPGA had been re-programmed via `scripts/program_fpga.tcl` after bitstream loss.
- Board was running normally (not halted) at time of test.
- Host interface: `eno1` with `inet 192.168.1.10/24`.

## Next steps

- Run `docs/test_all.py` for the full automated suite.
- Test repeated packets / different payload sizes.
