#ifndef NCO_NETPLAY_H
#define NCO_NETPLAY_H

/*
 * Online play over NetCart: the game's own packets once a lobby has started,
 * battle setup, and keeping guests in step with the host. Packet layouts are
 * in NETPLAY.md. The NetCart driver itself is netcart.c.
 */
#include <stdint.h>
#include <stdbool.h>
#include "netcart.h"

#define NET_VERSION 14        /* 14: 32 flights (MAX_FLIGHTS) */
#define NET_GAME_ID 0x4E434F31u     /* "NCO1": NetCart lists only lobbies of this game */

/* The host runs the battle; guests send commands and show the host's state.
 * NET_OFF = local play. */
enum { NET_OFF, NET_HOST, NET_CLIENT };
extern int net_role;
extern uint8_t net_fire_count, net_sec_count, net_torp_count, net_dc_count, net_air_count;   /* guest: fire commands sent */

/* battle setup, after a NetCart lobby starts: each seat's ship and whether
 * it has confirmed; a new map (round) makes everyone confirm again */
extern int setup_class[NET_MAX_NODES];
extern unsigned setup_conf;
extern bool setup_mine_conf;
extern uint8_t setup_round;
extern bool net_night;                  /* NetCart: the host chose a night battle */
extern int my_node;
extern char net_msg[40];
extern float net_msg_timer;

void net_message(const char *m);
static inline int bit_count(unsigned m) { int c = 0; while (m) { c += m & 1; m >>= 1; } return c; }
void net_host_start(void);
void net_queue_shot(int idx);
void net_queue_torp(int idx);
void net_queue_dc(int idx);
void net_draw_message(void);
void net_frame_begin(float dt);
void net_frame_end(float dt);
void net_back_to_setup(void);

#endif
