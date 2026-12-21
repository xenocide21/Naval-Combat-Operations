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

void render_world_view(int viewer, int vx, int vy, int vw, int vh, view_t *out);

#endif
