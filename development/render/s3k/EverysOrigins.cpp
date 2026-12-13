// Origins 2.0.2.2667 (Steam): scoped, reversible palette for approved art.
// No game data, animation, physics, save, or video writes.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <share.h>
#include <string>
#include <vector>
#include <detours.h>
#include <HiteModLoader.h>
#include "palette.generated.h"
#include "render.generated.h"
#include "special.generated.h"
#include "fans.generated.h"
#include "ui.generated.h"
#include "cutscenes.generated.h"
#include "branding.generated.h"
#include "sphere.generated.h"
#include "hands.generated.h"
#include "slot.generated.h"

struct Animator {
    void* frames;
    int32_t frameID;
    int16_t animationID, prevAnimationID, speed, timer, frameDuration, frameCount;
    uint8_t loopIndex, rotationStyle;
};
struct Vector2 { int32_t x, y; };
static_assert(sizeof(Animator) == 32);
using DrawFn = void(__fastcall*)(Animator*, Vector2*, uint32_t);
using LoadFn = uint16_t(__fastcall*)(const char*, uint8_t);
using SetColorFn = void(__fastcall*)(uint8_t, uint8_t, uint32_t);
using FadeFn = void(__fastcall*)(uint8_t, uint8_t, uint8_t, int32_t, int32_t, int32_t);
static FadeFn originalFade;
static unsigned fadeSamples;
static DrawFn originalDraw;
static LoadFn originalLoad;
static SetColorFn setColor;
static uint16_t (*palette)[256];
static const char* (__fastcall* packName)();
static uint8_t customSheets[256]{};
static bool tailSheets[256]{};
static bool animalSheets[256]{};
static unsigned tailSamples;
static uint64_t visualTick;
static int titleHandPose(unsigned tick) {
    const unsigned t = tick % 95;
    if (t < 24) return 0;
    if (t < 29) return 1;
    if (t < 36) return 2;
    if (t < 41) return 1;
    if (t < 46) return 3;
    if (t < 51) return 4;
    if (t < 59) return 5;
    if (t < 65) return 4;
    return 0;
}

static bool memberLayoutLogged;
static FILE* logFile;
static uint64_t customDraws = 0;
static bool seenAnimation[22][256]{};
static uint16_t customSheetIds[23];
static DWORD renderThread = 0;
static uint8_t* gameBase;
using TrailDrawFn = void(__fastcall*)(uint8_t*);
static TrailDrawFn originalTrailDraw;
static thread_local uint8_t* trailEntity;
static thread_local uint8_t* trailPlayer;
static bool auditTrails;
static std::string modDirectory;
static uint8_t* linePalette;
static bool seenWater[22][5][256]{};
static bool isS3K();
static bool isPlayerSlot(const uint8_t* entity) {
    return entity==gameBase+0x377e360 || entity==gameBase+0x377e360+0x868;
}
static void __fastcall drawTrail(uint8_t* entity) {
    // Native 1cfcc0 stores its source player at +60 and class ID at +68.
    // Native 1cfe40 renders the historical animators at +140 and +180.
    // Enter this context ONLY from that verified function, not a guessed NPC.
    const auto previousEntity=trailEntity, previousPlayer=trailPlayer;
    trailEntity=nullptr;trailPlayer=nullptr;
    if (entity && isS3K()) {
        auto player=*reinterpret_cast<uint8_t**>(entity+0x60);
        if (isPlayerSlot(player) &&
            *reinterpret_cast<uint32_t*>(entity+0x68)==*reinterpret_cast<uint16_t*>(player+0x3e)) {
            trailEntity=entity;trailPlayer=player;
        }
    }
    originalTrailDraw(entity);
    trailEntity=previousEntity;trailPlayer=previousPlayer;
}
static void __fastcall observeFade(uint8_t dest, uint8_t a, uint8_t b, int32_t amount, int32_t start, int32_t end) {
    if (isS3K() && dest<8 && a<8 && b<8 && fadeSamples++<180) {
        fprintf(logFile,"fade dest=%u a=%u b=%u amount=%d range=%d..%d a1=%04x a2=%04x b1=%04x b2=%04x\n",dest,a,b,amount,start,end,palette[a][1],palette[a][2],palette[b][1],palette[b][2]);
    }
    originalFade(dest,a,b,amount,start,end);
}
using SceneFolderCheck = uint32_t(__fastcall*)(const char*);
static SceneFolderCheck sceneFolderCheck() {
    auto table = *reinterpret_cast<uint8_t**>(gameBase + 0x2e70150);
    if (!table || *reinterpret_cast<void**>(table + 25 * 8) != gameBase + 0xfb940) return nullptr;
    return *reinterpret_cast<SceneFolderCheck*>(table + 25 * 8);
}
static uint8_t waterVariant(SceneFolderCheck folder) {
    if (!folder) return 0;
    if (folder("3K_AIZ1") || folder("3K_AIZ2")) return 1;
    if (folder("3K_ICZ1") || folder("3K_ICZ2") || folder("3K_ICZ")) return 2;
    if (folder("3K_HCZ1") || folder("3K_HCZ2")) return 3;
    if (folder("3K_CNZ") || folder("3K_LBZ1") || folder("3K_LBZ2")) return 4;
    return 0;
}
#ifdef EVERYS_DEV_HARNESS
static void* (__fastcall* originalLoop)(void*);
static int devButton = -1, devTicks = 0, devTotal = 0;
static bool devRelease = false;
static void* __fastcall devLoop(void* arg) {
    if ((devTicks > 0 || devRelease) && isS3K()) {
        auto controller = *reinterpret_cast<int32_t**>(gameBase + 0x2e70198);
        if (controller) {
            for (int slot = 0; slot < 2; ++slot) {
                for (int key = 0; key < 12; ++key) {
                    controller[slot * 36 + key * 3] = devTicks > 0 && key == devButton;
                    controller[slot * 36 + key * 3 + 1] = devTicks > 0 && key == devButton && devTicks == devTotal;
                }
            }
        }
        devRelease = devTicks == 1;
        if (devTicks > 0) --devTicks;
    }
    return originalLoop(arg);
}
#endif

