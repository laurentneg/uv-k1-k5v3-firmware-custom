/* Position-independent helpers copied from the assets onto the stack.
 * No globals and no relocations: every address arrives in a register,
 * and the literal pool sits in this same section. */
#include "app_api.h"

static unsigned subu(uint32_t *v, uint32_t d)
{
    unsigned q = 0;
    while (*v >= d) { *v -= d; q++; }
    return q;
}

static char *putPos(const app_api_t *api, char *o, int32_t s, char pos, char neg)
{
    uint32_t a = (uint32_t)(s < 0 ? -s : s) + 18u;
    o = api->append_i32(o, (int32_t)subu(&a, 360000u));
    *o++ = '.';
    for (unsigned k = 0; k < 4u; k++) {
        a *= 10u;
        *o++ = (char)('0' + subu(&a, 360000u));
    }
    *o++ = s < 0 ? neg : pos;
    return o;
}

static char *put1(const app_api_t *api, char *o, int32_t v10)
{
    uint32_t u = (uint32_t)(v10 < 0 ? -v10 : v10);
    uint32_t q = 0;
    if (v10 < 0) *o++ = '-';
    while (u >= 10u) { u -= 10u; q++; }
    o = api->append_i32(o, (int32_t)q);
    *o++ = '.';
    *o++ = (char)('0' + u);
    return o;
}

static char *putFreq(const app_api_t *api, char *o, uint32_t f)
{
    uint16_t mhz = 0;
    f += 50u;
    while (f >= 100000u) { f -= 100000u; mhz++; }
    o = api->append_i32(o, mhz);
    *o++ = '.';
    *o++ = (char)('0' + subu(&f, 10000u));
    *o++ = (char)('0' + subu(&f, 1000u));
    *o++ = (char)('0' + subu(&f, 100u));
    return o;
}

/* The programming cable is USART1 at 38400 (PA9). serial_write only reaches
 * USB-C and the first call locks K5Viewer, so a host on the K plug would see
 * the mirror die and no position. Bytes go straight to the data register. */
static void uartSend(const uint8_t *p, uint8_t n)
{
    volatile uint32_t *sr = (volatile uint32_t *)0x40013800u;
    volatile uint32_t *dr = (volatile uint32_t *)0x40013804u;
    uint8_t i;
    for (i = 0; i < n; i++) {
        uint16_t spin = 10000u;
        while ((*sr & 0x80u) == 0u && spin != 0u)
            spin--;
        *dr = p[i];
    }
}

static void sendFrame(const app_api_t *api, const uint8_t *info)
{
    uint8_t p[29];
    uint8_t i, x;
    (void)api;
    p[0] = 0xAAu;
    p[1] = 0x55u;
    p[2] = 0x08u;
    for (i = 0; i < 24u; i++)
        p[3u + i] = info[i];
    p[27] = 1u;
    x = 0x09u;
    for (i = 0; i < 24u; i++)
        x ^= p[3u + i];
    p[28] = x;
    uartSend(p, sizeof p);
}

/* Four registers, so the overlay trampoline stays a plain call.
 * op 0: send the 24-byte sonde prefix at a0.
 * op low byte 1: putPos(a0 = out, a1 = centi-arcseconds),
 *   positive suffix in bits 8..15, negative in bits 16..23.
 * anything else: put1(a0 = out, a1 = value x10). */
__attribute__((section(".text.usbentry"), used, externally_visible, noinline))
char *usb_blob(const app_api_t *api, uint32_t op, uint32_t a0, uint32_t a1)
{
    if (op == 0u) {
        sendFrame(api, (const uint8_t *)a0);
        return 0;
    }
    if ((op & 0xffu) == 1u)
        return putPos(api, (char *)a0, (int32_t)a1, (char)(op >> 8), (char)(op >> 16));
    if (op == 2u)
        return put1(api, (char *)a0, (int32_t)a1);
    return putFreq(api, (char *)a0, a1);
}
