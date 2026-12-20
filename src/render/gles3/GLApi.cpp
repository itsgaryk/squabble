#include "render/gles3/GLApi.h"

namespace XBJam::gles3 {

const char* GLApi::Load(void* (*getProc)(const char*)) {
#define SQ_GL_LOAD(ret, name, args)                                                     \
    name = reinterpret_cast<ret(SQ_GLAPIENTRY*) args>(getProc(#name));                  \
    if (!name) return #name;
    SQ_GL_FUNCTIONS(SQ_GL_LOAD)
#undef SQ_GL_LOAD
    glClearDepthf = reinterpret_cast<void(SQ_GLAPIENTRY*)(GLfloat)>(getProc("glClearDepthf"));
    glClearDepth = reinterpret_cast<void(SQ_GLAPIENTRY*)(double)>(getProc("glClearDepth"));
    if (!glClearDepthf && !glClearDepth) return "glClearDepthf";
    return nullptr;
}

} // namespace XBJam::gles3
