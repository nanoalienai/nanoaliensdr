#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <SPI.h>
#include <ArduinoJson.h>
#include <cstring>
#include "radio/Nrf24Tx.h"
#include "radio/Cc1101Adapter.h"
#include "observe/LocalRadioScan.h"
#include "signal/IqSpectrum.h"
#include "storage/ExperimentStore.h"
#include "security/TxPolicy.h"
#include "security/TxProfileConfig.h"
#include "security/TxRuntimeGuard.h"

#ifndef NEXUS_TX_MAX_DUTY_PERCENT
#define NEXUS_TX_MAX_DUTY_PERCENT 1
#endif
#ifndef NEXUS_ENABLE_CC1101
#define NEXUS_ENABLE_CC1101 0
#endif
#if NEXUS_ENABLE_CC1101 && (!defined(NEXUS_CC1101_CS) || !defined(NEXUS_CC1101_GDO0) || !defined(NEXUS_CC1101_GDO2))
#error "CC1101 enabled: define CS, GDO0, and GDO2 pins for this exact board"
#endif
#ifndef NEXUS_AP_SSID
#define NEXUS_AP_SSID "NEXUS-SDR"
#endif
#ifndef NEXUS_AP_PASSWORD
#define NEXUS_AP_PASSWORD "nexus-change-me"
#endif
#if defined(CONFIG_IDF_TARGET_ESP32C3)
  #ifndef NEXUS_NRF_CE
    #define NEXUS_NRF_CE 10
  #endif
  #ifndef NEXUS_NRF_CSN
    #define NEXUS_NRF_CSN 7
  #endif
  #ifndef NEXUS_SPI_SCK
    #define NEXUS_SPI_SCK 4
  #endif
  #ifndef NEXUS_SPI_MISO
    #define NEXUS_SPI_MISO 5
  #endif
  #ifndef NEXUS_SPI_MOSI
    #define NEXUS_SPI_MOSI 6
  #endif
#else
  #ifndef NEXUS_NRF_CE
    #define NEXUS_NRF_CE 4
  #endif
  #ifndef NEXUS_NRF_CSN
    #define NEXUS_NRF_CSN 5
  #endif
  #ifndef NEXUS_SPI_SCK
    #define NEXUS_SPI_SCK 18
  #endif
  #ifndef NEXUS_SPI_MISO
    #define NEXUS_SPI_MISO 19
  #endif
  #ifndef NEXUS_SPI_MOSI
    #define NEXUS_SPI_MOSI 23
  #endif
#endif

using namespace nexus;
static WebServer server(80);
#if NEXUS_ENABLE_CC1101
static SPIClass nrfCarrierSpi(HSPI);
static Cc1101Adapter cc1101(NEXUS_CC1101_CS,NEXUS_CC1101_GDO0,NEXUS_CC1101_GDO2);
static bool cc1101Ready=false;
static uint32_t cc1101RxCount=0;
static String cc1101LastRx="No CC1101 packet received";
#endif
#if NEXUS_ENABLE_CC1101
static Nrf24Tx nrf24(NEXUS_NRF_CE, NEXUS_NRF_CSN, &nrfCarrierSpi);
#else
static Nrf24Tx nrf24(NEXUS_NRF_CE, NEXUS_NRF_CSN);
#endif
static IqSpectrum iqSpectrum;
static ExperimentStore experimentStore;
static bool experimentStoreReady=false;
static TxPolicy txPolicy;
static TxRuntimeGuard txRuntimeGuard;
static bool nrfReady=false;
static uint32_t txCount=0, txAcknowledged=0, txFailures=0, rxCount=0;
#if NEXUS_ENABLE_CC1101
static uint32_t cc1101TxCount=0;
#endif
static String lastTx="No transmission attempted";
static String lastRx="No packet received";
static String experimentSessionId;

