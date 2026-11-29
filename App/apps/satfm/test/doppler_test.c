/* Host test of the manual FM Doppler curve (../satfm_doppler.h).
 *
 *   cc -O2 -Wall -Wextra -o /tmp/doppler_test doppler_test.c -lm && /tmp/doppler_test
 *
 * The pass is a cosine: +full scale at the start, 0 at mid-pass, -full scale
 * at the end and after it. RX adds that shift and TX subtracts it. The full
 * scale is also compared with f * 7500 / c, so the integer reduction cannot
 * drift from the speed it is supposed to represent.
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "../satfm_doppler.h"

static int fails;

static void expect(const char *name, int cond)
{
    if (!cond) {
        fprintf(stderr, "FAIL %s\n", name);
        fails++;
    }
}

/* Same half-up rounding as gen_assets.py, for a positive value. */
static int16_t q15(double x)
{
    return (int16_t)floor(x + 0.5);
}

static void build(int16_t *quad)
{
    int i;
    for (i = 0; i < 65; i++)
        quad[i] = (i == 64) ? 0 : q15(cos(i * M_PI / 128.0) * 32767.0);
}

static int near_physics(uint32_t freq_10hz, int32_t shift_10hz)
{
    double hz = (double)freq_10hz * 10.0 * 7500.0 / 299792458.0;
    double got = (double)shift_10hz * 10.0;
    return fabs(got - hz) <= 20.0;
}

int main(void)
{
    int16_t quad[65];
    const uint32_t dur = 600000u;          /* 10 minutes */
    const uint32_t vhf = 14580000u;        /* 145.800 MHz, 10 Hz units */
    const uint32_t uhf = 43679500u;        /* 436.795 MHz */
    int16_t c0, cMid, cEnd, cQuarter;
    int32_t up, down, quarter;
    uint32_t base;

    build(quad);
    expect("quadrant ends at 0 and +1", quad[0] == 32767 && quad[64] == 0);
    expect("45 degrees", quad[32] == 23170);

    c0 = satfm_cos_q15(0, dur, quad);
    cMid = satfm_cos_q15(dur / 2u, dur, quad);
    cEnd = satfm_cos_q15(dur, dur, quad);
    cQuarter = satfm_cos_q15(dur / 4u, dur, quad);
    expect("start cosine", c0 == 32767);
    expect("mid cosine", cMid == 0);
    expect("end cosine", cEnd == -32767);
    expect("past the end stays at -1", satfm_cos_q15(dur + 1u, dur, quad) == -32767);
    expect("quarter cosine is 45 degrees", cQuarter == quad[32]);

    base = (vhf + SATFM_DOPPLER_DIV / 2u) / SATFM_DOPPLER_DIV;
    up = satfm_shift_10hz(vhf, c0);
    down = satfm_shift_10hz(vhf, cEnd);
    quarter = satfm_shift_10hz(vhf, cQuarter);
    expect("start shift is the rounded full scale", up == (int32_t)base && base == 365u);
    expect("mid shift is zero", satfm_shift_10hz(vhf, cMid) == 0);
    expect("end shift is the opposite", down == -up);
    expect("quarter shift follows the 45 degree cosine",
           quarter == (int32_t)(base * 23170u / 32767u) && quarter > 0 && quarter < up);
    expect("VHF full scale is within 20 Hz of f*7500/c", near_physics(vhf, up));
    expect("UHF full scale is within 20 Hz of f*7500/c",
           near_physics(uhf, satfm_shift_10hz(uhf, 32767)));
    expect("UHF shift is larger than VHF", satfm_shift_10hz(uhf, 32767) > up);

    expect("RX starts high", satfm_rx_10hz(vhf, up) == vhf + (uint32_t)up);
    expect("TX starts low", satfm_tx_10hz(vhf, up) == vhf - (uint32_t)up);
    expect("RX ends low", satfm_rx_10hz(vhf, down) == vhf - (uint32_t)up);
    expect("TX ends high", satfm_tx_10hz(vhf, down) == vhf + (uint32_t)up);
    expect("both sit on the nominal frequency at mid-pass",
           satfm_rx_10hz(vhf, 0) == vhf && satfm_tx_10hz(vhf, 0) == vhf);
    expect("zero duration does not divide", satfm_cos_q15(0, 0, quad) == 32767);

    /* The LO is programmed at 1 kHz, not at the 10 Hz calculation step. */
    expect("3.65 kHz rounds up to 4 kHz", satfm_round_khz(365) == 400);
    expect("400 Hz rounds down", satfm_round_khz(40) == 0);
    expect("500 Hz rounds away from zero", satfm_round_khz(50) == 100);
    expect("negative 3.65 kHz rounds to -4 kHz", satfm_round_khz(-365) == -400);
    expect("just under 500 Hz stays put", satfm_round_khz(-49) == 0);
    expect("zero shift stays zero", satfm_round_khz(0) == 0);
    expect("programmed VHF RX is the rounded kilohertz",
           satfm_rx_10hz(vhf, satfm_round_khz(up)) == vhf + 400u);
    expect("programmed VHF TX is the rounded kilohertz the other way",
           satfm_tx_10hz(vhf, satfm_round_khz(up)) == vhf - 400u);

    if (fails) {
        fprintf(stderr, "%d failed\n", fails);
        return 1;
    }
    printf("doppler_test: all checks passed\n");
    return 0;
}
