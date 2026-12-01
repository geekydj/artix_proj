# W5500 driver example for Shakti Vajra (Artix A7-100T)
# New files only - does not modify any existing SDK file.
#
# Build:  make          (builds both sensor_app.shakti and w5500_udp.shakti)
# Clean:  make clean

SDK   := $(abspath ../../..)
TOOLS := $(abspath ../../../../shakti-tools/riscv64/bin)

CC := $(TOOLS)/riscv64-unknown-elf-gcc

CFLAGS := -march=rv64imac -mabi=lp64 -mcmodel=medany -static \
          -std=gnu99 -O2 -fno-builtin -fno-builtin-printf \
          -I$(SDK)/bsp/include -I$(SDK)/bsp/third_party/vajra

LDFLAGS := -march=rv64imac -mabi=lp64 -mcmodel=medany \
           -T $(SDK)/bsp/third_party/vajra/link.ld -nostartfiles -static \
           -Wl,-u,_start

LIB := $(SDK)/software/examples/gen_lib/libshakti64.a

TARGETS := sensor_app.shakti w5500_udp.shakti

.PHONY: all clean

all: $(TARGETS)

# The driver now lives in the SDK BSP (bsp/include/w5500.h + bsp/drivers/w5500/w5500.c)
w5500.o: $(SDK)/bsp/drivers/w5500/w5500.c $(SDK)/bsp/include/w5500.h
	$(CC) $(CFLAGS) -c $< -o $@

sensor_app.o: sensor_app.c $(SDK)/bsp/include/w5500.h
	$(CC) $(CFLAGS) -c $< -o $@

w5500_udp.o: w5500_udp.c $(SDK)/bsp/include/w5500.h
	$(CC) $(CFLAGS) -c $< -o $@

sensor_app.shakti: sensor_app.o w5500.o
	$(CC) $(LDFLAGS) sensor_app.o w5500.o $(LIB) -o $@ -lgcc

w5500_udp.shakti: w5500_udp.o
	$(CC) $(LDFLAGS) $< $(LIB) -o $@ -lgcc

clean:
	rm -f *.o *.shakti *.bin
