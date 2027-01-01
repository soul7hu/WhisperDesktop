#pragma once
// WTL-free coordination and engine-selection contracts for WhisperDesktop.
// Kept in C++17 so the same logic is exercised by portable tests and the Windows app.
#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <memory>
#include <new>
#include <string>
#include <type_traits>
#include <utility>

namespace WhisperDesktop
{
	template<class Function>
	class ScopeExit final
	{
		Function function_;
		bool active_ = true;
	public:
		explicit ScopeExit( Function function )
			noexcept( std::is_nothrow_move_constructible<Function>::value )
			: function_( std::move( function ) ) { }

		ScopeExit( const ScopeExit& ) = delete;
		ScopeExit& operator=( const ScopeExit& ) = delete;
		ScopeExit& operator=( ScopeExit&& ) = delete;

		ScopeExit( ScopeExit&& other )
			noexcept( std::is_nothrow_move_constructible<Function>::value )
			: function_( std::move( other.function_ ) ), active_( other.active_ )
		{
			other.active_ = false;
		}

		~ScopeExit() noexcept
		{
			if( active_ )
			{
				try { function_(); }
				catch( ... ) { }
			}
		}

		void dismiss() noexcept { active_ = false; }
	};

	template<class Function>
	auto makeScopeExit( Function&& function )
	{
		using StoredFunction = typename std::decay<Function>::type;
		return ScopeExit<StoredFunction>( std::forward<Function>( function ) );
	}

	enum class JobState : std::uint8_t
	{
		Idle, Preparing, Running, Verifying, Committing, Completed, Stopped, Failed
	};

	enum class JobEventKind : std::uint8_t { StateChanged, Progress, Diagnostic };

	inline bool isTerminal( JobState state ) noexcept
	{
		return state == JobState::Completed || state == JobState::Stopped || state == JobState::Failed;
	}

	class CancellationToken
	{
		std::shared_ptr<std::atomic<bool>> owner_;
		const std::atomic<bool>* flag_ = nullptr;
		std::atomic<bool>* mutableFlag_ = nullptr;
	public:
		CancellationToken() = default;
		CancellationToken( const CancellationToken& ) = default;
		CancellationToken& operator=( const CancellationToken& ) = default;
		CancellationToken( CancellationToken&& other ) noexcept
			: owner_( std::move( other.owner_ ) ), flag_( other.flag_ ), mutableFlag_( other.mutableFlag_ )
		{
			other.flag_ = nullptr;
			other.mutableFlag_ = nullptr;
		}
		CancellationToken& operator=( CancellationToken&& other ) noexcept
		{
			if( this != &other )
			{
				owner_ = std::move( other.owner_ );
				flag_ = other.flag_;
				mutableFlag_ = other.mutableFlag_;
				other.flag_ = nullptr;
				other.mutableFlag_ = nullptr;
			}
			return *this;
		}
		explicit CancellationToken( std::atomic<bool>& flag ) noexcept
			: flag_( &flag ), mutableFlag_( &flag ) { }
		explicit CancellationToken( const std::atomic<bool>& flag ) noexcept
			: flag_( &flag ) { }
		explicit CancellationToken( std::shared_ptr<std::atomic<bool>> owner ) noexcept
			: owner_( std::move( owner ) ), flag_( owner_.get() ), mutableFlag_( owner_.get() ) { }
		bool requested( std::memory_order order = std::memory_order_acquire ) const noexcept
		{
			return flag_ != nullptr && flag_->load( order );
		}
		void request( std::memory_order order = std::memory_order_release ) const noexcept
		{
			if( mutableFlag_ != nullptr ) mutableFlag_->store( true, order );
		}
		const std::atomic<bool>* nativeFlag() const noexcept { return flag_; }
	};

	struct JobHandle
	{
		std::uint64_t id = 0;
		CancellationToken cancellation;
		explicit operator bool() const noexcept { return id != 0; }
	};

