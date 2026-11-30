#define EVERYS_RENDERER_BUILD
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <detours.h>
#include <intrin.h>
#include <cstring>
#include <initializer_list>
#include "LegacyRenderer.h"

namespace everys {
static Native native{};
static const Renderer* sonic1=nullptr;
static const Renderer* sonic2=nullptr;
static PackName packName=nullptr;
static bool started=false;
static uint8_t* gameBase=nullptr;

// Hite calls all Init callbacks before any PostInit. Both packages import
// the same versioned library and keep separate per-game render state.
bool RegisterEverysRenderer(Game game,const Renderer& renderer,PackName pack) {
    const Renderer*& slot=game==Game::Sonic1 ? sonic1 : sonic2;
    if (started || slot || !pack || (packName && packName!=pack)) return false;
    slot=&renderer;
    packName=pack;
    return true;
}
static const Renderer* active() {
    const char* pack=packName();
    if (pack && !_stricmp(pack,"Sonic1u")) return sonic1;
    if (pack && !_stricmp(pack,"Sonic2u")) return sonic2;
    return nullptr;
}
static void drawPlain(int x,int y,int w,int h,int sx,int sy,int sheet) {
    const auto* r=active();
    (r ? r->plain : native.plain)(x,y,w,h,sx,sy,sheet);
}
static void drawFlip(int x,int y,int w,int h,int sx,int sy,int dir,int sheet) {
    const auto* r=active();
    (r ? r->flip : native.flip)(x,y,w,h,sx,sy,dir,sheet);
}
static void drawRotate(int dir,int x,int y,int px,int py,int sx,int sy,int w,int h,int angle,int sheet) {
    const auto* r=active();
    (r ? r->rotate : native.rotate)(dir,x,y,px,py,sx,sy,w,h,angle,sheet);
}
static void drawZoom(int dir,int x,int y,int px,int py,int sx,int sy,int w,int h,int angle,int scale,int sheet) {
    const auto* r=active();
    (r ? r->zoom : native.zoom)(dir,x,y,px,py,sx,sy,w,h,angle,scale,sheet);
}
static void drawObject(const uint8_t* animation,const uint8_t* entity,int x,int y) {
    const auto* r=active();
    (r ? r->object : native.object)(animation,entity,x,y);
}
static void release(const char* path,int sheet) {
    // The game's stage-unload call must be identified here, before dispatch.
    const bool stageUnload=_ReturnAddress()==gameBase+0xda311;
    if (const auto* r=active()) r->release(path,sheet,stageUnload);
    else native.remove(path,sheet);
}
static uint8_t add(const char* path) {
    const auto* r=active();
    return (r && r->add ? r->add : native.add)(path);
}
static void fade(uint8_t dst,uint8_t a,uint8_t b,uint16_t amount,int start,int end) {
    const auto* r=active();
    (r && r->fade ? r->fade : native.fade)(dst,a,b,amount,start,end);
}
template<class F> static void attach(LONG& result,F& original,F handler) {
    if (result==NO_ERROR) result=DetourAttach(reinterpret_cast<void**>(&original),handler);
}
void StartEverysRenderer() {
    if (started) return;
    started=true;
    // Check each adapter's original version and function signatures while
    // the shared entries are still untouched, immediately before installation.
    for (auto slot : {&sonic1,&sonic2}) {
        if (*slot && !(*slot)->supported()) {
            (*slot)->finish(native,ERROR_REVISION_MISMATCH);
            *slot=nullptr;
        }
    }
    if (!sonic1 && !sonic2) return;
    gameBase=reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    native={reinterpret_cast<Plain>(gameBase+0xa7bd0),reinterpret_cast<Flip>(gameBase+0xa7d40),
            reinterpret_cast<Rotate>(gameBase+0xa6920),reinterpret_cast<Zoom>(gameBase+0xa6f50),
            reinterpret_cast<Object>(gameBase+0xc3770),reinterpret_cast<Remove>(gameBase+0xa9500),
            reinterpret_cast<Add>(gameBase+0xa53f0),reinterpret_cast<Fade>(gameBase+0xa9a90)};
    LONG result=DetourTransactionBegin();
    if (result==NO_ERROR) {
        result=DetourUpdateThread(GetCurrentThread());
        attach(result,native.plain,drawPlain); attach(result,native.flip,drawFlip);
        attach(result,native.rotate,drawRotate); attach(result,native.zoom,drawZoom);
        attach(result,native.object,drawObject); attach(result,native.remove,release);
        if (sonic2) { attach(result,native.add,add); attach(result,native.fade,fade); }
        if (result==NO_ERROR) result=DetourTransactionCommit();
        else DetourTransactionAbort();
    }
    for (const auto* r : {sonic1,sonic2}) if (r) r->finish(native,result);
}
}
