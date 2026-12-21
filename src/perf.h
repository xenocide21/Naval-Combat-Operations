#ifndef NCO_PERF_H
#define NCO_PERF_H

/*
 * Frame timing and the profiler. Timing is measured on the N64's own clock.
 */
#include <libdragon.h>

extern bool show_perf;                  /* L toggles the frame counter */
extern float perf_fps, perf_sim_ms, perf_gfx_ms;
#ifdef PERFTEST
extern int perf_views;
extern float bench_res[2][3][3];        /* [chase/scope][1/2/4 views][fps, sim, gfx] */
#endif

/* Profiler (PROFILE=1 benchmark builds only): waits for the RSP/RDP to
 * finish at each mark so each section's time includes the graphics work it
 * queued. */
enum { PF_SEA, PF_ISL, PF_BND, PF_SHIP, PF_FX, PF_HUD, PF_TGT, PF_AI, PF_UPD, PF_COL, PF_SHL, PF_N };
#ifdef PROFILE
extern float prof_ms[PF_N];
extern uint64_t prof_last;
static inline void prof_begin(void) { rspq_wait(); prof_last = get_ticks_us(); }
static inline void prof_mark(int k)
{
    rspq_wait();
    uint64_t t = get_ticks_us();
    prof_ms[k] = prof_ms[k] * 0.9f + (t - prof_last) / 1000.0f * 0.1f;
    prof_last = t;
}
#else
static inline void prof_begin(void) {}
static inline void prof_mark(int k) { (void)k; }
#endif

#endif
