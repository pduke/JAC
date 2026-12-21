/* JAC - Paul Duke - MIT. Cortex-M4 bare-metal reset and vector table. */
.syntax unified
.cpu cortex-m4
.thumb
.section .isr_vector,"a",%progbits
.align 9
.word _estack
.word Reset_Handler
.rept 14
.word Default_Handler
.endr
.rept 38
.word Default_Handler
.endr
.word USART2_IRQHandler
#ifdef JAC_STM32_F446RE
.rept 73
#else
.rept 43
#endif
.word Default_Handler
.endr

.section .text.Reset_Handler,"ax",%progbits
.global Reset_Handler
.thumb_func
Reset_Handler:
    cpsid i
    ldr r0, =0xe000ed88
    ldr r1, [r0]
    orr r1, r1, #0x00f00000
    str r1, [r0]
    dsb
    isb
    ldr r0, =0xe000ed08
    ldr r1, =0x08000000
    str r1, [r0]
    dsb
    isb
    ldr r0, =_sidata
    ldr r1, =_sdata
    ldr r2, =_edata
1:  cmp r1, r2
    bcs 2f
    ldr r3, [r0], #4
    str r3, [r1], #4
    b 1b
2:  ldr r1, =_sbss
    ldr r2, =_ebss
    movs r3, #0
3:  cmp r1, r2
    bcs 4f
    str r3, [r1], #4
    b 3b
4:  bl main
    b Default_Handler
.global Default_Handler
.thumb_func
Default_Handler:
    cpsid i
5:  b 5b
