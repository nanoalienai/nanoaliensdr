#pragma once
#include <Arduino.h>
#include <math.h>
#include <cstring>
namespace nexus {
// Receiver-independent DSP. Native ESP32 RF capture feeds signed I/Q frames;
// no UDP listener or host-side IQ forwarder exists in this pipeline.
class IqSpectrum {
 public:
  static constexpr uint16_t N=256, Bins=N, ConstellationPoints=128;
  static constexpr uint8_t History=48;
  bool push(const int16_t* iq,size_t samples,uint32_t centerHz,uint32_t rateHz) {
    if(!iq || samples<N || !rateHz) return false;
    float re[N],im[N],mi=0,mq=0;
    for(uint16_t i=0;i<N;++i){mi+=iq[2*i];mq+=iq[2*i+1];}
    mi/=N;mq/=N;
    for(uint16_t i=0;i<N;++i){float w=.5f-.5f*cosf(2*PI*i/(N-1));re[i]=(iq[2*i]-mi)*w;im[i]=(iq[2*i+1]-mq)*w;}
    fft(re,im);
    for(uint16_t i=0;i<N;++i){uint16_t k=(i+N/2)%N;float m=sqrtf(re[k]*re[k]+im[k]*im[k])/N;float db=20*log10f(m+1e-6f);bins_[i]=constrain((db+90)*2,0.0f,100.0f);}
    for(uint16_t i=0;i<ConstellationPoints;++i){uint16_t k=(i*N)/ConstellationPoints;ci_[i]=iq[2*k]/512.0f;cq_[i]=iq[2*k+1]/512.0f;}
    memcpy(history_[head_],bins_,sizeof(bins_));head_=(head_+1)%History;if(rows_<History)++rows_;
    centerHz_=centerHz;rateHz_=rateHz;++frames_;return true;
  }
  const float* bins()const{return bins_;} const float* constellationI()const{return ci_;} const float* constellationQ()const{return cq_;}
  const float* historyRow(uint8_t row)const{if(row>=rows_)return nullptr;uint8_t first=(head_+History-rows_)%History;return history_[(first+row)%History];}
  uint32_t frames()const{return frames_;}uint32_t centerHz()const{return centerHz_;}uint32_t rateHz()const{return rateHz_;}uint8_t rows()const{return rows_;}
 private:
  float bins_[Bins]{},history_[History][Bins]{},ci_[ConstellationPoints]{},cq_[ConstellationPoints]{};
  uint8_t head_=0,rows_=0;uint32_t frames_=0,centerHz_=0,rateHz_=0;
  static void fft(float*r,float*i){for(uint16_t n=1,j=0;n<N;++n){uint16_t b=N>>1;for(;j&b;b>>=1)j^=b;j^=b;if(n<j){float t=r[n];r[n]=r[j];r[j]=t;t=i[n];i[n]=i[j];i[j]=t;}}for(uint16_t len=2;len<=N;len<<=1){float a=-2*PI/len,wr0=cosf(a),wi0=sinf(a);for(uint16_t n=0;n<N;n+=len){float wr=1,wi=0;for(uint16_t j=0;j<len/2;++j){uint16_t x=n+j,y=x+len/2;float tr=wr*r[y]-wi*i[y],ti=wr*i[y]+wi*r[y];r[y]=r[x]-tr;i[y]=i[x]-ti;r[x]+=tr;i[x]+=ti;float nw=wr*wr0-wi*wi0;wi=wr*wi0+wi*wr0;wr=nw;}}}}
};
}