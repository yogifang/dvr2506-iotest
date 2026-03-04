/*
 * DVR2506 IO Test (RT-Thread/EOS)
 *
 * Goal: one command to validate the major board I/Os quickly.
 *
 * Usage (shell):
 *   dvr2506_iotest all
 *   dvr2506_iotest gpio out A 8 200
 *   dvr2506_iotest gpio in  A 9 200
 *   dvr2506_iotest uart uart1 115200 loopback
 *   dvr2506_iotest i2c i2c4
 *   dvr2506_iotest sd /mnt/sdcard
 *   dvr2506_iotest usb
 *
 * Notes
 * - UART loopback requires wiring TX<->RX of the selected UART.
 * - For GPIO, ports follow pinctrl_gpio.h: A..H,SIO,ADC,EIO
 * - Some tests depend on system configuration (DFS, USB stack, etc.).
 */

#define DBG_SECTION_NAME    "dvr2506_iotest"
#define DBG_LEVEL           DBG_LOG

#include <rtthread.h>
#include <rtdevice.h>
#include <string.h>
#include <stdlib.h>

#include "gpio/pinctrl.h"

/* Optional subsystems */
#ifdef RT_USING_I2C
#include <drivers/i2c.h>
#endif

#ifdef RT_USING_DFS
#include <dfs_fs.h>
#include <dfs_posix.h>
#endif

#ifndef ARRAY_SIZE
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#endif

/* ---------------- GPIO helpers ---------------- */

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
    rt_kprintf("DVR2506 IO Test\n");
    rt_kprintf("Usage:\n");
    rt_kprintf("  dvr2506_iotest all\n");
    rt_kprintf("  dvr2506_iotest gpio in|out <PORT> <PIN> [period_ms]\n");
    rt_kprintf("  dvr2506_iotest uart <uartX> <baud> loopback\n");
    rt_kprintf("  dvr2506_iotest i2c <i2cX>\n");
    rt_kprintf("  dvr2506_iotest sd [mount_path]\n");
    rt_kprintf("  dvr2506_iotest usb\n");
    rt_kprintf("\nExamples:\n");
    rt_kprintf("  dvr2506_iotest gpio out A 8 200\n");
    rt_kprintf("  dvr2506_iotest uart uart1 115200 loopback\n");
    rt_kprintf("  dvr2506_iotest i2c i2c4\n");
    rt_kprintf("  dvr2506_iotest sd /mnt/sdcard\n");
}

static int cmd_gpio(int argc, char **argv)
{
    const char *mode;
    const char *port_s;
    int pin_i;
    int period_ms = 200;
    enum gpio_port port;
    enum gpio_pin pin;
    struct pinctrl *pctrl;
    int gpio;

    if (argc < 5) {
        usage();
        return -RT_EINVAL;
    }

    mode = argv[2];
    port_s = argv[3];
    pin_i = atoi(argv[4]);
    if (argc >= 6)
        period_ms = atoi(argv[5]);
    if (period_ms <= 0) period_ms = 200;

    if (parse_port(port_s, &port) != 0) {
        rt_kprintf("Invalid PORT: %s\n", port_s);
        return -RT_EINVAL;
    }

    if (pin_i < 0 || pin_i >= (int)GPIO_PIN_NUM) {
        rt_kprintf("Invalid PIN: %d (0~%d)\n", pin_i, (int)GPIO_PIN_NUM - 1);
        return -RT_EINVAL;
    }
    pin = (enum gpio_pin)pin_i;

    pctrl = pinctrl_get("module0");
    if (!pctrl) {
        rt_kprintf("pinctrl_get(module0) failed. If your board uses another module name, adjust in code.\n");
        return -RT_ERROR;
    }

    gpio = pinctrl_gpio_request(pctrl, port, pin);
    if (gpio < 0) {
        rt_kprintf("pinctrl_gpio_request(%s,%d) failed: %d\n", port_s, pin_i, gpio);
        pinctrl_put(pctrl);
        return gpio;
    }

    if (!strcmp(mode, "out")) {
        int v = 0;
        if (pinctrl_gpio_direction_output(pctrl, gpio) != RT_EOK) {
            rt_kprintf("direction_output failed\n");
            goto out;
        }
        rt_kprintf("[GPIO] Toggle %s.%d every %d ms (Ctrl+C to stop if supported)\n", port_s, pin_i, period_ms);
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
        rt_kprintf("[GPIO] Read %s.%d every %d ms\n", port_s, pin_i, period_ms);
        while (1) {
            int v = pinctrl_gpio_get_value(pctrl, gpio);
            rt_kprintf("%s.%d = %d\n", port_s, pin_i, v);
            rt_thread_mdelay(period_ms);
        }
    } else {
        rt_kprintf("Invalid gpio mode: %s (use in|out)\n", mode);
    }

out:
    pinctrl_gpio_free(pctrl, gpio);
    pinctrl_put(pctrl);
    return RT_EOK;
}

