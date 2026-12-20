#include "../firmware/output_pwm.h"
#include <cassert>
#include <cstdio>
int main(){
  assert(PWM_HPOINT_A+pwmDuty(100)<PWM_HPOINT_B);
  assert(PWM_HPOINT_B+pwmDuty(100)<PWM_PERIOD);
  assert(pwmDuty(0)==0);
  assert(pwmDuty(100)==510);
  assert(pwmDuty(255)==pwmDuty(100));
  for(unsigned i=1;i<=100;++i)assert(pwmDuty(i)>pwmDuty(i-1));
  for(unsigned a=0;a<=100;++a)for(unsigned b=0;b<=100;++b){
    unsigned countA=0,countB=0;
    for(unsigned t=0;t<PWM_PERIOD;++t){
      bool x=t<PWM_HPOINT_A+pwmDuty(a);
      bool y=t>=PWM_HPOINT_B&&t<PWM_HPOINT_B+pwmDuty(b);
      assert(!(x&&y));
      countA+=x;countB+=y;
    }
    assert(countA==pwmDuty(a)&&countB==pwmDuty(b));
  }
  std::puts("PWM geometry: PASS (all 10201 duty combinations, dead time, independent slots)");
}
