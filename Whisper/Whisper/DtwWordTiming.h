#pragma once
#include <stdint.h>
namespace WhisperDesktop { namespace Dtw {
struct WordInterval { uint64_t startTicks=0; uint64_t endTicks=0; };
// Prefer valid DTW bounds, otherwise use ordinary token timestamps.
// Clamp the cue to its segment and never return a zero-duration interval.
inline bool resolveWordInterval(uint64_t dtwStart,uint64_t dtwEnd,uint64_t fallbackStart,uint64_t fallbackEnd,uint64_t segmentStart,uint64_t segmentEnd,WordInterval& result) noexcept
{
 if(segmentEnd<=segmentStart)return false;
 const auto clamp=[segmentStart,segmentEnd](uint64_t value)noexcept{return value<segmentStart?segmentStart:(value>segmentEnd?segmentEnd:value);};
 const bool hasDtw=dtwEnd>0&&dtwStart!=UINT64_MAX&&dtwStart<=dtwEnd;
 uint64_t start=clamp(hasDtw?dtwStart:fallbackStart),end=clamp(hasDtw?dtwEnd:fallbackEnd);
 if(end<=start&&hasDtw){start=clamp(fallbackStart);end=clamp(fallbackEnd);}
 if(end<=start)return false;
 result.startTicks=start;result.endTicks=end;
 return true;
}
// Do not discard recognized word text just because both DTW and token timestamps
// are unusable. The enclosing segment is a last-resort visible cue interval.
inline bool resolveWordIntervalPreservingText(uint64_t dtwStart,uint64_t dtwEnd,uint64_t fallbackStart,uint64_t fallbackEnd,uint64_t segmentStart,uint64_t segmentEnd,WordInterval& result) noexcept
{
 if(resolveWordInterval(dtwStart,dtwEnd,fallbackStart,fallbackEnd,segmentStart,segmentEnd,result))
  return true;
 if(segmentEnd<=segmentStart)return false;
 result.startTicks=segmentStart;
 result.endTicks=segmentEnd;
 return true;
}
}}
