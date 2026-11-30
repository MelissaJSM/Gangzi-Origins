#pragma once
#include <cstdint>

namespace everys {
enum class Game { Sonic1, Sonic2 };
using Plain = void (*)(int,int,int,int,int,int,int);
using Flip = void (*)(int,int,int,int,int,int,int,int);
using Rotate = void (*)(int,int,int,int,int,int,int,int,int,int,int);
using Zoom = void (*)(int,int,int,int,int,int,int,int,int,int,int,int);
using Object = void (*)(const uint8_t*,const uint8_t*,int,int);
using Remove = void (*)(const char*,int);
using Add = uint8_t (*)(const char*);
using Fade = void (*)(uint8_t,uint8_t,uint8_t,uint16_t,int,int);

struct Native {
    Plain plain; Flip flip; Rotate rotate; Zoom zoom;
    Object object; Remove remove; Add add; Fade fade;
};
struct Renderer {
    Plain plain; Flip flip; Rotate rotate; Zoom zoom;
    Object object;
    void (*release)(const char*,int,bool);
    Add add;
    Fade fade;
    bool (*supported)();
    void (*finish)(const Native&,long);
};
using PackName = const char* (*)();
#ifdef EVERYS_RENDERER_BUILD
#define EVERYS_API __declspec(dllexport)
#else
#define EVERYS_API __declspec(dllimport)
#endif
extern "C" EVERYS_API bool RegisterEverysRenderer(Game game,const Renderer& renderer,PackName pack);
extern "C" EVERYS_API void StartEverysRenderer();
}
