/*
 * Firmware chẩn đoán Blue Pill (STM32F103, kể cả chip clone).
 * Không HAL, không FreeRTOS: chỉ thanh ghi. Mục đích: biết chip có chạy không,
 * thạch anh HSE 8 MHz có dao động không, PLL 72 MHz có khóa không.
 *
 * Kết quả:
 *   UART1 (PA9 TX, 38400 8N1, khớp module BLE của nhóm) in từng bước: "DIAG start", "HSE OK/FAIL", "PLL OK/FAIL", "alive n".
 *   Đèn PC13 (sáng ở mức thấp):
 *     3 lần nháy chậm lúc khởi động  -> chip chạy (HSI 8 MHz)
 *     sau đó nháy NHANH đều (5 Hz)    -> HSE + PLL 72 MHz đều tốt
 *     sau đó nháy 1 dài + 2 ngắn      -> HSE không dao động (thạch anh hỏng/thiếu)
 *     sau đó nháy 1 dài + 1 ngắn      -> HSE tốt nhưng PLL không khóa
 *
 * Build: tools/diag/build.ps1 -> tools/diag/build/diag.elf
 */
#include <stdint.h>

#define REG(addr) (*(volatile uint32_t *)(addr))

#define RCC_CR      REG(0x40021000)
#define RCC_CFGR    REG(0x40021004)
#define RCC_APB2ENR REG(0x40021018)
#define FLASH_ACR   REG(0x40022000)
#define GPIOA_CRH   REG(0x40010804)
#define GPIOC_CRH   REG(0x40011004)
#define GPIOC_BSRR  REG(0x40011010)
#define USART1_SR   REG(0x40013800)
#define USART1_DR   REG(0x40013804)
#define USART1_BRR  REG(0x40013808)
#define USART1_CR1  REG(0x4001380C)

static uint32_t cpu_hz = 8000000u;   /* HSI sau reset */

static void delay_ms(uint32_t ms)
{
    /* Vòng lặp khoảng 4 chu kỳ: đủ chính xác cho việc nháy đèn */
    volatile uint32_t n = ms * (cpu_hz / 4000u);
    while (n--) { }
}

static void led(int on) { GPIOC_BSRR = on ? (1u << (13 + 16)) : (1u << 13); }

static void blink(uint32_t on_ms, uint32_t off_ms)
{
    led(1); delay_ms(on_ms);
    led(0); delay_ms(off_ms);
}

static void uart_set_baud(void) { USART1_BRR = (cpu_hz + 19200u) / 38400u; }

static void putc_(char c)
{
    while (!(USART1_SR & (1u << 7))) { }   /* TXE */
    USART1_DR = (uint32_t)c;
}

static void puts_(const char *s) { while (*s) putc_(*s++); }

static void put_u32(uint32_t v)
{
    char b[11]; int i = 10; b[i] = 0;
    do { b[--i] = (char)('0' + v % 10u); v /= 10u; } while (v);
    puts_(&b[i]);
}

static void uart_flush(void) { while (!(USART1_SR & (1u << 6))) { } }   /* TC */

static int wait_bit(uint32_t bit_mask, volatile uint32_t *reg, uint32_t loops)
{
    while (loops--) if (*reg & bit_mask) return 1;
    return 0;
}

int main(void)
{
    RCC_APB2ENR |= (1u << 0) | (1u << 2) | (1u << 4) | (1u << 14);   /* AFIO, GPIOA, GPIOC, USART1 */

    GPIOC_CRH = (GPIOC_CRH & ~(0xFu << 20)) | (0x2u << 20);   /* PC13 output push-pull 2 MHz */
    GPIOA_CRH = (GPIOA_CRH & ~(0xFu << 4))  | (0xBu << 4);    /* PA9 AF push-pull 50 MHz     */
    led(0);

    uart_set_baud();
    USART1_CR1 = (1u << 13) | (1u << 3);                       /* UE, TE */

    puts_("\r\nDIAG start (HSI 8 MHz)\r\n");
    for (int i = 0; i < 3; i++) blink(300, 300);

    /* ---- HSE ---- */
    RCC_CR |= (1u << 16);                                       /* HSEON */
    int hse_ok = wait_bit(1u << 17, &RCC_CR, 2000000u);         /* HSERDY, khoảng 1 s */
    puts_(hse_ok ? "HSE OK\r\n" : "HSE FAIL (thach anh 8 MHz khong dao dong)\r\n");

    int pll_ok = 0;
    if (hse_ok) {
        /* Giống SystemClock_Config của firmware chính: HSE x9 = 72 MHz, APB1 /2, Flash 2 WS */
        FLASH_ACR = (FLASH_ACR & ~7u) | 2u | (1u << 4);
        RCC_CFGR = (RCC_CFGR & ~((0xFu << 18) | (1u << 16) | (7u << 8)))
                 | (7u << 18) | (1u << 16) | (4u << 8);         /* PLLMUL9, PLLSRC=HSE, PPRE1=/2 */
        RCC_CR |= (1u << 24);                                   /* PLLON */
        pll_ok = wait_bit(1u << 25, &RCC_CR, 2000000u);         /* PLLRDY */
        if (pll_ok) {
            uart_flush();
            RCC_CFGR = (RCC_CFGR & ~3u) | 2u;                   /* SW = PLL */
            while (((RCC_CFGR >> 2) & 3u) != 2u) { }
            cpu_hz = 72000000u;
            uart_set_baud();
        }
        puts_(pll_ok ? "PLL 72 MHz OK\r\n" : "PLL FAIL\r\n");
    }

    for (uint32_t n = 0;; n++) {
        puts_("alive "); put_u32(n);
        puts_(hse_ok ? (pll_ok ? "  HSE OK, PLL OK\r\n" : "  HSE OK, PLL FAIL\r\n") : "  HSE FAIL\r\n");
        if (hse_ok && pll_ok) {
            for (int i = 0; i < 5; i++) blink(100, 100);           /* 5 Hz trong 1 s */
        } else if (hse_ok) {
            blink(700, 200); blink(150, 950);                       /* dài + ngắn */
        } else {
            blink(700, 200); blink(150, 200); blink(150, 600);      /* dài + 2 ngắn */
        }
    }
}

/* ---- Khởi động tối thiểu ---- */
extern uint32_t _estack, _sidata, _sdata, _edata, _sbss, _ebss;

void Reset_Handler(void)
{
    uint32_t *src = &_sidata, *dst = &_sdata;
    while (dst < &_edata) *dst++ = *src++;
    for (dst = &_sbss; dst < &_ebss; ) *dst++ = 0;
    main();
    for (;;) { }
}

void Default_Handler(void)
{
    /* Lỗi cứng: đèn sáng đứng */
    led(1);
    for (;;) { }
}

__attribute__((section(".isr_vector"), used))
void (*const vector_table[16])(void) = {
    (void (*)(void))(&_estack),
    Reset_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    0, 0, 0, 0,
    Default_Handler, Default_Handler, 0, Default_Handler, Default_Handler,
};
