#pragma once
#include <Arduino.h>
#include <RadioLib.h>

namespace nexus {
class Cc1101Adapter {
 public:
  Cc1101Adapter(uint8_t cs,uint8_t gdo0,uint8_t gdo2)
    : module_(cs,gdo0,RADIOLIB_NC,gdo2), radio_(&module_) {}
  bool begin(float frequencyMHz) {
    const int16_t state=radio_.begin(frequencyMHz);
    ready_=(state==RADIOLIB_ERR_NONE);
    if(!ready_) return false;
    radio_.setIrqAction(onPacket);
    return radio_.startReceive()==RADIOLIB_ERR_NONE;
  }
  bool detected() const { return ready_; }
  bool receive(uint8_t* data,size_t capacity,size_t& length) {
    length=0;
    if(!ready_ || !data || capacity==0 || !packetReady_) return false;
    packetReady_=false;
    const size_t packetLength=radio_.getPacketLength();
    if(packetLength==0 || packetLength>capacity) {
      radio_.startReceive();
      return false;
    }
    const int16_t state=radio_.readData(data,packetLength);
    if(state!=RADIOLIB_ERR_NONE) { radio_.startReceive(); return false; }
    length=packetLength;
    lastRssi_=radio_.getRSSI();
    radio_.startReceive();
    return true;
  }
  float rssi() const { return lastRssi_; }
 private:
  Module module_;
  CC1101 radio_;
  bool ready_=false;
  float lastRssi_=-127.0f;
  static volatile bool packetReady_;
  static void onPacket() { packetReady_=true; }
};
inline volatile bool Cc1101Adapter::packetReady_=false;
}
