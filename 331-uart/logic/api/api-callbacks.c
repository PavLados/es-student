#include "api/api-commands.h"
#include "block-task/block-task.h"
#include "button-task/button-task.h"
#include "device/device.h"
#include "edge-task/edge-task.h"
#include "firmware.h"
#include "led-task/led-task.h"
#include "pi-task/pi-task.h"
#include "profiling/profiling.h"
#include "systime/systime.h"
#include "uart-task/uart-task.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define UART_TEXT_MAX 32
#define BLOCK_SIZE 64
#define SCOPE_SAMPLES PLATFORM_BLOCK_MAX
#define SCOPE_BAUD_MIN 9600
#define SCOPE_TEXT_MAX 4

static uint32_t scope_baud;
static uint8_t scope_rx[UART_TASK_MAX];
static size_t scope_size;
static uint32_t scope_errors;

static uint8_t block_data[BLOCK_SIZE];
static bool block_irq;

static const char text_line[] = "0123456789ABCDEFGHIJKLMNOPQRSTUV";

static const uint32_t DEFAULT_PI_TERMS = 1000000;

static bool parse_u32(const char *text, uint32_t *value)
{
    if (!isdigit((unsigned char)text[0]))
    {
        return false;
    }

    char *end;
    errno = 0;
    unsigned long number = strtoul(text, &end, 10);
    if (*end != '\0' || errno == ERANGE || number > UINT32_MAX)
    {
        return false;
    }

    *value = (uint32_t)number;
    return true;
}

static void cmd_info(const command_t *command)
{
    (void)command;
    device_info_t info;
    device_get_info(&info);
    printf("name: %s\n", FIRMWARE_NAME);
    printf("version: %s\n", FIRMWARE_VERSION);
    printf("project: %s\n", FIRMWARE_PROJECT);
    printf("repo: %s\n", FIRMWARE_REPO);
    printf("board: %s\n", info.board);
    printf("serial: %s\n", info.serial);
    printf("chip: manufacturer 0x%03x, part 0x%04x, revision %u\n",
           (unsigned)info.manufacturer, (unsigned)info.part, (unsigned)info.revision);
    printf("pico-sdk: %s\n", info.sdk_version);
}

static void cmd_uptime(const command_t *command)
{
    (void)command;
    printf("uptime: %llu ms\n", (unsigned long long)systime_ms());
}

static void cmd_pi_start(const command_t *command)
{
    uint32_t terms = DEFAULT_PI_TERMS;
    if (command->argc > 1 || (command->argc == 1 && !parse_u32(command->argv[0], &terms)))
    {
        printf("error: usage pi_start [<terms>]\n");
        return;
    }
    if (terms == 0)
    {
        printf("error: terms must be greater than 0\n");
        return;
    }

    if (!pi_task_start(terms))
    {
        printf("error: pi is busy\n");
        return;
    }
    printf("pi: started, %u terms\n", (unsigned)terms);
}

static void cmd_pi(const command_t *command)
{
    (void)command;
    double result;
    uint64_t elapsed_ms;
    switch (pi_task_get_result(&result, &elapsed_ms))
    {
    case PI_NOT_STARTED:
        printf("pi: not started\n");
        break;
    case PI_RUNNING:
        printf("pi: running\n");
        break;
    case PI_READY:
        printf("pi: %.9f in %llu ms\n", result, (unsigned long long)elapsed_ms);
        break;
    }
}

static void cmd_profiling(const command_t *command)
{
    (void)command;
#if PROFILING_ENABLED
    profiling_result_t result;
    for (uint32_t i = 0; i < PROFILING_MAX_STOPWATCHES; i++)
    {
        if (profiling_get(i, &result))
        {
            printf("%-10s count %-10u mean %.2f us  max %u us\n", result.name,
                   (unsigned)result.count, result.mean_us, (unsigned)result.max_us);
        }
    }
#else
    printf("profiling is disabled in this build\n");
#endif
}

static void cmd_profiling_reset(const command_t *command)
{
    (void)command;
    profiling_reset();
    printf("profiling reset\n");
}

