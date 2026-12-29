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

#ifndef OWNG_ARDUINO_STM32
#define OWNG_ARDUINO_STM32

#include <assert.h>
#include "Arduino.h"
#include "OneWireNg_BitBang.h"
#include "platform/Platform_TimeCritical.h"

#if STM32_CORE_VERSION >= 0x020c0000
# define GPIO_PORT GPIOPort_list
#else
# define GPIO_PORT GPIOPort
#endif

/**
 * Arduino STM32 platform GPIO specific implementation.
 */
class OneWireNg_ArduinoSTM32: public OneWireNg_BitBang
{
public:
    /**
     * OneWireNg 1-wire service for Arduino STM32 platform.
     *
     * Bus powering is supported via switching its GPIO to the high state.
     * In this case the GPIO servers as a voltage source for connected slaves
     * working in parasite powering configuration.
     *
     * @param pin Arduino GPIO pin number used for bit-banging 1-wire bus.
     * @param pullUp If @c true configure internal pull-up resistor for the bus.
     */
    OneWireNg_ArduinoSTM32(unsigned pin, bool pullUp)
    {
        initDtaGpio(pin, pullUp);
    }

#if CONFIG_PWR_CTRL_ENABLED
    /**
     * OneWireNg 1-wire service for Arduino STM32 platform.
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
    OneWireNg_ArduinoSTM32(unsigned pin, unsigned pwrCtrlPin, bool pullUp)
    {
        initDtaGpio(pin, pullUp);
        initPwrCtrlGpio(pwrCtrlPin);
    }
#endif

protected:
    TIME_CRITICAL int readDtaGpioIn()
    {
        return (digitalReadFast(m_dtaGpio.pinName) == LOW ? 0 : 1);
    }

    TIME_CRITICAL void setDtaGpioAsInput()
    {
        LL_GPIO_SetPinMode(m_dtaGpio.gpio, m_dtaGpio.ll_pin, LL_GPIO_MODE_INPUT);
    }

#if CONFIG_PWR_CTRL_ENABLED
    TIME_CRITICAL void writeGpioOut(int state, GpioType gpio)
    {
        if (gpio == GPIO_DTA) {
            digitalWriteFast(m_dtaGpio.pinName, state);
        } else {
            digitalWriteFast(m_pwrCtrlGpio.pinName, state);
        }
    }

    TIME_CRITICAL void setGpioAsOutput(int state, GpioType gpio)
    {
        if (gpio == GPIO_DTA) {
            digitalWriteFast(m_dtaGpio.pinName, state);
            LL_GPIO_SetPinMode(
                m_dtaGpio.gpio, m_dtaGpio.ll_pin, LL_GPIO_MODE_OUTPUT);
        } else {
            digitalWriteFast(m_pwrCtrlGpio.pinName, state);
            LL_GPIO_SetPinMode(
                m_pwrCtrlGpio.gpio, m_pwrCtrlGpio.ll_pin, LL_GPIO_MODE_OUTPUT);
        }
    }
#else
    TIME_CRITICAL void writeGpioOut(int state)
    {
        digitalWriteFast(m_dtaGpio.pinName, state);
    }

    TIME_CRITICAL void setGpioAsOutput(int state)
    {
        digitalWriteFast(m_dtaGpio.pinName, state);
        LL_GPIO_SetPinMode(m_dtaGpio.gpio, m_dtaGpio.ll_pin, LL_GPIO_MODE_OUTPUT);
    }
#endif /* CONFIG_PWR_CTRL_ENABLED */

#if CONFIG_OVERDRIVE_ENABLED
    TIME_CRITICAL int touch1Overdrive()
    {
        digitalWriteFast(m_dtaGpio.pinName, 0);
        LL_GPIO_SetPinMode(m_dtaGpio.gpio, m_dtaGpio.ll_pin, LL_GPIO_MODE_OUTPUT);

        /* speed up low-to-high transition */
        digitalWriteFast(m_dtaGpio.pinName, 1);
        LL_GPIO_SetPinMode(m_dtaGpio.gpio, m_dtaGpio.ll_pin, LL_GPIO_MODE_INPUT);

        return (digitalReadFast(m_dtaGpio.pinName) == LOW ? 0 : 1);
    }
#endif

    void initDtaGpio(unsigned pin, bool pullUp)
    {
        m_dtaGpio.pinName = digitalPinToPinName(pin);
        assert(m_dtaGpio.pinName != NC);

        m_dtaGpio.gpio = GPIO_PORT[STM_PORT(m_dtaGpio.pinName)];
        m_dtaGpio.ll_pin = STM_LL_GPIO_PIN(m_dtaGpio.pinName);

        pinMode(pin, (pullUp ? INPUT_PULLUP : INPUT));
        setupDtaGpio();
    }

#if CONFIG_PWR_CTRL_ENABLED
    void initPwrCtrlGpio(unsigned pin)
    {
        m_pwrCtrlGpio.pinName = digitalPinToPinName(pin);
        assert(m_pwrCtrlGpio.pinName != NC);

        m_pwrCtrlGpio.gpio = GPIO_PORT[STM_PORT(m_pwrCtrlGpio.pinName)];
        m_pwrCtrlGpio.ll_pin = STM_LL_GPIO_PIN(m_pwrCtrlGpio.pinName);

        pinMode(pin, OUTPUT);
        setupPwrCtrlGpio(true);
    }

    struct {
        PinName pinName;
        GPIO_TypeDef *gpio;
        uint32_t ll_pin;
    } m_pwrCtrlGpio;
#endif

    struct {
        PinName pinName;
        GPIO_TypeDef *gpio;
        uint32_t ll_pin;
    } m_dtaGpio;
};

#endif /* OWNG_ARDUINO_STM32 */