	struct JobSnapshot
	{
		std::uint64_t id = 0;
		JobState state = JobState::Idle;
		bool cancellationRequested = false;
	};

	struct JobEvent
	{
		std::uint64_t jobId = 0;
		JobEventKind kind = JobEventKind::Diagnostic;
		JobState state = JobState::Idle;
		std::uint32_t stage = 0;
		double fraction = 0.0;
		std::string message;
	};

	// Serializes cancellation against the transition into Committing. A cancel request
	// accepted before beginCommit() prevents publication; after it, cancellation is rejected.
	class JobCoordinator
	{
		mutable std::mutex mutex_;
		std::uint64_t nextId_ = 1;
		std::uint64_t activeId_ = 0;
		JobState state_ = JobState::Idle;
		std::shared_ptr<std::atomic<bool>> cancellation_;
		bool cancellationLatched_ = false;

		static bool active( JobState state ) noexcept
		{
			return state == JobState::Preparing || state == JobState::Running ||
				state == JobState::Verifying || state == JobState::Committing;
		}
		static bool canTransition( JobState from, JobState to ) noexcept
		{
			if( from == to ) return true;
			switch( from )
			{
			case JobState::Preparing:
				return to == JobState::Running || to == JobState::Stopped || to == JobState::Failed;
			case JobState::Running:
				return to == JobState::Verifying || to == JobState::Committing ||
					to == JobState::Stopped || to == JobState::Failed;
			case JobState::Verifying:
				return to == JobState::Running || to == JobState::Committing ||
					to == JobState::Stopped || to == JobState::Failed;
			default:
				return false;
			}
		}

	public:
		JobCoordinator() = default;
		JobCoordinator( const JobCoordinator& ) = delete;
		JobCoordinator& operator=( const JobCoordinator& ) = delete;

		JobHandle beginJob()
		{
			std::shared_ptr<std::atomic<bool>> cancellation;
			try { cancellation = std::make_shared<std::atomic<bool>>( false ); }
			catch( const std::bad_alloc& ) { return {}; }
			std::lock_guard<std::mutex> lock( mutex_ );
			if( active( state_ ) || nextId_ == 0 )
				return {};
			const std::uint64_t id = nextId_++;
			cancellationLatched_ = false;
			activeId_ = id;
			state_ = JobState::Preparing;
			cancellation_ = std::move( cancellation );
			return { id, CancellationToken( cancellation_ ) };
		}

		bool transition( std::uint64_t id, JobState next )
		{
			std::lock_guard<std::mutex> lock( mutex_ );
			if( id == 0 || id != activeId_ || !canTransition( state_, next ) )
				return false;
			// Committing is cancellation-sensitive: beginCommit() refuses it once
			// cancellation is latched, and the generic path must not bypass that.
			if( next == JobState::Committing && cancellation_ &&
				cancellation_->load( std::memory_order_acquire ) )
				return false;
			state_ = next;
			return true;
		}

		bool requestCancel( std::uint64_t id ) noexcept
		{
			std::lock_guard<std::mutex> lock( mutex_ );
			if( id == 0 || id != activeId_ || !active( state_ ) ||
				state_ == JobState::Committing || !cancellation_ )
				return false;
			cancellation_->store( true, std::memory_order_release );
			cancellationLatched_ = true;
			return true;
		}

		bool beginCommit( std::uint64_t id )
		{
			std::lock_guard<std::mutex> lock( mutex_ );
			if( id == 0 || id != activeId_ || !cancellation_ )
				return false;
			// The runner owns the first transition. The host callback may repeat
			// the same request to synchronize its view; make that idempotent.
			if( state_ == JobState::Committing )
				return true;
			if( ( state_ != JobState::Running && state_ != JobState::Verifying ) ||
				cancellation_->load( std::memory_order_acquire ) )
				return false;
			state_ = JobState::Committing;
			return true;
		}

