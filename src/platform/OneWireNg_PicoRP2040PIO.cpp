/*
 * Copyright (c) 2022-2026 Piotr Stolarz
 * OneWireNg: Arduino 1-wire service library
 *
 * Distributed under the 2-clause BSD License (the License)
 * see accompanying file LICENSE for details.
 *
 * This software is distributed WITHOUT ANY WARRANTY; without even the
 * implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the License for more information.
 */
#include "OneWireNg_Config.h"

#if (defined(PICO_BUILD) || defined(ARDUINO_ARCH_RP2040)) && CONFIG_RP2040_PIO_DRIVER

#include "platform/OneWireNg_PicoRP2040PIO.h"
#include "platform/rp2040/w1.pio.h"

#include <string.h>  /* memcpy */

#include "hardware/clocks.h"
#include "hardware/gpio.h"

#if CONFIG_RP2040_PIOSM_NUM_USED == 1
# define SM_RESET m_sm1
# define SM_TOUCH m_sm1
#elif CONFIG_RP2040_PIOSM_NUM_USED == 2
# define SM_RESET m_sm1
# define SM_TOUCH m_sm2
#else
# error "Invalid CONFIG_RP2040_PIOSM_NUM_USED"
#endif

OneWireNg_PicoRP2040PIO::OneWireNg_PicoRP2040PIO(
    unsigned pin, bool pullUp, int pioNum)
{
    assert(pin < 32);
    assert(pioNum < 0 || pioNum >= NUM_PIOS);

    m_pin = pin;
    m_pioNum = pioNum;

    switch (pioNum)
    {
    case 0:
        m_pio = pio0;
        break;
    case 1:
        m_pio = pio1;
        break;
#if NUM_PIOS > 2
    case 2:
        m_pio = pio2;
        break;
#endif
    }
    s_pioRefs[pioNum]++;

    m_sm1 = pio_claim_unused_sm(m_pio, true);
#if CONFIG_RP2040_PIOSM_NUM_USED > 1
    m_sm2 = pio_claim_unused_sm(m_pio, true);
#endif

    m_pioBound = false;
    m_exeProg = INVALID_PROG;

    powerBus(false);
    if (pullUp)
        gpio_pull_up(pin);

    /* turn off PIO SM(s) */
    pio_sm_set_enabled(m_pio, m_sm1, false);
#if CONFIG_RP2040_PIOSM_NUM_USED > 1
    pio_sm_set_enabled(m_pio, m_sm2, false);
#endif

    m_addrs[RESET_STD]  = pio_add_program(m_pio, &w1_reset_program);
    m_addrs[TOUCH0_STD] = pio_add_program(m_pio, &w1_touch0_program);
    m_addrs[TOUCH1_STD] = pio_add_program(m_pio, &w1_touch1_program);
#if CONFIG_OVERDRIVE_ENABLED
    m_addrs[RESET_OD]   = m_addrs[RESET_STD];
    m_addrs[TOUCH0_OD]  = m_addrs[TOUCH0_STD];
    m_addrs[TOUCH1_OD]  = m_addrs[TOUCH1_STD];
#endif
    uint sysMHz = clock_get_hz(clk_sys) / 1000000;
    m_divs[RESET_STD]  = (w1_reset_cycle * sysMHz) / 10;
    m_divs[TOUCH0_STD] = (w1_touch0_cycle * sysMHz) / 10;
    m_divs[TOUCH1_STD] = (w1_touch1_cycle * sysMHz) / 10;
#if CONFIG_OVERDRIVE_ENABLED
    m_divs[RESET_OD]   = (w1_reset_od_cycle * sysMHz) / 10;
    m_divs[TOUCH0_OD]  = (w1_touch0_od_cycle * sysMHz) / 10;
    m_divs[TOUCH1_OD]  = (w1_touch1_od_cycle * sysMHz) / 10;
#endif
    m_wraps[RESET_STD]  = w1_reset_wrap_target;
    m_wraps[TOUCH0_STD] = w1_touch0_wrap_target;
    m_wraps[TOUCH1_STD] = w1_touch1_wrap_target;
#if CONFIG_OVERDRIVE_ENABLED
    m_wraps[RESET_OD]   = m_wraps[RESET_STD];
    m_wraps[TOUCH0_OD]  = m_wraps[TOUCH0_STD];
    m_wraps[TOUCH1_OD]  = m_wraps[TOUCH1_STD];
#endif
    /* Prepare PIO configuration
     */
    m_pioCfg = pio_get_default_sm_config();

    /* 1-bit side-set (required), output set */
    sm_config_set_sideset(&m_pioCfg, 1, false, false);

    /* PINS, IN and SET configured to w1 pin */
    sm_config_set_set_pins(&m_pioCfg, pin, 1);
    sm_config_set_in_pins(&m_pioCfg, pin);
    sm_config_set_sideset_pins(&m_pioCfg, pin);

    /* left-shift, no-autopush, IN threshold: 1 */
    sm_config_set_in_shift(&m_pioCfg, false, false, 1);

    /* set the default config for the PIO SM(s) */
    pio_sm_set_config(m_pio, m_sm1, &m_pioCfg);
#if CONFIG_RP2040_PIOSM_NUM_USED > 1
    pio_sm_set_config(m_pio, m_sm2, &m_pioCfg);
#endif
}

