#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <driver/ledc.h>
#include <esp_random.h>
#include <esp_wifi.h>
#include <cstring>
#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include "lighting.h"
#include "output_pwm.h"
#include "network_policy.h"
#include "web_ui.h"

constexpr gpio_num_t A=GPIO_NUM_4, B=GPIO_NUM_5;
constexpr char SERVICE_UUID[]="93d86001-8261-484e-a460-8107f637b9b0";
constexpr char COMMAND_UUID[]="93d86002-8261-484e-a460-8107f637b9b0";
constexpr char BLE_STATUS_UUID[]="93d86003-8261-484e-a460-8107f637b9b0";
constexpr char ADDRESS_UUID[]="93d86004-8261-484e-a460-8107f637b9b0";
constexpr char NETWORK_UUID[]="93d86005-8261-484e-a460-8107f637b9b0";
constexpr char SSID1_UUID[]="93d86006-8261-484e-a460-8107f637b9b0";
constexpr char SSID2_UUID[]="93d86007-8261-484e-a460-8107f637b9b0";
constexpr char IP1_UUID[]="93d86008-8261-484e-a460-8107f637b9b0";
constexpr char IP2_UUID[]="93d86009-8261-484e-a460-8107f637b9b0";
constexpr char IP_MODE_UUID[]="93d8600a-8261-484e-a460-8107f637b9b0";
constexpr uint32_t CONNECT_MS=30000, RETRY_MS=45000, LOST_GRACE_MS=2500, BLE_DELAY_MS=15000;
Settings state={false,0,100,50};
uint32_t stateWord=0,startMs=0,dirtyAt=0;
bool dirty=false;
WebServer web(80);
Preferences prefs;
String ssid[2],pass[2],pin,apName;
String knownIP[2], fixedIP[2], fixedGateway[2], fixedMask[2];
bool staticApplied=false;

const String baseName="sylmazg-light";
enum NetPhase:uint8_t {Idle,Scanning,Connecting};
NetPhase netPhase=Idle;
bool ap=false,manualAP=false,online=false;
bool bleAllowed=true,bleOnly=false,bleStarted=false,cycleFailed=false;
uint8_t wifiPref=0,scanPass=0;
int candidate=-1,lastGood=-1,activeSlot=-1,secondCandidate=-1;
int detectedRSSI[2]={RSSI_UNKNOWN,RSSI_UNKNOWN};
uint32_t wifiAt=0,retryAt=0,apCloseAt=0,resetAt=0,switchAt=0,lostAt=0,onlineAt=0,bootAt=0,infoAt=0;
uint32_t disconnects=0,lastReason=0,lastDropReason=0;
QueueHandle_t commands=nullptr;
bool bleAuth=false;
BLECharacteristic *bleStatus=nullptr,*bleAddress=nullptr,*bleNetwork=nullptr,*bleName1=nullptr,*bleName2=nullptr,*bleIP1=nullptr,*bleIP2=nullptr,*bleIPMode=nullptr;
struct Command {char data[20];};
uint32_t ipWord=0,netWord=0; // atomic snapshots read by BLE callback
void publishNetwork();
void networkTick();
void startBLE();
void printInfo();
void openAP(bool manual);
void dispatch(const char* c);
bool validCommand(const char* c);
String stateCSV(bool auth);
void publishState();

