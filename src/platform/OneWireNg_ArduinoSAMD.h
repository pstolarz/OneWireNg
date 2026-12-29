/*
 * Copyright (c) 2020-2026 Piotr Stolarz
 * OneWireNg: Arduino 1-wire service library
 *
 * Distributed under the 2-clause BSD License (the License)
 * see accompanying file LICENSE for details.
 *
 * This software is distributed WITHOUT ANY WARRANTY; without even the
 * implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the License for more information.
 */

#ifndef OWNG_ARDUINO_SAMD
#define OWNG_ARDUINO_SAMD

#include <assert.h>
#include "Arduino.h"
#include "OneWireNg_BitBang.h"
#include "platform/Platform_TimeCritical.h"

#define READ_GPIO(gs) \
    ((*gs.inReg & gs.bmsk) != 0)

#define WRITE_GPIO(gs, st) \
    if (st) *gs.outSetReg = gs.bmsk; \
    else *gs.outClrReg = gs.bmsk

#define GPIO_AS_INPUT(gs) \
    *gs.modClrReg = gs.bmsk

#define GPIO_AS_OUTPUT(gs) \
    *gs.modSetReg = gs.bmsk

/**
 * Arduino SAMD platform GPIO specific implementation.
 */
class OneWireNg_ArduinoSAMD: public OneWireNg_BitBang
{
public:
    /**
     * OneWireNg 1-wire service for Arduino SAMD platform.
     *
     * Bus powering is supported via switching its GPIO to the high state.
     * In this case the GPIO servers as a voltage source for connected slaves
     * working in parasite powering configuration.
     *
     * @param pin Arduino GPIO pin number used for bit-banging 1-wire bus.
     * @param pullUp If @c true configure internal pull-up resistor for the bus.
     */
    OneWireNg_ArduinoSAMD(unsigned pin, bool pullUp)
    {
        initDtaGpio(pin, pullUp);
    }

#if CONFIG_PWR_CTRL_ENABLED
    /**
     * OneWireNg 1-wire service for Arduino SAMD platform.
     *
     * Bus powering is supported via a switching transistor providing
     * the power to the bus and controlled by a dedicated GPIO (@see
     * OneWireNg_BitBang::setupPwrCtrlGpio()). In this configuration the
     * service mimics the open-drain type of output. The approach may be
     * feasible if the GPIO is unable to provide sufficient power for
     * connected slaves working in parasite powering configuration.
     *
     * @param pin Arduino GPIO pin number used for bit-banging 1-wire bus.
     * @param pwrCtrlPin Arduino GPIO pin number controlling the switching
     *     transistor.
     * @param pullUp If @c true configure internal pull-up resistor for the bus.
     */
    OneWireNg_ArduinoSAMD(unsigned pin, unsigned pwrCtrlPin, bool pullUp)
    {
        initDtaGpio(pin, pullUp);
        initPwrCtrlGpio(pwrCtrlPin);
    }
#endif

protected:
    TIME_CRITICAL int readDtaGpioIn()
    {
        return READ_GPIO(m_dtaGpio);
    }

    TIME_CRITICAL void setDtaGpioAsInput()
    {
        GPIO_AS_INPUT(m_dtaGpio);
    }

#if CONFIG_PWR_CTRL_ENABLED
    TIME_CRITICAL void writeGpioOut(int state, GpioType gpio)
    {
        if (gpio == GPIO_DTA) {
            WRITE_GPIO(m_dtaGpio, state);
        } else {
            WRITE_GPIO(m_pwrCtrlGpio, state);
        }
    }

    TIME_CRITICAL void setGpioAsOutput(int state, GpioType gpio)
    {
        if (gpio == GPIO_DTA) {
            WRITE_GPIO(m_dtaGpio, state);
            GPIO_AS_OUTPUT(m_dtaGpio);
        } else {
            WRITE_GPIO(m_pwrCtrlGpio, state);
            GPIO_AS_OUTPUT(m_pwrCtrlGpio);
        }
    }
#else
    TIME_CRITICAL void writeGpioOut(int state)
    {
        WRITE_GPIO(m_dtaGpio, state);
    }

    TIME_CRITICAL void setGpioAsOutput(int state)
    {
        WRITE_GPIO(m_dtaGpio, state);
        GPIO_AS_OUTPUT(m_dtaGpio);
    }
#endif /* CONFIG_PWR_CTRL_ENABLED */

#if CONFIG_OVERDRIVE_ENABLED
    TIME_CRITICAL int touch1Overdrive()
    {
        WRITE_GPIO(m_dtaGpio, 0);
        GPIO_AS_OUTPUT(m_dtaGpio);

        /* speed up low-to-high transition */
        WRITE_GPIO(m_dtaGpio, 1);
        GPIO_AS_OUTPUT(m_dtaGpio);

        return READ_GPIO(m_dtaGpio);
    }
#endif

    void initDtaGpio(unsigned pin, bool pullUp)
    {
        assert(g_APinDescription[pin].ulPinType != PIO_NOT_A_PIN);
        const PinDescription *desc = &g_APinDescription[pin];

        m_dtaGpio.bmsk = (uint32_t)(1UL << desc->ulPin);
        m_dtaGpio.inReg = &PORT->Group[desc->ulPort].IN.reg;
        m_dtaGpio.outSetReg = &PORT->Group[desc->ulPort].OUTSET.reg;
        m_dtaGpio.outClrReg = &PORT->Group[desc->ulPort].OUTCLR.reg;
        m_dtaGpio.modSetReg = &PORT->Group[desc->ulPort].DIRSET.reg;
        m_dtaGpio.modClrReg = &PORT->Group[desc->ulPort].DIRCLR.reg;

        pinMode(pin,  (pullUp ? INPUT_PULLUP : INPUT));
        setupDtaGpio();
    }

#if CONFIG_PWR_CTRL_ENABLED
    void initPwrCtrlGpio(unsigned pin)
    {
        assert(g_APinDescription[pin].ulPinType != PIO_NOT_A_PIN);
        const PinDescription *desc = &g_APinDescription[pin];

        m_pwrCtrlGpio.bmsk = (uint32_t)(1UL << desc->ulPin);
        m_pwrCtrlGpio.outSetReg = &PORT->Group[desc->ulPort].OUTSET.reg;
        m_pwrCtrlGpio.outClrReg = &PORT->Group[desc->ulPort].OUTCLR.reg;
        m_pwrCtrlGpio.modSetReg = &PORT->Group[desc->ulPort].DIRSET.reg;
        m_pwrCtrlGpio.modClrReg = &PORT->Group[desc->ulPort].DIRCLR.reg;

        pinMode(pin, OUTPUT);
        setupPwrCtrlGpio(true);
    }

    struct {
        uint32_t bmsk;
        volatile uint32_t *outSetReg;
        volatile uint32_t *outClrReg;
        volatile uint32_t *modSetReg;
        volatile uint32_t *modClrReg;
    } m_pwrCtrlGpio;
#endif

    struct {
        uint32_t bmsk;
        volatile uint32_t *inReg;
        volatile uint32_t *outSetReg;
        volatile uint32_t *outClrReg;
        volatile uint32_t *modSetReg;
        volatile uint32_t *modClrReg;
    } m_dtaGpio;
};

#undef GPIO_AS_OUTPUT
#undef GPIO_AS_INPUT
#undef WRITE_GPIO
#undef READ_GPIO

#endif /* OWNG_ARDUINO_SAMD */
