/* SPDX-License-Identifier: MIT */
#include <errno.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/init.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/poweroff.h>

#if IS_ENABLED(CONFIG_ZMK_DISPLAY)
BUILD_ASSERT(CONFIG_DISPLAY_INIT_PRIORITY > 82, "Power the LCD before LS0XX init");
BUILD_ASSERT(!IS_ENABLED(CONFIG_ZMK_BACKLIGHT), "P1.13 is an LDO enable");
static const struct gpio_dt_spec lcd_supply =
    GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), display_power_gpios);

static int velvet_display_power_init(void)
{
    if (!gpio_is_ready_dt(&lcd_supply)) {
        return -ENODEV;
    }
    int ret = gpio_pin_configure_dt(&lcd_supply, GPIO_OUTPUT_ACTIVE);
    if (!ret) {
        /* Let the rail settle before the driver's first clear and VCOM. */
        k_msleep(10);
    }
    return ret;
}

SYS_INIT(velvet_display_power_init, POST_KERNEL, 82);
#endif

#if IS_ENABLED(CONFIG_POWEROFF)
#if IS_ENABLED(CONFIG_ZMK_TPS43) && IS_ENABLED(CONFIG_INPUT_AZOTEQ_IQS5XX)
void velvet_arm_trackpad_wake(void);
#endif

FUNC_NORETURN void __real_sys_poweroff(void);
FUNC_NORETURN void __wrap_sys_poweroff(void);

FUNC_NORETURN void __wrap_sys_poweroff(void)
{
    /* Both halves enter here only after device suspend succeeds. Do not
     * cut power on idle or on an aborted suspend. System OFF wakes by reset. */
    (void)irq_lock();
#if IS_ENABLED(CONFIG_ZMK_DISPLAY)
    (void)gpio_pin_set_dt(&lcd_supply, 0);
#endif
#if IS_ENABLED(CONFIG_ZMK_TPS43) && IS_ENABLED(CONFIG_INPUT_AZOTEQ_IQS5XX)
    velvet_arm_trackpad_wake();
#endif
    __real_sys_poweroff();
}
#endif