static bool isS3K() {
    const char* name = packName ? packName() : nullptr;
    return name && _stricmp(name, "Sonic3ku") == 0;
}
#include "draw_result_flames_v391.inl"
static uint16_t __fastcall loadSheet(const char* path, uint8_t scope) {
    const uint16_t id = originalLoad(path, scope);
    resultFlames.loaded(id, isS3K() ? path : nullptr);
    if (id < 256) {
        tailSheets[id] = isS3K() && path && _stricmp(path, "3K_Players/Tails-Tail.gif") == 0;
        animalSheets[id] = isS3K() && path && _stricmp(path, "3K_Global/Animals.gif") == 0;
        customSheets[id] = 0;
        const char* names[] = {"GangZiProbe.gif", "YuniNormal.gif", "HuyaNormal.gif", "HuyaNPC.gif", "GangZiSuper.gif", "YuniSpecial.gif", "HuyaSpecial.gif", "EverysFans.gif", "GangZiUI.gif", "YuniUI.gif", "HuyaUI.gif", "GangZiCutscene.gif", "YuniCutscene.gif", "HuyaCutscene.gif", "EverysTitle.gif", "EverysEndLogo.gif", "GangZiSphere.gif", "YuniSphere.gif", "HuyaSphere.gif", "EverysBlueMenu.gif", "EverysSlotFaces.gif", "HinaPlayer.gif"};
        if (isS3K() && path) {
            for (int kind = 0; kind < int(sizeof(names)/sizeof(names[0])); ++kind) {
                std::string target = std::string("Everys_Research/") + names[kind];
                if (_stricmp(path, target.c_str()) == 0) {customSheets[id] = uint8_t(kind + 1);customSheetIds[kind+1]=id;}
            }
        }
        if (customSheets[id]) {
            fprintf(logFile, "sheet=%u kind=%u path=%s scope=%u\n", id, customSheets[id], path, scope);
            fflush(logFile);
        }
    }
    return id;
}

#include "hina_player_render.inl"