		bool finishJob( std::uint64_t id, JobState terminal )
		{
			if( !isTerminal( terminal ) ) return false;
			std::lock_guard<std::mutex> lock( mutex_ );
			if( id == 0 || id != activeId_ || !active( state_ ) )
				return false;
			if( terminal == JobState::Completed && state_ != JobState::Committing )
				return false;
			if( terminal == JobState::Stopped && cancellation_ &&
				!cancellation_->load( std::memory_order_acquire ) )
				return false;
			state_ = terminal;
			if( terminal == JobState::Stopped )
				cancellationLatched_ = true;
			cancellation_.reset();
			return true;
		}

		JobSnapshot snapshot() const
		{
			std::lock_guard<std::mutex> lock( mutex_ );
			return { activeId_, state_, cancellationLatched_ || ( cancellation_ &&
				cancellation_->load( std::memory_order_acquire ) ) };
		}

		// A context is permanently bound to one job. Never let a stale callback
		// from an earlier job observe the state or cancellation flag of a later one.
		JobSnapshot snapshot( std::uint64_t id ) const
		{
			std::lock_guard<std::mutex> lock( mutex_ );
			if( id == 0 || id != activeId_ )
				return {};
			return { activeId_, state_, cancellationLatched_ || ( cancellation_ &&
				cancellation_->load( std::memory_order_acquire ) ) };
		}

		CancellationToken cancellationToken( std::uint64_t id ) const noexcept
		{
			std::lock_guard<std::mutex> lock( mutex_ );
			if( id == 0 || id != activeId_ || !active( state_ ) || !cancellation_ )
				return {};
			return CancellationToken( cancellation_ );
		}

		JobEvent progressEvent( std::uint64_t id, std::uint32_t stage,
			double fraction, std::string message = {} ) const
		{
			const JobSnapshot current = snapshot();
			JobEvent event;
			event.jobId = id;
			event.kind = JobEventKind::Progress;
			event.state = current.id == id ? current.state : JobState::Idle;
			event.stage = stage;
			event.fraction = fraction < 0.0 ? 0.0 : ( fraction > 1.0 ? 1.0 : fraction );
			event.message = std::move( message );
			return event;
		}
	};

	enum class EngineKind : std::uint8_t
	{
			BuiltinWhisper, WhisperCppVulkan, WhisperCppCuda, TranscribeCppVulkan, CrispAsr, TranscribeCppCuda, Count
	};
	enum class ModelFormat : std::uint8_t { Unknown, ClassicGgml, Gguf };
// Persisted DWORD values; do not reorder the first five entries. Legacy exists
// only for callers that still use the original useCrispAsr/useVulkan fields.
enum class EngineChoice : std::uint8_t
{
		BuiltinWhisper = 0, AutoVulkan = 1, WhisperCppVulkan = 2,
		TranscribeCppVulkan = 3, CrispAsr = 4, WhisperCppCuda = 5,
		TranscribeCppCuda = 6, Legacy = 255
};
	enum class EngineFallback : std::uint8_t
	{
		None, MissingModel, OutputRequired, WordTimestampsRequireBuiltin,
		DurationUnknown, RecordingTooShort, UnknownModelFormat, EngineUnavailable,
		ModelFormatMismatch, BuiltinModelNotLoaded
	};

	// Persisted engine settings are shared by the Windows UI and portable tests.
	// Keep the first five DWORD values stable: 0..3 are Whisper choices and 4 is CrispASR.
	constexpr std::uint32_t lastWhisperEngineChoiceMax =
			static_cast<std::uint32_t>( EngineChoice::TranscribeCppCuda );

	constexpr bool isWhisperEngineChoiceValue( std::uint32_t value ) noexcept
	{
		return value <= static_cast<std::uint32_t>( EngineChoice::TranscribeCppVulkan ) ||
				value == static_cast<std::uint32_t>( EngineChoice::WhisperCppCuda ) ||
				value == static_cast<std::uint32_t>( EngineChoice::TranscribeCppCuda );
	}

