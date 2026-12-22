#ifndef NCO_HUD_H
#define NCO_HUD_H

/*
 * The 2D overlay (HUD, scope mask, collision warning, controls diagram,
 * pause and result text) and the whole battle frame.
 */
#include "gfx.h"

void draw_controls_panel(int ox, int oy);
void render_game(void);
extern int report_page;                 /* the battle report's page */
void hud_report_input(int dir);         /* -1, +1: the page before or after */

#endif
