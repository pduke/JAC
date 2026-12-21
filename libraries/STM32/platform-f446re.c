/* JAC - Paul Duke - MIT. Direct register access, STM32F446RE (RM0390).
 * Nucleo 3.3 V supply, HSI 16 MHz /16 x360 /2 = 180 MHz.
 * APB1 /4 (45 MHz), APB2 /2 (90 MHz), TIM2 = 90 MHz (TIMPRE reset).
 * Native USB is not used; onboard ST-LINK VCP is USART2 PA2/PA3.
 */
#include "platform.h"
#include "jac-client.h"
#define REG(a) (*(volatile uint32_t *)(uintptr_t)(a))
#define RCC 0x40023800u
#define FLASH 0x40023c00u
#define PWR 0x40007000u
#define GPIOA 0x40020000u
#define USART2 0x40004400u
#define TIM2 0x40000000u
#define BIT(n) (1u<<(n))
#define RX_SIZE 256u
static volatile uint8_t rx[RX_SIZE];
static volatile uint8_t head,tail,dropping,poison;

static void clock_init(void) {
    REG(RCC+0x00)|=BIT(0);                     /* HSION */
    while (!(REG(RCC+0x00)&BIT(1))) {}
    REG(RCC+0x08)&=~3u;                        /* switch to HSI */
    while (REG(RCC+0x08)&12u) {}
    REG(RCC+0x00)&=~BIT(24);
    while (REG(RCC+0x00)&BIT(25)) {}
    REG(RCC+0x40)|=BIT(28);                    /* PWR APB1 clock */
    (void)REG(RCC+0x40);
    REG(PWR+0x00)|=3u<<14;                    /* voltage scale 1 */
    REG(RCC+0x04)=16u|(360u<<6)|(8u<<24)|(2u<<28); /* PLLM,N,Q,R; P=/2, HSI */
    REG(RCC+0x00)|=BIT(24);
    REG(PWR+0x00)|=BIT(16);                    /* over-drive */
    while (!(REG(PWR+0x04)&BIT(16))) {}
    REG(PWR+0x00)|=BIT(17);
    while (!(REG(PWR+0x04)&BIT(17))) {}
    while (!(REG(RCC+0x00)&BIT(25))) {}
    while (!(REG(PWR+0x04)&BIT(14))) {}
    REG(FLASH+0x00)=5u|BIT(8)|BIT(9)|BIT(10);  /* 5 WS, prefetch, I/D cache */
    while ((REG(FLASH+0x00)&15u)!=5u) {}
    REG(RCC+0x08)=(5u<<10)|(4u<<13);           /* APB1 /4, APB2 /2 */
    REG(RCC+0x08)|=2u;                        /* PLLP system clock */
    while ((REG(RCC+0x08)&12u)!=8u) {}
}
void platform_init(void) {
    clock_init();
    REG(RCC+0x30)|=BIT(0);                     /* GPIOA */
    (void)REG(RCC+0x30);
    REG(RCC+0x40)|=BIT(17)|BIT(0);             /* USART2, TIM2 */
    (void)REG(RCC+0x40);
    REG(GPIOA+0x20)=(REG(GPIOA+0x20)&~(0xffu<<8))|(0x77u<<8);
    REG(GPIOA+0x0c)=(REG(GPIOA+0x0c)&~(15u<<4))|(1u<<6); /* RX pull-up */
    REG(GPIOA+0x00)=(REG(GPIOA+0x00)&~(15u<<4))|(10u<<4);
    REG(USART2+0x0c)=0u;                       /* CR1, UE disabled */
    REG(USART2+0x10)=0u;                       /* CR2 */
    REG(USART2+0x14)=BIT(0);                   /* CR3 error interrupt */
    REG(USART2+0x08)=(F_CPU/4u+BAUD/2u)/BAUD;  /* BRR */
    (void)REG(USART2+0x00); (void)REG(USART2+0x04); /* SR then DR */
    REG(USART2+0x0c)=BIT(13)|BIT(2)|BIT(3)|BIT(5); /* UE, RE, TE, RXNEIE */
    REG(0xe000e104u)=BIT(38-32);               /* USART2 IRQ */
    REG(TIM2+0x00)=0;
    REG(TIM2+0x28)=0;
    REG(TIM2+0x2c)=0xffffffffu;
    REG(TIM2+0x14)=1;
    REG(TIM2+0x24)=0;
    REG(TIM2+0x00)=1;
    __asm__ volatile("cpsie i" ::: "memory");
}
uint32_t platform_ticks(void) { return REG(TIM2+0x24); }
void USART2_IRQHandler(void) {
    uint32_t status=REG(USART2+0x00);
    if (status&15u) {
        (void)REG(USART2+0x04);                 /* clear F4 errors: SR then DR */
        tail=head; poison=2; dropping=1;
        return;
    }
    if (!(status&BIT(5))) return;
    uint8_t c=(uint8_t)REG(USART2+0x04), next=(uint8_t)(head+1u);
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
    while (!(REG(USART2+0x00)&BIT(7))) {}
    REG(USART2+0x04)=ch;
    return 0;
}