// Hardware PWM: no task timer, no CPU-driven polarity switching.
// Fixed phase slots preserve the previous mean intensity, including modes A/B.
constexpr ledc_mode_t OUTPUT_SPEED=LEDC_LOW_SPEED_MODE;
constexpr ledc_channel_t OUTPUT_CHANNELS[2]={LEDC_CHANNEL_0,LEDC_CHANNEL_1};
void initOutput(){
  ledc_timer_config_t timer{};
  timer.speed_mode=OUTPUT_SPEED;
  timer.duty_resolution=LEDC_TIMER_10_BIT;
  timer.timer_num=LEDC_TIMER_0;
  timer.freq_hz=PWM_HZ;
  timer.clk_cfg=LEDC_AUTO_CLK;
  ESP_ERROR_CHECK(ledc_timer_config(&timer));
  for(unsigned i=0;i<2;++i){
    ledc_channel_config_t channel{};
    channel.gpio_num=i==0?A:B;
    channel.speed_mode=OUTPUT_SPEED;
    channel.channel=OUTPUT_CHANNELS[i];
    channel.intr_type=LEDC_INTR_DISABLE;
    channel.timer_sel=LEDC_TIMER_0;
    channel.duty=0;
    channel.hpoint=i==0?PWM_HPOINT_A:PWM_HPOINT_B;
    ESP_ERROR_CHECK(ledc_channel_config(&channel));
  }
}
void setOutput(Levels l){
  static unsigned previous[2]={0,0};
  const unsigned next[2]={pwmDuty(l.a),pwmDuty(l.b)};
  for(unsigned i=0;i<2;++i){
    if(next[i]==previous[i])continue;
    ESP_ERROR_CHECK(ledc_set_duty(OUTPUT_SPEED,OUTPUT_CHANNELS[i],next[i]));
    ESP_ERROR_CHECK(ledc_update_duty(OUTPUT_SPEED,OUTPUT_CHANNELS[i]));
    previous[i]=next[i];
  }
}
void publishState(){
  uint32_t v=(state.on?1u:0u)|(uint32_t(state.mode)<<8)|(uint32_t(state.brightness)<<16)|(uint32_t(state.speed)<<24);
  __atomic_store_n(&stateWord,v,__ATOMIC_RELAXED);
}
String stateCSV(bool auth){
  uint32_t v=__atomic_load_n(&stateWord,__ATOMIC_RELAXED);
  return String(v&1)+","+String((v>>8)&255)+","+String((v>>16)&255)+","+String(v>>24)+","+(auth?"1":"0");
}
String jsonQuote(const String& s){
  String out="\"";
  for(size_t i=0;i<s.length();i++){
    unsigned char c=s[i];
    if(c=='"'||c=='\\'){out+='\\';out+=(char)c;}
    else if(c<32){char code[7];snprintf(code,sizeof(code),"\\u%04x",c);out+=code;}
    else out+=(char)c;
  }
  out+='"';return out;
}
void publishNetwork(){
  bool connected=WiFi.status()==WL_CONNECTED&&!bleOnly;
  int slot=connected?activeSlot+1:0;
  int signal=connected?constrain(WiFi.RSSI(),-127,0):RSSI_UNKNOWN;
  uint32_t v=uint32_t(wifiPref)|(uint32_t(slot)<<8)|(uint32_t(signal+127)<<16);
  __atomic_store_n(&netWord,v,__ATOMIC_RELAXED);
  __atomic_store_n(&ipWord,connected?(uint32_t)WiFi.localIP():0u,__ATOMIC_RELAXED);
}
String suggestedIP(int slot){return fixedIP[slot].length()?fixedIP[slot]:knownIP[slot];}
const char* ipMode(int slot){return fixedIP[slot].length()?"static":"dhcp";}
const char* ipKey(int slot){return slot==0?"staticIP0":"staticIP1";}
const char* gwKey(int slot){return slot==0?"gateway0":"gateway1";}
const char* maskKey(int slot){return slot==0?"mask0":"mask1";}
const char* knownKey(int slot){return slot==0?"lastIp0":"lastIp1";}
String stateJSON(){
  bool connected=!bleOnly&&WiFi.status()==WL_CONNECTED;
  String result="{\"power\":"+String(state.on?1:0)+",\"mode\":"+String(state.mode)+",\"brightness\":"+String(state.brightness)+",\"speed\":"+String(state.speed);
  result+=",\"wifiPref\":"+String(wifiPref)+",\"active\":"+String(connected?activeSlot+1:0);
  result+=",\"ssid\":"+jsonQuote(connected?WiFi.SSID():String(""));
  result+=",\"wifi1\":"+jsonQuote(ssid[0])+",\"wifi2\":"+jsonQuote(ssid[1]);
  result+=",\"ip\":"+jsonQuote(connected?WiFi.localIP().toString():String(""));
  result+=",\"ip1\":"+jsonQuote(suggestedIP(0))+",\"ip2\":"+jsonQuote(suggestedIP(1));
  result+=",\"ipMode1\":"+jsonQuote(ipMode(0))+",\"ipMode2\":"+jsonQuote(ipMode(1));
  result+=",\"gateway\":"+jsonQuote(connected?WiFi.gatewayIP().toString():String(""));
  result+=",\"mask\":"+jsonQuote(connected?WiFi.subnetMask().toString():String(""));
  result+=",\"mac\":"+jsonQuote(WiFi.macAddress());
  result+=",\"rssi\":"+String(connected?WiFi.RSSI():RSSI_UNKNOWN);
  result+=",\"disconnects\":"+String(disconnects)+",\"lastReason\":"+String(lastDropReason?lastDropReason:__atomic_load_n(&lastReason,__ATOMIC_RELAXED));
  result+=",\"ble\":"+String(bleStarted?1:0)+",\"wifiStatus\":"+jsonQuote(bleOnly?"ble-only":connected?"connected":netPhase==Scanning?"scanning":netPhase==Connecting?"connecting":"waiting");
  result+=",\"device\":\"sylmazg-light\",\"version\":\"2.2.1\"}";return result;
}
bool validCommand(const char* c){
  if(!c||!c[0]||!c[1])return false;
  unsigned n=0;
  for(const char* p=c+1;*p;p++){if(*p<'0'||*p>'9')return false;n=n*10+(*p-'0');if(n>100)return false;}
  switch(c[0]){
    case 'P':return n<=1;case 'M':return n<MODE_COUNT;case 'B':return n>=5;case 'S':return n>=1;case 'N':return n<=2;default:return false;
  }
}
void dispatch(const char* c){
  if(!validCommand(c))return;
  int n=atoi(c+1);
  switch(c[0]){
    case 'P':if(state.on!=(bool)n)startMs=millis();state.on=n;if(!state.on)setOutput({0,0});break;
    case 'M':state.mode=n;startMs=millis();break;
    case 'B':state.brightness=n;break;
    case 'S':state.speed=n;startMs=millis();break;
    case 'N':
      wifiPref=n;prefs.putUChar("wifiPref",wifiPref);publishNetwork();
      if(!bleOnly) switchAt=millis()+500;
      return;
  }
  if(c[0]!='P'){dirty=true;dirtyAt=millis();}
  publishState();
}
class BleCallbacks:public BLEServerCallbacks {
  void onConnect(BLEServer*) override {__atomic_store_n(&bleAuth,false,__ATOMIC_RELAXED);}
  void onDisconnect(BLEServer*) override {__atomic_store_n(&bleAuth,false,__ATOMIC_RELAXED);BLEDevice::startAdvertising();}
};
class CommandCallbacks:public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* c) override {
    auto raw=c->getValue();const char* p=raw.c_str();
    if(p[0]=='K'){__atomic_store_n(&bleAuth,pin.equals(p+1),__ATOMIC_RELAXED);return;}
    if(!__atomic_load_n(&bleAuth,__ATOMIC_RELAXED)||!validCommand(p))return;
    Command request{};strncpy(request.data,p,sizeof(request.data)-1);
    xQueueSend(commands,&request,0);
  }
};
// ESP32 Arduino 3.3.5 NimBLE may not invoke onRead() (issue #12198).
// Keep the readable characteristic values populated from the application loop.
void setBLEValue(BLECharacteristic* c,const String& v,String& previous){
  if(c&&v!=previous){c->setValue((uint8_t*)v.c_str(),v.length());previous=v;}
}
void refreshBLE(){
  if(!bleStarted)return;
  static String cachedStatus,cachedIp,cachedNetwork,cachedName1,cachedName2,cachedIP1,cachedIP2,cachedMode;
  bool auth=__atomic_load_n(&bleAuth,__ATOMIC_RELAXED);
  uint32_t a=__atomic_load_n(&ipWord,__ATOMIC_RELAXED);
  uint32_t n=__atomic_load_n(&netWord,__ATOMIC_RELAXED);
  setBLEValue(bleStatus,stateCSV(auth),cachedStatus);
  setBLEValue(bleAddress,auth?(a?IPAddress(a).toString():String("none")):String("locked"),cachedIp);
  String networkValue=String(n&255)+","+String((n>>8)&255)+","+String(int((n>>16)&255)-127);
  setBLEValue(bleNetwork,auth?networkValue:String("locked"),cachedNetwork);
  setBLEValue(bleName1,auth?(ssid[0].length()?ssid[0]:String("-")):String("locked"),cachedName1);
  setBLEValue(bleName2,auth?(ssid[1].length()?ssid[1]:String("-")):String("locked"),cachedName2);
  String p1=suggestedIP(0),p2=suggestedIP(1);
  setBLEValue(bleIP1,auth?(p1.length()?p1:String("-")):String("locked"),cachedIP1);
  setBLEValue(bleIP2,auth?(p2.length()?p2:String("-")):String("locked"),cachedIP2);
  String modes=String(fixedIP[0].length()?1:0)+","+String(fixedIP[1].length()?1:0);
  setBLEValue(bleIPMode,auth?modes:String("locked"),cachedMode);
}
void startBLE(){
  if(bleStarted||!commands||!bleAllowed)return;
  Serial.println("Uruchamianie Bluetooth LE...");
  BLEDevice::init(apName.c_str());BLEDevice::setMTU(185);
  BLEServer* server=BLEDevice::createServer();server->setCallbacks(new BleCallbacks());
  BLEService* service=server->createService(BLEUUID(String(SERVICE_UUID)),24);
  auto control=service->createCharacteristic(COMMAND_UUID,BLECharacteristic::PROPERTY_WRITE);
  bleStatus=service->createCharacteristic(BLE_STATUS_UUID,BLECharacteristic::PROPERTY_READ);
  bleAddress=service->createCharacteristic(ADDRESS_UUID,BLECharacteristic::PROPERTY_READ);
  bleNetwork=service->createCharacteristic(NETWORK_UUID,BLECharacteristic::PROPERTY_READ);
  bleName1=service->createCharacteristic(SSID1_UUID,BLECharacteristic::PROPERTY_READ);
  bleName2=service->createCharacteristic(SSID2_UUID,BLECharacteristic::PROPERTY_READ);
  bleIP1=service->createCharacteristic(IP1_UUID,BLECharacteristic::PROPERTY_READ);
  bleIP2=service->createCharacteristic(IP2_UUID,BLECharacteristic::PROPERTY_READ);
  bleIPMode=service->createCharacteristic(IP_MODE_UUID,BLECharacteristic::PROPERTY_READ);
  control->setCallbacks(new CommandCallbacks());
  bleStarted=true;
  refreshBLE(); // initialize before clients can read
  service->start();
  auto advertising=BLEDevice::getAdvertising();advertising->addServiceUUID(SERVICE_UUID);advertising->setScanResponse(true);advertising->start();
  Serial.println("Bluetooth LE gotowy");
}
void printInfo(){
  Serial.println("\nSylmazg Light v2.2.1");
  Serial.printf("PWM sprzetowy LEDC: %lu Hz | dwa niepokrywajace sie okna\n",(unsigned long)ledc_get_freq(OUTPUT_SPEED,LEDC_TIMER_0));
  Serial.print("Nazwa BLE/AP: ");Serial.println(apName);
  Serial.print("Kod dostepu (AP i BLE): ");Serial.println(pin);
  Serial.printf("Siec 1: %s | Siec 2: %s | wybor: %s\n",ssid[0].c_str(),ssid[1].c_str(),wifiPref==0?"AUTO":wifiPref==1?"1":"2");
  Serial.printf("Sugerowane IP: siec1=%s (%s), siec2=%s (%s)\n",suggestedIP(0).c_str(),ipMode(0),suggestedIP(1).c_str(),ipMode(1));
  Serial.printf("MAC Wi-Fi: %s | moc TX: 8.5 dBm\n",WiFi.macAddress().c_str());
  Serial.printf("BLE: %s | rozlaczenia: %lu | przyczyna: %lu\n",bleStarted?"gotowy":bleAllowed?"oczekuje":"wylaczony",(unsigned long)disconnects,(unsigned long)__atomic_load_n(&lastReason,__ATOMIC_RELAXED));
  if(WiFi.status()==WL_CONNECTED){Serial.printf("Wi-Fi: %s | RSSI: %d dBm\n",WiFi.SSID().c_str(),WiFi.RSSI());Serial.print("LAN: http://");Serial.println(WiFi.localIP());Serial.printf("Brama: %s | maska: %s\n",WiFi.gatewayIP().toString().c_str(),WiFi.subnetMask().toString().c_str());}
  if(ap)Serial.println("Konfiguracja AP: http://192.168.4.1/setup");
  Serial.println("USB: info, setup, close, scan, wifi0 SSID|HASLO, wifi1 SSID|HASLO, wifiapply, N0/N1/N2, bleon, bleoff, bleonly, pin 12345678, ip0/ip1 IP|BRAMA|MASKA lub dhcp, hint0/hint1 IP, P1/P0/M0/B50/S50");
}
void openAP(bool manual){
  if(bleOnly)return;
  if(manual)manualAP=true;
  if(ap)return;
  WiFi.mode(WIFI_AP_STA);WiFi.setSleep(false);WiFi.setTxPower(WIFI_POWER_8_5dBm);
  ap=WiFi.softAP(apName.c_str(),pin.c_str());
  if(ap){Serial.println("AP konfiguracji uruchomiony");printInfo();}
  else Serial.println("Nie udalo sie uruchomic AP");
}
void stopScan(){
  if(netPhase==Scanning){esp_wifi_scan_stop();WiFi.scanDelete();}
}
void clearLink(){
  if(online){online=false;MDNS.end();}
  activeSlot=-1;lostAt=0;__atomic_store_n(&ipWord,0,__ATOMIC_RELAXED);
}
bool applyIPConfig(int slot){
  if(fixedIP[slot].length()){
    IPAddress addr,gw,mask;
    if(!validStaticIPv4(fixedIP[slot].c_str(),fixedGateway[slot].c_str(),fixedMask[slot].c_str()))return false;
    if(!addr.fromString(fixedIP[slot].c_str())||!gw.fromString(fixedGateway[slot].c_str())||!mask.fromString(fixedMask[slot].c_str()))return false;
    // Set DNS to the router. No external DNS needed by the local controller.
    if(!WiFi.config(addr,gw,mask,gw))return false;
    staticApplied=true;Serial.printf("IP statyczne: %s\n",fixedIP[slot].c_str());return true;
  }
  if(staticApplied){
    IPAddress zero((uint32_t)0);
    if(!WiFi.config(zero,zero,zero,zero))return false;
    staticApplied=false;
  }
  return true;
}
void startAttempt(int index){
  if(index<0)return;
  candidate=index;netPhase=Connecting;
  // Disconnect the previous attempt before changing station credentials.
  WiFi.disconnect(false,false);delay(500);
  WiFi.mode(ap?WIFI_AP_STA:WIFI_STA);WiFi.setSleep(false);WiFi.setTxPower(WIFI_POWER_8_5dBm);WiFi.setAutoReconnect(false);
  wifiAt=millis();
  if(!applyIPConfig(index)){
    Serial.println("Nieprawidlowa konfiguracja IP; uzyj USB ip0 dhcp lub ip1 dhcp.");
    // Do not silently use IP from a different router profile.
    wifiAt=millis()-CONNECT_MS;return;
  }
  WiFi.begin(ssid[index].c_str(),pass[index].c_str());
  Serial.printf("Laczenie z siecia %d: %s\n",index+1,ssid[index].c_str());
}
void cycleFailure(){
  WiFi.disconnect(false,false);netPhase=Idle;candidate=-1;cycleFailed=true;
  openAP(false);retryAt=millis()+RETRY_MS;publishNetwork();
}
void pickNetworks(){
  NetworkOrder order=chooseNetworkOrder(ssid[0].length()>0,ssid[1].length()>0,detectedRSSI[0],detectedRSSI[1],wifiPref,lastGood);
  secondCandidate=order.second;
  Serial.printf("RSSI skanu: siec1=%d, siec2=%d; wybor=%d\n",detectedRSSI[0],detectedRSSI[1],order.first+1);
  if(order.first>=0)startAttempt(order.first);else cycleFailure();
}
void startCycle(){
  detectedRSSI[0]=detectedRSSI[1]=RSSI_UNKNOWN;
  if(!ssid[0].length()&&!ssid[1].length()){cycleFailure();return;}
  // Manual preference does not require scanning; AUTO scans only offline.
  if(wifiPref!=0){pickNetworks();return;}
  WiFi.disconnect(false,false);delay(500);
  WiFi.mode(ap?WIFI_AP_STA:WIFI_STA);WiFi.setSleep(false);WiFi.setTxPower(WIFI_POWER_8_5dBm);
  WiFi.scanDelete();netPhase=Scanning;wifiAt=millis();scanPass=1;
  int r=WiFi.scanNetworks(true,false);
  Serial.println("AUTO: skan sieci 2,4 GHz...");
  if(r==-2){netPhase=Idle;pickNetworks();}
}
void finishScan(int n){
  if(n>=0){
    for(int i=0;i<n;i++)for(int j=0;j<2;j++)
      if(ssid[j].length()&&WiFi.SSID(i)==ssid[j]&&WiFi.RSSI(i)>detectedRSSI[j])detectedRSSI[j]=WiFi.RSSI(i);
  }
  if(n<0)esp_wifi_scan_stop();
  WiFi.scanDelete();
  // A single scan can miss a configured AP. Aggregate one more scan while offline.
  bool missing=(ssid[0].length()&&detectedRSSI[0]==RSSI_UNKNOWN)||(ssid[1].length()&&detectedRSSI[1]==RSSI_UNKNOWN);
  if(scanPass==1&&missing){
    scanPass=2;wifiAt=millis();
    int r=WiFi.scanNetworks(true,false);
    if(r!=-2)return;
  }
  netPhase=Idle;pickNetworks();
}
void networkTick(){
  if(bleOnly)return;
  uint32_t now=millis();
  if(switchAt&&(int32_t)(now-switchAt)>=0){
    switchAt=0;stopScan();clearLink();WiFi.disconnect(false,false);netPhase=Idle;
    retryAt=millis()+700;publishNetwork();return;
  }
  if(!online&&netPhase==Idle&&(int32_t)(now-retryAt)<0)return;
  if(WiFi.status()==WL_CONNECTED&&netPhase!=Scanning){
    lostAt=0;
    if(!online){
      online=true;netPhase=Idle;cycleFailed=false;onlineAt=now;apCloseAt=now+8000;
      activeSlot=WiFi.SSID()==ssid[0]?0:WiFi.SSID()==ssid[1]?1:-1;
      if(activeSlot>=0&&lastGood!=activeSlot){lastGood=activeSlot;prefs.putChar("lastGood",lastGood);}
      if(activeSlot>=0){
        String addr=WiFi.localIP().toString();
        if(knownIP[activeSlot]!=addr){knownIP[activeSlot]=addr;prefs.putString(knownKey(activeSlot),addr);}
      }
      publishNetwork();Serial.print("Wi-Fi OK: ");Serial.println(WiFi.SSID());printInfo();
      if(MDNS.begin(baseName.c_str())){
        MDNS.addService("http","tcp",80);
        MDNS.addService("sylmazg","tcp",80);
        MDNS.addServiceTxt("sylmazg","tcp","version","2.2.1");
      }
    }
    if(ap&&!manualAP&&(int32_t)(now-apCloseAt)>=0){WiFi.softAPdisconnect(true);WiFi.mode(WIFI_STA);ap=false;}
    return;
  }
  if(online){
    if(!lostAt)lostAt=now;
    if(now-lostAt<LOST_GRACE_MS)return;
    ++disconnects;lastDropReason=__atomic_load_n(&lastReason,__ATOMIC_RELAXED);Serial.printf("Utracono Wi-Fi (reason=%lu), ponowienie...\n",(unsigned long)lastDropReason);
    clearLink();WiFi.disconnect(false,false);netPhase=Idle;retryAt=now+1200;publishNetwork();return;
  }
  if(netPhase==Scanning){
    int n=WiFi.scanComplete();
    if(n>=0||n==-2||now-wifiAt>18000)finishScan(n);
    return;
  }
  if(netPhase==Connecting){
    if(now-wifiAt<CONNECT_MS)return;
    Serial.printf("Timeout sieci %d; reason=%lu\n",candidate+1,(unsigned long)__atomic_load_n(&lastReason,__ATOMIC_RELAXED));
    WiFi.disconnect(false,false);
    if(secondCandidate>=0){int next=secondCandidate;secondCandidate=-1;startAttempt(next);}
    else cycleFailure();
    return;
  }
  if((int32_t)(now-retryAt)>=0)startCycle();
}
bool fromAP(){return ap&&web.client().localIP()==WiFi.softAPIP();}
bool saveRouter(int slot,const String& net,const String& password){
  if(net.length()>32||password.length()>63||(net.length()&&password.length()<8))return false;
  const char* key=slot==0?"ssid0":"ssid1";
  if(prefs.getString(key,"")!=net){
    prefs.remove(ipKey(slot));prefs.remove(gwKey(slot));prefs.remove(maskKey(slot));prefs.remove(knownKey(slot));
  }
  prefs.putString(key,net);prefs.putString(slot==0?"pass0":"pass1",password);return true;
}
void beginWeb(){
  const char* headers[]={"X-Light-Control"};web.collectHeaders(headers,1);
  web.on("/",HTTP_GET,[]{web.send_P(200,"text/html; charset=utf-8",WEB_UI);});
  web.on("/api/state",HTTP_GET,[]{web.sendHeader("Cache-Control","no-store");web.send(200,"application/json",stateJSON());});
  web.on("/api/set",HTTP_POST,[]{
    if(web.header("X-Light-Control")!="1"||!validCommand(web.arg("cmd").c_str())){web.send(400,"text/plain","Invalid command");return;}
    dispatch(web.arg("cmd").c_str());web.send(200,"application/json",stateJSON());
  });
  web.on("/setup",HTTP_GET,[]{if(!fromAP()){web.send(403,"text/plain","AP only. USB: setup");return;}web.send_P(200,"text/html; charset=utf-8",SETUP_UI);});
  web.on("/setup",HTTP_POST,[]{
    if(!fromAP()){web.send(403,"text/plain","AP only");return;}
    String a=web.arg("ssid0"),b=web.arg("ssid1"),p=web.arg("pass0"),q=web.arg("pass1");
    if((!a.length()&&!b.length())||a.length()>32||b.length()>32||p.length()>63||q.length()>63||(a.length()&&p.length()<8)||(b.length()&&q.length()<8)){web.send(400,"text/plain; charset=utf-8","Podaj siec i haslo WPA (8-63 znakow).");return;}
    saveRouter(0,a,p);saveRouter(1,b,q);prefs.putUChar("wifiPref",0);
    web.send(200,"text/html; charset=utf-8","<meta charset=utf-8><h2>Zapisano!</h2><p>ESP32 zrestartuje sie. Wroc do domowej sieci Wi-Fi. IP znajdziesz przez USB lub BLE.</p>");
    resetAt=millis()+2000;
  });
  web.begin();
}
void serialTick(){
  static String line;
  while(Serial.available()){
    char c=Serial.read();
    if(c=='\n'||c=='\r'){
      if(line=="setup"){openAP(true);printInfo();}
      else if(line=="info"||line=="?")printInfo();
      else if(line=="close"){manualAP=false;apCloseAt=millis();}
      else if(line=="scan"){if(bleOnly)Serial.println("BLE only; wpisz bleon");else{Serial.println("Ponowny wybor sieci AUTO");dispatch("N0");}}
      else if(line.startsWith("wifi0 ")||line.startsWith("wifi1 ")){
        int slot=line.charAt(4)-'0',sep=line.indexOf('|',6);
        if(sep>=6&&saveRouter(slot,line.substring(6,sep),line.substring(sep+1)))Serial.println("Zapisano siec; zastosuj wifiapply");
        else Serial.println("Format: wifi0 SSID|HASLO (WPA 8-63 znakow)");
      }
      else if(line=="wifiapply"){Serial.println("Restart...");resetAt=millis()+1000;}
      else if(line.startsWith("hint0 ")||line.startsWith("hint1 ")){
        int slot=line.charAt(4)-'0';String addr=line.substring(6);uint32_t numeric;
        if(parseIPv4(addr.c_str(),numeric)&&privateIPv4(numeric)){
          knownIP[slot]=addr;prefs.putString(knownKey(slot),addr);Serial.println("Zapisano proponowane IP (bez zmiany konfiguracji Wi-Fi).");
        }else Serial.println("Format: hint0 prywatny_adres_IP");
      }
      else if(line.startsWith("ip0 ")||line.startsWith("ip1 ")){
        int slot=line.charAt(2)-'0';String cfg=line.substring(4);
        if(cfg=="dhcp"){
          prefs.remove(ipKey(slot));prefs.remove(gwKey(slot));prefs.remove(maskKey(slot));
          Serial.println("DHCP zapisany; zastosuj wifiapply.");
        }else{
          int p1=cfg.indexOf('|'),p2=cfg.indexOf('|',p1+1);
          if(p1>0&&p2>p1){
            String ip=cfg.substring(0,p1),gw=cfg.substring(p1+1,p2),mask=cfg.substring(p2+1);
            if(validStaticIPv4(ip.c_str(),gw.c_str(),mask.c_str())){
              prefs.putString(ipKey(slot),ip);prefs.putString(gwKey(slot),gw);prefs.putString(maskKey(slot),mask);
              Serial.println("Statyczne IP zapisane; zastosuj wifiapply.");
            }else Serial.println("Nieprawidlowy IP/brama/maska.");
          }else Serial.println("Format: ip0 IP|BRAMA|MASKA albo ip0 dhcp");
        }
      }
      else if(line.startsWith("pin ")){
        String requested=line.substring(4);bool valid=requested.length()==8;
        for(size_t i=0;i<requested.length();i++)if(requested[i]<'0'||requested[i]>'9')valid=false;
        if(valid){prefs.putString("pin",requested);prefs.putBool("pin21",true);Serial.println("Zapisano kod; restart...");resetAt=millis()+1000;}
        else Serial.println("Wpisz pin i 8 cyfr");
      }
      else if(line=="bleoff"||line=="bleon"||line=="bleonly"){
        prefs.putBool("bleAllowed",line!="bleoff");prefs.putBool("bleOnly",line=="bleonly");
        Serial.println("Zapisano tryb radia; restart...");resetAt=millis()+1000;
      }
      else if(line.length())dispatch(line.c_str());
      line="";
    }else if(line.length()<128)line+=c;
  }
}
void setup(){
  pinMode(A,OUTPUT);pinMode(B,OUTPUT);gpio_set_level(A,0);gpio_set_level(B,0);
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
  Serial.setTxTimeoutMs(0); // do not wait for a USB host or serial monitor
#endif
  prefs.begin("sylmazg",false);
  ssid[0]=prefs.getString("ssid0","");ssid[1]=prefs.getString("ssid1","");
  pass[0]=prefs.getString("pass0","");pass[1]=prefs.getString("pass1","");
  for(int slot=0;slot<2;slot++){
    fixedIP[slot]=prefs.getString(ipKey(slot),"");
    fixedGateway[slot]=prefs.getString(gwKey(slot),"");
    fixedMask[slot]=prefs.getString(maskKey(slot),"");
    knownIP[slot]=prefs.getString(knownKey(slot),"");
  }
  wifiPref=prefs.getUChar("wifiPref",0);if(wifiPref>2)wifiPref=0;
  lastGood=prefs.getChar("lastGood",-1);if(lastGood>1||lastGood< -1)lastGood=-1;
  bleAllowed=prefs.getBool("bleAllowed",true);bleOnly=prefs.getBool("bleOnly",false);
  // One-time migration to the requested simple local default; can be changed over USB.
  pin=prefs.getString("pin","");
  if(!prefs.getBool("pin21",false)||pin.length()!=8){
    pin="12345678";prefs.putString("pin",pin);prefs.putBool("pin21",true);
  }
  char id[9];snprintf(id,sizeof(id),"%04X",(unsigned)(ESP.getEfuseMac()&0xffff));apName="Sylmazg-Light-"+String(id);
  state.mode=prefs.getUChar("mode",0);if(state.mode>=MODE_COUNT)state.mode=0;
  state.brightness=constrain(prefs.getUChar("brightness",100),5,100);state.speed=constrain(prefs.getUChar("speed",50),1,100);
  publishState();commands=xQueueCreate(12,sizeof(Command));
  initOutput();
  bootAt=millis();startMs=bootAt;retryAt=bootAt;
  if(!bleOnly){
    WiFi.onEvent([](WiFiEvent_t event,WiFiEventInfo_t info){
      if(event==ARDUINO_EVENT_WIFI_STA_DISCONNECTED)__atomic_store_n(&lastReason,uint32_t(info.wifi_sta_disconnected.reason),__ATOMIC_RELAXED);
    });
    WiFi.persistent(false);WiFi.setAutoReconnect(false);WiFi.mode(WIFI_STA);WiFi.setHostname(baseName.c_str());WiFi.setSleep(false);WiFi.setTxPower(WIFI_POWER_8_5dBm);
    beginWeb();
  }else WiFi.mode(WIFI_OFF);
  printInfo();publishNetwork();
}
void loop(){
  serialTick();networkTick();if(!bleOnly)web.handleClient();
  Command c;while(commands&&xQueueReceive(commands,&c,0)==pdTRUE)dispatch(c.data);
  uint32_t now=millis();
  if(now-infoAt>=1000){infoAt=now;publishNetwork();}
  static uint32_t bleAt=0;
  if(bleStarted&&now-bleAt>=75){bleAt=now;refreshBLE();}
  // Let station association finish before starting the second radio.
  if(!bleStarted&&bleAllowed&&(bleOnly||(online&&now-onlineAt>=BLE_DELAY_MS)||(!online&&cycleFailed)))startBLE();
  Levels l=pattern(state,now-startMs);setOutput(l);
  if(dirty&&now-dirtyAt>=2000){prefs.putUChar("mode",state.mode);prefs.putUChar("brightness",state.brightness);prefs.putUChar("speed",state.speed);dirty=false;}
  if(resetAt&&(int32_t)(now-resetAt)>=0){setOutput({0,0});delay(2);ESP.restart();}
  delay(2);
}
