// Included by the existing S3K player renderer. Both outfits share one sheet,
// one set of animation registrations, and the game's original hammer indices.
#include "hina_palette.generated.h"

static void drawHina(Animator* anim, Vector2* pos, uint32_t relative,
                     const uint8_t* frame, uint8_t* owner, bool trail, int selectedFrame) {
    uint8_t* player = trail ? trailPlayer : owner;
    const bool playerBody = isPlayerSlot(player) &&
        (trail || reinterpret_cast<const Animator*>(player + 0x138)->frames == anim->frames);
    const int form = playerBody ? *reinterpret_cast<const int32_t*>(player + 0x1f4) : 0;
    const bool isHyper = playerBody && *reinterpret_cast<const int32_t*>(player + 0x3a8) != 0;
    const bool changing = playerBody && anim->animationID == 55;
    const bool hanbok = changing ? selectedFrame >= 2 : (form == 2 || form == 4);
    const bool wet = waterVariant(sceneFolderCheck()) != 0;
    uint16_t saved[8][hinaColorCount];
    for (unsigned bank = 0; bank < 8; ++bank) {
        memcpy(saved[bank], palette[bank] + hinaFirstColor, sizeof(saved[bank]));
        memcpy(palette[bank] + hinaFirstColor, hinaColors[wet && bank == 1], sizeof(saved[bank]));
    }
    if (hanbok) {
        // Native STATICFRAMES may select the adjacent angled pose itself when
        // drawing a trail. Keep the native transform, duration and hitboxes.
        alignas(8) uint8_t copy[2][0x52];
        memcpy(copy[0], frame, sizeof(copy[0]));
        reinterpret_cast<int16_t*>(copy[0])[1] += hinaFormOffsetY;
        if (anim->rotationStyle == 5) {
            const uint8_t* angled = frame + anim->frameCount * 0x52;
            memcpy(copy[1], angled, sizeof(copy[1]));
            if (customSheets[angled[16]] == 22)
                reinterpret_cast<int16_t*>(copy[1])[1] += hinaFormOffsetY;
        }
        Animator visual = *anim;
        visual.frames = copy;
        visual.frameID = 0;
        visual.frameCount = 1;
        originalDraw(&visual, pos, relative);
    } else {
        originalDraw(anim, pos, relative);
    }
    for (unsigned bank = 0; bank < 8; ++bank)
        memcpy(palette[bank] + hinaFirstColor, saved[bank], sizeof(saved[bank]));
    if (playerBody && !trail) {
        const unsigned slot = player == gameBase + 0x377e360 ? 0 : 1;
        const int outfit = hanbok ? (isHyper ? 2 : 1) : 0;
        static int previous[] = {-1, -1};
        if (previous[slot] != outfit) {
            previous[slot] = outfit;
            fprintf(logFile, "hina_costume slot=%u outfit=%d form=%d hyper=%d anim=%d\n",
                    slot, outfit, form, int(isHyper), anim->animationID);
            fflush(logFile);
        }
    }
}
