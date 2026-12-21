# Native AVR TWI master driver

Paul Duke — MIT. Derived from the original libNoter TWI v1.2
(March 18, 2011), preserved unchanged in JAC 0.1.
This December 20, 2026 modernization retains asynchronous master transfers,
a caller-owned shared buffer, repeated START, and no dynamic allocation.

## Scope

The active driver supports master write, read, and write-then-read.
The original slave implementation remains archived; it is not part of this
increment. The new header is not a drop-in source-compatible replacement.
The driver owns the TWI peripheral/interrupt only. It does not own any timer,
configure GPIO pull-ups, or depend on JAC or the Arduino runtime.
It is built separately, so existing JAC firmware need not link it.

## Interface

`TWI_init(cpu_hz, bit_hz, buffer, capacity, timeout_ms, callback)`
configures the hardware with prescaler 1. The requested rate is rounded
down where necessary; unsupported divisors (TWBR below 10 or above 255)
and requests above 400 kHz are rejected. For our 16 MHz AVR and 100 kHz
bus, TWBR is 72. Use external pull-ups sized for the bus voltage and capacitance.

The application provides a persistent byte buffer and a non-NULL completion
callback `void callback(uint8_t address, TWI_result result, uint16_t read_bytes)`.
The callback receives the unshifted 7-bit target, the transaction result,
and the number of bytes actually read (including partial data on error).
The application must not modify or inspect the shared buffer until completion.

Supported foreground operations:

- `TWI_master_start_write(address, write_bytes, now_ms)`
- `TWI_master_start_read(address, read_bytes, now_ms)`
- `TWI_master_start_write_then_read(address, write_bytes, read_bytes, now_ms)`
- `TWI_busy()`
- `TWI_poll(now_ms)`

Addresses are unshifted ordinary 7-bit I2C addresses (0x08–0x77).
Lengths must be nonzero as applicable and fit the buffer; oversized requests
are rejected instead of silently truncated. In a combined transaction,
the write bytes start at offset zero, followed by a repeated START, and
the read bytes replace the write bytes starting at offset zero.
Call starts only in foreground and do not reinitialize while busy.
The interrupt handler advances the transaction; the foreground poll
observes STOP completion, enforces the deadline, and delivers callbacks
exactly once. The callback runs after the driver becomes idle and may
start another transfer. A successful start return means accepted, not
that the actual transfer succeeded.

Example of an RTC register read (foreground, with global interrupts enabled
and an application-supplied monotonic millisecond clock):

```c
static uint8_t twi_buffer[8];
static void rtc_complete(uint8_t addr, TWI_result result, uint16_t n)
{
    /* Inspect the received data only if result == TWI_SUCCESS and n == 7. */
    (void)addr; (void)result; (void)n;
}

/* Initialization, before starting transactions: */
TWI_init(16000000UL, 100000UL, twi_buffer, sizeof twi_buffer,
         20, rtc_complete);

/* Schedule one transaction when idle (check start result in real code): */
twi_buffer[0] = 0x00;
TWI_master_start_write_then_read(0x68, 1, 7, now_ms);

/* Regular foreground work: */
TWI_poll(now_ms);
jac_poll();  /* if the application uses JAC */
```

For the clock, use the application tick for both start and poll; a 20 ms
deadline is an initial design choice, not a tested electrical timing limit.
Unsigned tick subtraction handles 32-bit rollover.

## Failures

The driver reports busy and invalid submissions immediately without an
application callback. Accepted transfers complete with success, address NACK,
data NACK, arbitration lost, bus error, timeout, or unexpected status.
There is no implicit retry. On arbitration loss it releases its master
operation without issuing STOP. On other bus errors it requests STOP;
if STOP never clears, the timeout resets/releases the local peripheral.
There are no spin waits or application callbacks inside the ISR.
The foreground poll must run frequently for timeout and completion delivery;
a late poll that finds STOP already cleared treats that transaction as complete.
A peripheral physically holding SDA/SCL low may need bus recovery pulses,
reset or power cycling; this increment does not implement GPIO bus recovery.

## Build and verify

From the project root:

```sh
cd libraries/AVR &&
make test-twi &&
make twi-driver MCU=atmega328p F_CPU=16000000UL
```

`make test` includes the TWI host simulation. The mock tests exercise register
sequences and failure paths, not AVR interrupt timing or electrical behavior.
The optional object is produced under the existing configuration-specific
build directory. No existing example is linked to it yet.
Physical verification is the next step, with the DS3232N at 0x68 and the
SparkFun serial seven-segment display (expected factory address 0x71).
