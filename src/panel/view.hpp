#pragma once
#include <objidl.h>
#include <gdiplus.h>
#include <cmath>
#include <cwchar>
#include <string>
#include <unordered_map>
#include <map>
#include <memory>
#include "model.hpp"
#pragma comment(lib,"gdiplus.lib")
namespace view {
using namespace Gdiplus;
using C=unsigned;
// Monochrome "black glass" palette: near-black surfaces, white as the accent,
// colour only for state (green good, amber pending/fair, red failure).
constexpr C ink=0xf5f5f5, soft=0xa3a3a3, dim=0x7c7c7c, faint=0x575757, line=0x232323;
constexpr C accentColor=0xffffff, flame=0xf5a524, red=0xf87171;
constexpr C button=0x1b1b1b, hover=0x2a2a2a;
constexpr C good=0x4ade80, fair=0xf5b544;
constexpr C field=0x0c0c0c;
inline C gradeColor(int g){return g==0?good:g==1?fair:g==2?red:dim;}
inline Color col(C c,int alpha=255){return Color((BYTE)alpha,(BYTE)(c>>16),(BYTE)(c>>8),(BYTE)c);}
inline C mix(C a,C b,float t){
 if(t<=0)return a;if(t>=1)return b;
 auto ch=[&](int s){int x=(a>>s)&255,y=(b>>s)&255;return (C)std::lround(x+(y-x)*t)<<s;};
 return ch(16)|ch(8)|ch(0);
}
// Small retained animation store. Paint asks for a value with its target; the value eases
// towards the target over the next frames. The panel runs a frame timer only while
// something is still moving, so an idle panel costs nothing.
struct Anim {
 struct Slot{float cur=0,target=0;};
 std::unordered_map<int,Slot> slots;
 bool instant=false,spinning=false;int status=-1;
 float get(int key,float target){
    if(instant)return target;
    auto it=slots.find(key);
    if(it==slots.end()){slots[key]={target,target};return target;}
    it->second.target=target;return it->second.cur;
 }
 void from(int key,float value){auto& s=slots[key];s.cur=value;}
 bool moving()const{
    if(spinning)return true;
    for(auto& [k,s]:slots)if(s.cur!=s.target)return true;
    return false;
 }
 bool step(float dt){
    float a=1.f-std::exp(-13.f*dt);
    for(auto& [k,s]:slots){
       float d=s.target-s.cur;
       if(std::fabs(d)<.004f+.002f*std::fabs(s.target))s.cur=s.target;else s.cur+=d*a;
    }
    return moving();
 }
};
inline Anim anim;
enum AnimKey:int{KeyToggle=1000,KeyNav=2000,KeyPage,KeyToast,KeyPower,KeyGlow,KeyStatus,KeyBar=3000};
inline float clock(){return (float)(GetTickCount64()%3600000)/1000.f;}
inline Bitmap* logo=nullptr;
struct AppIcons {
 std::array<wstring,5> paths{};
 std::array<HICON,5> icons{};
 ~AppIcons(){for(auto h:icons)if(h)DestroyIcon(h);}
 HICON get(size_t i,const wstring& file){
    if(paths[i]!=file){
       if(icons[i])DestroyIcon(icons[i]);
       icons[i]=nullptr;paths[i]=file;
       if(file.size()>3&&GetDriveTypeW(file.substr(0,3).c_str())==DRIVE_FIXED)
          ExtractIconExW(file.c_str(),0,&icons[i],nullptr,1);
    }
    return icons[i];
 }
};
inline AppIcons iconCache;
// The hero background (glass gradient, smoke glows, rings) is the costliest part of a frame
// and only depends on the on/off state, the theme and the DPI scale. Render it once into a
// bitmap so hover, ping and animation frames repaint quickly.
struct HeroCache {
 Bitmap* bmp=nullptr;bool on=false,black=true;float scale=0;
 void reset(){delete bmp;bmp=nullptr;scale=0;}
};
inline HeroCache heroCache;
// GDI+ fonts and string formats are slow to create; every frame reuses the same few.
struct FontCache {
 std::map<std::pair<std::wstring,int>,std::unique_ptr<Font>> fonts;
 std::unique_ptr<StringFormat> near_,center,far_,measure;
 Font* get(const wchar_t* face,int n,int style){
    auto& f=fonts[{face,n*4+style}];
    if(!f)f.reset(new Font(face,(REAL)n,style,UnitPixel));
    return f.get();
 }
 StringFormat* format(int align){
    auto& f=align==1?center:align==2?far_:near_;
    if(!f){
       f.reset(StringFormat::GenericTypographic()->Clone());
       f->SetFormatFlags(StringFormatFlagsNoWrap|StringFormatFlagsNoClip);
       f->SetTrimming(StringTrimmingEllipsisCharacter);
       f->SetAlignment(align==1?StringAlignmentCenter:align==2?StringAlignmentFar:StringAlignmentNear);
       f->SetLineAlignment(StringAlignmentCenter);
    }
    return f.get();
 }
 StringFormat* measuring(){
    if(!measure){measure.reset(StringFormat::GenericTypographic()->Clone());measure->SetFormatFlags(StringFormatFlagsNoWrap|StringFormatFlagsMeasureTrailingSpaces);}
    return measure.get();
 }
 void clear(){fonts.clear();near_.reset();center.reset();far_.reset();measure.reset();}
};
inline FontCache fontCache;
class Paint {
 Graphics& g;Data& d;const ctl::Config& cfg;
 C bg,sidebar,surface,cardTop,cardBottom;
 static constexpr int left=244,right=1008,width=764;
 static void rectPath(GraphicsPath& p,float x,float y,float w,float h,float r){
    if(r<=0){p.AddRectangle(RectF(x,y,w,h));return;}
    float a=std::min(2*r,std::min(w,h));
    p.AddArc(x,y,a,a,180.f,90.f);p.AddArc(x+w-a,y,a,a,270.f,90.f);
    p.AddArc(x+w-a,y+h-a,a,a,0.f,90.f);p.AddArc(x,y+h-a,a,a,90.f,90.f);p.CloseFigure();
 }
 void box(int x,int y,int w,int h,int r,C fill,C border=0,int alpha=255){
    GraphicsPath p;rectPath(p,(float)x+.5f,(float)y+.5f,(float)w-1,(float)h-1,(float)r);
    SolidBrush b(col(fill,alpha));g.FillPath(&b,&p);
    if(border){Pen pen(col(border));g.DrawPath(&pen,&p);}
 }
 // Hairline border in translucent white: reads as a glass edge on any dark fill.
 void edge(float x,float y,float w,float h,float r,int alpha=20){
    GraphicsPath p;rectPath(p,x+.5f,y+.5f,w-1,h-1,r);
    Pen pen(Color((BYTE)alpha,255,255,255));g.DrawPath(&pen,&p);
 }
 void sheen(float x,float y,float w,int alpha=46){
    if(w<4)return;
    LinearGradientBrush lg(PointF(x-1,y),PointF(x+w+1,y),Color(0,255,255,255),Color(0,255,255,255));
    Color cs[]={Color(0,255,255,255),Color((BYTE)alpha,255,255,255),Color(0,255,255,255)};REAL pos[]={0,.5f,1};
    lg.SetInterpolationColors(cs,pos,3);
    Pen p(&lg,1.f);g.DrawLine(&p,x,y,x+w,y);
 }
 void glass(int x,int y,int w,int h,int r){
    GraphicsPath p;rectPath(p,(float)x+.5f,(float)y+.5f,(float)w-1,(float)h-1,(float)r);
    LinearGradientBrush b(PointF(0,(float)y),PointF(0,(float)(y+h)),col(cardTop),col(cardBottom));
    g.FillPath(&b,&p);
    edge((float)x,(float)y,(float)w,(float)h,(float)r,18);
    sheen((float)x+r,(float)y+1.f,(float)w-2*r);
 }
 void stroke(int x,int y,int a,int b,C c,float weight=1,int alpha=255){
    Pen pen(col(c,alpha),weight);pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
    g.DrawLine(&pen,x+.5f,y+.5f,a+.5f,b+.5f);
 }
 void circle(int cx,int cy,int radius,C c,int alpha=255,float pen=0){
    if(pen==0){SolidBrush brush(col(c,alpha));g.FillEllipse(&brush,cx-radius,cy-radius,2*radius,2*radius);}
    else{Pen p(col(c,alpha),pen);g.DrawEllipse(&p,cx-radius,cy-radius,2*radius,2*radius);}
 }
 void circleF(float cx,float cy,float radius,C c,int alpha=255){
    SolidBrush brush(col(c,alpha));g.FillEllipse(&brush,cx-radius,cy-radius,2*radius,2*radius);
 }
 void txt(const wstring& str,int x,int cy,int w,int n,C c=ink,int weight=0,int align=0,const wchar_t* face=nullptr,int alpha=255){
    if(str.empty())return;
    Font* f=fontCache.get(face?face:weight==1?L"Segoe UI Semibold":L"Segoe UI",n,weight==2?FontStyleBold:FontStyleRegular);
    SolidBrush brush(col(c,alpha));
    g.DrawString(str.c_str(),-1,f,RectF((float)x,(float)cy-n-3,(float)w,(float)n*2+6),fontCache.format(align),&brush);
 }
 int measure(const wstring& str,int n,int weight=0){
    if(str.empty())return 0;
    Font* f=fontCache.get(weight==1?L"Segoe UI Semibold":L"Segoe UI",n,weight==2?FontStyleBold:FontStyleRegular);
    RectF out;g.MeasureString(str.c_str(),-1,f,PointF(0,0),fontCache.measuring(),&out);
    return (int)std::ceil(out.Width);
 }
 void glyph(const wchar_t* s,int x,int y,int n,C c=soft){txt(s,x-n,y,n*2,n,c,0,1,L"Segoe MDL2 Assets");}
 void chevron(int x,int y,C c=dim){stroke(x-2,y-4,x+2,y,c,1.5f);stroke(x+2,y,x-2,y+4,c,1.5f);}
 void dot(int x,int y,C c){circle(x,y,8,c,30);circle(x,y,4,c);}
 void panel(int x,int y,int w,int h){glass(x,y,w,h,22);}
 void hit(int id,int x,int y,int w,int h,const wstring& name,bool on=true){
    d.btn[id-First]={{x,y,w,h},name,on};
 }
 bool hot(int id)const{return d.hot==id||d.down==id;}
 float hv(int id){return anim.get(id,hot(id)?1.f:0.f);}
 // Pill button. Primary (accent) buttons are solid white with black text, like the
 // selected chips of the reference design; the rest are dark glass pills.
 void btn(int id,int x,int cy,int w,const wstring& label,bool on=true,bool accent=false,int h=36){
    hit(id,x,cy-h/2,w,h,label,on);
    float t=hv(id);int y=cy-h/2;
    if(!on){box(x,y,w,h,h/2,0x141414);edge((float)x,(float)y,(float)w,(float)h,h/2.f,10);}
    else if(accent){
       C fill=mix(0xe9e9e9,0xffffff,t);if(d.down==id)fill=0xcfcfcf;
       box(x,y,w,h,h/2,fill);
    }else{
       C fill=mix(button,hover,t);if(d.down==id)fill=0x333333;
       box(x,y,w,h,h/2,fill);edge((float)x,(float)y,(float)w,(float)h,h/2.f,16+(int)(18*t));
       sheen((float)x+h/2.f,(float)y+1,(float)w-h,22);
    }
    txt(label,x+2,cy-1,w-4,14,!on?faint:accent?0x0a0a0a:ink,1,1);
 }
 void link(int id,int x,int cy,int w,const wstring& label,bool on=true){
    hit(id,x,cy-17,w,34,label,on);
    C c=!on?faint:mix(soft,ink,hv(id));
    txt(label,x,cy-1,w-18,14,c,1);
    chevron(x+w-8,cy,c);
 }
 void toggle(int id,int x,int y,bool value,bool enabled,const wstring& label,int targetWidth=64){
    hit(id,x+52-targetWidth,y-19,targetWidth,40,label+(value?L", açık":L", kapalı"),enabled);
    float t=anim.get(KeyToggle+id,value?1.f:0.f),h=hv(id);
    C track=mix(mix(0x262626,0x343434,h),mix(0xe6e6e6,0xffffff,h),t);
    C knob=mix(0xb5b5b5,0x0b0b0b,t);
    if(!enabled){track=mix(0x1c1c1c,0x5a5a5a,t);knob=mix(0x4a4a4a,0x222222,t);}
    box(x,y-12,46,26,13,track);
    if(t<.5f)edge((float)x,(float)y-12,46,26,13,22);
    circleF(x+14+18*t+.5f,y+1.5f,9,knob);
 }
 void choice(int id,int x,int cy,int w,const wstring& label,bool active,bool enable=true){
    hit(id,x,cy-18,w,36,label+(active?L", seçili":L""),enable);
    float t=hv(id);
    if(active)box(x,cy-18,w,36,18,0xf2f2f2);
    else{box(x,cy-18,w,36,18,mix(button,hover,enable?t:0));edge((float)x,(float)cy-18,(float)w,36,18,16);}
    txt(label,x,cy-1,w,14,active?0x0a0a0a:!enable?faint:mix(soft,ink,t),1,1);
 }
 // Round icon badge, as used beside the cards of the reference design.
 void tileIcon(int x,int cy,const wchar_t* code,C c){
    circle(x+19,cy,19,0x202020);
    {Pen p(Color(26,255,255,255));g.DrawEllipse(&p,x+.5f,(float)cy-19+.5f,37.f,37.f);}
    if(c!=soft&&c!=ink&&c!=accentColor)circle(x+19,cy,19,c,22);
    glyph(code,x+19,cy,16,c);
 }
 void fileIcon(int index,int x,int y,int size=30){
    auto icon=iconCache.get(index,d.extraApps[index]);
    if(!icon){glyph(L"\uE74C",x+size/2,y+size/2,size-6,ink);return;}
    Point pts[]={{x,y},{x+size,y+size}};
    g.TransformPoints(CoordinateSpaceDevice,CoordinateSpaceWorld,pts,2);
    HDC dc=g.GetHDC();
    if(dc){DrawIconEx(dc,pts[0].X,pts[0].Y,icon,pts[1].X-pts[0].X,pts[1].Y-pts[0].Y,0,nullptr,DI_NORMAL);g.ReleaseHDC(dc);}
 }
 void appMark(int x,int y,bool discord){
    if(discord){
       circle(x,y,21,0x5865f2);
       GraphicsPath p;SolidBrush white(col(0xffffff));
       p.AddBezier(x-13,y+6,x-13,y+1,x-11,y-6,x-8,y-8);
       p.AddLine(x-8,y-8,x-4,y-9);p.AddLine(x-4,y-9,x-3,y-7);
       p.AddBezier(x-3,y-7,x-1,y-8,x+2,y-8,x+4,y-7);
       p.AddLine(x+4,y-7,x+5,y-9);p.AddLine(x+5,y-9,x+9,y-8);
       p.AddBezier(x+9,y-8,x+12,y-5,x+13,y+1,x+14,y+6);
       p.AddLine(x+14,y+6,x+8,y+9);p.AddLine(x+8,y+9,x+6,y+6);
       p.AddBezier(x+6,y+6,x+4,y+7,x-3,y+7,x-5,y+6);
       p.AddLine(x-5,y+6,x-7,y+9);p.AddLine(x-7,y+9,x-13,y+6);p.CloseFigure();
       g.FillPath(&white,&p);SolidBrush eyes(col(0x5865f2));
       g.FillEllipse(&eyes,x-6,y-2,5,6);g.FillEllipse(&eyes,x+2,y-2,5,6);
    }else{
       circle(x,y,21,0x232323);
       {Pen p(Color(26,255,255,255));g.DrawEllipse(&p,x-20.5f,y-20.5f,41.f,41.f);}
       auto s=g.Save();g.TranslateTransform((float)x+.5f,(float)y+.5f);g.RotateTransform(14);
       SolidBrush w(col(ink)),inner(col(0x232323));g.FillRectangle(&w,-10,-10,20,20);g.FillRectangle(&inner,-4,-4,8,8);g.Restore(s);
    }
 }
 void navIcon(int id,int x,int y,C c){
    if(id==Home){
       for(int i=0;i<4;i++)box(x-9+(i%2)*11,y-9+(i/2)*11,8,8,2,c,c,30);
    }else if(id==Tests){
       stroke(x-10,y,x-6,y,c,1.8f);stroke(x-6,y,x-3,y-8,c,1.8f);
       stroke(x-3,y-8,x+2,y+8,c,1.8f);stroke(x+2,y+8,x+5,y,c,1.8f);stroke(x+5,y,x+10,y,c,1.8f);
    }else if(id==Profiles){
       for(int i=0;i<3;i++){int h=y-7+i*7,k=i==1?x+4:x-4;stroke(x-9,h,x+9,h,c,1.4f);circle(k,h,3,c);}
    }else{
       glyph(id==Apps?L"\uE74C":id==Services?L"\uE950":id==LinkPage?L"\uE71B":id==Settings?L"\uE713":L"\uE81C",x,y,18,c);
    }
 }
 static int navY(int id){
    switch(id){case Home:return 143;case Apps:return 189;case LinkPage:return 235;case Profiles:return 281;
     case Tests:return 388;case Services:return 432;case Journal:return 476;default:return 520;}
 }
 void nav(int id){
    int y=navY(id);bool active=d.page==id;float t=hv(id);
    hit(id,15,y-21,183,42,titles[id-Home]);
    if(!active&&t>.01f)box(15,y-21,183,43,21,0x161616,0,(int)(255*t));
    C c=active?ink:mix(soft,ink,t);
    navIcon(id,37,y,c);txt(titles[id-Home],60,y-1,134,15,c,active?1:0);
 }
 void chrome(){
    g.Clear(col(bg));
    SolidBrush side(col(sidebar));g.FillRectangle(&side,0,0,213,H);
    stroke(212,0,212,H,line);
    if(logo){auto s=g.Save();GraphicsPath clip;rectPath(clip,23,27,46,46,14);g.SetClip(&clip);g.DrawImage(logo,23,27,46,46);g.Restore(s);}
    txt(L"LovellDPI",80,44,124,22,ink,2);
    {
       bool on=d.s.running&&!d.s.error,busy=d.busy();
       C sc=d.s.error?red:busy?fair:on?good:dim;
       if(busy){anim.spinning=true;float p=.5f+.5f*std::sin(clock()*6.f);circle(84,67,7,sc,(int)(70*p));}
       else if(on)circle(84,67,7,sc,40);
       circle(84,67,3,sc);
       txt(d.s.error?L"Hata":busy?L"Bekleniyor":on?L"Koruma açık":L"Kapalı",94,67,110,11,sc,1);
    }
    txt(L"BAĞLANTI",28,105,150,11,dim,2);
    // The active highlight is a single pill that glides between items.
    {
       float y=anim.get(KeyNav,(float)navY(d.page));
       GraphicsPath p;rectPath(p,15.5f,y-21+.5f,182,42,21);
       LinearGradientBrush b(PointF(0,y-21),PointF(0,y+21),col(0x262626),col(0x1a1a1a));g.FillPath(&b,&p);
       edge(15,y-21,183,43,21,30);sheen(36,y-20,141,40);
    }
    nav(Home);nav(Apps);nav(LinkPage);nav(Profiles);
    stroke(26,320,186,320,line);
    txt(L"YÖNETİM",28,351,150,11,dim,2);
    nav(Tests);nav(Services);nav(Journal);nav(Settings);
    glass(16,578,181,68,18);
    glyph(L"\uE968",39,612,19,d.nic.link==L"Ağ bulunamadı"?dim:ink);
    txt(d.nic.name,59,600,126,14,ink,1);
    txt(d.nic.link+L"  ·  MTU "+d.nic.mtu,59,622,132,12,soft);
    txt(L"v2.7.0",25,674,70,12,dim,1);
    hit(Guide,98,655,101,36,L"Kullanım kılavuzu");
    txt(L"Kılavuz",102,673,65,13,mix(soft,ink,hv(Guide)),1,2);glyph(L"\uE8A7",181,674,12,dim);
    hit(Minimize,944,0,48,40,L"Simge durumuna küçült");
    hit(Close,992,0,48,40,L"Kapat");
    {float t=hv(Minimize);if(t>.01f)box(944,0,48,40,0,0x222222,0,(int)(255*t));}
    {float t=hv(Close);if(t>.01f)box(992,0,48,40,0,0xc42b36,0,(int)(255*t));}
    stroke(963,20,973,20,soft,1.3f);stroke(1011,15,1021,25,ink,1.25f);stroke(1021,15,1011,25,ink,1.25f);
 }
 void heading(){
    txt(titles[d.page-Home],left,56,383,26,ink,1);
    if(d.page==Home){
       hit(Refresh,802,39,121,36,L"Durumu yenile",!d.busy());
       float t=hv(Refresh);
       box(802,39,121,36,18,mix(button,hover,t));edge(802,39,121,36,18,16+(int)(18*t));
       glyph(L"\uE72C",826,57,14,d.busy()?faint:mix(soft,ink,t));txt(L"Yenile",845,56,70,14,d.busy()?faint:mix(soft,ink,t),1);
    }
 }

