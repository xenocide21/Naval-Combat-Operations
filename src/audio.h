#ifndef NCO_AUDIO_H
#define NCO_AUDIO_H

#include <stdbool.h>

/*
 * Sound: effects placed in the world around the listener (the first
 * player's ship), the ship's engine and the sea, menu sounds and the
 * menu theme. All of it only listens to the game: it never changes the
 * simulation, and uses its own random numbers.
 */

enum { UI_MOVE, UI_SELECT, UI_BACK, UI_ALERT };
enum { IMPACT_SPLASH, IMPACT_HIT, IMPACT_DUST, IMPACT_TORPEDO, IMPACT_DEPTHCHARGE };   /* torpedo hits and depth charges sound as heavy hits */

void audio_start(void);
/* once per frame, menus and battle alike: feeds the mixer, runs the engine,
 * the sea, the music, delayed sounds, incoming-shell whistles and sinkings */
void audio_frame(float dt);

void sfx_ui(int which);
/* a gun of caliber_mm fired from (x, z) by ship `owner` (main or secondary) */
void sfx_gun(int owner, float x, float z, float caliber_mm, bool main_battery);
/* a shell came down at (x, y, z) */
void sfx_impact(int kind, float x, float z, bool big);

#endif
