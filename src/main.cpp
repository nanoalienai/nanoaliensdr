#include <Arduino.h>
#include <WiFi.h>
#include <LittleFS.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include "radio/Nrf24Tx.h"
#include "security/TxPolicy.h"
#include "security/TxRuntimeGuard.h"

#ifndef NEXUS_NRF_CE
#define NEXUS_NRF_CE 4
#endif
#ifndef NEXUS_NRF_CSN
#define NEXUS_NRF_CSN 5
#endif

using namespace nexus;
WebServer server(80);
Nrf24Tx radio(NEXUS_NRF_CE,NEXUS_NRF_CSN);
TxPolicy policy;
TxRuntimeGuard airtime;
bool radioReady=false;
uint32_t attempts=0,acks=0,failures=0;
String lastResult="No TX attempts";
void sendJson(int code,JsonDocument&d){String s;serializeJson(d,s);server.send(code,"application/json",s);}
void status(){JsonDocument d;d["product"]="NEXUS SDR";d["nrf24"]["detected"]=radioReady;d["nrf24"]["tx_capable"]=radioReady;d["cc1101"]["tx_capable"]=false;d["rtl_sdr"]["tx_capable"]=false;d["tx"]["enabled"]=radioReady&&policy.enabled();d["tx"]["attempts"]=attempts;d["tx"]["acknowledged"]=acks;d["tx"]["failures"]=failures;d["tx"]["airtime_reserved_us"]=airtime.used();d["tx"]["reservations"]=airtime.count();d["tx"]["last"]=lastResult;sendJson(200,d);}
void transmit(){JsonDocument out;if(!radioReady){out["ok"]=false;out["error"]="nRF24 not detected";sendJson(503,out);return;}if(!server.hasArg("plain")){out["ok"]=false;out["error"]="Missing JSON";sendJson(400,out);return;}JsonDocument in;if(deserializeJson(in,server.arg("plain"))){out["ok"]=false;out["error"]="Invalid JSON";sendJson(400,out);return;}const char* payload=in["payload"]|"";
size_t len=strlen(payload);TxRequest req;req.frequencyMHz=in["frequency_mhz"]|2476.0f;req.powerDbm=in["power_dbm"]|-18;req.dutyPercent=in["duty_percent"]|1;req.payloadBytes=len;String why;if(!policy.validate(req,why)){++failures;lastResult=why;out["ok"]=false;out["error"]=why;sendJson(403,out);return;}
uint32_t estimate=uint32_t(((8+40+9+len*8+16)*1000000ULL/250000)*2);if(!airtime.reserve(estimate,why)){++failures;lastResult=why;out["ok"]=false;out["error"]=why;sendJson(429,out);return;}
TxResult r=radio.send(reinterpret_cast<const uint8_t*>(payload),len,req,policy);if(r.attempted)++attempts;if(r.acknowledged)++acks;if(!r.acknowledged)++failures;lastResult=r.message;out["ok"]=r.acknowledged;out["attempted"]=r.attempted;out["acknowledged"]=r.acknowledged;out["message"]=r.message;sendJson(r.attempted?200:403,out);}
void setup(){Serial.begin(115200);SPI.begin();LittleFS.begin(true);radioReady=radio.initialize();WiFi.mode(WIFI_AP);WiFi.softAP("NEXUS-SDR","nexus-lab-setup");server.serveStatic("/",LittleFS,"/index.html");server.on("/api/status",HTTP_GET,status);server.on("/api/tx/packet",HTTP_POST,transmit);server.begin();Serial.println("NEXUS SDR AP: http://192.168.4.1");}
void loop(){server.handleClient();}
