// Diagnostic build: print the exact failing word-interval assertion.
#include "../../Whisper/Whisper/DtwAlignment.h"
#include "../../Whisper/Whisper/DtwWordTiming.h"
#include "../../Whisper/API/TranscribeStructs.h"
#include "../../Examples/WhisperDesktop/TranscriptSerializer.h"
#include <cstdio>
#include <vector>
#include <string>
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

bool testWordCueGrouping()
{
	using namespace Whisper;
	using WhisperDesktop::TranscriptSerializer::WordCueView;
	using WhisperDesktop::TranscriptSerializer::forEachWordCue;
	struct OwnedCue { uint64_t begin, end; std::string text; };
	auto collect=[](std::vector<OwnedCue>& out,const WordCueView& cue)
		{out.push_back({cue.begin,cue.end,std::string(cue.text)});return true;};
	auto fail=[](const char* why){std::printf("word cue regression: %s\n",why);return false;};

	sSegment segments[2]{};
	segments[0].time.begin.ticks=100; segments[0].time.end.ticks=900;
	segments[0].firstToken=0; segments[0].countTokens=5;
	segments[1].time.begin.ticks=1000; segments[1].time.end.ticks=1800;
	segments[1].firstToken=5; segments[1].countTokens=2;
	sToken tokens[7]{};
	auto setToken=[&](int i,const char* text,float weight,uint64_t start,uint64_t end)
	{
		tokens[i].text=text; tokens[i].vlen=weight;
		tokens[i].time.begin.ticks=start; tokens[i].time.end.ticks=end;
		tokens[i].timeDtwStart.ticks=start; tokens[i].timeDtw.ticks=end;
	};
	setToken(0,"Hel",0.2f,100,250);
	setToken(1,"lo",0.2f,250,400);
	setToken(2," world",0.5f,400,700);
	tokens[3].flags=Whisper::eTokenFlags::Special;
	setToken(4,"!",0.2f,700,850);
	setToken(5,"\xE6\x97\xA5",0.2f,1000,1300);
	setToken(6,"\xE6\x9C\xAC",0.2f,1300,1600);

	std::vector<OwnedCue> cues;
	if(!forEachWordCue(segments,2,tokens,[&](const WordCueView& cue){return collect(cues,cue);}))return fail("main iteration returned false");
	if(cues.size()!=4)return fail("expected Hello, world!, and two CJK cues");
	if(cues[0].text!="Hello"||cues[1].text!="world!"||
		cues[2].text!="\xE6\x97\xA5"||cues[3].text!="\xE6\x9C\xAC")
		return fail("word text grouping differs");
	if(cues[0].begin!=100||cues[0].end!=400||
		cues[1].begin!=400||cues[1].end!=850)return fail("English DTW intervals differ");
	if(cues[2].begin!=1000||cues[2].end!=1300||
		cues[3].begin!=1300||cues[3].end!=1600)return fail("CJK DTW intervals differ");

	sSegment one{}; one.time.begin.ticks=0; one.time.end.ticks=1000; one.countTokens=2;
	sToken leading[2]{};
	leading[0].text=" "; leading[0].vlen=0.1f;
	leading[0].time.begin.ticks=0; leading[0].time.end.ticks=100;
	leading[0].timeDtwStart.ticks=0; leading[0].timeDtw.ticks=100;
	leading[1].text="word"; leading[1].vlen=0.4f;
	leading[1].time.begin.ticks=100; leading[1].time.end.ticks=500;
	leading[1].timeDtwStart.ticks=100; leading[1].timeDtw.ticks=500;
	std::vector<OwnedCue> leadingCues;
	if(!forEachWordCue(&one,1,leading,[&](const WordCueView& cue){return collect(leadingCues,cue);}))return fail("leading-space iteration returned false");
	if(leadingCues.size()!=1||leadingCues[0].text!="word"||
		leadingCues[0].begin!=0||leadingCues[0].end!=500)return fail("leading-space grouping or DTW interval differs");

	// Keep tab trimming independently covered; use a hex escape so the fixture
	// cannot accidentally become the two literal characters backslash and 't'.
	leading[0].text="\\x09";
	leadingCues.clear();
	if(!forEachWordCue(&one,1,leading,[&](const WordCueView& cue){return collect(leadingCues,cue);}))
		return fail("leading-tab iteration returned false");
	if(leadingCues.size()!=1||leadingCues[0].text!="word")
		return fail("leading-tab trimming differs");
	leading[0].text=" ";

	leading[0].timeDtwStart.ticks=UINT64_MAX; leading[0].timeDtw.ticks=0;
	leading[1].timeDtwStart.ticks=UINT64_MAX; leading[1].timeDtw.ticks=0;
	leading[0].time.begin.ticks=leading[0].time.end.ticks=0;
	leading[1].time.begin.ticks=leading[1].time.end.ticks=0;
	leadingCues.clear();
	if(!forEachWordCue(&one,1,leading,[&](const WordCueView& cue){return collect(leadingCues,cue);}))return fail("fallback iteration returned false");
	if(leadingCues.size()!=1||leadingCues[0].begin!=0||leadingCues[0].end!=1000)return fail("proportional fallback interval differs");

	one.time.begin.ticks=one.time.end.ticks=0;
	leadingCues.clear();
	if(!forEachWordCue(&one,1,leading,[&](const WordCueView& cue){return collect(leadingCues,cue);})||
		!leadingCues.empty())return fail("invalid interval was not suppressed");
	one.time.end.ticks=1000;
	int emitted=0;
	if(forEachWordCue(&one,1,leading,[&](const WordCueView&){++emitted;return false;})||emitted!=1)return fail("sink failure did not stop after one cue");
	return true;
}

