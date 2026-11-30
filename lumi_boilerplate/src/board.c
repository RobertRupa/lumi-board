#include "board.h"

#define REG32(address) (*(volatile uint32_t *)(address))
#define REG16(address) (*(volatile uint16_t *)(address))
#define REG8(address)  (*(volatile uint8_t *)(address))

#define RCC_BASE 0x40023800U
#define RCC_AHB1ENR (RCC_BASE + 0x30U)
#define RCC_AHB2ENR (RCC_BASE + 0x34U)
#define RCC_AHB3ENR (RCC_BASE + 0x38U)
#define RCC_APB1ENR (RCC_BASE + 0x40U)
#define RCC_APB2ENR (RCC_BASE + 0x44U)

#define GPIOA_BASE 0x40020000U
#define GPIOB_BASE 0x40020400U
#define GPIOC_BASE 0x40020800U
#define GPIOD_BASE 0x40020c00U
#define GPIOE_BASE 0x40021000U
#define GPIOF_BASE 0x40021400U
#define GPIOG_BASE 0x40021800U

#define GPIO_MODER(base)   REG32((base) + 0x00U)
#define GPIO_OTYPER(base)  REG32((base) + 0x04U)
#define GPIO_OSPEEDR(base) REG32((base) + 0x08U)
#define GPIO_PUPDR(base)   REG32((base) + 0x0cU)
#define GPIO_AFRL(base)    REG32((base) + 0x20U)
#define GPIO_AFRH(base)    REG32((base) + 0x24U)
#define GPIO_BSRR(base)    REG32((base) + 0x18U)
#define GPIO_IDR(base)     REG32((base) + 0x10U)
#define SYST_BASE 0xe000e010U
#define NVIC_BASE 0xe000e100U

#define SPI4_BASE 0x40013400U
#define I2C3_BASE 0x40005c00U
#define UART4_BASE 0x40004c00U
#define ADC3_BASE 0x40012200U
#define ADC_COMMON_BASE 0x40012300U
#define DAC_BASE 0x40007400U
#define TIM1_BASE 0x40010000U
#define TIM6_BASE 0x40001000U
#define SDMMC2_BASE 0x40011c00U

#define UART4_PCLK_HZ 54000000U
#define CPU_HZ 216000000U

static volatile uint32_t system_millis;

static void gpio_mode(uint32_t base, uint8_t pin, uint8_t mode)
{
    const uint32_t shift = (uint32_t)pin * 2U;
    GPIO_MODER(base) = (GPIO_MODER(base) & ~(3U << shift)) |
                       ((uint32_t)mode << shift);
}

static void gpio_speed(uint32_t base, uint8_t pin, uint8_t speed)
{
    const uint32_t shift = (uint32_t)pin * 2U;
    GPIO_OSPEEDR(base) = (GPIO_OSPEEDR(base) & ~(3U << shift)) |
                          ((uint32_t)speed << shift);
}

static void gpio_pull(uint32_t base, uint8_t pin, uint8_t pull)
{
    const uint32_t shift = (uint32_t)pin * 2U;
    GPIO_PUPDR(base) = (GPIO_PUPDR(base) & ~(3U << shift)) |
                        ((uint32_t)pull << shift);
}

static void gpio_af(uint32_t base, uint8_t pin, uint8_t alternate)
{
    volatile uint32_t *register_af =
        pin < 8U ? &GPIO_AFRL(base) : &GPIO_AFRH(base);
    const uint32_t shift = (uint32_t)(pin & 7U) * 4U;
    *register_af = (*register_af & ~(15U << shift)) |
                   ((uint32_t)alternate << shift);
}

static void gpio_alternate(uint32_t base, uint8_t pin, uint8_t alternate,
                           uint8_t speed)
{
    gpio_mode(base, pin, 2U);
    gpio_speed(base, pin, speed);
    gpio_af(base, pin, alternate);
}

static void board_spi4_init(void)
{
    REG32(RCC_APB2ENR) |= (1U << 13U);
    gpio_alternate(GPIOE_BASE, 12U, 5U, 3U);
    gpio_alternate(GPIOE_BASE, 14U, 5U, 3U);

    REG32(SPI4_BASE + 0x00U) = 0U;
    REG32(SPI4_BASE + 0x04U) = (7U << 8U) | (1U << 12U);
    REG32(SPI4_BASE + 0x00U) = (1U << 2U) | (1U << 8U) | (1U << 9U) |
                                 (1U << 6U);
}

