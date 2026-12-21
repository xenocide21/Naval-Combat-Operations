/* Stand-in for libdragon.h when the simulation is built for a PC (tools/aisim). */
#ifndef AISIM_LIBDRAGON_H
#define AISIM_LIBDRAGON_H
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#define debugf(...) ((void)0)
static inline uint64_t get_ticks_us(void) { return 0; }
static inline void rspq_wait(void) {}
#endif
