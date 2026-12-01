/*
 * W5500 UDP echo for Arty A7-100T / Shakti vajra.
 *
 * Board IP   : 192.168.1.50
 * Subnet     : 255.255.255.0
 * Gateway    : 192.168.1.1
 * MAC        : 00:08:DC:11:22:33
 * UDP port   : 5000
 *
 * Power: module 5V from Arty 5V0.
 * Wiring: MISO->IO0 MOSI->IO1 SCK->IO2 SCS->IO3 RST->IO4
 *
 * Test from PC:  echo "hello" | nc -u 192.168.1.50 5000
 * (set your PC Ethernet IP to 192.168.1.x first)
 */

#include <stdint.h>
#include <stdio.h>
#include "platform.h"

#define GPIO_BASE 0x00040100u
#define GPIO_DIR  (*(volatile uint32_t *)(uintptr_t)(GPIO_BASE + 0x00u))
#define GPIO_DATA (*(volatile uint32_t *)(uintptr_t)(GPIO_BASE + 0x08u))

#define BIT_MISO (1u << 0)
#define BIT_MOSI (1u << 1)
#define BIT_SCLK (1u << 2)
#define BIT_CS   (1u << 3)
#define BIT_RST  (1u << 4)

/* ---- W5500 register offsets ---- */
#define MR       0x0000u
#define GAR      0x0001u
#define SUBR     0x0005u
#define SHAR     0x0009u
#define SIPR     0x000Fu
#define RTR      0x0019u
#define RCR      0x001Bu
#define PHYCFGR  0x002Eu

/* Socket 0 registers (BSB = 1) */
#define S0_MR      0x0000u
#define S0_CR      0x0001u
#define S0_IR      0x0002u
#define S0_SR      0x0003u
#define S0_PORT    0x0004u
#define S0_DIPR    0x000Cu
#define S0_DPORT   0x0010u
#define S0_RXBUF   0x001Eu
#define S0_TXBUF   0x001Fu
#define S0_TX_FSR  0x0020u
#define S0_TX_WR   0x0024u
#define S0_RX_RSR  0x0026u
#define S0_RX_RD   0x0028u

/* Commands */
#define CR_OPEN  0x01u
#define CR_SEND  0x20u
#define CR_RECV  0x40u

#define SOCK_UDP 0x22u

#define BSB_COMMON 0x00u
#define BSB_S0     0x01u
#define BSB_S0_TX  0x02u
#define BSB_S0_RX  0x03u

static void dly(void) { volatile int i; for (i = 0; i < 30; i++) ; }
static void long_dly(unsigned long n) { while (n--) dly(); }

static void setbit(uint32_t mask, int v)
{
    uint32_t d = GPIO_DATA;
    if (v) d |= mask; else d &= ~mask;
    GPIO_DATA = d;
}

/* Mode 0 SPI, MSB first */
static uint8_t spi(uint8_t out)
{
    uint8_t in = 0;
    int i;
    for (i = 7; i >= 0; i--) {
        setbit(BIT_MOSI, (out >> i) & 1); dly();
        setbit(BIT_SCLK, 1); dly();
        if (GPIO_DATA & BIT_MISO) in |= (uint8_t)(1u << i);
        setbit(BIT_SCLK, 0); dly();
    }
    return in;
}

/* Control byte: BSB<<3 | R/W (0=read, 1=write) | OM(00) */
static void w_start(uint16_t off, uint8_t bsb, int write)
{
    setbit(BIT_CS, 0); dly();
    spi((uint8_t)(off >> 8));
    spi((uint8_t)(off & 0xFF));
    spi((uint8_t)((bsb << 3) | (write ? 0x04 : 0x00)));
}

static void w_stop(void) { setbit(BIT_CS, 1); dly(); }

static uint8_t w_read8(uint16_t off, uint8_t bsb)
{
    uint8_t v;
    w_start(off, bsb, 0);
    v = spi(0xFF);
    w_stop();
    return v;
}

static void w_write8(uint16_t off, uint8_t bsb, uint8_t v)
{
    w_start(off, bsb, 1);
    spi(v);
    w_stop();
}

static uint16_t w_read16(uint16_t off, uint8_t bsb)
{
    uint16_t v;
    w_start(off, bsb, 0);
    v = (uint16_t)spi(0xFF) << 8;
    v |= spi(0xFF);
    w_stop();
    return v;
}

static void w_write16(uint16_t off, uint8_t bsb, uint16_t v)
{
    w_start(off, bsb, 1);
    spi((uint8_t)(v >> 8));
    spi((uint8_t)(v & 0xFF));
    w_stop();
}

static void w_write_buf(uint16_t off, uint8_t bsb, const uint8_t *buf, uint16_t len)
{
    uint16_t i;
    w_start(off, bsb, 1);
    for (i = 0; i < len; i++)
        spi(buf[i]);
    w_stop();
}

static void w_read_buf(uint16_t off, uint8_t bsb, uint8_t *buf, uint16_t len)
{
    uint16_t i;
    w_start(off, bsb, 0);
    for (i = 0; i < len; i++)
        buf[i] = spi(0xFF);
    w_stop();
}

static void w_cmd(uint8_t cmd)
{
    w_write8(S0_CR, BSB_S0, cmd);
    while (w_read8(S0_CR, BSB_S0) != 0)
        ;
}

