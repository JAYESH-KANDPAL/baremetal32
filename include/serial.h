#ifndef BAREMETAL32_SERIAL_H
#define BAREMETAL32_SERIAL_H

void serial_init(void);
void serial_putc(char c);
void serial_write(const char *text);
int serial_try_getc(char *out);

#endif
