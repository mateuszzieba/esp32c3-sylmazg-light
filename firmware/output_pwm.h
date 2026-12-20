#pragma once
#include <stdint.h>

// Both channels use one hardware timer. Disjoint half-period slots ensure
// opposite polarities cannot overlap, even when duties update on different cycles.
constexpr unsigned PWM_HZ=2000;
constexpr unsigned PWM_PERIOD=1024;
constexpr unsigned PWM_HALF=PWM_PERIOD/2;
constexpr unsigned PWM_GUARD=2;
constexpr unsigned PWM_MAX=PWM_HALF-PWM_GUARD;
constexpr unsigned PWM_HPOINT_A=0;
constexpr unsigned PWM_HPOINT_B=PWM_HALF;
inline unsigned pwmDuty(unsigned percent){
  if(percent>100)percent=100;
  return (percent*PWM_MAX+50)/100;
}
