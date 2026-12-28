#pragma once
// WTL-free engine dispatch and fallback policy.
// Concrete engines are registered independently; this helper owns only the
// deterministic policy for selecting the registered adapter and handling the
// existing Vulkan-to-built-in fallback.
#include "ManagementLayer.h"

namespace WhisperDesktop { namespace EngineDispatch
{
	constexpr std::int32_t invalidAdapterCode = -2147418113;

	inline bool isVulkanEngine( EngineKind kind ) noexcept
	{
		return kind == EngineKind::WhisperCppVulkan ||
			kind == EngineKind::WhisperCppCuda ||
			kind == EngineKind::TranscribeCppVulkan;
	}

	template<class PrepareBuiltinFallback>
	EngineResult dispatch(
		EngineAdapterRegistry& adapters,
		const EngineInvocation& invocation,
		bool hasReusableAudioBuffer,
		PrepareBuiltinFallback&& prepareBuiltinFallback )
	{
		IEngineAdapter* selected = adapters.find( invocation.plan.selected );
		if( selected == nullptr )
			return { invocation.plan.selected, EngineRunStatus::Failed,
				"selected engine adapter is not registered", invalidAdapterCode };

		EngineResult result = selected->execute( invocation );
		if( result.status != EngineRunStatus::Unsupported ||
			!isVulkanEngine( invocation.plan.selected ) ||
			!invocation.plan.allowBuiltinFallback )
			return result;

		if( invocation.cancellation.requested() )
			return { invocation.plan.selected, EngineRunStatus::Cancelled,
				"cancellation requested before built-in fallback", 0 };

		IEngineAdapter* builtin = adapters.find( EngineKind::BuiltinWhisper );
		if( builtin == nullptr )
			return { EngineKind::BuiltinWhisper, EngineRunStatus::Failed,
				"built-in fallback adapter is not registered", invalidAdapterCode };

		// The streaming reader may have been consumed while preparing or probing
		// the external engine. Reopen it only when no complete PCM buffer exists.
		if( !hasReusableAudioBuffer )
		{
			std::int32_t prepareCode = -1;
			try
			{
				prepareCode = static_cast<std::int32_t>( prepareBuiltinFallback() );
			}
			catch( ... )
			{
				return { EngineKind::BuiltinWhisper, EngineRunStatus::Failed,
					"could not prepare audio input for built-in fallback", -1 };
			}
			if( prepareCode < 0 )
				return { EngineKind::BuiltinWhisper, EngineRunStatus::Failed,
					"could not prepare audio input for built-in fallback", prepareCode };
		}

		const EnginePlan fallbackPlan{
			EngineKind::BuiltinWhisper, invocation.plan.fallback };
		const EngineInvocation fallbackInvocation{
			invocation.jobId, invocation.cancellation, fallbackPlan };
		return builtin->execute( fallbackInvocation );
	}
} }
