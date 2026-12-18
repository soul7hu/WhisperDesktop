#include "../../Whisper/Whisper/DtwAlignment.h"
#include "../../Whisper/Whisper/DtwWordTiming.h"
#include "../../Whisper/API/TranscribeStructs.h"
#include <cstdio>
#include <vector>
namespace {
using Whisper::Dtw::PathPoint;
bool samePath(const std::vector<float>& costs,uint32_t tokens,uint32_t frames,const PathPoint* expected,size_t count,const char* name)
{
 std::vector<PathPoint> path;
 if(!Whisper::Dtw::computePath(costs,tokens,frames,path)){std::printf("%s: computePath failed\n",name);return false;}
 if(path.size()!=count){std::printf("%s: expected %zu points, got %zu\n",name,count,path.size());return false;}
 for(size_t i=0;i<count;i++)if(path[i].token!=expected[i].token||path[i].frame!=expected[i].frame){std::printf("%s: point %zu differs\n",name,i);return false;}
 return true;
}
bool testReferencePaths()
{
 const PathPoint p1[]={{0,0},{1,0},{1,1},{1,2}},p2[]={{0,0},{1,1},{2,2},{2,3}};
 const PathPoint p3[]={{0,0},{1,0},{2,0},{2,1},{2,2},{2,3},{2,4}};
 const PathPoint p4[]={{0,0},{1,0},{2,0},{3,0},{3,1},{3,2}};
 if(!samePath({0,0,0,0,5,0},2,3,p1,_countof(p1),"tie-break"))return false;
 if(!samePath({0.2f,0.8f,1.3f,1.5f,1.8f,0.1f,0.7f,1.2f,2.1f,1.7f,0.2f,0.1f},3,4,p2,_countof(p2),"diagonal"))return false;
 if(!samePath({0,0,0,0,0,0,3,2,1,0,0,3,2,1,0},3,5,p3,_countof(p3),"frame-extended"))return false;
 if(!samePath({1,0,2,2,1,0,0,1,2,0,0,0},4,3,p4,_countof(p4),"token-extended"))return false;
 std::vector<PathPoint> path;
 if(Whisper::Dtw::computePath({1.0f},2,3,path)||Whisper::Dtw::computePath({},0,0,path)){std::puts("invalid DTW input accepted");return false;}
 return true;
}
bool testTokenRanges()
{
 const std::vector<PathPoint> path={{0,0},{1,0},{1,1},{1,2}};
 std::vector<Whisper::Dtw::TokenFrameRange> ranges;
 return Whisper::Dtw::collectTokenFrameRanges(path,2,3,ranges)&&ranges.size()==2&&ranges[0].firstFrame==0&&ranges[0].lastFrame==0&&ranges[1].firstFrame==0&&ranges[1].lastFrame==2;
}
bool testWordIntervals()
{
 using WhisperDesktop::Dtw::WordInterval;WordInterval v;
 if(!WhisperDesktop::Dtw::resolveWordInterval(200,700,180,720,100,900,v)||v.startTicks!=200||v.endTicks!=700)return false;
 if(!WhisperDesktop::Dtw::resolveWordInterval(50,1200,250,500,100,900,v)||v.startTicks!=100||v.endTicks!=900)return false;
 if(!WhisperDesktop::Dtw::resolveWordInterval(0,0,250,500,100,900,v)||v.startTicks!=250||v.endTicks!=500)return false;
 if(!WhisperDesktop::Dtw::resolveWordInterval(300,300,280,430,100,900,v)||v.startTicks!=280||v.endTicks!=430)return false;
 if(WhisperDesktop::Dtw::resolveWordInterval(0,0,300,300,100,900,v))return false;
 if(!WhisperDesktop::Dtw::resolveWordInterval(0,200,0,200,0,900,v)||v.startTicks!=0||v.endTicks!=200)return false;
 if(!WhisperDesktop::Dtw::resolveWordInterval(UINT64_MAX,700,320,500,100,900,v)||v.startTicks!=320||v.endTicks!=500)return false;
 if(!WhisperDesktop::Dtw::resolveWordIntervalPreservingText(0,0,300,300,100,900,0,1,2,v)||v.startTicks!=100||v.endTicks!=500)return false;
 if(!WhisperDesktop::Dtw::resolveWordIntervalPreservingText(0,0,300,300,100,900,1,1,2,v)||v.startTicks!=500||v.endTicks!=900)return false;
 if(WhisperDesktop::Dtw::resolveWordIntervalPreservingText(0,0,300,300,500,500,0,1,2,v))return false;
 if(!WhisperDesktop::Dtw::startsWithCjkCodePoint("\xE6\x97\xA5")||
    !WhisperDesktop::Dtw::startsWithCjkCodePoint("\xE3\x81\x82")||
    WhisperDesktop::Dtw::startsWithCjkCodePoint("English")||
    !WhisperDesktop::Dtw::startsWithCjkCodePoint("\xE6")||
    WhisperDesktop::Dtw::startsWithCjkCodePoint("\xF0\x9F")||
    WhisperDesktop::Dtw::startsWithCjkCodePoint("\x80"))return false;
 if(WhisperDesktop::Dtw::countUtf8CodePoints("\xE6\x97\xA5\xE6\x9C\xAC")!=2)return false;
 if(WhisperDesktop::Dtw::fallbackTokenWeight(0.0f,"hello")!=5)return false;
 if(WhisperDesktop::Dtw::fallbackTokenWeight(1.25f,"hello")!=1250)return false;
 return true;
}
}
int main()
{
 static_assert(sizeof(void*)!=8||sizeof(Whisper::sToken)==64,"sToken ABI mismatch");
 if(!testReferencePaths()||!testTokenRanges()||!testWordIntervals())return 1;
 std::puts("DTW reference-path and word-timing regression tests passed.");return 0;
}
