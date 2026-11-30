// Sonic 1 RSDK legacy renderer. Display-only hooks; no gameplay or save writes.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <share.h>
#include <string>
#include <set>
#include <intrin.h>
#include "../LegacyRenderer.h"
#include <HiteModLoader.h>
#include "s1_palette.generated.h"
#include "s1_prefix.generated.h"
#include "s1_wings.generated.h"
#include "s1_extra_palettes.generated.h"
#include "s1_special.generated.h"
#include "s1_ui.generated.h"
#include "s1_art.generated.h"
#include "s1_title_motion.generated.h"
#include "s1_water.generated.h"

using Plain=void(__fastcall*)(int,int,int,int,int,int,int);
using Flip=void(__fastcall*)(int,int,int,int,int,int,int,int);
using Rotate=void(__fastcall*)(int,int,int,int,int,int,int,int,int,int,int);
using Zoom=void(__fastcall*)(int,int,int,int,int,int,int,int,int,int,int,int);
static Plain plain;static Flip flip;static Rotate rotate;static Zoom zoom;
using ObjectDraw=void(__fastcall*)(const uint8_t*,const uint8_t*,int,int);
static ObjectDraw objectDraw;
using RemoveGraphics=void(__fastcall*)(const char*,int);
static RemoveGraphics removeGraphics;
static const uint8_t* drawingEntity=nullptr;
static uint64_t visualTick=0;
static int selectedPose=-1,selectedLight=-1,selectedColor=-1;
static int selectedUi=-1;
static int primaryVisualKind=0;
// The native upper ring draw supplies the viewport center. The framebuffer
// stride is padded (432 for a 424px anniversary viewport), so never use it
// as a screen coordinate. No game state is written by this display cache.
static int titleRingCenter=-1;
struct UiScope { int before;UiScope():before(selectedUi){selectedUi=-1;}~UiScope(){selectedUi=before;} };
static uint8_t* base;static uint16_t (*palette)[256];
static const char*(__fastcall* packName)();
static FILE* logFile;static std::string directory;static bool auditing;
static std::set<std::string> seen;
static const char* sheetName(int sheet) {return reinterpret_cast<char*>(base+0x2c3ae70+sheet*0x54);}
static bool sonic1() {const char* p=packName?packName():nullptr;return p && !_stricmp(p,"Sonic1u");}
static void __fastcall releaseGraphics(const char* path,int sheet,bool stageUnload) {
 // Installed v4 LoadStageFiles starts at 14 although AddGraphicsFile accepts
 // 24 slots. Old stage sheets 15..23 consequently survive and accumulate.
 // Extend only this verified stage-unload call. Script removals and other
 // games keep their exact native behavior; all compaction is native.
 if(sheet==14 && path && !path[0] && sonic1() && stageUnload){
  const uint32_t before=*reinterpret_cast<const uint32_t*>(base+0x28eef6c);
  int released=0;
  for(int i=23;i>=15;--i)if(sheetName(i)[0]){removeGraphics(path,i);++released;}
  fprintf(logFile,"stage_surface_release upper_slots=%d pool_before=%u pool_after_upper=%u\n",released,before,*reinterpret_cast<const uint32_t*>(base+0x28eef6c));
 }
 removeGraphics(path,sheet);
}
static bool globalsValid() {
 auto code=reinterpret_cast<const int32_t*>(base+0x301c7d0);
 return code[22]==0x202080 && code[23]==0x4040a0 && code[1009]==19 && code[1015]==4 && code[1016]==18;
}
static void __fastcall drawObject(const uint8_t* animations,const uint8_t* entity,int x,int y) {
 const uint8_t* saved=drawingEntity;
 const uintptr_t offset=reinterpret_cast<uintptr_t>(entity)-reinterpret_cast<uintptr_t>(base+0x3151910);
 const bool valid=sonic1() && offset<0x118*0x800 && offset%0x118==0;
 drawingEntity=valid?entity:nullptr;
 if(valid && offset==0){++visualTick;primaryVisualKind=0;}
 const int oldPose=selectedPose,oldLight=selectedLight,oldColor=selectedColor;
 selectedPose=selectedLight=selectedColor=-1;
 uint8_t before[0x118];if(valid && auditing)memcpy(before,entity,sizeof(before));
 objectDraw(animations,entity,x,y);
 if(valid && auditing && memcmp(before,entity,sizeof(before)))fprintf(logFile,"ERROR_entity_changed_during_draw\n");
 drawingEntity=saved;
 selectedPose=oldPose;selectedLight=oldLight;selectedColor=oldColor;
}
static int custom(int sheet) {
 const char* pack=packName?packName():nullptr;
 if(!pack || _stricmp(pack,"Sonic1u") || sheet<0 || sheet>=24)return false;
 const char* name=sheetName(sheet);
 if(strncmp(name,"Everys/GangZi",13)==0)return 1;
 if(strncmp(name,"Everys/Yuni",11)==0)return 2;
 if(strncmp(name,"Everys/Huya",11)==0)return 3;
 return 0;
}
// Only the eleven distinct rectangles used by TailsObject's separate tail
// renderer. Original ANI body frames and unrelated actors are never hidden.
static bool tail(int sheet,int sx,int sy,int w,int h) {
 if(!sonic1() || sheet<0 || sheet>=24 || strcmp(sheetName(sheet),"Players/Tails1.gif"))return false;
 bool yuniLoaded=false;for(int i=0;i<24;++i)if(custom(i)==2){yuniLoaded=true;break;}
 if(!yuniLoaded)return false;
 static const int rects[][4]={{82,199,16,24},{99,199,20,24},{120,199,20,24},{141,199,20,24},{162,199,20,24},
 {231,166,24,16},{231,183,24,16},{231,200,24,16},{235,217,20,16},{237,234,18,16},{216,234,20,16}};
 for(const auto& r:rects)if(sx==r[0] && sy==r[1] && w==r[2] && h==r[3]){
  char key[80];sprintf_s(key,"tail_%d_%d_%d_%d",sx,sy,w,h);
  if(seen.insert(key).second)fprintf(logFile,"separate_tail_suppressed=%s\n",key);
  return true;
 }
 return false;
}
static bool wingFrame(int sheet,int sx,int sy,int w,int h,Wing& before,Wing& after) {
 if(custom(sheet)!=2 || strcmp(sheetName(sheet),"Everys/YuniWing0.gif"))return false;
 for(const auto& r:wings)if(r.x==sx && r.y==sy && r.w==w && r.h==h){
  before=r;after=wings[(GetTickCount64()/95)%4];return true;
 }
 return false;
}
static bool specialFrame(int& sheet,int sx,int sy,int w,int h,Wing& before,Wing& after) {
 const int kind=custom(sheet);
 if((kind!=2 && kind!=3) || !globalsValid() || drawingEntity!=base+0x3151910 ||
    *reinterpret_cast<const int32_t*>(base+0x301c7d0+4*4)!=1)return false;
 const char* target=kind==2?"Everys/YuniSpecial.gif":"Everys/HuyaSpecial.gif";
 int targetSheet=-1;for(int i=0;i<24;++i)if(!strcmp(sheetName(i),target)){targetSheet=i;break;}
 if(targetSheet<0)return false;
 for(const auto& r:specialFrames) {
  if(r.kind!=kind || r.animation!=drawingEntity[0x100] || r.frame!=drawingEntity[0x102] ||
     strcmp(r.sheet,sheetName(sheet)) || r.normal[0]!=sx || r.normal[1]!=sy || r.normal[2]!=w || r.normal[3]!=h)continue;
  unsigned pose=0;
  if(r.cycle==1)pose=(visualTick/8)&3;
  else if(r.cycle==2)pose=(visualTick/12)&1;
  else if(r.cycle==3){pose=(visualTick/18)%4;if(pose==3)pose=0;if(visualTick%192>=187)pose=3;}
  const unsigned light=(visualTick/(kind==2?8:5))&3;
  const int* rect=r.rect[pose*4+light];
  before={sx,sy,w,h,r.normal[4],r.normal[5]};after={rect[0],rect[1],rect[2],rect[3],rect[4],rect[5]};
  sheet=targetSheet;selectedPose=int(pose);selectedLight=int(light);selectedColor=kind==2?int((visualTick/24)&1):0;
  return true;
 }
 return false;
}
static bool uiFrame(int sheet,int sx,int sy,int w,int h,Wing& before,Wing& after) {
 if(!sonic1() || sheet<0 || sheet>=24)return false;
 for(const auto& r:uiFrames) {
  if(strcmp(r.sheet,sheetName(sheet)) || r.source[0]!=sx || r.source[1]!=sy || r.source[2]!=w || r.source[3]!=h)continue;
  if(r.object && (!drawingEntity || drawingEntity[0xfa]!=r.object))continue;
  // Sonic and Knuckles share native object type 1. Identify the actual primary
  // character by its validated body draw, not by that shared gameplay type.
  if(r.body && primaryVisualKind!=r.body)continue;
  before={sx,sy,w,h,0,0};after={r.target[0],r.target[1],r.target[2],r.target[3],r.dx,r.dy};
  selectedUi=r.palette;return true;
 }
 return false;
}
static int waterVariant() {
 for(int v=0;v<2;++v)if(!memcmp(palette[1]+128,waterSignature[v],sizeof(waterSignature[v])))return v;
 return -1;
}
struct ScopedPalette {
 bool active;int count=32,wet=-1;bool waterFlash=false;uint16_t before[8][256];
 uint16_t environmental(int bank,uint16_t color)const {
  if(wet>=0 && bank==1)return waterLookup[wet][color];
  if(wet>=0 && bank==2 && waterFlash)return 0xe71c;
  return color;
 }
 explicit ScopedPalette(int sheet):active(selectedUi>=0 || custom(sheet)!=0) {
  if(!active)return;
  wet=waterVariant();
  waterFlash=palette[2][1]==0xe71c && palette[2][2]==0xe71c && palette[2][31]==0xe71c;
  if(selectedUi>=0){
   count=uiColorCounts[selectedUi];
   for(int b=0;b<8;++b){memcpy(before[b],palette[b],count*2);for(int i=1;i<count;++i){
    const uint32_t rgb=uiColors[selectedUi][i];
    if(rgb&0x80000000u){const unsigned ref=rgb&255;palette[b][i]=ref<unsigned(count)?before[b][ref]:palette[b][ref];}
    else palette[b][i]=environmental(b,uint16_t(((rgb>>19)&31)<<11 | ((rgb>>10)&63)<<5 | ((rgb>>3)&31)));
   }}
   return;
  }
  int kind=custom(sheet);auto colors=kind==1?gangziColors:kind==2?yuniColors:huyaColors;
  const ExtraPalette* extra=nullptr;for(const auto& e:extraPalettes)
   if(!strncmp(sheetName(sheet),e.prefix,strlen(e.prefix))){extra=&e;count=e.count;break;}
  const bool specialArt=!strcmp(sheetName(sheet),"Everys/YuniSpecial.gif") || !strcmp(sheetName(sheet),"Everys/HuyaSpecial.gif");
  if(specialArt)count=64;
  // The approved dress ramp follows the game's native yellow pulse, not a
  // wall-clock timer. Only the three authored cloth colors change.
  const bool superArt=!strncmp(sheetName(sheet),"Everys/GangZiSuper",18);
  const int pulse=superArt && globalsValid() ? min(256,max(0,(int(palette[0][3]&31)*8-160)*4)) : 0;
  for(int b=0;b<8;++b){
   memcpy(before[b],palette[b],count*2);
   for(int i=1;i<count;++i){
    if(!extra && !specialArt){palette[b][i]=environmental(b,colors[i]);continue;}
    uint32_t rgb=specialArt?specialColors[kind-2][selectedColor>=0?selectedColor:0][i]:extra->colors[i];
    if(pulse && (i==22 || i==25 || i==29)){
     const uint32_t bright=i==22?0xb34c6b:i==25?0xd7527d:0xe4a264;
     uint32_t mix=0;for(int s=0;s<=16;s+=8)mix|=uint32_t((((rgb>>s)&255)*(256-pulse)+((bright>>s)&255)*pulse)/256)<<s;
     rgb=mix;
    }
    palette[b][i]=environmental(b,uint16_t(((rgb>>19)&31)<<11 | ((rgb>>10)&63)<<5 | ((rgb>>3)&31)));
   }
  }
 }
 ~ScopedPalette(){if(active){
  for(int b=0;b<8;++b)memcpy(palette[b],before[b],count*2);
  static unsigned long restored=0;bool ok=true;
  for(int b=0;b<8;++b)ok=ok && memcmp(palette[b],before[b],count*2)==0;
  if(!ok)fprintf(logFile,"ERROR_palette_restore\n");
  if(++restored%1000==0)fprintf(logFile,"palette_restore_verified=%lu\n",restored);
 }}
};
// Optional local audit records actual native draws and their framebuffer; no
// fixture, pose injection, synthetic input or scene writes exist in this DLL.
static void audit(int type,int x,int y,int w,int h,int sx,int sy,int dir,int sheet,int px=0,int py=0,int angle=0,int scale=512) {
 const int anim=drawingEntity?drawingEntity[0x100]:-1,frame=drawingEntity?drawingEntity[0x102]:-1;
 const int state=globalsValid()?*reinterpret_cast<int32_t*>(base+0x301c7d0+4*4):-1;
 const int phase=globalsValid()?*reinterpret_cast<int32_t*>(base+0x301c7d0+6*4):-1;
 const int pitch=*reinterpret_cast<int*>(base+0x28468b8);
 if(pitch<320 || pitch>1280 || (type<=1 && (x<0 || y<0 || x+w>pitch || y+h>240)))return;
 const uint8_t* linePalette=base+0x296ff70;
 const int top=max(0,min(239,y)),bottom=max(0,min(239,y+h-1));
 const int waterKey=linePalette[top]*8+linePalette[bottom];
 char key[240];sprintf_s(key,"%s_%d_%d_%d_%d_%d_%d_a%d_f%d_s%d_p%d_c%d_w%d_%d",sheetName(sheet)+7,type,sheet,sx,sy,dir,angle,anim,frame,state,phase,selectedColor,waterVariant(),waterKey);
 if(seen.size()>=5000 || !seen.insert(key).second)return;
 fprintf(logFile,"draw type=%d sheet=%d rect=%d,%d,%d,%d xy=%d,%d dir=%d pivot=%d,%d angle=%d scale=%d\n",type,sheet,sx,sy,w,h,x,y,dir,px,py,angle,scale);
 if(!auditing)return;
 auto pixels=*reinterpret_cast<uint16_t**>(base+0x371c360);
 if(!pixels || pitch<320 || pitch>1280)return;
 auto path=directory+"/audit/"+key;
 FILE* f=nullptr;fopen_s(&f,(path+".raw").c_str(),"wb");
 if(f){fwrite(pixels,2,size_t(pitch)*240,f);fclose(f);}
 fopen_s(&f,(path+".txt").c_str(),"w");
 if(f){fprintf(f,"%d %d %d %d %d %d %d %d %d %d %d %d %d %d\n%s\n%d %d %d %d %d %d %d %d\n",pitch,type,x,y,w,h,sx,sy,dir,sheet,px,py,angle,scale,sheetName(sheet),anim,frame,state,phase,selectedPose,selectedLight,selectedColor,selectedUi);fclose(f);}
 fopen_s(&f,(path+".pal").c_str(),"wb");if(f){fwrite(palette,2,8*256,f);fclose(f);}
 fopen_s(&f,(path+".lines").c_str(),"wb");if(f){fwrite(linePalette,1,240,f);fclose(f);}
}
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