 float worldScale()const{Matrix m;g.GetTransform(&m);REAL e[6];m.GetElements(e);return e[0]>0?e[0]:1.f;}
 static void smoke(Graphics& hg,float cx,float cy,float rx,float ry,int alpha){
    GraphicsPath e;e.AddEllipse(cx-rx,cy-ry,2*rx,2*ry);
    PathGradientBrush b(&e);b.SetCenterColor(Color((BYTE)alpha,255,255,255));
    Color edgeColor(0,255,255,255);int n=1;b.SetSurroundColors(&edgeColor,&n);
    hg.FillPath(&b,&e);
 }
 static void heroBackground(Graphics& hg,GraphicsPath& p,bool on,C top,C bottom){
    auto save=hg.Save();hg.SetClip(&p);
    LinearGradientBrush grad(Point(244,99),Point(244,316),col(top),col(bottom));
    hg.FillPath(&grad,&p);
    // Soft smoke behind the power button, brighter while the service runs.
    smoke(hg,900,150,230,150,on?34:18);
    smoke(hg,780,290,160,70,on?16:8);
    smoke(hg,990,250,120,110,on?20:10);
    for(int i=0;i<5;i++){
       float r=78.f+i*26.f;
       Pen ring(Color((BYTE)((on?30:16)-i*(on?5:3)),255,255,255),1.f);
       hg.DrawEllipse(&ring,881-r,194-r,2*r,2*r);
    }
    // Faint glass columns, a nod to the frosted tubes of the reference.
    for(int i=0;i<4;i++){
       float x=968.f+i*14.f;
       LinearGradientBrush col1(PointF(x,99),PointF(x+8,99),Color(0,255,255,255),Color(14,255,255,255));
       hg.FillRectangle(&col1,x,99.f,8.f,217.f);
    }
    hg.Restore(save);
 }
 void sphere(float cx,float cy,float r,C hi,C lo){
    GraphicsPath e;e.AddEllipse(cx-r,cy-r,2*r,2*r);
    PathGradientBrush b(&e);b.SetCenterPoint(PointF(cx-r*.35f,cy-r*.45f));
    b.SetCenterColor(col(hi));Color s=col(lo);int n=1;b.SetSurroundColors(&s,&n);
    g.FillPath(&b,&e);
    Pen rim(Color(40,255,255,255),1.f);g.DrawEllipse(&rim,cx-r+.5f,cy-r+.5f,2*r-1,2*r-1);
 }
 void hero(){
    bool on=d.s.running&&!d.s.error,busy=d.busy();
    C c=d.s.error?red:busy?fair:on?good:dim;
    GraphicsPath p;rectPath(p,244.5f,99.5f,763,216,24);
    float s=worldScale();
    if(!heroCache.bmp||heroCache.on!=on||heroCache.black!=d.black||std::fabs(heroCache.scale-s)>.001f){
       heroCache.reset();
       int bw=(int)std::ceil(764*s),bh=(int)std::ceil(217*s);
       heroCache.bmp=new Bitmap(bw,bh,PixelFormat32bppPARGB);
       heroCache.on=on;heroCache.black=d.black;heroCache.scale=s;
       if(heroCache.bmp&&heroCache.bmp->GetLastStatus()==Ok){
          Graphics hg(heroCache.bmp);
          hg.SetSmoothingMode(SmoothingModeAntiAlias);hg.Clear(Color(0,0,0,0));
          hg.ScaleTransform(s,s);hg.TranslateTransform(-244.f,-99.f);
          heroBackground(hg,p,on,mix(cardTop,0xffffff,.03f),cardBottom);
       }else heroCache.reset();
    }
    if(heroCache.bmp){
       auto mode=g.GetInterpolationMode();auto offset=g.GetPixelOffsetMode();
       g.SetInterpolationMode(InterpolationModeNearestNeighbor);g.SetPixelOffsetMode(PixelOffsetModeHalf);
       g.DrawImage(heroCache.bmp,RectF(244.f,99.f,764.f,217.f));
       g.SetInterpolationMode(mode);g.SetPixelOffsetMode(offset);
    }else heroBackground(g,p,on,cardTop,cardBottom);
    edge(244,99,764,217,24,22);sheen(268,100,716,52);
    // Power button: a lit silver sphere when on, a dark glass sphere when off.
    hit(Power,800,114,162,189,on?L"Hizmeti kapat":L"Hizmeti aç",d.ready());
    float glow=anim.get(KeyGlow,on?1.f:0.f);
    float r=anim.get(KeyPower,d.down==Power?47.f:hot(Power)&&d.ready()?55.f:52.f);
    if(glow>.01f)for(int i=6;i>0;i--)circleF(881,194,r+3.f*i,0xffffff,(int)(5*glow));
    if(!d.ready())sphere(881,194,r,0x2e2e2e,0x161616);
    else sphere(881,194,r,mix(0x3a3a3a,0xfbfbfb,glow),mix(0x1a1a1a,0xa6a6a6,glow));
    C icon=!d.ready()?faint:mix(ink,0x111111,glow);
    Pen sw(col(icon),4.f);
    sw.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
    g.DrawArc(&sw,861,176,40,40,-54.f,288.f);g.DrawLine(&sw,881,171,881,194);
    if(busy){
       anim.spinning=true;
       float a=std::fmod(clock()*240.f,360.f);
       Pen arc(Color(220,255,255,255),2.5f);arc.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
       g.DrawArc(&arc,881-r-9,194-r-9,2*(r+9),2*(r+9),a,90.f);
       Pen tail(Color(70,255,255,255),2.5f);tail.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
       g.DrawArc(&tail,881-r-9,194-r-9,2*(r+9),2*(r+9),a-70.f,70.f);
    }
    txt(busy?L"Bekle…":d.s.error?L"Hizmet hatası":on?L"Kapat":L"Aç",800,284,162,14,ink,1,1);
    dot(281,136,c);
    txt(L"BAĞLANTI DURUMU",298,135,198,12,soft,2);
    // The status line slides up and fades in whenever it changes.
    wstring status=d.s.error?L"Hizmet hazır değil":d.pending.act==ctl::Act::Find?L"Profil deneniyor…":busy?L"Uygulanıyor…":on?L"Hizmet açık":L"Hizmet kapalı";
    int sid=d.s.error?1:d.pending.act==ctl::Act::Find?2:busy?3:on?4:5;
    if(anim.status!=sid){if(anim.status>=0)anim.from(KeyStatus,0);anim.status=sid;}
    float st=anim.get(KeyStatus,1.f);
    txt(status,273,180+(int)std::lround((1-st)*10),490,36,ink,1,0,nullptr,(int)(255*st));
    wstring desc=on?L"Seçili uygulama ve sitelere profil uygulanıyor.":L"Başlatmak için güç düğmesine bas.";
    if(d.s.error)desc=ctl::errorText(d.s.error);
    if(busy)desc=L"İşlem tamamlanana kadar bekle.";
    {
       int w=std::min(500,measure(desc,13)+38);
       box(274,208,w,27,13,0x262626,0,170);edge(274,208,(float)w,27,13,24);
       circle(289,221,3,c);
       txt(desc,299,221,w-34,13,soft);
    }
    hit(ShowProfile,275,252,361,40,L"Profili ve DNS ayarını düzenle");
    {
       float t=hv(ShowProfile);
       box(275,252,361,40,20,mix(0x1d1d1d,0x2a2a2a,t),0,230);edge(275,252,361,40,20,22+(int)(20*t));
    }
    navIcon(Profiles,298,272,ink);
    txt(ctl::methods[cfg.method],319,271,128,14,ink,1);
    stroke(452,262,452,281,0x3a3a3a);
    txt(L"DNS   "+wstring(ctl::dnsNames[cfg.dns]),470,271,133,14,soft,1);chevron(615,272,ink);
 }
 void appRow(bool dc,int y,bool full){
    int x=268;bool checked=dc?cfg.discord():cfg.roblox();
    bool ena=d.ready()&&(!dc||!ctl::legacy);
    appMark(x+20,y,dc);
    txt(dc?L"Discord":L"Roblox",x+56,y-11,full?520:174,16,ink,1);
    wstring sub=dc?(full?L"Masaüstü, PTB, Canary, tarayıcı, API, medya ve güncellemeler":L"Web, masaüstü ve PTB"):
       (full?L"Web sitesi, başlatıcı, sürüm denetimi ve indirme adresleri":L"Web ve başlatıcı");
    txt(sub,x+56,y+12,full?562:206,13,soft);
    toggle(dc?Discord:Roblox,full?936:546,y,checked,ena,dc?L"Discord":L"Roblox",full?720:330);
 }
 // Thin bar sparkline in the style of the reference cards; new bars grow in.
 void graph(int x,int y,int w,int h){
    unsigned hi=1;
    for(auto v:d.values)hi=std::max(hi,v);
    float step=(float)w/diag::total,bw=std::max(3.f,step*.42f);
    for(unsigned i=0;i<diag::total;i++){
       bool measured=i<d.sample.sent;
       float target=measured?(d.values[i]?5.f+(h-5)*(float)d.values[i]/(float)hi:(float)h):3.f;
       float v=anim.get(KeyBar+(int)i,target);
       C c=!measured?0x2a2a2a:!d.values[i]?red:Data::grade(d.values[i]-1)==0?0xf2f2f2:gradeColor(Data::grade(d.values[i]-1));
       float bx=x+step*i+(step-bw)/2;
       GraphicsPath p;rectPath(p,bx,y+h-v,bw,v,bw/2);
       SolidBrush b(col(c,measured&&i+1!=d.sample.sent?215:255));g.FillPath(&b,&p);
    }
 }
 void home(){
    hero();
    panel(244,343,372,245);
    txt(L"Uygulamalar",268,376,222,19,ink,1);link(More,514,377,80,L"Düzenle");
    appRow(true,435,false);stroke(268,470,591,470,line);appRow(false,507,false);
    stroke(268,539,591,539,line);
    link(GoLinks,269,562,321,L"+   Uygulama veya site ekle");
    panel(635,343,373,245);
    txt(L"Ağ kalitesi",659,376,170,19,ink,1);
    btn(Probe,865,377,119,d.pinging?L"Durdur":d.sample.sent?L"Yeniden ölç":L"Ping ölç",d.standby(),false,34);
    if(!d.sample.sent&&!d.pinging&&!d.sample.failed){
       circle(821,458,33,0x202020);circle(821,458,32,0xffffff,26,1);
       navIcon(Tests,821,458,ink);
       txt(L"Gecikme ve paket kaybı",654,515,336,16,ink,1,1);
       txt(d.pingTitle(),654,543,336,14,soft,0,1);
    }else{
       int q=d.quality();
       txt(L"Ort. gecikme",659,424,110,13,soft);txt(L"Jitter",774,424,90,13,soft);txt(L"Kayıp",880,424,100,13,soft);
       txt(d.latency(),658,459,112,25,ink,1);txt(d.jitterText(),773,459,104,25,ink,1);
       txt(d.loss(),879,459,104,25,d.sample.sent>d.sample.received?flame:ink,1);
       graph(660,492,325,34);
       if(q>=0&&!d.pinging){
          wstring tag=wstring(Data::gradeName(q));int w=measure(tag,12,1)+30;
          box(659,544,w,22,11,gradeColor(q),0,30);circle(671,555,3,gradeColor(q));txt(tag,679,555,w-22,12,gradeColor(q),1);
          txt(d.pingTitle(),659+w+10,555,325-w-10,12,dim);
       }else txt(d.pingTitle(),659,555,325,13,dim);
       txt(d.spreadText(),659,573,325,12,faint);
    }
    panel(244,607,764,72);
    tileIcon(267,643,L"\uE950",soft);txt(L"Hizmet belleği",318,632,145,13,soft);
    txt(desk::memory(d.s.ramKiB),318,654,148,16,ink,1);
    stroke(473,625,473,661,line);
    txt(L"Windows ile başlat",499,642,158,15,ink,1);
    toggle(Startup,662,642,d.s.automatic,d.ready(),L"Windows ile başlat",216);
    stroke(735,625,735,661,line);
    hit(ShowTest,752,615,242,57,L"Bağlantı testlerini aç");
    tileIcon(759,643,L"\uE9D9",d.tested?(d.successes()==net::count?good:flame):soft);
    txt(L"Bağlantı testi",811,632,160,13,soft);txt(d.score(),811,654,155,15,mix(soft,ink,std::max(.6f,hv(ShowTest))),1);chevron(977,643,mix(dim,ink,hv(ShowTest)));
 }
 void apps(){
    txt(L"EXE veya kısayol sürükle ya da dosya seç.",244,93,400,14,soft);
    btn(GoLinks,654,81,151,L"Eklenenler  ·  "+to_wstring(d.extraApps.size()),!d.busy());
    btn(AddApp,815,81,193,L"+   Uygulama ekle",d.ready()&&!ctl::legacy&&d.extraApps.size()<5,true);
    panel(244,126,764,245);
    appRow(true,177,true);stroke(266,217,983,217,line);appRow(false,257,true);
    stroke(266,297,983,297,line);
    if(d.extraApps.empty())txt(ctl::legacy?L"Eklemek için güncel MSI paketini kur.":L"Oyun ve ses trafiği doğrudan gider.",268,333,485,14,soft);
    else{
       txt(L"Özel uygulamalar",268,333,161,14,soft,1);
       for(int i=0;i<(int)d.extraApps.size()&&i<5;i++)fileIcon(i,424+i*44,318);
    }
    if(!ctl::legacy)btn(Domains,790,333,192,d.domainView?L"Özel listeye dön":L"Alan adlarını göster");
    panel(244,390,764,289);
    if(d.domainView||ctl::legacy){
       txt(L"Yerleşik alan adları",268,424,408,19,ink,1);
       txt(L"Discord  ·  9 alan adı",268,466,350,14,cfg.discord()?ink:dim,1);
       txt(L"discord.com   •   discord.gg   •   discord.media",268,497,414,14,soft);
       txt(L"discordapp.com   •   discordapp.net   •   discordcdn.com",268,523,430,14,soft);
       txt(L"discord-activities.com   •   discordsays.com",268,549,429,14,soft);
       txt(L"discord-attachments-uploads-prd.storage.googleapis.com",268,575,428,13,soft);
       stroke(701,461,701,586,line);
       txt(ctl::legacy?L"Roblox  ·  1 alan adı":L"Roblox  ·  3 alan adı",729,466,250,14,cfg.roblox()?ink:dim,1);
       txt(L"roblox.com",729,497,250,14,soft);
       if(!ctl::legacy){txt(L"rbxcdn.com",729,523,250,14,soft);txt(L"rbxinfra.net",729,549,250,14,soft);}
       txt(ctl::legacy?L"Tek başına Roblox ve özel liste için LovellDPI kurulumu gerekir.":L"Bir grubu kapatmak, yalnızca bu gruptaki yerleşik alan adlarını çıkarır.",268,635,702,14,dim);
    }else{
       txt(L"Ek alan adları",268,422,354,19,ink,1);
       txt(L"Her satıra bir alan adı veya URL yaz. Yeni adres kaydedilince panel yeniden açılır.",268,452,694,14,soft);
       box(260,470,731,105,14,field);edge(260,470,731,105,14,26);
       txt(L"Ek adresler iki gruptan bağımsız çalışır.",268,626,400,14,soft);
       btn(ClearSites,720,626,102,L"Temizle",d.ready());
       btn(SaveSites,835,626,148,L"Listeyi kaydet",d.ready(),true);
    }
 }