bool testWordIntervals()
{
 auto fail=[](int line){std::printf("word interval regression failed at line %d\n",line);return false;};
 using WhisperDesktop::Dtw::WordInterval;WordInterval v;
 if(!WhisperDesktop::Dtw::resolveWordInterval(200,700,180,720,100,900,v)||v.startTicks!=200||v.endTicks!=700)return fail(__LINE__);
 if(!WhisperDesktop::Dtw::resolveWordInterval(50,1200,250,500,100,900,v)||v.startTicks!=100||v.endTicks!=900)return fail(__LINE__);
 if(!WhisperDesktop::Dtw::resolveWordInterval(0,0,250,500,100,900,v)||v.startTicks!=250||v.endTicks!=500)return fail(__LINE__);
 if(!WhisperDesktop::Dtw::resolveWordInterval(300,300,280,430,100,900,v)||v.startTicks!=280||v.endTicks!=430)return fail(__LINE__);
 if(WhisperDesktop::Dtw::resolveWordInterval(0,0,300,300,100,900,v))return fail(__LINE__);
 if(!WhisperDesktop::Dtw::resolveWordInterval(0,200,0,200,0,900,v)||v.startTicks!=0||v.endTicks!=200)return fail(__LINE__);
 if(!WhisperDesktop::Dtw::resolveWordInterval(UINT64_MAX,700,320,500,100,900,v)||v.startTicks!=320||v.endTicks!=500)return fail(__LINE__);
 if(!WhisperDesktop::Dtw::resolveWordIntervalPreservingText(0,0,300,300,100,900,0,1,2,v)||v.startTicks!=100||v.endTicks!=500)return fail(__LINE__);
 if(!WhisperDesktop::Dtw::resolveWordIntervalPreservingText(0,0,300,300,100,900,1,1,2,v)||v.startTicks!=500||v.endTicks!=900)return fail(__LINE__);
 if(WhisperDesktop::Dtw::resolveWordIntervalPreservingText(0,0,300,300,500,500,0,1,2,v))return fail(__LINE__);
 if(!WhisperDesktop::Dtw::startsWithCjkCodePoint("\xE6\x97\xA5")||
    !WhisperDesktop::Dtw::startsWithCjkCodePoint("\xE3\x81\x82")||
    WhisperDesktop::Dtw::startsWithCjkCodePoint("English")||
    !WhisperDesktop::Dtw::startsWithCjkCodePoint("\xE6")||
    WhisperDesktop::Dtw::startsWithCjkCodePoint("\xF0\x9F")||
    WhisperDesktop::Dtw::startsWithCjkCodePoint("\x80"))return fail(__LINE__);
 if(WhisperDesktop::Dtw::countUtf8CodePoints("\xE6\x97\xA5\xE6\x9C\xAC")!=2)return fail(__LINE__);
 if(WhisperDesktop::Dtw::fallbackTokenWeight(0.0f,"hello")!=5)return fail(__LINE__);
 if(WhisperDesktop::Dtw::fallbackTokenWeight(1.25f,"hello")!=1250)return fail(__LINE__);
 return true;
}
}
int main()
{
 static_assert(sizeof(void*)!=8||sizeof(Whisper::sToken)==64,"sToken ABI mismatch");
 if(!testReferencePaths()||!testTokenRanges()||!testWordCueGrouping()||!testWordIntervals())return 1;
 std::puts("DTW reference-path and word-timing regression tests passed.");return 0;
}
