#pragma once
#include "../../Whisper/API/iContext.h"
#include "../../Whisper/API/iMediaFoundation.h"
#include "BuiltinWhisperAudioVerifier.h"
#include "BuiltinWhisperHostServices.h"
#include "EngineExecutionEvents.h"
#include "ExternalProcessRunner.h"
#include "CudaEngineProcess.h"
#include "CudaExecutionHost.h"
#include "TranscribeCudaExecutionHost.h"
#include "ManagementLayer.h"
#include "TranscriptionReviewHost.h"
#include "EngineAudioInputHost.h"
#include "VulkanExecutionHost.h"
#include "VulkanOutputCoordinator.h"
#include "GgufCli.h"
#include "TranscriptFileWriter.h"
#include "TranscriptionAudioInputHost.h"
#include <atlbase.h>
#include <atlfile.h>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>
namespace WhisperDesktop
{
	using ExternalProcessLineHandler = std::function<bool( const std::string& )>;
	class IVulkanModelSession
	{
	public:
		virtual HRESULT reloadModel( Whisper::iModel** model ) noexcept = 0;
		virtual void releaseModel() noexcept = 0;
		virtual Whisper::iModel* currentModel() noexcept = 0;
	virtual ~IVulkanModelSession() = default;
	};
	// Owns all non-UI services for one Vulkan job through output publication and cleanup.
	class VulkanJobServices final : public IBuiltinWhisperHostServices, public ITranscriptionReviewServices
	{
	public:
	private:
		IVulkanModelSession& modelSession_;
		TranscriptionAudioInputHost audioInput_;
		CancellationToken cancellation_;
		IEngineExecutionEvents* events_ = nullptr;
		std::uint64_t jobId_ = 0;
		std::uint32_t language_ = 0;
		bool translate_ = false;
		std::uint64_t progressTicks_ = 0;
		std::shared_ptr<TranscriptionReviewHost> reviewHost_;
		CAtlFile* transcriptFile_ = nullptr;
		static std::int32_t runProcess(
			const std::wstring& command, const std::wstring& directory,
			const std::wstring& dllSearchPath, const CancellationToken& cancellation, std::uint32_t& childExitCode,
			const ExternalProcessLineHandler& onLine ) noexcept
		{
			const std::atomic<bool>* cancelFlag = cancellation.nativeFlag();
			if( cancelFlag == nullptr ) return static_cast<std::int32_t>( E_POINTER );
			try
			{
				DWORD nativeExitCode = 0;
				const HRESULT hr = ExternalProcess::runHiddenProcess(
					command, directory.c_str(), *cancelFlag, nativeExitCode, onLine, INFINITE, dllSearchPath );
				childExitCode = static_cast<std::uint32_t>( nativeExitCode );
				return static_cast<std::int32_t>( hr );
			}
			catch( ... ) { return static_cast<std::int32_t>( E_FAIL ); }
		}
		static std::int32_t runProcessSeparated(
			const std::wstring& command, const std::wstring& directory,
			const std::wstring& dllSearchPath, const CancellationToken& cancellation, std::uint32_t& childExitCode,
			const ExternalProcessLineHandler& onStdout, const ExternalProcessLineHandler& onStderr ) noexcept
		{
			const std::atomic<bool>* cancelFlag = cancellation.nativeFlag();
			if( cancelFlag == nullptr ) return static_cast<std::int32_t>( E_POINTER );
			try
			{
				DWORD nativeExitCode = 0;
				const HRESULT hr = ExternalProcess::runHiddenProcessSeparated(
					command, directory.c_str(), *cancelFlag, nativeExitCode,
					onStdout, onStderr, INFINITE, dllSearchPath );
				childExitCode = static_cast<std::uint32_t>( nativeExitCode );
				return static_cast<std::int32_t>( hr );
			}
			catch( ... ) { return static_cast<std::int32_t>( E_FAIL ); }
		}
		static std::int32_t readOutput( const std::wstring& path, std::string& contents ) noexcept
		{
			try
			{
				CAtlFile file;
				HRESULT hr = file.Create( path.c_str(), GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING );
				if( FAILED( hr ) ) return static_cast<std::int32_t>( hr );
				ULONGLONG size = 0;
				hr = file.GetSize( size );
				if( FAILED( hr ) ) return static_cast<std::int32_t>( hr );
				if( size > 512ull * 1024 * 1024 )
					return static_cast<std::int32_t>( HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE ) );
				try { contents.resize( static_cast<std::size_t>( size ) ); }
				catch( const std::bad_alloc& ) { return static_cast<std::int32_t>( E_OUTOFMEMORY ); }
				if( size != 0 )
				{
					hr = file.Read( contents.data(), static_cast<DWORD>( size ) );
					if( FAILED( hr ) ) { contents.clear(); return static_cast<std::int32_t>( hr ); }
				}
				return static_cast<std::int32_t>( S_OK );
			}
			catch( ... ) { contents.clear(); return static_cast<std::int32_t>( E_FAIL ); }
		}
		void reportEngineStage( EngineExecutionStage stage ) noexcept
		{
			if( events_ != nullptr ) events_->onStage( stage, jobId_ );
		}
		static HRESULT __cdecl progressCallbackStatic( double fraction, Whisper::iContext*, void* pv ) noexcept
		{
			auto* events = static_cast<IEngineExecutionEvents*>( pv );
			return events != nullptr ? static_cast<HRESULT>( events->onProgress( fraction ) ) : S_OK;
		}
	public:
		static TranscriptSerializer::Format transcriptFormat( EngineOutputCoordinator::OutputFormat format ) noexcept
		{
			switch( format )
			{
			case EngineOutputCoordinator::OutputFormat::Text: return TranscriptSerializer::Format::Text;
			case EngineOutputCoordinator::OutputFormat::TextTimestamps: return TranscriptSerializer::Format::TextTimestamps;
			case EngineOutputCoordinator::OutputFormat::SubRip: return TranscriptSerializer::Format::SubRip;
			case EngineOutputCoordinator::OutputFormat::WebVtt: return TranscriptSerializer::Format::WebVtt;
			default: return static_cast<TranscriptSerializer::Format>( 0xFF );
			}
		}

