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
| `shakti-sdk/bsp/include/w5500.h` | W5500 driver API, version 1.2.1 (UDP) |
| `shakti-sdk/bsp/drivers/w5500/` | W5500 driver implementation + `VERSION` notes |
| `shakti-sdk/software/examples/w5500/` | `sensor_app` and `w5500_udp` UDP echo examples |
| `docs/CONNECTION_GUIDE.adoc` | Wiring, bring-up discoveries, test procedure |
| `docs/DEBUG_AND_PROGRAM.adoc` | FPGA reprogramming, GDB/OpenOCD workflow, debug limitations |
| `scripts/program_fpga.tcl` | Reprogram the FPGA over JTAG (Vivado 2018.3) |
| `docs/test_all.py` | Automated on-hardware test runner |
| `docs/GITLAB_MIRROR.adoc` | How the GitLab mirror is set up |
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

## Prerequisites

You need these on the host that builds and flashes the board. Everything except
the toolchain is a normal Linux package.

[cols="1,1,3"]
|===
|Requirement |Version tested |Why / notes

|Linux host |Ubuntu 24.04 |Makefiles are GNU make; flashing is POSIX
|`riscv64-unknown-elf-gcc` |from shakti-tools |Cross-compiler for RV64IMAC
|`elf2hex` |from shakti-tools |Required by `software/examples/Makefile` for the
`deploy`/flash image; a plain riscv-gnu-toolchain does *not* provide it
|`openocd` |0.12.0 |Needs the FTDI config in
`bsp/third_party/artix7_100t/ftdi.cfg`. Both the system 0.12.0 package and
the 0.10.0+dev build in shakti-tools work
|`python3` + `pyserial` |3.8+ |Serial console and `docs/test_all.py`
|`git` |2.29+ |SHA-1 repo; 2.29 is the floor for modern clone behaviour
|===

Both `riscv64-unknown-elf-gcc` and `elf2hex` come from **shakti-tools**, so install
it as a unit:

```bash
git clone https://gitlab.com/shaktiproject/software/shakti-tools.git
cd shakti-tools && git submodule update --init --recursive
export PATH=$PWD/bin:$PATH
```

`/dev/ttyUSB1` is root-owned, so the serial console and the flash scripts need
`sudo`.

Vivado is **only** needed if you intend to rebuild the bitstream from RTL. For
everything else, `cores/vajra-21042021.bit` is enough.

## Pointing the build at the toolchain

The makefiles expect `riscv64-unknown-elf-*` on `PATH`. The W5500 example also
accepts an explicit location, which is useful when shakti-tools is not checked
out next to the SDK:

```bash
make -C software/examples/w5500 TOOLS=/path/to/shakti-tools/riscv64/bin
```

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

Two options. GDB works on this core (it halts, loads, sets breakpoints and
steps), but it needs the **system** `gdb`: the `riscv64-unknown-elf-gdb` shipped
in shakti-tools is linked against `libncursesw.so.5`, which current
distributions no longer provide.

GDB:

```bash
cd shakti-sdk
# terminal 1
openocd -f bsp/third_party/artix7_100t/ftdi.cfg
# terminal 2
gdb
```

```
(gdb) set architecture riscv:rv64
(gdb) target extended-remote :3333
(gdb) file software/examples/w5500/w5500_udp.shakti
(gdb) monitor halt
(gdb) load
(gdb) continue
```

Source-level stepping (`next`, `break file.c:line`) needs debug info, so build
with `DEBUG=DEBUG`:

```bash
make software PROGRAM=hello TARGET=vajra DEBUG=DEBUG
```

OpenOCD telnet (no GDB, no debug info):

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

> If OpenOCD reports `Unsupported DTM version 14` the FPGA has lost its
> bitstream (a power cycle or USB replug clears it). Reprogram it with
> `vivado -mode batch -source scripts/program_fpga.tcl`. See
> `docs/DEBUG_AND_PROGRAM.adoc`.

Serial console: `/dev/ttyUSB1`, **19200 8N1** (`sudo python3 -m serial.tools.miniterm /dev/ttyUSB1 19200`).

> Opening the serial port toggles JP2 (FTDI DTR → CK_RST) and **resets the board**.
> Open miniterm *before* loading the image, then never close it during a test.

### Automated test

`docs/test_all.py` does the whole sequence for you — opens the port, loads each
image through OpenOCD, probes UDP and checks the console output:

```bash
sudo python3 docs/test_all.py
```

It expects OpenOCD already running, the board on `/dev/ttyUSB1`, and the PC on
`192.168.1.10`. `BOARD_IP`, `HOST_IP`, `PORT` and `BIN_DIR` are environment
overrides.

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
