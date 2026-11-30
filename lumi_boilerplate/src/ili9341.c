#include "ili9341.h"

#include "board.h"

#define REG32(address) (*(volatile uint32_t *)(address))
#define REG8(address)  (*(volatile uint8_t *)(address))

#define SPI4_BASE 0x40013400U
#define GPIOE_BASE 0x40021000U
#define GPIOE_BSRR REG32(GPIOE_BASE + 0x18U)

#define LCD_CS_LOW()  GPIOE_BSRR = (1U << (15U + 16U))
#define LCD_CS_HIGH() GPIOE_BSRR = (1U << 15U)
#define LCD_DC_LOW()  GPIOE_BSRR = (1U << (11U + 16U))
#define LCD_DC_HIGH() GPIOE_BSRR = (1U << 11U)

static void spi4_wait_not_busy(void)
{
    while ((REG32(SPI4_BASE + 0x08U) & (1U << 7U)) != 0U) {
    }
}

static void spi4_write8(uint8_t value)
{
    while ((REG32(SPI4_BASE + 0x08U) & (1U << 1U)) == 0U) {
    }
    REG8(SPI4_BASE + 0x0cU) = value;
    spi4_wait_not_busy();
}

static void ili9341_command(uint8_t command)
{
    LCD_DC_LOW();
    LCD_CS_LOW();
    spi4_write8(command);
    LCD_CS_HIGH();
}

static void ili9341_data8(uint8_t data)
{
    LCD_DC_HIGH();
    LCD_CS_LOW();
    spi4_write8(data);
    LCD_CS_HIGH();
}

static void ili9341_command_data(uint8_t command, const uint8_t *data,
                                 uint32_t length)
{
    ili9341_command(command);
    for (uint32_t index = 0U; index < length; ++index) {
        ili9341_data8(data[index]);
    }
}

static void ili9341_reset(void)
{
    GPIOE_BSRR = 1U << 13U;
    board_delay_ms(1U);
    GPIOE_BSRR = 1U << (13U + 16U);
    board_delay_ms(50U);
    GPIOE_BSRR = 1U << 13U;
    board_delay_ms(50U);
}

static void ili9341_set_window(uint16_t x, uint16_t y, uint16_t width,
                               uint16_t height)
{
    const uint16_t x1 = (uint16_t)(x + width - 1U);
    const uint16_t y1 = (uint16_t)(y + height - 1U);
    const uint8_t columns[] = {
        (uint8_t)(x >> 8U), (uint8_t)x,
        (uint8_t)(x1 >> 8U), (uint8_t)x1
    };
    const uint8_t rows[] = {
        (uint8_t)(y >> 8U), (uint8_t)y,
        (uint8_t)(y1 >> 8U), (uint8_t)y1
    };
    ili9341_command_data(0x2aU, columns, sizeof(columns));
    ili9341_command_data(0x2bU, rows, sizeof(rows));
    ili9341_command(0x2cU);
}

