// Faithful port of VAD (branch vs master) + the real capture loop from
// ContextImpl.capture.cpp:237-250, to measure what the calibration gate costs.
#include <cstdio>
#include <cstring>
#include <cmath>
#include <complex>
#include <memory>
#include <algorithm>
#include <vector>
using cplx = std::complex<float>;
static constexpr uint32_t FFT_POINTS = 256;
static constexpr float mulInt16FromFloat = 32768.0f;
static constexpr float SAMPLE_RATE = 16000.0f;
static constexpr float FFT_STEP = SAMPLE_RATE / FFT_POINTS;

struct VAD {
  std::unique_ptr<cplx[]> fft_signal;
  struct Feature { float energy, F, SFM; };
  const Feature primThresh{40,185,5};
  struct State { Feature currThresh{}, minFeature{}, curr{}; uint32_t lastSpeech; float silenceRun; uint32_t i, calibrationFrames; bool calibrationComplete; };
  State state{};
  bool gated;
  VAD(bool g): gated(g) { fft_signal=std::make_unique<cplx[]>(FFT_POINTS); clear(true); }

  void clear(bool reset=true){
    Feature cal{}; uint32_t cf=0; bool cc=false;
    if(!reset){ cal=state.minFeature; cf=state.calibrationFrames; cc=state.calibrationComplete; }
    memset(&state,0,sizeof(State));
    state.currThresh=primThresh; state.minFeature=cal;
    state.calibrationFrames=cf; state.calibrationComplete=cc;
  }
  // exact recursive Cooley-Tukey from the source
  static inline void fft_rec(cplx* buf, cplx* out, size_t n, size_t step){
    if(step<n){
      fft_rec(out,buf,n,step*2);
      fft_rec(out+step,buf+step,n,step*2);
      for(size_t i=0;i<n;i+=2*step){
        const float mul=(float)M_PI*(float)(int)i/(float)(int)n;
        const cplx ex{std::cos(-mul),std::sin(-mul)};   // == XMScalarSinCos(&sine,&cosine,-mul)
        cplx t=ex*out[i+step];
        buf[i/2]=out[i]+t;
        buf[(i+n)/2]=out[i]-t;
      }
    }
  }
  void fft() const {
    cplx out[FFT_POINTS];
    memcpy(&out[0], fft_signal.get(), FFT_POINTS*sizeof(cplx));
    fft_rec(fft_signal.get(), out, FFT_POINTS, 1);
  }
  static float computeEnergy(const float* r){ double s=0; for(uint32_t i=0;i<FFT_POINTS;i++){float f=r[i]*mulInt16FromFloat; f*=f; s+=f;} return std::sqrt((float)(s*(1.0/FFT_POINTS))); }
  static float computeDominant(const cplx* sp){ float mx=0; int f=0; for(int i=0;i<(int)FFT_POINTS/2;i++){float re=sp[i].real(), im=sp[i].imag(); float q=re*re+im*im; if(q<=mx) continue; mx=q; f=i;} return (float)f*FFT_STEP; }
  static float sfm(const cplx* sp){ double a=0,g=0; for(uint32_t i=0;i<FFT_POINTS;i++){float s=std::abs(sp[i]); a+=s; g+=std::log(std::max(s,1.0e-12f));}
    a/=FFT_POINTS; if(!std::isfinite(a)||a<=1.0e-12) return 0; g=std::exp(g/FFT_POINTS); double r=g/a; if(!std::isfinite(r)||r<=0) return 0; float q=-10.f*std::log10((float)r); return std::isfinite(q)?q:0; }

  size_t detect(const float* rsi, size_t frames){
    Feature currThresh=state.currThresh, minFeature=state.minFeature, curr=state.curr;
    uint32_t calibrationFrames=state.calibrationFrames; bool calibrationComplete=state.calibrationComplete;
    size_t lastSpeech=state.lastSpeech; float silenceRun=state.silenceRun; size_t i=state.i;
    rsi += i*FFT_POINTS;
    for(; i<frames; i++, rsi+=FFT_POINTS){
      for(uint32_t j=0;j<FFT_POINTS;j++) fft_signal[j]={rsi[j]*mulInt16FromFloat,0.f};
      fft();
      curr.energy=computeEnergy(rsi);
      if(gated){
        if(!calibrationComplete && curr.energy<=1.0f) continue;
        curr.F=computeDominant(fft_signal.get()); curr.SFM=sfm(fft_signal.get());
        if(!calibrationComplete){
          if(calibrationFrames==0) minFeature=curr;
          else { minFeature.energy=std::min(minFeature.energy,curr.energy); minFeature.F=std::min(minFeature.F,curr.F); minFeature.SFM=std::min(minFeature.SFM,curr.SFM); }
          if(++calibrationFrames>=30) calibrationComplete=true;
        }
      } else {
        curr.F=computeDominant(fft_signal.get()); curr.SFM=sfm(fft_signal.get());
        if(i==0) minFeature=curr;
        else if(i<30){ minFeature.energy=std::min(minFeature.energy,curr.energy); minFeature.F=std::min(minFeature.F,curr.F); minFeature.SFM=std::min(minFeature.SFM,curr.SFM); }
      }
      currThresh.energy=primThresh.energy*std::log10(std::max(minFeature.energy,1.0f));
      uint8_t c=0;
      if((curr.energy-minFeature.energy)>=currThresh.energy) c=1;
      if((curr.F-minFeature.F)>=currThresh.F) c++;
      if((curr.SFM-minFeature.SFM)>=primThresh.SFM) c++;
      if(c>1){ lastSpeech=(i+1)*FFT_POINTS; silenceRun=0; }
      else { silenceRun+=1.f; if(curr.energy>1.0f) minFeature.energy=std::max(1.0f,((silenceRun*minFeature.energy)+curr.energy)/(silenceRun+1)); }
      currThresh.energy=primThresh.energy*std::log10(std::max(minFeature.energy,1.0f));
    }
    state.minFeature=minFeature; state.lastSpeech=(uint32_t)lastSpeech; state.silenceRun=silenceRun;
    state.i=(uint32_t)i; state.calibrationFrames=calibrationFrames; state.calibrationComplete=calibrationComplete;
    return lastSpeech;
  }
};

