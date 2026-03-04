# DVR2506 (SA226 / smart-car) Project Notes

This folder is **project-level** integration for the DVR2506 board.

Design choice (per request): **Do not modify** `venus/device/.../boards/*`.
Instead, keep DVR2506-specific code/docs under `smart-car/dvr2506/` and
wire it into the EOS/RT-Thread build via existing test SConscripts.

## RT-Thread / EOS IO test

Source location:
- `dvr2506/rtthread/dvr2506_iotest.c`
- `dvr2506/rtthread/sa226_gpio_test.c`

Build wiring:
- `venus/eos/bsp/lombo/drivers/test/SConscript` includes these sources.
  - `sa226_gpio_test.c` is compiled when `LOMBO_TEST_GPIO` is enabled.
  - `dvr2506_iotest.c` is compiled as part of the `test` group (requires `LOMBO_TEST`).

### Commands (on target shell)

#### 1) One-shot main flow (recommended)

UART loopback is acceptable/expected for UART test.

```sh
# Runs: uart(uart1 loopback) + i2c(i2c4 scan) + sd(/mnt/sdcard R/W) + usb(hint)
dvr2506_iotest all
```

#### 2) UART loopback

Requires **wiring TX<->RX** for the selected UART.

```sh
dvr2506_iotest uart uart1 115200 loopback
```

Notes:
- `uart0` is often the console; avoid testing it unless you use a release/non-console build.

#### 3) I2C scan

I2C buses are registered as `i2c%d` by `rt_hw_i2c_init()`.
Example:

```sh
dvr2506_iotest i2c i2c4
```

#### 4) SD card read/write smoke test

Default SD mount path in this SDK is:
- `/mnt/sdcard`

```sh
dvr2506_iotest sd /mnt/sdcard
```

This writes/reads a small test file:
- `dvr2506_iotest.txt`

#### 5) GPIO quick test

```sh
# Toggle output A.8 every 200ms
dvr2506_iotest gpio out A 8 200

# Read input A.9 every 200ms
dvr2506_iotest gpio in A 9 200
```

Ports follow `venus/eos/bsp/lombo/drivers/gpio/pinctrl_gpio.h`:
- `A B C D E F G H SIO ADC EIO`

### Important board-specific TODO

Both `sa226_gpio_test` and `dvr2506_iotest` currently call:

- `pinctrl_get("module0")`

If the actual pinctrl module name differs on your target, update the code accordingly.

## Kconfig switches (summary)

These features are gated by:
- `LOMBO_TEST`
- `LOMBO_TEST_GPIO`
- `LOMBO_TEST_UART`
- `LOMBO_TEST_I2C`
- `LOMBO_TEST_SDC`

Exact enabling method depends on your existing build flow for the chosen SDK board.

## Git history

Relevant commits in this workspace:
- `c042c5ea` Add DVR2506 IO test command for RT-Thread/EOS
- `566268c2` Move DVR2506 RT-Thread IO tests under dvr2506/ directory