		VulkanJobServices( IVulkanModelSession& modelSession, CancellationToken cancellation,
			IEngineExecutionEvents* events, std::uint64_t jobId, std::uint32_t language, bool translate )
			: modelSession_( modelSession ), cancellation_( std::move( cancellation ) ),
			  events_( events ), jobId_( jobId ),
			  language_( language ), translate_( translate ),
			  reviewHost_( std::make_shared<TranscriptionReviewHost>() )
		{
			reviewHost_->beginJob( jobId_ );
		}
		void setMediaFoundation( Whisper::iMediaFoundation* value ) noexcept { audioInput_.setMediaFoundation( value ); }
		HRESULT openAudioFile( const std::wstring& path, CComPtr<Whisper::iAudioReader>& reader ) noexcept
		{ return audioInput_.openAudioFile( path, false, reader ); }
		HRESULT loadAudioFile( const std::wstring& path, CComPtr<Whisper::iAudioBuffer>& buffer ) noexcept
		{ return audioInput_.loadAudioFile( path, false, buffer ); }
		Whisper::iModel* currentModel() noexcept { return modelSession_.currentModel(); }
		void setSourceReaderOwner( IMFSourceReader* reader ) noexcept { audioInput_.setSourceReaderOwner( reader ); }
		void setAudioOwners( IUnknown* audioReader, IUnknown* fullBuffer ) noexcept
		{ audioInput_.setAudioOwners( audioReader, fullBuffer ); }
		void setProgressTicks( std::uint64_t ticks ) noexcept { progressTicks_ = ticks; }
		void setAuditOutputPath( const std::wstring& path ) { reviewHost_->setAuditOutputPath( path ); }
		void setTranscriptFile( CAtlFile& file ) noexcept { transcriptFile_ = &file; }
		void clearTranscriptFile() noexcept { transcriptFile_ = nullptr; }
		bool hasTranscriptFile() const noexcept { return transcriptFile_ != nullptr; }
		HRESULT writeSegments( const Whisper::sSegment* segments, std::size_t count,
			TranscriptSerializer::Format format ) noexcept
		{
			return transcriptFile_ != nullptr
				? TranscriptFileWriter::writeSegments( segments, count, *transcriptFile_, format )
				: E_POINTER;
		}
		HRESULT writeWordSegments( const Whisper::sSegment* segments, std::size_t count,
			const Whisper::sToken* tokens ) noexcept
		{
			return transcriptFile_ != nullptr
				? TranscriptFileWriter::writeWordSegments( segments, count, tokens, *transcriptFile_ )
				: E_POINTER;
		}

