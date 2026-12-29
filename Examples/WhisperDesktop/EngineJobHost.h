#pragma once
// WTL-free synchronous orchestration for one immutable engine job.
// Services and observer are borrowed only for the duration of run(); no callback or
// EngineInvocation reference is retained after the call returns.
#include "EngineExecutionContext.h"
#include "EngineExecutionCoordinator.h"
#include "EngineJobObserver.h"
#include <cstddef>
#include <cstdint>
#include <string>

namespace WhisperDesktop
{
	class ILegacyEngineJobServices
	{
	public:
		// Optional external compatibility callback. Borrowed only for synchronous EngineJobHost::run().
		virtual std::int32_t runCrispAsr( const EngineInvocation& invocation ) = 0;
		virtual std::size_t outputUnits() const noexcept { return 0; }
		virtual ~ILegacyEngineJobServices() = default;
	};

	class IEngineJobServices
	{
	public:
		virtual std::int32_t runBuiltinWhisper( const EngineInvocation& invocation ) = 0;
		virtual std::int32_t runVulkan( const EngineInvocation& invocation ) = 0;
		// CUDA is a separate backend contract; implementations must never route it through Vulkan parsing.
		virtual std::int32_t runCuda( const EngineInvocation& invocation ) = 0;
			virtual std::int32_t runGgufCuda( const EngineInvocation& ) { return 1; }
		virtual std::int32_t prepareBuiltinFallback() = 0;
		virtual std::size_t outputUnits() const noexcept { return 0; }
		virtual ~IEngineJobServices() = default;
	};

	struct EngineJobResult
	{
		EngineExecutionResult execution{};
		std::int32_t code = 0;
		bool cancelled = false;
		std::size_t outputUnits = 0;
		std::string diagnostic;
	};

	class EngineJobHost final
	{
	public:
		// All service calls are synchronous. The caller must keep services and
		// every object they borrow alive until run() returns.
		static EngineJobResult run(
			const EngineExecutionConfiguration& configuration,
			const EngineExecutionRuntimeFacts& runtime,
			const CancellationToken& cancellation,
			bool hasReusableAudioBuffer,
			IEngineJobServices& services,
			IEngineJobObserver& observer,
			ILegacyEngineJobServices* legacyServices = nullptr ) noexcept
		{
			EngineJobResult result;
			try
			{
				const EngineRequest request = buildEngineRequest( configuration, runtime );
				EngineExecutionCallbacks callbacks;
				callbacks.builtinWhisper = [&services]( const EngineInvocation& invocation )
				{
					return services.runBuiltinWhisper( invocation );
				};
				callbacks.whisperCppVulkan = [&services]( const EngineInvocation& invocation )
				{
					return services.runVulkan( invocation );
				};
				callbacks.whisperCppCuda = [&services]( const EngineInvocation& invocation )
				{
					return services.runCuda( invocation );
				};
				callbacks.transcribeCppVulkan = [&services]( const EngineInvocation& invocation )
				{
					return services.runVulkan( invocation );
				};
				callbacks.transcribeCppCuda = [&services]( const EngineInvocation& invocation )
				{
					return services.runGgufCuda( invocation );
				};
				// Legacy Crisp is deliberately separate from the core built-in/Vulkan service contract.
				// The optional adapter is borrowed only for this synchronous dispatch.
				if( legacyServices != nullptr )
				{
					callbacks.crispAsr = [legacyServices]( const EngineInvocation& invocation )
					{
						return legacyServices->runCrispAsr( invocation );
					};
				}
				callbacks.prepareBuiltinFallback = [&services]()
				{
					return services.prepareBuiltinFallback();
				};
				callbacks.onPlanned = [&observer]( const EnginePlan& plan )
				{
					observer.onPlanned( plan );
				};

				result.execution = EngineExecutionCoordinator::execute(
					request, configuration.jobId, cancellation, hasReusableAudioBuffer, callbacks );

				if( result.execution.disposition == EngineExecutionDisposition::RejectedByPlan )
				{
					result.code = result.execution.engine.nativeCode;
					result.diagnostic = std::string( "The selected engine cannot run this job: " ) +
						engineFallbackReason( result.execution.plan.fallback );
				}
				else if( result.execution.engine.status == EngineRunStatus::Cancelled )
				{
					result.cancelled = true;
					result.code = 0;
				}
				else if( result.execution.engine.status == EngineRunStatus::Unsupported &&
					!result.execution.plan.allowBuiltinFallback )
				{
					result.code = EngineExecutionCoordinator::unsupportedPlanCode;
					result.diagnostic = "The selected engine declined this input.";
				}
				else
					result.code = result.execution.engine.nativeCode;
			}
			catch( ... )
			{
				result.code = -1;
				result.cancelled = false;
				result.diagnostic.clear();
				result.execution.disposition = EngineExecutionDisposition::Dispatched;
				result.execution.engine = {
					EngineKind::BuiltinWhisper, EngineRunStatus::Failed, {}, -1 };
			}
			if( !result.cancelled && result.code >= 0 &&
				result.execution.engine.status == EngineRunStatus::Completed )
			{
				result.outputUnits = result.execution.engine.engine == EngineKind::CrispAsr && legacyServices != nullptr
					? legacyServices->outputUnits() : services.outputUnits();
			}
			return result;
		}
	};
}
