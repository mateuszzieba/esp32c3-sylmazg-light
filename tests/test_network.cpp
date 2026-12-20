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
  uint32_t ip;
  assert(parseIPv4("192.168.100.92",ip)&&ip==0xC0A8645Cu);
  assert(!parseIPv4("192.168.100.999",ip));
  assert(!parseIPv4("192.168.1",ip));
  assert(validStaticIPv4("192.168.100.92","192.168.100.1","255.255.255.0"));
  assert(validStaticIPv4("10.10.1.30","10.10.0.1","255.255.0.0"));
  assert(!validStaticIPv4("192.168.100.1","192.168.100.1","255.255.255.0"));
  assert(!validStaticIPv4("192.168.100.255","192.168.100.1","255.255.255.0"));
  assert(!validStaticIPv4("192.168.100.92","192.168.0.1","255.255.255.0"));
  assert(!validStaticIPv4("192.168.100.92","192.168.100.1","255.0.255.0"));
  std::puts("Network selection and static IPv4 validation: PASS");
}