static void __fastcall drawSprite(Animator* animator, Vector2* position, uint32_t relative) {
    if (!animator || !animator->frames || animator->frameID < 0 ||
        animator->frameCount <= 0 || !isS3K()) {
        originalDraw(animator, position, relative);
        return;
    }
    auto scene = *reinterpret_cast<uint8_t**>(gameBase + 0x2e70188);
    void* owner = scene ? *reinterpret_cast<void**>(scene) : nullptr;
    // Native Player::Draw resolves STATICFRAMES before calling DrawSprite:
    // its stack copy uses rotationStyle=1 and frameID += frameCount on a
    // diagonal, but deliberately retains the base animation's frameCount.
    // This is valid adjacent-frame data, not an invalid animator. Validate
    // against the actual player member before accepting that extended index.
    bool adjacentFrame = false;
    if (animator->frameID >= animator->frameCount) {
        if (isPlayerSlot(static_cast<uint8_t*>(owner)) && animator->rotationStyle==1 && animator->frameCount<256) {
            for (const unsigned offset : {0x138u,0x158u}) {
                const auto source=reinterpret_cast<const Animator*>(static_cast<uint8_t*>(owner)+offset);
                adjacentFrame |= source->rotationStyle==5 && source->frames==animator->frames &&
                    source->animationID==animator->animationID && source->frameCount==animator->frameCount &&
                    source->frameID>=0 && source->frameID<source->frameCount &&
                    animator->frameID==source->frameID+source->frameCount;
            }
        }
        if (!adjacentFrame) {originalDraw(animator,position,relative);return;}
    }
    // Verified native stride; public RSDK header alone does not include hitboxes.
    const uint8_t* frame = static_cast<const uint8_t*>(animator->frames) + animator->frameID * 0x52;
    if (drawResultFlames(animator,position,relative,frame,owner==gameBase+0x377e360)) return;
    uint8_t kind = customSheets[frame[16]];
    const int selectedAnimation=animator->animationID+(adjacentFrame?1:0);
    const int selectedFrame=animator->frameID-(adjacentFrame?animator->frameCount:0);
    if (adjacentFrame) {
        static bool reported[256]{};
        const unsigned id=unsigned(animator->animationID);
        if(id<256&&!reported[id]) {reported[id]=true;fprintf(logFile,"native_adjacent anim=%d frame=%d count=%d selected=%d/%d\n",animator->animationID,animator->frameID,animator->frameCount,selectedAnimation,selectedFrame);}
    }
    unsigned trailDelay=0;
    if (owner==trailEntity && trailPlayer) {
        // Native first trail uses strength/2 (+180, four ticks old), second
        // uses strength*5/8 (+140, two ticks old). Distinguish equal poses too.
        const int strength=*reinterpret_cast<int32_t*>(trailEntity+0x200);
        const int alpha=*reinterpret_cast<int32_t*>(trailEntity+0x2c);
        const unsigned delay=alpha==(strength>>1) ? 4u : 2u;
        {
            auto past=reinterpret_cast<Animator*>(trailEntity+0x100+delay*0x20);
            if (past->frames==animator->frames && past->frameID==animator->frameID &&
                past->animationID==animator->animationID && past->frameCount==animator->frameCount) {
                trailDelay=delay;
            }
        }
    }
    const uint64_t poseTick=visualTick>=trailDelay ? visualTick-trailDelay : 0;
    if (tailSheets[frame[16]] && isPlayerSlot(static_cast<uint8_t*>(owner)) &&
        *reinterpret_cast<int32_t*>(static_cast<uint8_t*>(owner)+0x1a8)==2) {
        // This build's player body/tail animators were read at +138/+158.
        // DrawSprite receives stack COPIES and draws the tail first. Verify the
        // actual tail member matches before inspecting its corresponding body.
        auto body = reinterpret_cast<Animator*>(static_cast<uint8_t*>(owner) + 0x138);
        auto tail = reinterpret_cast<Animator*>(static_cast<uint8_t*>(owner) + 0x158);
        bool layout = tail->frames == animator->frames && tail->animationID==animator->animationID &&
            tail->frameID == selectedFrame && tail->frameCount == animator->frameCount;
        bool suppress = false;
        if (layout && body->frames && body->frameID >= 0 && body->frameID < body->frameCount && body->frameCount < 256) {
            const auto bodyFrame = static_cast<const uint8_t*>(body->frames) + body->frameID * 0x52;
            suppress = customSheets[bodyFrame[16]] == 2 || customSheets[bodyFrame[16]] == 6;
        }
        if (tailSamples++ < 24) {
            fprintf(logFile, "tail owner=%p layout_verified=%d suppress=%d\n", owner, int(layout), int(suppress));
        }
        if (suppress) return;
    }
    // The native STATICFRAMES path can read a second frame. Keep both slots
    // even when the replacement is otherwise a single render-only pose.
    alignas(8) uint8_t specialStorage[2][0x52];
    auto& specialFrame=specialStorage[0];
    Animator specialAnimator;
    if (kind==4 && animator->animationID==26 && animator->frameCount==1) {
        // Tornado::Draw uses a separate foreground glove after the plane.
        // Match its pixels to the actual Huya hand-signal body pose. Only the
        // stack render frame changes; the native player/animators stay intact.
        auto body=reinterpret_cast<const Animator*>(gameBase+0x377e360+0x138);
        if (body->frames && body->animationID==25 && body->frameCount==7 &&
            body->frameID>=0 && body->frameID<7) {
            const auto source=static_cast<const uint8_t*>(body->frames)+body->frameID*0x52;
            const auto rect=reinterpret_cast<const int16_t*>(source);
            const auto crop=huyaHandCrops[body->frameID];
            if (customSheets[source[16]]==4 && crop[2]>0 && crop[3]>0 &&
                crop[0]>=0 && crop[1]>=0 && crop[0]+crop[2]<=rect[2] && crop[1]+crop[3]<=rect[3]) {
                memcpy(specialFrame,frame,sizeof(specialFrame));
                auto target=reinterpret_cast<int16_t*>(specialFrame);
                target[0]=rect[0]+crop[0];target[1]=rect[1]+crop[1];
                target[2]=crop[2];target[3]=crop[3];
                target[4]=rect[4]+crop[0];target[5]=rect[5]+crop[1];
                specialFrame[16]=source[16];
                specialAnimator=*animator;specialAnimator.frames=specialFrame;specialAnimator.frameID=0;specialAnimator.frameCount=1;
                frame=specialFrame;
                static bool handSeen[7]{};
                if (!handSeen[body->frameID]) {handSeen[body->frameID]=true;fprintf(logFile,"huya_foreground_hand body_pose=%d source_pixels=1\n",body->frameID);}
            }
        }
    }
    int form=0,hyperMode=0,specialColor=0;
    if (owner && (kind==2 || kind==3 || kind==6 || kind==7)) {
        auto entity=trailDelay ? trailPlayer : static_cast<uint8_t*>(owner);
        // Native Player::Draw dispatches on +1a8 and calls the character palette
        // routine. Those routines use +1f4 (2=active,4=return) and +3a8 (Hyper).
        // This exact build was disassembled; runtime observation is logged too.
        bool player=isPlayerSlot(entity);
        const int expected=(kind==2 || kind==6)?2:4;
        if (player && *reinterpret_cast<int32_t*>(entity+0x1a8)==expected &&
            (trailDelay || reinterpret_cast<Animator*>(entity+0x138)->frames==animator->frames)) {
            form=*reinterpret_cast<int32_t*>(entity+0x1f4);
            hyperMode=*reinterpret_cast<int32_t*>(entity+0x3a8);
            static int previous[2][2]={{-1,-1},{-1,-1}};
            const int who=expected==2?0:1;
            if (previous[who][0]!=form || previous[who][1]!=hyperMode) {
                previous[who][0]=form;previous[who][1]=hyperMode;
                fprintf(logFile,"trio_form character=%d form=%d hyperMode=%d anim=%d palette2=%04x palette18=%04x\n",expected,form,hyperMode,animator->animationID,palette[0][2],palette[0][18]);
            }
            const int target=expected==2?6:7;
            if (((form==2 || form==4) || animator->animationID==55) &&
                customSheetIds[target]<256 && customSheets[customSheetIds[target]]==target) {
                for (const auto& replacement:specialFrames) {
                    if (replacement.kind!=target || replacement.animation!=selectedAnimation || replacement.frame!=selectedFrame) continue;
                    unsigned pose=0;
                    if (replacement.cycle==1) pose=(poseTick/8)&3;
                    else if (replacement.cycle==2) pose=(poseTick/12)&1;
                    else if (replacement.cycle==3) {pose=(poseTick/18)%4;if(pose==3)pose=0;if(poseTick%192>=187)pose=3;}
                    unsigned light=(poseTick/(target==6?8:5))&3;
                    memcpy(specialFrame,frame,sizeof(specialFrame));
                    memcpy(specialFrame,replacement.rect[pose*4+light],12);
                    specialFrame[16]=uint8_t(customSheetIds[target]);
                    if (animator->rotationStyle==5) {
                        // AfterImage::Draw may leave STATICFRAMES resolution
                        // to the renderer. Supply its paired angled pose too.
                        const EverysSpecialFrame* angled=nullptr;
                        for(const auto& candidate:specialFrames)
                            if(candidate.kind==target && candidate.animation==selectedAnimation+1 && candidate.frame==selectedFrame){angled=&candidate;break;}
                        if(!angled) break;
                        memcpy(specialStorage[1],frame+animator->frameCount*0x52,0x52);
                        memcpy(specialStorage[1],angled->rect[pose*4+light],12);
                        specialStorage[1][16]=uint8_t(customSheetIds[target]);
                    }
                    specialAnimator=*animator;specialAnimator.frames=specialFrame;specialAnimator.frameID=0;specialAnimator.frameCount=1;
                    frame=specialFrame;kind=uint8_t(target);
                    break;
                }
            }
        }
    }
    if (animalSheets[frame[16]] && customSheetIds[8]<256 && customSheets[customSheetIds[8]]==8) {
        const int character=*reinterpret_cast<int32_t*>(gameBase+0x377e360+0x1a8);
        const int fan=character==1?0:character==2?1:character==4?2:-1;
        if (fan>=0) {
            for (const auto& replacement:fanFrames) {
                if (replacement.animation!=animator->animationID || replacement.frame!=animator->frameID) continue;
                memcpy(specialFrame,frame,sizeof(specialFrame));
                memcpy(specialFrame,replacement.rect[fan],12);
                specialFrame[16]=uint8_t(customSheetIds[8]);
                specialAnimator=*animator;specialAnimator.frames=specialFrame;specialAnimator.frameID=0;specialAnimator.frameCount=1;
                frame=specialFrame;kind=8;
                static bool reported[3]{};
                if (!reported[fan]) {reported[fan]=true;fprintf(logFile,"fan_main_character=%d fan=%d\n",character,fan);}
                break;
            }
        }
    }
    if (!kind) {
        originalDraw(animator, position, relative);
        return;
    }
    if (renderThread && renderThread != GetCurrentThreadId()) {
        originalDraw(animator, position, relative);
        return;
    }
    renderThread = GetCurrentThreadId();
    if (kind==22) {
        drawHina(animator, position, relative, frame, static_cast<uint8_t*>(owner), trailDelay != 0, selectedFrame);
        return;
    }
    if (kind==21) {
        // Native Slot::Draw (10bb50) adjusts source Y/height before each
        // DrawSprite call. Preserve those scanlines and original symbol colors.
        // Only our formerly-unused indices32..63 carry the four approved faces.
        uint16_t savedSlot[8][32];
        for (int bank=0;bank<8;++bank) {
            memcpy(savedSlot[bank],palette[bank]+32,sizeof(savedSlot[bank]));
            for (int i=0;i<32;++i) setColor(uint8_t(bank),uint8_t(32+i),slotFaceColors[i]);
        }
        originalDraw(animator,position,relative);
        for (int bank=0;bank<8;++bank) memcpy(palette[bank]+32,savedSlot[bank],sizeof(savedSlot[bank]));
        return;
    }
    if (kind==15 || kind==16 || kind==20) {
        // The high-color approved art is partitioned into disjoint 15x15 tiles,
        // each with <=225 colors. Native DrawSprite still owns clipping,
        // direction, transforms, ink and relative positioning. No global art
        // quantization and no writes to player/scene/animation state.
        int titleFrame = animator->frameID;
        if (kind == 15 && animator->animationID == 0) {
            static uint64_t start = 0, last = 0;
            if (!last || visualTick > last + 3) start = visualTick;
            last = visualTick;
            const uint64_t age = visualTick - start;
            if (age < 9) titleFrame = 14;
            else if (age < 65) titleFrame = int((age-9)/7);
            else titleFrame = 8+titleHandPose(unsigned(age-65));
        }
        for (const auto& replacement:brandFrames) {
            if (replacement.kind!=kind || replacement.animation!=animator->animationID || replacement.frame!=titleFrame) continue;
            LARGE_INTEGER beginBrand,endBrand,clockHz;QueryPerformanceCounter(&beginBrand);QueryPerformanceFrequency(&clockHz);
            uint16_t savedBrand[8][255];
            for (int bank=0;bank<8;++bank) memcpy(savedBrand[bank],palette[bank]+1,sizeof(savedBrand[bank]));
            alignas(8) uint8_t tileFrame[0x52];memcpy(tileFrame,frame,sizeof(tileFrame));
            Animator tileAnimator=*animator;tileAnimator.frames=tileFrame;tileAnimator.frameID=0;tileAnimator.frameCount=1;
            for (int i=0;i<replacement.count;++i) {
                const auto& part=brandParts[replacement.first+i];
                memcpy(tileFrame,part.rect,12);
                for (int bank=0;bank<8;++bank) memcpy(palette[bank]+1,brandColors+part.colors,part.count*sizeof(uint16_t));
                originalDraw(&tileAnimator,position,relative);
            }
            for (int bank=0;bank<8;++bank) memcpy(palette[bank]+1,savedBrand[bank],sizeof(savedBrand[bank]));
            bool brandRestored=true;
            for (int bank=0;bank<8;++bank) brandRestored &= memcmp(palette[bank]+1,savedBrand[bank],sizeof(savedBrand[bank]))==0;
            QueryPerformanceCounter(&endBrand);
            static unsigned brandSamples=0;
            if (replacement.count>20 && brandSamples++<20) fprintf(logFile,"branding_us=%lld tiles=%d\n",(endBrand.QuadPart-beginBrand.QuadPart)*1000000/clockHz.QuadPart,replacement.count);
            const int anim=animator->animationID;
            if (anim>=0 && anim<256 && (!seenAnimation[kind][anim] || !brandRestored)) {
                seenAnimation[kind][anim]=true;
                fprintf(logFile,"branding kind=%u anim=%d frame=%d tiles=%d palette_restored=%d\n",kind,anim,animator->frameID,replacement.count,int(brandRestored));
            }
            return;
        }
        originalDraw(animator,position,relative);return;
    }
    const auto folder = sceneFolderCheck();
    const uint8_t wet = waterVariant(folder);
    const bool hemAnimation = (selectedAnimation == 11 && animator->frameCount == 4)   // Run
                           || (selectedAnimation == 55 && animator->frameCount == 19); // Transform
    const bool endingHem = kind == 5 && hemAnimation && folder && folder("3K_Ending");
    unsigned bankMask = 0;
    for (int y=0; y<240; ++y) bankMask |= 1u << (linePalette[y] & 7);
    if (!seenWater[kind][wet][bankMask]) {
        seenWater[kind][wet][bankMask] = true;
        fprintf(logFile, "water kind=%u variant=%u bank_mask=%02x native0=%04x native1=%04x native4=%04x\n", kind, wet, bankMask, palette[0][2], palette[1][2],palette[4][2]);
    }
    if (kind==5) {
        static uint16_t last[31]{};static unsigned samples=0;
        if (samples<80 && memcmp(last,palette[0]+1,sizeof(last))) {
            memcpy(last,palette[0]+1,sizeof(last));++samples;
            fprintf(logFile,"super_native anim=%d frame=%d palette=",animator->animationID,animator->frameID);
            for (int i=0;i<31;++i) fprintf(logFile,"%04x,",last[i]);
            fprintf(logFile,"\n");
        }
    }
    // The three native yellow pulse states were observed during the real AIZ
    // intro. Reuse the authored AIR dress ramp on exactly that native rhythm.
    // No timer-driven global palette, guessed player state or save writes.
    int superPulse = 0;
    int hyperPhase = -1;
    if (kind==5) {
        // These complete triples were sampled INSIDE native player DrawSprite,
        // not from the restored level palette between frames. Keep the native
        // six-phase + white cadence; tint only the three authored dress colors.
        static const uint16_t hyperNative[7][3] = {
            {0xc714,0xc708,0xc600},{0xe718,0xe710,0xe608},
            {0xe71c,0xe618,0xe514},{0xe71c,0xe61c,0xc518},
            {0xc71c,0xa61c,0x851c},{0xc718,0xa714,0x0704},
            {0xe71c,0xe71c,0xe71c}
        };
        for (int p=0;p<7;++p)
            if (!memcmp(palette[0]+2,hyperNative[p],sizeof(hyperNative[p]))) hyperPhase=p;
        static bool hyperReported[7]{};
        if (hyperPhase>=0 && !hyperReported[hyperPhase]) {
            hyperReported[hyperPhase]=true;
            fprintf(logFile,"hyper_phase=%d native=%04x,%04x,%04x\n",hyperPhase,palette[0][2],palette[0][3],palette[0][4]);
        }
        if (palette[0][3]==0xe710) superPulse=170;
        else if (palette[0][3]==0xe718) superPulse=256;
        static bool reported[3]{};
        unsigned phase=superPulse==256?2:superPulse?1:0;
        if (!reported[phase]) {reported[phase]=true;fprintf(logFile,"super_pulse phase=%u amount=%d\n",phase,superPulse);}
    }
    if (kind==6) specialColor=hyperMode ? 2+((visualTick/12)&3) : ((visualTick/24)&1);
    else if (kind==7) specialColor=hyperMode ? 1+(visualTick/8)%6 : 0;
    const bool saveTv = kind == 11 && animator->animationID == 10 && reinterpret_cast<const int16_t*>(frame)[1] >= 160;
    const int entries=saveTv ? saveTvLastColor : kind>=17 ? 31 : (kind>=12 ? cutsceneColorCounts[kind-12] : (kind>=9 ? uiColorCounts[kind-9] : ((kind==6 || kind==7) ? 63 : 31)));
    uint16_t saved[8][255];
    for (int bank = 0; bank < 8; ++bank) {
        memcpy(saved[bank], palette[bank] + 1, entries*sizeof(uint16_t));
        for (int index = 1; index <= entries; ++index) {
            const int variant=bank == 1 ? wet : 0;
            uint32_t color=kind>=17 ? sphereColors[kind-17][index] : (kind>=12 ? cutsceneColors[kind-12][index] : (kind>=9 ? uiColors[kind-9][index] : (kind==8 ? fanColors[index] : (kind>=6 ? trioSpecialColors[kind-6][specialColor][variant][index] : characterWaterColors[kind-1][variant][index]))));
            if (kind == 5 && index == 16) {
                // The opened skirt and the flying hem share one embroidery color.
                color = endingHem ? cutsceneColors[0][32] : characterWaterColors[4][variant][11];
            } else if (kind==5 && hyperPhase>=0 && hyperPhase<6 && (index==22 || index==25 || index==29)) {
                color=gangziHyperColors[variant][hyperPhase][index];
            } else if (kind==5 && (superPulse || hyperPhase==6) && (index==22 || index==25 || index==29)) {
                const uint32_t bright=hyperPhase==6 ? characterWaterColors[0][variant][1] : gangziSuperBright[variant][index];
                const int amount=hyperPhase==6 ? 112 : superPulse;
                uint32_t blended=0;
                for (int shift=0;shift<=16;shift+=8) {
                    int a=(color>>shift)&255,b=(bright>>shift)&255;
                    blended|=uint32_t((a*(256-amount)+b*amount)/256)<<shift;
                }
                color=blended;
            }
            setColor(uint8_t(bank),uint8_t(index),color);
        }
    }
    // Optional local read-only evidence. The marker and dumps are never shipped.
    static unsigned trailAudits[22]{};
    auto screen=*reinterpret_cast<uint8_t**>(gameBase+0x2e70190);
    const int* metrics=screen ? reinterpret_cast<int*>(screen+1280*240*2) : nullptr;
    std::vector<uint16_t> trailBefore;
    int trailHeader[20]{};
    uint16_t trailPalette[256]{};
    uint8_t originalAnimator[sizeof(Animator)]{},originalEntity[0x220]{};
    if (trailDelay && auditTrails && trailAudits[kind]<100 && metrics &&
        metrics[2]>=320 && metrics[2]<=1280 && metrics[3]==240 && metrics[6]>=metrics[2] && metrics[6]<=1280) {
        trailBefore.resize(metrics[6]*240);memcpy(trailBefore.data(),screen,trailBefore.size()*2);
        trailHeader[0]=metrics[2];trailHeader[1]=240;trailHeader[2]=metrics[6];trailHeader[3]=kind;
        trailHeader[4]=animator->animationID;trailHeader[5]=animator->frameID;
        for(int i=0;i<6;++i)trailHeader[6+i]=reinterpret_cast<const int16_t*>(frame)[i];
        trailHeader[12]=*reinterpret_cast<int32_t*>(trailEntity+0x2c);trailHeader[13]=trailEntity[0x5c];
        trailHeader[14]=trailEntity[0x56];trailHeader[15]=trailDelay;trailHeader[16]=specialColor;
        trailHeader[17]=wet;trailHeader[18]=frame[16];trailHeader[19]=form;
        memcpy(trailPalette,palette[0],sizeof(trailPalette));
        memcpy(originalAnimator,animator,sizeof(Animator));memcpy(originalEntity,trailEntity,sizeof(originalEntity));
    }
    if (frame==specialFrame) {
        originalDraw(&specialAnimator,position,relative);
    } else if (kind == 2 && animator->animationID == 75 && hasFlightCycle) {
        alignas(8) uint8_t renderFrame[0x52];
        memcpy(renderFrame, frame, sizeof(renderFrame));
        memcpy(renderFrame, flightFrames[(poseTick / 8) & 3], sizeof(flightFrames[0]));
        Animator visual = *animator;
        visual.frames = renderFrame; visual.frameID = 0; visual.frameCount = 1;
        originalDraw(&visual, position, relative);
    } else originalDraw(animator, position, relative);
    if (!trailBefore.empty() && memcmp(trailBefore.data(),screen,trailBefore.size()*2)) {
        char name[64];sprintf_s(name,"/trail_%u_%03u.bin",kind,trailAudits[kind]++);
        FILE* output=nullptr;fopen_s(&output,(modDirectory+name).c_str(),"wb");
        if(output){fwrite(trailHeader,sizeof(trailHeader),1,output);fwrite(trailPalette,sizeof(trailPalette),1,output);
            fwrite(trailBefore.data(),2,trailBefore.size(),output);fwrite(screen,2,trailBefore.size(),output);fclose(output);}
        fprintf(logFile,"trail kind=%u character=%d anim=%d frame=%d delay=%u form=%d hyper=%d ink=%u alpha=%d native_state_unchanged=%d\n",
            kind,*reinterpret_cast<int32_t*>(trailPlayer+0x1a8),animator->animationID,animator->frameID,trailDelay,form,hyperMode,trailEntity[0x5c],
            *reinterpret_cast<int32_t*>(trailEntity+0x2c),int(!memcmp(originalAnimator,animator,sizeof(Animator))&&!memcmp(originalEntity,trailEntity,sizeof(originalEntity))));
    }
    for (int bank = 0; bank < 8; ++bank)
        memcpy(palette[bank] + 1, saved[bank], entries*sizeof(uint16_t));
    bool restored = true;
    for (int bank = 0; bank < 8; ++bank)
        restored &= memcmp(palette[bank] + 1, saved[bank], entries*sizeof(uint16_t)) == 0;
    ++customDraws;
    const int anim = animator->animationID;
    if ((anim >= 0 && anim < 256 && !seenAnimation[kind][anim]) || !restored || customDraws % 600 == 0) {
        if (anim >= 0 && anim < 256) seenAnimation[kind][anim] = true;
        fprintf(logFile, "draw=%llu kind=%u anim=%d frame=%d sheet=%u restored=%d thread=%lu\n",
                customDraws, kind, anim, animator->frameID, frame[16], int(restored), renderThread);
        fflush(logFile);
    }
}

