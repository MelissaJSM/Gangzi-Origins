// Select fan art for the native animal textures during Hite's RSDK callback.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <HiteModLoader.h>
#ifdef EVERYS_CD_FINALE
#include "cd_finale_exit.hpp"
#endif
#ifdef EVERYS_CD_UNLOCK_CARD
#include "cd_unlock_pixels.hpp"
#endif

namespace {
constexpr int atlasWidth=104;
#if defined(EVERYS_LAST_ROUNDS)
constexpr int atlasHeight=704;
#elif defined(EVERYS_WORKBENCH_FANS)
constexpr int atlasHeight=416;
#elif defined(EVERYS_TIDAL_FANS)
constexpr int atlasHeight=256;
#else
constexpr int atlasHeight=160;
#endif
constexpr int sheetSize=256, poolSize=0x200000;
struct Cell { int x, y, width, height, atlasX, atlasY=0; };
constexpr Cell palmCells[]={
    {240,199,16,16,0}, {240,216,16,16,16}, {150,35,24,16,32}, {150,52,24,16,56},
    {150,69,24,16,80}
};
constexpr Cell chaosCells[]={
    {132,1,16,16,0}, {132,18,16,16,16}, {149,1,16,24,32}, {166,1,16,24,48},
    {132,35,16,24,64}, {149,26,24,16,80}
};
struct Zone {
    const char* folder;
    const char* sheet;
    int atlasY, bankHeight;
    const Cell* cells;
    size_t count;
    const char* sharedFolder=nullptr;
    const char* projectorSheet=nullptr;
};
#ifdef EVERYS_TIDAL_FANS
constexpr Cell tidalCells[]={
    {1,67,16,24,0}, {18,67,16,24,16}, {1,92,16,24,32}, {18,92,16,24,48}
};
#endif
#ifdef EVERYS_WORKBENCH_FANS
constexpr Cell workbenchCells[]={
    {197,34,24,16,0}, {197,51,24,16,24}, {222,66,16,24,48}, {239,66,16,24,64}
};
constexpr Cell workbenchProjector[]={
    {1,201,24,16,0,24}, {26,201,24,16,24,24}, {1,218,24,16,0}, {26,218,24,16,24}
};
#endif
#ifdef EVERYS_LAST_ROUNDS
constexpr Cell speedwayCells[]={
    {34,186,16,16,0}, {34,203,16,16,16}, {1,232,16,24,32}, {18,232,16,24,48}
};
constexpr Cell speedwayProjector[]={
    {1,192,16,24,64}, {18,158,24,16,80}, {1,158,16,16,0,24}, {1,175,16,16,16,24}
};
constexpr Cell metallicCells[]={
    {143,110,16,16,0}, {143,127,16,16,16}, {160,110,24,16,32}, {160,127,24,16,56},
    {1,234,24,16,0,16}, {26,234,24,16,24,16}
};
#endif
constexpr Zone zones[]={
#ifdef EVERYS_LAST_ROUNDS
    {"R7/","R7/Objects.gif",416,40,speedwayCells,_countof(speedwayCells),nullptr,"R7/Objects3.gif"},
    {"R7/","R7/Objects3.gif",416,40,speedwayProjector,_countof(speedwayProjector),nullptr,"R7/Objects3.gif"},
    {"R8/","R8/Objects2.gif",576,32,metallicCells,_countof(metallicCells)},
#endif
#ifdef EVERYS_WORKBENCH_FANS
    {"R6/", "R6/Objects.gif",256,40,workbenchCells,_countof(workbenchCells),nullptr,"R6/Objects3.gif"},
    {"R6/", "R6/Objects3.gif",256,40,workbenchProjector,_countof(workbenchProjector),nullptr,"R6/Objects3.gif"},
#endif
#ifdef EVERYS_TIDAL_FANS
    {"R1/", "Global/Items3.gif", 0,16,palmCells,_countof(palmCells),"R5/"},
    {"R4/", "R4/Objects3.gif",160,24,tidalCells,_countof(tidalCells)},
#else
    {"R1/", "Global/Items3.gif", 0,16,palmCells,_countof(palmCells)},
#endif
    {"R3/", "R3/Objects3.gif",  64,24,chaosCells,_countof(chaosCells)}
};
struct Surface {
    char name[64];
    std::int32_t dimension1, dimension2, shift, depth, offset;
};
static_assert(sizeof(Surface)==0x54);
constexpr const char* playerSheets[]={
    "Global/Items2.gif","Global/Items2_t.gif","Global/Items2_k.gif","Global/Items2_a.gif"
};
std::uint8_t atlas[atlasHeight][atlasWidth];
const Surface* surfaces=nullptr;
std::uint8_t* graphics=nullptr;
ModLoader* loader=nullptr;
#ifdef EVERYS_CD_FINALE
cd_finale::Entity* cdEntities=nullptr;
const std::int32_t* screenPitch=nullptr;
#endif

bool readAtlas(const std::filesystem::path& path) {
    std::ifstream file(path,std::ios::binary);
    BITMAPFILEHEADER header{};
    BITMAPINFOHEADER info{};
    if (!file.read(reinterpret_cast<char*>(&header),sizeof(header)) ||
        !file.read(reinterpret_cast<char*>(&info),sizeof(info)))
        return false;
    if (header.bfType!=0x4d42 || info.biSize!=sizeof(info) || info.biWidth!=atlasWidth ||
        (info.biHeight!=atlasHeight && info.biHeight!=-atlasHeight) || info.biPlanes!=1 ||
        info.biBitCount!=8 || info.biCompression!=BI_RGB || header.bfOffBits<sizeof(header)+sizeof(info))
        return false;
    static_assert(atlasWidth%4==0);
    file.seekg(header.bfOffBits);
    for (int i=0; i<atlasHeight; ++i) {
        const int y=info.biHeight>0 ? atlasHeight-i-1 : i;
        if (!file.read(reinterpret_cast<char*>(atlas[y]),atlasWidth))
            return false;
    }
    return true;
}

bool matches(const std::uint8_t* sheet,const Cell& cell,int top) {
    for (int y=0; y<cell.height; ++y) {
        if (std::memcmp(sheet+(cell.y+y)*sheetSize+cell.x,atlas[top+cell.atlasY+y]+cell.atlasX,cell.width)!=0)
            return false;
    }
    return true;
}

void apply(const Zone& zone,const Surface* surface,int bank) {
    if (!surface || surface->dimension1!=sheetSize || surface->dimension2!=sheetSize ||
        surface->shift!=8 || surface->depth!=8 || surface->offset<0 || surface->offset>poolSize-sheetSize*sheetSize)
        return;
    auto* sheet=graphics+surface->offset;
    const int top=zone.atlasY+bank*zone.bankHeight;
    for (size_t i=0; i<zone.count; ++i) {
        const Cell& cell=zone.cells[i];
        if (matches(sheet,cell,top))
            continue;
        // Restore or change the whole known cell. Never overwrite a foreign edit.
        for (int old=0; old<4; ++old) {
            if (old!=bank && matches(sheet,cell,zone.atlasY+old*zone.bankHeight)) {
                for (int y=0; y<cell.height; ++y)
                    std::memcpy(sheet+(cell.y+y)*sheetSize+cell.x,atlas[top+cell.atlasY+y]+cell.atlasX,cell.width);
                break;
            }
        }
    }
}
#ifdef EVERYS_CD_UNLOCK_CARD
void applyUnlockPortrait(const Surface& surface) {
    constexpr int width=512, height=1024, cardX=135, cardY=900;
    if (!((surface.dimension1==width && surface.dimension2==height) ||
          (surface.dimension1==height && surface.dimension2==width)) ||
        surface.offset<0 || surface.offset>poolSize-width*height)
        return;
    auto* dst=graphics+surface.offset+cardY*width+cardX;
    // This orange whisker is absent in the replacement. Compare the entire
    // original portrait before touching this cell, including its background.
    if (dst[21*width]!=189)
        return;
    std::uint64_t hash=14695981039346656037ULL;
    for (size_t y=0; y<_countof(unlockCard::pixels); ++y) {
        for (size_t x=0; x<sizeof(unlockCard::pixels[y]); ++x)
            hash=(hash^dst[y*width+x])*1099511628211ULL;
    }
    if (hash!=unlockCard::originalHash)
        return;
    for (size_t y=0; y<_countof(unlockCard::pixels); ++y)
        std::memcpy(dst+y*width,unlockCard::pixels[y],sizeof(unlockCard::pixels[y]));
}
#endif
} // namespace

