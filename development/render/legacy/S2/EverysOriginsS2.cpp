// Sonic 2 RSDK legacy renderer. Display-only hooks; no gameplay or save writes.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <share.h>
#include <string>
#include <set>
#include <vector>
#include <intrin.h>
#include "../LegacyRenderer.h"
#include <HiteModLoader.h>
#include "s2_palette.generated.h"
#include "s2_prefix.generated.h"
#include "s2_wings.generated.h"
#include "s2_extra_palettes.generated.h"
#include "s2_special.generated.h"
#include "s2_water.generated.h"
#include "s2_effect_prefix.generated.h"
#include "s2_ui.generated.h"
#include "s2_title.generated.h"

using Plain=void(__fastcall*)(int,int,int,int,int,int,int);
using Flip=void(__fastcall*)(int,int,int,int,int,int,int,int);
using Rotate=void(__fastcall*)(int,int,int,int,int,int,int,int,int,int,int);
using Zoom=void(__fastcall*)(int,int,int,int,int,int,int,int,int,int,int,int);
using RemoveGraphics=void(__fastcall*)(const char*,int);
static RemoveGraphics removeGraphics;
using AddGraphics=uint8_t(__fastcall*)(const char*);
static AddGraphics addGraphics;
using PaletteFade=void(__fastcall*)(uint8_t,uint8_t,uint8_t,uint16_t,int,int);
static PaletteFade paletteFade;
struct EndingFade {bool valid=false;int amount=0;uint16_t target=0,expected[64]={};};
static EndingFade endingFade;
using ObjectDraw=void(__fastcall*)(const uint8_t*,const uint8_t*,int,int);
static ObjectDraw objectDraw;
static const uint8_t* drawingEntity=nullptr;
static uint64_t visualTick=0;
static int selectedPose=-1,selectedLight=-1,selectedColor=-1;
static int selectedUi=-1,primaryVisualKind=0;
struct UiScope { int before;UiScope():before(selectedUi){selectedUi=-1;}~UiScope(){selectedUi=before;} };
static Plain plain;static Flip flip;static Rotate rotate;static Zoom zoom;
static uint8_t* base;static uint16_t (*palette)[256];
static const char*(__fastcall* packName)();
static FILE* logFile;static std::string directory;static bool auditing;
static std::set<std::string> seen;
static const char* sheetName(int sheet) {return reinterpret_cast<char*>(base+0x2c3ae70+sheet*0x54);}
static bool sonic2() {const char* p=packName?packName():nullptr;return p && !_stricmp(p,"Sonic2u");}
static bool loaded(const char* path) {for(int i=0;i<24;++i)if(!strcmp(sheetName(i),path))return true;return false;}
static uint8_t __fastcall loadGraphics(const char* path) {
 // This sheet is an unused ANI preload entry, never a body frame. A sidekick
 // cannot use the primary-player special renderer. Reuse an already loaded
 // normal sheet ID for that unused entry; retain the complete standalone ANI.
 if(sonic2() && path && !strcmp(path,"Everys/S2YuniSpecial.gif") &&
    base[0x3151910+0xfa]==1 && (base[0x3151910+0xfb]==0 || base[0x3151910+0xfb]==2) &&
    loaded("Everys/S2Yuni0.gif")) {
  const auto id=addGraphics("Everys/S2Yuni0.gif");
  fprintf(logFile,"sidekick_unused_special_alias id=%u primary=%u bytes_saved=409600\n",id,base[0x3151910+0xfb]);
  return id;
 }
 const auto id=addGraphics(path);
 if(sonic2() && path)fprintf(logFile,"surface_load name=%s id=%u pool=%u\n",path,id,*reinterpret_cast<const uint32_t*>(base+0x28eef6c));
 return id;
}
static uint16_t fadeColor565(uint16_t a,uint16_t b,int amount) {
 // Installed SetPaletteFade uses 255-total weights and a division by 256.
 const int f=min(255,max(0,amount)),g=255-f;
 const int r=(((a>>8)&248)*g+((b>>8)&248)*f)>>8;
 const int green=(((a>>3)&252)*g+((b>>3)&252)*f)>>8;
 const int blue=((a&31)*8*g+(b&31)*8*f)>>8;
 return uint16_t((r>>3)<<11|(green>>2)<<5|(blue>>3));
}
static void __fastcall setPaletteFade(uint8_t dst,uint8_t a,uint8_t b,uint16_t amount,int start,int end) {
 paletteFade(dst,a,b,amount,start,end);
 if(!sonic2() || dst!=1 || start!=0)return;
 endingFade.valid=false;
 if(a!=0 || (b!=2 && b!=3) || end<63 || !loaded("Ending/Objects.gif"))return;
 const uint16_t target=palette[b][0];
 if(target!=0xe71c && target!=0xffff)return;
 for(int i=1;i<64;++i)if(palette[b][i]!=target)return;
 endingFade.amount=min(255,int(amount));endingFade.target=target;
 memcpy(endingFade.expected,palette[1],sizeof(endingFade.expected));endingFade.valid=true;
 if(auditing)fprintf(logFile,"ending_palette_fade amount=%d target=%04x\n",endingFade.amount,target);
}
static void __fastcall releaseGraphics(const char* path,int sheet,bool stageUnload) {
 // Installed v4 LoadStageFiles starts at 14 although AddGraphicsFile accepts
 // 24 slots. Old stage sheets 15..23 consequently survive and accumulate.
 // Extend only this verified stage-unload call. Script removals and other
 // games keep their exact native behavior; all compaction is native.
 if(sheet==14 && path && !path[0] && sonic2() && stageUnload){
  endingFade.valid=false;primaryVisualKind=0;
  const uint32_t before=*reinterpret_cast<const uint32_t*>(base+0x28eef6c);
  int released=0;
  for(int i=23;i>=15;--i)if(sheetName(i)[0]){removeGraphics(path,i);++released;}
  fprintf(logFile,"stage_surface_release upper_slots=%d pool_before=%u pool_after_upper=%u\n",released,before,*reinterpret_cast<const uint32_t*>(base+0x28eef6c));
 }
 removeGraphics(path,sheet);
}