extern "C" __declspec(dllexport) void Init(ModInfo* info) {
    if (!info || !info->CurrentMod || !info->ModLoader) return;
    const std::string logPath = std::string(info->CurrentMod->Path) + "/EverysOrigins.log";
    logFile = _fsopen(logPath.c_str(), "a", _SH_DENYNO);
    if (!logFile) return;
    setvbuf(logFile, nullptr, _IONBF, 0);
    fprintf(logFile, "STELLIVE FAN MODE - Origins S3K development prototype 0.0.47\n");
    memset(customSheetIds,0xff,sizeof(customSheetIds));
    if (info->ModLoader->MajorVersion < 1 || (info->ModLoader->MajorVersion == 1 && info->ModLoader->MinorVersion < 1)) return;
    packName = info->ModLoader->GetDataPackName;
    auto base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    modDirectory = info->CurrentMod->Path;
    auditTrails=GetFileAttributesA((modDirectory+"/audit-trails.local").c_str())!=INVALID_FILE_ATTRIBUTES;
    const auto dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    const auto nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    const uint8_t drawPrefix[] = {0x48,0x8b,0xc4,0x48,0x81,0xec,0xa8,0,0,0,0x4c,0x8b,0xc9,0x48,0x85,0xc9};
    const uint8_t loadPrefix[] = {0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10,0x48,0x89,0x74,0x24,0x18,0x57};
    const uint8_t fadePrefix[] = {0x40,0x57,0x0f,0xb6,0xfa,0x44,0x0f,0xb6,0xd1,0x80,0xf9,0x07};
    const uint8_t trailPrefix[] = {0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x6c,0x24,0x18,0x48,0x89,0x74,0x24,0x20,0x57};
    if (nt->FileHeader.TimeDateStamp != 0x65041afb || nt->OptionalHeader.SizeOfImage != 0x1b93d000 ||
        memcmp(base + 0xdb570, drawPrefix, sizeof(drawPrefix)) ||
        memcmp(base + 0xef9a0, loadPrefix, sizeof(loadPrefix)) || memcmp(base + 0xef610, fadePrefix, sizeof(fadePrefix)) ||
        memcmp(base + 0x1cfe40, trailPrefix, sizeof(trailPrefix))) {
        fprintf(logFile, "Unsupported executable: hooks not installed.\n");
        return;
    }
    originalDraw = reinterpret_cast<DrawFn>(base + 0xdb570);
    originalLoad = reinterpret_cast<LoadFn>(base + 0xef9a0);
    setColor = reinterpret_cast<SetColorFn>(base + 0xf0630);
    originalFade = reinterpret_cast<FadeFn>(base + 0xef610);
    originalTrailDraw = reinterpret_cast<TrailDrawFn>(base + 0x1cfe40);
    palette = reinterpret_cast<uint16_t(*)[256]>(base + 0x34c3290);
    // Verified from native SetActivePalette's RIP-relative target.
    linePalette = base + 0x371c370;
    LONG result = DetourTransactionBegin();
    if (result == NO_ERROR) result = DetourUpdateThread(GetCurrentThread());
    if (result == NO_ERROR) result = DetourAttach(reinterpret_cast<PVOID*>(&originalDraw), drawSprite);
    if (result == NO_ERROR) result = DetourAttach(reinterpret_cast<PVOID*>(&originalLoad), loadSheet);
    if (result == NO_ERROR) result = DetourAttach(reinterpret_cast<PVOID*>(&originalFade), observeFade);
    if (result == NO_ERROR) result = DetourAttach(reinterpret_cast<PVOID*>(&originalTrailDraw), drawTrail);
#ifdef EVERYS_DEV_HARNESS
    originalLoop = reinterpret_cast<void*(__fastcall*)(void*)>(base + 0x102840);
    if (result == NO_ERROR) result = DetourAttach(reinterpret_cast<PVOID*>(&originalLoop), devLoop);
#endif
    if (result == NO_ERROR) result = DetourTransactionCommit();
    else DetourTransactionAbort();
    fprintf(logFile, "hook_result=%ld base=%p\n", result, base);
    if (result == NO_ERROR) {
        gameBase = base;
        // No automatic IncludeDir: a rejected executable must not load our
        // indexed art without its matching palette hook.
        // This Hite build concatenates include + datapack without a separator.
        info->ModLoader->AddInclude((modDirectory + "/resources/").c_str(), true);
        fprintf(logFile, "resources_enabled=1\n");
    }
}

