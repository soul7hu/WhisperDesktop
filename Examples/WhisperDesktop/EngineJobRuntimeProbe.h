#pragma once

// WTL-free runtime facts and installed external-engine probing for one transcription job.

#include <Windows.h>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "EngineExecutionContext.h"
#include "CudaRuntimeResolver.h"
#include "WindowsEngineBinaryLocator.h"

namespace WhisperDesktop
{
	class EngineJobRuntimeProbe final
	{
	public:
		struct Services
		{
			std::function<ModelFormat( const std::wstring& )> inspectModelFormat;
			std::function<bool( EngineBackend::EngineFamily, EngineBackend::ComputeBackend, std::wstring& )> findEngine;
		};

		struct Result
		{
			EngineExecutionRuntimeFacts facts;
			std::wstring vulkanSkipReason;
		};

		static ModelFormat inspectModelFormat( const wchar_t* path ) noexcept
		{
			if( path == nullptr || *path == L'\0' )
				return ModelFormat::Unknown;

			struct FileHandle
			{
				HANDLE value = INVALID_HANDLE_VALUE;
				~FileHandle() { if( value != INVALID_HANDLE_VALUE ) CloseHandle( value ); }
			} file;
			file.value = CreateFileW( path, GENERIC_READ, FILE_SHARE_READ, nullptr,
				OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr );
			if( file.value == INVALID_HANDLE_VALUE )
				return ModelFormat::Unknown;

			DWORD magic = 0, bytesRead = 0;
			if( !ReadFile( file.value, &magic, sizeof( magic ), &bytesRead, nullptr ) ||
				bytesRead != sizeof( magic ) )
				return ModelFormat::Unknown;
			if( magic == 0x67676d6c )
				return ModelFormat::ClassicGgml;
			if( magic == 0x46554747 )
				return ModelFormat::Gguf;
			return ModelFormat::Unknown;
		}

		static ModelFormat inspectModelFormat( const std::wstring& path ) noexcept
		{
			return inspectModelFormat( path.c_str() );
		}

		static bool requestsExternalEngine( const EngineExecutionConfiguration& configuration ) noexcept
		{
			return configuration.useVulkan ||
				configuration.engineChoice == EngineChoice::AutoVulkan ||
				configuration.engineChoice == EngineChoice::WhisperCppVulkan ||
				configuration.engineChoice == EngineChoice::WhisperCppCuda ||
				configuration.engineChoice == EngineChoice::TranscribeCppVulkan ||
				configuration.engineChoice == EngineChoice::TranscribeCppCuda;
		}

		static std::wstring currentApplicationDirectory()
		{
			std::vector<wchar_t> modulePath( 32768 );
			const DWORD pathLength = GetModuleFileNameW(
				nullptr, modulePath.data(), static_cast<DWORD>( modulePath.size() ) );
			if( pathLength == 0 || pathLength >= modulePath.size() )
				return {};

			const std::wstring fullPath( modulePath.data(), pathLength );
			const std::size_t separator = fullPath.find_last_of( L"\\/" );
			if( separator == std::wstring::npos )
				return {};
			return fullPath.substr( 0, separator + 1 );
		}

		static std::wstring bundledSileroVadPath()
		{
			const std::wstring directory = currentApplicationDirectory();
			return directory.empty() ? std::wstring{} : directory + L"silero_vad.onnx";
		}

	static Services makeWindowsServices( std::wstring cudaRuntimeRoot = {},
			std::wstring classicCudaEngineRoot = {}, std::wstring ggufCudaEngineRoot = {} )
		{
			const std::wstring directory = currentApplicationDirectory();
			Services services;
			services.inspectModelFormat = []( const std::wstring& path )
			{
				return inspectModelFormat( path );
			};
		services.findEngine = [directory, cudaRuntimeRoot = std::move( cudaRuntimeRoot ),
				classicCudaEngineRoot = std::move( classicCudaEngineRoot ),
				ggufCudaEngineRoot = std::move( ggufCudaEngineRoot )](
				EngineBackend::EngineFamily family, EngineBackend::ComputeBackend backend,
				std::wstring& reason )
			{
				std::wstring executablePath;
				const std::wstring& externalRoot = family == EngineBackend::EngineFamily::TranscribeCpp
					? ggufCudaEngineRoot : classicCudaEngineRoot;
				if( !WindowsEngineBinaryLocator::findInDirectories(
					directory, backend == EngineBackend::ComputeBackend::Cuda ? externalRoot : std::wstring{},
					family, backend,
					EngineBackend::TargetPlatform::Windows, executablePath, reason ) )
					return false;
					if( backend == EngineBackend::ComputeBackend::Cuda )
				{
					CudaRuntimeResolver::Result runtime;
				if( !CudaRuntimeResolver::scan( executablePath, cudaRuntimeRoot,
						CudaRuntimeResolver::parentDirectory( executablePath ), true, runtime,
						family == EngineBackend::EngineFamily::TranscribeCpp
							? CudaRuntimeResolver::transcribeCppBuildSpec()
							: CudaRuntimeResolver::classicWhisperBuildSpec() ) )
					{
						reason = std::move( runtime.reason );
						return false;
					}
				}
				return true;
			};
			return services;
		}

