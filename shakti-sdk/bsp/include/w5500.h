/*
 * w5500.h - Reusable W5500 driver for Shakti Vajra (Artix A7-100T)
 *
 * Uses bit-banged SPI on GPIO 0..3 (ChipKit IO0..IO3).
 * GPIO base is 0x00040100 in this bitstream.
 *
 * The W5500 contains its own TCP/IP stack; no FPGA Ethernet MAC or
 * SDK eth_driver is required.
 */
#ifndef W5500_H
#define W5500_H

#include <stdint.h>

/* Driver version (UDP-only build; TCP excluded because it failed hardware test) */
#define W5500_DRIVER_VERSION "1.2.1"

/* ---------- Hardware wiring (fixed by the bitstream) ---------- */
#define W5500_GPIO_BASE   0x00040100u
#define W5500_BIT_MISO    (1u << 0)   /* IO0 / V15 : input  */
#define W5500_BIT_MOSI    (1u << 1)   /* IO1 / U16 : output */
#define W5500_BIT_SCLK    (1u << 2)   /* IO2 / P14 : output */
#define W5500_BIT_CS      (1u << 3)   /* IO3 / T11 : output */
#define W5500_BIT_RST     (1u << 4)   /* IO4 / R12 : output */

/* ---------- Public API ---------- */

/* Initialise GPIO, reset the W5500 and set network parameters.
 * mac: 6 bytes, ip/gw/sn: 4 bytes each. */
void w5500_init(const uint8_t *mac, const uint8_t *ip,
                const uint8_t *gw, const uint8_t *sn);

/* Returns the chip version register; should be 0x04. */
uint8_t w5500_version(void);

/* Returns non-zero when the Ethernet link is up. */
int w5500_link_up(void);

/* Open socket 0 as UDP on the given local port. */
void w5500_udp_open(uint16_t port);

/* Send len bytes of data from socket 0 to a remote IP/port. */
void w5500_udp_send(const uint8_t *data, uint16_t len,
                    const uint8_t *dest_ip, uint16_t dest_port);

/* Receive a UDP datagram. Returns byte count, or 0 if none available.
 * src_ip (4 bytes) and src_port are filled in when a packet arrives. */
uint16_t w5500_udp_recv(uint8_t *buf, uint16_t maxlen,
                        uint8_t *src_ip, uint16_t *src_port);

/* Low-level register access (useful for diagnostics). */
uint8_t  w5500_read8(uint16_t off, uint8_t bsb);
void     w5500_write8(uint16_t off, uint8_t bsb, uint8_t val);

#endif /* W5500_H */
