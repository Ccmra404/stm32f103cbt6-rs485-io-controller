#include "stm32f103xb.h"
#include <stdint.h>
#include <stdbool.h>

extern uint32_t Image$$RW_IRAM1$$Base;
extern uint32_t Image$$RW_IRAM1$$RW$$Length;
extern uint32_t Load$$RW_IRAM1$$Base;
extern uint32_t Image$$RW_IRAM1$$ZI$$Base;
extern uint32_t Image$$RW_IRAM1$$ZI$$Length;
extern uint32_t Image$$ARM_LIB_STACKHEAP$$ZI$$Limit;

#define SRAM_TOP ((uint32_t)0x20005000)

static volatile uint32_t g_ms = 0;
static uint32_t g_sysclk_hz = 8000000U;
static bool g_hse_ok = false;

void SysTick_Handler(void) { g_ms++; }
void Default_Handler(void) { while (1) {} }

static void copy_sections(void) {
    uint32_t *src = &Load$$RW_IRAM1$$Base;
    uint32_t *dst = &Image$$RW_IRAM1$$Base;
    uint32_t rw_len = (uint32_t)&Image$$RW_IRAM1$$RW$$Length / 4U;
    while (rw_len--) *dst++ = *src++;
    uint32_t *zi = &Image$$RW_IRAM1$$ZI$$Base;
    uint32_t zi_len = (uint32_t)&Image$$RW_IRAM1$$ZI$$Length / 4U;
    while (zi_len--) *zi++ = 0U;
}

int main(void);

void Reset_Handler(void) {
    copy_sections();
    main();
    while (1) {}
}

__attribute__((section("RESET"), used))
const uint32_t vector_table[64] = {
    SRAM_TOP,
    (uint32_t)Reset_Handler,
    (uint32_t)Default_Handler, // NMI
    (uint32_t)Default_Handler, // HardFault
    (uint32_t)Default_Handler, // MemManage
    (uint32_t)Default_Handler, // BusFault
    (uint32_t)Default_Handler, // UsageFault
    0, 0, 0, 0,
    (uint32_t)Default_Handler, // SVCall
    (uint32_t)Default_Handler, // DebugMon
    0,
    (uint32_t)Default_Handler, // PendSV
    (uint32_t)SysTick_Handler, // SysTick
};

typedef struct {
    GPIO_TypeDef *port;
    uint8_t pin;
} pin_t;

static const pin_t k_in_pins[6] = {
    {GPIOB, 5}, {GPIOB, 6}, {GPIOB, 7}, {GPIOB, 8}, {GPIOB, 9}, {GPIOC, 13}
};

static const pin_t k_out_pins[12] = {
    {GPIOA, 11}, {GPIOA, 8},  {GPIOB, 15}, {GPIOB, 14},
    {GPIOB, 13}, {GPIOB, 12}, {GPIOB, 1},  {GPIOB, 0},
    {GPIOA, 7},  {GPIOA, 6},  {GPIOA, 5},  {GPIOA, 4}
};

static uint16_t g_out_mask = 0; // bit i = 1 -> OUT(i+1) ON (low level)

static void gpio_cfg(GPIO_TypeDef *p, uint8_t pin, uint32_t mode_cnf) {
    volatile uint32_t *cr = (pin < 8) ? &p->CRL : &p->CRH;
    uint32_t shift = (pin & 7U) * 4U;
    *cr = (*cr & ~(0xFU << shift)) | ((mode_cnf & 0xFU) << shift);
}

static void clock_init(void) {
    RCC->CR |= RCC_CR_HSEON;
    for (volatile uint32_t t = 0; t < 200000U; t++) {
        if (RCC->CR & RCC_CR_HSERDY) { g_hse_ok = true; break; }
    }
    if (g_hse_ok) {
        FLASH->ACR = FLASH_ACR_PRFTBE | FLASH_ACR_LATENCY_2;
        RCC->CFGR = RCC_CFGR_HPRE_DIV1 | RCC_CFGR_PPRE2_DIV1 | RCC_CFGR_PPRE1_DIV2 |
                    RCC_CFGR_PLLSRC | RCC_CFGR_PLLMULL9 | RCC_CFGR_ADCPRE_DIV6;
        RCC->CR |= RCC_CR_PLLON;
        while (!(RCC->CR & RCC_CR_PLLRDY)) {}
        RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
        while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) {}
        g_sysclk_hz = 72000000U;
    } else {
        g_sysclk_hz = 8000000U;
    }
    SysTick_Config(g_sysclk_hz / 1000U);
}