		static Result probe(
			const EngineExecutionConfiguration& configuration,
			bool durationKnown,
			std::int64_t durationTicks,
			const Services& services )
		{
			Result result;
			result.facts.durationKnown = durationKnown && durationTicks >= 0;
			result.facts.durationTicks = result.facts.durationKnown
				? static_cast<std::uint64_t>( durationTicks ) : 0;

			if( !requestsExternalEngine( configuration ) )
				return result;

			if( services.inspectModelFormat )
				result.facts.modelFormat = services.inspectModelFormat( configuration.modelPath );

				std::wstring classicReason, cudaReason, ggufReason, ggufCudaReason;
			if( services.findEngine )
			{
				switch( configuration.engineChoice )
				{
				case EngineChoice::WhisperCppCuda:
					result.facts.hasClassicCuda = services.findEngine(
						EngineBackend::EngineFamily::WhisperCpp, EngineBackend::ComputeBackend::Cuda, cudaReason );
					break;
				case EngineChoice::TranscribeCppCuda:
					result.facts.hasGgufCuda = services.findEngine(
						EngineBackend::EngineFamily::TranscribeCpp, EngineBackend::ComputeBackend::Cuda, ggufCudaReason );
					break;
				case EngineChoice::WhisperCppVulkan:
					result.facts.hasClassicVulkan = services.findEngine(
						EngineBackend::EngineFamily::WhisperCpp, EngineBackend::ComputeBackend::Vulkan, classicReason );
					break;
				case EngineChoice::TranscribeCppVulkan:
					result.facts.hasGgufVulkan = services.findEngine(
						EngineBackend::EngineFamily::TranscribeCpp, EngineBackend::ComputeBackend::Vulkan, ggufReason );
					break;
				default:
					// Automatic Vulkan planning retains the complete availability
					// snapshot. Explicit backends validate only the selected engine,
					// avoiding expensive hashes of unrelated external CUDA folders.
					result.facts.hasClassicVulkan = services.findEngine(
						EngineBackend::EngineFamily::WhisperCpp, EngineBackend::ComputeBackend::Vulkan, classicReason );
					result.facts.hasClassicCuda = services.findEngine(
						EngineBackend::EngineFamily::WhisperCpp, EngineBackend::ComputeBackend::Cuda, cudaReason );
					result.facts.hasGgufVulkan = services.findEngine(
						EngineBackend::EngineFamily::TranscribeCpp, EngineBackend::ComputeBackend::Vulkan, ggufReason );
					result.facts.hasGgufCuda = services.findEngine(
						EngineBackend::EngineFamily::TranscribeCpp, EngineBackend::ComputeBackend::Cuda, ggufCudaReason );
					break;
				}
			}

				if( configuration.engineChoice == EngineChoice::WhisperCppCuda && !cudaReason.empty() )
				result.vulkanSkipReason = std::move( cudaReason );
				else if( configuration.engineChoice == EngineChoice::TranscribeCppCuda && !ggufCudaReason.empty() )
					result.vulkanSkipReason = std::move( ggufCudaReason );
			else if( result.facts.modelFormat == ModelFormat::Gguf && !ggufReason.empty() )
				result.vulkanSkipReason = std::move( ggufReason );
			else if( result.facts.modelFormat == ModelFormat::ClassicGgml && !classicReason.empty() )
				result.vulkanSkipReason = std::move( classicReason );
			return result;
		}
	};
}
