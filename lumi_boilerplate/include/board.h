#ifndef LUMI_BOARD_H
#define LUMI_BOARD_H

#include <stdint.h>

#define LCD_WIDTH  320U
#define LCD_HEIGHT 240U

#define PIN(port, number) (0x10000U * (port) + (number))

void board_init(void);
void board_lcd_backlight(uint8_t percent);
void board_delay_ms(uint32_t milliseconds);
void board_uart4_putc(char value);
void board_uart4_write(const char *text);

void board_i2c3_init(void);
void board_adc3_init(void);
uint16_t board_adc3_read(uint8_t channel);
void board_dac_init(void);
void board_dac_write(uint16_t left, uint16_t right);
void board_sdmmc2_pins_init(void);
void board_dma_clocks_init(void);
void board_tim6_init(void);
void board_usb_fs_pins_init(void);
void board_qspi_pins_init(void);

uint8_t board_button_state(void);
uint8_t board_encoder_state(void);
uint8_t board_hardware_version(void);
uint8_t board_jack_present(void);
uint8_t board_uart4_getc(uint8_t *value);
uint32_t board_millis(void);

#endif
