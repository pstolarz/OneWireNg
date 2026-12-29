/*
 * Copyright (c) 2019-2026 Piotr Stolarz
 * OneWireNg: Arduino 1-wire service library
 *
 * Distributed under the 2-clause BSD License (the License)
 * see accompanying file LICENSE for details.
 *
 * This software is distributed WITHOUT ANY WARRANTY; without even the
 * implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the License for more information.
 */

#ifndef OWNG_ARDUINO_MEGAAVR
#define OWNG_ARDUINO_MEGAAVR

#include <assert.h>
#include "Arduino.h"
#include "OneWireNg_BitBang.h"
#include "platform/Platform_TimeCritical.h"

#define READ_GPIO(gs) \
    ((gs.port->IN & gs.bmsk) != 0)

#define WRITE_GPIO(gs, st) \
    if (st) gs.port->OUTSET = gs.bmsk; \
    else gs.port->OUTCLR = gs.bmsk

#define GPIO_AS_INPUT(gs) \
    gs.port->DIRCLR = gs.bmsk

#define GPIO_AS_OUTPUT(gs) \
    gs.port->DIRSET = gs.bmsk

/**
 * Arduino megaAVR platform GPIO specific implementation
 * (this is recent Microchip architecture: ATmega4809, 4808, 3209, 3208).
 */
class OneWireNg_ArduinoMegaAVR: public OneWireNg_BitBang
{
public:
    /**
     * OneWireNg 1-wire service for Arduino megaAVR platform.
     *
     * Bus powering is supported via switching its GPIO to the high state.
     * In this case the GPIO servers as a voltage source for connected slaves
     * working in parasite powering configuration.
     *
     * @param pin Arduino GPIO pin number used for bit-banging 1-wire bus.
     * @param pullUp If @c true configure internal pull-up resistor for the bus.
     */
    OneWireNg_ArduinoMegaAVR(unsigned pin, bool pullUp)
    {
        initDtaGpio(pin, pullUp);
    }

#if CONFIG_PWR_CTRL_ENABLED
    /**
     * OneWireNg 1-wire service for Arduino megaAVR platform.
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
    OneWireNg_ArduinoMegaAVR(unsigned pin, unsigned pwrCtrlPin, bool pullUp)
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
        GPIO_AS_INPUT(m_dtaGpio);

        return READ_GPIO(m_dtaGpio);
    }
#endif

    void initDtaGpio(unsigned pin, bool pullUp)
    {
        m_dtaGpio.bmsk = digitalPinToBitMask(pin);
        m_dtaGpio.port = digitalPinToPortStruct(pin);
        volatile uint8_t *ctrlReg = getPINnCTRLregister(m_dtaGpio.port,
            digitalPinToBitPosition(pin));

        assert(m_dtaGpio.port != NULL && ctrlReg != NULL);

        GPIO_AS_INPUT(m_dtaGpio);

        /* non-inverting mode */
        *ctrlReg &= ~(PORT_INVEN_bm);

        if (pullUp) {
            *ctrlReg |= PORT_PULLUPEN_bm;
        } else {
            *ctrlReg &= ~(PORT_PULLUPEN_bm);
        }

        setupDtaGpio();
    }

#if CONFIG_PWR_CTRL_ENABLED
    void initPwrCtrlGpio(unsigned pin)
    {
        m_pwrCtrlGpio.bmsk = digitalPinToBitMask(pin);
        m_pwrCtrlGpio.port = digitalPinToPortStruct(pin);
        volatile uint8_t *ctrlReg = getPINnCTRLregister(m_pwrCtrlGpio.port,
            digitalPinToBitPosition(pin));

        assert(m_pwrCtrlGpio.port != NULL && ctrlReg != NULL);

        /* non-inverting mode */
        *ctrlReg &= ~(PORT_INVEN_bm);

        setupPwrCtrlGpio(true);
    }

    struct {
        uint8_t bmsk;
        volatile PORT_t *port;
    } m_pwrCtrlGpio;
#endif

    struct {
        uint8_t bmsk;
        volatile PORT_t *port;
    } m_dtaGpio;
};

#undef GPIO_AS_OUTPUT
#undef GPIO_AS_INPUT
#undef WRITE_GPIO
#undef READ_GPIO

#endif /* OWNG_ARDUINO_MEGAAVR */
