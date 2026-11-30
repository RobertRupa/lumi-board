#include "board.h"
#include "ili9341.h"
#include "lv_port.h"
#include "peripherals.h"

int main(void)
{
    board_init();
    peripheral_init();

    board_uart4_write("Lunii STM32F730 hardware probe\n");
    ili9341_init();
    board_lcd_backlight(100U);
    lv_port_init();

    for (;;) {
        peripheral_poll();
        lv_port_poll();
        board_delay_ms(10U);
    }
}