// Local test build only. This calls the engine's own scene transition and must
// never be compiled into a release. The launcher uses copied, redirected saves.
extern "C" __declspec(dllexport) void OnRsdkFrame() {
    ++visualTick; // Render-only clock, never writes native animation/state.
#ifdef EVERYS_DEV_HARNESS
    static ULONGLONG nextPoll = 0;
    static bool used = false;
    if (!gameBase || !isS3K() || GetTickCount64() < nextPoll) return;
    nextPoll = GetTickCount64() + 250;
    FILE* input = _fsopen((modDirectory + "/dev-input.txt").c_str(), "r", _SH_DENYNO);
    static int lastSerial = -1;
    if (input) {
        int serial = 0, button = -1, ticks = 0;
        if (fscanf_s(input, "%d %d %d", &serial, &button, &ticks) == 3 &&
            serial != lastSerial && button >= -1 && button < 12 && ticks > 0 && ticks <= 600) {
            lastSerial = serial; devButton = button; devTicks = ticks; devTotal = ticks;
            fprintf(logFile, "DEV INPUT serial=%d button=%d ticks=%d\n", serial, button, ticks);
        }
        fclose(input);
    }
    if (used) return;
    FILE* file = _fsopen((modDirectory + "/dev-scene.txt").c_str(), "r", _SH_DENYNO);
    if (!file) return;
    char command[80]{};
    fgets(command, sizeof(command), file);
    fclose(file);
    if (strcmp(command, "AIZ1") != 0) return;
    auto table = *reinterpret_cast<uint8_t**>(gameBase + 0x2e70150);
    if (!table) return;
    auto setScene = *reinterpret_cast<void(__fastcall**)(const char*, const char*)>(table + 168);
    auto loadScene = *reinterpret_cast<void(__fastcall**)()>(table + 208);
    used = true;
    fprintf(logFile, "DEV HARNESS: native SetScene Regular Stages / Angel Island Zone 1\n");
    setScene("Regular Stages", "Angel Island Zone 1");
    loadScene();
#endif
}
