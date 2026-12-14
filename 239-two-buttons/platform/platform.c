#include "platform/platform.h"
#include "pico/stdlib.h"

static const unsigned button_pins[PLATFORM_BUTTON_COUNT] = {
    [PLATFORM_BUTTON_1] = 15,
    [PLATFORM_BUTTON_2] = 14,
};

void platform_init(void)
{
    stdio_init_all();
    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
    for (unsigned i = 0; i < PLATFORM_BUTTON_COUNT; i++)
    {
        gpio_init(button_pins[i]);
        gpio_set_dir(button_pins[i], GPIO_IN);
        gpio_pull_up(button_pins[i]);
    }
}

void platform_led_set(bool on)
{
    gpio_put(PICO_DEFAULT_LED_PIN, on);
}

bool platform_button_read(platform_button_t id)
{
    return !gpio_get(button_pins[id]);
}
