# Program the Vajra bitstream onto the Arty A7-100T over JTAG.
#
# The bitstream is volatile: a power cycle, or a USB re-enumeration (unplug /
# replug, hub reset), clears the FPGA. OpenOCD then still finds the Xilinx
# IDCODE (0x13631093) but fails with:
#
#   Error: Unsupported DTM version 14. (dtmcontrol=0xe)
#   Warn : target riscv.cpu.0 examination failed
#
# That is not an OpenOCD bug and not a code bug - reprogram the FPGA.
#
# Usage (from the repository root, or pass an absolute path):
#   vivado -mode batch -source scripts/program_fpga.tcl
#   vivado -mode batch -source scripts/program_fpga.tcl -tclargs /path/to/other.bit
#
# Verified with Vivado 2018.3. This uses the 2018.x hw manager API
# (open_hw / close_hw). On Vivado 2020.1+ replace them with
# open_hw_manager / close_hw_manager.
#
# If Vivado leaves hw_server running and OpenOCD cannot claim the FTDI
# interface, stop it with:  pkill -f hw_server

set bitfile "cores/vajra-21042021.bit"
if {$argc > 0} {
    set bitfile [lindex $argv 0]
}
if {![file exists $bitfile]} {
    error "Bitstream not found: $bitfile (run from the repository root or pass an absolute path)"
}
set bitfile [file normalize $bitfile]

open_hw
connect_hw_server

set targets [get_hw_targets]
if {[llength $targets] == 0} {
    error "No JTAG target found - is the Arty PROG/UART USB cable connected and the board powered?"
}
open_hw_target [lindex $targets 0]

set dev [lindex [get_hw_devices xc7a100t*] 0]
if {$dev eq ""} {
    error "No xc7a100t device found on the JTAG chain"
}
current_hw_device $dev
refresh_hw_device -update_hw_probes false $dev

set_property PROGRAM.FILE $bitfile $dev
program_hw_devices $dev
refresh_hw_device $dev

puts "PROGRAMMED: $bitfile"

close_hw_target
disconnect_hw_server
close_hw
