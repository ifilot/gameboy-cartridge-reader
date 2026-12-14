// Universal Rev D bench firmware. Keep all cartridge strobes inactive.
#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/stdio_usb.h"

enum { OFF = 0, GBA = 1, GB_GBC = 2 };
enum { MODE0 = 28, MODE1 = 29 };
#define IDLE_STROBES (7u << 24) // WR, RD and CS high. GP27 low releases CS2.

// U10 decodes MODE1:0. Visit D receive (10) so AD0/1 stay outputs
// and only one decoder input changes at a time. GP16..23 stay inputs.
static void latch(unsigned value) {
    gpio_put_masked(3u, value);
    gpio_put(MODE1, true);
    busy_wait_us_32(2);
    gpio_put(MODE0, true);
    busy_wait_us_32(2);
    gpio_put(MODE0, false);
    busy_wait_us_32(2);
    gpio_put(MODE1, false);
    gpio_put_masked(3u, 0);
}

static void power_off(void) {
    latch(OFF);
    sleep_ms(100); // R19 discharge interval, verify with the actual load.
}

int main(void) {
    gpio_init_mask(0x3fffffffu);
    gpio_put_all(IDLE_STROBES);
    gpio_set_dir_out_masked(0x3f00ffffu);
    power_off();
    stdio_init_all();

    char line[24];
    unsigned len = 0;
    bool invalid = false, powered = false;
    absolute_time_t deadline = nil_time;
    while (true) {
        if (!stdio_usb_connected() || (powered && time_reached(deadline))) {
            if (powered) power_off();
            powered = invalid = false;
            len = 0;
            if (stdio_usb_connected()) puts("OFF");
            else sleep_ms(10);
            continue;
        }
        int c = getchar_timeout_us(10000);
        if (c < 0) continue;
        if (c != '\r' && c != '\n') {
            if (c < 32 || c > 126 || len >= sizeof(line)-1) invalid = true;
            else line[len++] = (char)c;
            continue;
        }
        if (!len && !invalid) continue;
        line[len] = 0;
        unsigned request = OFF;
        if (!invalid && !powered) {
            if (!strcmp(line, "GBA 3V3")) request = GBA;
            if (!strcmp(line, "GB-GBC 5V CONFIRM")) request = GB_GBC;
        }
        len = 0;
        invalid = false;
        power_off();
        powered = request != OFF && stdio_usb_connected();
        if (powered) {
            latch(request);
            deadline = make_timeout_time_ms(30000);
            puts(request == GBA ? "Requested 3.3 V" : "Requested 5 V");
        } else {
            puts("OFF");
        }
    }
}
