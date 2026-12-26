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
  Nrf24Tx(uint8_t ce,uint8_t csn):radio_(ce,csn){}
  bool begin() {
    ready_=radio_.begin() && radio_.isChipConnected();
    if(!ready_) return false;
    radio_.setAutoAck(true);
    radio_.setRetries(5,10);
    radio_.setDataRate(RF24_250KBPS);
    radio_.setPALevel(RF24_PA_MIN);
    radio_.setChannel(76);
    radio_.setPayloadSize(32);
    radio_.stopListening();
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
    radio_.setPALevel(RF24_PA_MIN);
    out.attempted=true;
    out.acknowledged=radio_.write(data,static_cast<uint8_t>(len));
    out.success=out.acknowledged;
    out.message=out.acknowledged?"Peer acknowledged packet":"Packet attempted; no peer ACK";
    radio_.startListening();
    return out;
  }
 private:
  RF24 radio_;
  bool ready_=false;
};
}
