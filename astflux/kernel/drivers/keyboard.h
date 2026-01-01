#ifndef KEYBOARD_H
#define KEYBOARD_H

#include <stdint.h>

/**
 * @brief Initializes the keyboard driver.
 */
void keyboard_init(void);

/**
 * @brief Returns the last character typed, or 0 if none.
 */
char keyboard_get_char(void);

#endif
