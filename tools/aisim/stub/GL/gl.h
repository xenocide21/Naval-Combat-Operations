/* Stand-in for libdragon's OpenGL when the simulation is built for a PC
 * (tools/aisim): ship models are not drawn there. */
#ifndef AISIM_GL_H
#define AISIM_GL_H
typedef unsigned int GLuint;
#define GL_COMPILE 0
#define GL_QUADS 0
#define GL_TRIANGLES 0
static inline GLuint glGenLists(int n) { (void)n; return 1; }
static inline void glDeleteLists(GLuint l, int n) { (void)l; (void)n; }
static inline void glNewList(GLuint l, int m) { (void)l; (void)m; }
static inline void glEndList(void) {}
static inline void glCallList(GLuint l) { (void)l; }
static inline void glBegin(int m) { (void)m; }
static inline void glEnd(void) {}
static inline void glColor3f(float r, float g, float b) { (void)r; (void)g; (void)b; }
static inline void glVertex3f(float x, float y, float z) { (void)x; (void)y; (void)z; }
static inline void glTranslatef(float x, float y, float z) { (void)x; (void)y; (void)z; }
static inline void glRotatef(float a, float x, float y, float z) { (void)a; (void)x; (void)y; (void)z; }
static inline void glScalef(float x, float y, float z) { (void)x; (void)y; (void)z; }
static inline void glPushMatrix(void) {}
static inline void glPopMatrix(void) {}
#endif
