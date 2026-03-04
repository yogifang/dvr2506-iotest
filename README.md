# dvr2506-iotest

Minimal, GitHub-friendly export of DVR2506 RT-Thread/EOS IO test utilities (without the full smart-car SDK / toolchains).

## Contents

- `dvr2506/rtthread/dvr2506_iotest.c` – unified IO test command (`dvr2506_iotest`)
- `dvr2506/rtthread/sa226_gpio_test.c` – interactive GPIO shell command (`sa226_gpio_test`)
- `dvr2506/README.md` – usage notes copied from the smart-car workspace
- `venus_eos_test_SConscript.patch` – patch showing how we wired these files into
  `venus/eos/bsp/lombo/drivers/test/SConscript` in the original SDK tree

## Notes

This repo intentionally does **not** include the smart-car SDK or any toolchains.
GitHub rejects large toolchain tarballs (>100MB) that exist in the upstream SDK history.
