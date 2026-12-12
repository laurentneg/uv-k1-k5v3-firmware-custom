/* One decoded position on the USB-C CDC port, shared by the sonde overlays.
 *
 * Off by default (touche 6). While bit 1 of cfg.beep is clear this file makes
 * no serial call, so K5Viewer keeps the USB port. The first serial_write of a
 * session claims the port until the overlay returns: K5Viewer screen mirror
 * then pauses for that run. That is the firmware rule; both modes share the
 * same CDC endpoint and cannot stream at once.
 *
 * Call usbPos() before blit_full(). A K5Viewer screen dump that times out
 * clears dtr_enable in the base firmware; serial_write then refuses to send.
 *
 * Sonde M20 (SONDE_K5_FRAME) sends the frame the map already plots:
 *   AA 55 08  id[12]  lat_cas:i32  lon_cas:i32  alt_m:i32  01  xor
 * 29 bytes, little-endian, xor over bytes 2..27, source 1 = radiosonde.
 * The other overlays have no room for that builder and send A5 then the same
 * 24-byte id/lat/lon/alt block. 360000 centi-arcseconds is one degree. */
#ifndef SONDE_USB_H
#define SONDE_USB_H
#include <stddef.h>

#define SONDE_BEEP 1u
#define SONDE_USB  2u
#define SONDE_SRC  1u

_Static_assert(offsetof(sonde_info_t, latS) == 12, "id[12] then latitude");
_Static_assert(offsetof(sonde_info_t, alt_m) == 20, "lat, lon, then altitude");

__attribute__((noinline))
static void usbPos(void)
{
    const app_api_t *a = g.A;
    if ((g.cfg.beep & SONDE_USB) == 0u || (g.info.flags & SONDE_HAS_POS) == 0u)
        return;
    /* Level 3 added the serial services. serial_write returns at once when
     * DTR is clear, so a missing host does not wait. The buffer is aligned:
     * an odd address faults the base firmware's USB FIFO. */
    if (a->api_level < 3u || !a->serial_write)
        return;
#ifdef SONDE_K5_FRAME
    uint32_t pkt[8];
    uint8_t *p = (uint8_t *)pkt;
    const uint8_t *s = (const uint8_t *)&g.info;
    uint8_t x = 0x08u;
    p[0] = 0xAAu;
    p[1] = 0x55u;
    p[2] = 0x08u;
    for (uint32_t i = 0; i < 24u; i++) {
        uint8_t b = s[i];
        p[3u + i] = b;
        x ^= b;
    }
    p[27] = SONDE_SRC;
    p[28] = (uint8_t)(x ^ SONDE_SRC);
    (void)a->serial_write(APP_SERIAL_USB, p, 29);
#else
    uint32_t mark = 0xA5u;
    if (!a->serial_write(APP_SERIAL_USB, &mark, 1))
        return;
    (void)a->serial_write(APP_SERIAL_USB, &g.info, 24);
#endif
}
#endif
