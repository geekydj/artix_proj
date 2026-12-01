/*
 * w5500.c - Reusable W5500 driver for Shakti Vajra / Artix A7-100T
 *
 * Bit-banged SPI (mode 0) on GPIO 0..3 -> ChipKit IO0..IO3.
 * Verified on vajra-21042021.bit with module powered from Arty 5V0.
 */
#include <stdint.h>
#include "w5500.h"

/* GPIO registers */
#define GPIO_DIR  (*(volatile uint32_t *)(uintptr_t)(W5500_GPIO_BASE + 0x00u))
#define GPIO_DATA (*(volatile uint32_t *)(uintptr_t)(W5500_GPIO_BASE + 0x08u))

/* Common registers */
#define W_MR      0x0000u
#define W_GAR     0x0001u
#define W_SUBR    0x0005u
#define W_SHAR    0x0009u
#define W_SIPR    0x000Fu
#define W_RTR     0x0019u
#define W_RCR     0x001Bu
#define W_PHYCFGR 0x002Eu
#define W_VERSIONR 0x0039u

/* Socket 0 registers */
#define W_S0_MR     0x0000u
#define W_S0_CR     0x0001u
#define W_S0_SR     0x0003u
#define W_S0_PORT   0x0004u
#define W_S0_DIPR   0x000Cu
#define W_S0_DPORT  0x0010u
#define W_S0_RXBUF  0x001Eu
#define W_S0_TXBUF  0x001Fu
#define W_S0_TX_FSR 0x0020u
#define W_S0_TX_WR  0x0024u
#define W_S0_RX_RSR 0x0026u
#define W_S0_RX_RD  0x0028u

#define BSB_COMMON 0x00u
#define BSB_S0     0x01u
#define BSB_S0_TX  0x02u
#define BSB_S0_RX  0x03u

#define CR_OPEN 0x01u
#define CR_SEND 0x20u
#define CR_RECV 0x40u

static void dly(void) { volatile int i; for (i = 0; i < 30; i++) ; }
static void long_dly(unsigned long n) { while (n--) dly(); }

static void setbit(uint32_t mask, int v)
{
    uint32_t d = GPIO_DATA;
    if (v) d |= mask; else d &= ~mask;
    GPIO_DATA = d;
}

static uint8_t spi_xfer(uint8_t out)
{
    uint8_t in = 0;
    int i;
    for (i = 7; i >= 0; i--) {
        setbit(W5500_BIT_MOSI, (out >> i) & 1); dly();
        setbit(W5500_BIT_SCLK, 1); dly();
        if (GPIO_DATA & W5500_BIT_MISO) in |= (uint8_t)(1u << i);
        setbit(W5500_BIT_SCLK, 0); dly();
    }
    return in;
}

/* Control byte: BSB<<3 | R/W (0=read, 1=write) | OM=00 */
static void start(uint16_t off, uint8_t bsb, int write)
{
    setbit(W5500_BIT_CS, 0); dly();
    spi_xfer((uint8_t)(off >> 8));
    spi_xfer((uint8_t)(off & 0xFF));
    spi_xfer((uint8_t)((bsb << 3) | (write ? 0x04 : 0x00)));
}

static void stop(void) { setbit(W5500_BIT_CS, 1); dly(); }

uint8_t w5500_read8(uint16_t off, uint8_t bsb)
{
    uint8_t v;
    start(off, bsb, 0);
    v = spi_xfer(0xFF);
    stop();
    return v;
}

void w5500_write8(uint16_t off, uint8_t bsb, uint8_t val)
{
    start(off, bsb, 1);
    spi_xfer(val);
    stop();
}

static uint16_t read16(uint16_t off, uint8_t bsb)
{
    uint16_t v;
    start(off, bsb, 0);
    v = (uint16_t)spi_xfer(0xFF) << 8;
    v |= spi_xfer(0xFF);
    stop();
    return v;
}

static void write16(uint16_t off, uint8_t bsb, uint16_t val)
{
    start(off, bsb, 1);
    spi_xfer((uint8_t)(val >> 8));
    spi_xfer((uint8_t)(val & 0xFF));
    stop();
}

static void write_buf(uint16_t off, uint8_t bsb, const uint8_t *buf, uint16_t len)
{
    uint16_t i;
    start(off, bsb, 1);
    for (i = 0; i < len; i++) spi_xfer(buf[i]);
    stop();
}

