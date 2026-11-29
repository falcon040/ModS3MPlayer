"""Compile the actual platform-independent DSP handlers with minimal UI stubs.
Run from project root with Python 3 and a C++17 compiler (CXX or g++).
This is not a native Win32/GDI+ GUI test.
"""
from pathlib import Path
import os, subprocess, tempfile
root=Path(__file__).resolve().parents[1]
source=(root/'src/main.cpp').read_text(encoding='utf-8-sig')
methods=source[source.index('    int DspSliderValue('):source.index('    void ToggleThemePopup()')]
# The three uses must share the same enable policy: hit, action, drawing.
assert 'const bool enabled=DspButtonEnabled(static_cast<int>(i));' in source
code=r'''
#include "audio_settings.h"
#include "audio_dsp.h"
#include <string>
#include <cassert>
#include <iostream>
using LPARAM=long long;
struct RECT {int left,top,right,bottom;};
RECT MakeRect(int x,int y,int w,int h){return {x,y,x+w,y+h};}
int RectWidth(RECT r){return r.right-r.left;}
int RectHeight(RECT r){return r.bottom-r.top;}
int GET_X_LPARAM(LPARAM p){return int(p&65535);}
int GET_Y_LPARAM(LPARAM p){return int((p>>16)&65535);}
LPARAM Point(int x,int y){return x|(LPARAM(y)<<16);}
bool ContainsPoint(RECT r,LPARAM p,double scale){double x=GET_X_LPARAM(p)/scale,y=GET_Y_LPARAM(p)/scale;return x>=r.left&&x<r.right&&y>=r.top&&y<r.bottom;}
struct Mock {
 struct Layout {std::array<RECT,8> dspButtons{};std::array<RECT,14> dspSliders{};} layout_;
 AudioSettings selectedAudio_{};audio_dsp::Settings dspSettings_{};
 bool audioConfigPending_=false;double uiScale_=1.;int applies=0;
 struct Sink {void SetDspSettings(audio_dsp::Settings) {}} audio_;
 void Invalidate(){} void ApplyAudioConfiguration(){++applies;}
'''+methods+r'''
};
int main(){unsigned cases=0;
 for(double scale:{.5,.7,1.}){
  Mock m;m.uiScale_=scale;
  for(int i=0;i<8;++i)m.layout_.dspButtons[i]=MakeRect(i*50,0,40,30);
  m.layout_.dspSliders[11]=MakeRect(100,100,200,6);
  auto hit=[&](int i){return m.DspHit(Point(int((i*50+20)*scale),int(15*scale)));};
  for(int id:{2,3}){assert(!m.DspButtonEnabled(id)&&hit(id)==-1);m.DspButton(id);++cases;}
  assert(m.selectedAudio_.soxrQuality==6&&m.selectedAudio_.soxrPhase==50&&m.applies==0);
  assert(hit(1)==101);m.DspButton(1);assert(m.selectedAudio_.resampler==1);
  for(int id:{2,3}){assert(m.DspButtonEnabled(id)&&hit(id)==100+id);m.DspButton(id);++cases;}
  assert(m.selectedAudio_.soxrQuality==7&&m.selectedAudio_.soxrPhase==25&&m.applies==3);
  m.DspButton(0);m.DspButton(2);m.DspButton(3);assert(m.selectedAudio_.soxrQuality==7&&m.selectedAudio_.soxrPhase==25&&m.applies==4);
  m.DspButton(1);assert(m.selectedAudio_.soxrQuality==7&&m.selectedAudio_.soxrPhase==25);
  m.audioConfigPending_=true;for(int id=0;id<4;++id){assert(hit(id)==-1);m.DspButton(id);++cases;}assert(m.applies==5);
  m.SetDspSlider(11,100);assert(m.dspSettings_.crystal==30);m.SetDspSlider(11,-1);assert(m.dspSettings_.crystal==0);
  for(int i=0;i<=30;++i){m.SetDspSlider(11,i);assert(m.DspSliderValue(11)==i);++cases;}
  m.SetDspFromMouse(11,Point(int(100*scale),int(103*scale)));assert(m.DspSliderValue(11)==0);
  m.SetDspFromMouse(11,Point(int(300*scale),int(103*scale)));assert(m.DspSliderValue(11)==30);cases+=2;
 }
 std::cout<<cases<<" DSP menu handler checks OK (50/70/100% scale)\n";
}
'''
with tempfile.TemporaryDirectory() as d:
    cpp=Path(d)/'test.cpp';cpp.write_text(code);exe=Path(d)/'test'
    subprocess.run([os.environ.get('CXX','g++'),'-std=c++17','-O2','-I'+str(root/'src'),str(cpp),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
