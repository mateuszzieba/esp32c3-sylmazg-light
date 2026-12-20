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
