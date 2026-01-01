#ifndef TIMER_H
#define TIMER_H

#include <stdint.h>

/**
 * @brief Initializes the PIT timer with a given frequency.
 * @param frequency The desired frequency in Hz.
 */
void timer_init(uint32_t frequency);

/**
 * @brief Returns the number of ticks since the system started.
 */
uint64_t timer_get_ticks(void);

#endif