static void journalRadioEvent(const char* kind,const char* note,const char* radio,float frequencyMHz,int channel,float rssiDbm,uint32_t txPackets,uint32_t rxPackets,uint32_t ackPackets) {
  if(!experimentStoreReady) return;
  JsonDocument input;
  JsonObject telemetry=input["telemetry"].to<JsonObject>();
  telemetry["radio"]=radio;
  telemetry["session_id"]=experimentSessionId;
  if(frequencyMHz>=0.0f) telemetry["frequency_mhz"]=frequencyMHz;
  if(channel>=0) telemetry["channel"]=channel;
  if(isfinite(rssiDbm) && rssiDbm>=-150.0f && rssiDbm<=20.0f) telemetry["rssi_dbm"]=rssiDbm;
  telemetry["tx_packets"]=txPackets;
  telemetry["rx_packets"]=rxPackets;
  telemetry["ack_packets"]=ackPackets;
  experimentStore.append(String(kind),String(note),&input);
}

static void sendJson(int code, JsonDocument& d) {
  String body; serializeJson(d,body); server.send(code,"application/json",body);
}
static void handleStatus() {
  txRuntimeGuard.update();
  JsonDocument d;
  d["product"]="NEXUS SDR";
  d["firmware"]="0.7.0";
  d["board"]["chip_model"]=ESP.getChipModel();
  d["board"]["chip_revision"]=ESP.getChipRevision();
  d["board"]["flash_bytes"]=ESP.getFlashChipSize();
  d["board"]["psram_bytes"]=ESP.getPsramSize();
  d["board"]["cpu_mhz"]=ESP.getCpuFreqMHz();
  d["board"]["carrier_profile"]="ESP32 + nRF24L01 carrier (SPI profile)";
  d["board"]["pin_profile"]="build-configurable; verify carrier trace routing before first power-on";
  d["mode"]="bidirectional-radio-lab";
  d["experiments"]["store_ready"]=experimentStoreReady;
  d["experiments"]["records"]=experimentStore.count();
  d["experiments"]["last_sequence"]=experimentStore.lastSequence();
  d["nrf24"]["detected"]=nrfReady;
  d["nrf24"]["tx_capable"]=nrfReady;
  d["nrf24"]["rx_capable"]=nrfReady;
  d["nrf24"]["scan_capable"]=nrfReady;
  d["nrf24"]["tx_attempts"]=nrf24.txAttempts();
  d["nrf24"]["tx_acknowledged"]=nrf24.txAcknowledged();
  d["nrf24"]["tx_no_ack"]=nrf24.txNoAck();
  d["nrf24"]["rx_packets"]=nrf24.rxPackets();
  d["nrf24"]["malformed_rx"]=nrf24.malformedRx();
  d["nrf24"]["last_rx_pipe"]=nrf24.lastRxPipe();
  d["nrf24"]["pins"]["ce"]=NEXUS_NRF_CE;
  d["nrf24"]["pins"]["csn"]=NEXUS_NRF_CSN;
  #if NEXUS_ENABLE_CC1101
  d["nrf24"]["pins"]["sck"]=NEXUS_NRF_SPI_SCK;
  d["nrf24"]["pins"]["miso"]=NEXUS_NRF_SPI_MISO;
  d["nrf24"]["pins"]["mosi"]=NEXUS_NRF_SPI_MOSI;
#else
  d["nrf24"]["pins"]["sck"]=NEXUS_SPI_SCK;
  d["nrf24"]["pins"]["miso"]=NEXUS_SPI_MISO;
  d["nrf24"]["pins"]["mosi"]=NEXUS_SPI_MOSI;
#endif
  d["observatory"]["wifi_scan"]=true;
  d["observatory"]["ble_scan"]=true;
  d["iq"]["source"]="ESP32 internal RF receiver";
  d["iq"]["capture_active"]=false;
  d["iq"]["frames"]=iqSpectrum.frames();
  #if NEXUS_ENABLE_CC1101
  d["cc1101"]["detected"]=cc1101Ready;
  d["cc1101"]["pins"]["cs"]=NEXUS_CC1101_CS;
  d["cc1101"]["pins"]["gdo0"]=NEXUS_CC1101_GDO0;
  d["cc1101"]["pins"]["gdo2"]=NEXUS_CC1101_GDO2;
  d["cc1101"]["rx_count"]=cc1101RxCount;
  d["cc1101"]["tx_capable"]=cc1101Ready;
  d["cc1101"]["tx_count"]=cc1101TxCount;
  d["cc1101"]["last_rx"]=cc1101LastRx;
  d["cc1101"]["last_rssi_dbm"]=cc1101.rssi();
  d["cc1101"]["tx_attempts"]=cc1101.txAttempts();
  d["cc1101"]["tx_success"]=cc1101.txSuccess();
  d["cc1101"]["tx_failures"]=cc1101.txFailures();
  d["cc1101"]["rx_packets"]=cc1101.rxPackets();
  d["cc1101"]["rx_failures"]=cc1101.rxFailures();
  d["cc1101"]["malformed_rx"]=cc1101.malformedRx();
#else
  d["cc1101"]["detected"]=false;
  d["cc1101"]["tx_capable"]=false;
#endif
  d["tx"]["enabled"]=txPolicy.enabled() && nrfReady;
  d["tx"]["runtime_guard"]=true;
  d["tx"]["count"]=txCount;
  d["tx"]["attempts"]=txCount;
  d["tx"]["acknowledged"]=txAcknowledged;
  d["tx"]["failures"]=txFailures;
  d["tx"]["last"]=lastTx;
  d["tx"]["airtime_reserved_us"]=txRuntimeGuard.used();
  d["tx"]["reservations_in_window"]=txRuntimeGuard.count();
  d["rx"]["count"]=rxCount;
  d["rx"]["last"]=lastRx;
  sendJson(200,d);
}
static void handleRadioDiagnostics() {
  JsonDocument out;
  uint8_t channel=0, dataRate=0, paLevel=0;
  const bool nrfOk=nrf24.selfTest(channel,dataRate,paLevel);
  out["ok"]=nrfOk;
  out["nrf24"]["ready_at_boot"]=nrfReady;
  out["nrf24"]["register_self_test"]=nrfOk;
  out["nrf24"]["channel"]=channel;
  out["nrf24"]["data_rate_code"]=dataRate;
  out["nrf24"]["pa_level_code"]=paLevel;
  out["nrf24"]["expected_channel"]=76;
  out["nrf24"]["expected_data_rate"]="250 kbps";
  out["nrf24"]["expected_pa_level"]="minimum";
  out["nrf24"]["tx_attempts"]=nrf24.txAttempts();
  out["nrf24"]["tx_acknowledged"]=nrf24.txAcknowledged();
  out["nrf24"]["tx_no_ack"]=nrf24.txNoAck();
  out["nrf24"]["rx_packets"]=nrf24.rxPackets();
  out["nrf24"]["malformed_rx"]=nrf24.malformedRx();
  out["nrf24"]["last_rx_pipe"]=nrf24.lastRxPipe();
  out["nrf24"]["note"]="ACK confirms a compatible peer acknowledged the packet; it is not a calibrated antenna measurement.";
#if NEXUS_ENABLE_CC1101
  out["cc1101"]["ready_at_boot"]=cc1101Ready;
  out["cc1101"]["configured_frequency_mhz"]=cc1101.configuredFrequencyMHz();
  out["cc1101"]["last_rssi_dbm"]=cc1101.rssi();
  out["cc1101"]["last_driver_error"]=cc1101.lastError();
  out["cc1101"]["tx_attempts"]=cc1101.txAttempts();
  out["cc1101"]["tx_success"]=cc1101.txSuccess();
  out["cc1101"]["tx_failures"]=cc1101.txFailures();
  out["cc1101"]["rx_packets"]=cc1101.rxPackets();
  out["cc1101"]["rx_failures"]=cc1101.rxFailures();
  out["cc1101"]["malformed_rx"]=cc1101.malformedRx();
#else
  out["cc1101"]["ready_at_boot"]=false;
  out["cc1101"]["reason"]="CC1101 disabled in this firmware profile";
#endif
  out["note"]="A radio register self-test validates chip communication and configured mode; it does not measure antenna matching, gain, or radiated power.";
  sendJson(nrfOk?200:503,out);
}

