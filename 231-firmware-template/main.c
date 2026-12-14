#include "api.h"
#include "button-task.h"
#include "device.h"
#include "led-task.h"
#include "log.h"
#include "pi-task.h"
#include "profiling.h"
#include "stdio-text-protocol.h"
#include "pico/stdlib.h"

int main(void)
{
    stdio_init_all();
    led_task_init();
    button_task_init();
    stdio_text_protocol_init();
    LOG_INF("%s %s\n", DEVICE_NAME, FIRMWARE_VERSION);
    profiling_init();

    while (1)
    {
        profiling_iteration();
        led_task_handle();
        button_task_handle();
        pi_task_handle();

        const command_t *command = stdio_text_protocol_handle();
        if (command != NULL)
        {
            api_handle(command);
        }
    }
}
