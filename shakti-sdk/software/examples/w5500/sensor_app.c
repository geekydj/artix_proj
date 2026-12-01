/*
 * sensor_app.c - Example application using the reusable W5500 driver.
 *
 * Sends a sensor-style UDP telemetry packet every second and echoes
 * any UDP packet received on port 5000 back to its sender.
 */
#include <stdint.h>
#include <stdio.h>
#include "w5500.h"

static const uint8_t mac[6] = {0x00, 0x08, 0xDC, 0x11, 0x22, 0x33};
static const uint8_t ip[4]  = {192, 168, 1, 50};
static const uint8_t gw[4]  = {192, 168, 1, 1};
static const uint8_t sn[4]  = {255, 255, 255, 0};
static const uint8_t pc_ip[4] = {192, 168, 1, 10};

static void dly(unsigned long n)
{
    while (n--) {
        volatile int i;
        for (i = 0; i < 30; i++)
            ;
    }
}

void main(void)
{
    uint8_t buf[128], srcip[4];
    uint16_t srcport, n;
    uint32_t counter = 0;
    int linked = 0;

    printf("\n=== W5500 sensor telemetry app (driver v1) ===\n");

    w5500_init(mac, ip, gw, sn);
    printf("VERSIONR = 0x%x\n", w5500_version());

    w5500_udp_open(5000);
    printf("UDP socket 5000 open, target PC %d.%d.%d.%d:5001\n",
           pc_ip[0], pc_ip[1], pc_ip[2], pc_ip[3]);

    while (1) {
        if (!linked && w5500_link_up()) {
            printf("Link UP\n");
            linked = 1;
        }

        /* --- send telemetry every iteration --- */
        buf[0] = (uint8_t)(counter >> 24);
        buf[1] = (uint8_t)(counter >> 16);
        buf[2] = (uint8_t)(counter >> 8);
        buf[3] = (uint8_t)(counter);
        buf[4] = 21;   /* temperature */
        buf[5] = 78;   /* humidity */
        buf[6] = 20;   /* oxygen */
        w5500_udp_send(buf, 7, pc_ip, 5001);
        printf("TX telemetry #%d\n", counter++);

        /* --- echo any incoming UDP --- */
        n = w5500_udp_recv(buf, sizeof(buf), srcip, &srcport);
        if (n > 0) {
            printf("RX %d bytes, echoing back\n", n);
            w5500_udp_send(buf, n, srcip, srcport);
        }

        dly(2000000);
    }
}
