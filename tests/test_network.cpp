#include "../firmware/network_policy.h"
#include <cassert>
#include <cstdio>
int main(){
  auto x=chooseNetworkOrder(true,true,-62,-41,0,0);assert(x.first==1&&x.second==0);
  x=chooseNetworkOrder(true,true,-35,-70,0,1);assert(x.first==0&&x.second==1);
  x=chooseNetworkOrder(true,true,-35,-70,2,0);assert(x.first==1&&x.second==0);
  x=chooseNetworkOrder(true,true,-87,-45,1,1);assert(x.first==0&&x.second==1);
  x=chooseNetworkOrder(false,true,-127,-45,1,0);assert(x.first==1&&x.second==-1);
  x=chooseNetworkOrder(true,false,-45,-127,2,1);assert(x.first==0&&x.second==-1);
  x=chooseNetworkOrder(true,true,-127,-127,0,1);assert(x.first==1&&x.second==0);
  x=chooseNetworkOrder(false,false,-127,-127,0,1);assert(x.first==-1&&x.second==-1);
  std::puts("Network selection: PASS");
}
