/*
 * Naval Combat Operations - fonts and 2D art.
 */
#include <string.h>
#include "gfx.h"

bool g_fs_ok;
static bool head_ok;
static sprite_t *spr_title, *spr_menu, *spr_logo, *spr_icons;
static surface_t icons_surf;

static sprite_t *load(const char *fn)
{
    return g_fs_ok ? sprite_load(fn) : NULL;
}

static void hud_styles(rdpq_font_t *f, bool outlined)
{
    static const color_t FILL[5] = {
        RGBA32(235, 235, 225, 255), RGBA32(255, 205, 70, 255), RGBA32(255, 85, 65, 255),
        RGBA32(110, 230, 120, 255), RGBA32(140, 150, 160, 255),
    };
    for (int i = 0; i < 5; i++)
        rdpq_font_style(f, i, &(rdpq_fontstyle_t){
            .color = FILL[i], .outline_color = outlined ? RGBA32(8, 12, 20, 255) : RGBA32(0, 0, 0, 0) });
}

void gfx_init(void)
{
    g_fs_ok = dfs_init(DFS_DEFAULT_LOCATION) == DFS_ESUCCESS;

    rdpq_font_t *hud = NULL;
    if (g_fs_ok) hud = rdpq_font_load("rom:/fonts/hud.font64");
    if (hud) hud_styles(hud, true);
    else { hud = rdpq_font_load_builtin(FONT_BUILTIN_DEBUG_MONO); hud_styles(hud, false); }
    rdpq_text_register_font(FONT_HUD, hud);

    rdpq_font_t *head = g_fs_ok ? rdpq_font_load("rom:/fonts/head.font64") : NULL;
    head_ok = head != NULL;
    if (head) {
        rdpq_font_style(head, 0, &(rdpq_fontstyle_t){ .color = RGBA32(240, 228, 196, 255), .outline_color = RGBA32(8, 12, 20, 255) });
        rdpq_font_style(head, 1, &(rdpq_fontstyle_t){ .color = RGBA32(255, 205, 70, 255),  .outline_color = RGBA32(8, 12, 20, 255) });
        rdpq_text_register_font(FONT_HEAD, head);
    }
    debugf("NCO: fonts %s\n", head_ok ? "ok" : "builtin");

    spr_title = load("rom:/gfx/title.sprite");
    spr_menu  = load("rom:/gfx/menu_bg.sprite");
    spr_logo  = load("rom:/gfx/logo.sprite");
    spr_icons = load("rom:/gfx/icons.sprite");
    if (spr_icons) icons_surf = sprite_get_pixels(spr_icons);
}

static bool backdrop(sprite_t *sp)
{
    if (!sp) return false;
    rdpq_set_mode_copy(false);
    rdpq_sprite_blit(sp, 0, 0, NULL);
    rdpq_set_mode_standard();
    return true;
}

bool gfx_title(void)   { return backdrop(spr_title); }
bool gfx_menu_bg(void) { return backdrop(spr_menu); }

void gfx_logo(int x, int y)
{
    if (!spr_logo) { rdpq_text_printf(NULL, FONT_HUD, x + 148 - 69, y + 30, "^01NAVAL COMBAT OPERATIONS"); return; }
    rdpq_set_mode_standard();
    rdpq_mode_alphacompare(1);
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    rdpq_sprite_blit(spr_logo, x, y, NULL);
    rdpq_set_mode_standard();
}

void gfx_brackets(int x0, int y0, int x1, int y1)
{
    const int A = 5;                                    /* arm length */
    rdpq_set_mode_fill(RGBA32(230, 170, 60, 255));
    rdpq_fill_rectangle(x0, y0, x0 + A, y0 + 1);  rdpq_fill_rectangle(x0, y0, x0 + 1, y0 + A);
    rdpq_fill_rectangle(x1 - A, y0, x1, y0 + 1);  rdpq_fill_rectangle(x1 - 1, y0, x1, y0 + A);
    rdpq_fill_rectangle(x0, y1 - 1, x0 + A, y1);  rdpq_fill_rectangle(x0, y1 - A, x0 + 1, y1);
    rdpq_fill_rectangle(x1 - A, y1 - 1, x1, y1);  rdpq_fill_rectangle(x1 - 1, y1 - A, x1, y1);
    rdpq_set_mode_standard();
}

void gfx_panel(int x0, int y0, int x1, int y1)
{
    rdpq_set_mode_standard();
    rdpq_mode_combiner(RDPQ_COMBINER_FLAT);
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    rdpq_set_prim_color(RGBA32(4, 8, 18, 185));
    rdpq_fill_rectangle(x0, y0, x1, y1);
    gfx_brackets(x0, y0, x1, y1);
}

void gfx_icons_begin(void)
{
    if (!spr_icons) return;
    rdpq_set_mode_copy(true);
    rdpq_tex_upload(TILE0, &icons_surf, NULL);
}

void gfx_icon(int icon, int x, int y)
{
    if (!spr_icons) return;
    rdpq_texture_rectangle(TILE0, x, y, x + 8, y + 8, (icon & 7) * 8, (icon >> 3) * 8);
}

int gfx_head_width(const char *s)
{
    if (!head_ok) return (int)strlen(s) * 6;
    rdpq_paragraph_t *p = rdpq_paragraph_build(&(rdpq_textparms_t){ .wrap = WRAP_NONE }, FONT_HEAD, s, &(int){ (int)strlen(s) });
    int w = (int)(p->bbox.x1 - p->bbox.x0);
    rdpq_paragraph_free(p);
    return w;
}

void gfx_head(int cx, int y, const char *s)
{
    if (!head_ok) { rdpq_text_printf(NULL, FONT_HUD, cx - (int)strlen(s) * 3, y, "^01%s", s); return; }
    rdpq_text_printf(&(rdpq_textparms_t){ .width = 320, .align = ALIGN_CENTER, .wrap = WRAP_NONE },
                     FONT_HEAD, cx - 160, y, "%s", s);
}
