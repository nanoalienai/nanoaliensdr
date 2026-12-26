#pragma once
#include <Arduino.h>
namespace nexus {
class TxRuntimeGuard {
 public:
  static constexpr uint8_t Capacity=128;
  bool reserve(uint32_t airtimeUs,String& why) {
    const uint32_t now=millis();
    prune(now);
    if(hasLast_ && uint32_t(now-last_)<250) { why="250 ms transmit interval"; return false; }
    if(count_==Capacity) { why="Airtime ledger full"; return false; }
    if(used_+airtimeUs>600000ULL) { why="1% rolling 60-second airtime budget exhausted"; return false; }
    entries_[tail_]={now,airtimeUs};
    tail_=(tail_+1)%Capacity;
    ++count_; used_+=airtimeUs; last_=now; hasLast_=true; why="reserved"; return true;
  }
  uint64_t used() const { return used_; }
  uint8_t count() const { return count_; }
 private:
  struct Entry { uint32_t at,us; };
  Entry entries_[Capacity]{};
  uint8_t head_=0,tail_=0,count_=0;
  uint64_t used_=0;
  uint32_t last_=0;
  bool hasLast_=false;
  void prune(uint32_t now) {
    while(count_ && uint32_t(now-entries_[head_].at)>=60000) {
      used_-=entries_[head_].us; head_=(head_+1)%Capacity; --count_;
    }
  }
};
}