static void print_led_state(void)
{
    static const char *const states[] = { "off", "on", "blink" };
    printf("led: %s, period %u ms\n", states[led_task_get_state()], (unsigned)led_task_get_period_ms());
}

static void cmd_led_enable(const command_t *command)
{
    (void)command;
    led_task_set_state(LED_STATE_ON);
    print_led_state();
}

static void cmd_led_disable(const command_t *command)
{
    (void)command;
    led_task_set_state(LED_STATE_OFF);
    print_led_state();
}

static void cmd_led_blink(const command_t *command)
{
    (void)command;
    led_task_set_state(LED_STATE_BLINK);
    print_led_state();
}

static void cmd_led_period(const command_t *command)
{
    uint32_t period_ms;
    if (command->argc != 1 || !parse_u32(command->argv[0], &period_ms))
    {
        printf("error: usage led_period <period_ms>\n");
        return;
    }
    if (!led_task_set_period_ms(period_ms))
    {
        printf("error: period_ms must be greater than 0\n");
        return;
    }
    print_led_state();
}

static void cmd_button(const command_t *command)
{
    (void)command;
    printf("button: %s, presses %u\n", button_task_is_pressed() ? "pressed" : "released",
           (unsigned)button_task_get_press_count());
}

static void print_edge(platform_line_mode_t mode, bool ok, uint32_t rise_us, uint32_t fall_us)
{
    const char *name = mode == PLATFORM_LINE_PUSH_PULL ? "pp" : "od";
    if (!ok)
    {
        printf("edge %s: timeout\n", name);
        return;
    }
    printf("edge %s: rise %.1f ms, fall %.1f ms\n", name, rise_us / 1000.0f, fall_us / 1000.0f);
}

static void cmd_edge(const command_t *command)
{
    platform_line_mode_t mode;
    if (command->argc == 1 && strcmp(command->argv[0], "pp") == 0)
    {
        mode = PLATFORM_LINE_PUSH_PULL;
    }
    else if (command->argc == 1 && strcmp(command->argv[0], "od") == 0)
    {
        mode = PLATFORM_LINE_OPEN_DRAIN;
    }
    else
    {
        printf("error: usage edge pp|od\n");
        return;
    }
    if (scope_baud || !edge_task_start(mode, print_edge))
    {
        printf("error: edge is busy\n");
    }
}

static void print_bytes(const uint8_t *data, size_t size)
{
    for (size_t i = 0; i < size; i++)
    {
        putchar(isprint(data[i]) ? data[i] : '.');
    }
}

static void print_errors(uint32_t errors)
{
    printf("err:");
    if (!errors)
    {
        printf(" none");
    }
    if (errors & PLATFORM_UART_FE)
    {
        printf(" FE");
    }
    if (errors & PLATFORM_UART_PE)
    {
        printf(" PE");
    }
    if (errors & PLATFORM_UART_BE)
    {
        printf(" BE");
    }
    if (errors & PLATFORM_UART_OE)
    {
        printf(" OE");
    }
    printf("\n");
}

static void cmd_loop(const command_t *command)
{
    if (command->argc != 1 || (strcmp(command->argv[0], "internal") != 0 &&
                               strcmp(command->argv[0], "pins") != 0))
    {
        printf("error: usage loop internal|pins\n");
        return;
    }
    platform_uart_loop_set(strcmp(command->argv[0], "internal") == 0);
    printf("loop: %s\n", command->argv[0]);
}

static void print_echo(const uint8_t *data, size_t size, uint32_t errors)
{
    printf("rx: ");
    print_bytes(data, size);
    printf(" ");
    print_errors(errors);
}

static void send_text(const command_t *command, platform_uart_t rx, uart_task_callback_t callback)
{
    if (command->argc != 1)
    {
        printf("error: usage %s <text>\n", command->name);
        return;
    }
    const char *text = command->argv[0];
    size_t size = strlen(text);
    if (size > UART_TEXT_MAX)
    {
        printf("error: text longer than %u\n", UART_TEXT_MAX);
        return;
    }
    if (!uart_task_start(PLATFORM_UART0, rx, (const uint8_t *)text, size, callback))
    {
        printf("error: uart is busy\n");
    }
}

