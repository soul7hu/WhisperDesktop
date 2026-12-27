#pragma once

// WTL-free concrete job execution service. It owns preparation results and
// delegates engine creation through borrowed factories for one synchronous run.

#include <atlbase.h>
#include <atlfile.h>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <new>
#include <utility>

#include "EngineJobExecutionHost.h"
#include "EngineJobHost.h"
#include "TranscriptionJobHost.h"

namespace WhisperDesktop
{
	class ITranscriptionJobExecutionObserver
	{
	public:
		virtual void onPrepared( const EngineJobExecutionHost::Prepared& prepared ) = 0;
		virtual void onPreparationFailed( HRESULT status ) = 0;
		virtual void onExecutionResult( const EngineJobExecutionHost::Result& result, std::size_t outputUnits ) = 0;
		virtual void onExecutionException( HRESULT status, const wchar_t* message ) = 0;
	protected:
		virtual ~ITranscriptionJobExecutionObserver() = default;
	};

	class TranscriptionJobExecutionServices final : public ITranscriptionJobServices
	{
	public:
		using EngineServicesFactory = std::function<std::unique_ptr<IEngineJobServices>(
			const EngineJobExecutionHost::Prepared&, IEngineJobObserver&)>;
		using LegacyServicesFactory = std::function<std::unique_ptr<ILegacyEngineJobServices>(
			const EngineJobExecutionHost::Prepared&, CAtlFile&)>;

	private:
		const EngineExecutionConfiguration configuration_;
		const CancellationToken cancellation_;
		EngineJobExecutionHost::Services preparationServices_;
		EngineServicesFactory engineServicesFactory_;
		LegacyServicesFactory legacyServicesFactory_;
		IEngineJobObserver& engineObserver_;
		ITranscriptionJobExecutionObserver& executionObserver_;
		EngineJobExecutionHost::Prepared prepared_;
		std::size_t outputUnits_ = 0;
		bool executed_ = false;

		void notifyPrepared() noexcept { try { executionObserver_.onPrepared( prepared_ ); } catch( ... ) { } }
		void notifyPreparationFailed( HRESULT hr ) noexcept { try { executionObserver_.onPreparationFailed( hr ); } catch( ... ) { } }
		void notifyResult( const EngineJobExecutionHost::Result& result ) noexcept
		{ try { executionObserver_.onExecutionResult( result, outputUnits_ ); } catch( ... ) { } }
		void notifyException( HRESULT hr, const wchar_t* message ) noexcept
		{ try { executionObserver_.onExecutionException( hr, message ); } catch( ... ) { } }

	public:
		TranscriptionJobExecutionServices(
			EngineExecutionConfiguration configuration, CancellationToken cancellation,
			EngineJobExecutionHost::Services preparationServices,
			EngineServicesFactory engineServicesFactory, LegacyServicesFactory legacyServicesFactory,
			IEngineJobObserver& engineObserver, ITranscriptionJobExecutionObserver& executionObserver )
			: configuration_( std::move( configuration ) ), cancellation_( std::move( cancellation ) ),
			  preparationServices_( std::move( preparationServices ) ),
			  engineServicesFactory_( std::move( engineServicesFactory ) ),
			  legacyServicesFactory_( std::move( legacyServicesFactory ) ),
			  engineObserver_( engineObserver ), executionObserver_( executionObserver ) { }

		TranscriptionJobExecutionServices( const TranscriptionJobExecutionServices& ) = delete;
		TranscriptionJobExecutionServices& operator=( const TranscriptionJobExecutionServices& ) = delete;

		std::int32_t execute( CAtlFile& outputFile ) override
		{
			if( executed_ ) return static_cast<std::int32_t>( E_UNEXPECTED );
			executed_ = true;
			outputUnits_ = 0;
			try
			{
				const HRESULT hr = EngineJobExecutionHost::prepare(
					configuration_, outputFile, preparationServices_, prepared_ );
				if( FAILED( hr ) ) { notifyPreparationFailed( hr ); return static_cast<std::int32_t>( hr ); }
				notifyPrepared();
				if( prepared_.cancelled )
				{
					EngineJobExecutionHost::Result cancelled;
					cancelled.job.cancelled = true;
					notifyResult( cancelled );
					return static_cast<std::int32_t>( S_OK );
				}
				if( !engineServicesFactory_ )
				{
					notifyException( E_POINTER, L"The engine execution services factory is unavailable." );
					return static_cast<std::int32_t>( E_POINTER );
				}
				auto engineServices = engineServicesFactory_( prepared_, engineObserver_ );
				if( !engineServices )
				{
					notifyException( E_OUTOFMEMORY, L"Could not create the engine execution services." );
					return static_cast<std::int32_t>( E_OUTOFMEMORY );
				}
				std::unique_ptr<ILegacyEngineJobServices> legacyServices;
				if( legacyServicesFactory_ ) legacyServices = legacyServicesFactory_( prepared_, outputFile );
				const auto result = EngineJobExecutionHost::run(
					configuration_, cancellation_, prepared_, *engineServices, engineObserver_, legacyServices.get() );
				outputUnits_ = result.job.outputUnits;
				notifyResult( result );
				return result.job.code;
			}
			catch( const std::bad_alloc& )
			{
				notifyException( E_OUTOFMEMORY, L"Not enough memory to complete the transcription job." );
				return static_cast<std::int32_t>( E_OUTOFMEMORY );
			}
			catch( ... )
			{
				notifyException( E_FAIL, L"An unexpected error interrupted the transcription job." );
				return static_cast<std::int32_t>( E_FAIL );
			}
		}
		std::size_t outputUnits() override { return outputUnits_; }
	};
}
