# artix_proj — Shakti Vajra SoC on Arty A7-100T + W5500 Ethernet

Source-only snapshot of the borewell monitoring/control project:

- **SoC:** Shakti *Vajra* (C-class, RV64IMAC) running from a prebuilt bitstream
- **Board:** Digilent Arty A7-100T
- **Ethernet:** external **W5500** SPI module + HR911105A jack (UDP telemetry)

The FPGA design (`vajra-21042021.bit`) has **no AXI Ethernet MAC**, so the
on-board RJ45 can never work with this bitstream. The SDK's `software/examples/eth_test`
fails with *"Could not detect phy device"* for that reason. Ethernet is therefore
provided by the external W5500 over SPI, which needs no FPGA rebuild.

## Repository layout

| Path | Contents |
|---|---|
| `shakti-sdk/` | Shakti SDK: BSP, drivers, examples, linker scripts (see its own `README.md`) |
| `shakti-sdk/bsp/include/w5500.h` | W5500 driver API, version 1.2.0 (UDP) |
| `shakti-sdk/bsp/drivers/w5500/` | W5500 driver implementation + `VERSION` notes |
| `shakti-sdk/software/examples/w5500/` | `sensor_app` and `w5500_udp` UDP echo examples |
| `vivado-boards/` | Digilent board definition files used by Vivado |
| `cores/` | Prebuilt bitstream: `vajra-21042021.bit` and `.mcs` |

## What is NOT in this repo

Deliberately excluded to keep the repo small:

- **Vivado 2018.3 installation** (~67 GB) — install separately; `vivado-boards/` is
  the board-file part you would otherwise have to fetch.
- **Prebuilt RISC-V toolchain** (`tools/shakti-tools`, ~2.7 GB of `riscv32/`,
  `riscv64/`, `bin/` binaries). Get it from
  <https://gitlab.com/shaktiproject/software/shakti-tools>.
- Build artifacts (`*.o`, `*.shakti`, `*.bin`) — regenerate with `make`.
- The upstream `.git` history of `shakti-sdk` and `vivado-boards` (they are separate
  repos; this snapshot is a single tree).

## Toolchain

```bash
git clone https://gitlab.com/shaktiproject/software/shakti-tools.git
cd shakti-tools && git submodule update --init --recursive
# add to PATH:
export PATH=$PWD/bin:$PATH
export RISCV=$PWD
```

The makefiles expect `riscv64-unknown-elf-*` on `PATH`. If the toolchain lives
elsewhere, point the SDK at it (the examples makefiles use the path in
`software/examples/Makefile`).

## Build

```bash
cd shakti-sdk

# W5500 UDP echo example (recommended target)
# If the toolchain is not at ../shakti-tools, point at it explicitly:
#   make -C software/examples/w5500 TOOLS=/path/to/shakti-tools/riscv64/bin
make -C software/examples w5500

# or, from inside the example folder
cd software/examples/w5500 && make

# full SDK example build (now also includes ./w5500)
make software PROGRAM=all TARGET=vajra
```

Artifacts produced in `software/examples/w5500/`:

- `w5500_udp.shakti` — UDP echo server (test tool)
- `sensor_app.shakti` — periodic sensor telemetry sender

Convert to a raw image for the loader:

```bash
riscv64-unknown-elf-objcopy -O binary \
  software/examples/w5500/w5500_udp.shakti \
  software/examples/w5500/w5500_udp.bin
```

## Load and run

GDB cannot reliably halt this core (Debug Module version 0), so use OpenOCD's
telnet console:

```bash
openocd -f bsp/third_party/artix7_100t/ftdi.cfg &
telnet localhost 4444
```

```
reset halt
load_image /abs/path/w5500_udp.bin 0x80000000
reg pc 0x80000000
resume
```

Serial console: `/dev/ttyUSB1`, **19200 8N1** (`sudo python3 -m serial.tools.miniterm /dev/ttyUSB1 19200`).

