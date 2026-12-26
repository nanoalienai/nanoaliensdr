#pragma once
#include <SPI.h>
#include <RF24.h>
#include "../security/TxPolicy.h"
namespace nexus {
struct TxResult{bool detected=false,attempted=false,acknowledged=false;String message;};
class Nrf24Tx{public:Nrf24Tx(uint8_t ce,uint8_t csn):radio_(ce,csn){} bool begin(){if(!radio_.begin()||!radio_.isChipConnected())return false;radio_.setAutoAck(true);radio_.setRetries(5,10);radio_.setDataRate(RF24_250KBPS);radio_.setPALevel(RF24_PA_MIN);radio_.setChannel(76);radio_.setPayloadSize(32);return true;} TxResult send(const uint8_t*data,size_t len,const TxRequest&r,const TxPolicy&p){TxResult o;if(!ready_){o.message="nRF24 unavailable";return o;}String why;if(!p.validate(r,why)){o.message=why;return o;}if(len==0||len>32||len!=r.payloadBytes){o.message="Payload must be 1..32 bytes";return o;}static const uint8_t addr[6]="NXST1";radio_.stopListening();radio_.openWritingPipe(addr);radio_.setChannel(76);radio_.setPALevel(RF24_PA_MIN);o.attempted=true;o.acknowledged=radio_.write(data,len);o.message=o.acknowledged?"Peer acknowledged packet":"Packet attempted; no peer ACK";radio_.startListening();return o;} bool initialize(){ready_=begin();return ready_;} private:RF24 radio_;bool ready_=false;};
}
