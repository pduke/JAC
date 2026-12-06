# JAC native AVR C client

Paul Duke — MIT license. Initial development target: ATmega328P Nano with old bootloader, 16 MHz. ATmega168 is a second intended target; actual target compilation and hardware verification pending.

## Build and test

From this directory on Debian:

```sh
sudo apt install gcc-avr avr-libc binutils-avr avrdude
make test
make && make size
```

`make test` uses the host C compiler and simulated registers, flash access and interrupts. It checks driver and demo logic, not hardware timing. `make` builds a native ELF and HEX under `.build/`; no Arduino core or IDE is used. `make size` reports linked flash and static SRAM (not stack usage). `make library` builds the common core archive and optional UART object. `make clean` removes only local build output.

Disconnect JAC before upload. For the previously tested old Nano with FTDI:

```sh
make upload PORT=/dev/ttyUSB0
```

Defaults: `MCU=atmega328p F_CPU=16000000UL BAUD=115200 PROGRAMMER=arduino UPLOAD_BAUD=57600`. Override `UPLOAD_BAUD=115200` for a suitable newer bootloader. The upload target writes flash only, with no fuse operations. The bootloader baud is unrelated to the application baud. Confirm the actual serial port and bootloader before upload.

```sh
make MCU=atmega168 && make MCU=atmega168 size
```

Build directories are separated by MCU, clock, baud and buffer configuration. The 168 needs its own compiled HEX. Do not use the Nano upload defaults for a standalone ISP programmer; ISP setup and fuse configuration will be verified separately.

## UART transport

The maintained common source is in `../common/`. Link the archive with `jac-uart.o`, or provide your own `jac_write` and `jac_read` implementations instead. Include `jac-client.h` and, for the supplied driver, `jac-uart.h`. Call `jac_uart_init()` once before enabling global interrupts (`sei()`). Poll `jac_poll()` frequently from foreground code; callbacks must not reenter the receiver. All JAC calls are foreground-only. The driver owns USART0 and its RX interrupt, not any timer. TX polls UDRE and writes directly to UDR0; RX uses an ISR and a ring. There is no TX software queue, flow control, or dynamic allocation. UART format is 8N1. avr-libc setbaud selects normal/double speed; at 16 MHz and 115200 actual baud is about 117647 (+2.12%). Default tolerance is 3 percent; verify communication with the actual clock and adapter.

`JAC_UART_RX_SIZE=64` reserves 64 bytes (63 usable slots), configurable to powers of two from 2 through 256. The common parser independently uses `JAC_RX_SIZE=64` bytes including NUL. A full ring or UART framing, parity or hardware overrun error clears queued input and discards bytes through a clean LF (the overflow byte itself may be LF). The driver then feeds a synthetic invalid byte and LF to the common parser, causing a `JAC_ERROR` callback and cancellation of provisional fields. Unread valid lines may be lost; repeated errors may coalesce. No callback runs in the ISR. Applications should poll regularly and keep interrupt latency low; loss recovery cannot guarantee delivery. The driver reserves four additional static bytes for ring indices and recovery state. No stack usage estimate has been verified on AVR.

## Demo

Connect the JAC console at 115200 8N1, no flow control. The demo probes DATETIME once per second until a complete reply, then draws the existing Arduino smoke test screen. The counter increments each second, the button resets it, and the switch controls PB5 (Nano D13, DIP pin 19). CONNECT and DISCONNECT are intentionally ignored. Timer0 is configured for a 1 ms CTC interrupt and is owned by the demo only; supported clocks for this demo must divide exactly into a 1 ms tick at prescaler 64. UART RX/TX are PD0/PD1 (DIP pins 2/3). A standalone target needs the appropriate clock, power, reset, decoupling and logic-level UART adapter; no RS-232 voltage levels. No fuse or ISP settings are changed by the build.

This is the first development increment. Hardware measurements, ISP setup and a permanent distributable AVR package are deferred until Nano verification.