extern "C" __declspec(dllexport) void Init(ModInfo* info) {
    if (!info || info->CurrentPlatform!=Platform_Steam || !info->CurrentMod || !info->CurrentMod->Path ||
        !info->ModLoader || info->ModLoader->MajorVersion!=1 || info->ModLoader->MinorVersion<1 ||
        !info->ModLoader->GetDataPackName)
        return;
    const auto base=reinterpret_cast<std::uint8_t*>(GetModuleHandleW(nullptr));
    if (!base)
        return;
    const auto dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic!=IMAGE_DOS_SIGNATURE)
        return;
    const auto pe=reinterpret_cast<const IMAGE_NT_HEADERS64*>(base+dos->e_lfanew);
    if (pe->Signature!=IMAGE_NT_SIGNATURE || pe->FileHeader.TimeDateStamp!=0x65041afb ||
        pe->OptionalHeader.SizeOfImage!=0x1b93d000)
        return;
    if (!readAtlas(std::filesystem::u8path(info->CurrentMod->Path)/L"art"/L"ZoneFans.bmp"))
        return;
    surfaces=reinterpret_cast<const Surface*>(base+0x2c3ae70);
    graphics=base+0x2a3ae70;
#ifdef EVERYS_CD_FINALE
    cdEntities=reinterpret_cast<cd_finale::Entity*>(base+0x2fc4b20);
    screenPitch=reinterpret_cast<const std::int32_t*>(base+0x28468b8);