	// The engine selectors present single "Vulkan (auto by model)" and
	// "CUDA (auto by model)" entries: classic GGML (.bin) models use the
	// whisper.cpp engines and GGUF models use the transcribe.cpp engines.
	// The internal choices stay distinct so persisted settings, the CLI and
	// the execution hosts are unchanged. Unknown formats default to the
	// GGUF engines; readiness checks then report the missing/mismatched model.
	constexpr EngineChoice vulkanEngineChoiceForModelFormat( ModelFormat modelFormat ) noexcept
	{
		return modelFormat == ModelFormat::ClassicGgml
			? EngineChoice::WhisperCppVulkan : EngineChoice::TranscribeCppVulkan;
	}

	constexpr EngineChoice cudaEngineChoiceForModelFormat( ModelFormat modelFormat ) noexcept
	{
		return modelFormat == ModelFormat::ClassicGgml
			? EngineChoice::WhisperCppCuda : EngineChoice::TranscribeCppCuda;
	}

	// Keep this mapping portable
	// so settings restoration and selector ordering are covered by unit tests.
	// Selector indices: 0 Built-in, 1 Auto Vulkan, 2 Vulkan (auto by model),
	// 3 CUDA (auto by model), 4 CrispASR (when present).
	constexpr EngineChoice modelScreenEngineChoiceFromIndex(
		int index, ModelFormat modelFormat ) noexcept
	{
		switch( index )
		{
		case 1: return EngineChoice::AutoVulkan;
		case 2: return vulkanEngineChoiceForModelFormat( modelFormat );
		case 3: return cudaEngineChoiceForModelFormat( modelFormat );
		case 4: return EngineChoice::CrispAsr;
		case 0:
		default: return EngineChoice::BuiltinWhisper;
		}
	}

	constexpr int modelScreenEngineIndexForChoice( std::uint32_t choice ) noexcept
	{
		switch( static_cast<EngineChoice>( choice ) )
		{
		case EngineChoice::AutoVulkan: return 1;
		case EngineChoice::WhisperCppVulkan:
			case EngineChoice::TranscribeCppVulkan: return 2;
		case EngineChoice::WhisperCppCuda:
			case EngineChoice::TranscribeCppCuda: return 3;
		case EngineChoice::BuiltinWhisper:
		default: return 0;
		}
	}

	constexpr std::uint32_t legacyWhisperEngineChoice( bool legacyVulkanEnabled ) noexcept
	{
		return static_cast<std::uint32_t>(
			legacyVulkanEnabled ? EngineChoice::AutoVulkan : EngineChoice::BuiltinWhisper );
	}

	constexpr std::uint32_t resolveWhisperEngineChoice(
		std::uint32_t currentChoice, std::uint32_t rememberedWhisperChoice,
		bool legacyVulkanEnabled ) noexcept
	{
		if( isWhisperEngineChoiceValue( currentChoice ) )
			return currentChoice;
		if( isWhisperEngineChoiceValue( rememberedWhisperChoice ) )
			return rememberedWhisperChoice;
		return legacyWhisperEngineChoice( legacyVulkanEnabled );
	}

	constexpr std::uint32_t restoreWhisperEngineChoiceAfterCrispAsr(
		std::uint32_t rememberedWhisperChoice, bool legacyVulkanEnabled ) noexcept
	{
		return resolveWhisperEngineChoice(
			static_cast<std::uint32_t>( EngineChoice::CrispAsr ),
			rememberedWhisperChoice, legacyVulkanEnabled );
	}

	struct EngineChoiceTransition
	{
		std::uint32_t selectedChoice = 0;
		std::uint32_t lastWhisperChoice = 0;
		bool transcribeEngineEnabled = false;
		bool updateLegacyVulkanEnabled = true;
		bool legacyVulkanEnabled = false;
	};