static void read_buf(uint16_t off, uint8_t bsb, uint8_t *buf, uint16_t len)
{
    uint16_t i;
    start(off, bsb, 0);
    for (i = 0; i < len; i++) buf[i] = spi_xfer(0xFF);
    stop();
}

static void command(uint8_t cmd)
{
    w5500_write8(W_S0_CR, BSB_S0, cmd);
    while (w5500_read8(W_S0_CR, BSB_S0) != 0)
        ;
}

uint8_t w5500_version(void)
{
    return w5500_read8(W_VERSIONR, BSB_COMMON);
}

int w5500_link_up(void)
{
    return (w5500_read8(W_PHYCFGR, BSB_COMMON) & 0x04) ? 1 : 0;
}

void w5500_init(const uint8_t *mac, const uint8_t *ip,
                const uint8_t *gw, const uint8_t *sn)
{
    /* GPIO: CS and RST idle high, SCLK idle low; MISO is an input */
    GPIO_DATA = W5500_BIT_CS | W5500_BIT_RST;
    GPIO_DIR  = W5500_BIT_MOSI | W5500_BIT_SCLK | W5500_BIT_CS | W5500_BIT_RST;
    long_dly(200000);

    /* hardware reset pulse */
    setbit(W5500_BIT_RST, 0); long_dly(20000);
    setbit(W5500_BIT_RST, 1); long_dly(100000);

    w5500_write8(W_MR, BSB_COMMON, 0x00);
    write_buf(W_SHAR, BSB_COMMON, mac, 6);
    write_buf(W_GAR,  BSB_COMMON, gw, 4);
    write_buf(W_SUBR, BSB_COMMON, sn, 4);
    write_buf(W_SIPR, BSB_COMMON, ip, 4);
    write16(W_RTR, BSB_COMMON, 0x07D0);
    w5500_write8(W_RCR, BSB_COMMON, 0x08);
    w5500_write8(W_PHYCFGR, BSB_COMMON, 0xB8);   /* auto-negotiation */

    w5500_write8(W_S0_RXBUF, BSB_S0, 0x02);      /* 2 KB each */
    w5500_write8(W_S0_TXBUF, BSB_S0, 0x02);
}

void w5500_udp_open(uint16_t port)
{
    w5500_write8(W_S0_MR, BSB_S0, 0x02);         /* UDP */
    write16(W_S0_PORT, BSB_S0, port);
    command(CR_OPEN);
}

void w5500_udp_send(const uint8_t *data, uint16_t len,
                    const uint8_t *dest_ip, uint16_t dest_port)
{
    uint16_t ptr, free;
    volatile int tries = 100000;

    if (dest_ip && dest_port) {
        write_buf(W_S0_DIPR, BSB_S0, dest_ip, 4);
        write16(W_S0_DPORT, BSB_S0, dest_port);
    }

    do { free = read16(W_S0_TX_FSR, BSB_S0); } while (free < len && tries--);
    if (free < len) return;

    ptr = read16(W_S0_TX_WR, BSB_S0);
    write_buf(ptr, BSB_S0_TX, data, len);
    write16(W_S0_TX_WR, BSB_S0, (uint16_t)(ptr + len));
    command(CR_SEND);
}

uint16_t w5500_udp_recv(uint8_t *buf, uint16_t maxlen,
                        uint8_t *src_ip, uint16_t *src_port)
{
    uint16_t rsr, ptr, len, readlen;
    uint8_t head[8];

    rsr = read16(W_S0_RX_RSR, BSB_S0);
    if (rsr < 8) return 0;

    ptr = read16(W_S0_RX_RD, BSB_S0);
    read_buf(ptr, BSB_S0_RX, head, 8);

    if (src_ip) {
        src_ip[0] = head[0]; src_ip[1] = head[1];
        src_ip[2] = head[2]; src_ip[3] = head[3];
    }
    if (src_port) *src_port = (uint16_t)((head[4] << 8) | head[5]);
    len = (uint16_t)((head[6] << 8) | head[7]);

    readlen = len;
    if (readlen > maxlen) readlen = maxlen;
    read_buf((uint16_t)(ptr + 8), BSB_S0_RX, buf, readlen);

    write16(W_S0_RX_RD, BSB_S0, (uint16_t)(ptr + 8 + len));
    command(CR_RECV);
    return readlen;
}
