#pragma once

#include "EngineExecutionContext.h"
#include "EngineOutputCoordinator.h"

namespace WhisperDesktop::EngineOutputFormatMapping
{
	inline EngineOutputCoordinator::OutputFormat map( EngineOutputFormat format ) noexcept
	{
		switch( format )
		{
		case EngineOutputFormat::Text: return EngineOutputCoordinator::OutputFormat::Text;
		case EngineOutputFormat::TextTimestamps: return EngineOutputCoordinator::OutputFormat::TextTimestamps;
		case EngineOutputFormat::SubRip: return EngineOutputCoordinator::OutputFormat::SubRip;
		case EngineOutputFormat::SubRipWords: return EngineOutputCoordinator::OutputFormat::SubRipWords;
		case EngineOutputFormat::WebVtt: return EngineOutputCoordinator::OutputFormat::WebVtt;
		case EngineOutputFormat::None:
		default: return EngineOutputCoordinator::OutputFormat::None;
		}
	}
}