static void fill_speech(std::vector<float>& v, size_t n, size_t off){
  for(size_t i=0;i<n;i++){ float t=(float)(off+i);
    v[i]=0.10f*std::sin(2.f*3.14159265f*220.f*t/16000.f)
        +0.04f*std::sin(2.f*3.14159265f*880.f*t/16000.f)
        +0.02f*(float)((int)((i*2654435761u)%2000)/1000.0-1.0); }
}
static void fill_zero(std::vector<float>& v,size_t n){ for(size_t i=0;i<n;i++) v[i]=0.0f; }



#include <random>
static std::mt19937 rng(12345);
static std::normal_distribution<float> gauss(0.0f,1.0f);

// Broadband room noise at a given RMS (float scale; 1.0 float == 32768 int16)
static void room(std::vector<float>& v, float rms){ for(auto& x:v) x = rms*gauss(rng); }
// Speech-like: harmonic stack + AM at syllable rate + broadband bursts
static void speech(std::vector<float>& v, size_t off, float amp){
  for(size_t i=0;i<v.size();i++){
    float t=(float)(off+i)/16000.0f;
    float f0 = 120.0f + 25.0f*std::sin(2*3.14159265f*0.7f*t);
    float am = 0.55f + 0.45f*std::sin(2*3.14159265f*4.0f*t);
    float s=0;
    for(int h=1;h<=12;h++) s += std::sin(2*3.14159265f*f0*h*t)/(float)h;
    s = s*0.25f + 0.35f*gauss(rng);
    v[i] = amp*am*s;
  }
}
static void scen(const char* name, size_t lead, size_t sp, float noiseRms){
  std::vector<float> all((lead+sp)*FFT_POINTS);
  std::vector<float> a(lead*FFT_POINTS); room(a, noiseRms);
  memcpy(all.data(), a.data(), a.size()*sizeof(float));
  std::vector<float> b(sp*FFT_POINTS); speech(b, lead*256, 0.12f);
  memcpy(all.data()+lead*256, b.data(), b.size()*sizeof(float));
  std::printf("%s\n", name);
  for(int br=1;br>=0;br--){
    VAD v(br==1);
    size_t ls=v.detect(all.data(), lead+sp);
    double pct = (lead+sp)? 100.0*ls/((double)(lead+sp)*256) : 0;
    std::printf("   %-6s lastSpeech=%-7zu (%5.1f%% of buffer)  cal=%s\n",
      br?"BRANCH":"MASTER", ls, pct, v.state.calibrationComplete?"done":"NOT-done");
  }
}
int main(){
  std::printf("Buffer is CLEARED on each no-voice tick (dropStartSilence path),\n");
  std::printf("exactly as ContextImpl.capture.cpp:242-247 does.\n\n");
  const size_t total=900, tick=15;
  std::vector<float> pcm(total*FFT_POINTS);
  room(pcm, 0.0005f);
  for(size_t start=60; start+120<total; start+=220){
    std::vector<float> b(120*FFT_POINTS); speech(b, start*256, 0.12f);
    for(size_t i=0;i<b.size();i++) pcm[start*256+i] += b[i];
  }
  for(int br=1;br>=0;br--){
    VAD v(br==1);
    std::vector<float> buf; size_t pos=0, clears=0, lastVoice=0;
    while(pos<total){
      size_t n=std::min(tick,total-pos);
      buf.insert(buf.end(), pcm.begin()+pos*256, pcm.begin()+(pos+n)*256);
      pos+=n;
      size_t ls=v.detect(buf.data(), buf.size()/256);
      if(ls==0){
        if(buf.size()<4000) continue;         // dropStartSilence=0.25s
        buf.clear(); v.clear(false); clears++; continue;
      }
      lastVoice=ls; buf.clear(); v.clear(false); clears++;
    }
    std::printf("  %-6s clears=%-3zu  lastVoice=%-7zu (%5.1f%%)  cal=%s frames=%u\n",
      br?"BRANCH":"MASTER", clears, lastVoice, 100.0*lastVoice/((double)total*256),
      v.state.calibrationComplete?"done":"NOT-done", v.state.calibrationFrames);
  }
  return 0;
}
