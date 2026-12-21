/* JAC - Paul Duke - MIT. STM32F303K8 main SRAM; CCM reserved for later. */
ENTRY(Reset_Handler)
MEMORY {
 FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 64K
 RAM (rwx)   : ORIGIN = 0x20000000, LENGTH = 12K
}
_estack = ORIGIN(RAM) + LENGTH(RAM);
_stack_limit = _estack - 4K;
SECTIONS {
 .isr_vector : { KEEP(*(.isr_vector)) } > FLASH
 .text : { *(.text*) *(.rodata*) . = ALIGN(4); } > FLASH
 .ARM.extab : { *(.ARM.extab*) } > FLASH
 .ARM.exidx : { __exidx_start = .; *(.ARM.exidx*) __exidx_end = .; } > FLASH
 .data : {
   . = ALIGN(4); _sdata = .; *(.data*) . = ALIGN(4); _edata = .;
 } > RAM AT> FLASH
 _sidata = LOADADDR(.data);
 .bss (NOLOAD) : {
   . = ALIGN(4); _sbss = .; *(.bss*) *(COMMON) . = ALIGN(4); _ebss = .;
 } > RAM
 .heap (NOLOAD) : {
   . = ALIGN(8); _heap_start = .; . += 3K; _heap_end = .;
 } > RAM
 ASSERT(_heap_end <= _stack_limit, "Not enough SRAM for heap and minimum stack")
}
