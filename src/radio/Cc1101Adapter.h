#pragma once
#include <Arduino.h>
#include <RadioLib.h>

// Optional CC1101 adapter. Enable only after assigning board-verified pins.
namespace nexus {
class Cc1101Adapter {
 public:
  Cc1101Adapter(uint8_t cs,uint8_t gdo0,uint8_t gdo2)
    : module_(cs,gdo0,RADIOLIB_NC,gdo2), radio_(&module_) {}
  bool begin(float frequencyMHz) {
    const int16_t state=radio_.begin(frequencyMHz);
    ready_=(state==RADIOLIB_ERR_NONE);
    if(ready_) {
      radio_.setOutputPower(0);
      radio_.setDataShaping(RADIOLIB_SHAPING_0_5);
      radio_.setBitRate(4.8);
      radio_.setFrequencyDeviation(5.0);
      radio_.setRxBandwidth(135.0);
      radio_.setSyncWord(0xD3,0x91);
      radio_.startReceive();
    }
    return ready_;
  }
  bool detected() const { return ready_; }
  bool receive(uint8_t* data,size_t capacity,size_t& length) {
    length=0;
    if(!ready_ || !data || capacity==0) return false;
    if(digitalRead(moduleGdo0_)==LOW) return false;
    const size_t packetLength=radio_.getPacketLength();
    if(packetLength==0 || packetLength>capacity) {
      radio_.startReceive();
      return false;
    }
    const int16_t state=radio_.readData(data,packetLength);
    if(state!=RADIOLIB_ERR_NONE) { radio_.startReceive(); return false; }
    length=packetLength;
    radio_.startReceive();
    return true;
  }
  int16_t rssi() { return ready_?static_cast<int16_t>(radio_.getRSSI()):-127; }
 private:
  Module module_;
  CC1101 radio_;
  bool ready_=false;
  uint8_t moduleGdo0_=2;
};
}
