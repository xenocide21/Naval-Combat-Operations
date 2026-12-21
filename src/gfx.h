#ifndef NCO_GFX_H
#define NCO_GFX_H

/*
 * Fonts and 2D art, loaded from the ROM's filesystem at start-up.
 *
 * FONT_HUD is the HUD and menu font: monospaced, 6 pixels to a character,
 * outlined. Styles: ^00 white, ^01 amber, ^02 red, ^03 green, ^04 grey.
 * FONT_HEAD is the stencil heading font (proportional): use gfx_head() to
 * centre it.
 */
#include <libdragon.h>
#include <stdbool.h>

#define FONT_HUD  1
#define FONT_HEAD 2

extern bool g_fs_ok;        /* the ROM filesystem mounted */

/* the HUD's 8x8 icons, in the order tools/gen_art.py draws them */
enum icon_t {
    IC_BB, IC_CV, IC_DD, IC_CR, IC_SS, IC_SPEED, IC_BEARING, IC_SHELL,
    IC_TORPEDO, IC_PLANE, IC_DC, IC_FIRE, IC_FLOOD, IC_DEPTH, IC_WARNING, IC_RADAR,
};

void gfx_init(void);

/* Full-screen pictures: the title scene, or the darker menu sea with the
 * name at the top and the footer band. False if not loaded. */
bool gfx_title(void);
bool gfx_menu_bg(void);
void gfx_logo(int x, int y);                   /* the big stencil name, 296x56 */

/* A dark see-through plate with amber corner brackets, for text over the
 * sea; and the brackets alone, round a frame. Leave the RDP in standard mode. */
void gfx_panel(int x0, int y0, int x1, int y1);
void gfx_brackets(int x0, int y0, int x1, int y1);

/* Icons: gfx_icons_begin() loads the sheet, then any number of gfx_icon();
 * text or other textures in between need gfx_icons_begin() again. */
void gfx_icons_begin(void);
void gfx_icon(int icon, int x, int y);
int  gfx_head_width(const char *s);
void gfx_head(int cx, int y, const char *s);   /* heading centred on cx, baseline y */

#endif
