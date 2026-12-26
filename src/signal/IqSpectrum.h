#pragma once
#include <Arduino.h>
#include <WiFiUdp.h>
#include <math.h>
#include <cstring>

namespace nexus {
class IqSpectrum {
 public:
  static constexpr uint16_t N=256;
  static constexpr uint8_t Bins=N/2;
  static constexpr uint8_t History=48;
  bool begin(uint16_t port=9000) { port_=port; return udp_.begin(port_); }
  void poll() {
    const int packetSize=udp_.parsePacket();
    if(packetSize<=0) return;
    uint8_t raw[N*2];
    const int n=udp_.read(raw,sizeof(raw));
    if(n!=static_cast<int>(sizeof(raw))) { ++dropped_; return; }
    float re[N],im[N];
    float meanI=0,meanQ=0;
    for(uint16_t i=0;i<N;++i) { meanI+=raw[2*i]; meanQ+=raw[2*i+1]; }
    meanI/=N; meanQ/=N;
    for(uint16_t i=0;i<N;++i) {
      const float w=0.5f-0.5f*cosf(2.0f*PI*i/(N-1));
      re[i]=(static_cast<float>(raw[2*i])-meanI)*w;
      im[i]=(static_cast<float>(raw[2*i+1])-meanQ)*w;
    }
    fft(re,im);
    for(uint16_t i=0;i<Bins;++i) {
      const uint16_t src=(i+Bins/2)%Bins;
      const float mag=sqrtf(re[src]*re[src]+im[src]*im[src])/N;
      const float db=20.0f*log10f(mag+1.0e-6f);
      spectrum_[i]=constrain((db+90.0f)*2.0f,0.0f,100.0f);
    }
    memcpy(history_[head_],spectrum_,Bins*sizeof(float));
    head_=(head_+1)%History;
    if(rows_<History) ++rows_;
    ++frames_;
    lastBytes_=n;
  }
  const float* spectrum() const { return spectrum_; }
  uint32_t frames() const { return frames_; }
  uint32_t dropped() const { return dropped_; }
  uint8_t rows() const { return rows_; }
  uint16_t port() const { return port_; }
  const float* historyRow(uint8_t row) const {
    if(row>=rows_) return nullptr;
    const uint8_t oldest=(head_+History-rows_)%History;
    return history_[(oldest+row)%History];
  }
 private:
  WiFiUDP udp_;
  uint16_t port_=9000;
  float spectrum_[Bins]{};
  float history_[History][Bins]{};
  uint8_t head_=0,rows_=0;
  uint32_t frames_=0,dropped_=0,lastBytes_=0;
  static void fft(float* re,float* im) {
    for(uint16_t i=1,j=0;i<N;++i) {
      uint16_t bit=N>>1;
      for(;j&bit;bit>>=1) j^=bit;
      j^=bit;
      if(i<j) { float t=re[i];re[i]=re[j];re[j]=t;t=im[i];im[i]=im[j];im[j]=t; }
    }
    for(uint16_t len=2;len<=N;len<<=1) {
      const float angle=-2.0f*PI/len;
      const float wr0=cosf(angle),wi0=sinf(angle);
      for(uint16_t i=0;i<N;i+=len) {
        float wr=1,wi=0;
        for(uint16_t j=0;j<len/2;++j) {
          const uint16_t a=i+j,b=a+len/2;
          const float tr=wr*re[b]-wi*im[b],ti=wr*im[b]+wi*re[b];
          re[b]=re[a]-tr;im[b]=im[a]-ti;re[a]+=tr;im[a]+=ti;
          const float nw=wr*wr0-wi*wi0;wi=wr*wi0+wi*wr0;wr=nw;
        }
      }
    }
  }
};
}
