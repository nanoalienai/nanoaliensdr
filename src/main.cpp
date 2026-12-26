#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <SPI.h>
#include <ArduinoJson.h>
#include <cstring>
#include "radio/Nrf24Tx.h"
#include "security/TxPolicy.h"
#include "security/TxProfileConfig.h"
#include "security/TxRuntimeGuard.h"

#ifndef NEXUS_TX_MAX_DUTY_PERCENT
#define NEXUS_TX_MAX_DUTY_PERCENT 1
#endif
#ifndef NEXUS_AP_SSID
#define NEXUS_AP_SSID "NEXUS-SDR"
#endif
#ifndef NEXUS_AP_PASSWORD
#define NEXUS_AP_PASSWORD "nexus-change-me"
#endif
#ifndef NEXUS_NRF_CE
#define NEXUS_NRF_CE 4
#endif
#ifndef NEXUS_NRF_CSN
#define NEXUS_NRF_CSN 5
#endif

using namespace nexus;
static WebServer server(80);
static Nrf24Tx nrf24(NEXUS_NRF_CE, NEXUS_NRF_CSN);
static TxPolicy txPolicy;
static TxRuntimeGuard txRuntimeGuard;
static bool nrfReady=false;
static uint32_t txCount=0, txAcknowledged=0, txFailures=0;
static String lastTx="No transmission attempted";

static void sendJson(int code, JsonDocument& d) {
  String body; serializeJson(d,body); server.send(code,"application/json",body);
}
static void handleStatus() {
  JsonDocument d;
  d["product"]="NEXUS SDR";
  d["firmware"]="0.5.0";
  d["mode"]="bidirectional-radio-lab";
  d["nrf24"]["detected"]=nrfReady;
  d["nrf24"]["tx_capable"]=nrfReady;
  d["cc1101"]["detected"]=false;
  d["cc1101"]["tx_capable"]=false;
  d["rtl_sdr"]["tx_capable"]=false;
  d["tx"]["enabled"]=txPolicy.enabled() && nrfReady;
  d["tx"]["runtime_guard"]=true;
  d["tx"]["count"]=txCount;
  d["tx"]["attempts"]=txCount;
  d["tx"]["acknowledged"]=txAcknowledged;
  d["tx"]["failures"]=txFailures;
  d["tx"]["last"]=lastTx;
  d["tx"]["airtime_reserved_us"]=txRuntimeGuard.used();
  d["tx"]["reservations_in_window"]=txRuntimeGuard.count();
  sendJson(200,d);
}
static void handleTransmit() {
  JsonDocument out;
  if(!nrfReady){out["ok"]=false;out["error"]="nRF24 radio not detected";sendJson(503,out);return;}
  if(!server.hasArg("plain")){out["ok"]=false;out["error"]="Missing JSON body";sendJson(400,out);return;}
  JsonDocument in;
  if(deserializeJson(in,server.arg("plain"))){out["ok"]=false;out["error"]="Invalid JSON";sendJson(400,out);return;}
  const char* payload=in["payload"] | "";
  const size_t len=strlen(payload);
  TxRequest req;
  req.frequencyMHz=in["frequency_mhz"] | 2476.0f;
  req.powerDbm=in["power_dbm"] | -18;
  req.dutyPercent=in["duty_percent"] | 1;
  req.payloadBytes=static_cast<uint16_t>(len);
  req.packetMode=true;
  String reason;
  if(!txPolicy.validate(req,reason)){
    ++txFailures;lastTx=reason;out["ok"]=false;out["error"]=reason;sendJson(403,out);return;
  }
  const uint32_t estimate=static_cast<uint32_t>(((8+40+9+len*8+16)*1000000ULL/250000)*2);
  String guardReason;
  if(!txRuntimeGuard.reserve(estimate,guardReason)){
    ++txFailures;lastTx=guardReason;out["ok"]=false;out["error"]=guardReason;sendJson(429,out);return;
  }
  TxResult result=nrf24.send(reinterpret_cast<const uint8_t*>(payload),len,req,txPolicy);
  if(result.attempted)++txCount;
  if(result.acknowledged)++txAcknowledged;
  if(!result.success)++txFailures;
  lastTx=result.message;
  out["ok"]=result.success;
  out["supported"]=result.supported;
  out["transmission_attempted"]=result.attempted;
  out["acknowledged"]=result.acknowledged;
  out["message"]=result.message;
  sendJson(result.attempted?200:403,out);
}
static void handleNotFound(){server.send(404,"text/plain","NEXUS endpoint not found");}

void setup(){
  Serial.begin(115200);
  SPI.begin();
  const bool fsReady=LittleFS.begin(true);
  nrfReady=nrf24.begin();
  txPolicy.setProfile(buildTxProfile());
  WiFi.mode(WIFI_AP);
  WiFi.softAP(NEXUS_AP_SSID,NEXUS_AP_PASSWORD);
  server.serveStatic("/",LittleFS,"/index.html");
  server.on("/api/status",HTTP_GET,handleStatus);
  server.on("/api/tx/packet",HTTP_POST,handleTransmit);
  server.onNotFound(handleNotFound);
  server.begin();
  Serial.printf("NEXUS SDR ready. LittleFS: %s. Join %s and open http://192.168.4.1\n",fsReady?"mounted":"unavailable",NEXUS_AP_SSID);
  Serial.printf("nRF24 detected: %s. TX profile fixed to channel 76, minimum PA, %u%% estimated airtime budget.\n",nrfReady?"yes":"no",NEXUS_TX_MAX_DUTY_PERCENT);
}
void loop(){server.handleClient();}