static bool globalsValid() {
 const auto code=reinterpret_cast<const int32_t*>(base+0x301c7d0);
 return code[20]==64 && code[21]==0x2020a0 && code[22]==0x2040c0 && code[23]==0x4040e0 && code[24]==0x6060e0;
}
static void __fastcall drawObject(const uint8_t* animations,const uint8_t* entity,int x,int y) {
 const uint8_t* saved=drawingEntity;
 const uintptr_t offset=reinterpret_cast<uintptr_t>(entity)-reinterpret_cast<uintptr_t>(base+0x3151910);
 const bool valid=sonic2() && offset<0x118*0x800 && offset%0x118==0;
 drawingEntity=valid?entity:nullptr;
 if(valid && offset==0)++visualTick;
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
 if(!pack || _stricmp(pack,"Sonic2u") || sheet<0 || sheet>=24)return false;
 const char* name=sheetName(sheet);
 if(strncmp(name,"Everys/S2GangZi",14)==0)return 1;
 if(strncmp(name,"Everys/S2Yuni",13)==0)return 2;
 if(strncmp(name,"Everys/S2Huya",13)==0)return 3;
 return 0;
}
// Only the eleven distinct rectangles used by TailsObject's separate tail
// renderer. Original ANI body frames and unrelated actors are never hidden.
static bool tail(int sheet,int sx,int sy,int w,int h) {
 if(!sonic2() || sheet<0 || sheet>=24 || strcmp(sheetName(sheet),"Players/Tails1.gif"))return false;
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
 if(custom(sheet)!=2 || strcmp(sheetName(sheet),"Everys/S2YuniWing0.gif"))return false;
 for(const auto& r:wings)if(r.x==sx && r.y==sy && r.w==w && r.h==h){
  before=r;after=wings[(GetTickCount64()/95)%4];return true;
 }
 return false;
}
static bool specialFrame(int& sheet,int sx,int sy,int w,int h,Wing& before,Wing& after) {
 const int kind=custom(sheet);
 if((kind!=2 && kind!=3) || !globalsValid() || drawingEntity!=base+0x3151910 ||
    (*reinterpret_cast<const int32_t*>(base+0x301c7d0+4*4)<1 || *reinterpret_cast<const int32_t*>(base+0x301c7d0+4*4)>2))return false;
 const char* target=kind==2?"Everys/S2YuniSpecial.gif":"Everys/S2HuyaSpecial.gif";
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
 if(!sonic2() || sheet<0 || sheet>=24)return false;
 // Native primary identity remains valid when its body blinks or leaves the
 // camera. Read only; never infer the fan owner from the sidekick's draw.
 if(globalsValid()) {
  const auto p=base+0x3151910;int kind=0;
  if(p[0xfa]==1 && p[0xfb]==0)kind=1;
  else if(p[0xfa]==2 && p[0xfb]==1)kind=2;
  else if(p[0xfa]==1 && p[0xfb]==2)kind=3;
  const char* name=kind==1?"Everys/S2GangZi0.gif":kind==2?"Everys/S2Yuni0.gif":"Everys/S2Huya0.gif";
  if(kind && loaded(name))primaryVisualKind=kind;
 }
 for(const auto& r:uiFrames) {
  if(strcmp(r.sheet,sheetName(sheet)) || r.source[0]!=sx || r.source[1]!=sy || r.source[2]!=w || r.source[3]!=h)continue;
  if(r.body && primaryVisualKind!=r.body)continue;
  // ActFinish draws the character name immediately before GOT. Its unique
  // source rectangle also identifies the name when the player is blinking.
  if(r.setKind)primaryVisualKind=r.setKind;
  before={sx,sy,w,h,0,0};after={r.target[0],r.target[1],r.target[2],r.target[3],r.dx,r.dy};
  selectedUi=r.palette;return true;
 }
 return false;
}
static int waterVariant() {
 for(int v=0;v<3;++v)if(!memcmp(palette[1]+128,waterSignature[v],sizeof(waterSignature[v])))return v;
 return -1;
}
struct ScopedPalette {
 bool active;int count=32,wet=-1;bool waterFlash=false,ending=false;uint16_t before[8][256];
 uint16_t environmental(int bank,uint16_t color)const {
  if(ending && bank==1)return fadeColor565(color,endingFade.target,endingFade.amount);
  if(wet>=0 && bank==1)return waterLookup[wet][color];
  if(wet>=0 && bank==2 && waterFlash)return 0xe71c;
  return color;
 }
 explicit ScopedPalette(int sheet):active(selectedUi>=0 || custom(sheet)!=0) {
  if(!active)return;
  wet=waterVariant();
  ending=endingFade.valid && !memcmp(endingFade.expected,palette[1],sizeof(endingFade.expected));
  waterFlash=palette[2][1]==0xe71c && palette[2][2]==0xe71c && palette[2][31]==0xe71c;
  if(selectedUi>=0){
   count=uiColorCounts[selectedUi];
   for(int b=0;b<8;++b){memcpy(before[b],palette[b],count*2);for(int i=1;i<count;++i){
    const uint32_t rgb=uiColors[selectedUi][i];
    palette[b][i]=environmental(b,uint16_t(((rgb>>19)&31)<<11|((rgb>>10)&63)<<5|((rgb>>3)&31)));
   }}
   return;
  }
  int kind=custom(sheet);const uint16_t* colors=kind==1?gangziColors:kind==2?yuniColors:huyaColors;
  for(const auto& extra:extraPalettes)if(!strcmp(sheetName(sheet),extra.name)){colors=extra.colors;count=extra.count;break;}
  const bool specialArt=!strcmp(sheetName(sheet),"Everys/S2YuniSpecial.gif") || !strcmp(sheetName(sheet),"Everys/S2HuyaSpecial.gif");
  const bool superArt=!strncmp(sheetName(sheet),"Everys/S2GangZiSuper",20);
  if(specialArt)count=64;
  const int pulse=superArt && globalsValid()? min(256,max(0,(int(palette[0][3]&31)*8-160)*4)):0;
  for(int b=0;b<8;++b){
   memcpy(before[b],palette[b],count*2);
   for(int i=1;i<count;++i){
    if(!specialArt && !superArt){palette[b][i]=environmental(b,colors[i]);continue;}
    uint32_t rgb=specialArt?specialColors[kind-2][selectedColor>=0?selectedColor:0][i]:superColors[i];
    if(superArt && pulse && (i==22 || i==25 || i==29)){
     const uint32_t bright=i==22?0xb34c6b:i==25?0xd7527d:0xe4a264;
     uint32_t mix=0;for(int sh=0;sh<=16;sh+=8)mix|=uint32_t((((rgb>>sh)&255)*(256-pulse)+((bright>>sh)&255)*pulse)/256)<<sh;rgb=mix;
    }
    palette[b][i]=environmental(b,uint16_t(((rgb>>19)&31)<<11|((rgb>>10)&63)<<5|((rgb>>3)&31)));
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
 // Defer a UI key until an on-screen draw, so an off-screen first appearance
 // cannot consume the sole audit sample. This does not alter the draw itself.
 if(selectedUi>=0 && type<=1 && (x<0 || y<0 || y+h>240 || x+w>*reinterpret_cast<int*>(base+0x28468b8)))return;
 const int anim=drawingEntity?drawingEntity[0x100]:-1,frame=drawingEntity?drawingEntity[0x102]:-1;
 const int state=globalsValid()?*reinterpret_cast<int32_t*>(base+0x301c7d0+4*4):-1;
 const int phase=globalsValid()?*reinterpret_cast<int32_t*>(base+0x301c7d0+6*4):-1;
 const int wet=waterVariant();
 const uint8_t* lp=base+0x296ff70;
 // Add selected bank boundaries; limited to observation, never rendering.
 const int top=max(0,min(239,y)),bottom=max(0,min(239,y+h-1));
 int waterline=240;for(int i=0;i<240;++i)if(lp[i]!=0){waterline=i;break;}
 char key[260];sprintf_s(key,"%s_%d_%d_%d_%d_%d_%d_a%d_f%d_s%d_p%d_c%d_l%d_w%d_b%d_y%d",sheetName(sheet)+7,type,sheet,sx,sy,dir,angle,anim,frame,state,phase,selectedColor,selectedLight,wet,lp[top]*8+lp[bottom],waterline/8);
 if(seen.size()>=5000 || !seen.insert(key).second)return;
 fprintf(logFile,"draw type=%d sheet=%d rect=%d,%d,%d,%d xy=%d,%d dir=%d pivot=%d,%d angle=%d scale=%d\n",type,sheet,sx,sy,w,h,x,y,dir,px,py,angle,scale);
 if(!auditing)return;
 const int pitch=*reinterpret_cast<int*>(base+0x28468b8);
 auto pixels=*reinterpret_cast<uint16_t**>(base+0x371c360);
 if(!pixels || pitch<320 || pitch>1280)return;
 auto path=directory+"/audit/"+key;
 FILE* f=nullptr;fopen_s(&f,(path+".raw").c_str(),"wb");
 if(f){fwrite(pixels,2,size_t(pitch)*240,f);fclose(f);}
 fopen_s(&f,(path+".txt").c_str(),"w");
 if(f){fprintf(f,"%d %d %d %d %d %d %d %d %d %d %d %d %d %d\n%s\n%d %d %d %d %d %d %d %d %d\n",pitch,type,x,y,w,h,sx,sy,dir,sheet,px,py,angle,scale,sheetName(sheet),anim,frame,state,phase,selectedPose,selectedLight,selectedColor,wet,selectedUi);fclose(f);}
 fopen_s(&f,(path+".pal").c_str(),"wb");if(f){fwrite(palette,2,8*256,f);fclose(f);}
 fopen_s(&f,(path+".lines").c_str(),"wb");if(f){fwrite(base+0x296ff70,1,240,f);fclose(f);}
}
// Title-only display composition. Original scripts, poses' timing and objects
// remain untouched. Position is derived from the actual native ring draw.
static int titleX=-1,titleCY=0,titleTicks=0;
struct TitleAuditOp {int image,x,y,mask,dir,rect[4];};
static std::vector<TitleAuditOp> titleOps;
static std::vector<uint16_t> titleBefore;
static uint16_t titleNativePalette[8][256];
static std::set<std::string> titleSeen;
static void titleBegin() {
 if(!auditing)return;
 int pitch=*reinterpret_cast<int*>(base+0x28468b8);
 auto fb=*reinterpret_cast<uint16_t**>(base+0x371c360);
 if(!fb || pitch<320 || pitch>432)return;
 titleBefore.assign(fb,fb+pitch*240);titleOps.clear();
 memcpy(titleNativePalette,palette,sizeof(titleNativePalette));
}
static void titleRecordNative(int x,int y,int w,int h,int sx,int sy,int dir) {
 if(auditing)titleOps.push_back({-1,x,y,0,dir,{sx,sy,w,h}});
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

static bool titleVisible(int x,int y,int mask) {
 int dx=x-titleX,dy=y-titleCY,lx=dx+118;
 bool visible=lx>=0 && lx<236 ? dy<=-8+titleLogoTop[lx] : dy<-8;
 if(mask==1 && dy>=-13){int row=dy+13;visible=visible && row<64 && dx>=titleAperture[row][0] && dx<titleAperture[row][1];}
 return visible;
}
static void titleImage(int image,int x,int y,int sheet,int mask) {
 if(auditing)titleOps.push_back({image,x,y,mask,0,{0,0,0,0}});
 const auto& im=titleImages[image];
 for(int i=im.first;i<im.first+im.count;++i){
  const auto& p=titlePieces[i];selectedUi=p.palette;ScopedPalette colors(sheet);
  if(!mask){plain(x+p.x,y+p.y,p.rect[2],p.rect[3],p.rect[0],p.rect[1],sheet);continue;}
  for(int row=0;row<p.rect[3];++row){
   int col=0;while(col<p.rect[2]){
    while(col<p.rect[2] && !titleVisible(x+p.x+col,y+p.y+row,mask))++col;
    int first=col;while(col<p.rect[2] && titleVisible(x+p.x+col,y+p.y+row,mask))++col;
    if(col>first)plain(x+p.x+first,y+p.y+row,col-first,1,p.rect[0]+first,p.rect[1]+row,sheet);
   }
  }
 }
 selectedUi=-1;
}
static void titleEnd(const uint8_t* e,const char* section) {
 if(!auditing || titleBefore.empty())return;
 int pitch=*reinterpret_cast<int*>(base+0x28468b8);
 auto fb=*reinterpret_cast<uint16_t**>(base+0x371c360);
 const int state=*reinterpret_cast<const int*>(e+0xd4),hand=*reinterpret_cast<const int*>(e+0x14+5*4);
 std::string key=std::string("title_")+section+"_"+std::to_string(pitch)+"_"+std::to_string(e[0xfa])+"_"+std::to_string(state)+"_"+std::to_string(e[0x102])+"_"+std::to_string(hand);
 for(const auto& op:titleOps)if(op.image>=0)key+="_"+std::to_string(op.image)+"x"+std::to_string(op.x)+"y"+std::to_string(op.y);
 if(titleSeen.size()>=500 || !titleSeen.insert(key).second)return;
 const auto path=directory+"/audit/"+key;FILE* f=nullptr;
 fopen_s(&f,(path+".before").c_str(),"wb");if(f){fwrite(titleBefore.data(),2,titleBefore.size(),f);fclose(f);}
 fopen_s(&f,(path+".raw").c_str(),"wb");if(f){fwrite(fb,2,pitch*240,f);fclose(f);}
 fopen_s(&f,(path+".pal").c_str(),"wb");if(f){fwrite(titleNativePalette,2,8*256,f);fclose(f);}
 fopen_s(&f,(path+".lines").c_str(),"wb");if(f){fwrite(base+0x296ff70,1,240,f);fclose(f);}
 fopen_s(&f,(path+".txt").c_str(),"w");if(f){
  fprintf(f,"%d %d %d %d %d %d %d\n",pitch,titleX,titleCY,e[0xfa],state,e[0x102],hand);
  for(const auto& op:titleOps)fprintf(f,"%d %d %d %d %d %d %d %d %d\n",op.image,op.x,op.y,op.mask,op.dir,op.rect[0],op.rect[1],op.rect[2],op.rect[3]);
  fclose(f);
 }
}
// Native Sega running frames only. Integer-enlarged approved run art shares
// a fixed foot anchor; no object, movement, timing or trail data are changed.
static bool segaDraw(int x,int y,int w,int h,int sx,int sy,int dir,int sheet) {
 if(!sonic2() || sheet<0 || sheet>=24 || strcmp(sheetName(sheet),"Title/Title.gif"))return false;
 const auto e=base+0x3151910+32*0x118;
 if(e[0xfa]!=1 || sy!=226 || h!=72)return false;
 const int state=*reinterpret_cast<const int*>(e+0xd4);
 if(state!=2 && state!=4)return false;
 const int xs[]={1,64,127,188},ws[]={62,62,60,62},px[]={-31,-31,-29,-31};int pose=-1;
 for(int i=0;i<4;++i)if(sx==xs[i] && w==ws[i])pose=i;
 if(pose<0)return false;
 int outX=x+((dir&1)?px[pose]+w+32-64:-32-px[pose]);
 int outY=y+((dir&2)?-36+h+44-80:-44+36);
 const int id=segaRunIds[pose];const auto& im=titleImages[id];titleBegin();
 if(auditing)titleOps.push_back({id,outX,outY,0,dir,{0,0,0,0}});
 for(int i=im.first;i<im.first+im.count;++i){
  const auto& p=titlePieces[i];selectedUi=p.palette;ScopedPalette colors(sheet);
  int dx=outX+((dir&1)?im.w-p.x-p.rect[2]:p.x);
  int dy=outY+((dir&2)?im.h-p.y-p.rect[3]:p.y);
  flip(dx,dy,p.rect[2],p.rect[3],p.rect[0],p.rect[1],dir,sheet);
 }
 selectedUi=-1;titleEnd(e,"sega");return true;
}

static bool titleDraw(int x,int y,int w,int h,int sx,int sy,int sheet) {
 if(!sonic2() || sheet<0 || sheet>=24 || strcmp(sheetName(sheet),"Title/Title.gif"))return false;
 const auto e=base+0x3151910+32*0x118;
 if(e[0xfa]!=3 && e[0xfa]!=4)return false;
 const bool huya=e[0xfa]==4;const int state=*reinterpret_cast<const int*>(e+0xd4),frame=e[0x102];
 if(sx==255 && sy==67 && w==256 && h==82){
  titleX=x+128;titleCY=y+78;++titleTicks;titleBegin();
  plain(x,y,w,h,sx,sy,sheet);titleRecordNative(x,y,w,h,sx,sy,0);
  flip(titleX-64,titleCY-13,128,64,319,68,2,sheet);titleRecordNative(titleX-64,titleCY-13,128,64,319,68,2);
  return true;
 }
 if(titleX<0)return false;
 if(sx==255 && sy==150 && w==256 && h==87){
  titleImage(titleLogoId,titleX-118,titleCY-8,sheet,false);titleEnd(e,"ring");return true;
 }
 if(sx==1 && sy==421 && w==88 && h==16){
  // Retain the native SEGA copyright, place the explicit fan label above it.
  plain(x,y,w,h,sx,sy,sheet);titleBegin();
  titleImage(titleNoticeId,x+88-titleImages[titleNoticeId].w,y-10,sheet,false);titleEnd(e,"notice");return true;
 }
 if((sy==380 && sx==1 && w==98 && h==9) || (sy==390 && sx==1 && w==114 && h==9) || ((sy==400 || sy==410) && (sx==1 || sx==92) && h==9)){
  titleBegin();const int outY=y+(huya?12:0);plain(x,outY,w,h,sx,sy,sheet);titleRecordNative(x,outY,w,h,sx,sy,0);titleEnd(e,"start");return true;
 }
 if(sx==104 && sy==370 && w==16 && h==16){titleBegin();titleImage(titleCursorId,x,y+(huya?12:0),sheet,false);titleEnd(e,"cursor");return true;}
 if(huya){
  // Keep the full-name card clear of Huya's corrected upright black horns.
  if(sx==263 && sy==359 && w==248 && h==65){titleBegin();titleImage(titleHuyaCardId,x+124-titleImages[titleHuyaCardId].w/2,y+2,sheet,false);titleEnd(e,"card");return true;}
  // Hands are integrated into the approved full bust poses, not moved patches.
  if((sx==180 && sy==138)||(sx==465 && sy==1)||(sx==149 && sy==182))return true;
  if((sx==1 && sy==438)||(sx==103 && sy==432)||(sx==199 && sy==429)||(sx==305 && sy==427)||(sx==408 && sy==425)){
   int pose=frame<=3?0:frame==4?1:frame<=6?2:3;
   const int hand=*reinterpret_cast<const int*>(e+0x14+5*4);
   if(frame>=7 && state>=5){const int m[]={3,4,5,4,3};pose=m[max(0,min(4,hand-8))];}
   if(state>=13){int p=titleTicks%180;pose=p>=140 && p<150?4:p>=150 && p<160?5:3;}
   titleImage(titleH[pose],x-9,y+12,sheet,true);return true;
  }
 }else{
  if((sx==149 && sy==138)||(sx==417 && sy==1))return true;
  if((sx==1 && sy==66)||(sx==74 && sy==66)||(sx==149 && sy==66)||(sx==1 && sy==134)||(sx==74 && sy==151)){
   const int seq[]={0,0,1,1,2,2,3,3,4,4,5,5};int pose=state==3?seq[max(0,min(11,frame-2))]:5;
   if(state==4)pose=(frame==15 || frame==16)?6:5;
   if(state>=4)pose=7+titleHandPose(titleTicks);
   // Native frame x changes with its cropped rectangle; our busts share one canvas.
   // The raised hand is in front of the ring; retain only foreground-logo occlusion.
   titleImage(pose>=7?28+(pose-7):titleG[pose],titleX-16,y-5,sheet,2);return true;
  }
  if((sx==1 && sy==1)||(sx==58 && sy==1)||(sx==149 && sy==1)||(sx==238 && sy==1)||(sx==328 && sy==1)){
   const int seq[]={0,0,1,1,2,2,3,3,4,4,4};int pose=state==6?seq[max(0,min(10,frame-18))]:4;
   if(state>=7){
    const unsigned t=titleTicks%210;
    if(t>=150 && t<154)pose=5;
    else if(t>=154 && t<159)pose=6;
    else if(t>=159 && t<163)pose=5;
    else pose=4;
   }
   // Yuni's long hair is in front of the ring; the logo still masks the body.
   titleImage(titleY[pose],titleX-91,y-16,sheet,2);return true;
  }
 }
 return false;
}

static void __fastcall drawPlain(int x,int y,int w,int h,int sx,int sy,int sheet) {
 UiScope scope;
 if(segaDraw(x,y,w,h,sx,sy,0,sheet))return;
 if(titleDraw(x,y,w,h,sx,sy,sheet))return;
 if(drawingEntity==base+0x3151910 && custom(sheet))primaryVisualKind=custom(sheet);
 if(tail(sheet,sx,sy,w,h))return;
 Wing a,b;if(uiFrame(sheet,sx,sy,w,h,a,b) || specialFrame(sheet,sx,sy,w,h,a,b) || wingFrame(sheet,sx,sy,w,h,a,b)){x+=b.px-a.px;y+=b.py-a.py;sx=b.x;sy=b.y;w=b.w;h=b.h;}
 ScopedPalette p(sheet);plain(x,y,w,h,sx,sy,sheet);if(p.active)audit(0,x,y,w,h,sx,sy,0,sheet);
}
static void __fastcall drawFlip(int x,int y,int w,int h,int sx,int sy,int dir,int sheet) {
 UiScope scope;
 if(segaDraw(x,y,w,h,sx,sy,dir,sheet))return;
 if(titleDraw(x,y,w,h,sx,sy,sheet))return;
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
    memcmp(base+0xa53f0,addGraphicsPrefix,sizeof(addGraphicsPrefix)) ||
    memcmp(base+0xa9a90,paletteFadePrefix,sizeof(paletteFadePrefix)));
}
static void finishRenderer(const everys::Native& native,long result) {
 fprintf(logFile,"shared_renderer_result=%ld\n",result);
 if(result!=NO_ERROR)return;
 plain=native.plain; flip=native.flip; rotate=native.rotate; zoom=native.zoom;
 objectDraw=native.object; removeGraphics=native.remove;
 addGraphics=native.add; paletteFade=native.fade;
 palette=reinterpret_cast<uint16_t(*)[256]>(base+0x292ef70);
 auditing=GetFileAttributesA((directory+"/audit.local").c_str())!=INVALID_FILE_ATTRIBUTES;
 if(auditing)CreateDirectoryA((directory+"/audit").c_str(),nullptr);
 loader->AddInclude((directory+"/resources/").c_str(),true);
 fprintf(logFile,"resources_enabled=1\n");
}
extern "C" __declspec(dllexport) void Init(ModInfo* info) {
 if(!info || !info->CurrentMod || !info->ModLoader)return;
 directory=info->CurrentMod->Path;logFile=_fsopen((directory+"/EverysOriginsS2.log").c_str(),"a",_SH_DENYNO);
 if(!logFile)return;setvbuf(logFile,nullptr,_IONBF,0);
 fprintf(logFile,"STELLIVE FAN MODE - Sonic 2 transformed trio 0.2.30-dev132\n");
 if(info->ModLoader->MajorVersion<1 || (info->ModLoader->MajorVersion==1 && info->ModLoader->MinorVersion<1))return;
 packName=info->ModLoader->GetDataPackName;base=reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
 loader=info->ModLoader;
 static const everys::Renderer renderer={
     drawPlain,drawFlip,drawRotate,drawZoom,drawObject,releaseGraphics,
     loadGraphics,setPaletteFade,supported,finishRenderer};
 if(!everys::RegisterEverysRenderer(everys::Game::Sonic2,renderer,packName))
     fprintf(logFile,"Renderer registration rejected.\n");
}
extern "C" __declspec(dllexport) void PostInit() { everys::StartEverysRenderer(); }
