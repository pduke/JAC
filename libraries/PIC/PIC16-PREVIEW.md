# PIC16F18446 compile-only feasibility test (Update 09)

The existing scientific calculator engine, integer pi spigot, JAC
core and UI remain intact. The alternate PIC16 platform adds EUSART1
interrupt reception, a 128-byte ring (PIC18 uses 256), transmission
and nominal 1 MHz Timer0 timing. Only hardware information strings
are selected by the PIC16 target. This test does not configure PPS
or configuration fuses; the output is not intended for programming.
The existing PIC18 target and jpic programmer are unchanged.

Build on the Debian development system:

```sh
cd ~/Documents/WebSites/gethub/JAC/libraries/PIC &&
make test &&
make pic16 OPT=-Os
```

The installed PIC16F1xxxx_DFP is found under /opt/microchip/packs.
If absent, install the correct device family pack or set PIC16_DFP
to its xc8 directory. XC8 4.00 is required as in the PIC18 build.

Record the linker's memory summary or any failure, including bank
allocation errors. PIC16F18446 has 16384 14-bit program words and
2048 bytes of RAM. Do not compare word counts directly with PIC18
byte counts. Do not remove features to make the first build fit.

Host engine, verbose and compact PIC18 integration tests passed.
Native PIC16 compilation and hardware verification are pending.