	constexpr EngineChoiceTransition planEngineChoiceTransition(
		std::uint32_t previousChoice, std::uint32_t rememberedWhisperChoice,
		EngineChoice selectedChoice, bool previousLegacyVulkanEnabled ) noexcept
	{
		const bool crisp = selectedChoice == EngineChoice::CrispAsr;
		const bool vulkan = selectedChoice == EngineChoice::AutoVulkan ||
			selectedChoice == EngineChoice::WhisperCppVulkan ||
				selectedChoice == EngineChoice::TranscribeCppVulkan;
		const std::uint32_t selectedValue = static_cast<std::uint32_t>( selectedChoice );
		return {
			selectedValue,
			crisp ? resolveWhisperEngineChoice(
				previousChoice, rememberedWhisperChoice, previousLegacyVulkanEnabled ) : selectedValue,
			crisp,
			!crisp,
			vulkan
		};
	}

	enum class VulkanOptionsProfile : std::uint8_t { None, WhisperCpp, TranscribeCpp };

	constexpr VulkanOptionsProfile resolveVulkanOptionsProfile(
		EngineChoice choice, ModelFormat modelFormat ) noexcept
	{
		switch( choice )
		{
		case EngineChoice::WhisperCppVulkan:
		case EngineChoice::WhisperCppCuda:
			return VulkanOptionsProfile::WhisperCpp;
		case EngineChoice::TranscribeCppVulkan:
			case EngineChoice::TranscribeCppCuda:
			return VulkanOptionsProfile::TranscribeCpp;
		case EngineChoice::AutoVulkan:
			if( modelFormat == ModelFormat::ClassicGgml )
				return VulkanOptionsProfile::WhisperCpp;
			if( modelFormat == ModelFormat::Gguf )
				return VulkanOptionsProfile::TranscribeCpp;
			return VulkanOptionsProfile::None;
		default:
			return VulkanOptionsProfile::None;
		}
	}

	constexpr const wchar_t* vulkanThreadsSettingKey( VulkanOptionsProfile profile ) noexcept
	{
		switch( profile )
		{
		case VulkanOptionsProfile::WhisperCpp: return L"whisperCppVulkanThreads";
		case VulkanOptionsProfile::TranscribeCpp: return L"transcribeCppVulkanThreads";
		default: return nullptr;
		}
	}

	constexpr const wchar_t* vulkanDeviceSettingKey( VulkanOptionsProfile profile ) noexcept
	{
		switch( profile )
		{
		case VulkanOptionsProfile::WhisperCpp: return L"whisperCppVulkanDevice";
		case VulkanOptionsProfile::TranscribeCpp: return L"transcribeCppVulkanDevice";
		default: return nullptr;
		}
	}

	struct VulkanEngineOptions
	{
		std::uint32_t classicThreads = 0;
		std::uint32_t classicDevice = 0xFFFFFFFFu;
		std::uint32_t ggufThreads = 0;
		std::uint32_t ggufDevice = 0xFFFFFFFFu;
		std::uint32_t classicCudaThreads = 0;
		std::uint32_t classicCudaDevice = 0xFFFFFFFFu;
		std::uint32_t ggufCudaThreads = 0;
		std::uint32_t ggufCudaDevice = 0xFFFFFFFFu;
	};

	constexpr const wchar_t* cudaThreadsSettingKey( EngineChoice choice ) noexcept
	{
		switch( choice )
		{
		case EngineChoice::WhisperCppCuda: return L"whisperCppCudaThreads";
		case EngineChoice::TranscribeCppCuda: return L"transcribeCppCudaThreads";
		default: return nullptr;
		}
	}
	constexpr const wchar_t* cudaDeviceSettingKey( EngineChoice choice ) noexcept
	{
		switch( choice )
		{
		case EngineChoice::WhisperCppCuda: return L"whisperCppCudaDevice";
		case EngineChoice::TranscribeCppCuda: return L"transcribeCppCudaDevice";
		default: return nullptr;
		}
	}

