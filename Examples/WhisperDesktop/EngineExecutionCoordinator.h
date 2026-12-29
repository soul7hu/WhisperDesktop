#pragma once
// WTL-free composition of engine planning, adapter registration and dispatch.
// Platform-specific model/audio discovery and execution are supplied by callbacks.
#include "EngineDispatcher.h"
#include <cstdint>
#include <functional>
#include <utility>

namespace WhisperDesktop
{
	struct EngineExecutionCallbacks
	{
		std::function<std::int32_t( const EngineInvocation& )> builtinWhisper;
		std::function<std::int32_t( const EngineInvocation& )> whisperCppVulkan;
		std::function<std::int32_t( const EngineInvocation& )> whisperCppCuda;
		std::function<std::int32_t( const EngineInvocation& )> transcribeCppVulkan;
		std::function<std::int32_t( const EngineInvocation& )> transcribeCppCuda;
		// Legacy external compatibility only; this is not part of the bundled engine set.
		std::function<std::int32_t( const EngineInvocation& )> crispAsr;
		std::function<std::int32_t()> prepareBuiltinFallback;
		std::function<void( const EnginePlan& )> onPlanned;
	};

	enum class EngineExecutionDisposition : std::uint8_t
	{
		RejectedByPlan,
		Dispatched
	};

	struct EngineExecutionResult
	{
		EnginePlan plan{};
		EngineResult engine{};
		EngineExecutionDisposition disposition = EngineExecutionDisposition::RejectedByPlan;
		bool runtimeBuiltinFallback = false;
	};

	class EngineExecutionCoordinator final
	{
		class HostAdapter final : public IEngineAdapter
		{
			EngineKind kind_;
			const std::function<std::int32_t( const EngineInvocation& )>& callback_;
		public:
			HostAdapter( EngineKind kind,
				const std::function<std::int32_t( const EngineInvocation& )>& callback ) noexcept
				: kind_( kind ), callback_( callback ) { }

			EngineKind kind() const noexcept override { return kind_; }

			EngineResult execute( const EngineInvocation& invocation ) noexcept override
			{
				if( invocation.plan.selected != kind_ )
					return { kind_, EngineRunStatus::Failed, "adapter does not match the engine plan",
						EngineDispatch::invalidAdapterCode };
				if( invocation.cancellation.requested() )
					return { kind_, EngineRunStatus::Cancelled, "cancellation requested before engine start", 0 };
				if( !callback_ )
					return { kind_, EngineRunStatus::Failed, "engine host callback is not configured", -1 };
				try
				{
					const std::int32_t code = callback_( invocation );
					if( invocation.cancellation.requested() )
						return { kind_, EngineRunStatus::Cancelled, "cancellation requested", 0 };
					if( code == 1 )
						return { kind_, EngineRunStatus::Unsupported, "engine declined this input", code };
					if( code < 0 )
						return { kind_, EngineRunStatus::Failed, "engine host callback failed", code };
					return { kind_, EngineRunStatus::Completed, {}, code };
				}
				catch( ... )
				{
					return { kind_, EngineRunStatus::Failed, "engine host callback threw an exception", -1 };
				}
			}
		};

	public:
		static constexpr std::int32_t unsupportedPlanCode =
			static_cast<std::int32_t>( 0x80070032u ); // HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED)

		static EngineExecutionResult execute(
			const EngineRequest& request,
			std::uint64_t jobId,
			const CancellationToken& cancellation,
			bool hasReusableAudioBuffer,
			const EngineExecutionCallbacks& callbacks ) noexcept
		{
			EngineExecutionResult result;
			try
			{
				result.plan = planEngine( request );
				if( callbacks.onPlanned )
				{
					try { callbacks.onPlanned( result.plan ); }
					catch( ... ) { }
				}
				if( result.plan.fallback != EngineFallback::None &&
					!result.plan.allowBuiltinFallback )
				{
					result.disposition = EngineExecutionDisposition::RejectedByPlan;
					result.engine = { result.plan.selected, EngineRunStatus::Failed,
						"selected engine is incompatible with this request", unsupportedPlanCode };
					return result;
				}
				if( cancellation.requested() )
				{
					result.disposition = EngineExecutionDisposition::Dispatched;
					result.engine = { result.plan.selected, EngineRunStatus::Cancelled,
						"cancellation requested before dispatch", 0 };
					return result;
				}

				HostAdapter builtin( EngineKind::BuiltinWhisper, callbacks.builtinWhisper );
				HostAdapter classic( EngineKind::WhisperCppVulkan, callbacks.whisperCppVulkan );
				HostAdapter classicCuda( EngineKind::WhisperCppCuda, callbacks.whisperCppCuda );
				HostAdapter gguf( EngineKind::TranscribeCppVulkan, callbacks.transcribeCppVulkan );
			HostAdapter ggufCuda( EngineKind::TranscribeCppCuda, callbacks.transcribeCppCuda );
				HostAdapter crisp( EngineKind::CrispAsr, callbacks.crispAsr );
				EngineAdapterRegistry adapters;
					if( !adapters.add( builtin ) || !adapters.add( classic ) ||
						!adapters.add( classicCuda ) || !adapters.add( gguf ) ||
						!adapters.add( ggufCuda ) || !adapters.add( crisp ) )
				{
					result.disposition = EngineExecutionDisposition::Dispatched;
					result.engine = { result.plan.selected, EngineRunStatus::Failed,
						"could not register engine host adapters", EngineDispatch::invalidAdapterCode };
					return result;
				}
				const EngineInvocation invocation{ jobId, cancellation, result.plan };
				result.engine = EngineDispatch::dispatch( adapters, invocation, hasReusableAudioBuffer,
					[&callbacks]() -> std::int32_t
					{
						return callbacks.prepareBuiltinFallback ? callbacks.prepareBuiltinFallback() : -1;
					} );
				result.disposition = EngineExecutionDisposition::Dispatched;
				result.runtimeBuiltinFallback =
					EngineDispatch::isVulkanEngine( result.plan.selected ) &&
					result.engine.engine == EngineKind::BuiltinWhisper &&
					result.engine.status == EngineRunStatus::Completed;
				return result;
			}
			catch( ... )
			{
				result.disposition = EngineExecutionDisposition::Dispatched;
				result.engine = { result.plan.selected, EngineRunStatus::Failed,
					"engine execution coordination failed", -1 };
				return result;
			}
		}
	};
}
