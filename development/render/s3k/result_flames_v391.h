// Local to the existing Sonic3ku renderer. No global palette replacement.
// The small white center stays native: the same white is shared by the letters.
#pragma once
#include <cstdint>
#include <cstring>

namespace ResultFlames {
enum class Sheet : uint8_t {
    Other, Act, Special, GangziRun, YuniRun, HuyaRun, HinaRun,
    GangziName, YuniName, HuyaName, HinaName
};
enum Leader : uint8_t { Gangzi, Yuni, Huya, Hina, Unknown };

struct Ink { uint8_t bright, mid, edge; };
struct Label {
    int x, y, width;
    Leader actor;
    Ink ink;
};
constexpr Label act[] = {
    {92,   1, 48, Gangzi, {2,3,4}},    {92,  21, 48, Gangzi, {2,3,4}},
    {141,  1, 48, Yuni,   {8,9,11}},   {141, 21, 48, Yuni,   {8,9,11}},
    {190,  1, 48, Huya,   {18,19,20}}, {190, 21, 48, Huya,   {18,19,20}},
    {158, 78, 48, Hina,   {77,76,75}}, {158, 58, 48, Hina,   {77,76,75}}
};
constexpr Ink blueSphere{130,131,132};
constexpr Label special[] = {
    {1,352,48,Unknown,blueSphere}, {1,472,88,Unknown,blueSphere},
    {1,392,64,Unknown,blueSphere}, {1,432,72,Unknown,blueSphere},
    {1,512,88,Unknown,blueSphere}
};
// Bright edge, body, outline. The same four nameplates are in the v389 trailer.
constexpr uint16_t pixel(uint32_t rgb) {
    return uint16_t(((rgb>>8)&0xf800) | ((rgb>>5)&0x07e0) | ((rgb>>3)&31));
}
constexpr uint16_t colors[4][3] = {
    {pixel(0x01cdff),pixel(0x0057f0),pixel(0x103dba)},
    {pixel(0x3fffd3),pixel(0x009bc7),pixel(0x1754bd)},
    {pixel(0xfa4bea),pixel(0x6823d8),pixel(0x30138e)},
    {pixel(0xff8b6b),pixel(0xd8204d),pixel(0x990141)}
};
struct State {
    Sheet pages[256]{};
    Leader active = Unknown;
    Leader actLeader = Unknown;
    bool runnerSeen = false;

    void loaded(uint16_t id, const char* path) {
        if (id >= 256) return;
        pages[id] = Sheet::Other;
        if (!path) return;
        if (_stricmp(path,"3K_Special/Objects.gif")==0 ||
            _stricmp(path,"3K_Menu/Objects.gif")==0) {
            active=Unknown;
            runnerSeen=false;
        }
        constexpr struct Mapping { const char* path; Sheet sheet; } paths[] = {
            {"3K_Global/Display.gif",Sheet::Act},
            {"3K_HPZ/Objects.gif",Sheet::Special},
            {"Everys_Research/GangZiSphere.gif",Sheet::GangziRun},
            {"Everys_Research/YuniSphere.gif",Sheet::YuniRun},
            {"Everys_Research/HuyaSphere.gif",Sheet::HuyaRun},
            {"Everys_Research/HinaSpheres.gif",Sheet::HinaRun},
            {"Everys_Research/GangZiUI.gif",Sheet::GangziName},
            {"Everys_Research/YuniUI.gif",Sheet::YuniName},
            {"Everys_Research/HuyaUI.gif",Sheet::HuyaName},
            {"Everys_Research/HinaEmeraldName.gif",Sheet::HinaName}
        };
        for (const auto& m : paths)
            if (_stricmp(path,m.path)==0) {
                pages[id]=m.sheet;
                if (m.sheet==Sheet::Act) actLeader=Unknown;
                return;
            }
    }

    // The game can send the generic blue BONUS to the renderer as an extra
    // line for a different character. P2, followers and signpost art never
    // select the owner. Use the leader's normal or transformed body instead.
    void playerOne(uint8_t kind) {
        switch (kind) {
            case 1: case 5: actLeader=Gangzi; break;
            case 2: case 6: actLeader=Yuni; break;
            case 3: case 7: actLeader=Huya; break;
            case 22: actLeader=Hina; break;
        }
    }

    Leader ownerOf(const Label& label, Sheet sheet) const {
        if (sheet==Sheet::Special) return active;
        return actLeader==Unknown ? label.actor : actLeader;
    }

    // The player drawn in the maze also identifies a failed run, where there
    // is no character name. Loading the four possible sheets cannot select P1.
    void observe(Sheet page, int animation, int x, int y, int w, int h) {
        if (page>=Sheet::GangziRun && page<=Sheet::HinaRun && animation>=0 && animation<=3) {
            // A duo draws the lead runner first, then the partner and tail.
            // Keep the first actual runner up to the results. An explicit
            // emerald award header below can still authoritatively name P1.
            if (!runnerSeen) {
                active=Leader(int(page)-int(Sheet::GangziRun));
                runnerSeen=true;
            }
            return;
        }
        if (h!=16 || page<Sheet::GangziName) return;
        if (page==Sheet::HinaName && animation>=32 && animation<=36 &&
            x==1 && y==1 && w==51) {active=Hina;return;}
        if (animation<0 || animation>14 || y!=0) return;
        if (page==Sheet::GangziName && animation%3==0 && x==87 && w==63) active=Gangzi;
        if (page==Sheet::YuniName && animation%3==1 && x==116 && w==60) active=Yuni;
        if (page==Sheet::HuyaName && animation%3==2 && x==81 && w==51) active=Huya;
    }

    // Match each registered rectangle, never a score value or a whole object.
    const Label* label(Sheet page, int x, int y, int w, int h) const {
        if (h!=19) return nullptr;
        if (page==Sheet::Act) {
            for (const auto& r:act) if (r.x==x && r.y==y && r.width==w) return &r;
        } else if (page==Sheet::Special) {
            for (const auto& r:special) if (r.x==x && r.y==y && r.width==w) return &r;
        }
        return nullptr;
    }
};

struct ScopedInk {
    uint16_t (*pal)[256];
    const uint8_t slots[3];
    uint16_t saved[8][3];
    ScopedInk(uint16_t (*p)[256], Ink indices, Leader who)
        :pal(p),slots{indices.bright,indices.mid,indices.edge} {
        for (int bank=0;bank<8;++bank) for (int i=0;i<3;++i) {
            saved[bank][i]=pal[bank][slots[i]];
            pal[bank][slots[i]]=colors[who][i];
        }
    }
    ~ScopedInk() {
        for (int bank=0;bank<8;++bank) for (int i=0;i<3;++i)
            pal[bank][slots[i]]=saved[bank][i];
    }
    ScopedInk(const ScopedInk&)=delete;
    ScopedInk& operator=(const ScopedInk&)=delete;
};
} // namespace ResultFlames
