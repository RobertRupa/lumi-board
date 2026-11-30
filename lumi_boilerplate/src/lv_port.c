#include "lv_port.h"

#include "board.h"
#include "ili9341.h"
#include "peripherals.h"

#include "lvgl.h"

#define DRAW_BUFFER_LINES 20U

static uint16_t draw_buffer[LCD_WIDTH * DRAW_BUFFER_LINES];
static lv_display_t *display;
static lv_indev_t *keypad;
static lv_indev_t *encoder;
static lv_group_t *input_group;
static uint8_t previous_encoder;
static int8_t pending_encoder;
static lv_obj_t *main_screen;
static lv_obj_t *main_focus;
static lv_obj_t *detail_screen;
static lv_obj_t *status_label;
static lv_obj_t *detail_label;
static uint8_t test_index;

enum {
    TEST_DISPLAY = 0,
    TEST_INPUTS,
    TEST_NFC,
    TEST_SD,
    TEST_ADC,
    TEST_AUDIO,
    TEST_USB,
    TEST_QSPI
};

static const char *test_names[] = {
    "Display / backlight",
    "Buttons / selector",
    "I2C / NFC",
    "SDMMC2",
    "ADC / battery",
    "DAC / audio",
    "USB CDC",
    "QSPI / system"
};

static void flush_display(lv_display_t *disp, const lv_area_t *area,
                          uint8_t *pixels)
{
    ili9341_write_pixels(
        (uint16_t)area->x1,
        (uint16_t)area->y1,
        (uint16_t)(area->x2 - area->x1 + 1),
        (uint16_t)(area->y2 - area->y1 + 1),
        (const uint16_t *)pixels);
    lv_display_flush_ready(disp);
}

static int8_t encoder_delta(uint8_t previous, uint8_t current)
{
    const uint8_t sequence[] = {1U, 2U, 4U, 8U};
    int8_t old_position = -1;
    int8_t new_position = -1;
    for (int8_t index = 0; index < 4; ++index) {
        if (previous == sequence[index]) {
            old_position = index;
        }
        if (current == sequence[index]) {
            new_position = index;
        }
    }
    if (old_position < 0 || new_position < 0 ||
        old_position == new_position) {
        return 0;
    }
    const int8_t difference = (int8_t)(new_position - old_position);
    if (difference == 1 || difference == -3) {
        return 1;
    }
    if (difference == -1 || difference == 3) {
        return -1;
    }
    return 0;
}

static void poll_encoder(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    const uint8_t current = board_encoder_state();
    pending_encoder += encoder_delta(previous_encoder, current);
    previous_encoder = current;
    data->enc_diff = pending_encoder;
    pending_encoder = 0;
    data->state = (board_button_state() & 2U) != 0U
        ? LV_INDEV_STATE_PRESSED
        : LV_INDEV_STATE_RELEASED;
}

static void poll_keypad(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    const uint8_t buttons = board_button_state();
    data->state = LV_INDEV_STATE_RELEASED;
    if ((buttons & 1U) != 0U) {
        data->key = LV_KEY_PREV;
        data->state = LV_INDEV_STATE_PRESSED;
    }
    else if ((buttons & 2U) != 0U) {
        data->key = LV_KEY_ENTER;
        data->state = LV_INDEV_STATE_PRESSED;
    }
    else if ((buttons & 4U) != 0U) {
        data->key = LV_KEY_NEXT;
        data->state = LV_INDEV_STATE_PRESSED;
    }
}

static void show_main(void)
{
    lv_screen_load(main_screen);
    lv_group_focus_obj(main_focus);
}

static void refresh_detail(void)
{
    peripheral_result_t result = {TEST_UNCHECKED, 0U};
    switch (test_index) {
    case TEST_DISPLAY:
        result.status = TEST_PASS;
        break;
    case TEST_INPUTS:
        result.status = TEST_PASS;
        result.value =
            ((uint32_t)board_encoder_state() << 8U) | board_button_state();
        break;
    case TEST_NFC:
        result = peripheral_i2c_scan();
        break;
    case TEST_SD:
        result = peripheral_sd_probe();
        break;
    case TEST_ADC:
        result = peripheral_adc_vbat();
        break;
    case TEST_AUDIO:
        result.status = TEST_PASS;
        result.value = peripheral_audio_running();
        break;
    case TEST_USB:
        result = peripheral_usb_status();
        break;
    case TEST_QSPI:
        result = peripheral_qspi_status();
        break;
    default:
        break;
    }
    lv_label_set_text_fmt(
        detail_label,
        "%s\n\nStatus: %s\nValue: 0x%08" LV_PRIx32
        "\nButtons: 0x%02x\nSelector: 0x%x\nJack: %s\nHW: %u",
        test_names[test_index], peripheral_status_text(result.status),
        result.value, board_button_state(), board_encoder_state(),
        board_jack_present() != 0U ? "connected" : "none",
        board_hardware_version());
}

