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

#ifndef OWNG_ARDUINO_AVR
#define OWNG_ARDUINO_AVR

#include <assert.h>
#include "Arduino.h"
#include "OneWireNg_BitBang.h"
#include "platform/Platform_TimeCritical.h"

#if CONFIG_OVERDRIVE_ENABLED
# if (F_CPU < 16000000L)
#  warning "Overdrive mode supported for 16MHz CPU freq."
# endif
#endif

#define READ_GPIO(gs) \
    ((*gs.inReg & gs.bmsk) != 0)

#define WRITE0_GPIO(gs) \
    *gs.outReg &= ~gs.bmsk

#define WRITE1_GPIO(gs) \
    *gs.outReg |= gs.bmsk

#define WRITE_GPIO(gs, st) \
    if (st) WRITE1_GPIO(gs); \
    else WRITE0_GPIO(gs)

#define GPIO_AS_INPUT(gs) \
    *gs.modReg &= ~gs.bmsk

#define GPIO_AS_OUTPUT(gs) \
    *gs.modReg |= gs.bmsk

/**
 * Arduino AVR platform GPIO specific implementation.
 */
class OneWireNg_ArduinoAVR: public OneWireNg_BitBang
{
public:
    /**
     * OneWireNg 1-wire service for Arduino AVR platform.
     *
     * Bus powering is supported via switching its GPIO to the high state.
     * In this case the GPIO servers as a voltage source for connected slaves
     * working in parasite powering configuration.
     *
     * @param pin Arduino GPIO pin number used for bit-banging 1-wire bus.
     * @param pullUp If @c true configure internal pull-up resistor for the bus.
     */
    OneWireNg_ArduinoAVR(unsigned pin, bool pullUp)
    {
        initDtaGpio(pin, pullUp);
    }

#if CONFIG_PWR_CTRL_ENABLED
    /**
     * OneWireNg 1-wire service for Arduino AVR platform.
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
    OneWireNg_ArduinoAVR(unsigned pin, unsigned pwrCtrlPin, bool pullUp)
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
            GPIO_AS_OUTPUT(m_dtaGpio);
            WRITE_GPIO(m_dtaGpio, state);
        } else {
            GPIO_AS_OUTPUT(m_pwrCtrlGpio);
            WRITE_GPIO(m_pwrCtrlGpio, state);
        }
    }
#else
    TIME_CRITICAL void writeGpioOut(int state)
    {
        WRITE_GPIO(m_dtaGpio, state);
    }

    TIME_CRITICAL void setGpioAsOutput(int state)
    {
        GPIO_AS_OUTPUT(m_dtaGpio);
        WRITE_GPIO(m_dtaGpio, state);
    }
#endif /* CONFIG_PWR_CTRL_ENABLED */

#if CONFIG_OVERDRIVE_ENABLED
    TIME_CRITICAL int touch1Overdrive()
    {
        GPIO_AS_OUTPUT(m_dtaGpio);
        WRITE0_GPIO(m_dtaGpio);

        /* speed up low-to-high transition */
        WRITE1_GPIO(m_dtaGpio);
        GPIO_AS_INPUT(m_dtaGpio);

        return READ_GPIO(m_dtaGpio);
    }
#endif

    void initDtaGpio(unsigned pin, bool pullUp)
    {
        uint8_t port = digitalPinToPort(pin);
        assert(port != NOT_A_PIN);

        m_dtaGpio.bmsk = digitalPinToBitMask(pin);
        m_dtaGpio.inReg = portInputRegister(port);
        m_dtaGpio.outReg = portOutputRegister(port);
        m_dtaGpio.modReg = portModeRegister(port);

        GPIO_AS_INPUT(m_dtaGpio);

        /* writing the output register when the GPIO is set
           in the input mode configures its pull-up resistor */
        if (pullUp) {
            WRITE_GPIO(m_dtaGpio, 0);
        } else {
            WRITE_GPIO(m_dtaGpio, 1);
        }

        setupDtaGpio();
    }

#if CONFIG_PWR_CTRL_ENABLED
    void initPwrCtrlGpio(unsigned pin)
    {
        uint8_t port = digitalPinToPort(pin);
        assert(port != NOT_A_PIN);

        m_pwrCtrlGpio.bmsk = digitalPinToBitMask(pin);
        m_pwrCtrlGpio.outReg = portOutputRegister(port);
        m_pwrCtrlGpio.modReg = portModeRegister(port);

        setupPwrCtrlGpio(true);
    }

    struct {
        uint8_t bmsk;
        volatile uint8_t *outReg;
        volatile uint8_t *modReg;
    } m_pwrCtrlGpio;
#endif

    struct {
        uint8_t bmsk;
        volatile uint8_t *inReg;
        volatile uint8_t *outReg;
        volatile uint8_t *modReg;
    } m_dtaGpio;
};

#undef GPIO_AS_OUTPUT
#undef GPIO_AS_INPUT
#undef WRITE_GPIO
#undef READ_GPIO

#endif /* OWNG_ARDUINO_AVR */
