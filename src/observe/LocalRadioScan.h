#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <NimBLEDevice.h>
#include <ArduinoJson.h>

namespace nexus {
inline void collectWifiObservations(JsonArray out) {
  const int count=WiFi.scanNetworks(false,true);
  for(int i=0;i<count && i<64;++i) {
    JsonObject item=out.add<JsonObject>();
    item["ssid"]=WiFi.SSID(i);
    item["bssid"]=WiFi.BSSIDstr(i);
    item["channel"]=WiFi.channel(i);
    item["rssi_dbm"]=WiFi.RSSI(i);
    item["encryption"]=static_cast<uint8_t>(WiFi.encryptionType(i));
  }
  WiFi.scanDelete();
}
inline void collectBleObservations(JsonArray out) {
  NimBLEScan* scan=NimBLEDevice::getScan();
  scan->setActiveScan(false);
  scan->setInterval(100);
  scan->setWindow(80);
  NimBLEScanResults results=scan->getResults(2500,false);
  const uint32_t count=results.getCount();
  for(uint32_t i=0;i<count && i<64;++i) {
    const NimBLEAdvertisedDevice* dev=results.getDevice(i);
    if(!dev) continue;
    JsonObject item=out.add<JsonObject>();
    item["address"]=dev->getAddress().toString();
    item["rssi_dbm"]=dev->getRSSI();
    if(dev->haveName()) item["name"]=dev->getName();
    item["connectable"]=dev->isConnectable();
  }
  scan->clearResults();
}
}
