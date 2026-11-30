#include "peripherals.h"

#include "board.h"
#include "usb_cdc.h"

#define REG32(address) (*(volatile uint32_t *)(address))
#define REG16(address) (*(volatile uint16_t *)(address))

#define I2C3_BASE 0x40005c00U
#define SDMMC2_BASE 0x40011c00U
#define QSPI_BASE 0xa0001000U
#define USB_FS_BASE 0x50000000U

static uint32_t last_audio_sample;
static uint8_t audio_sample_index;
static uint8_t audio_active;

static const uint16_t audio_wave[] = {
    0x0800, 0x0a0b, 0x0bd4, 0x0d26, 0x0ddc, 0x0ddc, 0x0d26,
    0x0bd4, 0x0a0b, 0x0800, 0x05f5, 0x042c, 0x02da, 0x0224,
    0x0224, 0x02da, 0x042c, 0x05f5
};

static uint8_t i2c3_read1(uint8_t address, uint8_t *value)
{
    const uint32_t start = board_millis();
    REG32(I2C3_BASE + 0x1cU) = 0xffffffffU;
    REG32(I2C3_BASE + 0x04U) =
        (1U << 13U) | (1U << 10U) | (1U << 25U) | 0U |
        (uint32_t)(address << 1U) |
        (1U << 16U);
    while ((board_millis() - start) < 12U) {
        const uint32_t status = REG32(I2C3_BASE + 0x18U);
        if ((status & (1U << 4U)) != 0U) {
            REG32(I2C3_BASE + 0x1cU) = 1U << 4U;
            return 0U;
        }
        if ((status & (1U << 2U)) != 0U) {
            *value = (uint8_t)REG32(I2C3_BASE + 0x24U);
            return 1U;
        }
    }
    REG32(I2C3_BASE + 0x00U) &= ~1U;
    REG32(I2C3_BASE + 0x00U) |= 1U;
    return 0U;
}

void peripheral_init(void)
{
    board_i2c3_init();
    board_adc3_init();
    board_dac_init();
    board_sdmmc2_pins_init();
    board_dma_clocks_init();
    board_tim6_init();
    board_usb_fs_pins_init();
    usb_cdc_init();
}

void peripheral_poll(void)
{
    peripheral_audio_service();
    usb_cdc_poll();
}

peripheral_result_t peripheral_adc_vbat(void)
{
    peripheral_result_t result = {TEST_PASS, 0U};
    const uint16_t raw = board_adc3_read(8U);
    const uint32_t millivolts =
        ((uint32_t)raw * 3300U + 2047U) / 4095U;
    result.value = millivolts;
    return result;
}

peripheral_result_t peripheral_i2c_scan(void)
{
    static const uint8_t likely_nfc_addresses[] = {
        0x50U, 0x53U, 0x55U, 0x57U
    };
    peripheral_result_t result = {TEST_NOT_PRESENT, 0U};
    for (uint32_t index = 0U;
         index < sizeof(likely_nfc_addresses); ++index) {
        uint8_t value = 0U;
        if (i2c3_read1(likely_nfc_addresses[index], &value) != 0U) {
            result.status = TEST_PASS;
            result.value =
                ((uint32_t)likely_nfc_addresses[index] << 8U) | value;
            return result;
        }
    }
    return result;
}

static void sdmmc_send_command(uint32_t command, uint32_t argument)
{
    REG32(SDMMC2_BASE + 0x08U) = argument;
    REG32(SDMMC2_BASE + 0x38U) = 0xffffffffU;
    REG32(SDMMC2_BASE + 0x0cU) = (1U << 14U) | command | (1U << 6U);
}

peripheral_result_t peripheral_sd_probe(void)
{
    peripheral_result_t result = {TEST_FAIL, 0U};
    const uint32_t start = board_millis();
    REG32(SDMMC2_BASE + 0x00U) = 3U;
    REG32(SDMMC2_BASE + 0x04U) = 0x00000100U;
    sdmmc_send_command(0U, 0U);
    while ((board_millis() - start) < 30U) {
        if ((REG32(SDMMC2_BASE + 0x34U) & (1U << 7U)) != 0U) {
            break;
        }
    }
    if ((REG32(SDMMC2_BASE + 0x34U) & (1U << 7U)) == 0U) {
        result.status = TEST_NOT_PRESENT;
        return result;
    }
    sdmmc_send_command(8U, 0x000001aaU);
    const uint32_t command8_start = board_millis();
    while ((board_millis() - command8_start) < 50U) {
        const uint32_t status = REG32(SDMMC2_BASE + 0x34U);
        if ((status & (1U << 6U)) != 0U) {
            result.status = TEST_PASS;
            result.value = REG32(SDMMC2_BASE + 0x14U);
            return result;
        }
        if ((status & ((1U << 2U) | (1U << 3U))) != 0U) {
            break;
        }
    }
    result.status = TEST_NOT_PRESENT;
    return result;
}

peripheral_result_t peripheral_qspi_status(void)
{
    peripheral_result_t result = {TEST_PASS, REG32(QSPI_BASE + 0x00U)};
    const uint32_t first_word = *(const volatile uint32_t *)0x90000000U;
    if ((first_word < 0x20000000U) || (first_word > 0x20040000U)) {
        result.status = TEST_FAIL;
    }
    return result;
}

peripheral_result_t peripheral_usb_status(void)
{
    const uint32_t dsts = REG32(USB_FS_BASE + 0x808U);
    peripheral_result_t result = {TEST_NOT_PRESENT, dsts};
    if (usb_cdc_mounted() != 0U) {
        result.status = TEST_PASS;
    }
    return result;
}

void peripheral_audio_start(void)
{
    audio_sample_index = 0U;
    audio_active = 1U;
    last_audio_sample = board_millis();
}

void peripheral_audio_stop(void)
{
    audio_active = 0U;
    board_dac_write(0x0800U, 0x0800U);
}

void peripheral_audio_service(void)
{
    if (audio_active == 0U) {
        return;
    }
    const uint32_t now = board_millis();
    if ((now - last_audio_sample) < 1U) {
        return;
    }
    last_audio_sample = now;
    const uint16_t value = audio_wave[audio_sample_index];
    audio_sample_index =
        (uint8_t)((audio_sample_index + 1U) % (sizeof(audio_wave) / 2U));
    board_dac_write(value, value);
}

uint8_t peripheral_audio_running(void)
{
    return audio_active;
}

const char *peripheral_status_text(test_status_t status)
{
    switch (status) {
    case TEST_PASS:
        return "OK";
    case TEST_NOT_PRESENT:
        return "NOT FOUND";
    case TEST_FAIL:
        return "FAIL";
    case TEST_UNCHECKED:
    default:
        return "UNTESTED";
    }
}