> Opening the serial port toggles JP2 (FTDI DTR → CK_RST) and **resets the board**.
> Open miniterm *before* loading the image, then never close it during a test.

## W5500 wiring (module → Arty A7 ChipKit header)

| Module pin | Arty pin | FPGA pin |
|---|---|---|
| `MISO` | `IO0`  | V15 |
| `MOSI` | `IO1`  | U16 |
| `SCK`  | `IO2`  | P14 |
| `SCS`  | `IO3`  | T11 |
| `RST`  | `IO4`  | R12 |
| `5V`   | `5V0`  | —   |
| `GND`  | `GND`  | —   |

Do **not** use the small 2x3 `SS/SCLK/MISO/MOSI` header — that is the XADC analog
header, not SPI.

Driver facts that matter if you port it elsewhere:

- SPI mode 0, software bit-banged on the GPIO block at **`0x00040100`** (dir `+0x00`, data `+0x08`)
- W5500 control byte: bit 2 = `0` for read, `1` for write
- SPI clock divided from the 50 MHz system clock

## Network configuration (defaults in the examples)

| Setting | Value |
|---|---|
| Board IP | `192.168.1.50` |
| Board MAC | `00:08:DC:11:22:33` |
| UDP port | `5000` |
| Subnet | `255.255.255.0` |
| Gateway | `192.168.1.1` |
| Host PC | `192.168.1.10` on `eno1` |

Host-side test:

```bash
sudo ip addr add 192.168.1.10/24 dev eno1
sudo ip link set eno1 up
python3 -c 'import socket; s=socket.socket(socket.AF_INET,socket.SOCK_DGRAM); s.bind(("192.168.1.10",0)); s.settimeout(3); s.sendto(b"HELLO",("192.168.1.50",5000)); print(s.recvfrom(100))'
```

Expected board console output:

```
VERSIONR = 0x4
socket status = 0x22 (expect 0x22)
Link UP!
RX 5 bytes from 192.168.1.10:... : "HELLO"
  echoed back (packet 1)
```

To make the host address persistent, use `nmcli` on the `eno1` profile
(`ipv4.method manual`, `ipv4.addresses 192.168.1.10/24`, `ipv4.gateway ""`).

## Status and limitations

| Item | Status |
|---|---|
| W5500 register access (VERSIONR `0x4`, PHYCFGR `0xba`) | ✅ verified |
| UDP open/send/receive/echo | ✅ verified on hardware (10/10 automated tests) |
| TCP | ❌ minimal driver cannot complete a transfer (socket drops to `SR=0x0` after `SENDOK`); would require porting the full WIZnet ioLibrary |
| On-board RJ45 | ❌ no MAC in the bitstream |

Design guidance for the borewell project:

- **E-stop, limit switches and motor interlocks must be hardwired.** UDP is for
  telemetry and non-critical commands only.
- Cat5e/Cat6 copper is limited to 100 m; deeper borewells need fibre plus media
  converters.
- Video/audio belongs on a separate wired link (analog CVBS borewell camera kit or
  fibre), not through the W5500.

## Upstream provenance

`shakti-sdk/` is a snapshot of the Shakti SDK at branch `w5500-echo-fix`
(tags `v1.0-w5500`, `v1.1-w5500-build`, `v1.2-w5500-bsp`, `v1.2.1-udp-echo`),
based on `https://gitlab.com/shaktiproject/software/shakti-sdk`.
`vivado-boards/` is a snapshot of `https://github.com/Digilent/vivado-boards`.

## License

See `LICENSE`. `shakti-sdk/` and `vivado-boards/` retain their upstream licenses.

## Mirroring to GitLab

GitHub is the single source of truth. `.github/workflows/mirror-to-gitlab.yml`
force-mirrors every branch and tag to GitLab on each push, giving a complete
off-site backup and a GitLab copy for collaborators who prefer it.

Setup (one GitLab deploy key + one GitHub secret) is documented in
`docs/GITLAB_MIRROR.adoc`. Do not push to the GitLab copy by hand — the next
mirror run overwrites it.
