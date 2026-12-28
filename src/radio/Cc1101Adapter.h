#pragma once
#include <Arduino.h>
#include <RadioLib.h>

namespace nexus {
static DRAM_ATTR volatile bool cc1101PacketReadyFlag=false;
static void IRAM_ATTR nexusCc1101OnPacket() { cc1101PacketReadyFlag=true; }
class Cc1101Adapter {
 public:
  Cc1101Adapter(uint8_t cs,uint8_t gdo0,uint8_t gdo2)
    : module_(cs,gdo0,RADIOLIB_NC,gdo2), radio_(&module_) {}
  bool begin(float frequencyMHz) {
    const int16_t state=radio_.begin(frequencyMHz);
    ready_=(state==RADIOLIB_ERR_NONE);
    if(!ready_) return false;
    radio_.setGdo0Action(nexusCc1101OnPacket, RISING);
    return radio_.startReceive()==RADIOLIB_ERR_NONE;
  }
  bool detected() const { return ready_; }
  bool transmitTestPacket(const uint8_t* data,size_t length) {
    if(!ready_ || !data || length==0 || length>32) return false;
    radio_.standby();
    radio_.setOutputPower(0);
    const int16_t state=radio_.transmit(data,length);
    radio_.startReceive();
    return state==RADIOLIB_ERR_NONE;
  }
  bool receive(uint8_t* data,size_t capacity,size_t& length) {
    length=0;
    if(!ready_ || !data || capacity==0 || !cc1101PacketReadyFlag) return false;
    cc1101PacketReadyFlag=false;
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
};
}