	struct EngineRequest
	{
		EngineChoice choice = EngineChoice::Legacy;
		bool useCrispAsr = false;
		bool useVulkan = false;
		bool hasWhisperModel = true;
		// Whether a built-in model object is actually loaded. Defaults to true
		// so existing hosts/tests that snapshot an already-loaded model keep
		// their behavior; GUI/headless jobs set it from the real model state.
		bool hasLoadedBuiltinModel = true;
		bool hasOutput = true;
		bool wordTimestamps = false;
		bool durationKnown = false;
		std::uint64_t durationTicks = 0;
		ModelFormat modelFormat = ModelFormat::Unknown;
		bool hasClassicVulkan = false;
		bool hasClassicCuda = false;
		bool hasGgufVulkan = false;
			bool hasGgufCuda = false;
		VulkanEngineOptions vulkanOptions;
	};

	struct EnginePlan
	{
		EngineKind selected = EngineKind::BuiltinWhisper;
		EngineFallback fallback = EngineFallback::None;
		bool allowBuiltinFallback = true;
	};

	constexpr std::uint64_t ticksPerSecond = 10'000'000ULL;
	constexpr std::uint64_t minimumVulkanDuration = 5ULL * 60ULL * ticksPerSecond;

	inline EnginePlan planAutomaticVulkan( const EngineRequest& request ) noexcept
	{
		if( !request.hasWhisperModel )
			return { EngineKind::BuiltinWhisper, EngineFallback::MissingModel, false };
		// Falling back to the built-in engine is only possible when a built-in
		// model object is actually loaded. An external-only model file on disk
		// (for example a classic .bin the built-in loader rejected) must not be
		// reloaded mid-job; reject with a clear reason instead.
		const auto builtinFallback = [ &request ]( EngineFallback reason ) noexcept -> EnginePlan
		{
			if( !request.hasLoadedBuiltinModel )
				return { EngineKind::BuiltinWhisper, EngineFallback::BuiltinModelNotLoaded, false };
			return { EngineKind::BuiltinWhisper, reason };
		};
		if( !request.hasOutput )
			return builtinFallback( EngineFallback::OutputRequired );
		if( request.wordTimestamps )
			return builtinFallback( EngineFallback::WordTimestampsRequireBuiltin );
		if( !request.durationKnown )
			return builtinFallback( EngineFallback::DurationUnknown );
		if( request.durationTicks < minimumVulkanDuration )
			return builtinFallback( EngineFallback::RecordingTooShort );
		if( request.modelFormat == ModelFormat::Gguf )
			return request.hasGgufVulkan
				? EnginePlan{ EngineKind::TranscribeCppVulkan, EngineFallback::None, request.hasLoadedBuiltinModel }
				: builtinFallback( EngineFallback::EngineUnavailable );
		if( request.modelFormat == ModelFormat::ClassicGgml )
			return request.hasClassicVulkan
				? EnginePlan{ EngineKind::WhisperCppVulkan, EngineFallback::None, request.hasLoadedBuiltinModel }
				: builtinFallback( EngineFallback::EngineUnavailable );
		return builtinFallback( EngineFallback::UnknownModelFormat );
	}

	inline EnginePlan planExplicitBackend(
		const EngineRequest& request, EngineKind selected, ModelFormat requiredFormat,
		bool available ) noexcept
	{
		if( !request.hasWhisperModel )
			return { selected, EngineFallback::MissingModel, false };
		if( !request.hasOutput )
			return { selected, EngineFallback::OutputRequired, false };
		if( request.wordTimestamps )
			return { selected, EngineFallback::WordTimestampsRequireBuiltin, false };
		if( request.modelFormat != requiredFormat )
			return { selected, EngineFallback::ModelFormatMismatch, false };
		if( !available )
			return { selected, EngineFallback::EngineUnavailable, false };
		return { selected, EngineFallback::None, false };
	}

