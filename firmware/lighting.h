#pragma once
#include <stdint.h>
struct Levels { uint8_t a,b; };
struct Settings { bool on; uint8_t mode,brightness,speed; };
static constexpr uint8_t MODE_COUNT=11;
inline uint8_t triangle(uint32_t t,uint32_t period) {
  uint32_t p=t%period, half=period/2;
  return (uint8_t)(p<half ? p*100/half : (period-p)*100/(period-half));
}
inline Levels pattern(Settings s,uint32_t elapsed) {
  if(!s.on) return {0,0};
  uint32_t t=(uint32_t)((uint64_t)elapsed*(50+s.speed*2)/150);
  uint8_t m=s.mode;
  if(m==7){ static const uint8_t seq[]={1,2,3,4,5,6,8,0}; m=seq[(t/18000)%8]; t%=18000; }
  uint8_t a=100,b=100;
  switch(m){
    case 1: a=b=triangle(t,6000); break;
    case 2: a=triangle(t,4000); b=triangle(t+2000,4000); break;
    case 3: a=(t/700%4==0||t/700%4==2)?100:0; b=(t/700%4==1||t/700%4==2)?100:0; break;
    case 4: a= t%8000<4000?triangle(t,4000):0; b=t%8000>=4000?triangle(t,4000):0; break;
    case 5: a=b=t%1600<800?100:0; break;
    case 6: {
      // High contrast twinkle: each group actually switches fully OFF.
      static constexpr Levels steps[]={{100,100},{0,100},{100,100},{100,0},
        {0,0},{100,0},{100,100},{0,100},{100,0},{100,100}};
      Levels x=steps[(t/600)%10]; a=x.a;b=x.b;break;
    }
    case 8: a=t%1400<700?100:0; b=100-a; break;
    case 9: a=100; b=0; break;
    case 10: a=0; b=100; break;
    default: break;
  }
  return {(uint8_t)(a*s.brightness/100),(uint8_t)(b*s.brightness/100)};
}
