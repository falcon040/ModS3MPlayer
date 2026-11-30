"""Compile actual theme geometry, hit testing, color mapping and mouse handlers.
Uses minimal portable Win32/GDI+ stand-ins, not a native GUI test.
"""
from pathlib import Path
import os, subprocess, tempfile
root=Path(__file__).resolve().parents[1]
s=(root/'src/main.cpp').read_text(encoding='utf-8-sig')
def section(a,b): return s[s.index(a):s.index(b,s.index(a))]
enum=section('enum class UiAction','struct UiLayout')
layout=section('struct UiLayout','RectF AsRectF(')
geometry=section('    void Layout(int width, int height) {','        // Clip the resizable HWND')+'    }\n'
hit=section('    UiAction HitTest(LPARAM coordinate) const {','        if (dspPopupOpen_) return UiAction::None;')+'        return UiAction::None;\n    }\n'
methods=section('    Color ThemeColor(','    void SetStatus(')+section('    void ToggleThemePopup()','    void ToggleDspPopup()')
action=section('    void RunAction(UiAction action) {','        if (dspPopupOpen_)')+'    }\n'
down=section('        case WM_RBUTTONDOWN: {','            if (HitTest(l)==UiAction::Config)')+'break;}\n'
up=section('        case WM_RBUTTONUP: {','            if(dspGearRightPressed_)')+'break;}\n'
left=section('            pressed_ = HitTest(l);','            if(dspPopupOpen_&&pressed_==UiAction::None)')
release=section('            const UiAction released = HitTest(l);','        case WM_CANCELMODE:')
draw=section('    void DrawThemePopup(Graphics& g) const {','    void DrawOpacityPopup(')
code=r'''
#include "ui_theme.h"
#include "spectrum_colors.h"
#include <cassert>
#include <iostream>
#include <set>
#include <tuple>
#include <cwchar>
#include <cmath>
using BYTE=unsigned char;using LPARAM=long long;using WPARAM=unsigned;using REAL=float;using HWND=int;
struct Color{BYTE a,r,g,b;Color(int a,int r,int g,int b):a(a),r(r),g(g),b(b){}};
struct RECT{int left,top,right,bottom;};
struct RectF{REAL X,Y,Width,Height;RectF(REAL x,REAL y,REAL w,REAL h):X(x),Y(y),Width(w),Height(h){}REAL GetRight()const{return X+Width;}};
struct GraphicsPath{};void AddRoundedRectangle(GraphicsPath&,RectF,REAL){}
struct SolidBrush{SolidBrush(Color){}};struct Pen{Pen(Color,REAL){}};
constexpr int FontStyleRegular=0,FontStyleBold=1,UnitPixel=0,StringFormatFlagsNoWrap=1,StringAlignmentCenter=1,StringAlignmentFar=2;
struct Font{Font(const wchar_t*,REAL,int,int){}};struct StringFormat{void SetFormatFlags(int){}void SetLineAlignment(int){}void SetAlignment(int){}};
struct Graphics{int fills=0,lines=0;void FillPath(SolidBrush*,GraphicsPath*){++fills;}void DrawPath(Pen*,GraphicsPath*){}void DrawLine(Pen*,REAL,REAL,REAL,REAL){++lines;}};
int paints[5]{};HWND capture=0;void InvalidateRect(HWND h,void*,bool){++paints[h];}
HWND GetCapture(){return capture;}void SetCapture(HWND w){capture=w;}
constexpr int FALSE=0,MK_LBUTTON=1,WM_RBUTTONDOWN=1,WM_RBUTTONUP=2,WM_LBUTTONDOWN=3,WM_LBUTTONUP=4;
'''+enum+layout+r'''
RectF AsRectF(RECT r){return RectF(r.left,r.top,RectWidth(r),RectHeight(r));}
LPARAM Point(int x,int y){return x|(LPARAM(y)<<16);}
bool ContainsPoint(RECT r,LPARAM p,REAL scale){int x=int((p&65535)/scale),y=int(((p>>16)&65535)/scale);return x>=r.left&&x<r.right&&y>=r.top&&y<r.bottom;}
struct Mock {
 UiLayout layout_{};REAL uiScale_=.7f;HWND window=1,audioInfoPopup_=2,instrumentPopupWindow_=3,playlistPopupWindow_=4;
 bool opacityPopupOpen_=false,configPopupOpen_=false,dspPopupOpen_=false,themePopupOpen_=false,themeRightPressed_=false;
 spectrum_colors::Selection spectrumColors_;
 int themeIndex_=1,dspPressed_=-1,dspLastSlider_=-1;UiAction hovered_=UiAction::None,pressed_=UiAction::None;
 int texts=0;
 void DrawGuiText(Graphics&,const wchar_t*,Font&,const RectF&,const StringFormat*,SolidBrush&)const{const_cast<Mock*>(this)->texts++;}
 void ReleaseCapture(){capture=0;themeRightPressed_=false;pressed_=UiAction::None;}
'''+geometry+hit+methods+action+draw+r'''
 int Mouse(int message,WPARAM w,LPARAM l){switch(message){
'''+down+up+r'''
 case WM_LBUTTONDOWN:{if(themeRightPressed_)return 0;
'''+left+r'''
 break;}
 case WM_LBUTTONUP:{if(themeRightPressed_)return 0;
'''+release+r'''
 }return 0;}
};
int main(){
 // Original palette identity over the complete RGB cube (not just samples).
 for(int r=0;r<256;++r)for(int g=0;g<256;++g)for(int b=0;b<256;++b){auto c=ui_theme::Tint(1,{r,g,b});assert(c.r==r&&c.g==g&&c.b==b);}
 std::set<std::tuple<int,int,int>> colors;
 for(int index=1;index<=8;++index){auto c=ui_theme::Tint(index,{68,77,93});assert(colors.emplace(c.r,c.g,c.b).second);}
 int cases=0;
 for(REAL scale:{.5f,.7f,1.f}){
  Mock m;m.uiScale_=scale;m.Layout(800,240);
  auto center=[&](RECT r){return Point(int((r.left+r.right)*.5f*scale),int((r.top+r.bottom)*.5f*scale));};
  auto dots=center(m.layout_.open);auto outside=center(m.layout_.close);auto empty=Point(5,5);
  assert(m.HitTest(dots)==UiAction::Open);m.Mouse(WM_RBUTTONDOWN,0,dots);m.Mouse(WM_RBUTTONUP,0,outside);assert(!m.themePopupOpen_);++cases;
  m.Mouse(WM_RBUTTONDOWN,MK_LBUTTON,dots);m.Mouse(WM_RBUTTONUP,0,dots);assert(!m.themePopupOpen_);++cases;
  for(int index=1;index<=8;++index){
   m.opacityPopupOpen_=true;m.Mouse(WM_RBUTTONDOWN,0,dots);m.Mouse(WM_RBUTTONUP,0,dots);
   assert(m.themePopupOpen_&&!m.opacityPopupOpen_&&!m.configPopupOpen_&&!m.dspPopupOpen_);++cases;
   auto r=m.layout_.themeRows[index-1];auto p=center(r);assert(r.bottom<=m.layout_.themePopup.bottom&&r.right<m.layout_.config.left);
   assert(m.HitTest(p)==static_cast<UiAction>(static_cast<int>(UiAction::Theme1)+index-1));++cases;
   Graphics gfx;m.texts=0;m.DrawThemePopup(gfx);assert(m.texts==9&&gfx.lines==2);++cases;
   auto before=m.themeIndex_;m.Mouse(WM_LBUTTONDOWN,0,p);m.Mouse(WM_LBUTTONUP,0,empty);assert(m.themeIndex_==before&&m.themePopupOpen_);++cases;
   int old[5];for(int i=1;i<5;++i)old[i]=paints[i];
   m.Mouse(WM_LBUTTONDOWN,0,p);m.Mouse(WM_LBUTTONUP,0,p);assert(!m.themePopupOpen_&&m.themeIndex_==index);++cases;
   if(before!=index)for(int i=1;i<5;++i)assert(paints[i]>old[i]);
   auto c=m.ThemeColor(130,68,77,93);assert(c.a==130);++cases;
  }
  m.Mouse(WM_RBUTTONDOWN,0,dots);m.Mouse(WM_RBUTTONUP,0,dots);assert(m.themePopupOpen_);
  m.Mouse(WM_LBUTTONDOWN,0,empty);assert(!m.themePopupOpen_);++cases;
  m.Mouse(WM_RBUTTONDOWN,0,dots);m.Mouse(WM_RBUTTONUP,0,dots);m.Mouse(WM_RBUTTONDOWN,0,dots);m.Mouse(WM_RBUTTONUP,0,dots);assert(!m.themePopupOpen_);++cases;
 }
 std::cout<<cases<<" theme menu / repaint / alpha checks at 50/70/100%; 16,777,216 original RGB identities; 8 distinct palettes OK (portable stubs)\n";
}
'''
with tempfile.TemporaryDirectory() as d:
    cpp=Path(d)/'test.cpp';cpp.write_text(code);exe=Path(d)/'test'
    subprocess.run([os.environ.get('CXX','g++'),'-std=c++17','-O2','-I'+str(root/'src'),str(cpp),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
