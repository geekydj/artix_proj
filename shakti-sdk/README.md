To use this SDK, one needs to have a Ubuntu 16.04 or Ubuntu 18.04. We have not verified on other platforms. The Shakti SDK user manual lists the procedure to program the shakti SoC on Digilent Arty-7 FPGA boards and use the Shakti SDK to write applications. We have also come up with a video tutorial to do the same.

List of manuals for using SHAKTI-SDK

1. [Shakti SDK User Manual](http://shakti.org.in/docs/user_manual.pdf)
2. [Shakti Boot Sequence](http://shakti.org.in/docs/boot_manual.pdf)
3. [Shakti PLIC User Manual](http://shakti.org.in/docs/plic_user_manual.pdf)


List of Interactive videos to use SHAKTI over Xilinx Arty boards

1. [Programming SHAKTI onto the FPGA boards - Part 1 video](https://www.youtube.com/watch?v=cpGy9iZIrfo)
2. [Programming SHAKTI onto the FPGA boards - Part 2 video](https://www.youtube.com/watch?v=oYEvvZ-oa1g)
3. [Steps to install SHAKTI-SDK](https://www.youtube.com/watch?v=hjftmb1Ye2A&t=6s)
4. [Steps to add a simple application to SHAKTI-SDK](https://www.youtube.com/watch?v=qEoJzhBs9uI)


* Master branch is the stable one.
* This repository has example code of many sensors integrated.
* Please read the manuals and videos completely, before starting development.

## Logging Issue 

Any issue or clarification can be raised under issues. <br/>
Before raising an issue, please check if there are any similar issues.

Please follow the below steps to create an issue.

- Go to [`Issues`](https://gitlab.com/shaktiproject/software/shakti-sdk/issues).
- After clicking on New Issue you will get an option to select a template.
- Click on choose template, list of available templates will be displayed, Select template "Bug".
- Once the template named 'Bug' is selected, the description text box is populated by the template.
- Please fill all the fields in the description textbox.

## W5500 Ethernet module on Arty A7-100T (vajra bitstream)

The original `software/examples/eth_test/*` examples **do not work** with the
`vajra-21042021.bit` bitstream. They target an AXI Ethernet-Lite MAC at
`0x00044000`, which does not exist in the FPGA design ("Could not detect phy
device"). Use the external W5500 SPI module instead.

The driver is a proper SDK BSP driver (version **1.2.1**, UDP-only):

- header: `bsp/include/w5500.h`
- source: `bsp/drivers/w5500/w5500.c`
- version notes: `bsp/drivers/w5500/VERSION`

Example applications live in `software/examples/w5500/` and build against the
BSP driver. Three git branches exist for rollback:

- `w5500-driver` (tag `v1.0-w5500`) — driver + examples + docs only
- `w5500-build-integration` (tag `v1.1-w5500-build`) — adds the examples to the
  normal SDK build
- `w5500-bsp-driver` (tag `v1.2-w5500-bsp`) — **current**: driver promoted into
  `bsp/` and versioned

Rollback example: `git checkout w5500-build-integration`
(or `git checkout v1.0-w5500` for the original state).

Build in three ways:

```bash
# 1. direct (any branch)
cd software/examples/w5500 && make

# 2. dedicated target from the examples directory
make -C software/examples w5500

# 3. the normal SDK build now also includes ./w5500
make software PROGRAM=all TARGET=vajra
```

All three compile `bsp/drivers/w5500/w5500.c` with full UDP support
(`w5500_init`, `w5500_udp_open`, `w5500_udp_send`, `w5500_udp_recv`,
`w5500_link_up`, `w5500_version`). TCP is intentionally excluded — it failed
the hardware test in the minimal driver.

### Wiring (module -> Arty A7 ChipKit header)

| Module pin | Arty pin | FPGA pin |
|---|---|---|
| `MISO` | `IO0` | V15 |
| `MOSI` | `IO1` | U16 |
| `SCK`  | `IO2` | P14 |
| `SCS`  | `IO3` | T11 |
| `RST`  | `IO4` | R12 |
| `5V`   | `5V0` | - |
| `GND`  | `GND` | - |

Do **not** use the small 2x3 `SS/SCLK/MISO/MOSI` header (not wired in the
bitstream) and do **not** use the Arty's onboard RJ45. The W5500 module's own
RJ45 is the Ethernet port.

Important details discovered during integration:
- GPIO base for this bitstream is `0x00040100` (not `0x020D0000`).
- W5500 SPI control byte: bit2 = 0 for **read**, 1 for **write**.
- `MISO` must go to `IO0`, `MOSI` to `IO1` (do not swap).

### Loading and testing

Load via OpenOCD telnet (GDB cannot reliably halt this core):

```
reset halt
load_image <path>/sensor_app.shakti 0x80000000
reg pc 0x80000000
resume
```

Serial monitor: `sudo python3 -m serial.tools.miniterm /dev/ttyUSB1 19200`
(note: opening the serial port resets the board through JP2, so open it before
loading the program).

### Network / application use

Default settings in `software/examples/w5500/sensor_app.c`:

- Board IP: `192.168.1.50`, subnet `255.255.255.0`, gateway `192.168.1.1`
- UDP port: `5000`, telemetry sent to PC `192.168.1.10:5001`

Set the PC Ethernet IP to `192.168.1.10` and test with:

```bash
echo -n "hello" | nc -u -w1 192.168.1.50 5000
```

In your own application, include `w5500.h`, call `w5500_init(mac, ip, gw, sn)`,
`w5500_udp_open(port)` and `w5500_udp_send(data, len, dest_ip, dest_port)`.
The W5500 handles TCP/IP in hardware — no FPGA MAC, no LwIP, and no
`eth_driver.c` are needed.

Limitations: static IP only (no DHCP/DNS), UDP only in this driver,
bit-banged SPI speed (suitable for telemetry, not video).

Full documentation and test results:

- `software/examples/w5500/TEST_RESULTS.adoc` — hardware test report
- `docs/CONNECTION_GUIDE.adoc` — wiring, discoveries and test procedure
- `docs/test_all.py` — automated on-hardware test runner

