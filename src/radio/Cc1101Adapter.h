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
    configuredFrequencyMHz_=frequencyMHz;
    const int16_t state=radio_.begin(frequencyMHz);
    lastError_=state;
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
    ++txAttempts_;
    const int16_t state=radio_.transmit(data,length);
    lastError_=state;
    radio_.startReceive();
    if(state==RADIOLIB_ERR_NONE) ++txSuccess_; else ++txFailures_;
    return state==RADIOLIB_ERR_NONE;
  }
  bool receive(uint8_t* data,size_t capacity,size_t& length) {
    length=0;
    if(!ready_ || !data || capacity==0 || !cc1101PacketReadyFlag) return false;
    cc1101PacketReadyFlag=false;
    const size_t packetLength=radio_.getPacketLength();
    if(packetLength==0 || packetLength>capacity) {
      ++malformedRx_;
      radio_.startReceive();
      return false;
    }
    const int16_t state=radio_.readData(data,packetLength);
    lastError_=state;
    if(state!=RADIOLIB_ERR_NONE) { ++rxFailures_; radio_.startReceive(); return false; }
    length=packetLength;
    ++rxPackets_;
    lastRssi_=radio_.getRSSI();
    radio_.startReceive();
    return true;
  }
  float rssi() const { return lastRssi_; }
  float configuredFrequencyMHz() const { return configuredFrequencyMHz_; }
  int16_t lastError() const { return lastError_; }
  uint32_t txAttempts() const { return txAttempts_; }
  uint32_t txSuccess() const { return txSuccess_; }
  uint32_t txFailures() const { return txFailures_; }
  uint32_t rxPackets() const { return rxPackets_; }
  uint32_t rxFailures() const { return rxFailures_; }
  uint32_t malformedRx() const { return malformedRx_; }
 private:
  Module module_;
  CC1101 radio_;
  bool ready_=false;
  float lastRssi_=-127.0f;
  float configuredFrequencyMHz_=0.0f;
  int16_t lastError_=RADIOLIB_ERR_UNKNOWN;
  uint32_t txAttempts_=0,txSuccess_=0,txFailures_=0,rxPackets_=0,rxFailures_=0,malformedRx_=0;
};
}