		std::shared_ptr<TranscriptionReviewHost> reviewSnapshot() const noexcept { return reviewHost_; }
		void publishVerificationReview( const AudioVerify::Report& report,
			const float* pcm, std::size_t sampleCount ) noexcept override
		{ if( reviewHost_ ) reviewHost_->publishVerificationReview( report, pcm, sampleCount ); }
		void publishUncertainIntervals( const Whisper::sTimeInterval* intervals,
			std::uint32_t count, const float* pcm, std::size_t sampleCount ) noexcept override
		{ if( reviewHost_ ) reviewHost_->publishUncertainIntervals( intervals, count, pcm, sampleCount ); }
		HRESULT persistAuditReport( const AudioVerify::Report& report ) noexcept override
		{ return reviewHost_ ? reviewHost_->persistAuditReport( report ) : E_POINTER; }
		const CancellationToken& cancellationToken() const noexcept { return cancellation_; }
		VulkanExecutionServices executionServices()
		{
			VulkanExecutionServices services;
			// Restoring is a no-op success when no built-in model was loaded:
			// external-only runs must not fail (or reload) a built-in model
			// they never had, e.g. a classic .bin the built-in loader rejects.
			const bool hadWhisperModel = modelSession_.currentModel() != nullptr;
			services.releaseWhisperModel = [this]() -> std::int32_t
			{ modelSession_.releaseModel(); return static_cast<std::int32_t>( S_OK ); };
			services.restoreWhisperModel = [this, hadWhisperModel]() -> std::int32_t
			{ if( !hadWhisperModel ) return static_cast<std::int32_t>( S_OK );
			CComPtr<Whisper::iModel> restored; return static_cast<std::int32_t>( modelSession_.reloadModel( &restored ) ); };
			services.runProcess = &runProcess;
			services.readOutput = &readOutput;
			services.onLoading = [this] { reportEngineStage( EngineExecutionStage::LoadingEngine ); };
			services.onRunning = [this] { reportEngineStage( EngineExecutionStage::RunningEngine ); };
			services.onRestoring = [this] { reportEngineStage( EngineExecutionStage::RestoringModel ); };
			services.onProgress = [this]( double fraction ) { (void)reportProgress( fraction ); };
			return services;
		}
		CudaEngineProcess::Services cudaProcessServices()
		{
			CudaEngineProcess::Services services;
			services.runProcess = &runProcess;
			services.readOutput = &readOutput;
			services.onRunning = [this] { reportEngineStage( EngineExecutionStage::RunningEngine ); };
			services.onProgress = [this]( double fraction ) { (void)reportProgress( fraction ); };
			return services;
		}
		CudaExecutionHost::Services cudaExecutionServices()
		{
			CudaExecutionHost::Services services;
			// Restoring is a no-op success when no built-in model was loaded:
			// external-only runs must not fail (or reload) a built-in model
			// they never had, e.g. a classic .bin the built-in loader rejects.
			const bool hadWhisperModel = modelSession_.currentModel() != nullptr;
			services.releaseWhisperModel = [this]() -> std::int32_t
			{ modelSession_.releaseModel(); return static_cast<std::int32_t>( S_OK ); };
			services.restoreWhisperModel = [this, hadWhisperModel]() -> std::int32_t
			{ if( !hadWhisperModel ) return static_cast<std::int32_t>( S_OK );
			CComPtr<Whisper::iModel> restored; return static_cast<std::int32_t>( modelSession_.reloadModel( &restored ) ); };
			services.process = cudaProcessServices();
			services.output = outputServices();
			services.onLoading = [this] { reportEngineStage( EngineExecutionStage::LoadingEngine ); };
			services.onRestoring = [this] { reportEngineStage( EngineExecutionStage::RestoringModel ); };
			return services;
		}
			TranscribeCudaEngine::Services transcribeCudaProcessServices()
			{
				TranscribeCudaEngine::Services services;
				services.runProcess = &runProcessSeparated;
				services.onRunning = [this] { reportEngineStage( EngineExecutionStage::RunningEngine ); };
				services.onProgress = [this]( double fraction ) { (void)reportProgress( fraction ); };
				return services;
			}
			TranscribeCudaExecutionHost::Services transcribeCudaExecutionServices()
			{
				TranscribeCudaExecutionHost::Services services;
				// Restoring is a no-op success when no built-in model was loaded:
				// external-only runs must not fail (or reload) a built-in model
				// they never had, e.g. a classic .bin the built-in loader rejects.
				const bool hadWhisperModel = modelSession_.currentModel() != nullptr;
				services.releaseWhisperModel = [this]() -> std::int32_t
				{ modelSession_.releaseModel(); return static_cast<std::int32_t>( S_OK ); };
				services.restoreWhisperModel = [this, hadWhisperModel]() -> std::int32_t
				{ if( !hadWhisperModel ) return static_cast<std::int32_t>( S_OK );
				CComPtr<Whisper::iModel> restored; return static_cast<std::int32_t>( modelSession_.reloadModel( &restored ) ); };
				services.process = transcribeCudaProcessServices();
				services.output = outputServices();
				services.onLoading = [this] { reportEngineStage( EngineExecutionStage::LoadingEngine ); };
				services.onRestoring = [this] { reportEngineStage( EngineExecutionStage::RestoringModel ); };
				return services;
			}