OneWireNg_PicoRP2040PIO::OneWireNg_PicoRP2040PIO(
        unsigned pin, bool pullUp, const OneWireNg_PicoRP2040PIO& base)
{
    assert(pin < 32);

    m_pin = pin;
    m_pioNum = base.m_pioNum;
    m_pio = base.m_pio;
    s_pioRefs[m_pioNum]++;

    m_sm1 = pio_claim_unused_sm(m_pio, true);
#if CONFIG_RP2040_PIOSM_NUM_USED > 1
    m_sm2 = pio_claim_unused_sm(m_pio, true);
#endif

    m_pioBound = false;
    m_exeProg = INVALID_PROG;

    powerBus(false);
    if (pullUp)
        gpio_pull_up(pin);

    /* turn off PIO SM(s) */
    pio_sm_set_enabled(m_pio, m_sm1, false);
#if CONFIG_RP2040_PIOSM_NUM_USED > 1
    pio_sm_set_enabled(m_pio, m_sm2, false);
#endif

    memcpy(m_addrs, base.m_addrs, sizeof(m_addrs));
    memcpy(m_divs, base.m_divs, sizeof(m_divs));
    memcpy(m_wraps, base.m_wraps, sizeof(m_wraps));

    /* Prepare PIO configuration
     */
    m_pioCfg = pio_get_default_sm_config();

    /* 1-bit side-set (required), output set */
    sm_config_set_sideset(&m_pioCfg, 1, false, false);

    /* PINS, IN and SET configured to w1 pin */
    sm_config_set_set_pins(&m_pioCfg, pin, 1);
    sm_config_set_in_pins(&m_pioCfg, pin);
    sm_config_set_sideset_pins(&m_pioCfg, pin);

    /* left-shift, no-autopush, IN threshold: 1 */
    sm_config_set_in_shift(&m_pioCfg, false, false, 1);

    /* set the default config for the PIO SM(s) */
    pio_sm_set_config(m_pio, m_sm1, &m_pioCfg);
#if CONFIG_RP2040_PIOSM_NUM_USED > 1
    pio_sm_set_config(m_pio, m_sm2, &m_pioCfg);
#endif
}

