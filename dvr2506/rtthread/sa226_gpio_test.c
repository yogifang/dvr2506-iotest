/*
 * SA226 GPIO simple test
 *
 * Build-time requirement: enable LOMBO_TEST & LOMBO_TEST_GPIO so pinctrl subsystem is available.
 * Runtime: in the RT-Thread shell, run:
 *   sa226_gpio_test out A 8 200    # toggle GPIOA8 every 200ms
 *   sa226_gpio_test in  SIO 3 100  # read GPIOSIO3 every 100ms
 *
 * Ports: A B C D E F G H SIO ADC EIO
 */

#define DBG_SECTION_NAME    "sa226_gpio_test"
#define DBG_LEVEL           DBG_LOG

#include <rtthread.h>
#include <string.h>
#include <stdlib.h>

#include "gpio/pinctrl.h"

static int parse_port(const char *s, enum gpio_port *out)
{
    if (!s || !out) return -1;

    if (!strcmp(s, "A"))   { *out = GPIO_PORT_A; return 0; }
    if (!strcmp(s, "B"))   { *out = GPIO_PORT_B; return 0; }
    if (!strcmp(s, "C"))   { *out = GPIO_PORT_C; return 0; }
    if (!strcmp(s, "D"))   { *out = GPIO_PORT_D; return 0; }
    if (!strcmp(s, "E"))   { *out = GPIO_PORT_E; return 0; }
    if (!strcmp(s, "F"))   { *out = GPIO_PORT_F; return 0; }
    if (!strcmp(s, "G"))   { *out = GPIO_PORT_G; return 0; }
    if (!strcmp(s, "H"))   { *out = GPIO_PORT_H; return 0; }
    if (!strcmp(s, "SIO")) { *out = GPIO_PORT_SIO; return 0; }
    if (!strcmp(s, "ADC")) { *out = GPIO_PORT_ADC; return 0; }
    if (!strcmp(s, "EIO")) { *out = GPIO_PORT_EIO; return 0; }

    return -1;
}

static void usage(void)
{
    rt_kprintf("Usage:\n");
    rt_kprintf("  sa226_gpio_test out <PORT> <PIN> [period_ms]\n");
    rt_kprintf("  sa226_gpio_test in  <PORT> <PIN> [period_ms]\n");
    rt_kprintf("Example:\n");
    rt_kprintf("  sa226_gpio_test out A 8 200\n");
    rt_kprintf("  sa226_gpio_test in SIO 3 100\n");
}

static long sa226_gpio_test(int argc, char **argv)
{
    const char *mode;
    const char *port_s;
    int pin_i;
    int period_ms = 200;
    enum gpio_port port;
    enum gpio_pin pin;
    struct pinctrl *pctrl;
    int gpio;

    if (argc < 4) {
        usage();
        return -1;
    }

    mode = argv[1];
    port_s = argv[2];
    pin_i = atoi(argv[3]);
    if (argc >= 5)
        period_ms = atoi(argv[4]);
    if (period_ms <= 0)
        period_ms = 200;

    if (parse_port(port_s, &port) != 0) {
        rt_kprintf("Invalid PORT: %s\n", port_s);
        usage();
        return -1;
    }

    if (pin_i < 0 || pin_i >= (int)GPIO_PIN_NUM) {
        rt_kprintf("Invalid PIN: %d (0~%d)\n", pin_i, (int)GPIO_PIN_NUM - 1);
        return -1;
    }
    pin = (enum gpio_pin)pin_i;

    pctrl = pinctrl_get("module0");
    if (!pctrl) {
        rt_kprintf("pinctrl_get(module0) failed. Check your pinctrl module name.\n");
        return -1;
    }

    gpio = pinctrl_gpio_request(pctrl, port, pin);
    if (gpio < 0) {
        rt_kprintf("pinctrl_gpio_request(%s,%d) failed: %d\n", port_s, pin_i, gpio);
        pinctrl_put(pctrl);
        return -1;
    }

    if (!strcmp(mode, "out")) {
        int v = 0;
        if (pinctrl_gpio_direction_output(pctrl, gpio) != RT_EOK) {
            rt_kprintf("direction_output failed\n");
            goto out;
        }
        rt_kprintf("Toggling %s.%d every %d ms (Ctrl+C to stop if supported)\n", port_s, pin_i, period_ms);
        while (1) {
            v ^= 1;
            pinctrl_gpio_set_value(pctrl, gpio, v);
            rt_thread_mdelay(period_ms);
        }
    } else if (!strcmp(mode, "in")) {
        if (pinctrl_gpio_direction_input(pctrl, gpio) != RT_EOK) {
            rt_kprintf("direction_input failed\n");
            goto out;
        }
        rt_kprintf("Reading %s.%d every %d ms\n", port_s, pin_i, period_ms);
        while (1) {
            int v = pinctrl_gpio_get_value(pctrl, gpio);
            rt_kprintf("%s.%d = %d\n", port_s, pin_i, v);
            rt_thread_mdelay(period_ms);
        }
    } else {
        rt_kprintf("Invalid mode: %s (use in|out)\n", mode);
        usage();
    }

out:
    pinctrl_gpio_free(pctrl, gpio);
    pinctrl_put(pctrl);
    return 0;
}

MSH_CMD_EXPORT(sa226_gpio_test, SA226 GPIO test: in/out <PORT> <PIN> [period_ms]);
