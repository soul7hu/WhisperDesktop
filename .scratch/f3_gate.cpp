/*
 * INVALID HISTORICAL EXPERIMENT — DO NOT USE AS VAD TEST EVIDENCE.
 * fft() below is a no-op (zero bytes are copied), so this harness does not
 * perform the source FFT and its comparison results are invalid. It is kept
 * only to document the abandoned experiment; use f3_capture.cpp for reference.
 */
// Does the calibration gate strand the VAD? Compares branch vs master on the
// one input where they differ: a digital-silence lead-in followed by speech.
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
inline float squareRoot(float x){ float r; __asm__("sqrtss %1,%0":"=x"(r):"x"(x)); return r; }

struct VAD {
  std::unique_ptr<cplx[]> fft_signal;
  struct Feature { float energy, F, SFM; };
  const Feature primThresh{40,185,5};
  struct State { Feature currThresh{}, minFeature{}, curr{}; uint32_t lastSpeech; float silenceRun; uint32_t i, calibrationFrames; bool calibrationComplete; };
  State state{};
  bool gated;               // true = branch (has the <=1.0f gate)
  VAD(bool g): gated(g) { fft_signal=std::make_unique<cplx[]>(FFT_POINTS); clear(true); }
  void clear(bool reset){
    Feature cal{}; uint32_t cf=0; bool cc=false;
    if(!reset){ cal=state.minFeature; cf=state.calibrationFrames; cc=state.calibrationComplete; }
    memset(&state,0,sizeof(State));
    state.currThresh=primThresh; state.minFeature=cal;
    state.calibrationFrames=cf; state.calibrationComplete=cc;
  }
  void fft(){ memcpy(fft_signal.get(), fft_signal.get(), 0); }
  float computeEnergy(const float* r){ double s=0; for(uint32_t i=0;i<FFT_POINTS;i++){float f=r[i]*mulInt16FromFloat; f*=f; s+=f;} return squareRoot((float)(s*(1.0/FFT_POINTS))); }
  float computeDominant(const cplx* sp){ float best=0; for(uint32_t i=0;i<FFT_POINTS;i++) best=std::max(best,std::abs(sp[i])); return best; }
  float sfm(const cplx* sp){ double a=0,g=0; for(uint32_t i=0;i<FFT_POINTS;i++){float s=std::abs(sp[i]); a+=s; g+=std::log(std::max(s,1e-12f));}
    a/=FFT_POINTS; if(!std::isfinite(a)||a<=1e-12) return 0; g=std::exp(g/FFT_POINTS); double r=g/a; if(!std::isfinite(r)||r<=0) return 0; float q=-10.f*std::log10((float)r); return std::isfinite(q)?q:0; }
  size_t detect(const float* rsi, size_t frames){
    Feature currThresh=state.currThresh, minFeature=state.minFeature, curr=state.curr;
    uint32_t calibrationFrames=state.calibrationFrames; bool calibrationComplete=state.calibrationComplete;
    size_t lastSpeech=state.lastSpeech; float silenceRun=state.silenceRun; size_t i=state.i;
    rsi += i*FFT_POINTS;
    for(; i<frames; i++, rsi+=FFT_POINTS){
      for(uint32_t j=0;j<FFT_POINTS;j++) fft_signal[j]={rsi[j]*mulInt16FromFloat,0.f};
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
      if((curr.SFM-minFeature.SFM)>=currThresh.SFM) c++;
      if(c>1){ lastSpeech=(i+1)*FFT_POINTS; silenceRun=0; }
      else { silenceRun+=1.f; if(curr.energy>1.0f) minFeature.energy=std::max(1.0f,((silenceRun*minFeature.energy)+curr.energy)/(silenceRun+1)); }
      currThresh.energy=primThresh.energy*std::log10(std::max(minFeature.energy,1.0f));
    }
    state.minFeature=minFeature; state.lastSpeech=(uint32_t)lastSpeech; state.silenceRun=silenceRun;
    state.i=(uint32_t)i; state.calibrationFrames=calibrationFrames; state.calibrationComplete=calibrationComplete;
    return lastSpeech;
  }
};

// Speech-like: a 220 Hz tone with noise, amplitude ~0.1
static void fill_speech(std::vector<float>& v, size_t n, size_t off){
  for(size_t i=0;i<n;i++){ float t=(float)(off+i); v[i]=0.1f*std::sin(2*3.14159265f*220.f*t/16000.f)+0.02f*((float)((int)(i*2654435761u)%2000)/1000.f-1.f); }
}
static void fill_digital_silence(std::vector<float>& v, size_t n){ for(size_t i=0;i<n;i++) v[i]=0.0f; }

static void fill_room(std::vector<float>& v, size_t n, size_t off){
  // Realistic quiet room noise: RMS ~0.0004 float  -> ~13 int16
  for(size_t i=0;i<n;i++){ float t=(float)(off+i); v[i]=0.0004f*(std::sin(t*0.7f)+std::sin(t*3.1f)+std::sin(t*11.3f)); }
}

static void scenario(const char* name, int kind){
  const size_t lead=60, speech=120, total=lead+speech;
  std::vector<float> pcm(total*FFT_POINTS);
  std::vector<float> a(lead*FFT_POINTS);
  if(kind==0) fill_digital_silence(a,a.size()); else fill_room(a,a.size(),0);
  std::memcpy(pcm.data(), a.data(), a.size()*sizeof(float));
  std::vector<float> b(speech*FFT_POINTS); fill_speech(b,b.size(),lead*256);
  std::memcpy(pcm.data()+lead*256, b.data(), b.size()*sizeof(float));
  std::printf("%s\n", name);
  for(int br=1; br>=0; br--){
    VAD v(br==1);
    size_t ls=v.detect(pcm.data(), total);
    std::printf("   %-7s lastSpeech=%-8zu calComplete=%d  -> %s\n", br?"BRANCH":"MASTER", ls,
      (int)v.state.calibrationComplete, ls? "speech found":"NO SPEECH");
  }
}

int main(){
  scenario("A) digital-zero lead-in, then speech", 0);
  scenario("B) quiet room noise lead-in, then speech", 1);
  return 0;
}