static void cmd_echo(const command_t *command)
{
    send_text(command, PLATFORM_UART0, print_echo);
}

static void print_link_back(const uint8_t *data, size_t size, uint32_t errors)
{
    printf("1->0: ");
    print_bytes(data, size);
    printf(" ");
    print_errors(errors);
}

static void print_link_forth(const uint8_t *data, size_t size, uint32_t errors)
{
    printf("0->1: ");
    print_bytes(data, size);
    printf(" ");
    print_errors(errors);
    uart_task_start(PLATFORM_UART1, PLATFORM_UART0, data, size, print_link_back);
}

static void cmd_link(const command_t *command)
{
    send_text(command, PLATFORM_UART1, print_link_forth);
}

static void cmd_baud_shift(const command_t *command)
{
    char *end;
    errno = 0;
    long percent = command->argc == 1 ? strtol(command->argv[0], &end, 10) : 0;
    if (command->argc != 1 || end == command->argv[0] || *end != '\0')
    {
        printf("error: usage baud_shift <percent>\n");
        return;
    }
    if (errno == ERANGE || percent < -50 || percent > 50)
    {
        printf("error: percent must be -50..50\n");
        return;
    }
    uint32_t baud = UART_BAUD * (100 + percent) / 100;
    uint32_t actual = platform_uart_baud_set(PLATFORM_UART1, baud);
    printf("baud_shift: uart1 %u baud\n", (unsigned)actual);
}

static void print_text(const uint8_t *data, size_t size, uint32_t errors)
{
    printf("text: %u chars ", (unsigned)size);
    print_bytes(data, size);
    printf(" ");
    print_errors(errors);
}

static void cmd_text(const command_t *command)
{
    (void)command;
    if (!uart_task_start(PLATFORM_UART1, PLATFORM_UART0, (const uint8_t *)text_line,
                         sizeof(text_line) - 1, print_text))
    {
        printf("error: uart is busy\n");
    }
}

static bool parse_parity(const char *text, platform_parity_t *parity)
{
    if (strcmp(text, "none") == 0)
    {
        *parity = PLATFORM_PARITY_NONE;
    }
    else if (strcmp(text, "even") == 0)
    {
        *parity = PLATFORM_PARITY_EVEN;
    }
    else if (strcmp(text, "odd") == 0)
    {
        *parity = PLATFORM_PARITY_ODD;
    }
    else
    {
        return false;
    }
    return true;
}

static void cmd_parity(const command_t *command)
{
    platform_parity_t rx, tx;
    if (command->argc != 2 || !parse_parity(command->argv[0], &rx) ||
        !parse_parity(command->argv[1], &tx))
    {
        printf("error: usage parity none|even|odd none|even|odd\n");
        return;
    }
    platform_uart_parity_set(PLATFORM_UART0, rx);
    platform_uart_parity_set(PLATFORM_UART1, tx);
    printf("parity: uart0 %s, uart1 %s\n", command->argv[0], command->argv[1]);
}

static void print_block(const uint8_t *data, size_t size, uint32_t errors)
{
    platform_uart_rx_irq_set(false);
    bool match = size > 0 && size <= BLOCK_SIZE && memcmp(data, block_data, size) == 0;
    printf("block %s: %u/%u %s, ", block_irq ? "irq" : "poll", (unsigned)size,
           BLOCK_SIZE, match ? "match" : "mismatch");
    print_errors(errors);
}

static void cmd_block(const command_t *command)
{
    if (command->argc != 1 || (strcmp(command->argv[0], "irq") != 0 &&
                               strcmp(command->argv[0], "poll") != 0))
    {
        printf("error: usage block irq|poll\n");
        return;
    }
    for (size_t i = 0; i < BLOCK_SIZE; i++)
    {
        block_data[i] = (uint8_t)i;
    }
    if (!uart_task_start(PLATFORM_UART1, PLATFORM_UART0, block_data, BLOCK_SIZE, print_block))
    {
        printf("error: uart is busy\n");
        return;
    }
    block_irq = strcmp(command->argv[0], "irq") == 0;
    platform_uart_rx_irq_set(block_irq);
}