#endif
    loader=info->ModLoader;
}

extern "C" __declspec(dllexport) void OnRsdkFrame() {
    if (!loader)
        return;
    const char* pack=loader->GetDataPackName();
    if (!pack || _stricmp(pack,"SonicCDu")!=0)
        return;
    struct LoadedZone { const Surface* sheet=nullptr; bool marker=false, duplicate=false; };
    LoadedZone loaded[_countof(zones)]{};
    int player=-1;
    bool conflict=false;
    for (int i=0; i<24; ++i) {
        const Surface& s=surfaces[i];
        if (!s.name[0])
            continue;
#ifdef EVERYS_CD_UNLOCK_CARD
        if (_strnicmp(s.name,"Secrets/SecretImages.gif",sizeof(s.name))==0)
            applyUnlockPortrait(s);
#endif
        for (size_t z=0; z<_countof(zones); ++z) {
            if (_strnicmp(s.name,zones[z].sheet,sizeof(s.name))==0) {
                loaded[z].duplicate=loaded[z].sheet!=nullptr;
                loaded[z].sheet=&s;
            }
            const char* projector=zones[z].projectorSheet ? zones[z].projectorSheet : zones[z].sheet;
            if ((_strnicmp(s.name,zones[z].folder,3)==0 ||
                 (zones[z].sharedFolder && _strnicmp(s.name,zones[z].sharedFolder,3)==0)) &&
                _strnicmp(s.name,projector,sizeof(s.name))!=0) {
                // A projector in a different zone can also load this sheet.
                loaded[z].marker=true;
            }
        }
        for (int actor=0; actor<4; ++actor) {
            if (_strnicmp(s.name,playerSheets[actor],sizeof(s.name))==0) {
                conflict|=player>=0 && player!=actor;
                player=actor;
            }
        }
    }
    const int bank=!conflict && player>=0 && player<3 ? player+1 : 0;
    const char* activeFolder=nullptr;
    bool ambiguous=false;
    for (size_t z=0; z<_countof(zones); ++z) {
        if (loaded[z].marker) {
            ambiguous|=activeFolder && std::strcmp(activeFolder,zones[z].folder)!=0;
            activeFolder=zones[z].folder;
        }
    }
    for (size_t z=0; z<_countof(zones); ++z) {
        if (!loaded[z].duplicate)
            apply(zones[z],loaded[z].sheet,!ambiguous && loaded[z].marker ? bank : 0);
    }
#ifdef EVERYS_CD_FINALE
    if (!ambiguous && activeFolder && std::strcmp(activeFolder,"R8/")==0) {
        // Native Act 3 layouts put the ship one slot apart in the two futures.
        cd_finale::finishExit(cdEntities+209,*screenPitch);
        cd_finale::finishExit(cdEntities+210,*screenPitch);
    }
#endif
}
