/* JAC - Paul Duke - MIT. Direct register access, STM32F303K8 (RM0316).
 * Default Nucleo oscillator configuration: HSI/2 x16 = 64 MHz;
 * APB1 /2, APB2 /1. TIM2 clock = 64 MHz. USART2 = 32 MHz.
 */
#include "platform.h"
#include "jac-client.h"
#define REG(a) (*(volatile uint32_t *)(uintptr_t)(a))
#define RCC 0x40021000u
#define FLASH 0x40022000u
#define GPIOA 0x48000000u
#define USART2 0x40004400u
#define TIM2 0x40000000u
#define BIT(n) (1u<<(n))
#define RX_SIZE 256u
static volatile uint8_t rx[RX_SIZE];
static volatile uint8_t head,tail,dropping,poison;

static void clock_init(void) {
    REG(RCC+0x00)|=BIT(0);                       /* HSION */
    while (!(REG(RCC+0x00)&BIT(1))) {}
    REG(RCC+0x04)&=~3u;                         /* switch to HSI first */
    while (REG(RCC+0x04)&12u) {}
    REG(RCC+0x00)&=~BIT(24);                    /* PLL OFF */
    while (REG(RCC+0x00)&BIT(25)) {}
    REG(FLASH+0x00)=BIT(4)|2u;                  /* prefetch + two WS */
    REG(RCC+0x04)=(4u<<8)|(14u<<18);            /* APB1 /2, HSI/2, PLL x16 */
    REG(RCC+0x00)|=BIT(24);
    while (!(REG(RCC+0x00)&BIT(25))) {}
    REG(RCC+0x04)|=2u;
    while ((REG(RCC+0x04)&12u)!=8u) {}
}
void platform_init(void) {
    clock_init();
    REG(RCC+0x14)|=BIT(17);                    /* GPIOA */
    REG(RCC+0x1c)|=BIT(17)|BIT(0);             /* USART2 and TIM2 */
    (void)REG(RCC+0x1c);
    /* Alternate function 7, PA2 TX and PA15 RX; retain SWD pins. */
    REG(GPIOA+0x20)=(REG(GPIOA+0x20)&~(15u<<8))|(7u<<8);
    REG(GPIOA+0x24)=(REG(GPIOA+0x24)&~(15u<<28))|(7u<<28);
    REG(GPIOA+0x0c)=(REG(GPIOA+0x0c)&~((3u<<4)|(3u<<30)))|(1u<<30);
    REG(GPIOA+0x00)=(REG(GPIOA+0x00)&~((3u<<4)|(3u<<30)))|(2u<<4)|(2u<<30);
    REG(USART2+0x00)=0u;
    REG(USART2+0x04)=0u;
    REG(USART2+0x08)=BIT(0);                   /* error interrupts */
    REG(USART2+0x0c)=(F_CPU/2u+BAUD/2u)/BAUD;  /* oversampling 16 */
    REG(USART2+0x20)=15u;                      /* clear errors */
    REG(USART2+0x00)=BIT(0)|BIT(2)|BIT(3)|BIT(5);
    REG(0xe000e104u)=BIT(38-32);               /* NVIC USART2 IRQ 38 */
    REG(TIM2+0x00)=0;
    REG(TIM2+0x28)=0;                          /* prescaler */
    REG(TIM2+0x2c)=0xffffffffu;                /* ARR */
    REG(TIM2+0x14)=1;                          /* update */
    REG(TIM2+0x24)=0;                          /* CNT */
    REG(TIM2+0x00)=1;
    __asm__ volatile("cpsie i" ::: "memory");
}
uint32_t platform_ticks(void) { return REG(TIM2+0x24); }
void USART2_IRQHandler(void) {
    uint32_t status=REG(USART2+0x1c);
    if (status&15u) {
        if (status&BIT(5)) (void)REG(USART2+0x24);
        REG(USART2+0x20)=status&15u;
        tail=head; poison=2; dropping=1;
        return;
    }
    if (!(status&BIT(5))) return;
    uint8_t c=(uint8_t)REG(USART2+0x24), next=(uint8_t)(head+1u);
    if (dropping) { if (c=='\n') dropping=0; }
    else if (next==tail) { tail=head; poison=2; dropping=c!='\n'; }
    else { rx[head]=c; head=next; }
}
int jac_read(void) {
    uint32_t saved;
    __asm__ volatile("mrs %0, primask\n cpsid i" : "=r"(saved) :: "memory");
    int result=-1;
    if (poison) { result=poison==2?0:'\n'; --poison; }
    else if (head!=tail) { result=rx[tail]; ++tail; }
    __asm__ volatile("msr primask, %0" :: "r"(saved) : "memory");
    return result;
}
int jac_write(uint8_t ch) {
    while (!(REG(USART2+0x1c)&BIT(7))) {}
    REG(USART2+0x28)=ch;
    return 0;
}