static void w5500_init(void)
{
    static const uint8_t mac[6] = {0x00, 0x08, 0xDC, 0x11, 0x22, 0x33};
    static const uint8_t ip[4]  = {192, 168, 1, 50};
    static const uint8_t gw[4]  = {192, 168, 1, 1};
    static const uint8_t sn[4]  = {255, 255, 255, 0};

    printf("W5500 init...\n");

    /* hardware reset pulse */
    setbit(BIT_RST, 0); long_dly(20000);
    setbit(BIT_RST, 1); long_dly(100000);

    printf("  VERSIONR = 0x%x\n", w_read8(0x0039, BSB_COMMON));

    w_write8(MR, BSB_COMMON, 0x00);       /* normal mode */
    w_write_buf(SHAR, BSB_COMMON, mac, 6);
    w_write_buf(GAR, BSB_COMMON, gw, 4);
    w_write_buf(SUBR, BSB_COMMON, sn, 4);
    w_write_buf(SIPR, BSB_COMMON, ip, 4);
    w_write16(RTR, BSB_COMMON, 0x07D0);
    w_write8(RCR, BSB_COMMON, 0x08);

    /* PHY: auto-negotiation, release reset */
    w_write8(PHYCFGR, BSB_COMMON, 0xB8);

    w_write8(S0_RXBUF, BSB_S0, 0x02);     /* 2 KB */
    w_write8(S0_TXBUF, BSB_S0, 0x02);     /* 2 KB */
}

static void udp_open(void)
{
    w_write8(S0_MR, BSB_S0, 0x02);        /* UDP */
    w_write16(S0_PORT, BSB_S0, 5000);
    w_cmd(CR_OPEN);
    printf("  socket status = 0x%x (expect 0x22)\n",
           w_read8(S0_SR, BSB_S0));
}

static void udp_send(const uint8_t *data, uint16_t len,
                     const uint8_t *dest_ip, uint16_t dest_port)
{
    uint16_t ptr, free;
    int tries = 100000;

    /* W5500 UDP requires the destination to be set before SEND.
     * It does NOT automatically use the sender of the last received packet. */
    if (dest_ip && dest_port) {
        w_write_buf(S0_DIPR, BSB_S0, dest_ip, 4);
        w_write16(S0_DPORT, BSB_S0, dest_port);
    }

    do { free = w_read16(S0_TX_FSR, BSB_S0); } while (free < len && tries--);
    if (free < len) return;

    ptr = w_read16(S0_TX_WR, BSB_S0);
    w_write_buf(ptr, BSB_S0_TX, data, len);
    w_write16(S0_TX_WR, BSB_S0, (uint16_t)(ptr + len));
    w_cmd(CR_SEND);
}

static uint16_t udp_recv(uint8_t *buf, uint16_t maxlen, uint8_t *srcip, uint16_t *srcport)
{
    uint16_t rsr, ptr, len, readlen;
    uint8_t head[8];

    rsr = w_read16(S0_RX_RSR, BSB_S0);
    if (rsr < 8)
        return 0;

    ptr = w_read16(S0_RX_RD, BSB_S0);
    w_read_buf(ptr, BSB_S0_RX, head, 8);

    srcip[0] = head[0]; srcip[1] = head[1];
    srcip[2] = head[2]; srcip[3] = head[3];
    *srcport = (uint16_t)((head[4] << 8) | head[5]);
    len = (uint16_t)((head[6] << 8) | head[7]);

    readlen = len;
    if (readlen > maxlen)
        readlen = maxlen;
    w_read_buf((uint16_t)(ptr + 8), BSB_S0_RX, buf, readlen);

    w_write16(S0_RX_RD, BSB_S0, (uint16_t)(ptr + 8 + len));
    w_cmd(CR_RECV);

    return readlen;
}

void main(void)
{
    uint8_t buf[256], srcip[4], phy;
    uint16_t srcport, n;
    int packets = 0;

    printf("\n=== W5500 UDP echo ===\n");
    printf("IP 192.168.1.50  UDP port 5000\n");

    GPIO_DATA = BIT_CS | BIT_RST;
    GPIO_DIR  = BIT_MOSI | BIT_SCLK | BIT_CS | BIT_RST;
    long_dly(200000);

    w5500_init();
    udp_open();

    printf("Waiting for UDP packets...\n");

    while (1) {
        phy = w_read8(PHYCFGR, BSB_COMMON);
        if ((phy & 0x04) == 0) {
            static int intprinted;
            if (!intprinted) {
                printf("Link DOWN - connect module RJ45 to router/switch\n");
                intprinted = 1;
            }
        } else {
            static int intlinked;
            if (!intlinked) {
                printf("Link UP!\n");
                intlinked = 1;
            }
        }

        n = udp_recv(buf, sizeof(buf), srcip, &srcport);
        if (n > 0) {
            printf("RX %d bytes from %d.%d.%d.%d:%d : \"", n,
                   srcip[0], srcip[1], srcip[2], srcip[3], srcport);
            {
                uint16_t i;
                for (i = 0; i < n && i < 40; i++) {
                    char c = (char)buf[i];
                    printf("%c", (c >= 32 && c < 127) ? c : '.');
                }
            }
            printf("\"\n");
            udp_send(buf, n, srcip, srcport);
            printf("  echoed back (packet %d)\n", ++packets);
        }
        long_dly(2000);
    }
}