			EngineOutputCoordinator::Services outputServices()
		{
				EngineOutputCoordinator::Services services;
			services.cancellation = cancellation_;
				services.hasRepeatingSubtitles = []( const std::vector<TranscriptModel::Cue>& cues )
					{ return VulkanCli::repeating( cues ); };
			services.loadWavSamplesWithCancellation =
				[]( const std::wstring& path, std::vector<float>& samples, const CancellationToken& token )
					{ return EngineAudioInput::Host::readWavSamples( path, samples, token ); };
			services.verifyWithBuiltinWhisper =
					[this]( std::vector<TranscriptModel::Cue>& cues, const float* pcm,
					std::size_t sampleCount, const std::vector<SpeechRegion>* speech )
				{
					return BuiltinWhisperAudioVerifier::verifyWithBuiltinWhisper(
						cues, pcm, sampleCount, modelSession_.currentModel(), language_, translate_, *this, speech );
				};
			services.reportVerifyingStage = [this] { reportEngineStage( EngineExecutionStage::VerifyingAudio ); };
			services.reviewServices = reviewHost_.get();
			CAtlFile* const transcriptFile = transcriptFile_;
			services.writeTranscript = [transcriptFile](
					const std::vector<TranscriptModel::Cue>& cues,
					EngineOutputCoordinator::OutputFormat format ) -> HRESULT
			{
				return transcriptFile != nullptr
					? TranscriptFileWriter::writeModelCues( cues.data(), cues.size(), *transcriptFile, transcriptFormat( format ) )
					: E_POINTER;
			};
			return services;
		}
		HRESULT reloadModel( Whisper::iModel** model ) noexcept override { return modelSession_.reloadModel( model ); }
		bool cancellationRequested() const noexcept override { return cancellation_.requested(); }
		const std::atomic<bool>& cancellationFlag() const noexcept override
		{
			static const std::atomic<bool> noCancellation{ false };
			const auto* flag = cancellation_.nativeFlag();
			return flag != nullptr ? *flag : noCancellation;
		}
		IEngineExecutionEvents* executionEvents() noexcept override { return events_; }
		HRESULT reportProgress( double fraction ) noexcept override
		{ return events_ != nullptr ? static_cast<HRESULT>( events_->onProgress( fraction ) ) : S_OK; }
		Whisper::pfnReportProgress progressCallback() noexcept override { return &progressCallbackStatic; }
		std::uint64_t& progressTicks() noexcept override { return progressTicks_; }
		void reportStage( BuiltinWhisperHostStage stage ) noexcept override
		{
			switch( stage )
			{
			case BuiltinWhisperHostStage::Starting: reportEngineStage( EngineExecutionStage::Starting ); break;
			case BuiltinWhisperHostStage::PreparingAudio: reportEngineStage( EngineExecutionStage::PreparingAudio ); break;
			case BuiltinWhisperHostStage::VerifyingAudio: reportEngineStage( EngineExecutionStage::VerifyingAudio ); break;
			}
		}
	};
}
