#pragma once
#include <SPI.h>
#include <RF24.h>
#include "../security/TxPolicy.h"
namespace nexus {
struct TxResult {
  bool detected=false, supported=true, attempted=false, acknowledged=false, success=false;
  String message;
};
class Nrf24Tx {
 public:
  Nrf24Tx(uint8_t ce,uint8_t csn,SPIClass* spi=nullptr):radio_(ce,csn),spi_(spi){}
  bool begin() {
    ready_=(spi_ ? radio_.begin(spi_) : radio_.begin()) && radio_.isChipConnected();
    if(!ready_) return false;
    radio_.setAutoAck(true);
    radio_.setRetries(5,10);
    radio_.setDataRate(RF24_250KBPS);
    radio_.setPALevel(RF24_PA_MIN);
    radio_.setChannel(76);
    radio_.enableDynamicPayloads();
    static const uint8_t address[6]="NXST1";
    radio_.openReadingPipe(1,address);
    radio_.startListening();
    return true;
  }
  TxResult send(const uint8_t* data,size_t len,const TxRequest& request,const TxPolicy& policy) {
    TxResult out; out.detected=ready_;
    if(!ready_) { out.supported=false; out.message="nRF24 unavailable"; return out; }
    String why;
    if(!policy.validate(request,why)) { out.message=why; return out; }
    if(data==nullptr || len==0 || len>32 || len!=request.payloadBytes) {
      out.message="Payload must be 1..32 bytes"; return out;
    }
    static const uint8_t address[6]="NXST1";
    radio_.stopListening();
    radio_.openWritingPipe(address);
    radio_.setChannel(76);
    radio_.setDataRate(RF24_250KBPS);
    radio_.setPALevel(RF24_PA_MIN);
    out.attempted=true;
    ++txAttempts_;
    out.acknowledged=radio_.write(data,static_cast<uint8_t>(len));
    if(out.acknowledged) ++txAcknowledged_; else ++txNoAck_;
    out.success=out.acknowledged;
    out.message=out.acknowledged?"Peer acknowledged packet":"Packet attempted; no peer ACK";
    radio_.startListening();
    return out;
  }
  bool selfTest(uint8_t& channel,uint8_t& dataRate,uint8_t& paLevel) {
    if(!ready_) return false;
    const bool connected=radio_.isChipConnected();
    channel=radio_.getChannel();
    dataRate=static_cast<uint8_t>(radio_.getDataRate());
    paLevel=static_cast<uint8_t>(radio_.getPALevel());
    return connected && channel==76 && dataRate==static_cast<uint8_t>(RF24_250KBPS) && paLevel==static_cast<uint8_t>(RF24_PA_MIN);
  }
  bool pollReceive(uint8_t* buffer,size_t capacity,size_t& length) {
    length=0;
    if(!ready_ || !radio_.available() || capacity<32) return false;
    uint8_t pipe=0;
    radio_.available(&pipe);
    const uint8_t payloadSize=radio_.getDynamicPayloadSize();
    if(payloadSize==0 || payloadSize>32) { radio_.flush_rx(); ++malformedRx_; return false; }
    radio_.read(buffer,payloadSize);
    length=payloadSize;
    ++rxPackets_;
    lastRxPipe_=pipe;
    return true;
  }
  uint32_t txAttempts() const { return txAttempts_; }
  uint32_t txAcknowledged() const { return txAcknowledged_; }
  uint32_t txNoAck() const { return txNoAck_; }
  uint32_t rxPackets() const { return rxPackets_; }
  uint32_t malformedRx() const { return malformedRx_; }
  uint8_t lastRxPipe() const { return lastRxPipe_; }
  bool ready() const { return ready_; }
  bool scanActivity(uint8_t* activity,size_t count) {
    if(!ready_ || activity==nullptr || count<126) return false;
    radio_.stopListening();
    radio_.setDataRate(RF24_1MBPS);
    for(uint8_t ch=0;ch<126;++ch) {
      radio_.setChannel(ch);
      radio_.startListening();
      delayMicroseconds(150);
      activity[ch]=radio_.testRPD()?1:0;
      radio_.stopListening();
    }
    radio_.setChannel(76);
    radio_.setDataRate(RF24_250KBPS);
    radio_.startListening();
    return true;
  }
 private:
  RF24 radio_;
  SPIClass* spi_=nullptr;
  bool ready_=false;
  uint32_t txAttempts_=0,txAcknowledged_=0,txNoAck_=0,rxPackets_=0,malformedRx_=0;
  uint8_t lastRxPipe_=0xFF;
};
}
