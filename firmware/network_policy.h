#pragma once
#include <stdint.h>
struct NetworkOrder {int8_t first,second;};
constexpr int RSSI_UNKNOWN=-127;
inline NetworkOrder chooseNetworkOrder(bool a,bool b,int rssiA,int rssiB,uint8_t preference,int lastGood){
  if(!a&&!b)return {-1,-1};
  if(a&&!b)return {0,-1};
  if(b&&!a)return {1,-1};
  if(preference==1)return {0,1};
  if(preference==2)return {1,0};
  if(rssiA>rssiB)return {0,1};
  if(rssiB>rssiA)return {1,0};
  if(lastGood==1)return {1,0};
  return {0,1};
}

// Parse IPv4 in network byte order; reject malformed and non-private host IPs.
inline bool privateIPv4(uint32_t x){
  return (x>>24)==10 || (x>>20)==0xAC1 || (x>>16)==0xC0A8;
}
inline bool parseIPv4(const char* s,uint32_t& result){
  if(!s)return false;
  uint32_t v=0;
  for(int i=0;i<4;i++){
    unsigned n=0,count=0;
    while(*s>='0'&&*s<='9'){n=n*10+unsigned(*s-'0');++s;++count;if(n>255||count>3)return false;}
    if(!count)return false;
    v=(v<<8)|n;
    if(i<3){if(*s!='.')return false;++s;}
    else if(*s)return false;
  }
  result=v;return true;
}
inline bool validStaticIPv4(const char* addr,const char* gateway,const char* mask){
  uint32_t a,g,m;
  if(!parseIPv4(addr,a)||!parseIPv4(gateway,g)||!parseIPv4(mask,m))return false;
  if(!privateIPv4(a)||!privateIPv4(g)||a==g||m==0)return false;
  uint32_t host=~m;
  if(host<3||(host&(host+1))!=0)return false; // contiguous mask, at least two usable hosts
  if((a&m)!=(g&m))return false;
  return (a&host)!=0&&(a&host)!=host&&(g&host)!=0&&(g&host)!=host;
}