static void handleScan() {
  JsonDocument out;
  if(!nrfReady){out["ok"]=false;out["error"]="nRF24 radio not detected";sendJson(503,out);return;}
  uint8_t activity[126]{};
  if(!nrf24.scanActivity(activity,126)){out["ok"]=false;out["error"]="Scan unavailable";sendJson(500,out);return;}
  out["ok"]=true;
  out["method"]="nRF24 RPD binary energy-detect sample";
  out["note"]="RPD is a 1-bit activity indication, not calibrated RSSI or IQ.";
  JsonArray channels=out["channels"].to<JsonArray>();
  for(uint8_t ch=0;ch<126;++ch){JsonObject item=channels.add<JsonObject>();item["channel"]=ch;item["frequency_mhz"]=2400+ch;item["activity"]=activity[ch];}
  sendJson(200,out);
}
static void handleTransmit() {
  JsonDocument out;
  if(!nrfReady){out["ok"]=false;out["error"]="nRF24 radio not detected";sendJson(503,out);return;}
  if(!server.hasArg("plain")){out["ok"]=false;out["error"]="Missing JSON body";sendJson(400,out);return;}
  JsonDocument in;
  if(deserializeJson(in,server.arg("plain"))){out["ok"]=false;out["error"]="Invalid JSON";sendJson(400,out);return;}
  const char* payload=in["payload"] | "";
  const size_t len=strlen(payload);
  const float requestedFrequency=in["frequency_mhz"] | 2476.0f;
  const char* requestedPowerProfile=in["power_profile"] | "minimum";
  const int requestedDuty=in["duty_percent"] | 1;
  if(strcmp(requestedPowerProfile,"minimum")!=0 || requestedDuty!=1) {
    ++txFailures; lastTx="Power and duty are fixed by the provisioned test profile";
    out["ok"]=false; out["error"]=lastTx; sendJson(403,out); return;
  }
  TxRequest req;
  req.frequencyMHz=requestedFrequency;
  req.powerDbm=-18;
  req.dutyPercent=1;
  req.payloadBytes=static_cast<uint16_t>(len);
  req.packetMode=true;
  String reason;
  if(!txPolicy.validate(req,reason)){
    ++txFailures;lastTx=reason;out["ok"]=false;out["error"]=reason;sendJson(403,out);return;
  }
  const uint32_t estimate=static_cast<uint32_t>(((8+40+9+len*8+16)*1000000ULL/250000)*2);
  String guardReason;
  if(!txRuntimeGuard.reserve(estimate,NEXUS_TX_MAX_DUTY_PERCENT,guardReason)){
    ++txFailures;lastTx=guardReason;out["ok"]=false;out["error"]=guardReason;sendJson(429,out);return;
  }
  TxResult result=nrf24.send(reinterpret_cast<const uint8_t*>(payload),len,req,txPolicy);
  if(result.attempted)++txCount;
  if(result.acknowledged)++txAcknowledged;
  if(!result.success)++txFailures;
  lastTx=result.message;
  if(result.attempted) journalRadioEvent("radio_tx",result.message.c_str(),"nrf24",req.frequencyMHz,76,NAN,nrf24.txAttempts(),nrf24.rxPackets(),nrf24.txAcknowledged());
  out["ok"]=result.success;
  out["supported"]=result.supported;
  out["transmission_attempted"]=result.attempted;
  out["acknowledged"]=result.acknowledged;
  out["message"]=result.message;
  sendJson(result.attempted?200:403,out);
}