/* ---------------- UART loopback ---------------- */

static int uart_loopback(const char *devname, int baud, int seconds)
{
    rt_device_t dev;
    struct serial_configure cfg = RT_SERIAL_CONFIG_DEFAULT;
    const char *pattern = "DVR2506_UART_LOOPBACK_0123456789\r\n";
    char rxbuf[128];
    int rx_total = 0;
    rt_tick_t deadline;

    dev = rt_device_find(devname);
    if (!dev) {
        rt_kprintf("[UART] device not found: %s\n", devname);
        return -RT_ERROR;
    }

    cfg.baud_rate = baud;
    /* 8N1 default */
    rt_device_control(dev, RT_DEVICE_CTRL_CONFIG, &cfg);

    if (rt_device_open(dev, RT_DEVICE_OFLAG_RDWR | RT_DEVICE_FLAG_INT_RX) != RT_EOK) {
        rt_kprintf("[UART] open failed: %s\n", devname);
        return -RT_ERROR;
    }

    rt_kprintf("[UART] Loopback test on %s @%d. Ensure TX<->RX are wired.\n", devname, baud);
    rt_device_write(dev, 0, pattern, rt_strlen(pattern));

    deadline = rt_tick_get() + rt_tick_from_millisecond(seconds * 1000);
    while (rt_tick_get() < deadline && rx_total < (int)sizeof(rxbuf) - 1) {
        int n = rt_device_read(dev, 0, &rxbuf[rx_total], sizeof(rxbuf) - 1 - rx_total);
        if (n > 0) {
            rx_total += n;
        } else {
            rt_thread_mdelay(10);
        }
    }
    rxbuf[rx_total] = '\0';

    rt_device_close(dev);

    if (rx_total == 0) {
        rt_kprintf("[UART] FAIL: no data received.\n");
        return -RT_ERROR;
    }

    if (strstr(rxbuf, "DVR2506_UART_LOOPBACK") == RT_NULL) {
        rt_kprintf("[UART] FAIL: received %d bytes but pattern mismatch:\n%s\n", rx_total, rxbuf);
        return -RT_ERROR;
    }

    rt_kprintf("[UART] PASS: received %d bytes.\n", rx_total);
    return RT_EOK;
}

static int cmd_uart(int argc, char **argv)
{
    const char *devname;
    int baud;

    if (argc < 5) {
        usage();
        return -RT_EINVAL;
    }

    devname = argv[2];
    baud = atoi(argv[3]);
    if (baud <= 0) baud = 115200;

    /* argv[4] expected "loopback" */
    if (strcmp(argv[4], "loopback")) {
        rt_kprintf("[UART] only loopback supported in this tool.\n");
        return -RT_EINVAL;
    }

    return uart_loopback(devname, baud, 2);
}

/* ---------------- I2C scan ---------------- */

static int cmd_i2c(int argc, char **argv)
{
#ifndef RT_USING_I2C
    rt_kprintf("[I2C] RT_USING_I2C not enabled.\n");
    return -RT_ENOSYS;
#else
    const char *busname;
    struct rt_i2c_bus_device *bus;
    int found = 0;

    if (argc < 3) {
        usage();
        return -RT_EINVAL;
    }

    busname = argv[2];
    bus = rt_i2c_bus_device_find(busname);
    if (!bus) {
        rt_kprintf("[I2C] bus not found: %s\n", busname);
        return -RT_ERROR;
    }

    rt_kprintf("[I2C] Scanning %s ...\n", busname);
    for (int addr = 0x03; addr <= 0x77; addr++) {
        struct rt_i2c_msg msg;
        rt_uint8_t dummy = 0;
        msg.addr  = addr;
        msg.flags = RT_I2C_WR;
        msg.buf   = &dummy;
        msg.len   = 0; /* address probe */

        int ret = rt_i2c_transfer(bus, &msg, 1);
        if (ret == 1) {
            rt_kprintf("  - found: 0x%02X\n", addr);
            found++;
        }
    }

    rt_kprintf("[I2C] Done. found=%d\n", found);
    return RT_EOK;
#endif
}