static void set_scope_baud(uint32_t baud)
{
    platform_uart_baud_set(PLATFORM_UART0, baud);
    platform_uart_baud_set(PLATFORM_UART1, baud);
}

static void print_scope_rx(const uint8_t *data, size_t size, uint32_t errors)
{
    memcpy(scope_rx, data, size);
    scope_size = size;
    scope_errors = errors;
}

static void print_scope(const uint16_t *samples, uint32_t count, uint32_t time_us)
{
    (void)time_us;
    set_scope_baud(UART_BAUD);
    printf("scope: %u samples, %u Hz, %u baud, uart1 ", (unsigned)count,
           PLATFORM_SAMPLE_RATE_HZ, (unsigned)scope_baud);
    print_bytes(scope_rx, scope_size);
    printf(" ");
    print_errors(scope_errors);
    for (uint32_t i = 0; i < count; i++)
    {
        printf("%u%c", (unsigned)samples[i], i % 16 == 15 ? '\n' : ' ');
    }
    printf("scope: end\n");
    scope_baud = 0;
}

static void cmd_scope(const command_t *command)
{
    uint32_t baud;
    if (command->argc != 2 || !parse_u32(command->argv[0], &baud) ||
        baud < SCOPE_BAUD_MIN || baud > UART_BAUD || strlen(command->argv[1]) > SCOPE_TEXT_MAX)
    {
        printf("error: usage scope <baud> <text>\n");
        return;
    }
    if (scope_baud || edge_task_busy())
    {
        printf("error: adc busy\n");
        return;
    }
    if (uart_task_busy())
    {
        printf("error: uart is busy\n");
        return;
    }
    set_scope_baud(baud);
    if (!block_task_start(SCOPE_SAMPLES, print_scope))
    {
        set_scope_baud(UART_BAUD);
        printf("error: adc busy\n");
        return;
    }
    scope_baud = baud;
    scope_size = 0;
    scope_errors = 0;
    const char *text = command->argv[1];
    uart_task_start(PLATFORM_UART0, PLATFORM_UART1, (const uint8_t *)text, strlen(text), print_scope_rx);
}

const api_command_t api_commands[] = {
    { "info", "device passport", cmd_info },
    { "uptime", "time since reset", cmd_uptime },
    { "led_enable", "turn LED on", cmd_led_enable },
    { "led_disable", "turn LED off", cmd_led_disable },
    { "led_blink", "blink LED", cmd_led_blink },
    { "led_period", "set blink period: led_period <period_ms>", cmd_led_period },
    { "button", "show button state and press count", cmd_button },
    { "edge", "rise and fall of the RC line: edge pp|od", cmd_edge },
    { "loop", "UART0 loopback: loop internal|pins", cmd_loop },
    { "echo", "text through UART0 and back: echo <text>", cmd_echo },
    { "link", "text from UART0 to UART1 and back: link <text>", cmd_link },
    { "baud_shift", "shift UART1 baud rate: baud_shift <percent>", cmd_baud_shift },
    { "text", "32 characters from UART1 to UART0", cmd_text },
    { "parity", "parity of UART0 and UART1: parity <rx> <tx>", cmd_parity },
    { "block", "64 bytes from UART1 to UART0: block irq|poll", cmd_block },
    { "scope", "UART0 line on ADC: scope <baud> <text>", cmd_scope },
    { "pi_start", "start calculation: pi_start [<terms>]", cmd_pi_start },
    { "pi", "show pi or calculation status", cmd_pi },
    { "profiling", "show stopwatch results", cmd_profiling },
    { "profiling_reset", "reset stopwatch results", cmd_profiling_reset },
};

const uint32_t api_command_count = sizeof(api_commands) / sizeof(api_commands[0]);
