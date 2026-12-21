#ifndef NCO_HUD_H
#define NCO_HUD_H

/*
 * The 2D overlay (HUD, scope mask, collision warning, controls diagram,
 * pause and result text) and the whole battle frame.
 */
#define FONT_HUD 1

void draw_controls_panel(int ox, int oy);
void render_game(void);

#endif