static void back_event(lv_event_t *event)
{
    (void)event;
    peripheral_audio_stop();
    show_main();
}

static void timer_detail(lv_timer_t *timer)
{
    (void)timer;
    if (lv_screen_active() == detail_screen) {
        refresh_detail();
    }
}

static void create_detail_screen(void)
{
    detail_screen = lv_obj_create(0);
    lv_obj_t *back = lv_button_create(detail_screen);
    lv_obj_set_size(back, 70U, 36U);
    lv_obj_align(back, LV_ALIGN_TOP_LEFT, 6, 6);
    lv_obj_add_event_cb(back, back_event, LV_EVENT_CLICKED, 0);
    lv_group_add_obj(input_group, back);
    lv_label_set_text(lv_label_create(back), "Back");

    detail_label = lv_label_create(detail_screen);
    lv_label_set_long_mode(detail_label, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(detail_label, 300U);
    lv_obj_align(detail_label, LV_ALIGN_TOP_LEFT, 10, 52);
    lv_timer_create(timer_detail, 500U, 0);
}

static void menu_event(lv_event_t *event)
{
    const lv_event_code_t code = lv_event_get_code(event);
    if (code != LV_EVENT_CLICKED) {
        return;
    }
    test_index = (uint8_t)(uintptr_t)lv_event_get_user_data(event);
    if (test_index == TEST_DISPLAY) {
        board_lcd_backlight(25U);
        ili9341_fill(0xf800U);
        board_delay_ms(100U);
        ili9341_fill(0x07e0U);
        board_delay_ms(100U);
        ili9341_fill(0x001fU);
        board_delay_ms(100U);
        board_lcd_backlight(100U);
    }
    else if (test_index == TEST_AUDIO) {
        if (peripheral_audio_running() != 0U) {
            peripheral_audio_stop();
        }
        else {
            peripheral_audio_start();
        }
    }
    refresh_detail();
    lv_screen_load(detail_screen);
    lv_group_focus_obj(lv_obj_get_child(detail_screen, 0));
}

static void create_main_screen(void)
{
    main_screen = lv_obj_create(0);
    lv_obj_t *title = lv_label_create(main_screen);
    lv_label_set_text(title, "STM32F730 hardware tests");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 4);

    lv_obj_t *list = lv_list_create(main_screen);
    lv_obj_set_size(list, 304U, 168U);
    lv_obj_align(list, LV_ALIGN_TOP_MID, 0, 26);
    for (uint32_t index = 0U;
         index < sizeof(test_names) / sizeof(test_names[0]); ++index) {
        lv_obj_t *button =
            lv_list_add_button(list, LV_SYMBOL_LIST, test_names[index]);
        lv_obj_add_event_cb(button, menu_event, LV_EVENT_CLICKED,
                            (void *)(uintptr_t)index);
        lv_group_add_obj(input_group, button);
        if (main_focus == 0) {
            main_focus = button;
        }
    }

    status_label = lv_label_create(main_screen);
    lv_label_set_text(status_label, "QSPI XIP | UART4 115200");
    lv_obj_align(status_label, LV_ALIGN_BOTTOM_MID, 0, -2);
}

void lv_port_init(void)
{
    lv_init();
    display = lv_display_create(LCD_WIDTH, LCD_HEIGHT);
    lv_display_set_buffers(
        display, draw_buffer, 0, sizeof(draw_buffer), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush_display);

    input_group = lv_group_create();
    lv_group_set_wrap(input_group, 1);
    keypad = lv_indev_create();
    lv_indev_set_type(keypad, LV_INDEV_TYPE_KEYPAD);
    lv_indev_set_read_cb(keypad, poll_keypad);
    lv_indev_set_group(keypad, input_group);
    encoder = lv_indev_create();
    lv_indev_set_type(encoder, LV_INDEV_TYPE_ENCODER);
    lv_indev_set_read_cb(encoder, poll_encoder);
    lv_indev_set_group(encoder, input_group);
    previous_encoder = board_encoder_state();

    create_main_screen();
    create_detail_screen();
    lv_group_focus_obj(main_focus);
    show_main();
}

void lv_port_poll(void)
{
    lv_tick_inc(10U);
    lv_timer_handler();
}