OneWireNg_PicoRP2040PIO::~OneWireNg_PicoRP2040PIO()
{
    /* disclaim unused PIO SM(s) */
    pio_sm_set_enabled(m_pio, m_sm1, false);
    pio_sm_unclaim(m_pio, m_sm1);
#if CONFIG_RP2040_PIOSM_NUM_USED > 1
    pio_sm_set_enabled(m_pio, m_sm2, false);
    pio_sm_unclaim(m_pio, m_sm2);
#endif
    /*
     * Dispose the PIO programs in case the PIO peripheral has no more
     * references. Since OD uses the same PIO programs as STD mode, free
     * STD programs only.
     */
    if (--s_pioRefs[m_pioNum]) {
        pio_remove_program(m_pio, &w1_reset_program, m_addrs[RESET_STD]);
        pio_remove_program(m_pio, &w1_touch0_program, m_addrs[TOUCH0_STD]);
        pio_remove_program(m_pio, &w1_touch1_program, m_addrs[TOUCH1_STD]);
    }
}

OneWireNg::ErrorCode OneWireNg_PicoRP2040PIO::reset()
{
#if CONFIG_OVERDRIVE_ENABLED
    int progId = RESET_STD + (int)(m_overdrive == true);
#else
    int progId = RESET_STD;
#endif
    return ((pioRun(progId, SM_RESET) & 1) ? EC_NO_DEVS : EC_SUCCESS);
}

int OneWireNg_PicoRP2040PIO::touchBit(int bit, bool power)
{
    static const uint16_t pwrpus[2][2] = {
        {w1_touch0_weak,   w1_touch1_weak},   /* weak pull-up */
        {w1_touch0_strong, w1_touch1_strong}  /* strong pull-up */
    };

    /* pass type of power pull-up to the PIO SM */
    pio_sm_clear_fifos(m_pio, SM_TOUCH);
    pio_sm_put(m_pio, SM_TOUCH, pwrpus[(uint)(power == true)][(uint)(bit != 0)]);

#if CONFIG_OVERDRIVE_ENABLED
    int progId = (bit ? TOUCH1_STD : TOUCH0_STD) + (int)(m_overdrive == true);
#else
    int progId = (bit ? TOUCH1_STD : TOUCH0_STD);
#endif
    return (pioRun(progId, SM_TOUCH) & 1);
}

OneWireNg::ErrorCode OneWireNg_PicoRP2040PIO::powerBus(bool on)
{
    /* on: 1 (OUT-high), on: 0 (IN-high via pull-up) */
    gpio_init_mask(1 << m_pin);
    gpio_set_dir(m_pin, on);
    gpio_put(m_pin, 1);
    m_pioBound = false;

    return EC_SUCCESS;
}

uint32_t OneWireNg_PicoRP2040PIO::pioRun(int progId, uint sm)
{
    /* bind w1-bus GPIO to PIO if needed */
    if (!m_pioBound) {
        pio_gpio_init(m_pio, m_pin);
        m_pioBound = true;
    }

    /*
     * Try to avoid some extra configuration if the lastly
     * executed program is the same as the requested one.
     */
    if (progId != m_exeProg)
    {
        /* set wrap for the program */
        pio_sm_set_wrap(m_pio, sm,
            m_addrs[progId] + m_wraps[progId],
            m_addrs[progId] + m_wraps[progId]);

        m_exeProg = progId;
    }

    /* restart PIO SM */
    pio_sm_restart(m_pio, sm);
    pio_sm_clkdiv_restart(m_pio, sm);
    pio_sm_set_clkdiv_int_frac(m_pio, sm, m_divs[progId], 0);

    /* move to program start */
    pio_sm_exec(m_pio, sm, pio_encode_jmp(m_addrs[progId]));

    /* start the program execution by PIO SM */
    pio_sm_set_enabled(m_pio, sm, true);

    /* wait until result will be ready */
    uint32_t res = pio_sm_get_blocking(m_pio, sm);

    /* stop PIO SM */
    pio_sm_set_enabled(m_pio, sm, false);

    return res;
}

uint OneWireNg_PicoRP2040PIO::s_pioRefs[NUM_PIOS] = {};

#undef SM_TOUCH
#undef SM_RESET

#endif
