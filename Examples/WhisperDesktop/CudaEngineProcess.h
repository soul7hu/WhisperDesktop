#pragma once
// Dedicated one-shot process/result adapter for classic whisper.cpp CUDA.
#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <vector>
#include "CudaCli.h"
#include "ManagementLayer.h"
namespace WhisperDesktop { namespace CudaEngineProcess
{
	using LineHandler=std::function<bool(const std::string&)>;
	using ProcessRunner=std::function<std::int32_t(const std::wstring&,const std::wstring&,const std::wstring&,const CancellationToken&,std::uint32_t&,const LineHandler&)>;
	using OutputReader=std::function<std::int32_t(const std::wstring&,std::string&)>;
	struct Request{CudaCli::Options options;std::wstring workingDirectory,dllSearchPath,outputPath;};
	struct Services{ProcessRunner runProcess;OutputReader readOutput;std::function<void()>onRunning;std::function<void(double)>onProgress;};
	struct Result{std::int32_t processCode=-1,outputCode=-1;std::uint32_t exitCode=0;bool cancelled=false;std::deque<std::string>diagnosticTail;std::vector<TranscriptModel::Cue>cues;std::string outputText;};
	inline Result run(const Request&r,const CancellationToken&cancel,const Services&s)
	{
			Result o;if(cancel.requested()){o.cancelled=true;o.processCode=1;return o;}
		if(!CudaCli::valid(r.options)||r.outputPath.empty()||!s.runProcess||!s.readOutput)return o;
			const auto cmd=CudaCli::buildCommandLine(r.options);if(cmd.empty())return o;
			try{if(s.onRunning)s.onRunning();}catch(...){o.processCode=-1;return o;}
		try{o.processCode=s.runProcess(cmd,r.workingDirectory,r.dllSearchPath,cancel,o.exitCode,[&](const std::string&line){
				if(cancel.requested())return false;int p=0;if(CudaCli::parseProgress(line,p)){if(s.onProgress)s.onProgress(0.1+0.9*p/100.0);}
			else if(!line.empty()){o.diagnosticTail.push_back(line);if(o.diagnosticTail.size()>12)o.diagnosticTail.pop_front();}return true;});}catch(...){o.processCode=-1;}
		if(cancel.requested()||o.processCode==1){o.cancelled=cancel.requested();return o;}if(o.processCode!=0||o.exitCode!=0)return o;
		std::string srt;try{o.outputCode=s.readOutput(r.outputPath,srt);}catch(...){o.outputCode=-1;}
			if(o.outputCode>=0&&!CudaCli::parseSrt(srt,o.cues)){o.outputCode=-1;o.cues.clear();}else if(o.outputCode>=0)o.outputText=std::move(srt);return o;
	}
} }
