#ifndef GL_GL_H_STUB_FOR_COMPILE_CHECKS
#define GL_GL_H_STUB_FOR_COMPILE_CHECKS
//-----------------------------------------------------------------------------
// NOT A REAL OpenGL HEADER.
//
// Declaration-only stand-in used by tools/check_posix_build.sh so that
// src/platform/backend_sdl2_gl3.cpp can be parsed on a machine without
// libgl-dev. Never put this directory on the include path of a real build:
// the system <GL/gl.h> is much larger and its types come with it.
//
// Only the two entry points the backend calls are declared. On Linux they are
// exported straight from libGL.so (GL 1.1 core, no loader needed), which is why
// the real header is only needed for the prototypes.
//-----------------------------------------------------------------------------

typedef unsigned int GLenum;
typedef unsigned int GLuint;
typedef int          GLint;
typedef float        GLfloat;
typedef unsigned char GLboolean;

#define GL_COLOR_BUFFER_BIT 0x00004000
#define GL_DEPTH_BUFFER_BIT 0x00000100

#ifdef __cplusplus
extern "C" {
#endif

void glClearColor(GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha);
void glClear(GLenum mask);
const unsigned char* glGetString(GLenum name);

#ifdef __cplusplus
}
#endif

#endif
