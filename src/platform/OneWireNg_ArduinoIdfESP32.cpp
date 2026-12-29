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

#include "platform/OneWireNg_ArduinoIdfESP32.h"
#ifdef IDF_VER
# include "sdkconfig.h"
#endif

/*
 * There have been identified and described problems with ESP platforms (both
 * ESP8266 and ESP32) while defining IRAM (TIME_CRITICAL) routines inside header
 * files, resulting with "dangerous relocation: l32r: literal placed after use"
 * linking phase errors. The solution to avoid this type of errors is to define
 * the IRAMed routines in separate compilation unit.
 */
#if (defined(ARDUINO_ARCH_ESP32) || defined(IDF_VER)) && \
    !(defined(ARDUINO_ARCH_ESP8266) || defined(CONFIG_IDF_TARGET_ESP8266))
#include <assert.h>
#include "driver/gpio.h"
#include "soc/gpio_struct.h"
#include "platform/Platform_TimeCritical.h"

#define INPUT  0x01
#define OUTPUT 0x02
#define PULLUP 0x04

static void pinMode_(uint8_t pin, uint8_t mode)
{
    gpio_config_t conf = {
        .pin_bit_mask = (1ULL << pin),
        .mode = GPIO_MODE_DISABLE,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
#if SOC_GPIO_SUPPORT_PIN_HYS_FILTER
        .hys_ctrl_mode = GPIO_HYS_SOFT_DISABLE,
#endif
    };
    conf.mode = (gpio_mode_t)(mode & (INPUT | OUTPUT));
    if (mode & PULLUP) {
        conf.pull_up_en = GPIO_PULLUP_ENABLE;
    }
    gpio_config(&conf);
}

#ifndef GPIO_PIN_COUNT
# error "GPIO_PIN_COUNT not defined for this version of SDK"
#endif

#if (GPIO_PIN_COUNT <= 32)
# define REG_GPIO_IN_LO GPIO.in.val
# define REG_GPIO_OUT_SET_LO GPIO.out_w1ts.val
# define REG_GPIO_OUT_CLR_LO GPIO.out_w1tc.val
# define REG_GPIO_MOD_SET_LO GPIO.enable_w1ts.val
# define REG_GPIO_MOD_CLR_LO GPIO.enable_w1tc.val
#else
# if defined(CONFIG_IDF_TARGET_ESP32P4) || defined(CONFIG_IDF_TARGET_ESP32H4) || defined(CONFIG_IDF_TARGET_ESP32S31)
#  define REG_GPIO_IN_LO GPIO.in.val
#  define REG_GPIO_OUT_SET_LO GPIO.out_w1ts.val
#  define REG_GPIO_OUT_CLR_LO GPIO.out_w1tc.val
#  define REG_GPIO_MOD_SET_LO GPIO.enable_w1ts.val
#  define REG_GPIO_MOD_CLR_LO GPIO.enable_w1tc.val
# else
#  define REG_GPIO_IN_LO GPIO.in
#  define REG_GPIO_OUT_SET_LO GPIO.out_w1ts
#  define REG_GPIO_OUT_CLR_LO GPIO.out_w1tc
#  define REG_GPIO_MOD_SET_LO GPIO.enable_w1ts
#  define REG_GPIO_MOD_CLR_LO GPIO.enable_w1tc
# endif
# define REG_GPIO_IN_HI GPIO.in1.val
# define REG_GPIO_OUT_SET_HI GPIO.out1_w1ts.val
# define REG_GPIO_OUT_CLR_HI GPIO.out1_w1tc.val
# define REG_GPIO_MOD_SET_HI GPIO.enable1_w1ts.val
# define REG_GPIO_MOD_CLR_HI GPIO.enable1_w1tc.val
#endif

#define READ_GPIO(gs) \
    ((*gs.inReg & gs.bmsk) != 0)

#define WRITE0_GPIO(gs) \
    *gs.outClrReg = gs.bmsk

#define WRITE1_GPIO(gs) \
    *gs.outSetReg = gs.bmsk

#define WRITE_GPIO(gs, st) \
    if (st) WRITE1_GPIO(gs); \
    else WRITE0_GPIO(gs)

#define GPIO_AS_INPUT(gs) \
    *gs.modClrReg = gs.bmsk

#define GPIO_AS_OUTPUT(gs) \
    *gs.modSetReg = gs.bmsk

TIME_CRITICAL int OneWireNg_ArduinoIdfESP32::readDtaGpioIn()
{
    return READ_GPIO(m_dtaGpio);
}

TIME_CRITICAL void OneWireNg_ArduinoIdfESP32::setDtaGpioAsInput()
{
    GPIO_AS_INPUT(m_dtaGpio);
}

#if CONFIG_PWR_CTRL_ENABLED
TIME_CRITICAL void OneWireNg_ArduinoIdfESP32::writeGpioOut(
    int state, GpioType gpio)
{
    if (gpio == GPIO_DTA) {
        WRITE_GPIO(m_dtaGpio, state);
    } else {
        WRITE_GPIO(m_pwrCtrlGpio, state);
    }
}