static void handleWifiScan() {
  JsonDocument out;
  out["ok"]=true; out["method"]="ESP32 Wi-Fi passive scan";
  JsonArray networks=out["networks"].to<JsonArray>();
  collectWifiObservations(networks);
  sendJson(200,out);
}
static void handleBleScan() {
  JsonDocument out;
  out["ok"]=true; out["method"]="BLE passive advertisement scan";
  JsonArray devices=out["devices"].to<JsonArray>();
  collectBleObservations(devices);
  sendJson(200,out);
}
#if NEXUS_ENABLE_CC1101
static void handleCc1101Transmit() {
  JsonDocument out;
  if(!cc1101Ready) { out["ok"]=false; out["error"]="CC1101 not detected or not enabled"; sendJson(503,out); return; }
  if(!server.hasArg("plain")) { out["ok"]=false; out["error"]="Missing JSON body"; sendJson(400,out); return; }
  JsonDocument in;
  if(deserializeJson(in,server.arg("plain"))) { out["ok"]=false; out["error"]="Invalid JSON"; sendJson(400,out); return; }
  const char* payload=in["payload"] | "";
  const size_t len=strlen(payload);
  if(len==0 || len>32) { out["ok"]=false; out["error"]="Payload must be 1..32 bytes"; sendJson(422,out); return; }
  const uint32_t estimatedUs=static_cast<uint32_t>(((len+8)*8*1000000ULL/4800)*2);
  String why;
  if(!txRuntimeGuard.reserve(estimatedUs,NEXUS_TX_MAX_DUTY_PERCENT,why)) {
    out["ok"]=false; out["error"]=why; sendJson(429,out); return;
  }
  const bool ok=cc1101.transmitTestPacket(reinterpret_cast<const uint8_t*>(payload),len);
  if(ok) ++cc1101TxCount;
  journalRadioEvent("radio_tx",ok?"CC1101 test packet sent":"CC1101 transmit failed","cc1101",cc1101.configuredFrequencyMHz(),-1,NAN,cc1101.txAttempts(),cc1101.rxPackets(),cc1101.txSuccess());
  out["ok"]=ok; out["transmission_attempted"]=true;
  out["frequency_mhz"]=433.92; out["power_dbm"]=0;
  out["message"]=ok?"CC1101 test packet sent":"CC1101 transmit error";
  sendJson(ok?200:500,out);
}
#endif