static void io_init(void) {
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN |
                    RCC_APB2ENR_IOPCEN | RCC_APB2ENR_AFIOEN;

    // 1. Safe-off all 12 high-side outputs BEFORE enabling output mode (active-low -> ODR=1 off)
    for (int i = 0; i < 12; i++) {
        k_out_pins[i].port->BSRR = (1U << k_out_pins[i].pin);
        gpio_cfg(k_out_pins[i].port, k_out_pins[i].pin, 0x2U); // Push-pull 2MHz
    }

    // 2. Heartbeat LED3 on PA12 (active-low -> start off)
    GPIOA->BSRR = (1U << 12);
    gpio_cfg(GPIOA, 12, 0x2U);

    // 3. 6x Digital Inputs IN1..IN6 (pull-up, active-low)
    for (int i = 0; i < 6; i++) {
        gpio_cfg(k_in_pins[i].port, k_in_pins[i].pin, 0x8U);
        k_in_pins[i].port->BSRR = (1U << k_in_pins[i].pin);
    }

    // 4. 4x Analog Inputs AD1..AD4 on PA0..PA3
    for (int i = 0; i < 4; i++) gpio_cfg(GPIOA, (uint8_t)i, 0x0U);

    // 5. RS485 DE/RE on PB2 (default 0 = RX)
    GPIOB->BRR = (1U << 2);
    gpio_cfg(GPIOB, 2, 0x2U);
}

static void usart_init(void) {
    RCC->APB2ENR |= RCC_APB2ENR_USART1EN;
    RCC->APB1ENR |= RCC_APB1ENR_USART3EN;

    // USART1: PA9=TX (AF PP 50MHz), PA10=RX (input pull-up)
    gpio_cfg(GPIOA, 9,  0xBU);
    gpio_cfg(GPIOA, 10, 0x8U);
    GPIOA->BSRR = (1U << 10);
    USART1->BRR = (uint16_t)(g_sysclk_hz / 115200U); // APB2 = SYSCLK
    USART1->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE;

    // USART3: PB10=TX (AF PP 50MHz), PB11=RX (input pull-up)
    gpio_cfg(GPIOB, 10, 0xBU);
    gpio_cfg(GPIOB, 11, 0x8U);
    GPIOB->BSRR = (1U << 11);
    uint32_t apb1_hz = g_hse_ok ? (g_sysclk_hz / 2U) : g_sysclk_hz;
    USART3->BRR = (uint16_t)(apb1_hz / 115200U);
    USART3->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE;
}

static void adc_init(void) {
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;
    ADC1->CR2 = ADC_CR2_ADON;
    for (volatile int d = 0; d < 1000; d++) {}
    ADC1->CR2 |= ADC_CR2_CAL;
    while (ADC1->CR2 & ADC_CR2_CAL) {}
}

static uint16_t adc_read(uint8_t ch) {
    ADC1->SQR1 = 0;
    ADC1->SQR3 = ch & 0x1FU;
    ADC1->SMPR2 = (0x5U << (ch * 3U)); // 55.5 cycles
    ADC1->CR2 |= ADC_CR2_ADON;
    while (!(ADC1->SR & ADC_SR_EOC)) {}
    return (uint16_t)(ADC1->DR & 0xFFFU);
}

static void u1_putc(char c) {
    while (!(USART1->SR & USART_SR_TXE)) {}
    USART1->DR = (uint8_t)c;
}

static void u1_puts(const char *s) {
    while (*s) {
        if (*s == '\n') u1_putc('\r');
        u1_putc(*s++);
    }
}

static void u1_putu(uint32_t v) {
    char buf[12];
    int n = 0;
    if (v == 0) { u1_putc('0'); return; }
    while (v) { buf[n++] = (char)('0' + (v % 10U)); v /= 10U; }
    while (n--) u1_putc(buf[n]);
}

static void rs485_send(const char *s) {
    GPIOB->BSRR = (1U << 2); // DE/RE = HIGH (TX)
    for (volatile int d = 0; d < 200; d++) {}
    while (*s) {
        while (!(USART3->SR & USART_SR_TXE)) {}
        USART3->DR = (uint8_t)(*s++);
    }
    while (!(USART3->SR & USART_SR_TC)) {}
    GPIOB->BRR = (1U << 2);  // DE/RE = LOW (RX)
}

static void apply_outputs(uint16_t mask) {
    g_out_mask = mask & 0x0FFFU;
    for (int i = 0; i < 12; i++) {
        if (g_out_mask & (1U << i)) k_out_pins[i].port->BRR  = (1U << k_out_pins[i].pin);
        else                        k_out_pins[i].port->BSRR = (1U << k_out_pins[i].pin);
    }
}

static uint8_t read_inputs(void) {
    uint8_t m = 0;
    for (int i = 0; i < 6; i++) {
        if ((k_in_pins[i].port->IDR & (1U << k_in_pins[i].pin)) == 0U) m |= (1U << i);
    }
    return m;
}