TIME_CRITICAL void OneWireNg_ArduinoIdfESP32::setGpioAsOutput(
    int state, GpioType gpio)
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
TIME_CRITICAL void OneWireNg_ArduinoIdfESP32::writeGpioOut(int state)
{
    WRITE_GPIO(m_dtaGpio, state);
}

TIME_CRITICAL void OneWireNg_ArduinoIdfESP32::setGpioAsOutput(int state)
{
    WRITE_GPIO(m_dtaGpio, state);
    GPIO_AS_OUTPUT(m_dtaGpio);
}
#endif /* CONFIG_PWR_CTRL_ENABLED */

#if CONFIG_OVERDRIVE_ENABLED
TIME_CRITICAL int OneWireNg_ArduinoIdfESP32::touch1Overdrive()
{
    WRITE0_GPIO(m_dtaGpio);
    GPIO_AS_OUTPUT(m_dtaGpio);

    /* speed up low-to-high transition */
    WRITE1_GPIO(m_dtaGpio);
    GPIO_AS_INPUT(m_dtaGpio);

    return READ_GPIO(m_dtaGpio);
}
#endif

void OneWireNg_ArduinoIdfESP32::initDtaGpio(unsigned pin, bool pullUp)
{
    assert(GPIO_IS_VALID_GPIO((int)pin) && GPIO_IS_VALID_OUTPUT_GPIO((int)pin));

#if CONFIG_BITBANG_DELAY_CCOUNT
    /* retrieve CPU frequency (for clock-count bit-banging mode) */
    ccntUpdateCpuFreqMHz();
#endif

    if (pin < 32) {
        m_dtaGpio.bmsk = (uint32_t)(1UL << pin);
        m_dtaGpio.inReg = &REG_GPIO_IN_LO;
        m_dtaGpio.outSetReg = &REG_GPIO_OUT_SET_LO;
        m_dtaGpio.outClrReg = &REG_GPIO_OUT_CLR_LO;
        m_dtaGpio.modSetReg = &REG_GPIO_MOD_SET_LO;
        m_dtaGpio.modClrReg = &REG_GPIO_MOD_CLR_LO;
    }
#if (GPIO_PIN_COUNT > 32)
    else {
        m_dtaGpio.bmsk = (uint32_t)(1UL << (pin - 32));
        m_dtaGpio.inReg = &REG_GPIO_IN_HI;
        m_dtaGpio.outSetReg = &REG_GPIO_OUT_SET_HI;
        m_dtaGpio.outClrReg = &REG_GPIO_OUT_CLR_HI;
        m_dtaGpio.modSetReg = &REG_GPIO_MOD_SET_HI;
        m_dtaGpio.modClrReg = &REG_GPIO_MOD_CLR_HI;
    }
#endif
    pinMode_(pin, INPUT | (pullUp ? PULLUP : 0));
    setupDtaGpio();
}

#if CONFIG_PWR_CTRL_ENABLED
void OneWireNg_ArduinoIdfESP32::initPwrCtrlGpio(unsigned pin)
{
    assert(GPIO_IS_VALID_GPIO((int)pin) && GPIO_IS_VALID_OUTPUT_GPIO((int)pin));

    if (pin < 32) {
        m_pwrCtrlGpio.bmsk = (uint32_t)(1UL << pin);
        m_pwrCtrlGpio.outSetReg = &REG_GPIO_OUT_SET_LO;
        m_pwrCtrlGpio.outClrReg = &REG_GPIO_OUT_CLR_LO;
        m_pwrCtrlGpio.modSetReg = &REG_GPIO_MOD_SET_LO;
        m_pwrCtrlGpio.modClrReg = &REG_GPIO_MOD_CLR_LO;
    }
# if (GPIO_PIN_COUNT > 32)
    else {
        m_pwrCtrlGpio.bmsk = (uint32_t)(1UL << (pin - 32));
        m_pwrCtrlGpio.outSetReg = &REG_GPIO_OUT_SET_HI;
        m_pwrCtrlGpio.outClrReg = &REG_GPIO_OUT_CLR_HI;
        m_pwrCtrlGpio.modSetReg = &REG_GPIO_MOD_SET_HI;
        m_pwrCtrlGpio.modClrReg = &REG_GPIO_MOD_CLR_HI;
    }
# endif
    pinMode_(pin, OUTPUT);
    setupPwrCtrlGpio(true);
}
#endif /* CONFIG_PWR_CTRL_ENABLED */

#undef GPIO_AS_OUTPUT
#undef GPIO_AS_INPUT
#undef WRITE_GPIO
#undef WRITE1_GPIO
#undef WRITE0_GPIO
#undef READ_GPIO

#undef PULLUP
#undef OUTPUT
#undef INPUT

#endif /* ESP32 */
