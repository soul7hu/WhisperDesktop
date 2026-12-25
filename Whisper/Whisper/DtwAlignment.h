#pragma once
#include <algorithm>
#include <cstddef>
#include <stdint.h>
#include <limits>
#include <vector>
namespace Whisper { namespace Dtw {
struct PathPoint { int32_t token; int32_t frame; };
struct TokenFrameRange { int32_t firstFrame=-1; int32_t lastFrame=-1; };
// Full-matrix DTW matching whisper.cpp: origin-to-end path and identical
// strict-comparison tie handling. Costs are row-major [token][frame].
inline bool computePath(const std::vector<float>& cost,uint32_t nTokens,uint32_t nFrames,std::vector<PathPoint>& path)
{
 path.clear();
 if(nTokens==0||nFrames==0||nTokens>(uint32_t)std::numeric_limits<int32_t>::max()||nFrames>(uint32_t)std::numeric_limits<int32_t>::max())return false;
 const size_t maxSize=std::numeric_limits<size_t>::max();
 if((size_t)nTokens>maxSize/(size_t)nFrames||cost.size()!=(size_t)nTokens*nFrames)return false;
 const size_t stride=(size_t)nTokens+1,frames=(size_t)nFrames+1;
 if(stride>maxSize/frames)return false;
 const size_t matrixSize=stride*frames;
 constexpr float inf=std::numeric_limits<float>::infinity();
 std::vector<float> cumulative(matrixSize,inf);
 std::vector<uint8_t> trace(matrixSize,0xFF);
 const auto at=[stride](size_t token,size_t frame)noexcept{return frame*stride+token;};
 cumulative[at(0,0)]=0.0f;
 for(uint32_t frame=1;frame<=nFrames;frame++) for(uint32_t token=1;token<=nTokens;token++)
 {
  const float c0=cumulative[at(token-1,frame-1)],c1=cumulative[at(token-1,frame)],c2=cumulative[at(token,frame-1)];
  float previous;uint8_t direction;
  if(c0<c1&&c0<c2){previous=c0;direction=0;}
  else if(c1<c0&&c1<c2){previous=c1;direction=1;}
  else{previous=c2;direction=2;}
  cumulative[at(token,frame)]=cost[(size_t)(token-1)*nFrames+(frame-1)]+previous;
  trace[at(token,frame)]=direction;
 }
 for(uint32_t frame=0;frame<=nFrames;frame++)trace[at(0,frame)]=2;
 for(uint32_t token=0;token<=nTokens;token++)trace[at(token,0)]=1;
 if((size_t)nFrames>path.max_size() || (size_t)nTokens>path.max_size()-(size_t)nFrames+1)return false;
 path.reserve((size_t)nTokens+nFrames-1);
 size_t token=nTokens,frame=nFrames;
 while(token>0||frame>0)
 {
  path.push_back({(int32_t)token-1,(int32_t)frame-1});
  const uint8_t direction=trace[at(token,frame)];
  if(direction==0&&token>0&&frame>0){token--;frame--;}
  else if(direction==1&&token>0)token--;
  else if(direction==2&&frame>0)frame--;
  else{path.clear();return false;}
 }
 std::reverse(path.begin(),path.end());
 return !path.empty();
}
// Collect the first and last non-boundary frame visited for every token.
inline bool collectTokenFrameRanges(const std::vector<PathPoint>& path,uint32_t nTokens,uint32_t nFrames,std::vector<TokenFrameRange>& ranges)
{
 ranges.assign(nTokens,TokenFrameRange{});
 if(nTokens==0||nFrames==0||path.empty())return false;
 int32_t previousToken=-1,previousFrame=-1;
 for(const PathPoint& point:path)
 {
  if(point.token < -1||point.token >= (int32_t)nTokens||point.frame < -1||point.frame >= (int32_t)nFrames)return false;
  if(previousToken>=0&&(point.token<previousToken||point.frame<previousFrame||point.token-previousToken>1||point.frame-previousFrame>1))return false;
  if(point.token>=0&&point.frame>=0)
  {
   TokenFrameRange& range=ranges[(size_t)point.token];
   if(range.firstFrame<0)range.firstFrame=point.frame;
   range.lastFrame=point.frame;
  }
  previousToken=point.token;previousFrame=point.frame;
 }
 for(const TokenFrameRange& range:ranges)if(range.firstFrame<0||range.lastFrame<range.firstFrame)return false;
 return true;
}
}}