static void handleIqSpectrum(){JsonDocument out;out["ok"]=true;out["source"]="ESP32 internal RF receiver";out["capture_active"]=false;out["state"]="native_capture_backend_pending";out["fft_size"]=IqSpectrum::N;out["frames"]=iqSpectrum.frames();out["center_frequency_hz"]=iqSpectrum.centerHz();out["sample_rate_hz"]=iqSpectrum.rateHz();JsonArray bins=out["bins"].to<JsonArray>();for(uint16_t i=0;i<IqSpectrum::Bins;++i)bins.add(iqSpectrum.bins()[i]);JsonArray waterfall=out["waterfall"].to<JsonArray>();for(uint8_t r=0;r<iqSpectrum.rows();++r){JsonArray row=waterfall.add<JsonArray>();const float*v=iqSpectrum.historyRow(r);for(uint16_t i=0;i<IqSpectrum::Bins;++i)row.add(v[i]);}JsonObject c=out["constellation"].to<JsonObject>();JsonArray ci=c["i"].to<JsonArray>(),cq=c["q"].to<JsonArray>();for(uint16_t i=0;i<IqSpectrum::ConstellationPoints;++i){ci.add(iqSpectrum.constellationI()[i]);cq.add(iqSpectrum.constellationQ()[i]);}sendJson(200,out);}
static void handleExperiments() {
  JsonDocument out;
  if (!experimentStoreReady) { out["ok"]=false; out["error"]="Experiment journal unavailable"; sendJson(503,out); return; }
  if (server.method()==HTTP_POST) {
    if (!server.hasArg("plain")) { out["ok"]=false; out["error"]="Missing JSON body"; sendJson(400,out); return; }
    JsonDocument in;
    if (deserializeJson(in,server.arg("plain"))) { out["ok"]=false; out["error"]="Invalid JSON"; sendJson(400,out); return; }
    String kind=in["kind"] | "note";
    String note=in["note"] | "";
    if (!experimentStore.append(kind,note,&in)) { out["ok"]=false; out["error"]="Record rejected: check field lengths, journal capacity, and storage health"; sendJson(422,out); return; }
    out["ok"]=true; out["sequence"]=experimentStore.lastSequence(); out["records"]=experimentStore.count();
    sendJson(201,out); return;
  }
  String query=server.hasArg("q")?server.arg("q"):"";
  if(query.length()>48) query.remove(48);
  out["ok"]=true; out["schema"]=1; out["records_total"]=experimentStore.count();
  out["last_sequence"]=experimentStore.lastSequence(); out["integrity"]="CRC32 per record; invalid/truncated lines skipped";
  JsonArray records=out["records"].to<JsonArray>();
  experimentStore.read(records,query);
  sendJson(200,out);
}
static void handleNotFound(){server.send(404,"text/plain","NEXUS endpoint not found");}

