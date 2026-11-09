#include <SDL.h>
#include <cassert>
#include <cstring>
#include <stdexcept>
#include <iostream>
#include <cstdlib>

namespace {
void environment(const char* key,const char* value) {
#ifdef _WIN32
    _putenv_s(key,value);
#else
    setenv(key,value,1);
#endif
}
int selected=-2;
Uint32 flags=0;
SDL_Renderer* fakeCreate(SDL_Window*,int index,Uint32 requested) {
    selected=index;flags=requested;
    return reinterpret_cast<SDL_Renderer*>(1);
}
int fakeCount() {return 2;}
int fakeDriver(int index,SDL_RendererInfo* info) {
    *info={};info->name=index==0?"opengl":"software";
    info->flags=index==0?SDL_RENDERER_ACCELERATED:SDL_RENDERER_SOFTWARE;return 0;
}
int fakeInfo(SDL_Renderer*,SDL_RendererInfo* info) {return fakeDriver(selected,info);}
void fakeDestroy(SDL_Renderer*) {}
}
#define SDL_CreateRenderer fakeCreate
#define SDL_GetNumRenderDrivers fakeCount
#define SDL_GetRenderDriverInfo fakeDriver
#define SDL_GetRendererInfo fakeInfo
#define SDL_DestroyRenderer fakeDestroy
#include "sdl_host.hpp"

int main() {
#ifdef _WIN32
    environment("STELLAR7_SAFE_MODE","");
    assert(stellar7::hostSafeMode());
#endif
    environment("STELLAR7_SAFE_MODE","1");
    environment("STELLAR7_HOST_CONTROLLERS","1");
    assert(stellar7::sdlHost::initFlags()==(SDL_INIT_VIDEO|SDL_INIT_AUDIO));
    SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER,"opengl",SDL_HINT_OVERRIDE);
    stellar7::sdlHost::configureHost();
    assert(std::strcmp(SDL_GetHint(SDL_HINT_FRAMEBUFFER_ACCELERATION),"0")==0);
    assert(std::strcmp(SDL_GetHint(SDL_HINT_RENDER_DRIVER),"software")==0);
    stellar7::sdlHost::createRenderer(nullptr);
    if(selected!=1 || flags!=SDL_RENDERER_SOFTWARE) {
        std::cerr<<"safe startup allowed automatic/accelerated renderer selection\n";return 1;
    }
    environment("STELLAR7_SAFE_MODE","0");
    environment("STELLAR7_HOST_RENDERER","");
    environment("STELLAR7_HOST_CONTROLLERS","0");
    assert(stellar7::sdlHost::initFlags()==(SDL_INIT_VIDEO|SDL_INIT_AUDIO));
    environment("STELLAR7_HOST_CONTROLLERS","1");
    assert((stellar7::sdlHost::initFlags()&SDL_INIT_JOYSTICK)!=0);
    stellar7::sdlHost::createRenderer(nullptr);assert(selected==-1&&flags==0);
    environment("STELLAR7_HOST_RENDERER","software");
    stellar7::sdlHost::configureHost();
    stellar7::sdlHost::createRenderer(nullptr);
    assert(selected==1&&flags==SDL_RENDERER_SOFTWARE);
    assert(std::strcmp(SDL_GetHint(SDL_HINT_FRAMEBUFFER_ACCELERATION),"0")==0);
    assert((stellar7::sdlHost::initFlags()&SDL_INIT_JOYSTICK)!=0);
    std::cout<<"SDL safe renderer/framebuffer/controller policy PASS\n";
}