void ili9341_init(void)
{
    static const uint8_t power_a[] = {0x39U, 0x2cU, 0x00U, 0x34U, 0x02U};
    static const uint8_t power_b[] = {0x00U, 0xc1U, 0x30U};
    static const uint8_t pump[] = {0x85U, 0x00U, 0x78U};
    static const uint8_t pwr_seq[] = {0x00U, 0x00U};
    static const uint8_t timing[] = {0x64U, 0x03U, 0x12U, 0x81U};
    static const uint8_t pwr3[] = {0x20U};
    static const uint8_t vcom1[] = {0x23U};
    static const uint8_t vcom2[] = {0x10U};
    static const uint8_t vcom_adjust[] = {0x3eU, 0x28U};
    static const uint8_t vcom_ctrl[] = {0x86U};
    static const uint8_t memory_access[] = {0x48U};
    static const uint8_t pixel_format[] = {0x55U};
    static const uint8_t frame_rate[] = {0x00U, 0x18U};
    static const uint8_t gamma0[] = {0x08U, 0x82U, 0x27U};
    static const uint8_t gamma1[] = {
        0x0fU, 0x31U, 0x2bU, 0x0cU, 0x0eU, 0x08U, 0x4eU, 0xf1U,
        0x37U, 0x07U, 0x10U, 0x03U, 0x0eU, 0x09U, 0x00U
    };
    static const uint8_t gamma2[] = {
        0x00U, 0x0eU, 0x14U, 0x03U, 0x11U, 0x07U, 0x31U, 0xc1U,
        0x48U, 0x08U, 0x0fU, 0x0cU, 0x31U, 0x36U, 0x0fU
    };

    ili9341_reset();
    ili9341_command(0x01U);
    board_delay_ms(50U);
    ili9341_command_data(0xcbU, power_a, sizeof(power_a));
    ili9341_command_data(0xcfU, power_b, sizeof(power_b));
    ili9341_command_data(0xe8U, pump, sizeof(pump));
    ili9341_command_data(0xeaU, pwr_seq, sizeof(pwr_seq));
    ili9341_command_data(0xedU, timing, sizeof(timing));
    ili9341_command_data(0xf7U, pwr3, sizeof(pwr3));
    ili9341_command_data(0xc0U, vcom1, sizeof(vcom1));
    ili9341_command_data(0xc1U, vcom2, sizeof(vcom2));
    ili9341_command_data(0xc5U, vcom_adjust, sizeof(vcom_adjust));
    ili9341_command_data(0xc7U, vcom_ctrl, sizeof(vcom_ctrl));
    ili9341_command_data(0x36U, memory_access, sizeof(memory_access));
    ili9341_command_data(0x3aU, pixel_format, sizeof(pixel_format));
    ili9341_command_data(0xb1U, frame_rate, sizeof(frame_rate));
    ili9341_command_data(0xb6U, gamma0, sizeof(gamma0));
    ili9341_command(0xf2U);
    ili9341_data8(0x00U);
    ili9341_command(0x26U);
    ili9341_data8(0x01U);
    ili9341_command_data(0xe0U, gamma1, sizeof(gamma1));
    ili9341_command_data(0xe1U, gamma2, sizeof(gamma2));
    ili9341_command(0x11U);
    board_delay_ms(50U);
    ili9341_fill(0x0000U);
    ili9341_command(0x29U);
}

void ili9341_fill_rect(uint16_t x, uint16_t y, uint16_t width,
                       uint16_t height, uint16_t color)
{
    if (width == 0U || height == 0U) {
        return;
    }
    ili9341_set_window(x, y, width, height);
    const uint32_t pixels = (uint32_t)width * (uint32_t)height;
    LCD_DC_HIGH();
    LCD_CS_LOW();
    for (uint32_t index = 0U; index < pixels; ++index) {
        spi4_write8((uint8_t)(color >> 8U));
        spi4_write8((uint8_t)color);
    }
    LCD_CS_HIGH();
}

void ili9341_fill(uint16_t color)
{
    ili9341_fill_rect(0U, 0U, LCD_WIDTH, LCD_HEIGHT, color);
}

void ili9341_write_pixels(uint16_t x, uint16_t y, uint16_t width,
                          uint16_t height, const uint16_t *pixels)
{
    if (width == 0U || height == 0U || pixels == (const uint16_t *)0) {
        return;
    }
    ili9341_set_window(x, y, width, height);
    const uint32_t count = (uint32_t)width * (uint32_t)height;
    LCD_DC_HIGH();
    LCD_CS_LOW();
    for (uint32_t index = 0U; index < count; ++index) {
        const uint16_t pixel = pixels[index];
        spi4_write8((uint8_t)(pixel >> 8U));
        spi4_write8((uint8_t)pixel);
    }
    LCD_CS_HIGH();
}
