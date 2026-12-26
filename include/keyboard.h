#ifndef BAREMETAL32_KEYBOARD_H
#define BAREMETAL32_KEYBOARD_H

void keyboard_init(void);
int keyboard_try_getc(char *out);

#endif
