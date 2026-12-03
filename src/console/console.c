#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "console.h"

#define MAX_CMDS 48
#define MAX_ARGS 16
#define PROMPT   "rgb2dvi> "

struct cmd {
    const char     *name;
    console_cmd_fn  fn;
    const char     *help;
};

static struct cmd s_cmds[MAX_CMDS];
static int        s_ncmds;

static char s_line[CONSOLE_LINE_MAX];
static int  s_len;

static void print_prompt(void)
{
    fputs(PROMPT, stdout);
    fflush(stdout);
}

static void cmd_help(int argc, char **argv)
{
    (void)argc; (void)argv;
    for (int i = 0; i < s_ncmds; i++)
        printf("  %-10s %s\n", s_cmds[i].name, s_cmds[i].help ? s_cmds[i].help : "");
}

void console_register(const char *name, console_cmd_fn fn, const char *help)
{
    if (s_ncmds >= MAX_CMDS) return;
    s_cmds[s_ncmds++] = (struct cmd){ name, fn, help };
}

void console_init(void)
{
    console_register("help", cmd_help, "list commands");
    printf("\nrgb2dvi console\n");
    print_prompt();
}

static void dispatch(char *line)
{
    char *argv[MAX_ARGS];
    int   argc = 0;
    for (char *tok = strtok(line, " \t"); tok && argc < MAX_ARGS; tok = strtok(NULL, " \t"))
        argv[argc++] = tok;
    if (argc == 0) return;

    for (int i = 0; i < s_ncmds; i++) {
        if (!strcmp(argv[0], s_cmds[i].name)) {
            s_cmds[i].fn(argc, argv);
            return;
        }
    }
    printf("command not found: %s\n", argv[0]);
}

void console_exec(const char *line)
{
    char buf[CONSOLE_LINE_MAX];
    strncpy(buf, line, sizeof buf - 1);
    buf[sizeof buf - 1] = '\0';
    dispatch(buf);
}

void console_poll(void)
{
    int ch;
    while ((ch = getchar_timeout_us(0)) != PICO_ERROR_TIMEOUT) {
        if (ch == '\r' || ch == '\n') {
            putchar('\n');
            s_line[s_len] = '\0';
            dispatch(s_line);
            s_len = 0;
            print_prompt();
        } else if (ch == 8 || ch == 127) {
            if (s_len > 0) { s_len--; fputs("\b \b", stdout); fflush(stdout); }
        } else if (ch >= 32 && ch < 127 && s_len < CONSOLE_LINE_MAX - 1) {
            s_line[s_len++] = (char)ch;
            putchar(ch);
            fflush(stdout);
        }
    }
}