static void board_lcd_pins_init(void)
{
    const uint8_t pins[] = {11U, 13U, 15U};
    for (uint32_t index = 0U; index < sizeof(pins); ++index) {
        gpio_mode(GPIOE_BASE, pins[index], 1U);
        gpio_speed(GPIOE_BASE, pins[index], 3U);
        gpio_pull(GPIOE_BASE, pins[index], 0U);
    }
    GPIO_BSRR(GPIOE_BASE) = (1U << 11U) | (1U << 13U) | (1U << 15U);
}

static void board_tim1_init(void)
{
    REG32(RCC_APB2ENR) |= 1U;
    gpio_alternate(GPIOE_BASE, 9U, 1U, 3U);

    REG32(TIM1_BASE + 0x00U) = 0U;
    REG32(TIM1_BASE + 0x28U) = 39U;
    REG32(TIM1_BASE + 0x2cU) = 99U;
    REG32(TIM1_BASE + 0x34U) = 0U;
    REG32(TIM1_BASE + 0x18U) = (6U << 4U) | (1U << 3U);
    REG32(TIM1_BASE + 0x20U) = 1U;
    REG32(TIM1_BASE + 0x44U) = (1U << 15U);
    REG32(TIM1_BASE + 0x14U) = 1U;
    REG32(TIM1_BASE + 0x00U) = 1U;
}

static void board_uart4_init(void)
{
    REG32(RCC_APB1ENR) |= 1U << 19U;
    gpio_alternate(GPIOA_BASE, 0U, 8U, 3U);
    gpio_alternate(GPIOA_BASE, 1U, 8U, 3U);

    REG32(UART4_BASE + 0x08U) =
        (UART4_PCLK_HZ + 57600U) / 115200U;
    REG32(UART4_BASE + 0x0cU) = 0U;
    REG32(UART4_BASE + 0x00U) = (1U << 0U) | (1U << 2U) | (1U << 3U);
}

void board_delay_ms(uint32_t milliseconds)
{
    volatile uint32_t count = milliseconds * 30000U;
    while (count-- != 0U) {
        __asm volatile("nop");
    }
}

void board_init(void)
{
    REG32(RCC_AHB1ENR) |= (1U << 0U) | (1U << 1U) | (1U << 2U) |
                          (1U << 3U) | (1U << 4U) | (1U << 5U) |
                          (1U << 6U);

    board_lcd_pins_init();
    board_spi4_init();
    board_tim1_init();
    board_uart4_init();
    GPIO_MODER(GPIOA_BASE) &= ~((3U << (2U * 2U)) | (3U << (7U * 2U)));
    GPIO_MODER(GPIOC_BASE) &= ~((3U << (1U * 2U)) | (3U << (13U * 2U)));
    gpio_pull(GPIOA_BASE, 2U, 1U);
    gpio_pull(GPIOA_BASE, 7U, 1U);
    gpio_pull(GPIOC_BASE, 1U, 1U);
    gpio_pull(GPIOC_BASE, 13U, 1U);
    REG32(SYST_BASE + 0x04U) = (CPU_HZ / 1000U) - 1U;
    REG32(SYST_BASE + 0x08U) = 0U;
    REG32(SYST_BASE + 0x00U) = 7U;
}

void SysTick_Handler(void)
{
    ++system_millis;
}

uint32_t board_millis(void)
{
    return system_millis;
}

void board_lcd_backlight(uint8_t percent)
{
    if (percent > 100U) {
        percent = 100U;
    }
    REG32(TIM1_BASE + 0x34U) = ((uint32_t)percent * 99U + 50U) / 100U;
}

void board_uart4_putc(char value)
{
    while ((REG32(UART4_BASE + 0x1cU) & (1U << 7U)) == 0U) {
    }
    REG8(UART4_BASE + 0x28U) = (uint8_t)value;
}

void board_uart4_write(const char *text)
{
    while (*text != '\0') {
        if (*text == '\n') {
            board_uart4_putc('\r');
        }
        board_uart4_putc(*text++);
    }
}

uint8_t board_uart4_getc(uint8_t *value)
{
    if ((REG32(UART4_BASE + 0x1cU) & (1U << 5U)) == 0U) {
        return 0U;
    }
    *value = REG8(UART4_BASE + 0x24U);
    return 1U;
}

uint8_t board_button_state(void)
{
    uint8_t state = 0U;
    if ((GPIO_IDR(GPIOA_BASE) & (1U << 2U)) == 0U) {
        state |= 1U;
    }
    if ((GPIO_IDR(GPIOC_BASE) & (1U << 1U)) == 0U) {
        state |= 2U;
    }
    if ((GPIO_IDR(GPIOC_BASE) & (1U << 13U)) == 0U) {
        state |= 4U;
    }
    return state;
}