static bool drawArt(bool flipped,int x,int y,int w,int h,int sx,int sy,int dir,int sheet) {
 if(!sonic1() || sheet<0 || sheet>=24)return false;
 const bool title=!strcmp(sheetName(sheet),"Title/Title.gif");
 const uint8_t* titleLogo=base+0x3151910+32*0x118;
 const int titleCharacter=title?*reinterpret_cast<const int32_t*>(titleLogo+0x14+17*4):-1;
 if(title && titleLogo[0xfa]==3 && titleCharacter>=0 && titleCharacter<5 &&
    !flipped && sx==255 && sy==90 && w==256 && h==74){
  titleRingCenter=x+128;
  plain(x,y,w,h,sx,sy,sheet);
  const auto& r=titleRingLowerRect;
  plain(x+61,y+70,r[2],r[3],r[0],r[1],sheet);
  return true;
 }
 bool clipTitleBody=false;
 if(title && titleCharacter>=0 && titleCharacter<4 && titleRingCenter>=0 && dir==0){
  for(const auto& r:titleBodySources)if(r[0]==sx && r[1]==sy && r[2]==w && r[3]==h){clipTitleBody=true;break;}
 }
 for(const auto& f:artFrames){
  if(strcmp(f.sheet,sheetName(sheet)) || f.source[0]!=sx || f.source[1]!=sy || f.source[2]!=w || f.source[3]!=h)continue;
  // The S1 title reuses Sonic's path for Amy. Leave her selection untouched.
  if(!strcmp(f.sheet,"Title/Title.gif")){
   // Legacy scripted DrawSprite bypasses DrawObjectAnimation. The actual
   // Title scene places Logo(type 3) in slot 32; validated in all three paths.
   const uint8_t* logo=base+0x3151910+32*0x118;
   if(logo[0xfa]!=3)return false;
   const int character=*reinterpret_cast<const int32_t*>(logo+0x14+17*4);
   if(character<0 || character>4)return false;
  }
  // The paired title uses the same name art as the solo title but places
  // it below the raised logo. Keep the native slide/entrance timing and
  // align the small ampersand with the name without changing game objects.
  if(title && titleCharacter==3){
   if(sx==1 && (sy==222 || sy==179) && w==153 && h==42)y+=24;
   if(sx==189 && sy==321 && w==28 && h==42){x+=37;y+=10;}
  }
  int first=f.first,count=f.count;
  if(title && (titleCharacter==0 || titleCharacter==3) && sy==90 && (sx==1 || sx==83) && w==81 && h==88){
   static unsigned beat=0;
   static int previous=-1;
   const int timer=*reinterpret_cast<const int32_t*>(titleLogo+0x14);
   const int phase=(sx==83?8:0)+(timer&7);
   if(phase!=previous){++beat;previous=phase;}
   static const int ids[2][6]={{4745,4746,4747,4748,4749,4750},{4752,4753,4754,4755,4756,4757}};
   first=ids[sx==83?1:0][titleHandPose(beat)];count=1;
  }
  if(!strcmp(f.sheet,"Title/Title.gif"))for(const auto& m:titleMotions){
   if(memcmp(m.source,f.source,sizeof(m.source)))continue;
   const uint8_t* logo=base+0x3151910+32*0x118;
   unsigned phase=0;
   if(m.kind==1){const unsigned cycle=unsigned(GetTickCount64()/140)%24;phase=cycle==1?1:(cycle==2?2:0);}
   else {
    const int state=*reinterpret_cast<const int32_t*>(logo+0xd4);
    if(state<13){
     const int arm=*reinterpret_cast<const int32_t*>(logo+0x14+5*4)-24;
     if(arm>=0 && arm<5){static const unsigned wave[]={0,1,2,1,0};phase=wave[arm];}
    } else {
     const unsigned cycle=unsigned(GetTickCount64()/140)%24;
     if(cycle<5){static const unsigned wave[]={0,1,2,1,0};phase=wave[cycle];}
    }
   }
   first=m.first[phase];count=m.count[phase];break;
  }
  for(int i=first;i<first+count;++i){
   const auto& p=artParts[i];const int tw=p.rect[2],th=p.rect[3];
   const int tx=x+((dir&1)?w-p.dx-tw:p.dx),ty=y+((dir&2)?h-p.dy-th:p.dy);
   selectedUi=p.palette;ScopedPalette paletteScope(sheet);
   if(clipTitleBody){
    const int logoY=*reinterpret_cast<const int32_t*>(titleLogo+4);
    const int center=titleRingCenter;
    // The logo canvas starts above most of its letters. A flat y=112 cut
    // left a black gap over those letters and severed chest/hand pixels.
    // Follow the real foreground silhouette; hide everything below its
    // first opaque pixel, including holes in letters, throughout the rise.
    for(int row=0;row<th;++row){
     const int localY=ty+row-logoY;
     auto visible=[&](int col){
      const int dx=tx+col-center,logoX=dx+118;
      if(logoX<0 || logoX>=236)return localY<112;
      if(localY>112+titleLogoFirstOpaqueY[logoX])return false;
      if(localY>=112){
       const int ry=localY-112;
       if(ry>=60 || dx<titleRingInterior[ry][0] || dx>=titleRingInterior[ry][1])return false;
      }
      return true;
     };
     for(int col=0;col<tw;){
      while(col<tw && !visible(col))++col;
      const int start=col;
      while(col<tw && visible(col))++col;
      if(col>start)plain(tx+start,ty+row,col-start,1,p.rect[0]+start,p.rect[1]+row,sheet);
     }
    }
    continue;
   }
   if(flipped)flip(tx,ty,tw,th,p.rect[0],p.rect[1],dir,sheet);
   else plain(tx,ty,tw,th,p.rect[0],p.rect[1],sheet);
   audit(flipped?1:0,tx,ty,tw,th,p.rect[0],p.rect[1],dir,sheet);
  }
  return true;
 }
 return false;
}
static void __fastcall drawPlain(int x,int y,int w,int h,int sx,int sy,int sheet) {
 UiScope scope;
 if(drawArt(false,x,y,w,h,sx,sy,0,sheet))return;
 if(drawingEntity==base+0x3151910 && custom(sheet))primaryVisualKind=custom(sheet);
 if(tail(sheet,sx,sy,w,h))return;
 Wing a,b;if(uiFrame(sheet,sx,sy,w,h,a,b) || specialFrame(sheet,sx,sy,w,h,a,b) || wingFrame(sheet,sx,sy,w,h,a,b)){x+=b.px-a.px;y+=b.py-a.py;sx=b.x;sy=b.y;w=b.w;h=b.h;}
 ScopedPalette p(sheet);plain(x,y,w,h,sx,sy,sheet);if(p.active)audit(0,x,y,w,h,sx,sy,0,sheet);
}
static void __fastcall drawFlip(int x,int y,int w,int h,int sx,int sy,int dir,int sheet) {
 UiScope scope;
 if(drawArt(true,x,y,w,h,sx,sy,dir,sheet))return;
 if(drawingEntity==base+0x3151910 && custom(sheet))primaryVisualKind=custom(sheet);
 if(tail(sheet,sx,sy,w,h))return;
 Wing a,b;if(uiFrame(sheet,sx,sy,w,h,a,b) || specialFrame(sheet,sx,sy,w,h,a,b) || wingFrame(sheet,sx,sy,w,h,a,b)){x+=(dir&1)?(a.px+a.w-b.px-b.w):(b.px-a.px);y+=(dir&2)?(a.py+a.h-b.py-b.h):(b.py-a.py);sx=b.x;sy=b.y;w=b.w;h=b.h;}
 ScopedPalette p(sheet);flip(x,y,w,h,sx,sy,dir,sheet);if(p.active)audit(1,x,y,w,h,sx,sy,dir,sheet);
}
static void __fastcall drawRotate(int dir,int x,int y,int px,int py,int sx,int sy,int w,int h,int angle,int sheet) {
 UiScope scope;
 if(drawingEntity==base+0x3151910 && custom(sheet))primaryVisualKind=custom(sheet);
 if(tail(sheet,sx,sy,w,h))return;
 Wing a,b;if(uiFrame(sheet,sx,sy,w,h,a,b) || specialFrame(sheet,sx,sy,w,h,a,b) || wingFrame(sheet,sx,sy,w,h,a,b)){px+=a.px-b.px;py+=a.py-b.py;sx=b.x;sy=b.y;w=b.w;h=b.h;}
 ScopedPalette p(sheet);rotate(dir,x,y,px,py,sx,sy,w,h,angle,sheet);if(p.active)audit(2,x,y,w,h,sx,sy,dir,sheet,px,py,angle);
}
static void __fastcall drawZoom(int dir,int x,int y,int px,int py,int sx,int sy,int w,int h,int angle,int scale,int sheet) {
 UiScope scope;
 if(drawingEntity==base+0x3151910 && custom(sheet))primaryVisualKind=custom(sheet);
 if(tail(sheet,sx,sy,w,h))return;
 Wing a,b;if(uiFrame(sheet,sx,sy,w,h,a,b) || specialFrame(sheet,sx,sy,w,h,a,b) || wingFrame(sheet,sx,sy,w,h,a,b)){px+=a.px-b.px;py+=a.py-b.py;sx=b.x;sy=b.y;w=b.w;h=b.h;}
 ScopedPalette p(sheet);zoom(dir,x,y,px,py,sx,sy,w,h,angle,scale,sheet);if(p.active)audit(3,x,y,w,h,sx,sy,dir,sheet,px,py,angle,scale);
}
static ModLoader* loader=nullptr;
static bool supported() {
 auto dos=reinterpret_cast<IMAGE_DOS_HEADER*>(base);auto nt=reinterpret_cast<IMAGE_NT_HEADERS64*>(base+dos->e_lfanew);
 return !(nt->FileHeader.TimeDateStamp!=0x65041afb || nt->OptionalHeader.SizeOfImage!=0x1b93d000 ||
    memcmp(base+0xa7bd0,plainPrefix,sizeof(plainPrefix)) || memcmp(base+0xa7d40,flipPrefix,sizeof(flipPrefix)) ||
    memcmp(base+0xa6920,rotatePrefix,sizeof(rotatePrefix)) || memcmp(base+0xa6f50,zoomPrefix,sizeof(zoomPrefix)) ||
    memcmp(base+0xc3770,objectPrefix,sizeof(objectPrefix)) ||
    memcmp(base+0xa9500,removePrefix,sizeof(removePrefix)) ||
    memcmp(base+0xda2f5,releaseLoopPrefix,sizeof(releaseLoopPrefix)) ||
    memcmp(base+0xda309,releaseCallPrefix,sizeof(releaseCallPrefix)) ||
    memcmp(base+0xa7c61,linePalettePrefix,sizeof(linePalettePrefix)));
}
static void finishRenderer(const everys::Native& native,long result) {
 fprintf(logFile,"shared_renderer_result=%ld\n",result);
 if(result!=NO_ERROR)return;
 plain=native.plain; flip=native.flip; rotate=native.rotate; zoom=native.zoom;
 objectDraw=native.object; removeGraphics=native.remove;
 palette=reinterpret_cast<uint16_t(*)[256]>(base+0x292ef70);
 auditing=GetFileAttributesA((directory+"/audit.local").c_str())!=INVALID_FILE_ATTRIBUTES;
 if(auditing)CreateDirectoryA((directory+"/audit").c_str(),nullptr);
 loader->AddInclude((directory+"/resources/").c_str(),true);
 fprintf(logFile,"resources_enabled=1\n");
}
extern "C" __declspec(dllexport) void Init(ModInfo* info) {
 if(!info || !info->CurrentMod || !info->ModLoader)return;
 directory=info->CurrentMod->Path;logFile=_fsopen((directory+"/EverysOriginsS1.log").c_str(),"a",_SH_DENYNO);
 if(!logFile)return;setvbuf(logFile,nullptr,_IONBF,0);
 fprintf(logFile,"STELLIVE FAN MODE - Sonic 1 development 0.1.31-dev132\n");
 if(info->ModLoader->MajorVersion<1 || (info->ModLoader->MajorVersion==1 && info->ModLoader->MinorVersion<1))return;
 packName=info->ModLoader->GetDataPackName;base=reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
 loader=info->ModLoader;
 static const everys::Renderer renderer={
     drawPlain,drawFlip,drawRotate,drawZoom,drawObject,releaseGraphics,
     nullptr,nullptr,supported,finishRenderer};
 if(!everys::RegisterEverysRenderer(everys::Game::Sonic1,renderer,packName))
     fprintf(logFile,"Renderer registration rejected.\n");
}
extern "C" __declspec(dllexport) void PostInit() { everys::StartEverysRenderer(); }