 void myLinks(){
    bool ready=d.ready()&&!ctl::legacy;
    txt(ctl::legacy?L"Eklemek için güncel MSI paketini kur.":d.s.error?ctl::errorText(d.s.error):L"Eklediğin kurallar seçili bağlantı profilini kullanır.",244,93,753,15,ctl::legacy||d.s.error?flame:soft);
    for(int side=0;side<2;side++){
       int x=side?635:244;
       const auto& rows=side?d.extraSites:d.extraApps;
       panel(x,126,373,551);
       tileIcon(x+22,167,side?L"\uE774":L"\uE74C",ink);
       txt(side?L"Siteler":L"Uygulamalar",x+75,166,195,19,ink,1);
       {wstring n=to_wstring(rows.size())+L" / 5";box(x+290,155,59,23,11,0x262626);edge((float)x+290,155,59,23,11,22);txt(n,x+290,166,59,12,soft,1,1);}
       if(!side){
          txt(L"EXE veya kısayol seç ya da buraya bırak.",x+24,220,322,14,soft);
          btn(AddApp,x+23,269,327,L"+   Uygulama ekle",ready&&rows.size()<5,true,40);
       }else{
          box(x+23,201,327,39,19,field);edge((float)x+23,201,327,39,19,28);
          glyph(L"\uE71B",x+42,221,16,soft);
          btn(SaveUrl,x+23,269,327,L"+   Site ekle",ready&&rows.size()<5,true,40);
       }
       if(rows.empty()){
          circle(x+186,399,37,0x1d1d1d);circle(x+186,399,37,0xffffff,22,1);
          glyph(side?L"\uE774":L"\uE8B7",x+186,399,29,dim);
          txt(side?L"Henüz site yok":L"Henüz uygulama yok",x+16,460,341,16,ink,1,1);
          txt(side?L"example.org veya tam adres yaz.":L"Seçtiğin dosyalar burada görünür.",x+13,487,347,14,dim,0,1);
       }
       for(int i=0;i<(int)rows.size()&&i<5;i++){
          int y=330+i*54;wstring name;
          if(side)desk::siteHost(rows[i],name);else name=desk::fileName(rows[i]);
          if(side){
             hit(SiteOpen0+i,x+18,y-22,249,44,L"Siteyi aç   "+name);
             txt(name+L"  ↗",x+23,y-10,244,14,mix(ink,0xffffff,hv(SiteOpen0+i)),1);
          }else{
             fileIcon(i,x+23,y-15);
             txt(name,x+64,y-10,204,14,ink,1);
          }
          txt(rows[i],x+(side?23:64),y+11,side?243:204,12,dim);
          btn((side?SiteRemove0:AppRemove0)+i,x+279,y,71,L"Kaldır",ready,false,30);
          if(i+1<(int)rows.size())stroke(x+23,y+27,x+349,y+27,line);
       }
       stroke(x+23,587,x+349,587,line);
       txt(side?L"Alan adı ve alt alanları kapsanır.":L"Yalnızca TLS bağlantıları (TCP 443).",x+23,613,332,14,soft);
       txt(side?L"Kaydettikten sonra panel yeniden açılır.":L"Yardımcı EXE dosyalarını ayrıca ekle.",x+23,638,332,14,soft);
    }
 }
 void profiles(){
    txt(L"Otomatik test kanalı",244,94,220,14,soft,1);
    if(cfg.discord()){
       for(int i=0;i<3;i++)choice(Channel+i,594+i*140,88,134,i==0?L"Discord + PTB":i==1?L"Discord":L"PTB",d.channel==i,d.ready());
    }else txt(cfg.roblox()?L"Yalnız Roblox":L"Özel kurallar için elle seçim",573,93,430,14,soft,1,2);
    panel(244,122,423,335);
    txt(L"Bağlantı profili",266,156,203,18,ink,1);
    btn(Find,484,157,161,d.pending.act==ctl::Act::Find?L"Ölçülüyor…":L"En hızlıyı bul",d.ready(),true,36);
    // Eight compact rows fit between the header (y 175) and the panel edge (y 457).
    for(int i=0;i<ctl::methodCount;i++){
       int y=209+i*32;bool sel=cfg.method==i,on=d.ready()&&!sel&&i<ctl::methodLimit();
       hit(M0+i,259,y-15,393,30,wstring(ctl::methods[i])+L", "+ctl::args[i],on);
       float t=hv(M0+i);
       if(sel){box(259,y-15,393,30,15,0x262626);edge(259,(float)y-15,393,30,15,30);}
       else if(t>.01f)box(259,y-15,393,30,15,0x1c1c1c,0,(int)(255*t));
       circle(281,y,7,sel?ink:faint,255,1.5f);if(sel)circle(281,y,3,ink);
       txt(ctl::methods[i],303,y-1,150,14,sel?ink:i<ctl::methodLimit()?mix(soft,ink,t):faint,1);
       if(i==d.findMethod&&d.findMs)txt(L"en hızlı  ·  "+to_wstring(d.findMs)+L" ms",452,y,186,13,good,1,2);
       else txt(ctl::hints[i],452,y,186,13,sel?ink:dim,0,2,L"Consolas");
    }
    panel(685,122,323,335);
    txt(L"Hızlı geçiş",707,156,264,18,ink,1);
    txt(L"Profilini kaydet veya geri yükle.",707,187,287,14,soft);
    for(int i=0;i<3;i++){
       int y=240+i*76;
       ctl::Config c;bool has=ctl::deserialize(d.slots[i],c);
       txt(presets[i],708,y-11,103,15,ink,1);
       txt(has?ctl::methods[c.method]:L"Boş",708,y+11,106,13,has?soft:dim);
       btn(Load0+i,817,y,84,L"Uygula",has&&d.ready()&&c!=cfg,false,33);
       btn(Save0+i,909,y,79,L"Kaydet",d.ready(),false,33);
       if(i<2)stroke(707,y+37,985,y+37,line);
    }
    panel(244,475,764,204);
    txt(L"DNS tercihi",267,511,259,18,ink,1);
    for(int i=0;i<3;i++)choice(D0+i,596+i*131,511,123,ctl::dnsNames[i],cfg.dns==i,d.ready()&&(!ctl::legacy||i!=2));
    txt(cfg.dns==0?L"Windows çözümleyicisi kullanılır.":cfg.dns==1?L"Yandex DNS    ·    77.88.8.8":L"Quad9 DNS    ·    9.9.9.10",268,563,700,16,ink,1);
    txt(L"Seçim yalnızca listedeki alanları etkiler. Ağ kartının DNS ayarı korunur.",268,591,714,14,soft);
    stroke(268,616,984,616,line);
    txt(L"Profil değiştiğinde çalışan hizmet kısa süreliğine yeniden başlar.",268,645,698,14,dim);
 }
 void tests(){
    if(d.tested)btn(FilterFailed,476,71,166,d.failedOnly?L"Tümünü göster":L"Sorunlar  ("+to_wstring(net::count-d.successes())+L")",!d.testing,d.failedOnly);
    btn(Copy,654,71,154,L"Raporu kopyala",!d.busy());
    btn(Test,823,71,185,d.testing?L"Test sürüyor…":d.tested?L"Yeniden test et":L"Testi başlat",d.standby(),true);
    panel(244,110,764,383);
    txt(L"Hedef",267,138,141,13,dim,1);txt(L"Sunucu",476,138,269,13,dim,1);
    txt(L"Durum",761,138,132,13,dim,1);txt(L"Süre",907,138,77,13,dim,1,2);
    stroke(267,160,985,160,line);
    int row=0;
    for(unsigned i=0;i<net::count;i++){
       if(d.tested&&d.failedOnly&&d.tests[i].ok)continue;
       int y=178+row++*32;
       auto r=d.tests[i];auto& l=net::links[i];
       dot(274,y,d.tested?(r.ok?good:red):faint);
       txt(l.title,292,y-1,178,14,ink,1);
       txt(l.host,476,y-1,270,14,soft);
       txt(d.testing?L"Ölçülüyor…":d.tested?desk::result(r):L"Bekliyor",761,y-1,140,14,d.testing?fair:d.tested?(r.ok?good:red):dim);
       txt(d.tested?to_wstring(r.ms)+L" ms":L"—",900,y-1,84,14,d.tested&&r.ok?(r.ms<=250?ink:gradeColor(r.ms<=700?1:2)):dim,1,2);
    }
    if(!row)txt(L"Tüm hedefler yanıt verdi.",269,306,710,17,good,1,1);
    panel(244,510,764,169);
    txt(L"Ping ve paket kaybı",267,543,275,18,ink,1);
    for(int i=0;i<4;i++)choice(Target+i,445+i*98,544,92,pingNames[i],d.target==i,!d.pinging&&!d.busy());
    btn(Probe,845,544,139,d.pinging?L"Durdur":L"Ölçümü başlat",d.standby(),true);
    int q=d.quality();
    txt(L"Ortalama",268,582,100,13,soft);txt(L"Jitter",372,582,90,13,soft);txt(L"Kayıp",466,582,80,13,soft);
    txt(d.latency(),268,610,100,22,q<0?ink:q==0?ink:gradeColor(q),1);txt(d.jitterText(),372,610,92,22,ink,1);txt(d.loss(),466,610,84,22,ink,1);
    graph(560,582,424,38);
    wstring foot=d.pingTitle();
    if(q>=0&&!d.pinging)foot+=L"  ·  "+wstring(Data::gradeName(q))+L"  ·  "+d.spreadText();
    txt(foot+L"    ·    ICMP, oyun içi kaybı birebir göstermez.",267,650,715,13,dim);
 }
 void services(){
    txt(L"LovellDPI kendi hizmetini yönetir. Diğer yöntemler kuruluysa burada görünür.",244,93,754,15,soft);
    panel(244,122,764,105);
    tileIcon(267,173,L"\uE950",d.s.running&&!d.s.error?good:soft);
    txt(ctl::legacy?L"GoodbyeDPI  ·  Uyumluluk modu":L"LovellDPI  ·  GoodbyeDPI motoru",323,157,379,16,ink,1);
    txt(d.s.error?L"Hizmet yapılandırması doğrulanamadı.":wstring(d.s.running?L"Çalışıyor":L"Kapalı")+L"   ·   PID "+to_wstring(d.s.pid)+L"   ·   "+desk::memory(d.s.ramKiB),323,188,350,14,soft);
    btn(Restart,697,174,162,L"Yeniden başlat",d.ready()&&d.s.running);
    btn(Power,870,174,113,d.s.running?L"Kapat":L"Aç",d.ready(),!d.s.running);
    panel(244,244,764,435);
    txt(L"SplitWire-Turkey",267,280,252,19,ink,1);
    btn(Web,690,281,117,L"GitHub");
    btn(Split,818,281,165,d.sw.empty()?L"Sürümleri gör":L"SplitWire’ı aç");
    stroke(267,313,983,313,line);
    for(int i=0;i<8;i++){
       int y=336+i*39;
       int state=i==7?d.tun:d.others[i];
       C c=state==2?good:state<0?red:state==1||state==3?fair:dim;
       txt(i==7?L"TUN":ctl::otherLabels[i],267,y-1,228,14,ink,1);
       txt(i==7?L"SplitWire-Turkey TUN":ctl::otherNames[i],500,y-1,230,13,dim);
       dot(746,y,c);txt(ctl::legacy&&i==5?L"Yukarıda":state==0?L"Kurulu değil":state==2?L"Çalışıyor":state==1?L"Durdu":state==3?L"Beklemede":L"Bilinmiyor",761,y-1,127,14,c);
       if((!ctl::legacy||i!=5)&&(state==1||state==2))btn(i==7?Tun:Ext0+i,899,y,86,state==1?L"Başlat":L"Durdur",d.ready(),false,30);
    }
    txt(L"GoodbyeDPI ve eski anahtar durdurulunca otomatik başlangıçları kapatılır.",268,649,715,13,soft);
 }
 void settings(){
    panel(244,104,764,320);
    const wchar_t* labels[]={L"Siyah tema",L"Windows ile başlat",L"Sistem tepsisine küçült",L"Panel açılırken bağlantıyı test et"};
    const wchar_t* desc[]={L"Kapattığında arayüz antrasit renge geçer.",L"Hizmet bilgisayar açıldığında çalışır. Arayüz kapalı kalır.",L"Kapat düğmesi paneli gizler. Tamamen kapatmak için tepsi menüsünü kullan.",L"Discord ve Roblox bağlantılarını oturum açmadan denetler."};
    bool values[]={d.black,d.s.automatic,d.tray,d.autoTest};int ids[]={Theme,Startup,Tray,AutoTest};
    for(int i=0;i<4;i++){
       int y=146+i*79;
       txt(labels[i],269,y-12,606,16,ink,1);txt(desc[i],269,y+13,627,14,soft);
       toggle(ids[i],937,y,values[i],ids[i]==Startup?d.ready():!d.busy(),labels[i],714);
       if(i<3)stroke(268,y+38,984,y+38,line);
    }
    panel(244,443,764,236);
    txt(L"Bakım ve onarım",268,479,373,18,ink,1);
    txt(L"Panel   "+desk::memory(d.guiRam)+L"     /     Hizmet   "+desk::memory(d.s.ramKiB),625,480,358,14,soft,0,2);
    txt(L"Paket dosyalarının bütünlüğünü kontrol et veya hizmet profilini ilk ayarlara döndür.",268,517,703,14,soft);
    btn(Integrity,268,565,206,L"Dosyaları doğrula",!d.busy());
    btn(Restore,486,565,224,L"Profili sıfırla",d.ready());
    btn(Reset,722,565,260,L"Panel tercihlerini sıfırla",!d.busy());
    stroke(267,605,984,605,line);
    txt(L"LovellDPI  2.7.0    •    GoodbyeDPI 0.2.3rc3+    •    WinDivert 2.2",268,639,510,14,soft);
    link(Help,838,639,145,L"Sürüm bilgisi");
 }
 void journal(){
    txt(L"Yalnızca bu oturumun son işlemleri tutulur. Panel kapanınca geçmiş silinir.",244,94,757,15,soft);
    panel(244,124,764,555);
    txt(L"Son işlemler",267,163,280,19,ink,1);
    btn(ClearLog,731,164,110,L"Temizle",!d.log.empty());btn(CopyLog,852,164,132,L"Kopyala",!d.log.empty());
    stroke(268,195,984,195,line);
    if(d.log.empty())txt(L"Henüz işlem yok.",268,236,700,15,dim);
    int i=0;
    for(const auto& entry:d.log){
       if(i==12)break;int y=223+i*38;
       txt(entry.substr(0,8),268,y,95,14,dim,0,0,L"Consolas");dot(359,y,i?faint:ink);
       txt(entry.substr(12),382,y,602,14,i?soft:ink);++i;
    }
 }
public:
 Paint(Graphics& graphics,Data& data):g(graphics),d(data),cfg(data.s.cfg){
    bg=d.black?0x050505:0x141518;
    sidebar=d.black?0x090909:0x18191c;
    surface=d.black?0x121212:0x202125;
    cardTop=d.black?0x1a1a1a:0x28292e;
    cardBottom=d.black?0x0f0f0f:0x1e1f23;
 }
 void draw(){
    g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    anim.spinning=false;
    d.btn={};chrome();
    // Page transition: the content area rises a few pixels and fades in.
    float pt=anim.get(KeyPage,1.f);
    auto state=g.Save();
    g.TranslateTransform(0,std::round((1-pt)*18.f));
    heading();
    switch(d.page){
     case Home:home();break;case Apps:apps();break;case Profiles:profiles();break;case Tests:tests();break;
     case Settings:settings();break;case Services:services();break;case LinkPage:myLinks();break;case Journal:journal();break;
    }
    g.Restore(state);
    if(pt<.999f){SolidBrush cover(col(bg,(int)((1-pt)*255)));g.FillRectangle(&cover,214,40,W-214,H-40);}
    if(d.focus>=First&&d.focus<Last){
       auto b=d.btn[d.focus-First].r;
       if(b.w>0){GraphicsPath p;rectPath(p,b.x+1.5f,b.y+1.5f,b.w-3.f,b.h-3.f,std::min(b.h,b.w)/2.f-1);Pen pen(Color(200,255,255,255),1.5f);g.DrawPath(&pen,&p);}
    }
    bool shown=!d.message.empty()||d.changing();
    float tt=anim.get(KeyToast,shown?1.f:0.f);
    if(shown){
       bool finding=d.pending.act==ctl::Act::Find;
       wstring message=d.changing()?(finding?d.current:L"Değişiklik uygulanıyor…"):d.message;
       if(d.changing())for(auto& b:d.btn)if(b.r.y>=600&&b.r.x>210)b={};
       int dy=(int)std::lround((1-tt)*24);
       auto ts=g.Save();g.TranslateTransform(0,(float)dy);
       {
          GraphicsPath p;rectPath(p,248.5f,617.5f,755,58,29);
          LinearGradientBrush b(PointF(0,617),PointF(0,676),col(0x222222,(int)(250*tt)),col(0x151515,(int)(250*tt)));g.FillPath(&b,&p);
          Pen pen(Color((BYTE)(36*tt),255,255,255));g.DrawPath(&pen,&p);
       }
       C mc=d.warn?flame:d.changing()?fair:good;
       if(d.changing()){anim.spinning=true;float a=std::fmod(clock()*300.f,360.f);Pen arc(col(mc,(int)(255*tt)),2.f);arc.SetLineCap(LineCapRound,LineCapRound,DashCapRound);g.DrawArc(&arc,266,639,14,14,a,260.f);}
       else {circle(273,646,8,mc,(int)(40*tt));circle(273,646,4,mc,(int)(255*tt));}
       txt(message,291,645,finding?537:691,15,ink,1,0,nullptr,(int)(255*tt));
       g.Restore(ts);
       if(finding)btn(CancelFind,850,646,136,d.cancelling?L"Bekle…":L"İptal et",!d.cancelling);
    }
 }
};
}