static void jump_to_rom_bootloader(void) {
    u1_puts("[BOOT] Entering STM32 ROM UART ISP...\n");
    while (!(USART1->SR & USART_SR_TC)) {}
    __disable_irq();
    SysTick->CTRL = 0;
    SysTick->LOAD = 0;
    SysTick->VAL  = 0;

    // Switch back to 8 MHz HSI (ROM bootloader expects reset clock state)
    RCC->CR |= RCC_CR_HSION;
    while (!(RCC->CR & RCC_CR_HSIRDY)) {}
    RCC->CFGR = 0;
    while ((RCC->CFGR & RCC_CFGR_SWS) != 0U) {}
    RCC->CR &= ~(RCC_CR_PLLON | RCC_CR_HSEON | RCC_CR_CSSON);
    RCC->CIR = 0;

    // Reset all APB1/APB2 peripherals
    RCC->APB1RSTR = 0xFFFFFFFFU; RCC->APB1RSTR = 0;
    RCC->APB2RSTR = 0xFFFFFFFFU; RCC->APB2RSTR = 0;
    RCC->APB1ENR  = 0;
    RCC->APB2ENR  = 0;

    for (uint32_t i = 0; i < 8U; i++) {
        NVIC->ICER[i] = 0xFFFFFFFFU;
        NVIC->ICPR[i] = 0xFFFFFFFFU;
    }

    uint32_t boot_sp = *(volatile uint32_t *)0x1FFFF000U;
    void (*boot_entry)(void) = (void (*)(void))(*(volatile uint32_t *)0x1FFFF004U);
    __set_MSP(boot_sp);
    boot_entry();
    while (1) {}
}

static void print_banner(void) {
    u1_puts("\n=== STM32F103CBT6 RS485-IO Hardware Self-Test ===\n");
    u1_puts("CLK: "); u1_putu(g_sysclk_hz / 1000000U); u1_puts(" MHz (HSE=");
    u1_puts(g_hse_ok ? "OK" : "FAIL->HSI"); u1_puts(")\n");
    u1_puts("CMD: [0]=AllOFF  [1..9,a,b,c]=Toggle OUT1..12  [w]=WalkTest  [r]=RS485 TX  [BOOT]=USB ISP\n");
}

int main(void) {
    clock_init();
    io_init();
    usart_init();
    adc_init();
    print_banner();

    uint32_t last_led = 0, last_rpt = 0, last_walk = 0;
    bool led_on = false, walk = false;
    uint8_t walk_idx = 0, boot_seq = 0;

    for (;;) {
        uint32_t now = g_ms;

        // Heartbeat LED3 (PA12): 500ms if HSE OK, 100ms fast blink if HSE failed
        uint32_t period = g_hse_ok ? 500U : 100U;
        if (now - last_led >= period) {
            last_led = now;
            led_on = !led_on;
            if (led_on) GPIOA->BRR = (1U << 12); else GPIOA->BSRR = (1U << 12);
        }

        // Optional OUT1..12 walk test
        if (walk && (now - last_walk >= 400U)) {
            last_walk = now;
            apply_outputs((uint16_t)(1U << walk_idx));
            walk_idx = (uint8_t)((walk_idx + 1U) % 12U);
        }

        // USB USART1 interactive command handler
        if (USART1->SR & USART_SR_RXNE) {
            char c = (char)(USART1->DR & 0xFFU);
            static const char k_boot[4] = {'B', 'O', 'O', 'T'};
            if (c == k_boot[boot_seq]) {
                if (++boot_seq == 4U) jump_to_rom_bootloader();
            } else {
                boot_seq = (c == 'B') ? 1U : 0U;
            }
            if (c == '0') { walk = false; apply_outputs(0); u1_puts("[CMD] All OUT OFF\n"); }
            else if (c >= '1' && c <= '9') { walk = false; apply_outputs(g_out_mask ^ (uint16_t)(1U << (c - '1'))); }
            else if (c == 'a' || c == 'b' || c == 'c') { walk = false; apply_outputs(g_out_mask ^ (uint16_t)(1U << (9 + (c - 'a')))); }
            else if (c == 'w' || c == 'W') { walk = !walk; if (!walk) apply_outputs(0); u1_puts(walk ? "[CMD] Walk ON\n" : "[CMD] Walk OFF\n"); }
            else if (c == 'r' || c == 'R') { rs485_send("RS485_TEST_PING\r\n"); u1_puts("[CMD] RS485 TX sent\n"); }
            else if (c == '?') { print_banner(); }
        }

        // RS485 USART3 RX forward + echo
        if (USART3->SR & USART_SR_RXNE) {
            char rc = (char)(USART3->DR & 0xFFU);
            u1_puts("[485 RX] "); u1_putc(rc); u1_putc('\n');
            char echo[2] = { rc, '\0' };
            rs485_send(echo);
        }

        // 1 Hz periodic status report over USB USART1
        if (now - last_rpt >= 1000U) {
            last_rpt = now;
            uint8_t di = read_inputs();
            u1_puts("IN[1..6]=");
            for (int i = 0; i < 6; i++) u1_putc((di & (1U << i)) ? '1' : '0');
            u1_puts(" OUT[1..12]=");
            for (int i = 0; i < 12; i++) u1_putc((g_out_mask & (1U << i)) ? '1' : '0');
            u1_puts(" AD(mV):");
            for (int i = 0; i < 4; i++) {
                uint32_t raw = adc_read((uint8_t)i);
                uint32_t pin_mv = (raw * 3300U) / 4095U;
                uint32_t vin_mv = pin_mv * 11U;
                u1_putc(' '); u1_putu(vin_mv);
            }
            u1_putc('\n');
        }
    }
}
