#include <REG51.H>

typedef unsigned char u8;
typedef unsigned int u16;

sbit KEY_HOUR   = P1^0;
sbit KEY_MINUTE = P1^1;

#define SEG_PORT   P0
#define DIGIT_PORT P3

#define TIMER0_TH  0xFC
#define TIMER0_TL  0x18

#define SEG_BLANK 10
#define SEG_DASH  11

static const u8 code SEG_CODE[] = {
    0x3F, /* 0 */
    0x06, /* 1 */
    0x5B, /* 2 */
    0x4F, /* 3 */
    0x66, /* 4 */
    0x6D, /* 5 */
    0x7D, /* 6 */
    0x07, /* 7 */
    0x7F, /* 8 */
    0x6F, /* 9 */
    0x00, /* blank */
    0x40  /* dash */
};

static const u8 code DIGIT_SELECT[] = {
    0xFE, 0xFD, 0xFB, 0xF7,
    0xEF, 0xDF, 0xBF, 0x7F
};

volatile u8 g_hours   = 12;
volatile u8 g_minutes = 0;
volatile u8 g_seconds = 0;

volatile u8 g_digits[8] = {1, 2, SEG_DASH, 0, 0, SEG_DASH, 0, 0};
volatile u8 g_scan_index = 0;
volatile bit g_refresh_needed = 1;

volatile u16 g_second_ms = 0;
volatile unsigned long g_ms_ticks = 0;

u8 key_hour_pressed(void) {
    return KEY_HOUR == 0;
}

u8 key_minute_pressed(void) {
    return KEY_MINUTE == 0;
}

void timer0_reload(void) {
    TH0 = TIMER0_TH;
    TL0 = TIMER0_TL;
}

void increment_time_one_second(void) {
    g_seconds++;
    if (g_seconds >= 60) {
        g_seconds = 0;
        g_minutes++;
        if (g_minutes >= 60) {
            g_minutes = 0;
            g_hours++;
            if (g_hours >= 24) {
                g_hours = 0;
            }
        }
    }
}

void timer0_init(void) {
    TMOD &= 0xF0;
    TMOD |= 0x01;
    timer0_reload();
    ET0 = 1;
    EA = 1;
    TR0 = 1;
}

void ports_init(void) {
    SEG_PORT = 0x00;
    DIGIT_PORT = 0xFF;
    P1 = 0xFF;
}

void update_display_buffer(void) {
    u8 hours;
    u8 minutes;
    u8 seconds;

    EA = 0;
    hours = g_hours;
    minutes = g_minutes;
    seconds = g_seconds;
    EA = 1;

    g_digits[0] = hours / 10;
    g_digits[1] = hours % 10;
    g_digits[2] = SEG_DASH;
    g_digits[3] = minutes / 10;
    g_digits[4] = minutes % 10;
    g_digits[5] = SEG_DASH;
    g_digits[6] = seconds / 10;
    g_digits[7] = seconds % 10;
}

void hour_adjust(void) {
    EA = 0;
    g_hours++;
    if (g_hours >= 24) {
        g_hours = 0;
    }
    g_refresh_needed = 1;
    EA = 1;
}

void minute_adjust(void) {
    EA = 0;
    g_minutes++;
    if (g_minutes >= 60) {
        g_minutes = 0;
    }
    g_refresh_needed = 1;
    EA = 1;
}

void second_adjust(void) {
    EA = 0;
    g_seconds++;
    if (g_seconds >= 60) {
        g_seconds = 0;
    }
    g_refresh_needed = 1;
    EA = 1;
}

void key_scan_task(void) {
    static bit last_hour = 0;
    static bit last_minute = 0;
    static u8 hour_debounce = 0;
    static u8 minute_debounce = 0;
    static bit dual_lock = 0;
    u8 hour_now;
    u8 minute_now;

    hour_now = key_hour_pressed();
    minute_now = key_minute_pressed();

    if (hour_now && minute_now) {
        if (!dual_lock) {
            second_adjust();
            dual_lock = 1;
        }
        last_hour = 1;
        last_minute = 1;
        hour_debounce = 0;
        minute_debounce = 0;
        return;
    }

    dual_lock = 0;

    if (hour_now) {
        if (hour_debounce < 2) {
            hour_debounce++;
        }
        if ((hour_debounce >= 1) && !last_hour) {
            hour_adjust();
            last_hour = 1;
        }
    } else {
        hour_debounce = 0;
        last_hour = 0;
    }

    if (minute_now) {
        if (minute_debounce < 2) {
            minute_debounce++;
        }
        if ((minute_debounce >= 1) && !last_minute) {
            minute_adjust();
            last_minute = 1;
        }
    } else {
        minute_debounce = 0;
        last_minute = 0;
    }
}

void timer0_isr(void) interrupt 1 {
    timer0_reload();

    DIGIT_PORT = 0xFF;
    SEG_PORT = SEG_CODE[g_digits[g_scan_index]];
    DIGIT_PORT = DIGIT_SELECT[g_scan_index];

    g_scan_index++;
    if (g_scan_index >= 8) {
        g_scan_index = 0;
    }

    g_ms_ticks++;

    g_second_ms++;
    if (g_second_ms >= 1000) {
        g_second_ms = 0;
        increment_time_one_second();
        g_refresh_needed = 1;
    }
}

void main(void) {
    unsigned long last_key_scan;

    ports_init();
    update_display_buffer();
    timer0_init();

    last_key_scan = 0;

    while (1) {
        if (g_refresh_needed) {
            EA = 0;
            g_refresh_needed = 0;
            EA = 1;
            update_display_buffer();
        }

        if ((g_ms_ticks - last_key_scan) >= 10) {
            last_key_scan = g_ms_ticks;
            key_scan_task();
        }
    }
}