/* ---------------- SD card basic R/W ---------------- */

static int cmd_sd(int argc, char **argv)
{
#ifndef RT_USING_DFS
    rt_kprintf("[SD] RT_USING_DFS not enabled.\n");
    return -RT_ENOSYS;
#else
    const char *mnt = "/mnt/sdcard";
    char path[128];
    int fd;
    int i;
    static const char wpat[] = "DVR2506_SD_TEST_ABCDEFGHIJKLMNOPQRSTUVWXYZ\n";
    char rbuf[64];

    if (argc >= 3)
        mnt = argv[2];

    rt_snprintf(path, sizeof(path), "%s/%s", mnt, "dvr2506_iotest.txt");

    rt_kprintf("[SD] write/read test at %s\n", path);

    fd = open(path, O_CREAT | O_TRUNC | O_RDWR, 0);
    if (fd < 0) {
        rt_kprintf("[SD] FAIL: open(%s)\n", path);
        return -RT_ERROR;
    }

    for (i = 0; i < 128; i++) {
        if (write(fd, wpat, sizeof(wpat) - 1) != (int)(sizeof(wpat) - 1)) {
            rt_kprintf("[SD] FAIL: write\n");
            close(fd);
            return -RT_ERROR;
        }
    }

    lseek(fd, 0, SEEK_SET);
    rt_memset(rbuf, 0, sizeof(rbuf));
    if (read(fd, rbuf, sizeof(rbuf) - 1) <= 0) {
        rt_kprintf("[SD] FAIL: read\n");
        close(fd);
        return -RT_ERROR;
    }

    close(fd);

    if (rt_strncmp(rbuf, "DVR2506_SD_TEST_", 16) != 0) {
        rt_kprintf("[SD] FAIL: content mismatch: %s\n", rbuf);
        return -RT_ERROR;
    }

    rt_kprintf("[SD] PASS\n");
    return RT_EOK;
#endif
}

/* ---------------- USB basic check ---------------- */

static int cmd_usb(int argc, char **argv)
{
    (void)argc; (void)argv;
    rt_kprintf("[USB] Basic check depends on USB stack configuration.\n");
#ifdef RT_USING_USB_HOST
    rt_kprintf("[USB] RT_USING_USB_HOST enabled. Try: udisk_mount / list /mnt/udisk\n");
#else
    rt_kprintf("[USB] RT_USING_USB_HOST not enabled (or not detected at build time).\n");
#endif
    return RT_EOK;
}

/* ---------------- Main command ---------------- */

static long dvr2506_iotest(int argc, char **argv)
{
    if (argc < 2) {
        usage();
        return -RT_EINVAL;
    }

    if (!strcmp(argv[1], "gpio")) {
        return cmd_gpio(argc, argv);
    } else if (!strcmp(argv[1], "uart")) {
        return cmd_uart(argc, argv);
    } else if (!strcmp(argv[1], "i2c")) {
        return cmd_i2c(argc, argv);
    } else if (!strcmp(argv[1], "sd")) {
        return cmd_sd(argc, argv);
    } else if (!strcmp(argv[1], "usb")) {
        return cmd_usb(argc, argv);
    } else if (!strcmp(argv[1], "all")) {
        rt_kprintf("[ALL] Running: uart(uart1) + i2c(i2c4) + sd(/mnt/sdcard) + usb(hint)\n");
        cmd_uart(5, (char*[]){"dvr2506_iotest","uart","uart1","115200","loopback"});
        cmd_i2c(3, (char*[]){"dvr2506_iotest","i2c","i2c4"});
        cmd_sd(3, (char*[]){"dvr2506_iotest","sd","/mnt/sdcard"});
        cmd_usb(2, (char*[]){"dvr2506_iotest","usb"});
        rt_kprintf("[ALL] Done.\n");
        return RT_EOK;
    }

    usage();
    return -RT_EINVAL;
}

MSH_CMD_EXPORT(dvr2506_iotest, DVR2506 IO test: all|gpio|uart|i2c|sd|usb);
