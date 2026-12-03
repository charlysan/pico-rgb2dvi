#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "pico/time.h"
#include "video.h"
#include "osd.h"

#define MESSAGE_MS 2000u

static bool s_override;
static uint64_t s_msg_until;   // a message is showing until then
static bool s_menu;            // the menu owns the line while open
static char s_menu_text[96];   // its last line, put back after an override

void osd_menu(const char *text)
{
    s_menu = true;
    snprintf(s_menu_text, sizeof s_menu_text, "%s", text);
    if (!s_override) video_osd_show(text, 0);
}

void osd_menu_close(void)
{
    s_menu = false;
    if (!s_override) video_osd_hide();
}

static void show(const char *fmt, va_list ap, uint ms)
{
    if (s_override || s_menu) return;
    char text[96];
    vsnprintf(text, sizeof text, fmt, ap);
    video_osd_show(text, ms);
    s_msg_until = time_us_64() + ms * 1000u;
}

void osd_message(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    show(fmt, ap, MESSAGE_MS);
    va_end(ap);
}

void osd_message_ms(uint ms, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    show(fmt, ap, ms);
    va_end(ap);
}

void osd_held(const char *text)
{
    if (s_override || s_menu || time_us_64() < s_msg_until) return;
    video_osd_show(text, 0);
}

void osd_override(const char *text)
{
    s_override = true;
    video_osd_show(text, 0);
}

void osd_override_end(void)
{
    s_override = false;
    if (s_menu) video_osd_show(s_menu_text, 0);
    else        video_osd_hide();
}

static void usage(void)
{
    printf("  osd              show the state\n"
           "  osd on|off       enable or disable; off also hides it\n"
           "  osd auto|hold    messages hide after 2 s, or stay until replaced\n"
           "  osd hide         hide the current message\n"
           "  osd_print <text> show text\n");
}

void cmd_osd(int argc, char **argv)
{
    if (argc >= 2) {
        const char *a = argv[1];
        if      (!strcmp(a, "on"))   video_osd_enable(true);
        else if (!strcmp(a, "off"))  video_osd_enable(false);
        else if (!strcmp(a, "auto")) video_osd_set_hold(false);
        else if (!strcmp(a, "hold")) video_osd_set_hold(true);
        else if (!strcmp(a, "hide")) video_osd_hide();
        else { usage(); return; }
    }
    printf("osd %s, %s\n", video_osd_enabled() ? "on" : "off",
           video_osd_hold() ? "hold" : "auto");
}

void cmd_osd_print(int argc, char **argv)
{
    if (argc < 2) {
        printf("osd_print <text>\n");
        return;
    }
    char text[96] = "";
    for (int i = 1; i < argc; i++) {
        if (i > 1) strncat(text, " ", sizeof text - strlen(text) - 1);
        strncat(text, argv[i], sizeof text - strlen(text) - 1);
    }
    osd_message("%s", text);
}
