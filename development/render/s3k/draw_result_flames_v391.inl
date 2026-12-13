// Called only on validated sprite frames in the S3K renderer.
#include "result_flames_v391.h"
static ResultFlames::State resultFlames;

static bool drawResultFlames(Animator* animator, Vector2* position, uint32_t relative, const uint8_t* frame, bool playerOne) {
    using namespace ResultFlames;
    const auto page=resultFlames.pages[frame[16]];
    if (page==Sheet::Other && !playerOne) return false;
    if (renderThread && renderThread!=GetCurrentThreadId()) return false;
    if (playerOne) resultFlames.playerOne(customSheets[frame[16]]);
    if (page==Sheet::Other) return false;
    int16_t r[4];
    memcpy(r,frame,sizeof(r));
    if (page!=Sheet::Act && page!=Sheet::Special) {
        resultFlames.observe(page,animator->animationID,r[0],r[1],r[2],r[3]);
        return false;
    }
    const auto* mark=resultFlames.label(page,r[0],r[1],r[2],r[3]);
    if (!mark) return false;
    const auto who=resultFlames.ownerOf(*mark,page);
    if (who>=Unknown) return false;
    if (!renderThread) renderThread=GetCurrentThreadId();
    {
        ScopedInk ink(palette,mark->ink,who);
        originalDraw(animator,position,relative);
    }
    // A bounded receipt mirrors the existing renderer's first-draw log.
    static bool reported[4][13]{};
    const int row=page==Sheet::Act ? int(mark-act)%2 : 2+int(mark-special);
    const int cell=page==Sheet::Act ? int(mark-act) : 8+int(mark-special);
    if (!reported[who][cell]) {
        reported[who][cell]=true;
        fprintf(logFile,"result_flame actor=%u row=%d rect=%d,%d,%d,%d rgb565=%04x,%04x,%04x\n",
            unsigned(who),row,r[0],r[1],r[2],r[3],colors[who][0],colors[who][1],colors[who][2]);
    }
    return true;
}
