#ifndef NCO_RENDER_H
#define NCO_RENDER_H

/*
 * 3D drawing: sea, islands, ships, effects, reticles and markers, and the
 * camera for each view.
 */
#include <GL/gl.h>
#include "battle.h"

/* Scope zoom levels 4-10: field of view in degrees. */
extern const float SCOPE_FOV[7];
extern const GLfloat SKY[4];

typedef struct {
    float eye[3], at[3];
    float fov, znear, zfar, fog_start, fog_end;
    bool scope;
    bool bullet;
} view_t;

void world_build_lists(void);

/* GL state and a cleared frame, before the views of a frame are drawn. */
void render_begin_3d(void);
/* Ship select: ships[0] close up in open water, the camera circling her at
 * g_show_angle; no islands, markers or reticles. */
extern bool g_showroom;
extern float g_show_angle;

void render_begin_3d_window(int x, int y, int w, int h);
void render_world_view(int viewer, int vx, int vy, int vw, int vh, view_t *out);

#endif
