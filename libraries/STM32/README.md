# JAC native STM32 client — development preview

December 21, 2026. Targets: NUCLEO-F303K8 (default) and NUCLEO-F446RE (initial hardware demonstration complete). No Arduino, HAL or Cube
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

The F303K8 board clock is internal 8 MHz HSI with PLL x16 after divide by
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

## NUCLEO-F446RE (Update 03)

Select `BOARD=stm32f446re` to build the same jcalc application using
the independent F4 register-level platform and linker map. The F303K8
platform source and default build remain unchanged. The F446RE operates
at nominal 180 MHz using internal 16 MHz HSI and PLL, voltage scale 1
and over-drive on the Nucleo 3.3 V supply. USART2 uses PA2/PA3 over
ST-LINK VCP, APB1 is 45 MHz and APB2 is 90 MHz. TIM2 runs at 90 MHz;
the shared application converts timer ticks using the target's timer
frequency, not CPU frequency. Flash is 512 KiB and main SRAM 128 KiB,
with the same bounded heap and minimum stack reservation. No native
USB or backup SRAM is used. Both target configurations passed host
tests in Compact and Verbose modes. The F446RE native ARM build,
ST-LINK programming, Linux console calculator, Info and 50-digit
benchmark were physically demonstrated; the -O3 result was 1.341422 ms.
See the calculator README for memory usage. Full key, reconnect and
wireless regression remain pending.
