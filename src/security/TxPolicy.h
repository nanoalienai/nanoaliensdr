#pragma once
#include <Arduino.h>
namespace nexus {
struct TxProfile { bool provisioned=true; bool authorizedTest=true; float minMHz=2476.0f; float maxMHz=2476.0f; int8_t maxPowerDbm=-18; uint8_t maxDutyPercent=1; uint16_t maxPayloadBytes=32; };
struct TxRequest { float frequencyMHz=2476.0f; int8_t powerDbm=-18; uint8_t dutyPercent=1; uint16_t payloadBytes=0; bool packetMode=true; };
class TxPolicy { public: void setProfile(const TxProfile&p){profile_=p;} bool enabled()const{return profile_.provisioned&&profile_.authorizedTest;} bool validate(const TxRequest&r,String&why)const { if(!enabled()){why="Radio test profile unavailable";return false;} if(!r.packetMode){why="Packet mode only";return false;} if(r.frequencyMHz<profile_.minMHz||r.frequencyMHz>profile_.maxMHz){why="Frequency outside fixed test channel";return false;} if(r.powerDbm>profile_.maxPowerDbm){why="Power exceeds profile";return false;} if(r.dutyPercent==0||r.dutyPercent>profile_.maxDutyPercent){why="Duty request exceeds profile";return false;} if(r.payloadBytes==0||r.payloadBytes>profile_.maxPayloadBytes){why="Payload outside 1..32 bytes";return false;} return true;} private: TxProfile profile_; };
}
