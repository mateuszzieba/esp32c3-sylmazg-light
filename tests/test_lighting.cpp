#include "../firmware/lighting.h"
#include <cassert>
#include <cstdio>
int main(){
  for(int mode=0;mode<MODE_COUNT;mode++)for(int brightness=5;brightness<=100;brightness+=5)for(int speed=1;speed<=100;speed+=9){
    bool active=false;
    for(uint32_t t=0;t<150000;t+=137){
      auto off=pattern({false,(uint8_t)mode,(uint8_t)brightness,(uint8_t)speed},t);
      assert(off.a==0&&off.b==0);
      auto x=pattern({true,(uint8_t)mode,(uint8_t)brightness,(uint8_t)speed},t);
      assert(x.a<=brightness&&x.b<=brightness);
      active=active||x.a||x.b;
      if(mode==0)assert(x.a==brightness&&x.b==brightness);
      if(mode==9)assert(x.a==brightness&&x.b==0);
      if(mode==10)assert(x.a==0&&x.b==brightness);
    }assert(active);
  }
  bool aOff=false,bOff=false,bothOff=false,aOn=false,bOn=false;
  for(uint32_t t=0;t<12000;t+=10){
    auto l=pattern({true,6,100,50},t);
    aOff|=l.a==0&&l.b==100;
    bOff|=l.b==0&&l.a==100;
    bothOff|=l.a==0&&l.b==0;
    aOn|=l.a==100;bOn|=l.b==100;
  }
  assert(aOff&&bOff&&bothOff&&aOn&&bOn);
  std::puts("Pattern logic: PASS (including complete twinkle OFF states)");
}
