# JAC native STM32 client — development preview

December 21, 2026. Initial target: NUCLEO-F303K8. No Arduino, HAL or Cube
framework is required. The example uses the unchanged shared JAC C client and
the existing calculator engine. The first hardware demonstration is
[jcalc-stm32](examples/jcalc-stm32/README.md); this is not yet a released
STM32 client distribution.

Platform source is separated from the calculator: startup/vector table,
linker memory map, RCC, GPIO, TIM2, interrupt-driven USART2 receiver and
blocking transmitter. The JAC core retains its fixed storage and streaming
protocol, with no dynamic allocation. Newlib decimal parsing and formatting
in the calculator may use an internal heap, bounded to 3 KiB by the linker
and _sbrk; there is a separate minimum 4 KiB stack. No settings or persisted
storage are implemented. The first version leaves 4 KiB of CCM unused.

The default board clock is internal 8 MHz HSI with PLL x16 after divide by
two, nominal 64 MHz; no solder bridges need to be changed. HSI accuracy
limits UART and benchmark timing accuracy (not a calibrated clock). The
72 MHz maximum requires a suitable external clock arrangement.

Build dependencies (Debian 12):
`gcc-arm-none-eabi`, `binutils-arm-none-eabi`,
`libnewlib-arm-none-eabi`, `stlink-tools`. See the example README for
commands and initial acceptance. The ARM build, flash programming,
Linux console connection, calculator, Info, and 50-digit benchmark have
been demonstrated on the actual Nucleo board. The default -Os build
remains unchanged; the -O3 experiment produced a 4.130875 ms observed
benchmark. Further transport and release regression are pending. The nine
existing distribution packages remain unchanged.