void setup(){
  Serial.begin(115200);
#if defined(NEXUS_SPI_SCK) && defined(NEXUS_SPI_MISO) && defined(NEXUS_SPI_MOSI)
  #if NEXUS_ENABLE_CC1101
    SPI.begin(NEXUS_SPI_SCK,NEXUS_SPI_MISO,NEXUS_SPI_MOSI,NEXUS_CC1101_CS);
  #else
    SPI.begin(NEXUS_SPI_SCK,NEXUS_SPI_MISO,NEXUS_SPI_MOSI,NEXUS_NRF_CSN);
  #endif
#else
  SPI.begin();
#endif
#if NEXUS_ENABLE_CC1101
  nrfCarrierSpi.begin(NEXUS_NRF_SPI_SCK,NEXUS_NRF_SPI_MISO,NEXUS_NRF_SPI_MOSI,NEXUS_NRF_CSN);
#endif
  const bool fsReady=LittleFS.begin(true);
  experimentStoreReady=fsReady && experimentStore.begin();
  char session[9]; snprintf(session,sizeof(session),"%08lX",static_cast<unsigned long>(ESP.getEfuseMac() & 0xFFFFFFFFUL));
  experimentSessionId=session;
  nrfReady=nrf24.begin();
#if NEXUS_ENABLE_CC1101
  cc1101Ready=cc1101.begin(433.92f);
#endif
  txPolicy.setProfile(buildTxProfile());
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(NEXUS_AP_SSID,NEXUS_AP_PASSWORD);
  server.serveStatic("/",LittleFS,"/index.html");
  server.on("/api/status",HTTP_GET,handleStatus);
  server.on("/api/experiments",HTTP_GET,handleExperiments);
  server.on("/api/experiments",HTTP_POST,handleExperiments);
  server.on("/api/observe/wifi",HTTP_GET,handleWifiScan);
  server.on("/api/observe/ble",HTTP_GET,handleBleScan);
  server.on("/api/iq/spectrum",HTTP_GET,handleIqSpectrum);
  server.on("/api/scan/nrf24",HTTP_GET,handleScan);
  server.on("/api/diagnostics/radios",HTTP_GET,handleRadioDiagnostics);
  server.on("/api/tx/packet",HTTP_POST,handleTransmit);
#if NEXUS_ENABLE_CC1101
  server.on("/api/tx/cc1101/packet",HTTP_POST,handleCc1101Transmit);
#endif
  server.onNotFound(handleNotFound);
  NimBLEDevice::init("NEXUS-SDR");
  server.begin();
  Serial.printf("NEXUS SDR ready. LittleFS: %s. Join %s and open http://192.168.4.1\n",fsReady?"mounted":"unavailable",NEXUS_AP_SSID);
  Serial.printf("nRF24 detected: %s. Fixed test profile: channel 76, minimum PA, %u%% estimated airtime budget.\n",nrfReady?"yes":"no",NEXUS_TX_MAX_DUTY_PERCENT);
}
void loop(){
  server.handleClient();
#if NEXUS_ENABLE_CC1101
  if(cc1101Ready) {
    uint8_t packet[64]{}; size_t length=0;
    if(cc1101.receive(packet,sizeof(packet),length)) {
      ++cc1101RxCount;
      String value;
      const char hex[]="0123456789ABCDEF";
      for(size_t i=0;i<length;++i) { value+=hex[packet[i]>>4]; value+=hex[packet[i]&0x0F]; }
      cc1101LastRx="HEX:"+value;
      journalRadioEvent("radio_rx","CC1101 packet received","cc1101",cc1101.configuredFrequencyMHz(),-1,cc1101.rssi(),cc1101.txAttempts(),cc1101.rxPackets(),cc1101.txSuccess());
    }
  }
#endif
  if(nrfReady){
    uint8_t packet[32]{}; size_t length=0;
    if(nrf24.pollReceive(packet,sizeof(packet),length)){
      ++rxCount;
      bool printable=true;
      for(size_t i=0;i<length;++i) if(packet[i]<32 || packet[i]>126) printable=false;
      String value;
      const char hex[]="0123456789ABCDEF";
      if(printable) {
        for(size_t i=0;i<length;++i)value+=static_cast<char>(packet[i]);
      } else {
        for(size_t i=0;i<length;++i) { value+=hex[packet[i]>>4]; value+=hex[packet[i]&0x0F]; }
        value="HEX:"+value;
      }
      lastRx=value.length()?value:"Empty packet";
      journalRadioEvent("radio_rx","nRF24 packet received","nrf24",2476.0f,76,NAN,nrf24.txAttempts(),nrf24.rxPackets(),nrf24.txAcknowledged());
    }
  }
}
