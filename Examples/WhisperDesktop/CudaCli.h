#pragma once
// Classic whisper.cpp CUDA CLI contract; deliberately independent of Vulkan.
#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#include "TranscriptModel.h"
#include "VadPlan.h"
namespace WhisperDesktop { namespace CudaCli
{
	inline std::wstring quoteArgument(const std::wstring& arg)
	{
		std::wstring r=L"\"";std::size_t n=0;
		for(wchar_t c:arg){if(c==L'\\'){++n;continue;}if(c==L'"'){r.append(n*2+1,L'\\');r.push_back(L'"');}else{r.append(n,L'\\');r.push_back(c);}n=0;}
		r.append(n*2,L'\\');r.push_back(L'"');return r;
	}
	struct Options{std::wstring executable,model,input,outputPrefix;std::string language="auto";bool translate=false;int device=-1,threads=0;};
	inline std::string languageCode( std::uint32_t key )
	{
		if( key == UINT32_MAX ) return "auto";
		std::string value;
		for( int i = 0; i < 4; ++i )
		{
			const char c = static_cast<char>( ( key >> ( 8 * i ) ) & 0xFF );
			if( c == '\0' ) break;
			value.push_back( c );
		}
		return value.empty() ? "auto" : value;
	}
	inline bool valid(const Options&o)noexcept
	{return !o.executable.empty()&&!o.model.empty()&&!o.input.empty()&&!o.outputPrefix.empty()&&o.device>=-1&&o.device<=127&&o.threads>=0&&o.threads<=256&&!o.language.empty()&&std::all_of(o.language.begin(),o.language.end(),[](unsigned char c){return std::isalnum(c)||c=='-';});}
	inline std::wstring buildCommandLine(const Options&o)
	{
		if(!valid(o))return {};
		std::wstring c=quoteArgument(o.executable)+L" -m "+quoteArgument(o.model)+L" -f "+quoteArgument(o.input)+L" -of "+quoteArgument(o.outputPrefix)+L" -osrt -pp -l "+std::wstring(o.language.begin(),o.language.end());
		if(o.translate)c+=L" -tr";if(o.threads>0)c+=L" -t "+std::to_wstring(o.threads);
		// -dev selects the CUDA device. -ng explicitly disables GPU execution.
		if(o.device>=0)c+=L" -dev "+std::to_wstring(o.device);return c;
	}
	inline bool parseProgress(const std::string&line,int&percent)
	{
		auto m=line.find("progress =");if(m==std::string::npos)return false;std::size_t p=m+10;while(p<line.size()&&line[p]==' ')++p;
		int v=0;std::size_t n=0;while(p<line.size()&&std::isdigit(static_cast<unsigned char>(line[p]))&&n<4){v=v*10+line[p]-'0';++p;++n;}
		if(!n||p>=line.size()||line[p]!='%')return false;percent=(std::min)(v,100);return true;
	}
	inline bool parseTimestamp(const std::string&s,std::size_t&p,std::uint64_t&t)
	{
		auto num=[&](std::uint64_t&v,std::size_t max){v=0;std::size_t n=0;while(p<s.size()&&std::isdigit(static_cast<unsigned char>(s[p]))&&n<max){v=v*10+static_cast<unsigned>(s[p]-'0');++p;++n;}return n!=0;};
		std::uint64_t h=0,m=0,x=0,ms=0;
		if(!num(h,6)||p>=s.size()||s[p++]!=':'||!num(m,2)||p>=s.size()||s[p++]!=':'||!num(x,2)||p>=s.size()||(s[p]!=','&&s[p]!='.'))return false;
		++p;if(!num(ms,3)||m>59||x>59||ms>999)return false;const auto total=((h*60+m)*60+x)*1000+ms;if(total>UINT64_MAX/10000)return false;t=total*10000;return true;
	}
	inline bool parseSrt(const std::string&content,std::vector<TranscriptModel::Cue>&cues)
	{
		std::vector<TranscriptModel::Cue> parsed;std::size_t p=content.compare(0,3,"\xEF\xBB\xBF")==0?3:0;bool text=false;
		while(p<content.size()){
			auto e=content.find('\n',p);std::string line=content.substr(p,e==std::string::npos?std::string::npos:e-p);p=e==std::string::npos?content.size():e+1;
			while(!line.empty()&&(line.back()=='\r'||line.back()==' '))line.pop_back();auto a=line.find(" --> ");
			if(a!=std::string::npos){TranscriptModel::Cue q;std::size_t l=0,r=0;if(!parseTimestamp(line.substr(0,a),l,q.begin)||!parseTimestamp(line.substr(a+5),r,q.end)||q.end<q.begin)return false;parsed.push_back(std::move(q));text=true;}
			else if(line.empty())text=false;else if(text&&!parsed.empty()){std::size_t n=0;while(n<line.size()&&line[n]==' ')++n;if(!parsed.back().text.empty())parsed.back().text.push_back(' ');parsed.back().text.append(line,n,std::string::npos);}else if(!text&&std::all_of(line.begin(),line.end(),[](unsigned char ch){return std::isdigit(ch);})){}else return false;
		}
		if( content.find_first_not_of( " \t\r\n" ) == std::string::npos ) { cues.clear(); return true; }
		if(parsed.empty())return false;for(const auto&q:parsed)if(q.text.empty())return false;cues=std::move(parsed);return true;
	}
	inline void remapCues(std::vector<TranscriptModel::Cue>&cues,const std::vector<VadPlan::Chunk>&plan,std::uint64_t duration)
	{for(auto&q:cues){q.begin=(std::min)(VadPlan::toSourceTicks(plan,q.begin,false),duration);q.end=(std::min)(VadPlan::toSourceTicks(plan,q.end,true),duration);if(q.end<q.begin)q.end=q.begin;}}
} }