	inline EnginePlan planEngine( const EngineRequest& request ) noexcept
	{
		switch( request.choice )
		{
		case EngineChoice::BuiltinWhisper:
			return request.hasLoadedBuiltinModel
				? EnginePlan{ EngineKind::BuiltinWhisper, EngineFallback::None }
				: EnginePlan{ EngineKind::BuiltinWhisper, EngineFallback::BuiltinModelNotLoaded, false };
		case EngineChoice::AutoVulkan:
			return planAutomaticVulkan( request );
		case EngineChoice::WhisperCppVulkan:
				return planExplicitBackend( request, EngineKind::WhisperCppVulkan,
				ModelFormat::ClassicGgml, request.hasClassicVulkan );
		case EngineChoice::WhisperCppCuda:
				return planExplicitBackend( request, EngineKind::WhisperCppCuda,
				ModelFormat::ClassicGgml, request.hasClassicCuda );
		case EngineChoice::TranscribeCppVulkan:
				return planExplicitBackend( request, EngineKind::TranscribeCppVulkan,
				ModelFormat::Gguf, request.hasGgufVulkan );
			case EngineChoice::TranscribeCppCuda:
					return planExplicitBackend( request, EngineKind::TranscribeCppCuda,
					ModelFormat::Gguf, request.hasGgufCuda );
		case EngineChoice::CrispAsr:
			return { EngineKind::CrispAsr, EngineFallback::None, false };
		case EngineChoice::Legacy:
		default:
			if( request.useCrispAsr )
				return { EngineKind::CrispAsr, EngineFallback::None, false };
			if( !request.useVulkan )
				return { EngineKind::BuiltinWhisper, EngineFallback::None };
			return planAutomaticVulkan( request );
		}
	}

	inline const char* engineName( EngineKind engine ) noexcept
	{
		switch( engine )
		{
		case EngineKind::BuiltinWhisper: return "built-in Whisper";
		case EngineKind::WhisperCppVulkan: return "whisper.cpp Vulkan";
		case EngineKind::WhisperCppCuda: return "whisper.cpp CUDA";
		case EngineKind::TranscribeCppVulkan: return "transcribe.cpp Vulkan";
			case EngineKind::TranscribeCppCuda: return "transcribe.cpp CUDA";
		case EngineKind::CrispAsr: return "CrispASR";
		default: return "unknown";
		}
	}

	inline const char* engineFallbackReason( EngineFallback reason ) noexcept
	{
		switch( reason )
		{
		case EngineFallback::MissingModel: return "no Whisper model is loaded";
		case EngineFallback::OutputRequired: return "the selected external engine requires a transcript output file";
		case EngineFallback::WordTimestampsRequireBuiltin: return "word-level timestamps use the built-in engine";
		case EngineFallback::DurationUnknown: return "the recording duration could not be determined";
		case EngineFallback::RecordingTooShort: return "the recording is shorter than five minutes";
		case EngineFallback::UnknownModelFormat: return "the model format is not supported by the selected external engine";
		case EngineFallback::EngineUnavailable: return "the matching engine/backend executable is not installed or verified";
		case EngineFallback::ModelFormatMismatch: return "the selected external engine does not match the loaded model format";
		case EngineFallback::BuiltinModelNotLoaded: return "no built-in Whisper model is loaded (the model file is available to external engines only)";
		default: return "";
		}
	}

	enum class EngineRunStatus : std::uint8_t { Completed, Cancelled, Failed, Unsupported };
	struct EngineInvocation
	{
		std::uint64_t jobId = 0;
		CancellationToken cancellation;
		EnginePlan plan;
	};
	struct EngineResult
	{
		EngineKind engine = EngineKind::BuiltinWhisper;
		EngineRunStatus status = EngineRunStatus::Failed;
		std::string diagnostic;
		std::int32_t nativeCode = 0;
	};

	class IEngineAdapter
	{
	public:
		virtual ~IEngineAdapter() = default;
		virtual EngineKind kind() const noexcept = 0;
		virtual EngineResult execute( const EngineInvocation& invocation ) noexcept = 0;
	};