uint8_t board_encoder_state(void)
{
    const uint32_t input = GPIO_IDR(GPIOD_BASE);
    return (uint8_t)((((input >> 12U) & 1U) ^ 1U) |
                     ((((input >> 10U) & 1U) ^ 1U) << 1U) |
                     ((((input >> 13U) & 1U) ^ 1U) << 2U) |
                     ((((input >> 11U) & 1U) ^ 1U) << 3U));
}

uint8_t board_hardware_version(void)
{
    return (uint8_t)(GPIO_IDR(GPIOD_BASE) & 0x0fU);
}

uint8_t board_jack_present(void)
{
    return (GPIO_IDR(GPIOA_BASE) & (1U << 7U)) == 0U;
}

void board_i2c3_init(void)
{
    REG32(RCC_APB1ENR) |= 1U << 23U;
    gpio_alternate(GPIOA_BASE, 8U, 4U, 3U);
    gpio_alternate(GPIOC_BASE, 9U, 4U, 3U);
    GPIO_OTYPER(GPIOA_BASE) |= 1U << 8U;
    GPIO_OTYPER(GPIOC_BASE) |= 1U << 9U;
    REG32(I2C3_BASE + 0x00U) = 0U;
    REG32(I2C3_BASE + 0x10U) = 0x30205e3dU;
    REG32(I2C3_BASE + 0x00U) = 1U;
}

void board_adc3_init(void)
{
    REG32(RCC_APB2ENR) |= 1U << 8U;
    gpio_mode(GPIOA_BASE, 3U, 3U);
    gpio_mode(GPIOF_BASE, 3U, 3U);
    REG32(ADC_COMMON_BASE + 0x04U) &= ~(3U << 16U);
    REG32(ADC3_BASE + 0x0cU) = (7U << 6U);
    REG32(ADC3_BASE + 0x08U) = 1U;
}

uint16_t board_adc3_read(uint8_t channel)
{
    REG32(ADC3_BASE + 0x34U) = channel;
    REG32(ADC3_BASE + 0x08U) |= 1U << 30U;
    while ((REG32(ADC3_BASE + 0x00U) & (1U << 1U)) == 0U) {
    }
    return (uint16_t)REG32(ADC3_BASE + 0x4cU);
}

void board_dac_init(void)
{
    REG32(RCC_APB1ENR) |= 1U << 29U;
    gpio_mode(GPIOA_BASE, 4U, 3U);
    gpio_mode(GPIOA_BASE, 5U, 3U);
    REG32(DAC_BASE + 0x00U) = (1U << 0U) | (1U << 16U);
}

void board_dac_write(uint16_t left, uint16_t right)
{
    REG32(DAC_BASE + 0x08U) = left & 0x0fffU;
    REG32(DAC_BASE + 0x14U) = right & 0x0fffU;
}

void board_sdmmc2_pins_init(void)
{
    REG32(RCC_APB2ENR) |= 1U << 11U;
    const uint8_t pd_pins[] = {6U, 7U};
    const uint8_t pg_pins[] = {9U, 10U, 11U, 12U};
    for (uint32_t index = 0U; index < sizeof(pd_pins); ++index) {
        gpio_alternate(GPIOD_BASE, pd_pins[index], 11U, 3U);
    }
    for (uint32_t index = 0U; index < sizeof(pg_pins); ++index) {
        gpio_alternate(GPIOG_BASE, pg_pins[index], 11U, 3U);
    }
    REG32(SDMMC2_BASE + 0x28U) = 0U;
}


void board_dma_clocks_init(void)
{
    REG32(RCC_AHB1ENR) |= (1U << 21U) | (1U << 22U);
}

void board_tim6_init(void)
{
    REG32(RCC_APB1ENR) |= 1U << 4U;
    REG32(TIM6_BASE + 0x00U) = 0U;
    REG32(TIM6_BASE + 0x28U) = 53U;
    REG32(TIM6_BASE + 0x2cU) = 999U;
    REG32(TIM6_BASE + 0x14U) = 1U;
}

void board_usb_fs_pins_init(void)
{
    REG32(RCC_AHB2ENR) |= 1U << 7U;
    gpio_alternate(GPIOA_BASE, 11U, 10U, 3U);
    gpio_alternate(GPIOA_BASE, 12U, 10U, 3U);
}

void board_qspi_pins_init(void)
{
    REG32(RCC_AHB3ENR) |= 1U << 1U;
    gpio_alternate(GPIOE_BASE, 2U, 9U, 3U);
    gpio_alternate(GPIOF_BASE, 6U, 9U, 3U);
    gpio_alternate(GPIOF_BASE, 8U, 10U, 3U);
    gpio_alternate(GPIOF_BASE, 9U, 10U, 3U);
    gpio_alternate(GPIOB_BASE, 2U, 9U, 3U);
    gpio_alternate(GPIOB_BASE, 6U, 10U, 3U);
}
