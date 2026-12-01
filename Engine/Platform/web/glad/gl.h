// Strata Engine - Canyon Lake Labs
// WebGL2 (GLES3) stand-in for the desktop glad header. Only used by the Emscripten build.
#pragma once
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>

// Desktop-only enums/functions the engine references; no-ops or ES equivalents on the web.
#ifndef GL_FILL
#define GL_FILL 0x1B02
#define GL_LINE 0x1B01
#endif
#ifndef GL_FRONT_AND_BACK
#define GL_FRONT_AND_BACK 0x0408
#endif
#ifndef GL_NONE
#define GL_NONE 0
#endif
inline void glPolygonMode(unsigned, unsigned) {}
#define GLAD_VERSION_MAJOR(v) 3
#define GLAD_VERSION_MINOR(v) 0