	// Wraps the existing HRESULT-returning implementations without leaking ATL/WTL
	// types into the management contract. S_FALSE means that an engine declines this input.
	class CallbackEngineAdapter final : public IEngineAdapter
	{
		EngineKind kind_;
		std::function<std::int32_t()> callback_;
	public:
		CallbackEngineAdapter( EngineKind kind, std::function<std::int32_t()> callback )
			: kind_( kind ), callback_( std::move( callback ) ) { }

		EngineKind kind() const noexcept override { return kind_; }

		EngineResult execute( const EngineInvocation& invocation ) noexcept override
		{
			if( invocation.plan.selected != kind_ )
				return { kind_, EngineRunStatus::Unsupported, "engine plan does not match adapter", 1 };
			if( invocation.cancellation.requested() )
				return { kind_, EngineRunStatus::Cancelled, "cancellation requested before engine start", 0 };
			if( !callback_ )
				return { kind_, EngineRunStatus::Failed, "engine callback is not configured", -1 };
			try
			{
				const std::int32_t code = callback_();
				if( invocation.cancellation.requested() )
					return { kind_, EngineRunStatus::Cancelled, "cancellation requested", 0 };
				if( code == 1 )
					return { kind_, EngineRunStatus::Unsupported, "engine declined this input", code };
				if( code < 0 )
					return { kind_, EngineRunStatus::Failed, "engine returned a failure code", code };
				return { kind_, EngineRunStatus::Completed, {}, code };
			}
			catch( ... )
			{
				return { kind_, EngineRunStatus::Failed, "engine callback threw an exception", -1 };
			}
		}
	};

	class EngineAdapterRegistry
	{
		std::array<IEngineAdapter*, static_cast<std::size_t>( EngineKind::Count )> adapters_{};
	public:
		bool add( IEngineAdapter& adapter ) noexcept
		{
			const auto index = static_cast<std::size_t>( adapter.kind() );
			if( index >= adapters_.size() || adapters_[ index ] != nullptr )
				return false;
			adapters_[ index ] = &adapter;
			return true;
		}
		IEngineAdapter* find( EngineKind kind ) const noexcept
		{
			const auto index = static_cast<std::size_t>( kind );
			return index < adapters_.size() ? adapters_[ index ] : nullptr;
		}
	};

	// Version 1 formalizes the existing registry profile without renaming or deleting
	// legacy values. Migration reads the old values and retains today's safe defaults.
	enum class PreferredEngine : std::uint8_t { Whisper, CrispAsr }; // Legacy schema field kept for settings migration (always resolves to Whisper); live selection is EngineChoice, where CrispAsr is selectable only when its executable is present.
	struct LegacySettings
	{
		std::uint32_t schemaVersion = 0;
		std::uint32_t transcribeEngine = 0;
		bool vadEnabled = false;
		bool vulkanEnabled = false;
		bool audioVerify = true;
		bool crispAsrAutoDownload = false;
	};
	struct SettingsV1
	{
		static constexpr std::uint32_t version = 1;
		std::uint32_t schemaVersion = version;
		PreferredEngine preferredEngine = PreferredEngine::Whisper;
		bool vadEnabled = false;
		bool vulkanEnabled = false;
		bool audioVerify = true;
		bool crispAsrAutoDownload = false;
	};
	inline SettingsV1 migrateSettings( const LegacySettings& legacy ) noexcept
	{
		SettingsV1 result;
		// Legacy CrispASR selection is intentionally not restored as a first-class engine.
		result.preferredEngine = PreferredEngine::Whisper;
		result.vadEnabled = legacy.vadEnabled;
		result.vulkanEnabled = legacy.vulkanEnabled;
		result.audioVerify = legacy.audioVerify;
		result.crispAsrAutoDownload = legacy.crispAsrAutoDownload;
		return result;
	}
}
