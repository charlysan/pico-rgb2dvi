#ifndef RGB2DVI_CONSOLE_H
#define RGB2DVI_CONSOLE_H

#define CONSOLE_LINE_MAX 384

typedef void (*console_cmd_fn)(int argc, char **argv);

void console_init(void);
void console_register(const char *name, console_cmd_fn fn, const char *help);

// Non-blocking, from the main loop.
void console_poll(void);

// Run a line as if typed.
void console_exec(const char *line);

#endif
