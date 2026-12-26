/* SPDX-License-Identifier: MIT
 * Velvet right: VCC-EXT supplies the TPS43. Use the board's control GPIO
 * and polarity, not the PWM backlight or the trackpad reset pin.
 */
#include <zephyr/drivers/gpio.h>
#include <zephyr/init.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/poweroff.h>
#include <hal/nrf_gpio.h>
#include <zmk/activity.h>
#include "../../drivers/input/iqs5xx.h"

#define TP_NODE DT_NODELABEL(tps43)
#define RAIL DT_PATH(ext_power)
#define RDY_PIN DT_GPIO_PIN(TP_NODE, rdy_gpios)

BUILD_ASSERT(!IS_ENABLED(CONFIG_ZMK_EXT_POWER), "Only one VCC-EXT owner is allowed");
BUILD_ASSERT(DT_PROP_LEN(RAIL, control_gpios) == 1);
BUILD_ASSERT(DT_SAME_NODE(DT_GPIO_CTLR(TP_NODE, rdy_gpios), DT_NODELABEL(gpio0)));
BUILD_ASSERT(DT_GPIO_FLAGS(TP_NODE, rdy_gpios) == GPIO_ACTIVE_HIGH);

static const struct gpio_dt_spec supply = GPIO_DT_SPEC_GET(RAIL, control_gpios);

static int velvet_supply_init(void)
{
    if (!gpio_is_ready_dt(&supply)) {
        return -ENODEV;
    }
    int ret = gpio_pin_configure_dt(&supply, GPIO_OUTPUT_ACTIVE);
    if (!ret) {
        k_msleep(DT_PROP_OR(RAIL, init_delay_ms, 0));
    }
    return ret;
}

/* Same priority and settling delay as ZMK ext_power_generic. No settings
 * restore or suspend callback can briefly cut power before System OFF. */
SYS_INIT(velvet_supply_init, POST_KERNEL, 81);

#if IS_ENABLED(CONFIG_POWEROFF)
FUNC_NORETURN void __real_sys_poweroff(void);
FUNC_NORETURN void __wrap_sys_poweroff(void);

FUNC_NORETURN void __wrap_sys_poweroff(void)
{
    const struct device *dev = DEVICE_DT_GET(TP_NODE);
    const struct iqs5xx_data *data = dev->data;
    (void)irq_lock();

    /* Leave the VCC-EXT GPIO driven throughout automatic sleep. The
     * trackpad PM callback has already selected LP2 before TWIM stopped.
     * Never arm a stuck RDY line or erase existing matrix wake sources. */
    if (zmk_activity_get_state() == ZMK_ACTIVITY_SLEEP && data->wake_ready) {
        nrf_gpio_cfg_input(RDY_PIN, NRF_GPIO_PIN_NOPULL);
        if (!nrf_gpio_pin_read(RDY_PIN)) {
            nrf_gpio_cfg_sense_input(RDY_PIN, NRF_GPIO_PIN_NOPULL,
                                     NRF_GPIO_PIN_SENSE_HIGH);
        }
    }
    __real_sys_poweroff();
}
#endif
