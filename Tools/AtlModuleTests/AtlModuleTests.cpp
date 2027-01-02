#include "../../Examples/WhisperDesktop/framework.h"
#include "../../Examples/WhisperDesktop/Utils/WTL/atlapp.h"
#include <atlcom.h>
#include <algorithm>
#include <atomic>
#include <thread>
#include <condition_variable>
#include <mutex>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <utility>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "../../Examples/WhisperDesktop/JobWorkspace.h"
#include "../../Examples/WhisperDesktop/WavChunk.h"
#include "../../Examples/WhisperDesktop/OutputTransaction.h"
#include "../../Examples/WhisperDesktop/TranscriptionJobHost.h"
#include "../../Examples/WhisperDesktop/TranscriptionAudioInputHost.h"
#include "../../Examples/WhisperDesktop/VulkanJobContext.h"
#include "../../Examples/WhisperDesktop/ChunkPlan.h"
#include "../../Examples/WhisperDesktop/ExternalProcessRunner.h"
#include "../../Examples/WhisperDesktop/WindowsShortPath.h"
#include "../../Examples/WhisperDesktop/CudaDeviceProbe.h"
#include "../../Examples/WhisperDesktop/CudaRuntimeResolver.h"
#include "../../Examples/WhisperDesktop/WindowsFileHash.h"
#include "../../Examples/WhisperDesktop/WindowsVulkanEngineLocator.h"
#include "../../Examples/WhisperDesktop/CrispAsrEngineLocator.h"
#include "../../Examples/WhisperDesktop/VulkanChunkResult.h"
#include "../../Examples/WhisperDesktop/VulkanChunkRunner.h"
#include "../../Examples/WhisperDesktop/VulkanExecutionHost.h"
#include "../../Examples/WhisperDesktop/VulkanJobServices.h"
#include "../../Examples/WhisperDesktop/VulkanJobExecutor.h"
#include "../../Examples/WhisperDesktop/VulkanJobExecutionHost.h"
#include "../../Examples/WhisperDesktop/EngineJobRuntimeProbe.h"
#include "../../Examples/WhisperDesktop/EngineJobHost.h"
#include "../../Examples/WhisperDesktop/EngineJobExecutionHost.h"
#include "../../Examples/WhisperDesktop/EngineJobExecutionServicesAdapter.h"
#include "../../Examples/WhisperDesktop/TranscriptionJobExecutionServices.h"
#include "../../Examples/WhisperDesktop/TranscriptionJobExecutionServicesFactory.h"
#include "../../Examples/WhisperDesktop/TranscriptionJobComposition.h"
#include "../../Examples/WhisperDesktop/HeadlessEngineExecutionEvents.h"
#include "../../Examples/WhisperDesktop/HeadlessTranscriptionJobExecution.h"
#include "../../Examples/WhisperDesktop/HeadlessCancellationRegistration.h"
#include "../../Examples/WhisperDesktop/HeadlessWindowsPathValidation.h"
#include "../../Examples/WhisperDesktop/HeadlessModelPathPolicy.h"
#include "../../Examples/WhisperDesktop/EngineJobObserver.h"
#include "../../Examples/WhisperDesktop/VulkanAudioPreparation.h"
#include "../../Examples/WhisperDesktop/VulkanAudioInputHost.h"
#include "../../Examples/WhisperDesktop/TranscriptionReviewHost.h"
#include "../../Examples/WhisperDesktop/VulkanOutputCoordinator.h"
#include "../../Examples/WhisperDesktop/VulkanOutputReview.h"
#include "../../Examples/WhisperDesktop/GgufCli.h"
#include "../../Examples/WhisperDesktop/WindowsEngineManifest.h"
#include "../../Examples/WhisperDesktop/WindowsModelImporter.h"
#include "../../Examples/WhisperDesktop/WindowsFileHash.h"
#include "../../Examples/WhisperDesktop/CudaRuntimeResolver.h"
#include "../../Examples/WhisperDesktop/CudaDeviceProbe.h"
#include <mfapi.h>
#include <mfreadwrite.h>
#include <winioctl.h>
#include "../../Examples/WhisperDesktop/BuiltinWhisperAudioBuffer.h"
	struct TestWhisperAudioReader : public CComObjectRootEx<CComMultiThreadModel>, public Whisper::iAudioReader
	{
		mutable CComPtr<IMFSourceReader> sourceReader;
		HRESULT getReaderResult = S_OK;
		mutable int getReaderCalls = 0;
		int* destroyed = nullptr;

		~TestWhisperAudioReader() { if( destroyed != nullptr ) ++*destroyed; }

		BEGIN_COM_MAP( TestWhisperAudioReader )
			COM_INTERFACE_ENTRY( Whisper::iAudioReader )
		END_COM_MAP()

		HRESULT getDuration( int64_t& duration ) const override
		{
			duration = 0;
			return S_OK;
		}
		HRESULT getReader( IMFSourceReader** reader ) const override
		{
			if( reader == nullptr )
				return E_POINTER;
			*reader = nullptr;
			++getReaderCalls;
			if( FAILED( getReaderResult ) )
				return getReaderResult;
			if( !sourceReader )
				return E_POINTER;
			return sourceReader.CopyTo( reader );
		}
		HRESULT requestedStereo() const override { return S_OK; }
	};

	struct TestWhisperAudioBuffer : public CComObjectRootEx<CComMultiThreadModel>, public Whisper::iAudioBuffer
	{
		std::vector<float> samples{ 0.25f, -0.25f, 0.5f };
		int* destroyed = nullptr;

		BEGIN_COM_MAP( TestWhisperAudioBuffer )
			COM_INTERFACE_ENTRY( Whisper::iAudioBuffer )
		END_COM_MAP()

		~TestWhisperAudioBuffer() { if( destroyed != nullptr ) ++*destroyed; }
		uint32_t countSamples() const override { return static_cast<uint32_t>( samples.size() ); }
		const float* getPcmMono() const override { return samples.data(); }
		const float* getPcmStereo() const override { return nullptr; }
		HRESULT getTime( int64_t& time ) const override { time = 0; return S_OK; }
	};

	struct TestWhisperMediaFoundation : public CComObjectRootEx<CComMultiThreadModel>, public Whisper::iMediaFoundation
	{
		Whisper::iAudioReader* reader = nullptr; // Borrowed test fixture; returned interfaces are AddRef'd.
		Whisper::iAudioBuffer* buffer = nullptr;
		HRESULT openResult = S_OK;
		HRESULT loadResult = S_OK;
		mutable int openCalls = 0;
		mutable int loadCalls = 0;
		mutable std::wstring lastOpenPath;
		mutable std::wstring lastLoadPath;
		mutable bool lastOpenStereo = false;
		mutable bool lastLoadStereo = false;
		int* destroyed = nullptr;

		BEGIN_COM_MAP( TestWhisperMediaFoundation )
			COM_INTERFACE_ENTRY( Whisper::iMediaFoundation )
		END_COM_MAP()

		~TestWhisperMediaFoundation() { if( destroyed != nullptr ) ++*destroyed; }

		HRESULT loadAudioFile( LPCTSTR path, bool stereo, Whisper::iAudioBuffer** output ) const override
		{
			if( output == nullptr )
				return E_POINTER;
			*output = nullptr;
			++loadCalls;
			lastLoadPath = path != nullptr ? path : L"";
			lastLoadStereo = stereo;
			if( FAILED( loadResult ) )
				return loadResult;
			if( buffer == nullptr )
				return E_POINTER;
			buffer->AddRef();
			*output = buffer;
			return loadResult;
		}

		HRESULT openAudioFile( LPCTSTR path, bool stereo, Whisper::iAudioReader** output ) override
		{
			if( output == nullptr )
				return E_POINTER;
			*output = nullptr;
			++openCalls;
			lastOpenPath = path != nullptr ? path : L"";
			lastOpenStereo = stereo;
			if( FAILED( openResult ) )
				return openResult;
			if( reader == nullptr )
				return E_POINTER;
			reader->AddRef();
			*output = reader;
			return openResult;
		}

		HRESULT loadAudioFileData( const void*, uint64_t, bool, Whisper::iAudioReader** output ) override
		{
			if( output != nullptr ) *output = nullptr;
			return E_NOTIMPL;
		}
		HRESULT listCaptureDevices( Whisper::pfnFoundCaptureDevices, void* ) override { return E_NOTIMPL; }
		HRESULT openCaptureDevice( LPCTSTR, const Whisper::sCaptureParams&, Whisper::iAudioCapture** output ) override
		{
			if( output != nullptr ) *output = nullptr;
			return E_NOTIMPL;
		}
	};

#include "../../Examples/WhisperDesktop/BuiltinWhisperParams.h"
#include "../../Examples/WhisperDesktop/BuiltinWhisperExecutionHost.h"

namespace WhisperDesktop
{
	// Link seam only: this ATL test exercises the early model-load failure path,
	// before VAD is entered. The assertion below proves this stub is never called.
	static std::atomic<int> g_testDetectSileroSpeechCalls{ 0 };
	static const std::atomic<bool>* g_testDetectSileroSpeechCancellation = nullptr;

	HRESULT detectSileroSpeech( const wchar_t*, const float*, size_t,
		std::vector<SpeechRegion>&, std::wstring&, const std::atomic<bool>* cancellation ) noexcept
	{
		++g_testDetectSileroSpeechCalls;
		g_testDetectSileroSpeechCancellation = cancellation;
		return E_NOTIMPL;
	}
}


namespace
{
	// CComObject's constructor/destructor take the ATL module lock. This probe
	// exercises the same CComObject creation path used by VadSpeechAudioBuffer.
	struct ModuleProbe : public CComObjectRootEx<CComMultiThreadModel>
	{
		BEGIN_COM_MAP( ModuleProbe )
		END_COM_MAP()
	};
}


static int failures = 0;
#define CHECK( expression ) do { if( !( expression ) ) { std::fprintf( stderr, "FAIL line %d: %s\n", __LINE__, #expression ); std::fflush( stderr ); ++failures; } } while( 0 )

namespace
{
	struct TempDirectory
	{
		std::wstring path;
		bool create()
		{
			wchar_t root[MAX_PATH + 1]{};
			const DWORD length = GetTempPathW( MAX_PATH, root );
			if( length == 0 || length > MAX_PATH )
				return false;
			wchar_t candidate[MAX_PATH + 1]{};
			if( GetTempFileNameW( root, L"WHD", 0, candidate ) == 0 )
				return false;
			if( !DeleteFileW( candidate ) || !CreateDirectoryW( candidate, nullptr ) )
				return false;
			path = candidate;
			return true;
		}
		~TempDirectory()
		{
			if( path.empty() )
				return;
			WIN32_FIND_DATAW entry{};
			const std::wstring pattern = path + L"\\*";
			HANDLE search = FindFirstFileW( pattern.c_str(), &entry );
			if( search != INVALID_HANDLE_VALUE )
			{
				do
				{
					if( wcscmp( entry.cFileName, L"." ) == 0 ||
						wcscmp( entry.cFileName, L".." ) == 0 )
						continue;
					const std::wstring child = path + L"\\" + entry.cFileName;
					if( ( entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) != 0 )
						RemoveDirectoryW( child.c_str() );
					else
						DeleteFileW( child.c_str() );
				} while( FindNextFileW( search, &entry ) );
				FindClose( search );
			}
			RemoveDirectoryW( path.c_str() );
		}
		std::wstring file( const wchar_t* name ) const { return path + L"\\" + name; }
	};

	bool writeFile( const std::wstring& path, const std::string& content )
	{
		HANDLE file = CreateFileW( path.c_str(), GENERIC_WRITE, 0, nullptr,
			CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr );
		if( file == INVALID_HANDLE_VALUE )
			return false;
		std::size_t offset = 0;
		bool ok = true;
		while( offset < content.size() )
		{
			const DWORD requested = static_cast<DWORD>( std::min<std::size_t>(
				content.size() - offset, MAXDWORD ) );
			DWORD written = 0;
			if( !WriteFile( file, content.data() + offset, requested, &written, nullptr ) ||
				written == 0 )
			{
				ok = false;
				break;
			}
			offset += written;
		}
		CloseHandle( file );
		return ok;
	}

	bool readFile( const std::wstring& path, std::string& content )
	{
		content.clear();
		HANDLE file = CreateFileW( path.c_str(), GENERIC_READ, FILE_SHARE_READ,
			nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr );
		if( file == INVALID_HANDLE_VALUE )
			return false;
		LARGE_INTEGER size{};
		if( !GetFileSizeEx( file, &size ) || size.QuadPart < 0 ||
			size.QuadPart > 16 * 1024 * 1024 )
		{
			CloseHandle( file );
			return false;
		}
		try { content.resize( static_cast<std::size_t>( size.QuadPart ) ); }
		catch( ... ) { CloseHandle( file ); return false; }
		std::size_t offset = 0;
		bool ok = true;
		while( offset < content.size() )
		{
			const DWORD requested = static_cast<DWORD>( std::min<std::size_t>(
				content.size() - offset, MAXDWORD ) );
			DWORD read = 0;
			if( !ReadFile( file, content.data() + offset, requested, &read, nullptr ) || read == 0 )
			{
				ok = false;
				break;
			}
			offset += read;
		}
		CloseHandle( file );
		if( !ok ) content.clear();
		return ok;
	}

	void put16( std::vector<unsigned char>& bytes, std::size_t at, std::uint16_t value )
	{
		bytes[at] = static_cast<unsigned char>( value );
		bytes[at + 1] = static_cast<unsigned char>( value >> 8 );
	}
	void put32( std::vector<unsigned char>& bytes, std::size_t at, std::uint32_t value )
	{
		for( unsigned i = 0; i < 4; ++i )
			bytes[at + i] = static_cast<unsigned char>( value >> ( i * 8 ) );
	}

	bool createTestWav( const std::wstring& path, std::uint32_t seconds = 0 )
	{
		const std::uint32_t dataBytes = seconds == 0 ? 16 * 2 : seconds * 16000u * 2u;
		std::vector<unsigned char> wav( 44 + dataBytes, 0 );
		std::memcpy( wav.data(), "RIFF", 4 );
		put32( wav, 4, 36 + dataBytes );
		std::memcpy( wav.data() + 8, "WAVEfmt ", 8 );
		put32( wav, 16, 16 );
		put16( wav, 20, 1 );
		put16( wav, 22, 1 );
		put32( wav, 24, 16000 );
		put32( wav, 28, 32000 );
		put16( wav, 32, 2 );
		put16( wav, 34, 16 );
		std::memcpy( wav.data() + 36, "data", 4 );
		put32( wav, 40, dataBytes );
		for( std::size_t i = 44; i < wav.size(); ++i )
			wav[i] = static_cast<unsigned char>( i );
		return writeFile( path, std::string(
			reinterpret_cast<const char*>( wav.data() ), wav.size() ) );
	}

	HRESULT __cdecl testBuiltinWhisperNewSegmentCallback(
		Whisper::iContext*, uint32_t, void* ) noexcept
	{
		return S_OK;
	}

	HRESULT __cdecl testBuiltinWhisperEncoderBeginCallback(
		Whisper::iContext*, void* ) noexcept
	{
		return S_OK;
	}

	void testBuiltinWhisperParams()
	{
		using namespace WhisperDesktop::BuiltinWhisperParams;
		int callbackUserData = 0;
		const Configuration normalConfiguration{
			0x006e65u, false, false,
			&testBuiltinWhisperNewSegmentCallback, &callbackUserData,
			&testBuiltinWhisperEncoderBeginCallback, &callbackUserData
		};

		Whisper::sFullParams normalParams{};
		normalParams.flags = Whisper::eFullParamsFlags::Translate |
			Whisper::eFullParamsFlags::PrintRealtime |
			Whisper::eFullParamsFlags::PrintProgress |
			Whisper::eFullParamsFlags::NoContext;
		apply( normalParams, normalConfiguration );
		CHECK( normalParams.language == normalConfiguration.language );
		CHECK( !normalParams.flag( Whisper::eFullParamsFlags::Translate ) );
		CHECK( !normalParams.flag( Whisper::eFullParamsFlags::PrintRealtime ) );
		CHECK( normalParams.flag( Whisper::eFullParamsFlags::PrintProgress ) );
		CHECK( normalParams.flag( Whisper::eFullParamsFlags::NoContext ) );
		CHECK( !normalParams.flag( Whisper::eFullParamsFlags::TokenTimestamps ) );
		CHECK( normalParams.new_segment_callback == &testBuiltinWhisperNewSegmentCallback );
		CHECK( normalParams.new_segment_callback_user_data == &callbackUserData );
		CHECK( normalParams.encoder_begin_callback == &testBuiltinWhisperEncoderBeginCallback );
		CHECK( normalParams.encoder_begin_callback_user_data == &callbackUserData );

		const Configuration wordConfiguration{
			0x006661u, true, true,
			&testBuiltinWhisperNewSegmentCallback, &callbackUserData,
			&testBuiltinWhisperEncoderBeginCallback, &callbackUserData
		};
		Whisper::sFullParams wordParams{};
		wordParams.flags = Whisper::eFullParamsFlags::PrintRealtime |
			Whisper::eFullParamsFlags::PrintProgress;
		apply( wordParams, wordConfiguration );
		CHECK( wordParams.language == wordConfiguration.language );
		CHECK( wordParams.flag( Whisper::eFullParamsFlags::Translate ) );
		CHECK( !wordParams.flag( Whisper::eFullParamsFlags::PrintRealtime ) );
		CHECK( wordParams.flag( Whisper::eFullParamsFlags::PrintProgress ) );
		CHECK( wordParams.flag( Whisper::eFullParamsFlags::TokenTimestamps ) );
		CHECK( wordParams.new_segment_callback == &testBuiltinWhisperNewSegmentCallback );
		CHECK( wordParams.encoder_begin_callback == &testBuiltinWhisperEncoderBeginCallback );

		// Context recreation must receive the same complete override snapshot.
		Whisper::sFullParams recreatedParams{};
		recreatedParams.flags = Whisper::eFullParamsFlags::PrintRealtime |
			Whisper::eFullParamsFlags::PrintProgress;
		apply( recreatedParams, wordConfiguration );
		CHECK( recreatedParams.language == wordParams.language );
		CHECK( recreatedParams.flag( Whisper::eFullParamsFlags::Translate ) ==
			wordParams.flag( Whisper::eFullParamsFlags::Translate ) );
		CHECK( recreatedParams.flag( Whisper::eFullParamsFlags::TokenTimestamps ) ==
			wordParams.flag( Whisper::eFullParamsFlags::TokenTimestamps ) );
		CHECK( recreatedParams.flag( Whisper::eFullParamsFlags::PrintRealtime ) ==
			wordParams.flag( Whisper::eFullParamsFlags::PrintRealtime ) );
		CHECK( recreatedParams.new_segment_callback_user_data == wordParams.new_segment_callback_user_data );
		CHECK( recreatedParams.encoder_begin_callback_user_data == wordParams.encoder_begin_callback_user_data );
	}

	void testBuiltinWhisperAudioBuffer()
	{
		using namespace WhisperDesktop::BuiltinWhisperAudioBuffer;
		const float shortSamples[] = { 0.25f, -0.5f, 0.75f };
		CComPtr<Whisper::iAudioBuffer> shortBuffer;
		CHECK( SUCCEEDED( create( shortSamples, 3, sampleRate, shortBuffer ) ) );
		CHECK( shortBuffer != nullptr );
		if( shortBuffer )
		{
			CHECK( shortBuffer->countSamples() == minimumSampleCount );
			const float* mono = shortBuffer->getPcmMono();
			CHECK( mono != nullptr );
			if( mono )
			{
				CHECK( mono[0] == shortSamples[0] );
				CHECK( mono[1] == shortSamples[1] );
				CHECK( mono[2] == shortSamples[2] );
				CHECK( mono[3] == 0.0f );
				CHECK( mono[minimumSampleCount - 1] == 0.0f );
			}
			CHECK( shortBuffer->getPcmStereo() == nullptr );
			int64_t mediaTime = -1;
			CHECK( shortBuffer->getTime( mediaTime ) == S_OK );
			CHECK( mediaTime == static_cast<int64_t>( ticksPerSecond ) );
		}

		std::vector<float> longSamples( sampleRate + 1, 0.25f );
		CComPtr<Whisper::iAudioBuffer> longBuffer;
		CHECK( SUCCEEDED( create( longSamples.data(), longSamples.size(), 0, longBuffer ) ) );
		CHECK( longBuffer != nullptr );
		if( longBuffer )
		{
			CHECK( longBuffer->countSamples() == longSamples.size() + sampleRate );
			const float* mono = longBuffer->getPcmMono();
			CHECK( mono != nullptr );
			if( mono )
			{
				CHECK( mono[longSamples.size() - 1] == 0.25f );
				CHECK( mono[longSamples.size()] == 0.0f );
				CHECK( mono[longBuffer->countSamples() - 1] == 0.0f );
			}
		}

		CComPtr<Whisper::iAudioBuffer> invalid;
		CHECK( create( nullptr, 1, 0, invalid ) == E_INVALIDARG );
		CHECK( create( shortSamples, 0, 0, invalid ) == E_INVALIDARG );
		const float oneSample = 0.0f;
		CHECK( create( &oneSample, static_cast<size_t>( UINT32_MAX ), 0, invalid ) ==
			HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE ) );
		CHECK( create( shortSamples, 3, std::numeric_limits<size_t>::max(), invalid ) ==
			HRESULT_FROM_WIN32( ERROR_FILE_TOO_LARGE ) );
	}

	
	void testCudaDeviceProbeProtocol()
	{
		using namespace WhisperDesktop;
		CudaDeviceProbe::Result source;
		source.driverVersion = 12040;
		CudaRuntimeResolver::Device device;
		device.index = 0;
		device.name = L"NVIDIA GeForce RTX 3050 Ti";
		device.computeMajor = 8;
		device.computeMinor = 6;
		device.uuid = "00112233445566778899aabbccddeeff";
		device.pciBusId = "00000000:01:00.0";
		source.devices.push_back( device );
		std::vector<std::string> lines;
		CHECK( CudaDeviceProbe::makeSuccessLines( source, lines ) );
		CudaDeviceProbe::Result parsed;
		std::wstring reason;
		CHECK( CudaDeviceProbe::parseOutput( lines, parsed, reason ) );
		CHECK( parsed.driverVersion == 12040 && parsed.devices.size() == 1 );
		if( parsed.devices.size() == 1 )
		{
			CHECK( parsed.devices[0].index == 0 && parsed.devices[0].uuid == device.uuid );
			CHECK( parsed.devices[0].pciBusId == device.pciBusId && parsed.devices[0].computeMajor == 8 &&
				parsed.devices[0].computeMinor == 6 );
		}

		CudaRuntimeResolver::Result runtime;
		runtime.ready = true;
		runtime.fingerprint = "static-runtime-fingerprint";
		runtime.supportedComputeArchitectures.emplace_back( 8, 6 );
		if( parsed.devices.size() == 1 )
		{
			CHECK( CudaRuntimeResolver::applyDriverIdentity( runtime, parsed.driverVersion, parsed.devices ) );
			CHECK( runtime.ready && runtime.driverVersion == 12040 && runtime.devices.size() == 1 );
			if( runtime.devices.size() == 1 )
				CHECK( runtime.devices[0].uuid == device.uuid && runtime.fingerprint != "static-runtime-fingerprint" );
		}

		CudaDeviceProbe::Result optionalPci = source;
		CudaRuntimeResolver::Device secondDevice = device;
		secondDevice.index = 1;
		secondDevice.uuid = "11223344556677889900aabbccddeeff";
		secondDevice.pciBusId.clear();
		optionalPci.devices.push_back( secondDevice );
		CHECK( CudaDeviceProbe::makeSuccessLines( optionalPci, lines ) );
		CHECK( CudaDeviceProbe::parseOutput( lines, parsed, reason ) );
		CHECK( parsed.devices.size() == 2 );
		if( parsed.devices.size() == 2 ) CHECK( parsed.devices[1].pciBusId.empty() );

		CHECK( CudaDeviceProbe::makeSuccessLines( source, lines ) );
		auto invalidUuid = lines;
		if( invalidUuid.size() > 1 )
		{
			const std::size_t uuidOffset = invalidUuid[1].find( device.uuid );
			CHECK( uuidOffset != std::string::npos );
			if( uuidOffset != std::string::npos ) invalidUuid[1].replace( uuidOffset, device.uuid.size(), "zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz" );
		}
		CHECK( !CudaDeviceProbe::parseOutput( invalidUuid, parsed, reason ) );

		auto invalidOrdinal = lines;
		if( invalidOrdinal.size() > 1 )
		{
			const std::size_t ordinalTab = invalidOrdinal[1].find( '\t' );
			if( ordinalTab != std::string::npos )
			{
				const std::size_t ordinalEnd = invalidOrdinal[1].find( '\t', ordinalTab + 1 );
				if( ordinalEnd != std::string::npos )
					invalidOrdinal[1].replace( ordinalTab + 1, ordinalEnd - ordinalTab - 1, "99" );
			}
		}
		CHECK( !CudaDeviceProbe::parseOutput( invalidOrdinal, parsed, reason ) );

		CudaDeviceProbe::Result duplicate = source;
		CudaRuntimeResolver::Device duplicateDevice = device;
		duplicateDevice.uuid = "11223344556677889900aabbccddeeff";
		duplicateDevice.pciBusId = "00000000:02:00.0";
		duplicate.devices.push_back( duplicateDevice );
		CHECK( CudaDeviceProbe::makeSuccessLines( duplicate, lines ) );
		CHECK( !CudaDeviceProbe::parseOutput( lines, parsed, reason ) );

		// Reuse a recently verified driver/device identity only when the runtime
		// dependency fingerprint, minimum driver requirement and SM set still match.
		CudaRuntimeResolver::Result cachedRuntime;
		cachedRuntime.ready = true;
		cachedRuntime.minimumRuntimeVersion = "12000";
		cachedRuntime.supportedComputeArchitectures = { { 8, 6 } };
		cachedRuntime.fingerprint = "runtime-fingerprint-for-cache-test";
		const std::string cacheKey = CudaDeviceProbe::identityCacheKey( cachedRuntime );
		CudaDeviceProbe::DriverIdentityCache identityCache;
		identityCache.store( cacheKey, source );
		CudaRuntimeResolver::Result changedRequirements = cachedRuntime;
		changedRequirements.minimumRuntimeVersion = "12050";
		CHECK( CudaDeviceProbe::identityCacheKey( changedRequirements ) != cacheKey );
		CHECK( CudaDeviceProbe::applyCachedDriverIdentity( cachedRuntime, identityCache ) );
		CHECK( cachedRuntime.driverVersion == source.driverVersion && cachedRuntime.devices.size() == 1 );
		CHECK( cachedRuntime.fingerprint != "runtime-fingerprint-for-cache-test" );
		CudaDeviceProbe::Result unsupportedIdentity = source;
		unsupportedIdentity.devices[0].computeMajor = 7;
		CudaDeviceProbe::DriverIdentityCache invalidCache;
		invalidCache.store( cacheKey, unsupportedIdentity );
		CudaRuntimeResolver::Result rejectedRuntime;
		rejectedRuntime.ready = true;
		rejectedRuntime.minimumRuntimeVersion = "12000";
		rejectedRuntime.supportedComputeArchitectures = { { 8, 6 } };
		rejectedRuntime.fingerprint = "runtime-fingerprint-for-cache-test";
		CHECK( !CudaDeviceProbe::applyCachedDriverIdentity( rejectedRuntime, invalidCache ) );

		using CacheClock = CudaDeviceProbe::DriverIdentityCache::Clock;
		CudaDeviceProbe::DriverIdentityCache expiringCache( std::chrono::seconds( 1 ) );
		const CacheClock::time_point cacheStart{};
		expiringCache.store( cacheKey, source, cacheStart );
		CudaDeviceProbe::Result stillFresh;
		CHECK( expiringCache.tryGet( cacheKey, stillFresh, cacheStart + std::chrono::milliseconds( 500 ) ) );
		CHECK( !expiringCache.tryGet( cacheKey, stillFresh, cacheStart + std::chrono::seconds( 2 ) ) );

		std::vector<std::string> oversized{ std::string( CudaDeviceProbe::maximumLineBytes + 1, 'x' ) };
		CHECK( !CudaDeviceProbe::parseOutput( oversized, parsed, reason ) );
	}

	void testVerifiedFileHashCache( const TempDirectory& temp )
	{
		using namespace WhisperDesktop;
		const std::wstring path = temp.file( L"cuda-runtime-hash-cache.bin" );
		CHECK( writeFile( path, "one" ) );
		std::string firstHash, cachedHash, changedHash;
		WindowsFileHash::FileIdentity firstIdentity, cachedIdentity, changedIdentity;
		CHECK( SUCCEEDED( WindowsFileHash::sha256FileCached( path, firstHash, &firstIdentity ) ) );
		CHECK( firstIdentity.valid && firstHash.size() == 64 );
		CHECK( SUCCEEDED( WindowsFileHash::sha256FileCached( path, cachedHash, &cachedIdentity ) ) );
		CHECK( cachedHash == firstHash && cachedIdentity == firstIdentity );
		Sleep( 20 );
		CHECK( writeFile( path, "two" ) );
		CHECK( SUCCEEDED( WindowsFileHash::sha256FileCached( path, changedHash, &changedIdentity ) ) );
		CHECK( changedHash != firstHash && !( changedIdentity == firstIdentity ) );
	}

void testOutputTransaction( const TempDirectory& temp )
	{
		const std::wstring finalPath = temp.file( L"transaction.srt" );
		const std::wstring auditPath = finalPath + L".audit.txt";
		CHECK( writeFile( finalPath, "old transcript" ) );
		{
			WhisperDesktop::OutputTransaction transaction;
			CHECK( SUCCEEDED( transaction.begin( finalPath ) ) );
			CHECK( SUCCEEDED( transaction.file().Write( "uncommitted", 11 ) ) );
			CHECK( FAILED( transaction.publishTranscript( false ) ) );
		}
		std::string content;
		CHECK( readFile( finalPath, content ) && content == "old transcript" );

		{
			WhisperDesktop::OutputTransaction flushFailure;
			CHECK( SUCCEEDED( flushFailure.begin( finalPath ) ) );
			CHECK( SUCCEEDED( flushFailure.file().Write( "not durable", 11 ) ) );
			CHECK( flushFailure.publishTranscriptWithFlush( true, [] { return E_ACCESSDENIED; } ) == E_ACCESSDENIED );
		}
		CHECK( readFile( finalPath, content ) && content == "old transcript" );
		CHECK( writeFile( auditPath, "old checked report" ) );

		{
			WhisperDesktop::OutputTransaction transaction;
			CHECK( SUCCEEDED( transaction.begin( finalPath ) ) );
			CHECK( SUCCEEDED( transaction.file().Write( "new transcript", 14 ) ) );
			CHECK( writeFile( transaction.stagingPath() + L".audit.txt", "checked: 1" ) );
			CHECK( SUCCEEDED( transaction.publishTranscript( true ) ) );
			CHECK( SUCCEEDED( transaction.publishAuditReport( true ) ) );
		}
		CHECK( readFile( finalPath, content ) && content == "new transcript" );
		CHECK( readFile( auditPath, content ) && content == "checked: 1" );

		{
			WhisperDesktop::OutputTransaction empty;
			CHECK( SUCCEEDED( empty.begin( finalPath ) ) );
			CHECK( FAILED( empty.publishTranscript( true ) ) );
		}
		CHECK( readFile( finalPath, content ) && content == "new transcript" );

		const std::wstring appendPath = temp.file( L"append-transaction.srt" );
		CHECK( writeFile( appendPath, "old transcript" ) );
		{
			WhisperDesktop::OutputTransaction append;
			bool destinationExisted = false;
			CHECK( SUCCEEDED( append.beginAppend( appendPath, destinationExisted ) ) );
			CHECK( destinationExisted );
			ULONGLONG size = 0;
			CHECK( SUCCEEDED( append.file().GetSize( size ) ) && size == 14 );
			// The append guard prevents an in-place external edit while the transaction is active.
			CHECK( !writeFile( appendPath, "external edit" ) );
			CHECK( SUCCEEDED( append.file().Write( " + captured", 11 ) ) );
			CHECK( SUCCEEDED( append.publishTranscript( destinationExisted ) ) );
		}
		CHECK( readFile( appendPath, content ) && content == "old transcript + captured" );

		// Appending to a UTF-8 file must retain its original BOM and never add a
		// second one. A zero-length existing file receives exactly one BOM.
		const std::string utf8Bom( "\xEF\xBB\xBF", 3 );
		const std::wstring bomAppendPath = temp.file( L"append-utf8-bom.srt" );
		CHECK( writeFile( bomAppendPath, utf8Bom + "previous" ) );
		{
			WhisperDesktop::OutputTransaction append;
			bool destinationExisted = false;
			CHECK( SUCCEEDED( append.beginAppend( bomAppendPath, destinationExisted ) ) );
			CHECK( destinationExisted );
			ULONGLONG size = 0;
			CHECK( SUCCEEDED( append.file().GetSize( size ) ) && size == 11 );
			CHECK( SUCCEEDED( append.file().Write( " + next", 7 ) ) );
			CHECK( SUCCEEDED( append.publishTranscript( destinationExisted ) ) );
		}
		CHECK( readFile( bomAppendPath, content ) && content == utf8Bom + "previous + next" );

		const std::wstring emptyAppendPath = temp.file( L"append-empty-utf8-bom.srt" );
		CHECK( writeFile( emptyAppendPath, "" ) );
		{
			WhisperDesktop::OutputTransaction append;
			bool destinationExisted = false;
			CHECK( SUCCEEDED( append.beginAppend( emptyAppendPath, destinationExisted ) ) );
			CHECK( destinationExisted );
			ULONGLONG size = 1;
			CHECK( SUCCEEDED( append.file().GetSize( size ) ) && size == 0 );
			CHECK( SUCCEEDED( append.file().Write( utf8Bom.data(), static_cast<DWORD>( utf8Bom.size() ) ) ) );
			CHECK( SUCCEEDED( append.file().Write( "captured", 8 ) ) );
			CHECK( SUCCEEDED( append.publishTranscript( destinationExisted ) ) );
		}
		CHECK( readFile( emptyAppendPath, content ) && content == utf8Bom + "captured" );

		const std::wstring cancelledAppendPath = temp.file( L"append-cancelled.srt" );
		CHECK( writeFile( cancelledAppendPath, "preserve this transcript" ) );
		{
			WhisperDesktop::OutputTransaction append;
			bool destinationExisted = false;
			CHECK( SUCCEEDED( append.beginAppend( cancelledAppendPath, destinationExisted ) ) );
			CHECK( destinationExisted );
			CHECK( SUCCEEDED( append.file().Write( " partial capture", 16 ) ) );
		}
		CHECK( readFile( cancelledAppendPath, content ) && content == "preserve this transcript" );

		const std::wstring appendRacePath = temp.file( L"append-created-during-capture.srt" );
		{
			WhisperDesktop::OutputTransaction append;
			bool destinationExisted = true;
			CHECK( SUCCEEDED( append.beginAppend( appendRacePath, destinationExisted ) ) );
			CHECK( !destinationExisted );
			CHECK( SUCCEEDED( append.file().Write( "capture output", 14 ) ) );
			CHECK( writeFile( appendRacePath, "external output" ) );
			CHECK( FAILED( append.publishTranscript( destinationExisted ) ) );
		}
		CHECK( readFile( appendRacePath, content ) && content == "external output" );

		// A path replacement during capture must be detected rather than silently
		// replacing the new file with the old append snapshot.
		const std::wstring replacedAppendPath = temp.file( L"append-replaced-during-capture.srt" );
		const std::wstring movedAppendPath = temp.file( L"append-original-moved.srt" );
		CHECK( writeFile( replacedAppendPath, "original transcript" ) );
		{
			WhisperDesktop::OutputTransaction append;
			bool destinationExisted = false;
			CHECK( SUCCEEDED( append.beginAppend( replacedAppendPath, destinationExisted ) ) );
			CHECK( destinationExisted );
			CHECK( SUCCEEDED( append.file().Write( " + captured", 11 ) ) );
			CHECK( MoveFileExW( replacedAppendPath.c_str(), movedAppendPath.c_str(), MOVEFILE_WRITE_THROUGH ) != FALSE );
			CHECK( writeFile( replacedAppendPath, "external replacement" ) );
			CHECK( FAILED( append.publishTranscript( destinationExisted ) ) );
		}
		CHECK( readFile( replacedAppendPath, content ) && content == "external replacement" );
		CHECK( readFile( movedAppendPath, content ) && content == "original transcript" );

	// A no-replace transaction must preserve a sidecar when no new report was staged.
	const std::wstring noReportPath = temp.file( L"audit-no-report.srt" );
	const std::wstring noReportSidecar = noReportPath + L".audit.txt";
	CHECK( writeFile( noReportSidecar, "keep existing report" ) );
	{
		WhisperDesktop::OutputTransaction transaction;
		CHECK( SUCCEEDED( transaction.begin( noReportPath ) ) );
		CHECK( SUCCEEDED( transaction.file().Write( "transcript", 10 ) ) );
		CHECK( SUCCEEDED( transaction.publishTranscript( false ) ) );
		CHECK( transaction.publishAuditReport( false ) == S_FALSE );
	}
	CHECK( readFile( noReportSidecar, content ) && content == "keep existing report" );

	// A staged report must not replace an existing sidecar when replacement is disabled.
	const std::wstring stagedNoReplacePath = temp.file( L"audit-staged-no-replace.srt" );
	const std::wstring stagedNoReplaceSidecar = stagedNoReplacePath + L".audit.txt";
	CHECK( writeFile( stagedNoReplaceSidecar, "keep staged conflict" ) );
	{
		WhisperDesktop::OutputTransaction transaction;
		CHECK( SUCCEEDED( transaction.begin( stagedNoReplacePath ) ) );
		CHECK( SUCCEEDED( transaction.file().Write( "transcript", 10 ) ) );
		CHECK( writeFile( transaction.stagingPath() + L".audit.txt", "new report" ) );
		CHECK( SUCCEEDED( transaction.publishTranscript( false ) ) );
		CHECK( FAILED( transaction.publishAuditReport( false ) ) );
	}
	CHECK( readFile( stagedNoReplaceSidecar, content ) && content == "keep staged conflict" );

	// A replacing transcript may remove a stale sidecar when no replacement report exists.
	const std::wstring replaceNoReportPath = temp.file( L"audit-replace-no-report.srt" );
	const std::wstring replaceNoReportSidecar = replaceNoReportPath + L".audit.txt";
	CHECK( writeFile( replaceNoReportSidecar, "stale report" ) );
	{
		WhisperDesktop::OutputTransaction transaction;
		CHECK( SUCCEEDED( transaction.begin( replaceNoReportPath ) ) );
		CHECK( SUCCEEDED( transaction.file().Write( "transcript", 10 ) ) );
		CHECK( SUCCEEDED( transaction.publishTranscript( true ) ) );
		CHECK( transaction.publishAuditReport( true ) == S_FALSE );
	}
	CHECK( GetFileAttributesW( replaceNoReportSidecar.c_str() ) == INVALID_FILE_ATTRIBUTES );
	}

	struct FakeTranscriptionJobServices final : WhisperDesktop::ITranscriptionJobServices, WhisperDesktop::ITranscriptionJobObserver
{
	std::vector<std::string> calls;
	std::wstring finalPathSnapshot;
	std::wstring stagingPath;
	std::wstring releasedFinalPath;
	std::size_t units = 1;
	std::int32_t executeCode = 0;
	bool writeOutput = true;
	bool writeAudit = false;
	bool auditWriteSucceeded = true;
	bool cancelDuringExecute = false;
	bool cancelRequestSucceeded = false;
	WhisperDesktop::JobCoordinator* coordinator = nullptr;
	std::uint64_t jobId = 0;
	int executeCalls = 0;
	int beginFailureCalls = 0;
	int publishFailureCalls = 0;
	int auditWarningCalls = 0;
	int commitCalls = 0;
	int releaseCalls = 0;
	bool releasePublished = false;
	std::string diagnosticMessage;

	std::int32_t execute( CAtlFile& outputFile ) override
	{
		calls.push_back( "execute" );
		++executeCalls;
		if( writeOutput )
		{
			static const char transcript[] = "transcription-job-host-output";
			const HRESULT hr = outputFile.Write( transcript, static_cast<DWORD>( sizeof( transcript ) - 1 ) );
			if( FAILED( hr ) )
				return static_cast<std::int32_t>( hr );
		}
		if( cancelDuringExecute && coordinator != nullptr )
			cancelRequestSucceeded = coordinator->requestCancel( jobId );
		return executeCode;
	}

	std::size_t outputUnits() override
	{
		calls.push_back( "units" );
		return units;
	}

	void onFinalPathSnapshot( const std::wstring& path ) override
	{
		calls.push_back( "final-path" );
		finalPathSnapshot = path;
	}

	void onStagingPath( const std::wstring& path ) override
	{
		calls.push_back( "staging-path" );
		stagingPath = path;
		if( writeAudit )
			auditWriteSucceeded = writeFile( stagingPath + L".audit.txt", "host audit report" );
	}

	void onBeginOutputFailed( std::int32_t ) override
	{
		calls.push_back( "begin-failed" );
		++beginFailureCalls;
	}

	void onPublishOutputFailed( std::int32_t ) override
	{
		calls.push_back( "publish-failed" );
		++publishFailureCalls;
	}

	void onAuditWarning( std::int32_t ) override
	{
		calls.push_back( "audit-warning" );
		++auditWarningCalls;
	}

	void onCommitBoundary() override
	{
		calls.push_back( "commit" );
		++commitCalls;
	}

	void onResourcesReleased( bool published, const std::wstring& path ) override
	{
		calls.push_back( "release" );
		++releaseCalls;
		releasePublished = published;
		releasedFinalPath = path;
	}

	void onEvent( const WhisperDesktop::JobEvent& event ) override
	{
		calls.push_back( "event" );
		if( event.kind == WhisperDesktop::JobEventKind::Diagnostic )
			diagnosticMessage = event.message;
	}
};

static WhisperDesktop::JobHandle startTranscriptionHostTestJob( WhisperDesktop::JobCoordinator& coordinator )
{
	const WhisperDesktop::JobHandle job = coordinator.beginJob();
	CHECK( job );
	CHECK( coordinator.transition( job.id, WhisperDesktop::JobState::Running ) );
	return job;
}

static void testTranscriptionJobHost( TempDirectory& temp )
{
	using namespace WhisperDesktop;
	{
		const std::wstring finalPath = temp.file( L"transcription-host-success.srt" );
		JobCoordinator coordinator;
		const JobHandle job = startTranscriptionHostTestJob( coordinator );
		FakeTranscriptionJobServices services;
		services.writeAudit = true;
		RunnerResult result;
		std::wstring staging;
		{
			TranscriptionJobHost host( coordinator, job.id, job.cancellation, true, false, finalPath, services, services );
			result = host.run();
			staging = services.stagingPath;
		}
		CHECK( result.status == RunnerStatus::Completed && result.code == 0 );
		CHECK( result.transcriptPublished && !result.auditWarning );
		CHECK( services.finalPathSnapshot == finalPath );
		CHECK( services.auditWriteSucceeded && !staging.empty() );
		CHECK( services.releaseCalls == 1 && services.releasePublished );
		CHECK( services.releasedFinalPath == finalPath );
		std::string transcript, audit;
		CHECK( readFile( finalPath, transcript ) && transcript == "transcription-job-host-output" );
		CHECK( readFile( finalPath + L".audit.txt", audit ) && audit == "host audit report" );
		CHECK( GetFileAttributesW( staging.c_str() ) == INVALID_FILE_ATTRIBUTES );
		const auto position = [&services]( const char* name )
		{
			const auto it = std::find( services.calls.begin(), services.calls.end(), name );
			return it == services.calls.end() ? services.calls.size() :
				static_cast<std::size_t>( std::distance( services.calls.begin(), it ) );
		};
		CHECK( position( "final-path" ) < position( "staging-path" ) );
		CHECK( position( "staging-path" ) < position( "execute" ) );
		CHECK( position( "execute" ) < position( "units" ) );
		CHECK( position( "commit" ) < position( "units" ) );
		CHECK( position( "commit" ) < position( "release" ) );
	}

	// Cancellation before beginOutput must still preserve the original destination path.
	{
		const std::wstring finalPath = temp.file( L"transcription-host-pre-cancel.srt" );
		CHECK( writeFile( finalPath, "previous transcript" ) );
		JobCoordinator coordinator;
		const JobHandle job = startTranscriptionHostTestJob( coordinator );
		CHECK( coordinator.requestCancel( job.id ) );
		FakeTranscriptionJobServices services;
		RunnerResult result;
		{
			TranscriptionJobHost host( coordinator, job.id, job.cancellation, true, false, finalPath, services, services );
			result = host.run();
		}
		CHECK( result.status == RunnerStatus::Stopped && !result.transcriptPublished );
		CHECK( services.finalPathSnapshot == finalPath );
		CHECK( services.stagingPath.empty() && services.executeCalls == 0 );
		CHECK( services.releaseCalls == 1 && !services.releasePublished );
		std::string previous;
		CHECK( readFile( finalPath, previous ) && previous == "previous transcript" );
	}

	// A missing parent makes beginOutput fail before execute; release remains exactly once.
	{
		const std::wstring finalPath = temp.path + L"\\missing-parent\\failed.srt";
		JobCoordinator coordinator;
		const JobHandle job = startTranscriptionHostTestJob( coordinator );
		FakeTranscriptionJobServices services;
		RunnerResult result;
		{
			TranscriptionJobHost host( coordinator, job.id, job.cancellation, true, false, finalPath, services, services );
			result = host.run();
		}
		CHECK( result.status == RunnerStatus::Failed && result.code < 0 );
		CHECK( services.finalPathSnapshot == finalPath );
		CHECK( services.beginFailureCalls == 1 && services.executeCalls == 0 );
		CHECK( services.releaseCalls == 1 && !services.releasePublished );
	}

	// Execute failure closes and removes the staging file without replacing an old transcript.
	{
		const std::wstring finalPath = temp.file( L"transcription-host-execute-fail.srt" );
		CHECK( writeFile( finalPath, "previous transcript" ) );
		JobCoordinator coordinator;
		const JobHandle job = startTranscriptionHostTestJob( coordinator );
		FakeTranscriptionJobServices services;
		services.executeCode = E_FAIL;
		std::wstring staging;
		RunnerResult result;
		{
			TranscriptionJobHost host( coordinator, job.id, job.cancellation, true, false, finalPath, services, services );
			result = host.run();
			staging = services.stagingPath;
		}
		CHECK( result.status == RunnerStatus::Failed && services.releaseCalls == 1 );
		CHECK( !services.releasePublished && !staging.empty() );
		CHECK( GetFileAttributesW( staging.c_str() ) == INVALID_FILE_ATTRIBUTES );
		std::string previous;
		CHECK( readFile( finalPath, previous ) && previous == "previous transcript" );
	}

	// A stop during execute wins before the commit boundary and removes staging.
	{
		const std::wstring finalPath = temp.file( L"transcription-host-cancel-commit.srt" );
		CHECK( writeFile( finalPath, "previous transcript" ) );
		JobCoordinator coordinator;
		const JobHandle job = startTranscriptionHostTestJob( coordinator );
		FakeTranscriptionJobServices services;
		services.cancelDuringExecute = true;
		services.coordinator = &coordinator;
		services.jobId = job.id;
		std::wstring staging;
		RunnerResult result;
		{
			TranscriptionJobHost host( coordinator, job.id, job.cancellation, true, false, finalPath, services, services );
			result = host.run();
			staging = services.stagingPath;
		}
		CHECK( result.status == RunnerStatus::Stopped && !result.transcriptPublished );
		CHECK( services.cancelRequestSucceeded );
		CHECK( services.commitCalls == 0 && services.releaseCalls == 1 && !services.releasePublished );
		CHECK( GetFileAttributesW( staging.c_str() ) == INVALID_FILE_ATTRIBUTES );
		std::string previous;
		CHECK( readFile( finalPath, previous ) && previous == "previous transcript" );
	}

	// A publish failure is reported and the uncommitted staging file is cleaned.
	{
		const std::wstring finalPath = temp.file( L"transcription-host-publish-fail.srt" );
		CHECK( CreateDirectoryW( finalPath.c_str(), nullptr ) );
		JobCoordinator coordinator;
		const JobHandle job = startTranscriptionHostTestJob( coordinator );
		FakeTranscriptionJobServices services;
		std::wstring staging;
		RunnerResult result;
		{
			TranscriptionJobHost host( coordinator, job.id, job.cancellation, true, true, finalPath, services, services );
			result = host.run();
			staging = services.stagingPath;
		}
		CHECK( result.status == RunnerStatus::Failed && services.publishFailureCalls == 1 );
		CHECK( services.releaseCalls == 1 && !services.releasePublished );
		CHECK( GetFileAttributesW( finalPath.c_str() ) != INVALID_FILE_ATTRIBUTES );
		CHECK( GetFileAttributesW( staging.c_str() ) == INVALID_FILE_ATTRIBUTES );
	}

	// Audit publication is optional: the transcript remains published and a warning is surfaced.
	{
		const std::wstring finalPath = temp.file( L"transcription-host-audit-warning.srt" );
		const std::wstring auditDirectory = finalPath + L".audit.txt";
		CHECK( CreateDirectoryW( auditDirectory.c_str(), nullptr ) );
		JobCoordinator coordinator;
		const JobHandle job = startTranscriptionHostTestJob( coordinator );
		FakeTranscriptionJobServices services;
		services.writeAudit = true;
		std::wstring staging;
		RunnerResult result;
		{
			TranscriptionJobHost host( coordinator, job.id, job.cancellation, true, false, finalPath, services, services );
			result = host.run();
			staging = services.stagingPath;
		}
		CHECK( result.status == RunnerStatus::Completed && result.transcriptPublished && result.auditWarning );
		CHECK( services.auditWarningCalls == 1 && services.releaseCalls == 1 && services.releasePublished );
		CHECK( GetFileAttributesW( finalPath.c_str() ) != INVALID_FILE_ATTRIBUTES );
		CHECK( GetFileAttributesW( auditDirectory.c_str() ) != INVALID_FILE_ATTRIBUTES );
		CHECK( GetFileAttributesW( ( staging + L".audit.txt" ).c_str() ) == INVALID_FILE_ATTRIBUTES );
	}

	// No-output mode must not open a transaction or overwrite final-path state.
	{
		JobCoordinator coordinator;
		const JobHandle job = startTranscriptionHostTestJob( coordinator );
		FakeTranscriptionJobServices services;
		services.writeOutput = false;
		RunnerResult result;
		{
			TranscriptionJobHost host( coordinator, job.id, job.cancellation, false, false, std::wstring(), services, services );
			result = host.run();
		}
		CHECK( result.status == RunnerStatus::Completed && !result.transcriptPublished );
		CHECK( services.finalPathSnapshot.empty() && services.stagingPath.empty() );
		CHECK( services.executeCalls == 1 && services.releaseCalls == 1 && !services.releasePublished );
		CHECK( services.commitCalls == 1 );
	}

	// A zero-unit transcript never publishes and the host removes its staging file.
	{
		const std::wstring finalPath = temp.file( L"transcription-host-zero-units.srt" );
		JobCoordinator coordinator;
		const JobHandle job = startTranscriptionHostTestJob( coordinator );
		FakeTranscriptionJobServices services;
		services.units = 0;
		std::wstring staging;
		RunnerResult result;
		{
			TranscriptionJobHost host( coordinator, job.id, job.cancellation, true, false, finalPath, services, services );
			result = host.run();
			staging = services.stagingPath;
		}
		CHECK( result.status == RunnerStatus::Failed && !result.transcriptPublished );
		CHECK( services.releaseCalls == 1 && !services.releasePublished );
		CHECK( services.diagnosticMessage == "transcription produced no output cues" );
		CHECK( GetFileAttributesW( staging.c_str() ) == INVALID_FILE_ATTRIBUTES );
		CHECK( GetFileAttributesW( finalPath.c_str() ) == INVALID_FILE_ATTRIBUTES );
	}
}



// End-to-end Windows composition: TranscriptionJobHost (real OutputTransaction
// on disk) -> TranscriptionJobExecutionServices (production ITranscriptionJobServices:
// prepare -> engine factory -> EngineJobExecutionHost -> EngineJobHost dispatch)
// with an injected engine-service double. Host-level and service-level contracts
// are covered separately (testTranscriptionJobHost,
// testTranscriptionJobExecutionServices); this test proves the composed chain
// publishes, preserves, or stops exactly as the shared runner contract requires.
static void testTranscriptionJobHostEngineComposition( TempDirectory& temp )
{
	using namespace WhisperDesktop;

	struct EngineState
	{
		CAtlFile* transcriptFile = nullptr;
		std::wstring stagingPath;
		std::string transcript = "atl-composition-transcript";
		std::string audit = "atl-composition-audit";
		bool writeAudit = true;
		std::int32_t code = 0;
		std::size_t units = 3;
		JobCoordinator* coordinator = nullptr;
		std::uint64_t jobId = 0;
		bool cancelDuringRun = false;
		bool cancelRequestSucceeded = false;
		bool transcriptFileSeen = false;
		int builtinCalls = 0, vulkanCalls = 0, cudaCalls = 0, ggufCudaCalls = 0, fallbackPrepares = 0;
		EngineKind lastSelected = EngineKind::BuiltinWhisper;
	};

	// Mirrors EngineJobExecutionServicesAdapter's contract: preparation stores the
	// staging transcript file, the engine run writes transcript/audit content into
	// it, and output units are reported only for a completed run.
	struct EngineServices final : IEngineJobServices
	{
		EngineState* state;
		explicit EngineServices( EngineState* value ) noexcept : state( value ) { }

		std::int32_t run( const EngineInvocation& invocation )
		{
			if( state == nullptr ) return E_POINTER;
			state->lastSelected = invocation.plan.selected;
			state->transcriptFileSeen = state->transcriptFile != nullptr;
			if( state->transcriptFile != nullptr )
			{
				const HRESULT hr = state->transcriptFile->Write(
					state->transcript.c_str(), static_cast<DWORD>( state->transcript.size() ) );
				if( FAILED( hr ) ) return static_cast<std::int32_t>( hr );
			}
			if( state->writeAudit && !state->stagingPath.empty() )
				writeFile( state->stagingPath + L".audit.txt", state->audit );
			if( state->cancelDuringRun && state->coordinator != nullptr )
				state->cancelRequestSucceeded = state->coordinator->requestCancel( state->jobId );
			return state->code;
		}
		std::int32_t runBuiltinWhisper( const EngineInvocation& invocation ) override
		{ ++state->builtinCalls; return run( invocation ); }
		std::int32_t runVulkan( const EngineInvocation& invocation ) override
		{ ++state->vulkanCalls; return run( invocation ); }
		std::int32_t runCuda( const EngineInvocation& invocation ) override
		{ ++state->cudaCalls; return run( invocation ); }
		std::int32_t runGgufCuda( const EngineInvocation& invocation ) override
		{ ++state->ggufCudaCalls; return run( invocation ); }
		std::int32_t prepareBuiltinFallback() override { ++state->fallbackPrepares; return S_OK; }
		std::size_t outputUnits() const noexcept override { return state != nullptr ? state->units : 0; }
	};

	struct Observer final : IEngineJobObserver, ITranscriptionJobExecutionObserver, ITranscriptionJobObserver
	{
		EngineState* engineState = nullptr;
		int planned = 0, prepared = 0, prepFailed = 0, results = 0, exceptions = 0;
		EnginePlan lastPlan{};
		EngineJobExecutionHost::Result lastExecution{};
		std::size_t executionUnits = 0;
		HRESULT prepStatus = S_OK;
		std::wstring stagingPath;
		std::wstring finalPathSnapshot;
		int commitCalls = 0, releaseCalls = 0;
		bool releasePublished = false;
		std::string diagnostic;

		void onPlanned( const EnginePlan& plan ) override { ++planned; lastPlan = plan; }
		void onEngineResult( const EngineJobUiResult& ) override { }
		void onPrepared( const EngineJobExecutionHost::Prepared& ) override { ++prepared; }
		void onPreparationFailed( HRESULT hr ) override { ++prepFailed; prepStatus = hr; }
		void onExecutionResult( const EngineJobExecutionHost::Result& result, std::size_t units ) override
		{ ++results; lastExecution = result; executionUnits = units; }
		void onExecutionException( HRESULT, const wchar_t* ) override { ++exceptions; }
		void onFinalPathSnapshot( const std::wstring& path ) override { finalPathSnapshot = path; }
		void onStagingPath( const std::wstring& path ) override
		{
			stagingPath = path;
			if( engineState != nullptr ) engineState->stagingPath = path;
		}
		void onBeginOutputFailed( std::int32_t ) override { }
		void onPublishOutputFailed( std::int32_t ) override { }
		void onAuditWarning( std::int32_t ) override { }
		void onCommitBoundary() override { ++commitCalls; }
		void onResourcesReleased( bool published, const std::wstring& ) override
		{ ++releaseCalls; releasePublished = published; }
		void onEvent( const JobEvent& event ) override
		{ if( event.kind == JobEventKind::Diagnostic ) diagnostic = event.message; }
	};

	struct Scenario
	{
		JobCoordinator coordinator;
		JobHandle job;
		EngineState engine;
		Observer observer;
		CComPtr<Whisper::iAudioReader> reader;
		int readerDestroyed = 0;
		int opens = 0, transcriptSets = 0, progressTicks = 0, factoryCalls = 0;
		HRESULT openResult = S_OK;
		ModelFormat probeFormat = ModelFormat::Unknown;
		bool probeAvailable = false;

		bool start()
		{
			job = startTranscriptionHostTestJob( coordinator );
			CComObject<TestWhisperAudioReader>* raw = nullptr;
			CHECK( SUCCEEDED( CComObject<TestWhisperAudioReader>::CreateInstance( &raw ) ) );
			if( raw == nullptr ) return false;
			raw->destroyed = &readerDestroyed;
			raw->AddRef();
			reader.Attach( raw );
			engine.coordinator = &coordinator;
			engine.jobId = job.id;
			observer.engineState = &engine;
			return true;
		}

		EngineExecutionConfiguration configuration(
			EngineChoice choice, EngineOutputFormat format, bool useVulkan )
		{
			EngineExecutionConfiguration value;
			value.jobId = job.id;
			value.engineChoice = choice;
			value.outputFormat = format;
			value.useVulkan = useVulkan;
			value.useVad = false;
			value.inputPath = L"composition-input.wav";
			value.modelPath = L"composition-model.bin";
			return value;
		}

		EngineJobExecutionHost::Services preparation()
		{
			EngineJobExecutionHost::Services services;
			services.openAudioFile = [this]( const std::wstring&, CComPtr<Whisper::iAudioReader>& out )
			{
				++opens;
				if( FAILED( openResult ) ) return openResult;
				out = reader;
				return static_cast<HRESULT>( S_OK );
			};
			services.loadAudioFile = []( const std::wstring&, CComPtr<Whisper::iAudioBuffer>& )
			{ return static_cast<HRESULT>( E_NOTIMPL ); };
			services.cancellationRequested = [this]() { return job.cancellation.requested(); };
			services.setTranscriptFile = [this]( CAtlFile& file )
			{
				++transcriptSets;
				engine.transcriptFile = &file;
			};
			services.setProgressTicks = [this]( std::uint64_t ) { ++progressTicks; };
			if( probeFormat != ModelFormat::Unknown )
			{
				services.runtimeProbe.inspectModelFormat = [this]( const std::wstring& )
				{ return probeFormat; };
				services.runtimeProbe.findEngine = [this](
					EngineBackend::EngineFamily, EngineBackend::ComputeBackend, std::wstring& reason )
				{
					reason.clear();
					return probeAvailable;
				};
			}
			return services;
		}

		RunnerResult execute(
			const EngineExecutionConfiguration& configuration, bool replaceExisting, const std::wstring& finalPath )
		{
			TranscriptionJobExecutionServices services(
				configuration, job.cancellation, preparation(),
				[this]( EngineJobExecutionHost::Prepared&, IEngineJobObserver& )
				{
					++factoryCalls;
					return std::unique_ptr<IEngineJobServices>( new EngineServices( &engine ) );
				},
				TranscriptionJobExecutionServices::LegacyServicesFactory(), observer, observer );
			TranscriptionJobHost host(
				coordinator, job.id, job.cancellation, true, replaceExisting, finalPath, services, observer );
			return host.run();
		}
	};

	// Built-in engine success publishes the real transcript and audit sidecar.
	{
		Scenario scenario;
		if( scenario.start() )
		{
			const std::wstring finalPath = temp.file( L"composition-builtin.srt" );
			const RunnerResult result = scenario.execute(
				scenario.configuration( EngineChoice::BuiltinWhisper, EngineOutputFormat::Text, false ),
				false, finalPath );
			CHECK( result.status == RunnerStatus::Completed && result.code == 0 );
			CHECK( result.transcriptPublished && !result.auditWarning );
			CHECK( scenario.observer.planned == 1 && scenario.observer.lastPlan.selected == EngineKind::BuiltinWhisper );
			CHECK( scenario.observer.prepared == 1 && scenario.observer.results == 1 && scenario.observer.exceptions == 0 );
			CHECK( scenario.observer.executionUnits == 3 );
			CHECK( scenario.factoryCalls == 1 && scenario.engine.builtinCalls == 1 );
			CHECK( scenario.engine.vulkanCalls == 0 && scenario.engine.cudaCalls == 0 && scenario.engine.ggufCudaCalls == 0 );
			CHECK( scenario.engine.fallbackPrepares == 0 );
			CHECK( scenario.engine.transcriptFileSeen && scenario.transcriptSets == 1 && scenario.opens == 1 );
			CHECK( scenario.progressTicks == 1 );
			CHECK( scenario.observer.commitCalls == 1 && scenario.observer.releaseCalls == 1 && scenario.observer.releasePublished );
			CHECK( !scenario.observer.stagingPath.empty() );
			std::string transcript, audit;
			CHECK( readFile( finalPath, transcript ) && transcript == "atl-composition-transcript" );
			CHECK( readFile( finalPath + L".audit.txt", audit ) && audit == "atl-composition-audit" );
			CHECK( GetFileAttributesW( scenario.observer.stagingPath.c_str() ) == INVALID_FILE_ATTRIBUTES );
		}
	}

	// Engine failure preserves the previous transcript and publishes no audit.
	{
		Scenario scenario;
		if( scenario.start() )
		{
			const std::wstring finalPath = temp.file( L"composition-failure.srt" );
			CHECK( writeFile( finalPath, "previous transcript" ) );
			scenario.engine.code = E_FAIL;
			const RunnerResult result = scenario.execute(
				scenario.configuration( EngineChoice::BuiltinWhisper, EngineOutputFormat::Text, false ),
				false, finalPath );
			CHECK( result.status == RunnerStatus::Failed && result.code == static_cast<std::int32_t>( E_FAIL ) );
			CHECK( !result.transcriptPublished );
			CHECK( scenario.engine.builtinCalls == 1 && scenario.observer.results == 1 );
			CHECK( scenario.observer.commitCalls == 0 && scenario.observer.releaseCalls == 1 && !scenario.observer.releasePublished );
			CHECK( GetFileAttributesW( scenario.observer.stagingPath.c_str() ) == INVALID_FILE_ATTRIBUTES );
			CHECK( GetFileAttributesW( ( scenario.observer.stagingPath + L".audit.txt" ).c_str() ) == INVALID_FILE_ATTRIBUTES );
			CHECK( GetFileAttributesW( ( finalPath + L".audit.txt" ).c_str() ) == INVALID_FILE_ATTRIBUTES );
			std::string previous;
			CHECK( readFile( finalPath, previous ) && previous == "previous transcript" );
		}
	}

	// Cancellation accepted during the engine run stops before the commit boundary.
	{
		Scenario scenario;
		if( scenario.start() )
		{
			const std::wstring finalPath = temp.file( L"composition-cancelled.srt" );
			CHECK( writeFile( finalPath, "previous transcript" ) );
			scenario.engine.cancelDuringRun = true;
			const RunnerResult result = scenario.execute(
				scenario.configuration( EngineChoice::BuiltinWhisper, EngineOutputFormat::Text, false ),
				false, finalPath );
			CHECK( result.status == RunnerStatus::Stopped && result.code == 0 );
			CHECK( !result.transcriptPublished );
			CHECK( scenario.engine.cancelRequestSucceeded );
			CHECK( scenario.observer.lastExecution.job.cancelled );
			CHECK( scenario.observer.commitCalls == 0 && scenario.observer.releaseCalls == 1 && !scenario.observer.releasePublished );
			CHECK( GetFileAttributesW( scenario.observer.stagingPath.c_str() ) == INVALID_FILE_ATTRIBUTES );
			std::string previous;
			CHECK( readFile( finalPath, previous ) && previous == "previous transcript" );
		}
	}

	// Explicit classic Vulkan dispatch publishes through the same transaction.
	{
		Scenario scenario;
		if( scenario.start() )
		{
			scenario.probeFormat = ModelFormat::ClassicGgml;
			scenario.probeAvailable = true;
			const std::wstring finalPath = temp.file( L"composition-classic-vulkan.srt" );
			const RunnerResult result = scenario.execute(
				scenario.configuration( EngineChoice::WhisperCppVulkan, EngineOutputFormat::SubRip, true ),
				false, finalPath );
			CHECK( result.status == RunnerStatus::Completed && result.transcriptPublished );
			CHECK( scenario.observer.lastPlan.selected == EngineKind::WhisperCppVulkan );
			CHECK( scenario.engine.vulkanCalls == 1 && scenario.engine.builtinCalls == 0 );
			CHECK( scenario.engine.lastSelected == EngineKind::WhisperCppVulkan );
			std::string transcript;
			CHECK( readFile( finalPath, transcript ) && transcript == "atl-composition-transcript" );
		}
	}

	// Explicit transcribe.cpp GGUF Vulkan dispatch publishes through the same transaction.
	{
		Scenario scenario;
		if( scenario.start() )
		{
			scenario.probeFormat = ModelFormat::Gguf;
			scenario.probeAvailable = true;
			const std::wstring finalPath = temp.file( L"composition-gguf-vulkan.srt" );
			const RunnerResult result = scenario.execute(
				scenario.configuration( EngineChoice::TranscribeCppVulkan, EngineOutputFormat::SubRip, true ),
				false, finalPath );
			CHECK( result.status == RunnerStatus::Completed && result.transcriptPublished );
			CHECK( scenario.observer.lastPlan.selected == EngineKind::TranscribeCppVulkan );
			CHECK( scenario.engine.vulkanCalls == 1 && scenario.engine.builtinCalls == 0 );
			CHECK( scenario.engine.lastSelected == EngineKind::TranscribeCppVulkan );
			std::string transcript;
			CHECK( readFile( finalPath, transcript ) && transcript == "atl-composition-transcript" );
		}
	}

	// Audio preparation failure never creates engine services or touches the destination.
	{
		Scenario scenario;
		if( scenario.start() )
		{
			const std::wstring finalPath = temp.file( L"composition-prepare-failure.srt" );
			CHECK( writeFile( finalPath, "previous transcript" ) );
			scenario.openResult = E_ACCESSDENIED;
			const RunnerResult result = scenario.execute(
				scenario.configuration( EngineChoice::BuiltinWhisper, EngineOutputFormat::Text, false ),
				false, finalPath );
			CHECK( result.status == RunnerStatus::Failed && result.code == static_cast<std::int32_t>( E_ACCESSDENIED ) );
			CHECK( !result.transcriptPublished );
			CHECK( scenario.factoryCalls == 0 && scenario.engine.builtinCalls == 0 );
			CHECK( scenario.observer.prepFailed == 1 && scenario.observer.prepStatus == E_ACCESSDENIED );
			CHECK( scenario.observer.releaseCalls == 1 && !scenario.observer.releasePublished );
			CHECK( GetFileAttributesW( scenario.observer.stagingPath.c_str() ) == INVALID_FILE_ATTRIBUTES );
			std::string previous;
			CHECK( readFile( finalPath, previous ) && previous == "previous transcript" );
		}
	}
}

void testWavChunk( const TempDirectory& temp )
	{
		const std::wstring source = temp.file( L"source.wav" );
		const std::wstring slice = temp.file( L"slice.wav" );
		const std::wstring invalidSlice = temp.file( L"invalid.wav" );
		const std::wstring malformedSource = temp.file( L"malformed-riff.wav" );
		const std::wstring malformedSlice = temp.file( L"malformed-riff-slice.wav" );
		CHECK( createTestWav( source ) );
		std::uint64_t frames = 0, duration = 0;
		CHECK( SUCCEEDED( WhisperDesktop::WavChunk::inspect( source, frames, duration ) ) );
		CHECK( frames == 16 && duration == 16 * WhisperDesktop::WavChunk::ticksPerSampleFrame );
		CHECK( SUCCEEDED( WhisperDesktop::WavChunk::writeSlice( source, slice, 4, 12 ) ) );
		std::uint64_t sliceFrames = 0, sliceDuration = 0;
		CHECK( SUCCEEDED( WhisperDesktop::WavChunk::inspect( slice, sliceFrames, sliceDuration ) ) );
		CHECK( sliceFrames == 8 );
		std::string original, sliced;
		CHECK( readFile( source, original ) && readFile( slice, sliced ) );
		if( original.size() >= 44 + 24 && sliced.size() == 44 + 16 )
			CHECK( sliced.substr( 44 ) == original.substr( 44 + 8, 16 ) );
		else
			CHECK( false );
		CHECK( FAILED( WhisperDesktop::WavChunk::writeSlice( source, invalidSlice, 15, 17 ) ) );
		CHECK( GetFileAttributesW( invalidSlice.c_str() ) == INVALID_FILE_ATTRIBUTES );

		CHECK( createTestWav( malformedSource ) );
		std::string malformedBytes;
		CHECK( readFile( malformedSource, malformedBytes ) );
		if( malformedBytes.size() >= 44 )
		{
			// The RIFF size is bytes 4–7; zero is inconsistent with this valid data chunk.
			malformedBytes[4] = malformedBytes[5] = malformedBytes[6] = malformedBytes[7] = '\0';
			CHECK( writeFile( malformedSource, malformedBytes ) );
		}
		else
			CHECK( false );
		CHECK( FAILED( WhisperDesktop::WavChunk::inspect( malformedSource, frames, duration ) ) );
		CHECK( FAILED( WhisperDesktop::WavChunk::writeSlice( malformedSource, malformedSlice, 0, 8 ) ) );
		CHECK( GetFileAttributesW( malformedSlice.c_str() ) == INVALID_FILE_ATTRIBUTES );
	}

	bool buildFingerprint( const std::wstring& path, WhisperDesktop::Journal::FileFingerprint& result )
	{
		HRESULT hr = WhisperDesktop::JobWorkspace::fingerprint( path, result );
		if( FAILED( hr ) ) return false;
		return SUCCEEDED( WhisperDesktop::WindowsFileHash::sha256File( path, result.sha256 ) );
	}

	void testJobWorkspace( const TempDirectory& temp )
	{
		const std::wstring sourcePath = temp.file( L"job-source.wav" );
		const std::wstring modelPath = temp.file( L"job-model.bin" );
		const std::wstring outputPath = temp.file( L"job-output.srt" );
		CHECK( writeFile( sourcePath, "source audio fingerprint payload" ) );
		CHECK( writeFile( modelPath, "model fingerprint payload" ) );

		WhisperDesktop::Journal::Record request;
		request.jobId = 1001;
		request.engine = WhisperDesktop::EngineKind::WhisperCppVulkan;
		CHECK( buildFingerprint( sourcePath, request.input ) );
		CHECK( buildFingerprint( modelPath, request.model ) );
		CHECK( SUCCEEDED( WhisperDesktop::WindowsFileHash::toUtf8( outputPath, request.outputPath ) ) );
		request.language = "en";
		request.profile = "windows-stage3-smoke=v1";
		const auto plan = WhisperDesktop::Chunking::makePlan(
			100 * WhisperDesktop::Chunking::ticksPerSecond,
			60 * WhisperDesktop::Chunking::ticksPerSecond,
			10 * WhisperDesktop::Chunking::ticksPerSecond );
		CHECK( plan.size() == 2 );
		for( const auto& chunk : plan )
			request.chunks.push_back( { chunk, false, {}, {} } );
		CHECK( WhisperDesktop::Journal::valid( request ) );

		std::wstring directory, journalPath;
		WhisperDesktop::Journal::Record active;
		HANDLE lease = INVALID_HANDLE_VALUE;
		const HRESULT prepareHr = WhisperDesktop::JobWorkspace::prepare(
			request, directory, journalPath, active, lease );
		CHECK( SUCCEEDED( prepareHr ) && lease != INVALID_HANDLE_VALUE );
		if( FAILED( prepareHr ) || lease == INVALID_HANDLE_VALUE )
		{
			if( lease != INVALID_HANDLE_VALUE )
				WhisperDesktop::JobWorkspace::releaseLease( lease );
			WhisperDesktop::JobWorkspace::cleanupCompletedWorkspace( directory );
			return;
		}

		HANDLE competingLease = INVALID_HANDLE_VALUE;
		std::wstring competingDirectory, competingJournal;
		WhisperDesktop::Journal::Record competingRecord;
		CHECK( FAILED( WhisperDesktop::JobWorkspace::prepare(
			request, competingDirectory, competingJournal, competingRecord, competingLease ) ) );
		CHECK( competingLease == INVALID_HANDLE_VALUE );
		WhisperDesktop::JobWorkspace::releaseLease( competingLease );

		std::string checkpointHash;
		CHECK( SUCCEEDED( WhisperDesktop::JobWorkspace::writeCheckpointAtomic(
			directory, "chunk-0000.srt", "saved first chunk\n", checkpointHash ) ) );
		active.chunks[0].complete = true;
		active.chunks[0].resultFile = "chunk-0000.srt";
		active.chunks[0].resultSha256 = checkpointHash;
		CHECK( SUCCEEDED( WhisperDesktop::JournalStore::saveAtomic( journalPath, active ) ) );
		WhisperDesktop::JobWorkspace::releaseLease( lease );

		WhisperDesktop::Journal::Record resumedRequest = request;
		resumedRequest.jobId = 1002;
		std::wstring resumedDirectory, resumedJournal;
		WhisperDesktop::Journal::Record resumedRecord;
		HANDLE resumedLease = INVALID_HANDLE_VALUE;
		CHECK( SUCCEEDED( WhisperDesktop::JobWorkspace::prepare(
			resumedRequest, resumedDirectory, resumedJournal, resumedRecord, resumedLease ) ) );
		CHECK( resumedDirectory == directory );
		CHECK( resumedRecord.jobId == 1002 );
		CHECK( SUCCEEDED( WhisperDesktop::JournalStore::load( resumedJournal, resumedRecord ) ) );
		CHECK( resumedRecord.chunks.size() == 2 && resumedRecord.chunks[0].complete );
		WhisperDesktop::JobWorkspace::releaseLease( resumedLease );

		CHECK( writeFile( directory + L"\\chunk-0000.srt", "other first chunk\n" ) );
		WhisperDesktop::Journal::Record repairRequest = request;
		repairRequest.jobId = 1003;
		std::wstring repairDirectory, repairJournal;
		WhisperDesktop::Journal::Record repairRecord;
		HANDLE repairLease = INVALID_HANDLE_VALUE;
		CHECK( SUCCEEDED( WhisperDesktop::JobWorkspace::prepare(
			repairRequest, repairDirectory, repairJournal, repairRecord, repairLease ) ) );
		CHECK( repairDirectory == directory );
		CHECK( repairRecord.chunks.size() == 2 && !repairRecord.chunks[0].complete );
		WhisperDesktop::JobWorkspace::releaseLease( repairLease );

		WhisperDesktop::Journal::Record changedRequest = request;
		changedRequest.jobId = 1004;
		changedRequest.profile += ";changed";
		std::wstring changedDirectory, changedJournal;
		WhisperDesktop::Journal::Record changedRecord;
		HANDLE changedLease = INVALID_HANDLE_VALUE;
		CHECK( SUCCEEDED( WhisperDesktop::JobWorkspace::prepare(
			changedRequest, changedDirectory, changedJournal, changedRecord, changedLease ) ) );
		CHECK( changedDirectory != directory );
		CHECK( changedRecord.chunks.size() == 2 && !changedRecord.chunks[0].complete );
		WhisperDesktop::JobWorkspace::releaseLease( changedLease );

		WhisperDesktop::JobWorkspace::cleanupCompletedWorkspace( directory );
		WhisperDesktop::JobWorkspace::cleanupCompletedWorkspace( changedDirectory );
	}

	void testCudaChunkSessionPublicationCleanup( const TempDirectory& temp )
	{
		using namespace WhisperDesktop;
		const std::wstring sourcePath = temp.file( L"cuda-session-source.wav" );
		const std::wstring modelPath = temp.file( L"cuda-session-model.bin" );
		const std::wstring outputPath = temp.file( L"cuda-session-output.srt" );
		CHECK( writeFile( sourcePath, "classic CUDA session source" ) );
		CHECK( writeFile( modelPath, "classic CUDA session model" ) );

		Journal::Record request;
		request.jobId = 3001;
		request.engine = EngineKind::WhisperCppCuda;
		CHECK( buildFingerprint( sourcePath, request.input ) );
		CHECK( buildFingerprint( modelPath, request.model ) );
		CHECK( SUCCEEDED( WindowsFileHash::toUtf8( outputPath, request.outputPath ) ) );
		request.language = "en";
		request.profile = "classic-cuda-session-publication=v1";
		const std::uint64_t second = Chunking::ticksPerSecond;
		const auto plan = Chunking::makePlan( 100 * second, 60 * second, 10 * second );
		CHECK( plan.size() == 2 );
		for( const auto& chunk : plan )
			request.chunks.push_back( { chunk, false, {}, {} } );
		CHECK( Journal::valid( request ) );

		CudaExecutionHost::Session completedSession;
		std::wstring completedDirectory, completedJournal;
		Journal::Record completedRecord;
		HANDLE completedLease = INVALID_HANDLE_VALUE;
		const HRESULT completedPrepare = JobWorkspace::prepare(
			request, completedDirectory, completedJournal, completedRecord, completedLease );
		CHECK( SUCCEEDED( completedPrepare ) && completedLease != INVALID_HANDLE_VALUE );
		if( FAILED( completedPrepare ) || completedLease == INVALID_HANDLE_VALUE )
		{
			JobWorkspace::releaseLease( completedLease );
			JobWorkspace::cleanupCompletedWorkspace( completedDirectory );
			return;
		}
		completedSession.chunkSession().lease = completedLease;
		completedSession.chunkSession().directory = completedDirectory;
		std::string completedHash;
		CHECK( SUCCEEDED( JobWorkspace::writeCheckpointAtomic(
			completedDirectory, "chunk-0000.srt", "completed CUDA checkpoint\n", completedHash ) ) );
		completedRecord.chunks[0].complete = true;
		completedRecord.chunks[0].resultFile = "chunk-0000.srt";
		completedRecord.chunks[0].resultSha256 = completedHash;
		CHECK( SUCCEEDED( JournalStore::saveAtomic( completedJournal, completedRecord ) ) );

		CudaExecutionHost::Result completedResult;
		CHECK( CudaExecutionHost::completeWrittenOutput(
			completedSession, completedResult, S_OK ) == S_OK );
		CHECK( completedResult.outcome == CudaExecutionHost::Outcome::Succeeded && completedResult.code == S_OK );
		CHECK( completedSession.chunkSession().lease == INVALID_HANDLE_VALUE );
		CHECK( completedSession.chunkSession().directory.empty() );
		CHECK( GetFileAttributesW( completedDirectory.c_str() ) == INVALID_FILE_ATTRIBUTES );

		// Failed/cancelled publication must release the lease but retain checkpoints for resume.
		Journal::Record retainedRequest = request;
		retainedRequest.jobId = 3002;
		retainedRequest.profile += ";retain-on-failure";
		CudaExecutionHost::Session retainedSession;
		std::wstring retainedDirectory, retainedJournal;
		Journal::Record retainedRecord;
		HANDLE retainedLease = INVALID_HANDLE_VALUE;
		const HRESULT retainedPrepare = JobWorkspace::prepare(
			retainedRequest, retainedDirectory, retainedJournal, retainedRecord, retainedLease );
		CHECK( SUCCEEDED( retainedPrepare ) && retainedLease != INVALID_HANDLE_VALUE );
		if( FAILED( retainedPrepare ) || retainedLease == INVALID_HANDLE_VALUE )
		{
			JobWorkspace::releaseLease( retainedLease );
			JobWorkspace::cleanupCompletedWorkspace( retainedDirectory );
			return;
		}
		retainedSession.chunkSession().lease = retainedLease;
		retainedSession.chunkSession().directory = retainedDirectory;
		std::string retainedHash;
		CHECK( SUCCEEDED( JobWorkspace::writeCheckpointAtomic(
			retainedDirectory, "chunk-0000.srt", "retained CUDA checkpoint\n", retainedHash ) ) );
		retainedRecord.chunks[0].complete = true;
		retainedRecord.chunks[0].resultFile = "chunk-0000.srt";
		retainedRecord.chunks[0].resultSha256 = retainedHash;
		CHECK( SUCCEEDED( JournalStore::saveAtomic( retainedJournal, retainedRecord ) ) );
		CudaExecutionHost::Result failedResult;
		CHECK( CudaExecutionHost::completeWrittenOutput(
			retainedSession, failedResult, E_FAIL ) == E_FAIL );
		CHECK( failedResult.outcome == CudaExecutionHost::Outcome::Failed );
		CHECK( retainedSession.chunkSession().lease != INVALID_HANDLE_VALUE );
		CHECK( GetFileAttributesW( ( retainedDirectory + L"\\chunk-0000.srt" ).c_str() ) != INVALID_FILE_ATTRIBUTES );
		retainedSession.releaseResources( false );
		CHECK( retainedSession.chunkSession().lease == INVALID_HANDLE_VALUE );
		CHECK( GetFileAttributesW( retainedDirectory.c_str() ) != INVALID_FILE_ATTRIBUTES );

		Journal::Record resumedRequest = retainedRequest;
		resumedRequest.jobId = 3003;
		std::wstring resumedDirectory, resumedJournal;
		Journal::Record resumedRecord;
		HANDLE resumedLease = INVALID_HANDLE_VALUE;
		CHECK( SUCCEEDED( JobWorkspace::prepare(
			resumedRequest, resumedDirectory, resumedJournal, resumedRecord, resumedLease ) ) );
		CHECK( resumedLease != INVALID_HANDLE_VALUE && resumedDirectory == retainedDirectory );
		CHECK( resumedRecord.chunks.size() == 2 && resumedRecord.chunks[0].complete );
		JobWorkspace::releaseLease( resumedLease );
		JobWorkspace::cleanupCompletedWorkspace( retainedDirectory );
			CHECK( GetFileAttributesW( retainedDirectory.c_str() ) == INVALID_FILE_ATTRIBUTES );
	}


	void testChunkRestartLifecycle( const TempDirectory& temp )
	{
		using namespace WhisperDesktop;
		const std::wstring sourcePath = temp.file( L"restart-source.wav" );
		const std::wstring modelPath = temp.file( L"restart-model.bin" );
		const std::wstring outputPath = temp.file( L"restart-output.srt" );
		CHECK( writeFile( sourcePath, "restart integration source" ) );
		CHECK( writeFile( modelPath, "restart integration model" ) );
		CHECK( writeFile( outputPath, "previous transcript" ) );

		Journal::Record request;
		request.jobId = 2001;
		request.engine = EngineKind::WhisperCppVulkan;
		CHECK( buildFingerprint( sourcePath, request.input ) );
		CHECK( buildFingerprint( modelPath, request.model ) );
		CHECK( SUCCEEDED( WindowsFileHash::toUtf8( outputPath, request.outputPath ) ) );
		request.language = "en";
		request.profile = "stage3-restart-integration=v1";
		const std::uint64_t second = Chunking::ticksPerSecond;
		const auto plan = Chunking::makePlan( 100 * second, 60 * second, 10 * second );
		CHECK( plan.size() == 2 );
		for( const auto& chunk : plan )
			request.chunks.push_back( { chunk, false, {}, {} } );
		CHECK( Journal::valid( request ) );

		wchar_t executableBuffer[ 32768 ]{};
		const DWORD executableLength = GetModuleFileNameW( nullptr, executableBuffer, 32768 );
		CHECK( executableLength > 0 && executableLength < 32768 );
		if( executableLength == 0 || executableLength >= 32768 )
			return;
		const std::wstring executable( executableBuffer, executableLength );
		auto widenAscii = []( const std::string& value ) { return std::wstring( value.begin(), value.end() ); };
		std::atomic<bool> cancel{ false };
		auto runMockChunk = [&]( const std::string& resultName, const std::string& markerName,
			const char* mode, int childExit, DWORD& processExit ) -> HRESULT
		{
			const std::wstring command = L"\"" + executable + L"\" --mock-chunk-child \"" +
				widenAscii( resultName ) + L"\" \"" + widenAscii( markerName ) + L"\" " +
				widenAscii( mode ) + L" " + std::to_wstring( childExit );
			return ExternalProcess::runHiddenProcess( command, temp.path.c_str(), cancel, processExit,
				[]( const std::string& ) { return true; } );
		};

		std::wstring directory, journalPath;
		Journal::Record active;
		HANDLE lease = INVALID_HANDLE_VALUE;
		CHECK( SUCCEEDED( JobWorkspace::prepare( request, directory, journalPath, active, lease ) ) );
		if( lease == INVALID_HANDLE_VALUE )
			return;

		DWORD childExit = 0xffffffffu;
		CHECK( runMockChunk( "chunk-0000.srt", "chunk-0000.count", "first", 0, childExit ) == S_OK );
		CHECK( childExit == 0 );
		std::string firstData;
		CHECK( readFile( temp.file( L"chunk-0000.srt" ), firstData ) );
		std::vector<VulkanCli::Cue> firstCues;
		CHECK( VulkanChunkResult::parseSrtResult( firstData, firstCues ) && firstCues.size() == 1 );

		std::string firstHash;
		CHECK( SUCCEEDED( JobWorkspace::writeCheckpointAtomic( directory, "chunk-0000.srt", firstData, firstHash ) ) );
		active.chunks[0].complete = true;
		active.chunks[0].resultFile = "chunk-0000.srt";
		active.chunks[0].resultSha256 = firstHash;
		CHECK( SUCCEEDED( JournalStore::saveAtomic( journalPath, active ) ) );

		// A stop after chunk 0 discards the staged transcript but retains the checkpoint.
		{
			OutputTransaction interrupted;
			CHECK( SUCCEEDED( interrupted.begin( outputPath ) ) );
			CHECK( SUCCEEDED( interrupted.file().Write( "unpublished partial result", static_cast<DWORD>( sizeof( "unpublished partial result" ) - 1 ) ) ) );
		}
		std::string outputData;
		CHECK( readFile( outputPath, outputData ) && outputData == "previous transcript" );
		std::string firstCount;
		CHECK( readFile( temp.file( L"chunk-0000.count" ), firstCount ) && firstCount == "1" );
		JobWorkspace::releaseLease( lease );

		// Resume as a new job: only the unfinished second chunk may execute.
		Journal::Record resumedRequest = request;
		resumedRequest.jobId = 2002;
		std::wstring resumedDirectory, resumedJournal;
		Journal::Record resumed;
		HANDLE resumedLease = INVALID_HANDLE_VALUE;
		CHECK( SUCCEEDED( JobWorkspace::prepare( resumedRequest, resumedDirectory, resumedJournal, resumed, resumedLease ) ) );
		CHECK( resumedLease != INVALID_HANDLE_VALUE && resumedDirectory == directory );
		if( resumedLease == INVALID_HANDLE_VALUE )
		{
			JobWorkspace::cleanupCompletedWorkspace( directory );
			return;
		}
		CHECK( resumed.jobId == 2002 && resumed.chunks.size() == 2 );
		CHECK( resumed.chunks[0].complete && !resumed.chunks[1].complete );
		std::string resumedFirstData;
		CHECK( readFile( directory + L"\\chunk-0000.srt", resumedFirstData ) );
		std::vector<VulkanCli::Cue> resumedFirstCues;
		CHECK( VulkanChunkResult::parseSrtResult( resumedFirstData, resumedFirstCues ) && resumedFirstCues.size() == 1 );
		CHECK( readFile( temp.file( L"chunk-0000.count" ), firstCount ) && firstCount == "1" );

		// A nonzero child exit and malformed output must not complete chunk 1.
		childExit = 0xffffffffu;
		CHECK( runMockChunk( "chunk-0001.srt", "chunk-0001.count", "second", 7, childExit ) == S_OK );
		CHECK( childExit == 7 && !resumed.chunks[1].complete );
		childExit = 0xffffffffu;
		CHECK( runMockChunk( "chunk-0001.srt", "chunk-0001.count", "invalid", 0, childExit ) == S_OK );
		CHECK( childExit == 0 );
		std::string invalidData;
		CHECK( readFile( temp.file( L"chunk-0001.srt" ), invalidData ) );
		std::vector<VulkanCli::Cue> invalidCues;
		CHECK( !VulkanChunkResult::parseSrtResult( invalidData, invalidCues ) );
		CHECK( !resumed.chunks[1].complete );

		// Only a clean exit plus valid SRT is allowed to create the second checkpoint.
		childExit = 0xffffffffu;
		CHECK( runMockChunk( "chunk-0001.srt", "chunk-0001.count", "second", 0, childExit ) == S_OK );
		CHECK( childExit == 0 );
		std::string secondData;
		CHECK( readFile( temp.file( L"chunk-0001.srt" ), secondData ) );
		std::vector<VulkanCli::Cue> secondCues;
		CHECK( VulkanChunkResult::parseSrtResult( secondData, secondCues ) && secondCues.size() == 1 );
		std::string secondHash;
		CHECK( SUCCEEDED( JobWorkspace::writeCheckpointAtomic( directory, "chunk-0001.srt", secondData, secondHash ) ) );
		resumed.chunks[1].complete = true;
		resumed.chunks[1].resultFile = "chunk-0001.srt";
		resumed.chunks[1].resultSha256 = secondHash;
		CHECK( SUCCEEDED( JournalStore::saveAtomic( resumedJournal, resumed ) ) );
		std::string secondCount;
		CHECK( readFile( temp.file( L"chunk-0001.count" ), secondCount ) && secondCount == "3" );
		CHECK( readFile( temp.file( L"chunk-0000.count" ), firstCount ) && firstCount == "1" );

		std::vector<Chunking::ChunkResult> results( 2 );
		results[0].successful = results[1].successful = true;
		for( const auto& cue : resumedFirstCues )
			results[0].cues.push_back( { cue.begin, cue.end, cue.text } );
		for( const auto& cue : secondCues )
			results[1].cues.push_back( { cue.begin, cue.end, cue.text } );
		const auto merged = Chunking::merge( plan, results, 100 * second );
		CHECK( merged.complete && merged.cues.size() == 2 );
		if( merged.cues.size() == 2 )
		{
			CHECK( merged.cues[0].begin == 10 * second );
			CHECK( merged.cues[1].begin == 60 * second );
		}

		// The original destination changes only after both chunks are valid and merged.
		OutputTransaction completed;
		CHECK( SUCCEEDED( completed.begin( outputPath ) ) );
		const std::string published = std::string( "1\n00:00:10,000 --> 00:00:12,000\nfirst chunk\n\n" ) +
			"2\n00:01:00,000 --> 00:01:02,000\nsecond chunk\n";
		CHECK( SUCCEEDED( completed.file().Write( published.data(), static_cast<DWORD>( published.size() ) ) ) );
		CHECK( SUCCEEDED( completed.publishTranscript( true ) ) );
		CHECK( readFile( outputPath, outputData ) && outputData == published );

		JobWorkspace::releaseLease( resumedLease );
		JobWorkspace::cleanupCompletedWorkspace( directory );
	}


	void testVulkanChunkEngineIdentity()
	{
		using namespace WhisperDesktop;
		VulkanChunkRunner::Request request;
		CHECK( VulkanChunkRunner::engineKindFor( request ) == EngineKind::WhisperCppVulkan );
		request.gguf = true;
		CHECK( VulkanChunkRunner::engineKindFor( request ) == EngineKind::TranscribeCppVulkan );
	}

	void testCudaRuntimeDirectorySelection( const TempDirectory& temp )
	{
		using namespace WhisperDesktop;
		IMAGE_IMPORT_DESCRIPTOR nullImport{};
		CHECK( CudaRuntimeResolver::isNullImportDescriptor( nullImport ) );
		nullImport.FirstThunk = 1;
		CHECK( !CudaRuntimeResolver::isNullImportDescriptor( nullImport ) );
		CudaRuntimeResolver::DelayImportDescriptor nullDelay{};
		CHECK( CudaRuntimeResolver::isNullDelayImportDescriptor( nullDelay ) );
		nullDelay.iat = 1;
		CHECK( !CudaRuntimeResolver::isNullDelayImportDescriptor( nullDelay ) );
		const std::wstring toolkitRoot = temp.file( L"cuda-toolkit-root" );
		const std::wstring toolkitBin = toolkitRoot + L"\\bin";
		CHECK( CreateDirectoryW( toolkitRoot.c_str(), nullptr ) != FALSE );
		CHECK( CreateDirectoryW( toolkitBin.c_str(), nullptr ) != FALSE );

		std::wstring selected, reason;
		CHECK( CudaRuntimeResolver::selectRuntimeDirectory( toolkitRoot, selected, reason ) );
		CHECK( selected == toolkitBin );

		const std::wstring runtimeRoot = temp.file( L"cuda-runtime-dlls" );
		CHECK( CreateDirectoryW( runtimeRoot.c_str(), nullptr ) != FALSE );
		CHECK( writeFile( runtimeRoot + L"\\cudart64_12.dll", "fixture" ) );
		CHECK( CudaRuntimeResolver::selectRuntimeDirectory( runtimeRoot, selected, reason ) );
		CHECK( selected == runtimeRoot );

		const std::wstring appDirectory = temp.file( L"cuda-app-directory" );
		CHECK( CreateDirectoryW( appDirectory.c_str(), nullptr ) != FALSE );
		std::wstring pluginPath, pluginReason;
		CHECK( CudaRuntimeResolver::locateBundledBackendPlugin( appDirectory, pluginPath, pluginReason ) );
		CHECK( pluginPath.empty() ); // A static build is permitted when no dynamic plugin is bundled.
		CHECK( writeFile( appDirectory + L"\\ggml-cuda.dll", "plugin fixture" ) );
		CHECK( CudaRuntimeResolver::locateBundledBackendPlugin( appDirectory, pluginPath, pluginReason ) );
		CHECK( pluginPath == appDirectory + L"\\ggml-cuda.dll" );
		DeleteFileW( pluginPath.c_str() );

		const std::wstring recursiveRoot = temp.file( L"cuda-runtime-recursive" );
		CHECK( CreateDirectoryW( recursiveRoot.c_str(), nullptr ) != FALSE );
		CHECK( CudaRuntimeResolver::selectRuntimeDirectory( recursiveRoot, selected, reason ) );
		CHECK( selected == recursiveRoot );

		// Only resolved DLLs are exposed to the child. The 1.4 GB source folder
		// itself is never added to PATH; staging copies resolved DLLs under %TEMP%.
		const std::wstring stageSourceRoot = temp.file( L"cuda-stage-source" );
		CHECK( CreateDirectoryW( stageSourceRoot.c_str(), nullptr ) != FALSE );
		const std::wstring stageSource = stageSourceRoot + L"\\cudart64_12.dll";
		CHECK( writeFile( stageSource, "runtime fixture" ) );
		CudaRuntimeResolver::Result stageRuntime;
		std::wstring canonicalStageSource;
		CHECK( CudaRuntimeResolver::canonicalPath( stageSource, canonicalStageSource ) );
		std::string stageHash;
		WindowsFileHash::FileIdentity stageIdentity;
		CHECK( SUCCEEDED( WindowsFileHash::sha256FileCached( canonicalStageSource, stageHash, &stageIdentity ) ) );
		stageRuntime.resolvedFiles.push_back( canonicalStageSource );
		stageRuntime.resolvedFileHashes.push_back( stageHash );
		stageRuntime.resolvedFileIdentities.push_back( stageIdentity );
		stageRuntime.runtimeFiles.push_back( canonicalStageSource );
		stageRuntime.ready = true;
		stageRuntime.driverVersion = 12040;
		CudaRuntimeResolver::Device stageDevice;
		stageDevice.index = 0;
		stageDevice.name = L"CUDA staging fixture";
		stageDevice.computeMajor = 8;
		stageDevice.computeMinor = 6;
		stageDevice.uuid = "00112233445566778899aabbccddeeff";
		stageDevice.pciBusId = "00000000:01:00.0";
		stageRuntime.devices.push_back( stageDevice );

		// Overlap staging and cleanup across workers: the shared parent must not
		// disappear while another call is creating its private GUID child.
		constexpr unsigned stagingWorkerCount = 8;
		constexpr unsigned stagingIterations = 12;
		std::atomic<unsigned> stagingWorkersReady{ 0 };
		std::atomic<bool> beginConcurrentStaging{ false };
		std::atomic<unsigned> concurrentFailures{ 0 };
		std::atomic<unsigned long> firstStageFailureHr{ 0 };
		std::vector<std::thread> stagingWorkers;
		for( unsigned i = 0; i < stagingWorkerCount; ++i )
		{
			stagingWorkers.emplace_back( [&]()
			{
				stagingWorkersReady.fetch_add( 1, std::memory_order_release );
				while( !beginConcurrentStaging.load( std::memory_order_acquire ) )
					std::this_thread::yield();
				for( unsigned iteration = 0; iteration < stagingIterations; ++iteration )
				{
					std::wstring concurrentPath;
					std::vector<std::wstring> concurrentDirectories;
					std::vector<HANDLE> concurrentPinnedFiles;
					const HRESULT hr = CudaRuntimeResolver::stageSelectiveDependencies(
						stageRuntime, concurrentPath, concurrentDirectories, concurrentPinnedFiles );
					bool stagedFileExists = false;
					if( concurrentDirectories.size() == 1 )
						stagedFileExists = PathFileExistsW(
							( concurrentDirectories[0] + L"\\cudart64_12.dll" ).c_str() ) != FALSE;
					if( FAILED( hr ) || concurrentPath.empty() || concurrentDirectories.size() != 1 ||
						!stagedFileExists )
					{
						if( FAILED( hr ) )
						{
							unsigned long expected = 0;
						firstStageFailureHr.compare_exchange_strong( expected,
							static_cast<unsigned long>( hr ), std::memory_order_relaxed );
						}
						concurrentFailures.fetch_add( 1, std::memory_order_relaxed );
					}
					CudaRuntimeResolver::closePinnedFiles( concurrentPinnedFiles );
					CudaRuntimeResolver::cleanupSelectiveDependencies( concurrentDirectories );
				}
			} );
		}
		while( stagingWorkersReady.load( std::memory_order_acquire ) != stagingWorkerCount )
			std::this_thread::yield();
		beginConcurrentStaging.store( true, std::memory_order_release );
		for( auto& worker : stagingWorkers ) worker.join();
		if( concurrentFailures.load( std::memory_order_relaxed ) != 0 )
			std::fprintf( stderr, "CUDA staging concurrency failures: %u; first HRESULT=0x%08lx (Win32=%lu)\n",
				concurrentFailures.load( std::memory_order_relaxed ), firstStageFailureHr.load( std::memory_order_relaxed ),
				HRESULT_CODE( static_cast<HRESULT>( firstStageFailureHr.load( std::memory_order_relaxed ) ) ) );
		CHECK( concurrentFailures.load( std::memory_order_relaxed ) == 0 );

		std::wstring stagedPath;
		std::vector<std::wstring> stagedDirectories;
		std::vector<HANDLE> stagedPinnedFiles;
		const HRESULT stageHr = CudaRuntimeResolver::stageSelectiveDependencies(
			stageRuntime, stagedPath, stagedDirectories, stagedPinnedFiles );
		if( FAILED( stageHr ) )
			std::fprintf( stderr, "CUDA staging HRESULT=0x%08lx (Win32=%lu)\n",
				static_cast<unsigned long>( stageHr ), HRESULT_CODE( stageHr ) );
		CHECK( SUCCEEDED( stageHr ) );
		CHECK( !stagedPath.empty() && stagedPath.find( L".whisperdesktop-runtime-stage" ) != std::wstring::npos );
		CHECK( stagedPath != stageSourceRoot ); // expose only the dedicated staging subdirectory, not the source directory itself
		CHECK( stagedDirectories.size() == 1 );
		CHECK( PathFileExistsW( ( stagedDirectories[0] + L"\\cudart64_12.dll" ).c_str() ) );
		CudaRuntimeResolver::closePinnedFiles( stagedPinnedFiles );
		CudaRuntimeResolver::cleanupSelectiveDependencies( stagedDirectories );
		CHECK( PathFileExistsW( stageSource.c_str() ) );

		// A differing ChangeTime alone must trigger content verification, not
		// an automatic rejection or a cache hit.
		CudaRuntimeResolver::Result changedChangeTime = stageRuntime;
		changedChangeTime.resolvedFileIdentities[0].changeTime.QuadPart += 1;
		std::wstring changeTimeStagePath;
		std::vector<std::wstring> changeTimeStageDirectories;
		std::vector<HANDLE> changeTimePinnedFiles;
		CHECK( SUCCEEDED( CudaRuntimeResolver::stageSelectiveDependencies(
			changedChangeTime, changeTimeStagePath, changeTimeStageDirectories, changeTimePinnedFiles ) ) );
		CudaRuntimeResolver::closePinnedFiles( changeTimePinnedFiles );
		CudaRuntimeResolver::cleanupSelectiveDependencies( changeTimeStageDirectories );
		Sleep( 20 );
		CHECK( writeFile( stageSource, "changed runtime" ) );
		std::wstring staleStagePath;
		std::vector<std::wstring> staleStageDirectories;
		std::vector<HANDLE> stalePinnedFiles;
		CHECK( FAILED( CudaRuntimeResolver::stageSelectiveDependencies(
			stageRuntime, staleStagePath, staleStageDirectories, stalePinnedFiles ) ) );
		CudaRuntimeResolver::closePinnedFiles( stalePinnedFiles );
		CudaRuntimeResolver::cleanupSelectiveDependencies( staleStageDirectories );
		DeleteFileW( stageSource.c_str() );
		RemoveDirectoryW( stageSourceRoot.c_str() );

		// Manifest hashes bind the executable and plugin to the exact pinned
		// whisper.cpp/GGML source identity; unrelated llama.cpp plugins cannot pass.
		const std::wstring manifestExe = appDirectory + L"\\whisper-cli.exe";
		const std::wstring manifestPath = appDirectory + L"\\cuda-backend.manifest";
		CHECK( writeFile( manifestExe, "pinned whisper cuda executable fixture" ) );
		std::string executableHash;
		CHECK( SUCCEEDED( WindowsFileHash::sha256File( manifestExe, executableHash ) ) );
		const std::string manifestPrefix =
			"format=WhisperDesktop-CUDA-Backend-v4\n"
			"engine=whisper.cpp\n"
			"engine_commit=96ec4d9823e9d0211944172da35f9f29134af990\n"
			"ggml_identity=tree:95cd75075ba54801c6e80258f78719fa594fd18c\n"
			"cuda_min_runtime=12.4\n"
			"cuda_architectures=86\n"
			"mode=static\n";
		const std::string manifestSuffix =
			"plugin=none\nplugin_sha256=none\n"
			"engine_dlls=none\n"
			"dynamic_dlls=none\n"
			"runtime_closure=cudart64_12.dll;cublas64_12.dll;cublasLt64_12.dll\n"
			"runtime_dlls=cudart64_12.dll;cublas64_12.dll;cublasLt64_12.dll\n";
		CHECK( writeFile( manifestPath, manifestPrefix + "executable_sha256=" + executableHash + "\n" + manifestSuffix ) );
		std::string buildIdentity;
		std::vector<std::wstring> runtimeAllowlist;
		std::vector<std::wstring> dynamicDependencies;
		std::vector<std::wstring> runtimeClosure;
		std::vector<std::wstring> engineDependencies;
		std::vector<std::pair<int, int>> cudaArchitectures;
		CudaRuntimeResolver::FileVersion minimumRuntime;
		auto validateManifest = [&]( const std::wstring& pluginPath, const CudaRuntimeResolver::BuildSpec& spec )
		{
			return CudaRuntimeResolver::validateBuildManifest( manifestExe, appDirectory, pluginPath,
				buildIdentity, runtimeAllowlist, dynamicDependencies, runtimeClosure, engineDependencies,
				cudaArchitectures, minimumRuntime, reason, spec );
		};
		CHECK( validateManifest( L"", CudaRuntimeResolver::classicWhisperBuildSpec() ) );
		CHECK( buildIdentity.find( "whisper.cpp@96ec4d9823e9d0211944172da35f9f29134af990" ) == 0 );
		CHECK( minimumRuntime.major == 12 && minimumRuntime.minor == 4 );
		CHECK( cudaArchitectures.size() == 1 && cudaArchitectures[0].first == 8 && cudaArchitectures[0].second == 6 );
		CHECK( runtimeAllowlist.size() == 3 && runtimeClosure.size() == 3 && dynamicDependencies.empty() );
		std::vector<std::pair<int, int>> parsedArchitectures;
		CHECK( CudaRuntimeResolver::parseCudaArchitectureList( "86;89", parsedArchitectures ) );
		CHECK( parsedArchitectures.size() == 2 && parsedArchitectures[0] == std::make_pair( 8, 6 ) &&
			parsedArchitectures[1] == std::make_pair( 8, 9 ) );
		CHECK( !CudaRuntimeResolver::parseCudaArchitectureList( "86;86", parsedArchitectures ) );
		CHECK( !CudaRuntimeResolver::parseCudaArchitectureList( "86;", parsedArchitectures ) );
		CudaRuntimeResolver::Device capabilityDevice;
		capabilityDevice.computeMajor = 8;
		capabilityDevice.computeMinor = 6;
		CHECK( CudaRuntimeResolver::supportsDevice( capabilityDevice, parsedArchitectures ) == false ); // duplicate-list parse failed and cleared output
		CHECK( CudaRuntimeResolver::parseCudaArchitectureList( "86", parsedArchitectures ) );
		CHECK( CudaRuntimeResolver::supportsDevice( capabilityDevice, parsedArchitectures ) );
		capabilityDevice.computeMinor = 5;
		CHECK( !CudaRuntimeResolver::supportsDevice( capabilityDevice, parsedArchitectures ) );
		capabilityDevice.computeMinor = 9;
		CHECK( CudaRuntimeResolver::supportsDevice( capabilityDevice, parsedArchitectures ) );
		capabilityDevice.computeMajor = 9;
		capabilityDevice.computeMinor = 0;
		CHECK( !CudaRuntimeResolver::supportsDevice( capabilityDevice, parsedArchitectures ) );
		CHECK( CudaRuntimeResolver::normalizeDeviceUuid( "GPU-01234567-89AB-CDEF-0123-456789ABCDEF" ) ==
			"0123456789abcdef0123456789abcdef" );
		std::string unsupportedArchitecturePrefix = manifestPrefix;
		const std::size_t architectureField = unsupportedArchitecturePrefix.find( "cuda_architectures=86" );
		CHECK( architectureField != std::string::npos );
		unsupportedArchitecturePrefix.replace( architectureField, std::strlen( "cuda_architectures=86" ), "cuda_architectures=89" );
		CHECK( writeFile( manifestPath, unsupportedArchitecturePrefix +
			"executable_sha256=" + executableHash + "\n" + manifestSuffix ) );
		CHECK( !validateManifest( L"", CudaRuntimeResolver::classicWhisperBuildSpec() ) );
		CHECK( runtimeAllowlist.size() == 3 );
		CHECK( runtimeAllowlist[0] == L"cudart64_12.dll" );
		CHECK( runtimeAllowlist[1] == L"cublas64_12.dll" );
		CHECK( runtimeAllowlist[2] == L"cublasLt64_12.dll" );
		const std::wstring companionPath = appDirectory + L"\\ggml-base.dll";
		CHECK( writeFile( companionPath, "pinned engine companion fixture" ) );
		std::string companionHash;
		CHECK( SUCCEEDED( WindowsFileHash::sha256File( companionPath, companionHash ) ) );
		const std::string companionManifest = manifestPrefix + "executable_sha256=" + executableHash +
			"\nplugin=none\nplugin_sha256=none\nengine_dlls=ggml-base.dll:" + companionHash +
			"\ndynamic_dlls=none\nruntime_closure=cudart64_12.dll;cublas64_12.dll;cublasLt64_12.dll" +
			"\nruntime_dlls=cudart64_12.dll;cublas64_12.dll;cublasLt64_12.dll\n";
		CHECK( writeFile( manifestPath, companionManifest ) );
		CHECK( validateManifest( L"", CudaRuntimeResolver::classicWhisperBuildSpec() ) );
		CHECK( engineDependencies.size() == 1 && engineDependencies[0] == companionPath );
		CHECK( writeFile( companionPath, "modified unrelated ggml companion" ) );
		CHECK( !validateManifest( L"", CudaRuntimeResolver::classicWhisperBuildSpec() ) );
		DeleteFileW( companionPath.c_str() );
		const std::wstring dynamicPlugin = appDirectory + L"\\ggml-cuda.dll";
		CHECK( writeFile( dynamicPlugin, "same-build plugin fixture" ) );
		std::string pluginHash;
		CHECK( SUCCEEDED( WindowsFileHash::sha256File( dynamicPlugin, pluginHash ) ) );
		CHECK( writeFile( manifestPath, manifestPrefix + "mode=dynamic\n" ) );
		CHECK( !validateManifest( dynamicPlugin, CudaRuntimeResolver::classicWhisperBuildSpec() ) ); // duplicate mode is rejected
		const std::string dynamicManifest =
			"format=WhisperDesktop-CUDA-Backend-v4\nengine=whisper.cpp\n"
			"engine_commit=96ec4d9823e9d0211944172da35f9f29134af990\n"
			"ggml_identity=tree:95cd75075ba54801c6e80258f78719fa594fd18c\n"
			"cuda_min_runtime=12.4\n"
			"cuda_architectures=86\n"
			"mode=dynamic\nexecutable_sha256=" + executableHash +
			"\nplugin=ggml-cuda.dll\nplugin_sha256=" + pluginHash +
			"\nengine_dlls=none"
			"\ndynamic_dlls=none\nruntime_closure=cudart64_12.dll;cublas64_12.dll;cublasLt64_12.dll"
			"\nruntime_dlls=cudart64_12.dll;cublas64_12.dll;cublasLt64_12.dll\n";
		CHECK( writeFile( manifestPath, dynamicManifest ) );
		CHECK( validateManifest( dynamicPlugin, CudaRuntimeResolver::classicWhisperBuildSpec() ) );
		CHECK( buildIdentity.find( ";mode=dynamic;plugin=" ) != std::string::npos );
		DeleteFileW( dynamicPlugin.c_str() );
		const std::string transcribeManifest =
			"format=WhisperDesktop-CUDA-Backend-v4\nengine=transcribe.cpp\n"
			"engine_commit=fcdf11ce393741db1bf7a84c9d3b6d74c6684866\n"
			"ggml_identity=tree:ecd3d8ca0a60305f2be05597782071fdac5850eb\n"
			"cuda_min_runtime=12.9\n"
			"cuda_architectures=86\n"
			"mode=static\nexecutable_sha256=" + executableHash +
			"\nplugin=none\nplugin_sha256=none\nengine_dlls=none\n"
			"dynamic_dlls=none\nruntime_closure=cudart64_12.dll;cublas64_12.dll;cublasLt64_12.dll\n"
				"runtime_dlls=cudart64_12.dll;cublas64_12.dll;cublasLt64_12.dll\n";
		CHECK( writeFile( manifestPath, transcribeManifest ) );
		CHECK( validateManifest( L"", CudaRuntimeResolver::transcribeCppBuildSpec() ) );
		CHECK( buildIdentity.find( "transcribe.cpp@fcdf11ce393741db1bf7a84c9d3b6d74c6684866" ) == 0 );
		CHECK( minimumRuntime.major == 12 && minimumRuntime.minor == 9 );
			CHECK( writeFile( manifestPath, transcribeManifest + "bundle_version=0.6.0\n" ) );
			CHECK( !validateManifest( L"", CudaRuntimeResolver::transcribeCppBuildSpec() ) );
			const std::wstring officialPlugin = appDirectory + L"\\ggml-cuda.dll";
			const std::wstring officialGgml = appDirectory + L"\\ggml.dll";
			const std::wstring officialGgmlBase = appDirectory + L"\\ggml-base.dll";
			const std::wstring officialGgmlCpu = appDirectory + L"\\ggml-cpu.dll";
			const std::wstring officialTranscribe = appDirectory + L"\\transcribe.dll";
			CHECK( writeFile( officialPlugin, "official transcribe cuda plugin fixture" ) );
			CHECK( writeFile( officialGgml, "official transcribe ggml fixture" ) );
			CHECK( writeFile( officialGgmlBase, "official transcribe ggml base fixture" ) );
			CHECK( writeFile( officialGgmlCpu, "official transcribe ggml cpu fixture" ) );
			CHECK( writeFile( officialTranscribe, "official transcribe API fixture" ) );
			std::string officialPluginHash, officialGgmlHash, officialGgmlBaseHash, officialGgmlCpuHash, officialTranscribeHash;
			CHECK( SUCCEEDED( WindowsFileHash::sha256File( officialPlugin, officialPluginHash ) ) );
			CHECK( SUCCEEDED( WindowsFileHash::sha256File( officialGgml, officialGgmlHash ) ) );
			CHECK( SUCCEEDED( WindowsFileHash::sha256File( officialGgmlBase, officialGgmlBaseHash ) ) );
			CHECK( SUCCEEDED( WindowsFileHash::sha256File( officialGgmlCpu, officialGgmlCpuHash ) ) );
			CHECK( SUCCEEDED( WindowsFileHash::sha256File( officialTranscribe, officialTranscribeHash ) ) );
			const std::string officialReleaseManifest =
				"format=WhisperDesktop-CUDA-Backend-v5\nengine=transcribe.cpp\n"
				"engine_commit=fcdf11ce393741db1bf7a84c9d3b6d74c6684866\n"
				"ggml_identity=tree:ecd3d8ca0a60305f2be05597782071fdac5850eb\n"
				"cuda_min_runtime=12.4\ncuda_architectures=75;80;86;89;90\nmode=dynamic\n"
				"executable_sha256=" + executableHash + "\nplugin=ggml-cuda.dll\nplugin_sha256=" + officialPluginHash +
				"\nengine_dlls=ggml-base.dll:" + officialGgmlBaseHash + ";ggml-cpu.dll:" + officialGgmlCpuHash +
					";ggml.dll:" + officialGgmlHash + ";transcribe.dll:" + officialTranscribeHash +
				"\ndynamic_dlls=none\nruntime_closure=cudart64_12.dll;cublas64_12.dll;cublasLt64_12.dll\n"
				"runtime_dlls=cudart64_12.dll;cublas64_12.dll;cublasLt64_12.dll\n"
				"provenance=official-release\ncuda_build_toolkit=12.9.0\ncuda_upstream_min_runtime=12.1\n"
				"bundle_sha256=6478edc9fba3c0be3b7c8b53a657624175b61a10acbc3680ec4507f70f855246\n"
				"bundle_size=260549781\nbundle_version=0.6.0\nbundle_header_hash=bbf5386cbd965136\n"
				"bundle_asset=windows-x86_64-cuda\nbundle_contract_lane=none\n";
			CHECK( writeFile( manifestPath, officialReleaseManifest ) );
			CHECK( validateManifest( officialPlugin, CudaRuntimeResolver::transcribeCppBuildSpec() ) );
			CHECK( minimumRuntime.major == 12 && minimumRuntime.minor == 4 );
			CHECK( buildIdentity.find( ";provenance=official-release;cuda-build-toolkit=12.9.0;cuda-upstream-min-runtime=12.1" ) != std::string::npos );
			CHECK( buildIdentity.find( ";bundle-version=0.6.0;bundle-sha256=6478edc9fba3c0be3b7c8b53a657624175b61a10acbc3680ec4507f70f855246;bundle-size=260549781" ) != std::string::npos );
			CHECK( buildIdentity.find( ";bundle-header-hash=bbf5386cbd965136;bundle-asset=windows-x86_64-cuda;bundle-contract-lane=none" ) != std::string::npos );
			std::string staticOfficialManifest = officialReleaseManifest;
			const std::size_t dynamicModeOffset = staticOfficialManifest.find( "mode=dynamic" );
			CHECK( dynamicModeOffset != std::string::npos );
			if( dynamicModeOffset != std::string::npos )
				staticOfficialManifest.replace( dynamicModeOffset, std::strlen( "mode=dynamic" ), "mode=static" );
			CHECK( writeFile( manifestPath, staticOfficialManifest ) );
			CHECK( !validateManifest( officialPlugin, CudaRuntimeResolver::transcribeCppBuildSpec() ) );
			std::string alteredArchitectureManifest = officialReleaseManifest;
			const std::string pinnedArchitectures = "75;80;86;89;90";
			const std::size_t architectureOffset = alteredArchitectureManifest.find( pinnedArchitectures );
			CHECK( architectureOffset != std::string::npos );
			if( architectureOffset != std::string::npos )
				alteredArchitectureManifest.replace( architectureOffset, pinnedArchitectures.size(), "75;80;86;90" );
			CHECK( writeFile( manifestPath, alteredArchitectureManifest ) );
			CHECK( !validateManifest( officialPlugin, CudaRuntimeResolver::transcribeCppBuildSpec() ) );
			std::string alteredOfficialManifest = officialReleaseManifest;
			const std::string pinnedBundleHash = "6478edc9fba3c0be3b7c8b53a657624175b61a10acbc3680ec4507f70f855246";
			const std::size_t bundleHashOffset = alteredOfficialManifest.find( pinnedBundleHash );
			CHECK( bundleHashOffset != std::string::npos );
			if( bundleHashOffset != std::string::npos )
				alteredOfficialManifest.replace( bundleHashOffset, pinnedBundleHash.size(), std::string( 64, '0' ) );
			CHECK( writeFile( manifestPath, alteredOfficialManifest ) );
			CHECK( !validateManifest( officialPlugin, CudaRuntimeResolver::transcribeCppBuildSpec() ) );
			DeleteFileW( officialPlugin.c_str() );
			DeleteFileW( officialGgml.c_str() );
			DeleteFileW( officialGgmlBase.c_str() );
			DeleteFileW( officialGgmlCpu.c_str() );
			DeleteFileW( officialTranscribe.c_str() );
		CHECK( writeFile( manifestPath, dynamicManifest + "mode=static\n" ) );
		CHECK( !validateManifest( dynamicPlugin, CudaRuntimeResolver::classicWhisperBuildSpec() ) );
		CHECK( !CudaRuntimeResolver::parseMinimumRuntimeVersion( "12.3", minimumRuntime ) );
		CHECK( CudaRuntimeResolver::parseMinimumRuntimeVersion( "12.9", minimumRuntime ) );
		// If this Windows account permits unprivileged file symlinks, prove that
		// neither the executable nor its manifest may be authenticated through a
		// reparse-point indirection. The test remains portable when symlink policy
		// is disabled by the host.
		const std::wstring manifestTarget = appDirectory + L"\\cuda-manifest-target.txt";
		CHECK( writeFile( manifestTarget, dynamicManifest ) );
		DeleteFileW( manifestPath.c_str() );
		if( CreateSymbolicLinkW( manifestPath.c_str(), manifestTarget.c_str(), 0x2 ) )
		{
			CHECK( !validateManifest( L"", CudaRuntimeResolver::classicWhisperBuildSpec() ) );
			CHECK( reason.find( L"reparse point" ) != std::wstring::npos );
			DeleteFileW( manifestPath.c_str() );
		}
		DeleteFileW( manifestTarget.c_str() );
		const std::wstring executableTarget = appDirectory + L"\\whisper-cli-target.exe";
		CHECK( MoveFileW( manifestExe.c_str(), executableTarget.c_str() ) != FALSE );
		if( CreateSymbolicLinkW( manifestExe.c_str(), executableTarget.c_str(), 0x2 ) )
		{
			CHECK( writeFile( manifestPath, dynamicManifest ) );
			CHECK( !validateManifest( L"", CudaRuntimeResolver::classicWhisperBuildSpec() ) );
			CHECK( reason.find( L"executable" ) != std::wstring::npos );
			DeleteFileW( manifestExe.c_str() );
		}
		CHECK( MoveFileW( executableTarget.c_str(), manifestExe.c_str() ) != FALSE );
		DeleteFileW( manifestPath.c_str() );
		DeleteFileW( manifestExe.c_str() );
		RemoveDirectoryW( appDirectory.c_str() );

		DeleteFileW( ( runtimeRoot + L"\\cudart64_12.dll" ).c_str() );
		RemoveDirectoryW( runtimeRoot.c_str() );
		RemoveDirectoryW( toolkitBin.c_str() );
		RemoveDirectoryW( toolkitRoot.c_str() );
		RemoveDirectoryW( recursiveRoot.c_str() );
	}

	void testCudaLargePeMemoryMapping( const TempDirectory& temp )
	{
		using namespace WhisperDesktop;
		const std::wstring path = temp.file( L"cuda-large-pe-fixture.dll" );
		HANDLE file = CreateFileW( path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
			CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY, nullptr );
		CHECK( file != INVALID_HANDLE_VALUE );
		DWORD returned = 0;
		CHECK( DeviceIoControl( file, FSCTL_SET_SPARSE, nullptr, 0, nullptr, 0, &returned, nullptr ) != FALSE );
		constexpr std::uint64_t largeSize = 600ULL * 1024ULL * 1024ULL;
			LARGE_INTEGER end{}; end.QuadPart = static_cast<LONGLONG>( largeSize );
		CHECK( SetFilePointerEx( file, end, nullptr, FILE_BEGIN ) != FALSE );
		CHECK( SetEndOfFile( file ) != FALSE );
		std::vector<unsigned char> headers( 0x600, 0 );
		IMAGE_DOS_HEADER dos{}; dos.e_magic = IMAGE_DOS_SIGNATURE; dos.e_lfanew = 0x80;
		std::memcpy( headers.data(), &dos, sizeof( dos ) );
		const DWORD signature = IMAGE_NT_SIGNATURE;
		std::memcpy( headers.data() + 0x80, &signature, sizeof( signature ) );
		IMAGE_FILE_HEADER fileHeader{};
		fileHeader.Machine = IMAGE_FILE_MACHINE_AMD64;
		fileHeader.NumberOfSections = 1;
		fileHeader.SizeOfOptionalHeader = sizeof( IMAGE_OPTIONAL_HEADER64 );
		std::memcpy( headers.data() + 0x84, &fileHeader, sizeof( fileHeader ) );
		IMAGE_OPTIONAL_HEADER64 optional{};
		optional.Magic = IMAGE_NT_OPTIONAL_HDR64_MAGIC;
		optional.SizeOfImage = 0x2000;
		optional.SizeOfHeaders = 0x400;
		optional.NumberOfRvaAndSizes = IMAGE_NUMBEROF_DIRECTORY_ENTRIES;
		const std::size_t optionalOffset = 0x84 + sizeof( fileHeader );
		std::memcpy( headers.data() + optionalOffset, &optional, sizeof( optional ) );
		IMAGE_SECTION_HEADER section{};
		std::memcpy( section.Name, ".text", 5 );
		section.Misc.VirtualSize = 0x200;
		section.VirtualAddress = 0x1000;
		section.SizeOfRawData = 0x200;
		section.PointerToRawData = 0x400;
		const std::size_t sectionOffset = optionalOffset + sizeof( optional );
		std::memcpy( headers.data() + sectionOffset, &section, sizeof( section ) );
		LARGE_INTEGER zero{};
		CHECK( SetFilePointerEx( file, zero, nullptr, FILE_BEGIN ) != FALSE );
		DWORD written = 0;
		CHECK( WriteFile( file, headers.data(), static_cast<DWORD>( headers.size() ), &written, nullptr ) != FALSE );
		CHECK( written == headers.size() );
		CloseHandle( file );
		CudaRuntimeResolver::PeImage image;
		std::wstring reason;
		CHECK( CudaRuntimeResolver::inspectPe( path, image, reason ) );
		CHECK( image.length == largeSize );
		CHECK( image.machine == IMAGE_FILE_MACHINE_AMD64 );
		CHECK( image.bytes != nullptr ); // no 600 MB std::vector allocation is made
		image.reset();
		DeleteFileW( path.c_str() );
	}

		void testCudaPeImportStringSectionBoundary( const TempDirectory& temp )
		{
			using namespace WhisperDesktop;
			const auto writeFixture = []( const std::wstring& path, bool crossSection ) -> bool
			{
				HANDLE file = CreateFileW( path.c_str(), GENERIC_WRITE, 0, nullptr,
					CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY, nullptr );
				if( file == INVALID_HANDLE_VALUE ) return false;
				std::vector<unsigned char> headers( 0x400, 0 );
				IMAGE_DOS_HEADER dos{}; dos.e_magic = IMAGE_DOS_SIGNATURE; dos.e_lfanew = 0x80;
				std::memcpy( headers.data(), &dos, sizeof( dos ) );
				const DWORD signature = IMAGE_NT_SIGNATURE;
				std::memcpy( headers.data() + 0x80, &signature, sizeof( signature ) );
				IMAGE_FILE_HEADER fileHeader{};
				fileHeader.Machine = IMAGE_FILE_MACHINE_AMD64;
				fileHeader.NumberOfSections = 1;
				fileHeader.SizeOfOptionalHeader = sizeof( IMAGE_OPTIONAL_HEADER64 );
				fileHeader.Characteristics = IMAGE_FILE_EXECUTABLE_IMAGE | IMAGE_FILE_DLL;
				std::memcpy( headers.data() + 0x84, &fileHeader, sizeof( fileHeader ) );
				IMAGE_OPTIONAL_HEADER64 optional{};
				optional.Magic = IMAGE_NT_OPTIONAL_HDR64_MAGIC;
				optional.ImageBase = 0x140000000ULL;
				optional.SectionAlignment = 0x1000;
				optional.FileAlignment = 0x200;
				optional.SizeOfImage = 0x2000;
				optional.SizeOfHeaders = 0x400;
				optional.NumberOfRvaAndSizes = IMAGE_NUMBEROF_DIRECTORY_ENTRIES;
				optional.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress = 0x1000;
				optional.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].Size =
					2 * sizeof( IMAGE_IMPORT_DESCRIPTOR );
				const std::size_t optionalOffset = 0x84 + sizeof( fileHeader );
				std::memcpy( headers.data() + optionalOffset, &optional, sizeof( optional ) );
				IMAGE_SECTION_HEADER section{};
				std::memcpy( section.Name, ".rdata", 6 );
				section.Misc.VirtualSize = 0x200;
				section.VirtualAddress = 0x1000;
				section.SizeOfRawData = 0x200;
				section.PointerToRawData = 0x400;
				section.Characteristics = IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ;
				const std::size_t sectionOffset = optionalOffset + sizeof( optional );
				std::memcpy( headers.data() + sectionOffset, &section, sizeof( section ) );

				std::vector<unsigned char> sectionBytes( 0x210, 0 ); // last 16 bytes are an overlay
				IMAGE_IMPORT_DESCRIPTOR descriptor{};
				descriptor.Name = crossSection ? 0x11fe : 0x1040;
				std::memcpy( sectionBytes.data(), &descriptor, sizeof( descriptor ) );
				// The second descriptor is the required all-zero terminator.
				if( crossSection )
				{
					sectionBytes[0x1fe] = 'X';
					sectionBytes[0x1ff] = 'Y';
					sectionBytes[0x200] = 0; // NUL is outside the section's 0x200 raw bytes.
				}
				else
				{
					constexpr char importName[] = "cudart64_12.dll";
					std::memcpy( sectionBytes.data() + 0x40, importName, sizeof( importName ) );
				}

				DWORD written = 0;
				const BOOL headersWritten = WriteFile( file, headers.data(),
					static_cast<DWORD>( headers.size() ), &written, nullptr );
				const bool headersOk = headersWritten != FALSE && written == headers.size();
				written = 0;
				const BOOL sectionWritten = WriteFile( file, sectionBytes.data(),
					static_cast<DWORD>( sectionBytes.size() ), &written, nullptr );
				const bool sectionOk = sectionWritten != FALSE && written == sectionBytes.size();
				CloseHandle( file );
				return headersOk && sectionOk;
			};

			const std::wstring validPath = temp.file( L"cuda-import-name-valid.dll" );
			const std::wstring crossSectionPath = temp.file( L"cuda-import-name-cross-section.dll" );
			CHECK( writeFixture( validPath, false ) );
			CHECK( writeFixture( crossSectionPath, true ) );

			CudaRuntimeResolver::PeImage validImage;
			std::wstring reason;
			CHECK( CudaRuntimeResolver::inspectPe( validPath, validImage, reason ) );
			CHECK( validImage.imports.size() == 1 && validImage.imports[0] == L"cudart64_12.dll" );
			validImage.reset();

			CudaRuntimeResolver::PeImage malformedImage;
			reason.clear();
			CHECK( !CudaRuntimeResolver::inspectPe( crossSectionPath, malformedImage, reason ) );
			malformedImage.reset();
		}

	void testCudaJournalIdentity()
	{
		using namespace WhisperDesktop;
		Journal::Record base;
		base.jobId = 1;
		base.input.path = "C:/Audio/source.wav";
		base.input.sizeBytes = 1024;
		base.input.lastWriteTicks = 77;
		base.model.path = "C:/Models/medium.bin";
		base.model.sizeBytes = 2048;
		base.model.lastWriteTicks = 88;
		base.outputPath = "C:/Audio/source.srt";
		base.language = "en";
		base.profile = "format=ggml-bin;backend=cuda;backend-fingerprint=abc;device=0;threads=4";
		base.chunks.push_back( { { 0, 100, 0, 100 }, false, {}, {} } );
		base.engine = EngineKind::WhisperCppCuda;
		const auto classicCudaKey = JobWorkspace::stableKey( base );
		base.engine = EngineKind::WhisperCppVulkan;
		CHECK( JobWorkspace::stableKey( base ) != classicCudaKey );
		base.engine = EngineKind::WhisperCppCuda;
		base.profile += ";device=1";
		CHECK( JobWorkspace::stableKey( base ) != classicCudaKey );
		base.profile = "format=gguf;backend=cuda;backend-fingerprint=abc;device=0;threads=4";
		base.engine = EngineKind::TranscribeCppCuda;
		const auto ggufCudaKey = JobWorkspace::stableKey( base );
		base.engine = EngineKind::TranscribeCppVulkan;
		CHECK( JobWorkspace::stableKey( base ) != ggufCudaKey );
	}

	void testCudaCompanionManifestAuthentication( const TempDirectory& temp )
	{
		using namespace WhisperDesktop;
		const std::wstring root = temp.file( L"cuda-auth-package" );
		const std::wstring cudaDirectory = root + L"\\cuda";
		CHECK( CreateDirectoryW( root.c_str(), nullptr ) != FALSE );
		CHECK( CreateDirectoryW( cudaDirectory.c_str(), nullptr ) != FALSE );
		const std::wstring executable = cudaDirectory + L"\\whisper-cli.exe";
		const std::wstring sidecar = cudaDirectory + L"\\cuda-backend.manifest";
		const std::wstring outer = root + L"\\engines.manifest";
		CHECK( writeFile( executable, "pinned cuda executable" ) );
		CHECK( writeFile( sidecar, "engine=whisper.cpp\nmode=static\n" ) );
		std::string exeHash, sidecarHash;
		CHECK( SUCCEEDED( WindowsFileHash::sha256File( executable, exeHash ) ) );
		CHECK( SUCCEEDED( WindowsFileHash::sha256File( sidecar, sidecarHash ) ) );
		const std::string manifest = "WHEM\t1\n" +
			std::string( "cuda/cuda-backend.manifest\t" ) + sidecarHash + "\n" +
			"cuda/whisper-cli.exe\t" + exeHash + "\n";
		CHECK( writeFile( outer, manifest ) );
		std::wstring reason;
		CHECK( WindowsEngineManifest::verifyOptionalEngine( root, executable,
			"cuda/whisper-cli.exe", reason ) );
		CHECK( writeFile( sidecar, "engine=whisper.cpp\nmode=dynamic\n" ) );
		CHECK( !WindowsEngineManifest::verifyOptionalEngine( root, executable,
			"cuda/whisper-cli.exe", reason ) );
		DeleteFileW( outer.c_str() );
		CHECK( !WindowsEngineManifest::verifyOptionalEngine( root, executable,
			"cuda/whisper-cli.exe", reason ) );
		DeleteFileW( sidecar.c_str() );
		DeleteFileW( executable.c_str() );
		RemoveDirectoryW( cudaDirectory.c_str() );
		RemoveDirectoryW( root.c_str() );
	}

	void testTranscribeCudaProcessAndDeviceRegistry()
	{
		using namespace WhisperDesktop;
			std::wstring combinedNotes;
			TranscribeCudaExecutionHost::appendNote( combinedNotes, L"device registry" );
			TranscribeCudaExecutionHost::appendNote( combinedNotes, L"audio preparation" );
			CHECK( combinedNotes == L"device registry\naudio preparation" );
			CHECK( TranscribeCudaEngine::validUuid( "GPU-1234567890abcdef1234567890abcdef" ) );
			CHECK( TranscribeCudaEngine::validUuid( "1234567890abcdef1234567890abcdef" ) );
			CHECK( !TranscribeCudaEngine::validUuid( "GPU-abc" ) );
			CHECK( !TranscribeCudaEngine::validUuid( "GPU-1234567890abcdef1234567890abcg" ) );
		std::atomic<bool> cancelled{ false };
		TranscribeCudaEngine::Services services;
		services.runProcess = []( const std::wstring& command, const std::wstring& directory,
			const std::wstring& dllPath, const CancellationToken& token, std::uint32_t& exitCode,
			const TranscribeCudaEngine::LineHandler& stdoutLine,
			const TranscribeCudaEngine::LineHandler& stderrLine )
		{
			CHECK( command.find( L"--list-devices" ) != std::wstring::npos );
			CHECK( directory == L"C:\\App" && dllPath == L"C:\\Stage" && !token.requested() );
			CHECK( stdoutLine( "2 compute device(s):" ) );
			CHECK( stdoutLine( "  [0] CPU" ) );
			CHECK( stdoutLine( "      name=CPU kind=cpu type=cpu id=(none) uuid=(none)" ) );
			CHECK( stdoutLine( "  [1] NVIDIA GeForce RTX 3050 Ti Laptop GPU" ) );
			CHECK( stdoutLine( "      name=CUDA0 kind=cuda type=gpu id=0 uuid=GPU-1234567890abcdef1234567890abcdef" ) );
			CHECK( stderrLine( "transcribe-cli: CUDA registry probe complete" ) );
			exitCode = 0;
			return static_cast<std::int32_t>( S_OK );
		};
		int running = 0;
		services.onRunning = [&] { ++running; };
		std::vector<TranscribeCudaEngine::Device> devices;
		std::string deviceDiagnostics;
		CHECK( SUCCEEDED( TranscribeCudaEngine::listCudaDevices( L"C:\\App\\transcribe-cli.exe",
			L"C:\\App", L"C:\\Stage", CancellationToken( cancelled ), services, devices, &deviceDiagnostics ) ) );
		CHECK( devices.size() == 1 );
		CHECK( deviceDiagnostics.find( "CUDA registry probe complete" ) != std::string::npos );
		if( devices.size() == 1 )
		{
			CHECK( devices[0].index == 1 );
			CHECK( devices[0].name == "CUDA0" );
			CHECK( devices[0].uuid == "GPU-1234567890abcdef1234567890abcdef" );
		}
		// The UI's CUDA ordinal 0 must map to transcribe.cpp's global registry
		// index 1 because CPU occupies registry index 0.
		CudaRuntimeResolver::Device driverDevice;
		driverDevice.index = 0;
		driverDevice.name = L"NVIDIA GeForce RTX 3050 Ti Laptop GPU";
		driverDevice.computeMajor = 8;
		driverDevice.computeMinor = 6;
		driverDevice.uuid = "1234567890abcdef1234567890abcdef";
		driverDevice.pciBusId = "00000000:01:00.0";
		std::vector<CudaRuntimeResolver::Device> driverDevices{ driverDevice };
		std::vector<std::pair<int, int>> supportedArchitectures{ { 8, 6 } };
		TranscribeCudaExecutionHost::DeviceSelection selectedDevice;
		CHECK( TranscribeCudaExecutionHost::selectCudaDevice( devices, driverDevices,
			supportedArchitectures, 0, selectedDevice ) );
		CHECK( selectedDevice.cudaOrdinal == 0 && selectedDevice.registryIndex == 1 );
		CHECK( TranscribeCudaExecutionHost::selectCudaDevice( devices, driverDevices,
			supportedArchitectures, UINT32_MAX, selectedDevice ) );
		CHECK( selectedDevice.cudaOrdinal == 0 && selectedDevice.registryIndex == 1 );
		CHECK( !TranscribeCudaExecutionHost::selectCudaDevice( devices, driverDevices,
			supportedArchitectures, 1, selectedDevice ) );

		TranscribeCudaEngine::Request request;
		request.options.executable = L"C:\\App\\transcribe-cli.exe";
		request.options.model = L"C:\\Models\\whisper.gguf";
		request.options.batchList = L"C:\\Temp\\batch.txt";
		request.options.device = 1;
		request.workingDirectory = L"C:\\Temp";
		request.dllSearchPath = L"C:\\Stage";
		request.expectedFile = "input.wav";
		request.allowEmptySegments = true;
		double progress = 0;
		services.runProcess = [&]( const std::wstring& command, const std::wstring&, const std::wstring&,
			const CancellationToken&, std::uint32_t& exitCode,
			const TranscribeCudaEngine::LineHandler& stdoutLine,
			const TranscribeCudaEngine::LineHandler& stderrLine )
		{
			CHECK( command.find( L"--backend cuda" ) != std::wstring::npos );
			CHECK( command.find( L"--device 1" ) != std::wstring::npos );
			CHECK( command.find( L" -q " ) != std::wstring::npos );
			CHECK( stdoutLine( R"({"type":"batch_header","load_ms":12.0})" ) );
			CHECK( stderrLine( "transcribe-cli: CUDA backend ready" ) );
			CHECK( stdoutLine( R"({"file":"input.wav","text":"CUDA result","segments":[{"t0_ms":120,"t1_ms":860,"text":" CUDA result"}]})" ) );
			exitCode = 0;
			return static_cast<std::int32_t>( S_OK );
		};
		services.onRunning = [&] { ++running; };
		services.onProgress = [&]( double value ) { progress = value; };
		const auto result = TranscribeCudaEngine::run( request, CancellationToken( cancelled ), services );
		CHECK( result.processCode == S_OK && result.outputCode == S_OK && result.exitCode == 0 );
		CHECK( result.cues.size() == 1 && !result.partial && result.statusMessage.empty() );
		CHECK( running == 2 && progress == 0.99 );
		CHECK( result.diagnosticTail.find( "CUDA backend ready" ) != std::string::npos );

			TranscribeCudaCli::Batch malformedUntimed;
				CHECK( malformedUntimed.parse( R"({"type":"batch_header","load_ms":12.0})" ) );
			CHECK( !malformedUntimed.parse(
				R"({"file":"input.wav","text":"untimed transcript","segments":[]})",
				"input.wav", true ) );

		services.runProcess = [&]( const std::wstring&, const std::wstring&, const std::wstring&,
			const CancellationToken&, std::uint32_t& exitCode,
			const TranscribeCudaEngine::LineHandler& stdoutLine,
			const TranscribeCudaEngine::LineHandler& )
		{
			CHECK( stdoutLine( R"({"type":"batch_header","load_ms":12.0})" ) );
			CHECK( stdoutLine( R"({"file":"input.wav","text":"partial","segments":[{"t0_ms":120,"t1_ms":860,"text":" partial"}],"error":"output repetition: decode stopped when the output began repeating itself"})" ) );
			exitCode = 0;
			return static_cast<std::int32_t>( S_OK );
		};
		const auto partial = TranscribeCudaEngine::run( request, CancellationToken( cancelled ), services );
		CHECK( partial.processCode == S_OK && partial.outputCode == S_FALSE && partial.exitCode == 0 );
		CHECK( partial.partial && partial.cues.size() == 1 );
		CHECK( partial.statusMessage.find( "output repetition:" ) == 0 );
	}

	void testEngineOutputPartialCudaPolicy()
	{
		using namespace WhisperDesktop;
		EngineOutputCoordinator::ExecutionResult execution;
			EngineOutputCoordinator::appendDiagnostic( execution, "CUDA process diagnostic" );
			EngineOutputCoordinator::appendDiagnostic( execution, {} );
			std::deque<std::string> processDiagnostics{ "CUDA process stderr 1", "CUDA process stderr 2" };
			EngineOutputCoordinator::appendDiagnostics( execution, std::move( processDiagnostics ) );
			CHECK( execution.diagnosticTail.size() == 3 && execution.diagnosticTail[0] == "CUDA process diagnostic" &&
				execution.diagnosticTail[1] == "CUDA process stderr 1" && execution.diagnosticTail[2] == "CUDA process stderr 2" );
		execution.processCode = S_OK;
		execution.outputCode = S_FALSE;
		execution.exitCode = 0;
		execution.skipReason = L"transcribe.cpp returned a partial CUDA transcript: output repetition";
		execution.cues.push_back( { 1000000, 2000000, "partial" } );
		EngineOutputCoordinator::Request request;
		request.format = EngineOutputCoordinator::OutputFormat::SubRip;
		request.verifyAudio = false;
		EngineOutputCoordinator::Services services;
		services.hasRepeatingSubtitles = []( const std::vector<TranscriptModel::Cue>& ) { return false; };
		int writes = 0;
		services.writeTranscript = [&]( const std::vector<TranscriptModel::Cue>&, EngineOutputCoordinator::OutputFormat )
			{ ++writes; return static_cast<HRESULT>( S_OK ); };
		EngineOutputCoordinator::Result cudaResult;
		CHECK( EngineOutputCoordinator::run( execution, request, services, cudaResult,
			EngineOutputCoordinator::Backend::Cuda ) == S_FALSE );
		CHECK( cudaResult.disposition == EngineOutputCoordinator::Disposition::UseBuiltin );
		CHECK( cudaResult.skipReason.find( L"partial CUDA transcript" ) != std::wstring::npos );
		CHECK( writes == 0 );

		EngineOutputCoordinator::Result vulkanResult;
		CHECK( EngineOutputCoordinator::run( execution, request, services, vulkanResult,
			EngineOutputCoordinator::Backend::Vulkan ) == S_OK );
		CHECK( vulkanResult.disposition == EngineOutputCoordinator::Disposition::Written );
		CHECK( writes == 1 );

			// A built-in-only output format must not hide an external engine failure.
			EngineOutputCoordinator::Request wordRequest = request;
			wordRequest.format = EngineOutputCoordinator::OutputFormat::SubRipWords;
			EngineOutputCoordinator::ExecutionResult failedProcess = execution;
			failedProcess.outputCode = S_OK;
			failedProcess.processCode = E_ACCESSDENIED;
			EngineOutputCoordinator::Result failedWordResult;
			CHECK( EngineOutputCoordinator::run( failedProcess, wordRequest, services, failedWordResult,
				EngineOutputCoordinator::Backend::Cuda ) == E_ACCESSDENIED );
			CHECK( failedWordResult.disposition == EngineOutputCoordinator::Disposition::Failed );
			EngineOutputCoordinator::ExecutionResult stoppedWordExecution = execution;
			stoppedWordExecution.stopped = true;
			stoppedWordExecution.processCode = E_ACCESSDENIED;
			EngineOutputCoordinator::Result stoppedWordResult;
			CHECK( EngineOutputCoordinator::run( stoppedWordExecution, wordRequest, services, stoppedWordResult,
				EngineOutputCoordinator::Backend::Cuda ) == S_OK );
			CHECK( stoppedWordResult.disposition == EngineOutputCoordinator::Disposition::Cancelled );
			EngineOutputCoordinator::Services cancelledWordServices = services;
			cancelledWordServices.cancellationRequested = [] { return true; };
			EngineOutputCoordinator::ExecutionResult callbackCancelledWord = execution;
			callbackCancelledWord.processCode = E_ACCESSDENIED;
			EngineOutputCoordinator::Result callbackCancelledWordResult;
			CHECK( EngineOutputCoordinator::run( callbackCancelledWord, wordRequest, cancelledWordServices,
				callbackCancelledWordResult, EngineOutputCoordinator::Backend::Cuda ) == S_OK );
			CHECK( callbackCancelledWordResult.disposition == EngineOutputCoordinator::Disposition::Cancelled );
			EngineOutputCoordinator::ExecutionResult falseWordProcess = execution;
			falseWordProcess.outputCode = S_OK;
			falseWordProcess.processCode = S_FALSE;
			EngineOutputCoordinator::Result falseWordResult;
			CHECK( EngineOutputCoordinator::run( falseWordProcess, wordRequest, services, falseWordResult,
				EngineOutputCoordinator::Backend::Cuda ) == E_ABORT );
			CHECK( falseWordResult.disposition == EngineOutputCoordinator::Disposition::Failed );
			EngineOutputCoordinator::ExecutionResult nonzeroWordExit = execution;
			nonzeroWordExit.outputCode = S_OK;
			nonzeroWordExit.exitCode = 7;
			EngineOutputCoordinator::Result nonzeroWordResult;
			CHECK( EngineOutputCoordinator::run( nonzeroWordExit, wordRequest, services, nonzeroWordResult,
				EngineOutputCoordinator::Backend::Cuda ) == E_FAIL );
			CHECK( nonzeroWordResult.disposition == EngineOutputCoordinator::Disposition::Failed );
			EngineOutputCoordinator::ExecutionResult failedChunk = execution;
			failedChunk.outputCode = S_OK;
			failedChunk.chunkedInput = true;
			failedChunk.chunkCode = E_ACCESSDENIED;
			EngineOutputCoordinator::Result failedChunkResult;
			CHECK( EngineOutputCoordinator::run( failedChunk, wordRequest, services, failedChunkResult,
				EngineOutputCoordinator::Backend::Cuda ) == E_ACCESSDENIED );
			CHECK( failedChunkResult.disposition == EngineOutputCoordinator::Disposition::Failed );
			EngineOutputCoordinator::ExecutionResult failedRead = execution;
			failedRead.outputCode = E_ACCESSDENIED;
			EngineOutputCoordinator::Result failedReadResult;
			CHECK( EngineOutputCoordinator::run( failedRead, wordRequest, services, failedReadResult,
				EngineOutputCoordinator::Backend::Cuda ) == E_ACCESSDENIED );
			CHECK( failedReadResult.disposition == EngineOutputCoordinator::Disposition::Failed );
			EngineOutputCoordinator::ExecutionResult validWordExecution = execution;
			validWordExecution.outputCode = S_OK;
			EngineOutputCoordinator::Result validWordResult;
			CHECK( EngineOutputCoordinator::run( validWordExecution, wordRequest, services, validWordResult,
				EngineOutputCoordinator::Backend::Cuda ) == S_FALSE );
			CHECK( validWordResult.disposition == EngineOutputCoordinator::Disposition::UseBuiltin );
	}

	void testVulkanChunkRunnerLifecycle( const TempDirectory& temp )
	{
		using namespace WhisperDesktop;
		const std::wstring sourcePath = temp.file( L"runner-source.wav" );
		const std::wstring modelPath = temp.file( L"runner-model.bin" );
		const std::wstring outputPath = temp.file( L"runner-output.srt" );
		const std::uint32_t seconds = 100;
		const std::uint32_t dataBytes = seconds * 16000u * 2u;
		const auto header = VulkanCli::wavHeader( dataBytes );
		HANDLE wav = CreateFileW( sourcePath.c_str(), GENERIC_WRITE, 0, nullptr,
			CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr );
		CHECK( wav != INVALID_HANDLE_VALUE );
		if( wav != INVALID_HANDLE_VALUE )
		{
			DWORD written = 0;
			CHECK( WriteFile( wav, header.data(), static_cast<DWORD>( header.size() ), &written, nullptr ) != FALSE );
			CHECK( written == header.size() );
			std::vector<unsigned char> silence( 1u << 20, 0 );
			std::uint32_t remaining = dataBytes;
			while( remaining != 0 )
			{
				const DWORD amount = static_cast<DWORD>( std::min<std::uint32_t>(
					remaining, static_cast<std::uint32_t>( silence.size() ) ) );
				written = 0;
				CHECK( WriteFile( wav, silence.data(), amount, &written, nullptr ) != FALSE );
				CHECK( written == amount );
				if( written != amount ) break;
				remaining -= written;
			}
			CHECK( FlushFileBuffers( wav ) != FALSE );
			CloseHandle( wav );
		}
		CHECK( writeFile( modelPath, "mock model fingerprint" ) );
		CHECK( writeFile( outputPath, "previous transcript" ) );

		wchar_t executableBuffer[32768]{};
		const DWORD executableLength = GetModuleFileNameW( nullptr, executableBuffer, 32768 );
		CHECK( executableLength > 0 && executableLength < 32768 );
		if( executableLength == 0 || executableLength >= 32768 )
			return;
		const std::wstring executable( executableBuffer, executableLength );

		VulkanChunkRunner::Request request;
		request.wavPath = sourcePath;
		request.sourcePath = sourcePath;
		request.modelPath = modelPath;
		request.finalOutputPath = outputPath;
		request.executablePath = executable;
		request.workingDirectory = temp.path + L"\\";
		request.jobId = 3001;
		request.maximumChunkTicks = 60 * Chunking::ticksPerSecond;
		request.overlapTicks = 10 * Chunking::ticksPerSecond;
		request.baseOptions.executable = executable;
		request.baseOptions.model = L"mock-model.bin";
		request.baseOptions.language = "en";

		auto toAscii = []( const std::wstring& value )
		{
			std::string converted;
			converted.reserve( value.size() );
			for( const wchar_t character : value )
				converted.push_back( static_cast<char>( character ) );
			return converted;
		};
		std::map<std::string, unsigned> processCounts;
		std::string chunkOneMode = "valid";
		auto mockProcess = [&]( const std::wstring&, const std::wstring& directory,
			const VulkanCli::Options& invocation, bool gguf,
			const std::atomic<bool>& cancel, DWORD& exitCode, auto&& onLine ) -> HRESULT
		{
			CHECK( !gguf );
			CHECK( !cancel.load( std::memory_order_acquire ) );
			const std::string stem = toAscii( invocation.outputPrefix );
			++processCounts[ stem ];
			const std::string content = stem == "chunk-0000" ?
				"1\n00:00:10,000 --> 00:00:12,000\nfirst chunk\n\n" :
				( chunkOneMode == "invalid" ? "not a valid SRT result\n" :
					"1\n00:00:10,000 --> 00:00:12,000\nsecond chunk\n\n" );
			CHECK( writeFile( directory + invocation.outputPrefix + L".srt", content ) );
			exitCode = stem == "chunk-0001" && chunkOneMode == "nonzero" ? 7u : 0u;
			CHECK( onLine( "mock-process-finished" ) );
			if( stem == "chunk-0001" && chunkOneMode == "launch-failure" ) return E_ACCESSDENIED;
			if( stem == "chunk-0001" && chunkOneMode == "abort" ) return S_FALSE;
			return S_OK;
		};
		auto clearChunkFiles = [&]
		{
			for( const wchar_t* stem : { L"chunk-0000", L"chunk-0001" } )
			{
				DeleteFileW( ( request.workingDirectory + stem + L".wav" ).c_str() );
				DeleteFileW( ( request.workingDirectory + stem + L".list" ).c_str() );
			}
		};

		std::atomic<bool> cancel{ false };
		HANDLE lease = INVALID_HANDLE_VALUE;
		std::wstring workspace;
		std::vector<VulkanCli::Cue> merged;
		std::wstring notes, skipReason;
		bool stopped = false;
		HRESULT hr = VulkanChunkRunner::run( request, cancel, lease, workspace, merged,
			notes, skipReason, stopped, mockProcess, []( WPARAM ) {},
			[&]( double value ) { if( value > 0.5 ) cancel.store( true, std::memory_order_release ); } );
		CHECK( hr == S_OK && stopped );
		CHECK( processCounts["chunk-0000"] == 1 && processCounts["chunk-0001"] == 0 );
		std::string outputData;
		CHECK( readFile( outputPath, outputData ) && outputData == "previous transcript" );
		const std::wstring savedWorkspace = workspace;
		JobWorkspace::releaseLease( lease );
		clearChunkFiles();

		request.jobId = 3002;
		cancel.store( false, std::memory_order_release );
		chunkOneMode = "nonzero";
		notes.clear(); skipReason.clear(); stopped = false;
		hr = VulkanChunkRunner::run( request, cancel, lease, workspace, merged,
			notes, skipReason, stopped, mockProcess, []( WPARAM ) {}, []( double ) {} );
		CHECK( hr == E_FAIL && !stopped && !skipReason.empty() );
		CHECK( processCounts["chunk-0000"] == 1 && processCounts["chunk-0001"] == 1 );
		CHECK( readFile( outputPath, outputData ) && outputData == "previous transcript" );
		JobWorkspace::releaseLease( lease );
		clearChunkFiles();

		request.jobId = 3003;
		chunkOneMode = "invalid";
		notes.clear(); skipReason.clear(); stopped = false;
		hr = VulkanChunkRunner::run( request, cancel, lease, workspace, merged,
			notes, skipReason, stopped, mockProcess, []( WPARAM ) {}, []( double ) {} );
		CHECK( hr == HRESULT_FROM_WIN32( ERROR_INVALID_DATA ) && !stopped && !skipReason.empty() );
		CHECK( processCounts["chunk-0000"] == 1 && processCounts["chunk-0001"] == 2 );
		CHECK( readFile( outputPath, outputData ) && outputData == "previous transcript" );
		JobWorkspace::releaseLease( lease );
		clearChunkFiles();

		request.jobId = 3004;
		chunkOneMode = "launch-failure";
		notes.clear(); skipReason.clear(); stopped = false;
		hr = VulkanChunkRunner::run( request, cancel, lease, workspace, merged,
			notes, skipReason, stopped, mockProcess, []( WPARAM ) {}, []( double ) {} );
		CHECK( hr == E_ACCESSDENIED && !stopped && !skipReason.empty() );
		JobWorkspace::releaseLease( lease );
		clearChunkFiles();

		request.jobId = 3005;
		chunkOneMode = "abort";
		notes.clear(); skipReason.clear(); stopped = false;
		hr = VulkanChunkRunner::run( request, cancel, lease, workspace, merged,
			notes, skipReason, stopped, mockProcess, []( WPARAM ) {}, []( double ) {} );
		CHECK( hr == E_ABORT && !stopped && !skipReason.empty() );
		JobWorkspace::releaseLease( lease );
		clearChunkFiles();

		request.jobId = 3006;
		chunkOneMode = "valid";
		notes.clear(); skipReason.clear(); stopped = false;
		hr = VulkanChunkRunner::run( request, cancel, lease, workspace, merged,
			notes, skipReason, stopped, mockProcess, []( WPARAM ) {}, []( double ) {} );
		CHECK( hr == S_OK && !stopped && skipReason.empty() );
		CHECK( workspace == savedWorkspace );
		CHECK( merged.size() == 2 );
		if( merged.size() == 2 )
		{
			CHECK( merged[0].begin == 10 * Chunking::ticksPerSecond );
			CHECK( merged[1].begin == 60 * Chunking::ticksPerSecond );
		}
		CHECK( processCounts["chunk-0000"] == 1 && processCounts["chunk-0001"] == 5 );
		CHECK( readFile( outputPath, outputData ) && outputData == "previous transcript" );

		OutputTransaction transaction;
		CHECK( SUCCEEDED( transaction.begin( outputPath ) ) );
		const std::string published =
			"1\n00:00:10,000 --> 00:00:12,000\nfirst chunk\n\n"
			"2\n00:01:00,000 --> 00:01:02,000\nsecond chunk\n";
		CHECK( SUCCEEDED( transaction.file().Write(
			published.data(), static_cast<DWORD>( published.size() ) ) ) );
		CHECK( SUCCEEDED( transaction.publishTranscript( true ) ) );
		CHECK( readFile( outputPath, outputData ) && outputData == published );

		JobWorkspace::releaseLease( lease );
		JobWorkspace::cleanupCompletedWorkspace( workspace );
		clearChunkFiles();

		// Exercise the same orchestration using transcribe.cpp's JSONL batch protocol.
		const std::wstring ggufOutputPath = temp.file( L"runner-gguf-output.srt" );
		CHECK( writeFile( ggufOutputPath, "previous GGUF transcript" ) );
		request.gguf = true;
		request.jobId = 3007;
		request.finalOutputPath = ggufOutputPath;
		request.baseOptions.model = L"mock-model.gguf";
		std::map<std::string, unsigned> ggufProcessCounts;
		auto mockGgufProcess = [&]( const std::wstring&, const std::wstring&,
			const VulkanCli::Options& invocation, bool gguf,
			const std::atomic<bool>& cancel, DWORD& exitCode, auto&& onLine ) -> HRESULT
		{
			CHECK( gguf );
			CHECK( !cancel.load( std::memory_order_acquire ) );
			const std::string stem = toAscii( invocation.outputPrefix );
			const std::string waveName = toAscii( invocation.input );
			++ggufProcessCounts[ stem ];
			const std::string text = stem == "chunk-0000" ? "first GGUF chunk" : "second GGUF chunk";
			const std::string row = "{\"file\":\"" + waveName + "\",\"text\":\"" + text +
				"\",\"segments\":[{\"t0_ms\":10000,\"t1_ms\":12000,\"text\":\"" +
				text + "\"}]}";
			CHECK( onLine( R"({"type":"batch_header","load_ms":0.0})" ) );
			CHECK( onLine( row ) );
			exitCode = 0;
			return S_OK;
		};
		notes.clear(); skipReason.clear(); stopped = false;
		hr = VulkanChunkRunner::run( request, cancel, lease, workspace, merged,
			notes, skipReason, stopped, mockGgufProcess, []( WPARAM ) {}, []( double ) {} );
		CHECK( hr == S_OK && !stopped && skipReason.empty() );
		CHECK( ggufProcessCounts["chunk-0000"] == 1 && ggufProcessCounts["chunk-0001"] == 1 );
		CHECK( merged.size() == 2 );
		if( merged.size() == 2 )
		{
			CHECK( merged[0].begin == 10 * Chunking::ticksPerSecond );
			CHECK( merged[1].begin == 60 * Chunking::ticksPerSecond );
			CHECK( merged[0].text == "first GGUF chunk" );
			CHECK( merged[1].text == "second GGUF chunk" );
		}
		CHECK( readFile( ggufOutputPath, outputData ) && outputData == "previous GGUF transcript" );
		JobWorkspace::releaseLease( lease );
		JobWorkspace::cleanupCompletedWorkspace( workspace );
		clearChunkFiles();
	}

	void testCrispAsrEngineLocator( const TempDirectory& temp )
	{
		const std::wstring root = temp.path;
		const std::wstring preferred = root + L"\\CrispASR\\crispasr.exe";
		const std::wstring alternate = root + L"\\crispasr\\crispasr.exe";
		std::wstring resolved;
		std::vector<std::wstring> probes;

		const bool foundAlternate = WhisperDesktop::CrispAsrEngineLocator::findInDirectoryWithProbe(
			root, resolved, [&]( const std::wstring& path )
			{
				probes.push_back( path );
				return path == alternate;
			} );
		CHECK( foundAlternate );
		CHECK( resolved == alternate );
		CHECK( probes.size() == 2 );
		if( probes.size() == 2 )
		{
			CHECK( probes[0] == preferred );
			CHECK( probes[1] == alternate );
		}

		probes.clear();
		resolved.clear();
		const bool preferredWins = WhisperDesktop::CrispAsrEngineLocator::findInDirectoryWithProbe(
			root, resolved, [&]( const std::wstring& path )
			{
				probes.push_back( path );
				return path == preferred || path == alternate;
			} );
		CHECK( preferredWins );
		CHECK( resolved == preferred );
		CHECK( probes.size() == 1 );

		probes.clear();
		resolved = L"stale-path";
		const bool missing = WhisperDesktop::CrispAsrEngineLocator::findInDirectoryWithProbe(
			root, resolved, [&]( const std::wstring& path )
			{
				probes.push_back( path );
				return false;
			} );
		CHECK( !missing );
		CHECK( resolved.empty() );
		CHECK( probes.size() == 2 );

		resolved = L"stale-path";
		CHECK( !WhisperDesktop::CrispAsrEngineLocator::findInDirectoryWithProbe(
			L"", resolved, []( const std::wstring& ) { return true; } ) );
		CHECK( resolved.empty() );

		const std::wstring folder = temp.path + L"\\CrispASR";
		CHECK( CreateDirectoryW( folder.c_str(), nullptr ) != FALSE );
		const std::wstring executable = folder + L"\\crispasr.exe";
		HANDLE file = CreateFileW( executable.c_str(), GENERIC_WRITE, 0, nullptr,
			CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr );
		CHECK( file != INVALID_HANDLE_VALUE );
		if( file != INVALID_HANDLE_VALUE )
			CloseHandle( file );
		std::wstring actualPath;
		CHECK( WhisperDesktop::CrispAsrEngineLocator::findInDirectory( root, actualPath ) );
		CHECK( actualPath == preferred );
	}

	void testWindowsShortPath( const TempDirectory& temp )
	{
		std::wstring asciiPath;
		CHECK( WhisperDesktop::WindowsShortPath::toShortAnsiPath( temp.path, asciiPath ) );
		CHECK( !asciiPath.empty() );
		CHECK( WhisperDesktop::WindowsShortPath::isPrintableAsciiPath( asciiPath ) );

		const std::wstring unicodeFolder = temp.path + L"short-path-\u4f60\u597d";
		CHECK( CreateDirectoryW( unicodeFolder.c_str(), nullptr ) != FALSE );
		if( GetFileAttributesW( unicodeFolder.c_str() ) != INVALID_FILE_ATTRIBUTES )
		{
			std::wstring converted;
			const bool hasAsciiShortName =
				WhisperDesktop::WindowsShortPath::toShortAnsiPath( unicodeFolder, converted );
			if( hasAsciiShortName )
				CHECK( WhisperDesktop::WindowsShortPath::isPrintableAsciiPath( converted ) );
			else
				CHECK( converted.empty() ); // Fail closed if 8.3 names are unavailable.
			CHECK( RemoveDirectoryW( unicodeFolder.c_str() ) != FALSE );
		}

		CHECK( WhisperDesktop::WindowsShortPath::isPrintableAsciiPath( L"C:\\\\Models\\\\voice model.gguf" ) );
		CHECK( !WhisperDesktop::WindowsShortPath::isPrintableAsciiPath( L"C:\\\\Models\\\\\u4f60\u597d.gguf" ) );
	}

	void testVulkanEngineLocator( const TempDirectory& temp )
	{
		const std::wstring root = temp.path;
		const std::wstring classicDirectory = root + L"\\vulkan";
		const std::wstring ggufDirectory = root + L"\\gguf-vulkan";
		CHECK( CreateDirectoryW( classicDirectory.c_str(), nullptr ) != FALSE );
		CHECK( CreateDirectoryW( ggufDirectory.c_str(), nullptr ) != FALSE );
		auto createFile = [&]( const std::wstring& path )
		{
			HANDLE file = CreateFileW( path.c_str(), GENERIC_WRITE, 0, nullptr,
				CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr );
			CHECK( file != INVALID_HANDLE_VALUE );
			if( file == INVALID_HANDLE_VALUE ) return;
			const char contents[] = "test engine";
			DWORD written = 0;
			CHECK( WriteFile( file, contents, sizeof( contents ) - 1, &written, nullptr ) != FALSE );
			CHECK( written == sizeof( contents ) - 1 );
			CloseHandle( file );
		};
		const std::wstring classicExe = classicDirectory + L"\\whisper-cli.exe";
		const std::wstring ggufExe = ggufDirectory + L"\\transcribe-cli.exe";
		createFile( classicExe );
		createFile( ggufExe );

		std::wstring resolved, reason;
		CHECK( WhisperDesktop::WindowsVulkanEngineLocator::findInDirectory(
			root, false, resolved, reason ) );
		CHECK( resolved == classicExe && reason.empty() );
		resolved.clear();
		CHECK( WhisperDesktop::WindowsVulkanEngineLocator::findInDirectory(
			root, true, resolved, reason ) );
		CHECK( resolved == ggufExe && reason.empty() );

		// An absent optional manifest retains the existing compatibility behavior.
		const std::wstring manifest = root + L"\\engines.manifest";
		CHECK( GetFileAttributesW( manifest.c_str() ) == INVALID_FILE_ATTRIBUTES );

		// A present malformed manifest fails closed and exposes the verification reason.
		HANDLE manifestFile = CreateFileW( manifest.c_str(), GENERIC_WRITE, 0, nullptr,
			CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr );
		CHECK( manifestFile != INVALID_HANDLE_VALUE );
		if( manifestFile != INVALID_HANDLE_VALUE )
		{
			const char invalidManifest[] = "not-a-valid-engine-manifest\n";
			DWORD written = 0;
			CHECK( WriteFile( manifestFile, invalidManifest, sizeof( invalidManifest ) - 1, &written, nullptr ) != FALSE );
			CHECK( written == sizeof( invalidManifest ) - 1 );
			CloseHandle( manifestFile );
			resolved.clear();
			CHECK( !WhisperDesktop::WindowsVulkanEngineLocator::findInDirectory(
				root, false, resolved, reason ) );
			CHECK( resolved == classicExe );
			CHECK( reason == L"the engine manifest is invalid" );
			CHECK( DeleteFileW( manifest.c_str() ) != FALSE );
		}

		const std::wstring emptyRoot = root + L"\\empty-vulkan";
		CHECK( CreateDirectoryW( emptyRoot.c_str(), nullptr ) != FALSE );
		resolved.clear();
		reason.clear();
		CHECK( !WhisperDesktop::WindowsVulkanEngineLocator::findInDirectory(
			emptyRoot, false, resolved, reason ) );
		CHECK( resolved == emptyRoot + L"\\vulkan\\whisper-cli.exe" );
		CHECK( reason.empty() );
	}

	void testExternalProcessRunner( const TempDirectory& temp )
	{
		wchar_t executablePath[ 32768 ]{};
		const DWORD executableCapacity = static_cast<DWORD>(
			sizeof( executablePath ) / sizeof( executablePath[0] ) );
		const DWORD executableLength = GetModuleFileNameW(
			nullptr, executablePath, executableCapacity );
		CHECK( executableLength > 0 && executableLength < executableCapacity );
		if( executableLength == 0 || executableLength >= executableCapacity )
			return;
		const std::wstring executable( executablePath, executableLength );
		auto commandFor = [&]( const wchar_t* mode )
		{
			return L"\"" + executable + L"\" " + mode;
		};

		std::atomic<bool> cancel{ false };
		DWORD exitCode = 0xffffffffu;
		std::vector<std::string> lines;
		HRESULT hr = WhisperDesktop::ExternalProcess::runHiddenProcess(
			commandFor( L"--process-child-output" ), temp.path.c_str(), cancel, exitCode,
			[&]( const std::string& line )
			{
				lines.push_back( line );
				return true;
			} );
		CHECK( hr == S_OK );
		CHECK( exitCode == 0 );
		CHECK( lines.size() == 2 );
		if( lines.size() == 2 )
		{
			CHECK( lines[0] == "runner-line-one" );
			CHECK( lines[1] == "runner-line-two" );
		}

		lines.clear();
		exitCode = 0xffffffffu;
		hr = WhisperDesktop::ExternalProcess::runHiddenProcess(
			commandFor( L"--process-child-exit" ), temp.path.c_str(), cancel, exitCode,
			[&]( const std::string& line )
			{
				lines.push_back( line );
				return true;
			} );
		CHECK( hr == S_OK );
		CHECK( exitCode == 7 );
		CHECK( lines.size() == 1 && lines[0] == "runner-nonzero-exit" );

		bool receivedLine = false;
		exitCode = 0xffffffffu;
		hr = WhisperDesktop::ExternalProcess::runHiddenProcess(
			commandFor( L"--process-child-output" ), temp.path.c_str(), cancel, exitCode,
			[&]( const std::string& )
			{
				receivedLine = true;
				return false;
			} );
		CHECK( hr == S_FALSE );
		CHECK( receivedLine );

		cancel.store( false, std::memory_order_release );
		exitCode = 0xffffffffu;
		std::thread requestCancel( [&]
		{
			Sleep( 250 );
			cancel.store( true, std::memory_order_release );
		} );
		hr = WhisperDesktop::ExternalProcess::runHiddenProcess(
			commandFor( L"--process-child-slow" ), temp.path.c_str(), cancel, exitCode,
			[]( const std::string& ) { return true; } );
		requestCancel.join();
		CHECK( hr == S_FALSE );
		CHECK( cancel.load( std::memory_order_acquire ) );
	}

	void testTranscriptionReviewHost( const TempDirectory& temp )
	{
		using namespace WhisperDesktop;
		TranscriptionReviewHost host;
		host.beginJob( 9201 );
		const std::wstring stagingPath = temp.file( L"review-host-transcript.part" );
		host.setAuditOutputPath( stagingPath );

		std::vector<float> pcm( 16000u * 3u, 0.2f );
		AudioVerify::Report report;
		report.suspects = 1;
		report.replaced = 1;
		report.entries.resize( 1 );
		auto& entry = report.entries.front();
		entry.suspect.begin = 0;
		entry.suspect.end = 20'000'000;
		entry.verdict = AudioVerify::Verdict::Replaced;
		entry.hasAudioPair = true;
		entry.audioABegin = 0;
		entry.audioAEnd = 5'000'000;
		entry.audioBBegin = 10'000'000;
		entry.audioBEnd = 15'000'000;
		entry.reason = "the repeated span was supported by a confident decode";
		entry.before = "repeated";
		entry.after = "corrected";

		host.publishVerificationReview( report, pcm.data(), pcm.size() );
		CHECK( host.items().size() == 1 );
		CHECK( host.items()[0].kind == AudioReviewKind::RepeatedSpan );
		CHECK( host.items()[0].decision == L"Repaired" );
		CHECK( !host.items()[0].audioAPath.empty() && !host.items()[0].audioBPath.empty() );
		CHECK( GetFileAttributesW( host.items()[0].audioAPath.c_str() ) != INVALID_FILE_ATTRIBUTES );
		CHECK( GetFileAttributesW( host.items()[0].audioBPath.c_str() ) != INVALID_FILE_ATTRIBUTES );

		CHECK( host.persistAuditReport( report ) == S_OK );
		const std::wstring auditPath = stagingPath + L".audit.txt";
		CHECK( GetFileAttributesW( auditPath.c_str() ) != INVALID_FILE_ATTRIBUTES );
		{
			HANDLE file = CreateFileW( auditPath.c_str(), GENERIC_READ, FILE_SHARE_READ,
				nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr );
			CHECK( file != INVALID_HANDLE_VALUE );
			if( file != INVALID_HANDLE_VALUE )
			{
				const DWORD size = GetFileSize( file, nullptr );
				CHECK( size != INVALID_FILE_SIZE && size > 0 && size < 1024 * 1024 );
				if( size != INVALID_FILE_SIZE && size > 0 && size < 1024 * 1024 )
				{
					std::string contents( size, '\0' );
					DWORD read = 0;
					CHECK( ReadFile( file, contents.data(), size, &read, nullptr ) && read == size );
					CHECK( contents.find( "corrected" ) != std::string::npos );
				}
				CloseHandle( file );
			}
		}

		Whisper::sTimeInterval uncertain[1]{};
		uncertain[0].begin.ticks = 1'000'000;
		uncertain[0].end.ticks = 4'000'000;
		host.publishUncertainIntervals( uncertain, 1, pcm.data(), pcm.size() );
		CHECK( host.items().size() == 2 );
		CHECK( host.items()[1].kind == AudioReviewKind::UncertainInterval );
		CHECK( !host.items()[1].audioAPath.empty() );
		CHECK( GetFileAttributesW( host.items()[1].audioAPath.c_str() ) != INVALID_FILE_ATTRIBUTES );

		AudioVerify::Report notice;
		notice.audioNotChecked = true;
		notice.statusReason = "fixture source unavailable";
		host.publishVerificationReview( notice, nullptr, 0 );
		CHECK( host.items().size() == 3 );
		CHECK( host.items()[2].kind == AudioReviewKind::VerificationNotice );
		CHECK( host.persistAuditReport( notice ) == S_OK );

		AudioVerify::Report unresolvedNotice;
		unresolvedNotice.suspects = 1;
		unresolvedNotice.unresolved = true;
		unresolvedNotice.statusReason = "the suspicious span could not be resolved";
		host.publishVerificationReview( unresolvedNotice, nullptr, 0 );
		CHECK( host.items().size() == 4 && host.items()[3].kind == AudioReviewKind::VerificationNotice );
		CHECK( host.persistAuditReport( unresolvedNotice ) == S_OK );

		AudioVerify::Report tooBrokenNotice;
		tooBrokenNotice.suspects = 1;
		tooBrokenNotice.tooBroken = true;
		tooBrokenNotice.statusReason = "too many suspicious spans";
		host.publishVerificationReview( tooBrokenNotice, nullptr, 0 );
		CHECK( host.items().size() == 5 && host.items()[4].kind == AudioReviewKind::VerificationNotice );
		CHECK( host.persistAuditReport( tooBrokenNotice ) == S_OK );

		AudioVerify::Report decoderNotice;
		decoderNotice.suspects = 1;
		decoderNotice.decoderUnavailable = true;
		decoderNotice.statusReason = "the decoder is unavailable";
		host.publishVerificationReview( decoderNotice, nullptr, 0 );
		CHECK( host.items().size() == 6 && host.items()[5].kind == AudioReviewKind::VerificationNotice );
		CHECK( host.persistAuditReport( decoderNotice ) == S_OK );
			{
				HANDLE file = CreateFileW( auditPath.c_str(), GENERIC_READ, FILE_SHARE_READ,
					nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr );
				CHECK( file != INVALID_HANDLE_VALUE );
				if( file != INVALID_HANDLE_VALUE )
				{
					const DWORD size = GetFileSize( file, nullptr );
				CHECK( size != INVALID_FILE_SIZE && size > 0 && size < 1024 * 1024 );
				if( size != INVALID_FILE_SIZE && size > 0 && size < 1024 * 1024 )
				{
					std::string contents( size, '\0' );
					DWORD read = 0;
					CHECK( ReadFile( file, contents.data(), size, &read, nullptr ) && read == size );
					CHECK( contents.find( "corrected" ) != std::string::npos );
					CHECK( contents.find( "fixture source unavailable" ) != std::string::npos );
					CHECK( contents.find( "the suspicious span could not be resolved" ) != std::string::npos );
					CHECK( contents.find( "too many suspicious spans" ) != std::string::npos );
					CHECK( contents.find( "the decoder is unavailable" ) != std::string::npos );
				}
					CloseHandle( file );
				}
			}

		const std::wstring folder = host.folder();
		const std::wstring clipA = host.items()[0].audioAPath;
		host.clear();
		CHECK( host.items().empty() && host.folder().empty() );
		CHECK( GetFileAttributesW( folder.c_str() ) == INVALID_FILE_ATTRIBUTES );
		CHECK( GetFileAttributesW( clipA.c_str() ) == INVALID_FILE_ATTRIBUTES );
		CHECK( host.persistAuditReport( report ) == S_FALSE );
	}

	void testVulkanOutputReviewCoordinator()
	{
		using namespace WhisperDesktop;
		struct ReviewSink final : ITranscriptionReviewServices
		{
			int published = 0;
			int persisted = 0;
			bool hadPcm = false;
			std::size_t sampleCount = 0;
			float firstSample = 0.0f;
			AudioVerify::Report lastReport;
			HRESULT persistResult = S_OK;
			void publishVerificationReview( const AudioVerify::Report& report,
				const float* pcm, std::size_t count ) noexcept override
			{
				++published;
				hadPcm = pcm != nullptr;
				sampleCount = count;
				firstSample = pcm != nullptr && count != 0 ? pcm[0] : 0.0f;
				lastReport = report;
			}
			void publishUncertainIntervals( const Whisper::sTimeInterval*, std::uint32_t,
				const float*, std::size_t ) noexcept override { }
			HRESULT persistAuditReport( const AudioVerify::Report& report ) noexcept override
			{
				++persisted;
				lastReport = report;
				return persistResult;
			}
		};
		auto repeatedCues = []
		{
			std::vector<VulkanOutputReview::Cue> cues;
			for( std::uint64_t i = 0; i < 4; ++i )
				cues.push_back( { i * 10'000'000ULL, ( i + 1 ) * 10'000'000ULL,
					"A repeated subtitle segment" } );
			return cues;
		};
		auto makeServices = []( ReviewSink& sink )
		{
			VulkanOutputReview::Services services;
			services.reviewServices = &sink;
			services.hasRepeatingSubtitles = []( const std::vector<VulkanOutputReview::Cue>& cues )
			{
				return VulkanCli::repeating( cues );
			};
			services.cancellationRequested = [] { return false; };
			return services;
		};

		// Reuse the original decoded PCM; do not reopen the temporary WAV.
		{
			ReviewSink sink;
			auto cues = repeatedCues();
			std::vector<float> pcm( 16000, 0.125f );
			VulkanOutputReview::Request request;
			request.enabled = true;
			request.cues = &cues;
			request.originalPcm = pcm.data();
			request.originalSampleCount = pcm.size();
			request.sourceTicks = 40'000'000ULL;
			auto services = makeServices( sink );
			sink.persistResult = E_ACCESSDENIED;
			int loads = 0, decodes = 0, stages = 0;
			services.loadWavSamples = [&]( const std::wstring&, std::vector<float>& )
			{
				++loads;
				return E_FAIL;
			};
			services.verifyWithBuiltinWhisper = [&]( std::vector<VulkanOutputReview::Cue>&,
				const float* audio, std::size_t count, const std::vector<SpeechRegion>* )
			{
				++decodes;
				CHECK( audio == pcm.data() );
				CHECK( count == pcm.size() );
				AudioVerify::Report report;
				report.suspects = 1;
				report.kept = 1;
				return report;
			};
			services.reportVerifyingStage = [&] { ++stages; };
			const auto result = VulkanOutputReview::run( request, services );
			CHECK( SUCCEEDED( result.status ) );
			CHECK( !result.cancelled && !result.requiresBuiltinFallback );
			CHECK( loads == 0 && decodes == 1 && stages == 1 );
			CHECK( sink.published == 1 && sink.persisted == 1 );
			CHECK( sink.hadPcm && sink.sampleCount == pcm.size() );
			CHECK( sink.firstSample == pcm[0] );
			CHECK( result.auditWriteResult == E_ACCESSDENIED );
			CHECK( result.summaryUtf8.find( "Audio check:" ) != std::string::npos );
		}

		// An unrecoverable repeated result keeps the established built-in fallback
		// while persisting the unresolved audit before handing control to fallback.
		{
			ReviewSink sink;
			auto cues = repeatedCues();
			std::vector<float> pcm( 16000, 0.125f );
			VulkanOutputReview::Request request;
			request.enabled = true;
			request.cues = &cues;
			request.originalPcm = pcm.data();
			request.originalSampleCount = pcm.size();
			request.sourceTicks = 40'000'000ULL;
			auto services = makeServices( sink );
			services.verifyWithBuiltinWhisper = []( std::vector<VulkanOutputReview::Cue>&,
				const float*, std::size_t, const std::vector<SpeechRegion>* )
			{
				AudioVerify::Report report;
				report.tooBroken = true;
				report.suspects = 1;
				return report;
			};
			const auto result = VulkanOutputReview::run( request, services );
			CHECK( SUCCEEDED( result.status ) && result.requiresBuiltinFallback );
			CHECK( result.fallbackReason == L"repeating Vulkan subtitles, too many to repair from the audio" );
			CHECK( sink.published == 1 && sink.persisted == 1 );
		}

		// Each explicit unresolved/decoder failure status is persisted even when
		// the established repeated-subtitle predicate requires built-in fallback.
		for( int kind = 0; kind != 2; ++kind )
		{
			ReviewSink sink;
			auto cues = repeatedCues();
			std::vector<float> pcm( 16000, 0.25f );
			VulkanOutputReview::Request request;
			request.enabled = true;
			request.cues = &cues;
			request.originalPcm = pcm.data();
			request.originalSampleCount = pcm.size();
			request.sourceTicks = 40'000'000ULL;
			auto services = makeServices( sink );
			services.verifyWithBuiltinWhisper = [kind]( std::vector<VulkanOutputReview::Cue>&,
				const float*, std::size_t, const std::vector<SpeechRegion>* )
			{
				AudioVerify::Report report;
				report.suspects = 1;
				if( kind == 0 ) report.decoderUnavailable = true;
				else report.unresolved = true;
				return report;
			};
			const auto result = VulkanOutputReview::run( request, services );
			CHECK( SUCCEEDED( result.status ) && result.requiresBuiltinFallback );
			CHECK( sink.published == 1 && sink.persisted == 1 );
		}

		// If audio cannot be loaded, publish and persist the skipped audit before
		// falling back for repeated subtitles, matching the prior behavior.
		{
			ReviewSink sink;
			auto cues = repeatedCues();
			VulkanOutputReview::Request request;
			request.enabled = true;
			request.cues = &cues;
			const std::wstring missingAudioPath = L"missing-audio.wav";
			request.wavPath = &missingAudioPath;
			request.sourceTicks = 40'000'000ULL;
			auto services = makeServices( sink );
			services.loadWavSamples = []( const std::wstring&, std::vector<float>& ) { return E_FAIL; };
			const auto result = VulkanOutputReview::run( request, services );
			CHECK( SUCCEEDED( result.status ) && result.requiresBuiltinFallback );
			CHECK( sink.published == 1 && sink.persisted == 1 );
			CHECK( !sink.hadPcm && sink.lastReport.audioNotChecked );
			CHECK( result.summaryUtf8.find( "audio could not be loaded" ) != std::string::npos );
		}

		// Load the WAV only when no reusable decoded PCM exists; the loaded buffer
		// remains alive through verification and synchronous review publication.
		{
			ReviewSink sink;
			auto cues = repeatedCues();
			std::vector<float> loaded( 16000, 0.25f );
			VulkanOutputReview::Request request;
			request.enabled = true;
			request.cues = &cues;
			const std::wstring inputPath = L"input.wav";
			request.wavPath = &inputPath;
			request.sourceTicks = 40'000'000ULL;
			auto services = makeServices( sink );
			int loads = 0;
			services.loadWavSamples = [&]( const std::wstring&, std::vector<float>& samples )
			{
				++loads;
				samples = loaded;
				return S_OK;
			};
			services.verifyWithBuiltinWhisper = []( std::vector<VulkanOutputReview::Cue>&,
				const float* audio, std::size_t count, const std::vector<SpeechRegion>* )
			{
				CHECK( audio != nullptr && count == 16000 );
				AudioVerify::Report report;
				report.suspects = 1;
				report.kept = 1;
				return report;
			};
			const auto result = VulkanOutputReview::run( request, services );
			CHECK( SUCCEEDED( result.status ) && !result.requiresBuiltinFallback );
			CHECK( loads == 1 && sink.published == 1 && sink.persisted == 1 );
			CHECK( sink.hadPcm && sink.sampleCount == loaded.size() );
			CHECK( sink.firstSample == loaded[0] );
		}

		// AudioVerify may flag an alternating repeated cycle that the established
		// Vulkan repeat guard does not classify as a full-file fallback. Preserve
		// that narrower fallback policy even when the audio report is unresolved.
		{
			ReviewSink sink;
			std::vector<VulkanOutputReview::Cue> cues;
			const std::string first = "First completely different line";
			const std::string second = "Another unique spoken line";
			for( std::uint64_t i = 0; i < 6; ++i )
				cues.push_back( { i * 10'000'000ULL, ( i + 1 ) * 10'000'000ULL,
					i % 2 == 0 ? first : second } );
			CHECK( !VulkanCli::repeating( cues ) );
			std::vector<float> pcm( 16000, 0.125f );
			VulkanOutputReview::Request request;
			request.enabled = true;
			request.cues = &cues;
			request.originalPcm = pcm.data();
			request.originalSampleCount = pcm.size();
			request.sourceTicks = 60'000'000ULL;
			auto services = makeServices( sink );
			services.verifyWithBuiltinWhisper = []( std::vector<VulkanOutputReview::Cue>&,
				const float*, std::size_t, const std::vector<SpeechRegion>* )
			{
				AudioVerify::Report report;
				report.tooBroken = true;
				report.unresolved = true;
				report.suspects = 1;
				return report;
			};
			const auto result = VulkanOutputReview::run( request, services );
			CHECK( SUCCEEDED( result.status ) && !result.requiresBuiltinFallback );
			CHECK( sink.published == 1 && sink.persisted == 1 );
		}

		// No suspects means no audio I/O, decoder, stage callback or review side effect.
		{
			ReviewSink sink;
			std::vector<VulkanOutputReview::Cue> cues{ { 0, 10'000'000ULL, "ordinary sentence" } };
			VulkanOutputReview::Request request;
			request.enabled = true;
			request.cues = &cues;
			request.sourceTicks = 10'000'000ULL;
			auto services = makeServices( sink );
			int work = 0;
			services.loadWavSamples = [&]( const std::wstring&, std::vector<float>& ) { ++work; return E_FAIL; };
			services.verifyWithBuiltinWhisper = [&]( std::vector<VulkanOutputReview::Cue>&,
				const float*, std::size_t, const std::vector<SpeechRegion>* )
			{
				++work;
				return AudioVerify::Report{};
			};
			const auto result = VulkanOutputReview::run( request, services );
			CHECK( SUCCEEDED( result.status ) && work == 0 );
			CHECK( sink.published == 0 && sink.persisted == 0 );
		}

		// Source-timeline remapping belongs to the output coordinator and remains
		// active even when optional audio verification is disabled.
		{
			ReviewSink sink;
			std::vector<VulkanOutputReview::Cue> cues{ { 0, 10'000'000ULL, "ordinary sentence" } };
			const std::vector<VadPlan::Chunk> timeline{ { 16000, 0, 32000 } };
			VulkanOutputReview::Request request;
			request.enabled = false;
			request.cues = &cues;
			request.vadTimeline = &timeline;
			request.sourceTicks = 30'000'000ULL;
			auto services = makeServices( sink );
			const auto result = VulkanOutputReview::run( request, services );
			CHECK( SUCCEEDED( result.status ) );
			CHECK( cues[0].begin == 10'000'000ULL && cues[0].end == 20'000'000ULL );
			CHECK( sink.published == 0 && sink.persisted == 0 );
		}

		// Cancellation before review suppresses file reads, decoding and publication.
		{
			ReviewSink sink;
			auto cues = repeatedCues();
			VulkanOutputReview::Request request;
			request.enabled = true;
			request.cues = &cues;
			request.sourceTicks = 40'000'000ULL;
			auto services = makeServices( sink );
			int work = 0;
			services.cancellationRequested = [] { return true; };
			services.loadWavSamples = [&]( const std::wstring&, std::vector<float>& ) { ++work; return E_FAIL; };
			const auto result = VulkanOutputReview::run( request, services );
			CHECK( SUCCEEDED( result.status ) && result.cancelled );
			CHECK( work == 0 && sink.published == 0 && sink.persisted == 0 );
		}

		// A decoder cancellation is not published as a completed review.
		{
			ReviewSink sink;
			auto cues = repeatedCues();
			std::vector<float> pcm( 16000, 0.125f );
			VulkanOutputReview::Request request;
			request.enabled = true;
			request.cues = &cues;
			request.originalPcm = pcm.data();
			request.originalSampleCount = pcm.size();
			request.sourceTicks = 40'000'000ULL;
			auto services = makeServices( sink );
			services.verifyWithBuiltinWhisper = []( std::vector<VulkanOutputReview::Cue>&,
				const float*, std::size_t, const std::vector<SpeechRegion>* )
			{
				AudioVerify::Report report;
				report.cancelled = true;
				return report;
			};
			const auto result = VulkanOutputReview::run( request, services );
			CHECK( SUCCEEDED( result.status ) && result.cancelled );
			CHECK( sink.published == 0 && sink.persisted == 0 );
		}

		// Cancellation during token-aware WAV reload suppresses all later review work.
		{
			ReviewSink sink;
			auto cues = repeatedCues();
			VulkanOutputReview::Request request;
			request.enabled = true;
			request.cues = &cues;
			const std::wstring inputPath = L"cancel-during-review-load.wav";
			request.wavPath = &inputPath;
			request.sourceTicks = 40'000'000ULL;
			auto services = makeServices( sink );
			std::atomic<bool> cancelDuringLoad{ false };
			services.cancellation = CancellationToken( cancelDuringLoad );
			int loads = 0, decodes = 0;
			services.loadWavSamplesWithCancellation = [&]( const std::wstring&, std::vector<float>&,
				const CancellationToken& cancellation )
			{
				++loads;
				cancellation.request();
				return HRESULT_FROM_WIN32( ERROR_CANCELLED );
			};
			services.verifyWithBuiltinWhisper = [&]( std::vector<VulkanOutputReview::Cue>&,
				const float*, std::size_t, const std::vector<SpeechRegion>* )
			{
				++decodes;
				return AudioVerify::Report{};
			};
			const auto result = VulkanOutputReview::run( request, services );
			CHECK( SUCCEEDED( result.status ) && result.cancelled );
			CHECK( loads == 1 && decodes == 0 );
			CHECK( sink.published == 0 && sink.persisted == 0 );
		}
	}


	void testTranscriptionAudioInputHost()
	{
		using WhisperDesktop::TranscriptionAudioInputHost;
		int readerDestroyed = 0, bufferDestroyed = 0, mediaFoundationDestroyed = 0;
		CComObject<TestWhisperAudioReader>* rawReader = nullptr;
		CHECK( SUCCEEDED( CComObject<TestWhisperAudioReader>::CreateInstance( &rawReader ) ) );
		if( rawReader == nullptr )
			return;
		rawReader->AddRef();
		rawReader->destroyed = &readerDestroyed;
		CComPtr<Whisper::iAudioReader> reader;
		reader.Attach( rawReader );

		CComObject<TestWhisperAudioBuffer>* rawBuffer = nullptr;
		CHECK( SUCCEEDED( CComObject<TestWhisperAudioBuffer>::CreateInstance( &rawBuffer ) ) );
		if( rawBuffer == nullptr )
			return;
		rawBuffer->AddRef();
		rawBuffer->destroyed = &bufferDestroyed;
		CComPtr<Whisper::iAudioBuffer> buffer;
		buffer.Attach( rawBuffer );

		CComObject<TestWhisperMediaFoundation>* rawMediaFoundation = nullptr;
		CHECK( SUCCEEDED( CComObject<TestWhisperMediaFoundation>::CreateInstance( &rawMediaFoundation ) ) );
		if( rawMediaFoundation == nullptr )
			return;
		rawMediaFoundation->AddRef();
		rawMediaFoundation->destroyed = &mediaFoundationDestroyed;
		rawMediaFoundation->reader = reader.p;
		rawMediaFoundation->buffer = buffer.p;
		CComPtr<Whisper::iMediaFoundation> mediaFoundation;
		mediaFoundation.Attach( rawMediaFoundation );

		{
			TranscriptionAudioInputHost host;
			CComPtr<Whisper::iAudioReader> opened;
			CComPtr<Whisper::iAudioBuffer> loaded;
			CHECK( host.openAudioFile( L"audio-host.wav", false, opened ) == E_POINTER );
			CHECK( !opened );
			CHECK( host.loadAudioFile( L"audio-host.wav", false, loaded ) == E_POINTER );
			CHECK( !loaded );

			host.setMediaFoundation( mediaFoundation );
			CHECK( host.openAudioFile( L"audio-host.wav", false, opened ) == S_OK );
			CHECK( opened.p == reader.p );
			CHECK( rawMediaFoundation->openCalls == 1 );
			CHECK( rawMediaFoundation->lastOpenPath == L"audio-host.wav" );
			CHECK( !rawMediaFoundation->lastOpenStereo );

			CHECK( host.loadAudioFile( L"audio-host.wav", false, loaded ) == S_OK );
			CHECK( loaded.p == buffer.p );
			CHECK( rawMediaFoundation->loadCalls == 1 );
			CHECK( rawMediaFoundation->lastLoadPath == L"audio-host.wav" );
			CHECK( !rawMediaFoundation->lastLoadStereo );

			opened.Release();
			loaded.Release();
			reader.Release();
			buffer.Release();
			mediaFoundation.Release();
			CHECK( readerDestroyed == 0 && bufferDestroyed == 0 && mediaFoundationDestroyed == 0 );

			rawMediaFoundation->openResult = E_FAIL;
			CHECK( host.openAudioFile( L"failed.wav", false, opened ) == E_FAIL );
			CHECK( !opened && readerDestroyed == 1 );
			rawMediaFoundation->loadResult = E_FAIL;
			CHECK( host.loadAudioFile( L"failed.wav", false, loaded ) == E_FAIL );
			CHECK( !loaded && bufferDestroyed == 1 );

			rawMediaFoundation->openResult = S_OK;
			rawMediaFoundation->reader = nullptr;
			CHECK( host.openAudioFile( L"missing-reader.wav", false, opened ) == E_POINTER );
			CHECK( !opened );
			rawMediaFoundation->loadResult = S_OK;
			rawMediaFoundation->buffer = nullptr;
			CHECK( host.loadAudioFile( L"missing-buffer.wav", false, loaded ) == E_POINTER );
			CHECK( !loaded );
		}
		CHECK( mediaFoundationDestroyed == 1 );
	}

	void testVulkanJobContext()
{
	using namespace WhisperDesktop;
	struct ModelSession final : IVulkanModelSession
	{
		int* destroyed;
		explicit ModelSession( int* count ) noexcept : destroyed( count ) { }
		~ModelSession() override { if( destroyed != nullptr ) ++*destroyed; }
		HRESULT reloadModel( Whisper::iModel** model ) noexcept override
		{
			if( model == nullptr ) return E_POINTER;
			*model = nullptr;
			return S_OK;
		}
		void releaseModel() noexcept override { }
		Whisper::iModel* currentModel() noexcept override { return nullptr; }
	};
	struct Factory final : IVulkanModelSessionFactory
	{
		int createCalls = 0;
		int destroyed = 0;
		bool returnNull = false;
		std::unique_ptr<IVulkanModelSession> create() override
		{
			++createCalls;
			if( returnNull ) return nullptr;
			return std::unique_ptr<IVulkanModelSession>( new ModelSession( &destroyed ) );
		}
	};

	std::atomic<bool> cancelled{ false };
	Factory factory;
	std::shared_ptr<TranscriptionReviewHost> retainedReview;
	{
		VulkanJobContext context(
			factory, CancellationToken( cancelled ), nullptr, 77, 1, false, nullptr );
		CHECK( factory.createCalls == 1 && factory.destroyed == 0 );
		CHECK( context.jobServices().reviewSnapshot() != nullptr );
		retainedReview = context.jobServices().reviewSnapshot();
		CHECK( !context.jobServices().cancellationToken().requested() );
		cancelled.store( true, std::memory_order_release );
		CHECK( context.jobServices().cancellationToken().requested() );
		cancelled.store( false, std::memory_order_release );
		CHECK( context.jobServices().currentModel() == nullptr );
	}
	CHECK( factory.destroyed == 1 );
	CHECK( retainedReview != nullptr );

	Factory emptyFactory;
	emptyFactory.returnNull = true;
	bool rejectedEmptySession = false;
	try
	{
		VulkanJobContext context(
			emptyFactory, CancellationToken( cancelled ), nullptr, 78, 1, false, nullptr );
	}
	catch( const std::runtime_error& )
	{
		rejectedEmptySession = true;
	}
	CHECK( rejectedEmptySession && emptyFactory.createCalls == 1 );
}


void testBuiltinWhisperExecutionHost()
{
	using namespace WhisperDesktop;
	struct ModelSession final : IVulkanModelSession
	{
		int reloadCalls = 0;
		HRESULT reloadModel( Whisper::iModel** model ) noexcept override
		{
			++reloadCalls;
			if( model == nullptr ) return E_POINTER;
			*model = nullptr;
			return S_OK;
		}
		void releaseModel() noexcept override { }
		Whisper::iModel* currentModel() noexcept override { return nullptr; }
	};
	struct Events final : IEngineExecutionEvents
	{
		EngineExecutionState state = EngineExecutionState::Running;
		EngineExecutionStage stage = EngineExecutionStage::Starting;
		std::uint64_t stageJobId = 0;
		std::int32_t segmentResult = E_ABORT;
		std::uint32_t segmentCount = 0;
		std::int32_t onNewSegments( Whisper::iContext*, std::uint32_t count ) noexcept override
		{
			segmentCount += count;
			return segmentResult;
		}
		std::int32_t onProgress( double ) noexcept override { return S_OK; }
		void onStage( EngineExecutionStage value, std::uint64_t jobId ) noexcept override
		{
			stage = value;
			stageJobId = jobId;
		}
		EngineExecutionState executionState() const noexcept override { return state; }
	};

	std::atomic<bool> cancelled{ false };
	ModelSession model;
	Events events;
	VulkanJobServices services( model, CancellationToken( cancelled ), &events, 991, 1, false );
	EngineExecutionConfiguration configuration{};
	CComPtr<Whisper::iAudioReader> reader;
	CComPtr<Whisper::iAudioBuffer> fullBuffer;
	const auto result = BuiltinWhisperExecutionHost::run(
		configuration,
		Whisper::eResultFlags::Timestamps | Whisper::eResultFlags::Tokens,
		reader, fullBuffer, services );
	CHECK( result.status == E_POINTER );
	CHECK( result.readThreadError );
	CHECK( model.reloadCalls == 1 );
	CHECK( events.stage == EngineExecutionStage::Starting && events.stageJobId == 991 );
	CHECK( result.mediaDuration == 0 && result.outputUnits == 0 && result.note.empty() && !result.shortAudio );
	CHECK( WhisperDesktop::g_testDetectSileroSpeechCalls.load() == 0 );

	CHECK( BuiltinWhisperExecutionHost::newSegmentCallbackStatic( nullptr, 3, &events ) == E_ABORT );
	CHECK( events.segmentCount == 3 );
	CHECK( BuiltinWhisperExecutionHost::newSegmentCallbackStatic( nullptr, 1, nullptr ) == S_OK );
	CHECK( BuiltinWhisperExecutionHost::encoderBeginCallback( nullptr, nullptr ) == S_OK );
	events.state = EngineExecutionState::Running;
	CHECK( BuiltinWhisperExecutionHost::encoderBeginCallback( nullptr, &events ) == S_OK );
	events.state = EngineExecutionState::Stopping;
	CHECK( BuiltinWhisperExecutionHost::encoderBeginCallback( nullptr, &events ) == S_FALSE );
	events.state = EngineExecutionState::Idle;
	CHECK( BuiltinWhisperExecutionHost::encoderBeginCallback( nullptr, &events ) == E_NOT_VALID_STATE );
	events.state = EngineExecutionState::Committing;
	CHECK( BuiltinWhisperExecutionHost::encoderBeginCallback( nullptr, &events ) == E_UNEXPECTED );
	events.state = EngineExecutionState::Invalid;
	CHECK( BuiltinWhisperExecutionHost::encoderBeginCallback( nullptr, &events ) == E_UNEXPECTED );

	Whisper::sTimeInterval interval{};
	interval.begin.ticks = 10000000;
	interval.end.ticks = 25000000;
	std::wstring note = L"Existing note";
	BuiltinWhisperExecutionHost::appendUncertainIntervalsNote( note, &interval, 1 );
	CHECK( note.find( L"Existing note\nWhisper could not confidently decode 1 short interval(s): 1.00-2.50 s" ) != std::wstring::npos );
	BuiltinWhisperExecutionHost::appendAuditWriteWarning( note, E_FAIL );
	CHECK( note.find( L"Warning: audio-verification details could not be written to the report file." ) != std::wstring::npos );
	CHECK( BuiltinWhisperExecutionHost::formatSkippedPercentNote( 50.0 ).find( L"50%" ) != std::wstring::npos );
	CHECK( BuiltinWhisperExecutionHost::utf8ToWide( "ready" ) == L"ready" );
}

void testEngineJobRuntimeProbe( const TempDirectory& temp )
{
	using namespace WhisperDesktop;
	const std::wstring bundledVad = EngineJobRuntimeProbe::bundledSileroVadPath();
	CHECK( !bundledVad.empty() );
	CHECK( bundledVad.size() >= std::wstring( L"silero_vad.onnx" ).size() );
	CHECK( _wcsicmp( bundledVad.c_str() + bundledVad.size() - std::wstring( L"silero_vad.onnx" ).size(),
		L"silero_vad.onnx" ) == 0 );


	const std::uint32_t classicMagic = 0x67676d6c;
	const std::uint32_t ggufMagic = 0x46554747;
	const std::uint32_t unknownMagic = 0x12345678;
	CHECK( writeFile( temp.file( L"probe-classic-model.bin" ),
		std::string( reinterpret_cast<const char*>( &classicMagic ), sizeof( classicMagic ) ) ) );
	CHECK( writeFile( temp.file( L"probe-gguf-model.gguf" ),
		std::string( reinterpret_cast<const char*>( &ggufMagic ), sizeof( ggufMagic ) ) ) );
	CHECK( writeFile( temp.file( L"probe-unknown-model.bin" ),
		std::string( reinterpret_cast<const char*>( &unknownMagic ), sizeof( unknownMagic ) ) ) );
	CHECK( writeFile( temp.file( L"probe-truncated-model.bin" ), std::string( 1, 'x' ) ) );
	CHECK( EngineJobRuntimeProbe::inspectModelFormat(
		temp.file( L"probe-classic-model.bin" ) ) == ModelFormat::ClassicGgml );
	CHECK( EngineJobRuntimeProbe::inspectModelFormat(
		temp.file( L"probe-gguf-model.gguf" ) ) == ModelFormat::Gguf );
	CHECK( EngineJobRuntimeProbe::inspectModelFormat(
		temp.file( L"probe-unknown-model.bin" ) ) == ModelFormat::Unknown );
	CHECK( EngineJobRuntimeProbe::inspectModelFormat(
		temp.file( L"probe-truncated-model.bin" ) ) == ModelFormat::Unknown );
	CHECK( EngineJobRuntimeProbe::inspectModelFormat(
		temp.file( L"missing-model.bin" ) ) == ModelFormat::Unknown );

	EngineExecutionConfiguration configuration;
	configuration.engineChoice = EngineChoice::AutoVulkan;
	configuration.modelPath = L"models\\demo.gguf";
	ModelFormat detectedFormat = ModelFormat::Gguf;
	int inspectCalls = 0;
	std::vector<EngineBackend::EngineFamily> probedFamilies;
	std::vector<EngineBackend::ComputeBackend> probedBackends;
	EngineJobRuntimeProbe::Services services;
	services.inspectModelFormat = [&]( const std::wstring& path )
	{
		++inspectCalls;
		CHECK( path == configuration.modelPath );
		return detectedFormat;
	};
	services.findEngine = [&]( EngineBackend::EngineFamily family, EngineBackend::ComputeBackend backend, std::wstring& reason )
	{
		probedFamilies.push_back( family );
		probedBackends.push_back( backend );
		if( family == EngineBackend::EngineFamily::WhisperCpp )
		{
			reason = L"classic engine manifest mismatch";
			return false;
		}
		reason = L"GGUF engine manifest mismatch";
		return false;
	};

	constexpr std::int64_t durationTicks = 987654321;
	const auto gguf = EngineJobRuntimeProbe::probe(
		configuration, true, durationTicks, services );
	CHECK( gguf.facts.durationKnown );
	CHECK( gguf.facts.durationTicks == static_cast<std::uint64_t>( durationTicks ) );
	CHECK( gguf.facts.modelFormat == ModelFormat::Gguf );
	CHECK( !gguf.facts.hasClassicVulkan && !gguf.facts.hasGgufVulkan );
	CHECK( gguf.vulkanSkipReason == L"GGUF engine manifest mismatch" );
	CHECK( inspectCalls == 1 );
	CHECK( probedFamilies.size() == 2 );
		CHECK( probedFamilies[0] == EngineBackend::EngineFamily::WhisperCpp );
		CHECK( probedFamilies[1] == EngineBackend::EngineFamily::TranscribeCpp );
		CHECK( probedBackends[0] == EngineBackend::ComputeBackend::Vulkan );
		CHECK( probedBackends[1] == EngineBackend::ComputeBackend::Vulkan );
	CHECK( !gguf.facts.hasClassicCuda );
	CHECK( !gguf.facts.hasGgufCuda );

	detectedFormat = ModelFormat::ClassicGgml;
	const auto classic = EngineJobRuntimeProbe::probe(
		configuration, true, durationTicks, services );
	CHECK( classic.facts.modelFormat == ModelFormat::ClassicGgml );
	CHECK( classic.vulkanSkipReason == L"classic engine manifest mismatch" );
	CHECK( inspectCalls == 2 && probedFamilies.size() == 4 && probedBackends.size() == 4 );

	// A failed duration query or a negative duration remains unknown, while the
	// progress callback retains its separate raw-duration policy in the adapter.
	const auto unknownDuration = EngineJobRuntimeProbe::probe(
		configuration, false, durationTicks, services );
	CHECK( !unknownDuration.facts.durationKnown && unknownDuration.facts.durationTicks == 0 );
	const auto negativeDuration = EngineJobRuntimeProbe::probe(
		configuration, true, -1, services );
	CHECK( !negativeDuration.facts.durationKnown && negativeDuration.facts.durationTicks == 0 );

	// A built-in-only job must not inspect the model format or probe external engines.
	configuration.engineChoice = EngineChoice::BuiltinWhisper;
	configuration.useVulkan = false;
	const int previousInspectCalls = inspectCalls;
	const std::size_t previousEngineCalls = probedFamilies.size();
	const auto builtin = EngineJobRuntimeProbe::probe(
		configuration, true, durationTicks, services );
	CHECK( builtin.facts.durationKnown && builtin.facts.durationTicks == static_cast<std::uint64_t>( durationTicks ) );
	CHECK( builtin.facts.modelFormat == ModelFormat::Unknown );
	CHECK( inspectCalls == previousInspectCalls && probedFamilies.size() == previousEngineCalls );
	CHECK( !EngineJobRuntimeProbe::requestsExternalEngine( configuration ) );

	configuration.useVulkan = true;
	CHECK( EngineJobRuntimeProbe::requestsExternalEngine( configuration ) );
	configuration.useVulkan = false;
	configuration.engineChoice = EngineChoice::WhisperCppCuda;
	CHECK( EngineJobRuntimeProbe::requestsExternalEngine( configuration ) );
	probedFamilies.clear();probedBackends.clear();
	detectedFormat = ModelFormat::ClassicGgml;
	const auto classicCuda = EngineJobRuntimeProbe::probe( configuration, true, durationTicks, services );
	CHECK( !classicCuda.facts.hasClassicCuda && !classicCuda.facts.hasGgufCuda );
	CHECK( classicCuda.vulkanSkipReason == L"classic engine manifest mismatch" );
	CHECK( probedFamilies.size() == 1 && probedFamilies[0] == EngineBackend::EngineFamily::WhisperCpp );
	CHECK( probedBackends.size() == 1 && probedBackends[0] == EngineBackend::ComputeBackend::Cuda );
	configuration.engineChoice = EngineChoice::TranscribeCppCuda;
	CHECK( EngineJobRuntimeProbe::requestsExternalEngine( configuration ) );
	probedFamilies.clear();probedBackends.clear();
	detectedFormat = ModelFormat::Gguf;
	const auto ggufCuda = EngineJobRuntimeProbe::probe( configuration, true, durationTicks, services );
	CHECK( !ggufCuda.facts.hasClassicCuda && !ggufCuda.facts.hasGgufCuda );
	CHECK( ggufCuda.vulkanSkipReason == L"GGUF engine manifest mismatch" );
	CHECK( probedFamilies.size() == 1 && probedFamilies[0] == EngineBackend::EngineFamily::TranscribeCpp );
	CHECK( probedBackends.size() == 1 && probedBackends[0] == EngineBackend::ComputeBackend::Cuda );
}



struct TestEngineJobObserver final : WhisperDesktop::IEngineJobObserver
{
	std::vector<int> events;
	WhisperDesktop::EngineJobUiResult lastResult;
	WhisperDesktop::EnginePlan lastPlan{};

	void onPlanned( const WhisperDesktop::EnginePlan& plan ) override
	{
		events.push_back( 1 );
		lastPlan = plan;
	}

	void onEngineResult( const WhisperDesktop::EngineJobUiResult& result ) override
	{
		events.push_back( 2 );
		lastResult = result;
	}
};

struct TestEngineJobServices final : WhisperDesktop::IEngineJobServices
{
	TestEngineJobObserver& observer;
	int builtinCalls = 0;
	int vulkanCalls = 0;
	int cudaCalls = 0;
	explicit TestEngineJobServices( TestEngineJobObserver& value ) : observer( value ) { }

	std::int32_t runBuiltinWhisper( const WhisperDesktop::EngineInvocation& invocation ) override
	{
		++builtinCalls;
		CHECK( invocation.plan.selected == WhisperDesktop::EngineKind::BuiltinWhisper );
		WhisperDesktop::EngineJobUiResult update;
		update.engine = invocation.plan.selected;
		update.status = S_OK;
		update.outputUnits = 7;
		update.mediaDuration = 123456;
		update.note = L"built-in completed";
		observer.onEngineResult( update );
		return S_OK;
	}

	std::int32_t runVulkan( const WhisperDesktop::EngineInvocation& ) override
	{
		++vulkanCalls;
		return S_OK;
	}

	std::int32_t runCuda( const WhisperDesktop::EngineInvocation& invocation ) override
	{
		++cudaCalls;
		CHECK( invocation.plan.selected == WhisperDesktop::EngineKind::WhisperCppCuda );
		return E_NOTIMPL;
	}

	std::int32_t prepareBuiltinFallback() override { return S_OK; }
};


void testEngineJobExecutionHost()
{
	using namespace WhisperDesktop;
	EngineExecutionConfiguration configuration;
	configuration.engineChoice = EngineChoice::BuiltinWhisper;
	configuration.outputFormat = EngineOutputFormat::SubRip;
	CHECK( !EngineJobExecutionHost::requiresFullAudioBuffer( configuration ) );
	configuration.useVad = true;
	CHECK( EngineJobExecutionHost::requiresFullAudioBuffer( configuration ) );
	configuration.useVad = false;
	configuration.outputFormat = EngineOutputFormat::SubRipWords;
	CHECK( EngineJobExecutionHost::requiresFullAudioBuffer( configuration ) );
	configuration.useCrispAsr = true;
	CHECK( !EngineJobExecutionHost::requiresFullAudioBuffer( configuration ) );

	EngineJobExecutionHost::Services preparation;
	int openCalls = 0, loadCalls = 0, setFileCalls = 0, progressCalls = 0;
	bool cancelled = true;
	preparation.openAudioFile = [&]( const std::wstring&, CComPtr<Whisper::iAudioReader>& )
	{
		++openCalls;
		return S_OK;
	};
	preparation.loadAudioFile = [&]( const std::wstring&, CComPtr<Whisper::iAudioBuffer>& )
	{
		++loadCalls;
		return S_OK;
	};
	preparation.cancellationRequested = [&] { return cancelled; };
	preparation.setTranscriptFile = [&]( CAtlFile& ) { ++setFileCalls; };
	preparation.setProgressTicks = [&]( std::uint64_t ) { ++progressCalls; };

	configuration.useCrispAsr = false;
	configuration.useVad = true;
	configuration.outputFormat = EngineOutputFormat::SubRip;
	CAtlFile output;
	EngineJobExecutionHost::Prepared prepared;
	CHECK( EngineJobExecutionHost::prepare( configuration, output, preparation, prepared ) == S_OK );
	CHECK( prepared.cancelled );
	CHECK( openCalls == 1 && loadCalls == 0 && setFileCalls == 0 && progressCalls == 0 );

	preparation.openAudioFile = [&]( const std::wstring&, CComPtr<Whisper::iAudioReader>& )
	{
		++openCalls;
		return E_ACCESSDENIED;
	};
	prepared = EngineJobExecutionHost::Prepared{};
	CHECK( EngineJobExecutionHost::prepare( configuration, output, preparation, prepared ) == E_ACCESSDENIED );
	CHECK( openCalls == 2 && loadCalls == 0 && setFileCalls == 0 );

	TestEngineJobObserver observer;
	TestEngineJobServices engineServices( observer );
	CancellationToken cancellation;
	prepared.cancelled = true;
	const auto result = EngineJobExecutionHost::run(
		configuration, cancellation, prepared, engineServices, observer );
	CHECK( result.job.cancelled && result.job.code == 0 );
	CHECK( engineServices.builtinCalls == 0 && engineServices.vulkanCalls == 0 );
}


void testEngineJobObserverContract()
{
	using namespace WhisperDesktop;
	EngineExecutionConfiguration configuration;
	configuration.jobId = 114;
	configuration.inputPath = L"observer-test.wav";
	configuration.modelPath = L"observer-test-model.bin";
	configuration.engineChoice = EngineChoice::BuiltinWhisper;
	configuration.outputFormat = EngineOutputFormat::SubRip;
	EngineExecutionRuntimeFacts runtime;
	CancellationToken cancellation;
	TestEngineJobObserver observer;
	TestEngineJobServices services( observer );

	const EngineJobResult result = EngineJobHost::run(
		configuration, runtime, cancellation, false, services, observer );
	CHECK( result.code == S_OK );
	CHECK( !result.cancelled );
	CHECK( result.execution.engine.engine == EngineKind::BuiltinWhisper );
	CHECK( result.execution.engine.status == EngineRunStatus::Completed );
	CHECK( services.builtinCalls == 1 && services.vulkanCalls == 0 );
	CHECK( observer.events.size() == 2 );
	CHECK( observer.events[0] == 1 && observer.events[1] == 2 );
	CHECK( observer.lastPlan.selected == EngineKind::BuiltinWhisper );
	CHECK( observer.lastResult.engine == EngineKind::BuiltinWhisper );
	CHECK( observer.lastResult.outputUnits == 7 );
	CHECK( observer.lastResult.mediaDuration == 123456 );
	CHECK( observer.lastResult.note == L"built-in completed" );
}

struct TestLegacyEngineJobServices final : WhisperDesktop::ILegacyEngineJobServices
{
	TestEngineJobObserver& observer;
	int calls = 0;
	std::uint64_t lastJobId = 0;
	std::int32_t resultCode = S_OK;

	explicit TestLegacyEngineJobServices( TestEngineJobObserver& value ) : observer( value ) { }

	std::int32_t runCrispAsr( const WhisperDesktop::EngineInvocation& invocation ) override
	{
		++calls;
		lastJobId = invocation.jobId;
		CHECK( invocation.plan.selected == WhisperDesktop::EngineKind::CrispAsr );
		observer.events.push_back( 3 );
		return resultCode;
	}
};

void testEngineJobLegacyServiceBoundary()
{
	using namespace WhisperDesktop;
	EngineExecutionConfiguration configuration;
	configuration.jobId = 117;
	configuration.engineChoice = EngineChoice::CrispAsr;
	configuration.useCrispAsr = true;
	EngineExecutionRuntimeFacts runtime;
	CancellationToken cancellation;

	TestEngineJobObserver observer;
	TestEngineJobServices coreServices( observer );
	TestLegacyEngineJobServices legacyServices( observer );
	const EngineJobResult result = EngineJobHost::run(
		configuration, runtime, cancellation, false, coreServices, observer, &legacyServices );
	CHECK( result.code == S_OK && !result.cancelled );
	CHECK( result.execution.engine.engine == EngineKind::CrispAsr );
	CHECK( result.execution.engine.status == EngineRunStatus::Completed );
	CHECK( legacyServices.calls == 1 && legacyServices.lastJobId == configuration.jobId );
	CHECK( observer.events.size() == 2 && observer.events[0] == 1 && observer.events[1] == 3 );
	CHECK( coreServices.builtinCalls == 0 && coreServices.vulkanCalls == 0 );

	TestEngineJobObserver failureObserver;
	TestEngineJobServices failureCore( failureObserver );
	TestLegacyEngineJobServices failureLegacy( failureObserver );
	failureLegacy.resultCode = E_ACCESSDENIED;
	const EngineJobResult failed = EngineJobHost::run(
		configuration, runtime, cancellation, false, failureCore, failureObserver, &failureLegacy );
	CHECK( failed.code == E_ACCESSDENIED );
	CHECK( failed.execution.engine.status == EngineRunStatus::Failed );
	CHECK( failureLegacy.calls == 1 );

	std::atomic<bool> cancelledFlag{ true };
	CancellationToken cancelledToken( cancelledFlag );
	TestEngineJobObserver cancelledObserver;
	TestEngineJobServices cancelledCore( cancelledObserver );
	TestLegacyEngineJobServices cancelledLegacy( cancelledObserver );
	const EngineJobResult cancelled = EngineJobHost::run(
		configuration, runtime, cancelledToken, false, cancelledCore, cancelledObserver, &cancelledLegacy );
	CHECK( cancelled.cancelled && cancelled.code == 0 );
	CHECK( cancelledLegacy.calls == 0 );

	TestEngineJobObserver noLegacyObserver;
	TestEngineJobServices noLegacyCore( noLegacyObserver );
	const EngineJobResult unavailable = EngineJobHost::run(
		configuration, runtime, cancellation, false, noLegacyCore, noLegacyObserver, nullptr );
	CHECK( unavailable.code < 0 );
	CHECK( unavailable.execution.engine.engine == EngineKind::CrispAsr );
	CHECK( unavailable.execution.engine.status == EngineRunStatus::Failed );
	CHECK( noLegacyObserver.events.size() == 1 && noLegacyObserver.events[0] == 1 );
}

void testEngineJobExecutionServicesAdapterBoundary()
{
	using namespace WhisperDesktop;
	struct ModelSession final : IVulkanModelSession
	{
		HRESULT reloadModel( Whisper::iModel** model ) noexcept override
		{ if( model == nullptr ) return E_POINTER; *model = nullptr; return S_OK; }
		void releaseModel() noexcept override { }
		Whisper::iModel* currentModel() noexcept override { return nullptr; }
	} modelSession;
	struct Events final : IEngineExecutionEvents
	{
		std::int32_t onNewSegments( Whisper::iContext*, std::uint32_t ) noexcept override { return 0; }
		std::int32_t onProgress( double ) noexcept override { return 0; }
		EngineExecutionState executionState() const noexcept override { return EngineExecutionState::Running; }
		void onStage( EngineExecutionStage, std::uint64_t ) noexcept override { }
	} events;

	CancellationToken cancellation;
	VulkanJobServices jobServices( modelSession, cancellation, &events, 118, 0, false );
	VulkanExecutionHost vulkanExecutionHost;
	CudaExecutionHost::Session cudaExecutionSession;
	TranscribeCudaExecutionHost::Session transcribeCudaExecutionSession;
	EngineExecutionConfiguration configuration;
	configuration.jobId = 118;
		configuration.modelPath = L"missing-model.bin";
		configuration.inputPath = L"missing-input.wav";
		configuration.finalOutputPath = L"missing-output.srt";
	configuration.outputFormat = EngineOutputFormat::SubRip;
	CComPtr<Whisper::iAudioReader> reader;
	CComPtr<Whisper::iAudioBuffer> fullBuffer;
	TestEngineJobObserver observer;
	const auto flags = static_cast<Whisper::eResultFlags>( 0 );
	EngineJobExecutionServicesAdapter adapter(
		reader, fullBuffer, EngineOutputFormat::SubRip, flags, 0,
		vulkanExecutionHost, cudaExecutionSession, transcribeCudaExecutionSession,
		jobServices, configuration, observer );

	const EngineInvocation wrongJob{
		119, cancellation, EnginePlan{ EngineKind::BuiltinWhisper, EngineFallback::None } };
	CHECK( adapter.runBuiltinWhisper( wrongJob ) == E_UNEXPECTED );
	const EngineInvocation wrongEngine{
		118, cancellation, EnginePlan{ EngineKind::CrispAsr, EngineFallback::None } };
	CHECK( adapter.runBuiltinWhisper( wrongEngine ) == E_UNEXPECTED );
	CHECK( adapter.runVulkan( EngineInvocation{
		118, cancellation, EnginePlan{ EngineKind::BuiltinWhisper, EngineFallback::None } } ) == E_UNEXPECTED );

	CHECK( adapter.runCuda( EngineInvocation{
		119, cancellation, EnginePlan{ EngineKind::WhisperCppCuda, EngineFallback::None } } ) == E_UNEXPECTED );
	CHECK( adapter.runCuda( EngineInvocation{
		118, cancellation, EnginePlan{ EngineKind::WhisperCppVulkan, EngineFallback::None } } ) == E_UNEXPECTED );
	CHECK( adapter.runCuda( EngineInvocation{
			118, cancellation, EnginePlan{ EngineKind::WhisperCppCuda, EngineFallback::None } } ) == S_FALSE );
	CHECK( observer.lastResult.engine == EngineKind::WhisperCppCuda );
		CHECK( !observer.lastResult.skipReason.empty() );
		CHECK( observer.lastResult.skipReason.find( L"Vulkan" ) == std::wstring::npos );

	EngineJobExecutionServicesAdapter wrongFormat(
		reader, fullBuffer, EngineOutputFormat::Text, flags, 0,
		vulkanExecutionHost, cudaExecutionSession, transcribeCudaExecutionSession,
		jobServices, configuration, observer );
	CHECK( wrongFormat.runVulkan( EngineInvocation{
		118, cancellation, EnginePlan{ EngineKind::WhisperCppVulkan, EngineFallback::None } } ) == E_INVALIDARG );

	configuration.modelPath = L"missing-model.gguf";
	configuration.ggufCudaEngineRoot = L"Z:\\WhisperDesktop-missing-transcribe-cuda-engine";
	TestEngineJobObserver ggufObserver;
	EngineJobExecutionServicesAdapter ggufAdapter(
		reader, fullBuffer, EngineOutputFormat::SubRip, flags, 0,
		vulkanExecutionHost, cudaExecutionSession, transcribeCudaExecutionSession,
		jobServices, configuration, ggufObserver );
	CHECK( ggufAdapter.runGgufCuda( EngineInvocation{
		119, cancellation, EnginePlan{ EngineKind::TranscribeCppCuda, EngineFallback::None } } ) == E_UNEXPECTED );
	CHECK( ggufAdapter.runGgufCuda( EngineInvocation{
		118, cancellation, EnginePlan{ EngineKind::TranscribeCppVulkan, EngineFallback::None } } ) == E_UNEXPECTED );
	CHECK( ggufAdapter.runGgufCuda( EngineInvocation{
		118, cancellation, EnginePlan{ EngineKind::TranscribeCppCuda, EngineFallback::None } } ) == S_FALSE );
	CHECK( ggufObserver.lastResult.engine == EngineKind::TranscribeCppCuda );
	CHECK( !ggufObserver.lastResult.skipReason.empty() );
	CHECK( ggufObserver.lastResult.skipReason.find( L"Vulkan" ) == std::wstring::npos );

	// Successful injected-host paths prove the adapter preserves distinct CUDA
	// request contracts and maps execution status, backend evidence and output units.
	configuration.inputPath = L"C:\\audio\\adapter-input.wav";
	configuration.finalOutputPath = L"C:\\output\\adapter-output.srt";
	configuration.cudaRuntimeRoot = L"C:\\runtime\\cuda";
	configuration.classicCudaEngineRoot = L"C:\\engines\\classic-cuda";
	configuration.ggufCudaEngineRoot = L"C:\\engines\\gguf-cuda";
	configuration.useVad = true;
	configuration.verifyAudio = false;
	configuration.translate = true;
	configuration.language = 17;
	configuration.vulkanOptions.classicCudaThreads = 3;
	configuration.vulkanOptions.classicCudaDevice = 2;
	configuration.vulkanOptions.ggufCudaThreads = 5;
	configuration.vulkanOptions.ggufCudaDevice = 1;

	int classicRunnerCalls = 0;
	TestEngineJobObserver classicCudaObserver;
	EngineJobExecutionServicesAdapter::ClassicCudaRunner classicRunner =
		[&]( const CudaExecutionHost::Request& request, const CancellationToken& token,
			CudaExecutionHost::Session&, const CudaExecutionHost::Services& services,
			CudaExecutionHost::Result& result ) -> HRESULT
		{
			++classicRunnerCalls;
			CHECK( !token.requested() );
			CHECK( request.modelPath == configuration.modelPath );
			CHECK( request.sourcePath == configuration.inputPath );
			CHECK( request.finalOutputPath == configuration.finalOutputPath );
			CHECK( request.cudaRuntimeRoot == configuration.cudaRuntimeRoot );
			CHECK( request.cudaEngineRoot == configuration.classicCudaEngineRoot );
			CHECK( request.durationTicks == 4567 );
			CHECK( request.vadEnabled && !request.verifyAudio && request.translate );
			CHECK( request.language == 17 );
			CHECK( request.format == EngineOutputCoordinator::OutputFormat::SubRip );
			CHECK( request.outputFormatValue == static_cast<int>( EngineOutputFormat::SubRip ) );
			CHECK( request.threads == 3 && request.device == 2 && request.jobId == configuration.jobId );
			CHECK( request.vadModelPath.find( L"silero_vad.onnx" ) != std::wstring::npos );
			CHECK( !services.releaseWhisperModel == false && !services.restoreWhisperModel == false );
			CHECK( static_cast<bool>( services.process.runProcess ) );
			result.outcome = CudaExecutionHost::Outcome::Succeeded;
			result.code = S_OK;
			result.usedCuda = true;
			result.outputUnits = 13;
			result.mediaDuration = 7654;
			result.notes = L"classic CUDA host injected";
			return S_OK;
		};
	EngineJobExecutionServicesAdapter classicInjected(
		reader, fullBuffer, EngineOutputFormat::SubRip, flags, 4567,
		vulkanExecutionHost, cudaExecutionSession, transcribeCudaExecutionSession,
		jobServices, configuration, classicCudaObserver, std::move( classicRunner ) );
	CHECK( classicInjected.runCuda( EngineInvocation{
		118, cancellation, EnginePlan{ EngineKind::WhisperCppCuda, EngineFallback::None } } ) == S_OK );
	CHECK( classicRunnerCalls == 1 && classicInjected.outputUnits() == 13 );
	CHECK( classicCudaObserver.lastResult.engine == EngineKind::WhisperCppCuda );
	CHECK( classicCudaObserver.lastResult.status == S_OK && classicCudaObserver.lastResult.usedCuda );
	CHECK( classicCudaObserver.lastResult.outputUnits == 13 );
	CHECK( classicCudaObserver.lastResult.mediaDuration == 7654 );
	CHECK( classicCudaObserver.lastResult.note == L"classic CUDA host injected" );

	int ggufRunnerCalls = 0;
	TestEngineJobObserver ggufCudaObserver;
	EngineJobExecutionServicesAdapter::GgufCudaRunner ggufRunner =
		[&]( const TranscribeCudaExecutionHost::Request& request, const CancellationToken& token,
			TranscribeCudaExecutionHost::Session&, const TranscribeCudaExecutionHost::Services& services,
			TranscribeCudaExecutionHost::Result& result ) -> HRESULT
		{
			++ggufRunnerCalls;
			CHECK( !token.requested() );
			CHECK( request.modelPath == L"C:\\models\\adapter.gguf" );
			CHECK( request.sourcePath == configuration.inputPath );
			CHECK( request.finalOutputPath == configuration.finalOutputPath );
			CHECK( request.cudaRuntimeRoot == configuration.cudaRuntimeRoot );
			CHECK( request.cudaEngineRoot == configuration.ggufCudaEngineRoot );
			CHECK( request.durationTicks == 4567 );
			CHECK( request.vadEnabled && !request.verifyAudio && request.translate );
			CHECK( request.language == 17 );
			CHECK( request.format == EngineOutputCoordinator::OutputFormat::SubRip );
			CHECK( request.threads == 5 && request.device == 1 && request.jobId == configuration.jobId );
			CHECK( request.vadModelPath.find( L"silero_vad.onnx" ) != std::wstring::npos );
			CHECK( static_cast<bool>( services.releaseWhisperModel ) );
			CHECK( static_cast<bool>( services.restoreWhisperModel ) );
			CHECK( static_cast<bool>( services.process.runProcess ) );
			result.outcome = TranscribeCudaExecutionHost::Outcome::Succeeded;
			result.code = S_OK;
			result.usedCuda = true;
			result.outputUnits = 19;
			result.mediaDuration = 8765;
			result.notes = L"transcribe.cpp CUDA host injected";
			return S_OK;
		};
	configuration.modelPath = L"C:\\models\\adapter.gguf";
	EngineJobExecutionServicesAdapter ggufInjected(
		reader, fullBuffer, EngineOutputFormat::SubRip, flags, 4567,
		vulkanExecutionHost, cudaExecutionSession, transcribeCudaExecutionSession,
		jobServices, configuration, ggufCudaObserver, {}, std::move( ggufRunner ) );
	CHECK( ggufInjected.runGgufCuda( EngineInvocation{
		118, cancellation, EnginePlan{ EngineKind::TranscribeCppCuda, EngineFallback::None } } ) == S_OK );
	CHECK( ggufRunnerCalls == 1 && ggufInjected.outputUnits() == 19 );
	CHECK( ggufCudaObserver.lastResult.engine == EngineKind::TranscribeCppCuda );
	CHECK( ggufCudaObserver.lastResult.status == S_OK && ggufCudaObserver.lastResult.usedCuda );
	CHECK( ggufCudaObserver.lastResult.outputUnits == 19 );
	CHECK( ggufCudaObserver.lastResult.mediaDuration == 8765 );
	CHECK( ggufCudaObserver.lastResult.note == L"transcribe.cpp CUDA host injected" );

	int destroyed = 0;
	CComObject<TestWhisperAudioReader>* rawReader = nullptr;
	CHECK( SUCCEEDED( CComObject<TestWhisperAudioReader>::CreateInstance( &rawReader ) ) );
	if( rawReader == nullptr )
		return;
	rawReader->destroyed = &destroyed;
	rawReader->AddRef();
	reader.Attach( rawReader );
	CHECK( adapter.prepareBuiltinFallback() == E_POINTER );
	CHECK( !reader && destroyed == 1 );
		CHECK( observer.events.size() == 1 && observer.events[0] == 2 );
}



void testTranscriptionJobExecutionServices()
{
	using namespace WhisperDesktop;
	struct Observer final : IEngineJobObserver, ITranscriptionJobExecutionObserver
	{
		int planned=0, prepared=0, prepFailed=0, results=0;
		HRESULT prepStatus=S_OK;
		EngineJobExecutionHost::Result last{};
		std::size_t units=0;
		void onPlanned( const EnginePlan& ) override { ++planned; }
		void onEngineResult( const EngineJobUiResult& ) override { }
		void onPrepared( const EngineJobExecutionHost::Prepared& ) override { ++prepared; }
		void onPreparationFailed( HRESULT hr ) override { ++prepFailed; prepStatus=hr; }
		void onExecutionResult( const EngineJobExecutionHost::Result& r, std::size_t n ) override { ++results; last=r; units=n; }
		void onExecutionException( HRESULT, const wchar_t* ) override { }
	};
	struct EngineServices final : IEngineJobServices
	{
		int& calls; HRESULT code; std::size_t count;
		EngineServices( int& c, HRESULT h, std::size_t n ) : calls(c), code(h), count(n) { }
		std::int32_t runBuiltinWhisper( const EngineInvocation& ) override { ++calls; return code; }
		std::int32_t runVulkan( const EngineInvocation& ) override { ++calls; return code; }
			std::int32_t runCuda( const EngineInvocation& ) override { ++calls; return code; }
		std::int32_t prepareBuiltinFallback() override { return S_OK; }
		std::size_t outputUnits() const noexcept override { return count; }
	};
	auto readerFactory=[](int* destroyed) {
		CComObject<TestWhisperAudioReader>* raw=nullptr;
		CHECK(SUCCEEDED(CComObject<TestWhisperAudioReader>::CreateInstance(&raw)));
		if(!raw) return CComPtr<Whisper::iAudioReader>();
		raw->destroyed=destroyed; raw->AddRef();
		CComPtr<Whisper::iAudioReader> result; result.Attach(raw); return result;
	};
	auto preparationFactory=[](CComPtr<Whisper::iAudioReader>& reader,HRESULT openHr,bool& cancel,int& opens,int& sets,int& ticks) {
		EngineJobExecutionHost::Services s;
		s.openAudioFile=[&reader,openHr,&opens](const std::wstring&,CComPtr<Whisper::iAudioReader>& out) {
			++opens; if(FAILED(openHr)) return openHr; out=reader; return static_cast<HRESULT>(S_OK);
		};
		s.loadAudioFile=[](const std::wstring&,CComPtr<Whisper::iAudioBuffer>&){return static_cast<HRESULT>(E_NOTIMPL);};
		s.cancellationRequested=[&cancel](){return cancel;};
		s.setTranscriptFile=[&sets](CAtlFile&){++sets;};
		s.setProgressTicks=[&ticks](std::uint64_t){++ticks;};
		return s;
	};
	EngineExecutionConfiguration cfg;
	cfg.jobId=11901; cfg.inputPath=L"input.wav"; cfg.modelPath=L"medium.bin";
	cfg.engineChoice=EngineChoice::BuiltinWhisper; cfg.outputFormat=EngineOutputFormat::Text; cfg.useVulkan=false;
	TranscriptionJobExecutionServices::LegacyServicesFactory noLegacy;
	int destroyed=0,opens=0,sets=0,ticks=0,calls=0; bool cancel=false;
	auto reader=readerFactory(&destroyed); Observer observer;
	TranscriptionJobExecutionServices::EngineServicesFactory factory=[&](EngineJobExecutionHost::Prepared&,IEngineJobObserver&) {
		return std::unique_ptr<IEngineJobServices>(new EngineServices(calls,S_OK,7));
	};
	{
		TranscriptionJobExecutionServices service(cfg,CancellationToken(),preparationFactory(reader,S_OK,cancel,opens,sets,ticks),factory,noLegacy,observer,observer);
		CAtlFile output;
		CHECK(service.execute(output)==S_OK); CHECK(service.outputUnits()==7);
		CHECK(calls==1&&opens==1&&sets==1&&ticks==1);
		CHECK(observer.prepared==1&&observer.planned==1&&observer.results==1&&observer.units==7);
		CHECK(service.execute(output)==E_UNEXPECTED);
		reader.Release(); CHECK(destroyed==0);
	}
	CHECK(destroyed==1);

	// Cancellation after audio open prevents service creation and engine dispatch.
	{
		int o=0,s=0,t=0,factoryCalls=0,engineCalls=0; bool stop=false;
		auto r=readerFactory(nullptr); Observer obs;
		auto prep=preparationFactory(r,S_OK,stop,o,s,t);
		const auto open=prep.openAudioFile;
		prep.openAudioFile=[open,&stop](const std::wstring& p,CComPtr<Whisper::iAudioReader>& out){const HRESULT h=open(p,out);stop=true;return h;};
		TranscriptionJobExecutionServices::EngineServicesFactory never=[&](EngineJobExecutionHost::Prepared&,IEngineJobObserver&){
			++factoryCalls;return std::unique_ptr<IEngineJobServices>(new EngineServices(engineCalls,S_OK,4));};
		TranscriptionJobExecutionServices service(cfg,CancellationToken(),std::move(prep),never,noLegacy,obs,obs);
		CAtlFile output; CHECK(service.execute(output)==S_OK);
		CHECK(factoryCalls==0&&engineCalls==0&&obs.prepared==1&&obs.results==1&&obs.last.job.cancelled&&service.outputUnits()==0);
	}
	// Preparation failure is propagated before engine-service construction.
	{
		int o=0,s=0,t=0,engineCalls=0; bool stop=false; auto r=readerFactory(nullptr); Observer obs; int factoryCalls=0;
		TranscriptionJobExecutionServices::EngineServicesFactory never=[&](EngineJobExecutionHost::Prepared&,IEngineJobObserver&){
			++factoryCalls;return std::unique_ptr<IEngineJobServices>(new EngineServices(engineCalls,S_OK,3));};
		TranscriptionJobExecutionServices service(cfg,CancellationToken(),preparationFactory(r,E_ACCESSDENIED,stop,o,s,t),never,noLegacy,obs,obs);
		CAtlFile output; CHECK(service.execute(output)==E_ACCESSDENIED);
		CHECK(factoryCalls==0&&obs.prepFailed==1&&obs.prepStatus==E_ACCESSDENIED&&service.outputUnits()==0);
	}
	// Engine HRESULT failures are preserved and do not report output units.
	{
		int o=0,s=0,t=0,c=0; bool stop=false; auto r=readerFactory(nullptr); Observer obs;
		TranscriptionJobExecutionServices::EngineServicesFactory fail=[&](EngineJobExecutionHost::Prepared&,IEngineJobObserver&){
			return std::unique_ptr<IEngineJobServices>(new EngineServices(c,E_FAIL,9));};
		TranscriptionJobExecutionServices service(cfg,CancellationToken(),preparationFactory(r,S_OK,stop,o,s,t),fail,noLegacy,obs,obs);
		CAtlFile output; CHECK(service.execute(output)==E_FAIL);
		CHECK(c==1&&service.outputUnits()==0&&obs.results==1&&obs.last.job.code==E_FAIL);
	}
}



void testTranscriptionJobExecutionServicesFactory()
{
	using namespace WhisperDesktop;
	struct ModelSession final : IVulkanModelSession
	{
		HRESULT reloadModel( Whisper::iModel** model ) noexcept override
		{ if( model == nullptr ) return E_POINTER; *model = nullptr; return S_OK; }
		void releaseModel() noexcept override { }
		Whisper::iModel* currentModel() noexcept override { return nullptr; }
	} model;
	struct Observer final : IEngineJobObserver, ITranscriptionJobExecutionObserver
	{
		int plans = 0, prepared = 0, preparationFailures = 0, results = 0, exceptions = 0;
		bool cancelled = false;
		std::size_t outputUnits = 0;
		void onPlanned( const EnginePlan& ) override { ++plans; }
		void onEngineResult( const EngineJobUiResult& ) override { }
		void onPrepared( const EngineJobExecutionHost::Prepared& ) override { ++prepared; }
		void onPreparationFailed( HRESULT ) override { ++preparationFailures; }
		void onExecutionResult( const EngineJobExecutionHost::Result& result, std::size_t units ) override
		{ ++results; cancelled = result.job.cancelled; outputUnits = units; }
		void onExecutionException( HRESULT, const wchar_t* ) override { ++exceptions; }
	};

	std::atomic<bool> cancellationFlag{ true };
	CComObject<TestWhisperAudioReader>* rawReader = nullptr;
	CHECK( SUCCEEDED( CComObject<TestWhisperAudioReader>::CreateInstance( &rawReader ) ) );
	if( rawReader == nullptr ) return;
	int readerDestroyed = 0;
	rawReader->destroyed = &readerDestroyed;
	rawReader->AddRef();
	CComPtr<Whisper::iAudioReader> reader;
	reader.Attach( rawReader );

	CComObject<TestWhisperMediaFoundation>* rawMediaFoundation = nullptr;
	CHECK( SUCCEEDED( CComObject<TestWhisperMediaFoundation>::CreateInstance( &rawMediaFoundation ) ) );
	if( rawMediaFoundation == nullptr ) return;
	rawMediaFoundation->reader = reader.p;
	rawMediaFoundation->AddRef();
	CComPtr<Whisper::iMediaFoundation> mediaFoundation;
	mediaFoundation.Attach( rawMediaFoundation );

{
		VulkanJobServices jobServices( model, CancellationToken( cancellationFlag ), nullptr, 12001, 1, false );
		jobServices.setMediaFoundation( mediaFoundation );
		VulkanExecutionHost vulkanExecutionHost;
			CudaExecutionHost::Session cudaExecutionSession;
			TranscribeCudaExecutionHost::Session transcribeCudaExecutionSession;
		EngineExecutionConfiguration configuration;
		configuration.jobId = 12001;
		configuration.inputPath = L"factory-audio.wav";
		configuration.modelPath = L"factory-model.bin";
		configuration.engineChoice = EngineChoice::BuiltinWhisper;
		configuration.outputFormat = EngineOutputFormat::Text;
		Observer observer;
		auto services = TranscriptionJobExecutionServicesFactory::create(
				configuration, jobServices.cancellationToken(), vulkanExecutionHost,
				cudaExecutionSession, transcribeCudaExecutionSession, jobServices, observer, observer );
		CHECK( services != nullptr );
		CAtlFile output;
		CHECK( services->execute( output ) == S_OK );
		CHECK( rawMediaFoundation->openCalls == 1 );
		CHECK( observer.prepared == 1 && observer.results == 1 );
		CHECK( observer.preparationFailures == 0 && observer.exceptions == 0 && observer.plans == 0 );
		CHECK( observer.cancelled && observer.outputUnits == 0 && services->outputUnits() == 0 );
		CHECK( services->execute( output ) == E_UNEXPECTED );

		reader.Release();
		CHECK( readerDestroyed == 0 ); // Prepared state and the job-scoped audio host both retain the reader.
		services.reset();
		CHECK( readerDestroyed == 0 ); // The job-scoped VulkanJobServices owner outlives the execution service.
	}
	CHECK( readerDestroyed == 1 ); // Releasing the job context releases the final audio-reader owner.
}

void testTranscriptionJobComposition()
{
	using namespace WhisperDesktop;
	struct ModelSession final : IVulkanModelSession
	{
		int* destroyed;
		explicit ModelSession( int* value ) noexcept : destroyed( value ) { }
		~ModelSession() { ++*destroyed; }
		HRESULT reloadModel( Whisper::iModel** model ) noexcept override
		{ if( model == nullptr ) return E_POINTER; *model = nullptr; return S_OK; }
		void releaseModel() noexcept override { }
		Whisper::iModel* currentModel() noexcept override { return nullptr; }
	};
	struct ModelFactory final : IVulkanModelSessionFactory
	{
		int created = 0;
		int destroyed = 0;
		std::unique_ptr<IVulkanModelSession> create() override
		{
			++created;
			return std::unique_ptr<IVulkanModelSession>( new ModelSession( &destroyed ) );
		}
	};
	struct Observer final : IEngineJobObserver, ITranscriptionJobExecutionObserver
	{
		int prepared = 0, preparationFailures = 0, results = 0, exceptions = 0;
		bool cancelled = false;
		std::size_t outputUnits = 0;
		void onPlanned( const EnginePlan& ) override { }
		void onEngineResult( const EngineJobUiResult& ) override { }
		void onPrepared( const EngineJobExecutionHost::Prepared& ) override { ++prepared; }
		void onPreparationFailed( HRESULT ) override { ++preparationFailures; }
		void onExecutionResult( const EngineJobExecutionHost::Result& result, std::size_t units ) override
		{ ++results; cancelled = result.job.cancelled; outputUnits = units; }
		void onExecutionException( HRESULT, const wchar_t* ) override { ++exceptions; }
	};

	std::atomic<bool> cancellationFlag{ true };
	JobCoordinator coordinator;
	EngineExecutionConfiguration configuration;
	configuration.jobId = 12002;
	configuration.inputPath = L"composition-audio.wav";
	configuration.modelPath = L"composition-model.bin";
	configuration.engineChoice = EngineChoice::BuiltinWhisper;
	configuration.outputFormat = EngineOutputFormat::Text;
	configuration.language = 1;
	EngineExecutionContext executionContext( coordinator, configuration, CancellationToken( cancellationFlag ) );
	ModelFactory modelFactory;
	Observer observer;

	CComObject<TestWhisperAudioReader>* rawReader = nullptr;
	CHECK( SUCCEEDED( CComObject<TestWhisperAudioReader>::CreateInstance( &rawReader ) ) );
	if( rawReader == nullptr ) return;
	int readerDestroyed = 0;
	rawReader->destroyed = &readerDestroyed;
	rawReader->AddRef();
	CComPtr<Whisper::iAudioReader> reader;
	reader.Attach( rawReader );

	CComObject<TestWhisperMediaFoundation>* rawMediaFoundation = nullptr;
	CHECK( SUCCEEDED( CComObject<TestWhisperMediaFoundation>::CreateInstance( &rawMediaFoundation ) ) );
	if( rawMediaFoundation == nullptr ) return;
	rawMediaFoundation->reader = reader.p;
	rawMediaFoundation->AddRef();
	CComPtr<Whisper::iMediaFoundation> mediaFoundation;
	mediaFoundation.Attach( rawMediaFoundation );

	int legacyFactoryCalls = 0;
	TranscriptionJobComposition::LegacyServicesFactory legacyFactory =
		[&legacyFactoryCalls]( VulkanJobServices&, EngineJobExecutionHost::Prepared&, CAtlFile& )
		-> std::unique_ptr<ILegacyEngineJobServices>
		{ ++legacyFactoryCalls; return nullptr; };
	std::shared_ptr<TranscriptionReviewHost> reviewSnapshot;
	{
		TranscriptionJobComposition composition(
			modelFactory, executionContext, observer, observer, mediaFoundation, std::move( legacyFactory ) );
		CHECK( modelFactory.created == 1 && modelFactory.destroyed == 0 );
		reviewSnapshot = composition.reviewSnapshot();
		CHECK( reviewSnapshot != nullptr );
		CAtlFile output;
		CHECK( composition.services().execute( output ) == S_OK );
		CHECK( rawMediaFoundation->openCalls == 1 );
		CHECK( observer.prepared == 1 && observer.results == 1 );
		CHECK( observer.preparationFailures == 0 && observer.exceptions == 0 );
		CHECK( observer.cancelled && observer.outputUnits == 0 && composition.services().outputUnits() == 0 );
		CHECK( legacyFactoryCalls == 0 ); // Pre-cancellation prevents engine/legacy service creation.
		CHECK( composition.services().execute( output ) == E_UNEXPECTED );
		composition.jobServices().setTranscriptFile( output );
		CHECK( composition.jobServices().hasTranscriptFile() );
		composition.clearTranscriptFile();
		CHECK( !composition.jobServices().hasTranscriptFile() );
		composition.jobServices().setTranscriptFile( output );
		CHECK( composition.jobServices().hasTranscriptFile() );
		composition.releaseResources( false );
		CHECK( !composition.jobServices().hasTranscriptFile() );
		composition.releaseResources( true ); // idempotent; the first release outcome wins.

		reader.Release();
		CHECK( readerDestroyed == 0 ); // Composition still owns the job-scoped audio context.
	}
	CHECK( readerDestroyed == 1 ); // Services are destroyed before VulkanJobContext releases its reader.
	CHECK( modelFactory.destroyed == 1 ); // VulkanJobContext destroys job services before the model session.
	CHECK( reviewSnapshot != nullptr ); // The UI may retain the shared review snapshot after job teardown.
	reviewSnapshot.reset();
}



void testHeadlessModelPathAndWindowsValidation()
{
	using namespace WhisperDesktop;
	TempDirectory temp;
	CHECK( temp.create() );
	if( temp.path.empty() ) return;

	const std::wstring input = temp.file( L"input.wav" );
	const std::wstring model = temp.file( L"override.gguf" );
	const std::wstring vad = temp.file( L"silero_vad.onnx" );
	const std::wstring output = temp.file( L"output.srt" );
	const std::wstring hardLink = temp.file( L"input-hardlink.wav" );
	const std::vector<float> silentAudio( 16000, 0.0f );
	CHECK( SUCCEEDED( VulkanAudioInput::Host::writeWavFromPcm(
		input, silentAudio.data(), silentAudio.size() ) ) );
	CHECK( writeFile( model, "model" ) );
	CHECK( writeFile( vad, "vad" ) );

	const auto valid = HeadlessWindowsPathValidation::validate(
		input, output, model, vad, true, false );
	CHECK( SUCCEEDED( valid.status ) );
	CHECK( !valid.inputPath.empty() && !valid.modelPath.empty() && !valid.vadModelPath.empty() );
	// The canonical paths remain compatible with Media Foundation's URL-based
	// reader; its CreateFromURL API rejects the extended \\?\ prefix (0x80070035).
	CHECK( valid.inputPath.rfind( L"\\\\?\\", 0 ) != 0 );
	CHECK( valid.modelPath.rfind( L"\\\\?\\", 0 ) != 0 );
	CHECK( valid.vadModelPath.rfind( L"\\\\?\\", 0 ) != 0 );
	CHECK( valid.outputPath.rfind( L"\\\\?\\", 0 ) != 0 );
	CHECK( !valid.outputExists );

	// Verify the exact canonical input path can be opened by Media Foundation.
	// MFCreateSourceReaderFromURL rejects an extended \\?\ path with
	// HRESULT_FROM_WIN32(ERROR_BAD_NETPATH), which used to break every headless job.
	const HRESULT mfStartup = MFStartup( MF_VERSION, MFSTARTUP_FULL );
	CHECK( SUCCEEDED( mfStartup ) );
	if( SUCCEEDED( mfStartup ) )
	{
		CComPtr<IMFSourceReader> sourceReader;
		CHECK( SUCCEEDED( MFCreateSourceReaderFromURL(
			valid.inputPath.c_str(), nullptr, &sourceReader ) ) );
		CHECK( sourceReader != nullptr );
		sourceReader.Release();
		MFShutdown();
	}

	// The WTL-free policy updates the same path/size/found fields consumed by
	// AppStateVulkanModelSession without importing the GUI AppState implementation.
	struct ModelSource
	{
		std::wstring path;
		std::uint64_t sizeInBytes = 0;
		bool found = false;
		int implementation = 17;
	};
	ModelSource modelSource;
	CHECK( SUCCEEDED( HeadlessModelPathPolicy::applyValidatedPath( modelSource, valid.modelPath ) ) );
	CHECK( modelSource.path == valid.modelPath );
	CHECK( modelSource.found && modelSource.sizeInBytes == 5 );
	CHECK( modelSource.implementation == 17 );

	CHECK( writeFile( output, "existing transcript" ) );
	const auto conflict = HeadlessWindowsPathValidation::validate(
		input, output, model, vad, true, false );
	CHECK( conflict.status == HRESULT_FROM_WIN32( ERROR_FILE_EXISTS ) );
	const auto replace = HeadlessWindowsPathValidation::validate(
		input, output, model, vad, true, true );
	CHECK( SUCCEEDED( replace.status ) && replace.outputExists );

	CHECK( CreateHardLinkW( hardLink.c_str(), input.c_str(), nullptr ) );
	const auto hardLinkAlias = HeadlessWindowsPathValidation::validate(
		input, hardLink, model, vad, true, true );
	CHECK( hardLinkAlias.status == HRESULT_FROM_WIN32( ERROR_INVALID_PARAMETER ) );

	const auto missingInput = HeadlessWindowsPathValidation::validate(
		temp.file( L"missing.wav" ), output, model, vad, true, true );
	CHECK( FAILED( missingInput.status ) );
	const auto missingModel = HeadlessWindowsPathValidation::validate(
		input, output, temp.file( L"missing-model.bin" ), vad, true, true );
	CHECK( FAILED( missingModel.status ) );
	const auto missingVad = HeadlessWindowsPathValidation::validate(
		input, output, model, temp.file( L"missing-vad.onnx" ), true, true );
	CHECK( FAILED( missingVad.status ) );
}

void testHeadlessCancellationGateLifetime()
{
	using namespace WhisperDesktop;
	struct BlockingTarget final : IHeadlessCancellationTarget
	{
		std::mutex mutex;
		std::condition_variable changed;
		bool entered = false;
		bool release = false;
		int calls = 0;
		bool requestCancellation() noexcept override
		{
			std::unique_lock<std::mutex> lock( mutex );
			++calls;
			entered = true;
			changed.notify_all();
			changed.wait( lock, [&]() { return release; } );
			return true;
		}
	};

	HeadlessCancellationGate gate;
	BlockingTarget target;
	CHECK( gate.publish( target ) );
	std::atomic<bool> callbackAccepted{ false };
	std::thread callback( [&]() { callbackAccepted.store( gate.requestCancellation(), std::memory_order_release ); } );
	{
		std::unique_lock<std::mutex> lock( target.mutex );
		CHECK( target.changed.wait_for( lock, std::chrono::seconds( 3 ), [&]() { return target.entered; } ) );
	}

	std::atomic<bool> clearStarted{ false };
	std::atomic<bool> clearFinished{ false };
	std::thread teardown( [&]()
	{
		clearStarted.store( true, std::memory_order_release );
		gate.clear();
		clearFinished.store( true, std::memory_order_release );
	} );
	while( !clearStarted.load( std::memory_order_acquire ) ) std::this_thread::yield();
	Sleep( 25 );
	CHECK( !clearFinished.load( std::memory_order_acquire ) );

	{
		std::lock_guard<std::mutex> lock( target.mutex );
		target.release = true;
	}
	target.changed.notify_all();
	callback.join();
	teardown.join();
	CHECK( callbackAccepted.load( std::memory_order_acquire ) );
	CHECK( target.calls == 1 && clearFinished.load( std::memory_order_acquire ) );
	CHECK( !gate.requestCancellation() );
	CHECK( gate.publish( target ) );
	gate.clear();
}

void testHeadlessTranscriptionJobExecution()
{
	using namespace WhisperDesktop;
	struct ModelSession final : IVulkanModelSession
	{
		int* destroyed;
		explicit ModelSession( int* value ) noexcept : destroyed( value ) { }
		~ModelSession() { ++*destroyed; }
		HRESULT reloadModel( Whisper::iModel** model ) noexcept override
		{ if( model == nullptr ) return E_POINTER; *model = nullptr; return S_OK; }
		void releaseModel() noexcept override { }
		Whisper::iModel* currentModel() noexcept override { return nullptr; }
	};
	struct ModelFactory final : IVulkanModelSessionFactory
	{
		int created = 0;
		int destroyed = 0;
		std::unique_ptr<IVulkanModelSession> create() override
		{
			++created;
			return std::unique_ptr<IVulkanModelSession>( new ModelSession( &destroyed ) );
		}
	};
	struct EngineServices final : IEngineJobServices
	{
		int& calls;
		HRESULT result;
		std::function<void()> beforeReturn;
		EngineServices( int& count, HRESULT status, std::function<void()> callback = {} )
			: calls( count ), result( status ), beforeReturn( std::move( callback ) ) { }
		std::int32_t runBuiltinWhisper( const EngineInvocation& ) override
		{ ++calls; if( beforeReturn ) beforeReturn(); return result; }
		std::int32_t runVulkan( const EngineInvocation& ) override
		{ ++calls; if( beforeReturn ) beforeReturn(); return result; }
		std::int32_t runCuda( const EngineInvocation& ) override
		{ ++calls; if( beforeReturn ) beforeReturn(); return result; }
		std::int32_t prepareBuiltinFallback() override { return S_OK; }
		std::size_t outputUnits() const noexcept override { return 1; }
	};
	auto makeAudio = []( CComPtr<Whisper::iAudioReader>& reader,
		CComPtr<Whisper::iMediaFoundation>& mediaFoundation,
		CComObject<TestWhisperAudioReader>*& rawReader,
		CComObject<TestWhisperMediaFoundation>*& rawMediaFoundation ) -> bool
	{
		if( FAILED( CComObject<TestWhisperAudioReader>::CreateInstance( &rawReader ) ) || rawReader == nullptr )
			return false;
		rawReader->AddRef();
		reader.Attach( rawReader );
		if( FAILED( CComObject<TestWhisperMediaFoundation>::CreateInstance( &rawMediaFoundation ) ) || rawMediaFoundation == nullptr )
			return false;
		rawMediaFoundation->reader = reader.p;
		rawMediaFoundation->AddRef();
		mediaFoundation.Attach( rawMediaFoundation );
		return true;
	};
	auto configuration = []( std::uint64_t id )
	{
		EngineExecutionConfiguration value;
		value.jobId = id;
		value.inputPath = L"headless-input.wav";
		value.modelPath = L"headless-model.bin";
		value.engineChoice = EngineChoice::BuiltinWhisper;
		value.outputFormat = EngineOutputFormat::None;
		return value;
	};

	// Complete no-output execution uses the same WTL-free job graph without TranscribeDlg.
	{
		JobCoordinator coordinator;
		const JobHandle job = coordinator.beginJob();
		CHECK( job && coordinator.transition( job.id, JobState::Running ) );
		ModelFactory modelFactory;
		CComPtr<Whisper::iAudioReader> reader;
		CComPtr<Whisper::iMediaFoundation> mediaFoundation;
		CComObject<TestWhisperAudioReader>* rawReader = nullptr;
		CComObject<TestWhisperMediaFoundation>* rawMediaFoundation = nullptr;
		CHECK( makeAudio( reader, mediaFoundation, rawReader, rawMediaFoundation ) );
		int engineCalls = 0;
		TranscriptionJobExecutionServices::EngineServicesFactory factory =
			[&]( EngineJobExecutionHost::Prepared&, IEngineJobObserver& )
			-> std::unique_ptr<IEngineJobServices>
			{ return std::unique_ptr<IEngineJobServices>( new EngineServices( engineCalls, S_OK ) ); };
		{
			HeadlessTranscriptionJobExecution execution(
				coordinator, configuration( job.id ), job.cancellation,
				modelFactory, mediaFoundation, {}, std::move( factory ) );
			const RunnerResult result = execution.run();
			CHECK( result.status == RunnerStatus::Completed && result.code == S_OK );
			CHECK( engineCalls == 1 && rawMediaFoundation->openCalls == 1 );
			CHECK( execution.executionResult().hasPlan );
			CHECK( execution.executionResult().hasExecutionResult );
			CHECK( execution.transactionResult().resourcesReleased );
			CHECK( !result.transcriptPublished );
			CHECK( execution.run().status == RunnerStatus::Failed );
		}
		CHECK( modelFactory.created == 1 && modelFactory.destroyed == 1 );
	}

	// Engine failure leaves an existing destination byte-for-byte intact.
	{
		TempDirectory temp;
		const std::wstring destination = temp.file( L"headless-existing.srt" );
		CHECK( writeFile( destination, "preserve existing transcript" ) );
		JobCoordinator coordinator;
		const JobHandle job = coordinator.beginJob();
		CHECK( job && coordinator.transition( job.id, JobState::Running ) );
		ModelFactory modelFactory;
		CComPtr<Whisper::iAudioReader> reader;
		CComPtr<Whisper::iMediaFoundation> mediaFoundation;
		CComObject<TestWhisperAudioReader>* rawReader = nullptr;
		CComObject<TestWhisperMediaFoundation>* rawMediaFoundation = nullptr;
		CHECK( makeAudio( reader, mediaFoundation, rawReader, rawMediaFoundation ) );
		int engineCalls = 0;
		TranscriptionJobExecutionServices::EngineServicesFactory factory =
			[&]( EngineJobExecutionHost::Prepared&, IEngineJobObserver& )
			-> std::unique_ptr<IEngineJobServices>
			{ return std::unique_ptr<IEngineJobServices>( new EngineServices( engineCalls, E_FAIL ) ); };
		EngineExecutionConfiguration cfg = configuration( job.id );
		cfg.outputFormat = EngineOutputFormat::SubRip;
		cfg.outputPath = destination;
		cfg.finalOutputPath = destination;
		cfg.replaceExistingOutput = false;
		{
			HeadlessTranscriptionJobExecution execution(
				coordinator, std::move( cfg ), job.cancellation,
				modelFactory, mediaFoundation, {}, std::move( factory ) );
			const RunnerResult result = execution.run();
			CHECK( result.status == RunnerStatus::Failed && result.code == E_FAIL );
			CHECK( engineCalls == 1 && execution.transactionResult().resourcesReleased );
		}
		std::string content;
		CHECK( readFile( destination, content ) && content == "preserve existing transcript" );
	}

	// Cancellation requested by the running engine callback wins before publication.
	{
		TempDirectory temp;
		const std::wstring destination = temp.file( L"headless-cancel-during-run.srt" );
		CHECK( writeFile( destination, "preserve during cancellation" ) );
		JobCoordinator coordinator;
		const JobHandle job = coordinator.beginJob();
		CHECK( job && coordinator.transition( job.id, JobState::Running ) );
		ModelFactory modelFactory;
		CComPtr<Whisper::iAudioReader> reader;
		CComPtr<Whisper::iMediaFoundation> mediaFoundation;
		CComObject<TestWhisperAudioReader>* rawReader = nullptr;
		CComObject<TestWhisperMediaFoundation>* rawMediaFoundation = nullptr;
		CHECK( makeAudio( reader, mediaFoundation, rawReader, rawMediaFoundation ) );
		int engineCalls = 0;
		bool cancelAccepted = false;
		HeadlessTranscriptionJobExecution* activeExecution = nullptr;
		TranscriptionJobExecutionServices::EngineServicesFactory factory =
			[&]( EngineJobExecutionHost::Prepared&, IEngineJobObserver& )
			-> std::unique_ptr<IEngineJobServices>
			{
				return std::unique_ptr<IEngineJobServices>( new EngineServices( engineCalls, S_OK, [&]()
				{ cancelAccepted = activeExecution != nullptr && activeExecution->requestCancellation(); } ) );
			};
		EngineExecutionConfiguration cfg = configuration( job.id );
		cfg.outputFormat = EngineOutputFormat::SubRip;
		cfg.outputPath = destination;
		cfg.finalOutputPath = destination;
		{
			HeadlessTranscriptionJobExecution execution(
				coordinator, std::move( cfg ), job.cancellation,
				modelFactory, mediaFoundation, {}, std::move( factory ) );
			activeExecution = &execution;
			const RunnerResult result = execution.run();
			CHECK( cancelAccepted && result.status == RunnerStatus::Stopped );
			CHECK( engineCalls == 1 && !result.transcriptPublished );
			CHECK( execution.transactionResult().resourcesReleased );
		}
		std::string content;
		CHECK( readFile( destination, content ) && content == "preserve during cancellation" );
	}

	// Pre-dispatch cancellation never creates engine services and preserves output.
	{
		TempDirectory temp;
		const std::wstring destination = temp.file( L"headless-cancelled.srt" );
		CHECK( writeFile( destination, "preserve on cancellation" ) );
		JobCoordinator coordinator;
		const JobHandle job = coordinator.beginJob();
		CHECK( job && coordinator.transition( job.id, JobState::Running ) );
		CHECK( coordinator.requestCancel( job.id ) );
		ModelFactory modelFactory;
		CComPtr<Whisper::iAudioReader> reader;
		CComPtr<Whisper::iMediaFoundation> mediaFoundation;
		CComObject<TestWhisperAudioReader>* rawReader = nullptr;
		CComObject<TestWhisperMediaFoundation>* rawMediaFoundation = nullptr;
		CHECK( makeAudio( reader, mediaFoundation, rawReader, rawMediaFoundation ) );
		int factoryCalls = 0;
		TranscriptionJobExecutionServices::EngineServicesFactory factory =
			[&]( EngineJobExecutionHost::Prepared&, IEngineJobObserver& )
			-> std::unique_ptr<IEngineJobServices>
			{ ++factoryCalls; return std::unique_ptr<IEngineJobServices>( new EngineServices( factoryCalls, S_OK ) ); };
		EngineExecutionConfiguration cfg = configuration( job.id );
		cfg.outputFormat = EngineOutputFormat::SubRip;
		cfg.outputPath = destination;
		cfg.finalOutputPath = destination;
		{
			HeadlessTranscriptionJobExecution execution(
				coordinator, std::move( cfg ), job.cancellation,
				modelFactory, mediaFoundation, {}, std::move( factory ) );
			const RunnerResult result = execution.run();
			CHECK( result.status == RunnerStatus::Stopped && !result.transcriptPublished );
			CHECK( factoryCalls == 0 && execution.transactionResult().resourcesReleased );
		}
		std::string content;
		CHECK( readFile( destination, content ) && content == "preserve on cancellation" );
	}
}


void testVulkanJobExecutionHost()
{
	using namespace WhisperDesktop;

	CComObject<TestWhisperAudioReader>* rawReader = nullptr;
	CHECK( SUCCEEDED( CComObject<TestWhisperAudioReader>::CreateInstance( &rawReader ) ) );
	if( rawReader == nullptr )
		return;
	rawReader->AddRef();
	CComPtr<Whisper::iAudioReader> reader;
	reader.Attach( rawReader );

	CComObject<TestWhisperAudioBuffer>* rawBuffer = nullptr;
	CHECK( SUCCEEDED( CComObject<TestWhisperAudioBuffer>::CreateInstance( &rawBuffer ) ) );
	if( rawBuffer == nullptr )
		return;
	rawBuffer->AddRef();
	CComPtr<Whisper::iAudioBuffer> fullBuffer;
	fullBuffer.Attach( rawBuffer );

	EngineExecutionConfiguration configuration;
	configuration.jobId = 11201;
	configuration.inputPath = L"source.wav";
	configuration.modelPath = L"model.gguf";
	configuration.vadModelPath = L"silero_vad.onnx";
	configuration.finalOutputPath = L"final.srt";
	configuration.language = 0x006e65u;
	configuration.outputFormat = EngineOutputFormat::SubRipWords;
	configuration.vulkanOptions.classicThreads = 3;
	configuration.vulkanOptions.classicDevice = 4;
	configuration.vulkanOptions.ggufThreads = 5;
	configuration.vulkanOptions.ggufDevice = 7;
	configuration.useVad = true;
	configuration.verifyAudio = false;
	configuration.translate = true;

	constexpr std::int64_t durationTicks = 123456789;
	const auto request = VulkanJobExecutionHost::buildRequest(
		configuration, durationTicks, reader.p, fullBuffer.p );
	CHECK( request.applicationDirectory.empty() );
	CHECK( request.modelPath == configuration.modelPath );
	CHECK( request.sourcePath == configuration.inputPath );
	CHECK( request.finalOutputPath == configuration.finalOutputPath );
	CHECK( request.vadModelPath == configuration.vadModelPath );
	CHECK( request.durationTicks == durationTicks );
	CHECK( request.audioReader == reader.p );
	CHECK( request.originalPcm == fullBuffer->getPcmMono() );
	CHECK( request.originalSampleCount == fullBuffer->countSamples() );
	CHECK( request.vadEnabled == configuration.useVad );
	CHECK( request.verifyAudio == configuration.verifyAudio );
	CHECK( request.translate == configuration.translate );
	CHECK( request.language == configuration.language );
	CHECK( request.outputFormatValue == static_cast<int>( configuration.outputFormat ) );
	CHECK( request.classicThreads == configuration.vulkanOptions.classicThreads );
	CHECK( request.classicDevice == configuration.vulkanOptions.classicDevice );
	CHECK( request.ggufThreads == configuration.vulkanOptions.ggufThreads );
	CHECK( request.ggufDevice == configuration.vulkanOptions.ggufDevice );
	CHECK( request.jobId == configuration.jobId );
	CHECK( request.format == VulkanOutputCoordinator::OutputFormat::SubRipWords );

	struct FormatCase
	{
		EngineOutputFormat input;
		VulkanOutputCoordinator::OutputFormat expected;
	};
	const FormatCase formats[] =
	{
		{ EngineOutputFormat::None, VulkanOutputCoordinator::OutputFormat::None },
		{ EngineOutputFormat::Text, VulkanOutputCoordinator::OutputFormat::Text },
		{ EngineOutputFormat::TextTimestamps, VulkanOutputCoordinator::OutputFormat::TextTimestamps },
		{ EngineOutputFormat::SubRip, VulkanOutputCoordinator::OutputFormat::SubRip },
		{ EngineOutputFormat::WebVtt, VulkanOutputCoordinator::OutputFormat::WebVtt },
		{ EngineOutputFormat::SubRipWords, VulkanOutputCoordinator::OutputFormat::SubRipWords }
	};
	for( const auto& item : formats )
	{
		configuration.outputFormat = item.input;
		CHECK( VulkanJobExecutionHost::buildRequest(
			configuration, durationTicks, reader.p, fullBuffer.p ).format == item.expected );
	}

	const auto services = VulkanJobExecutionHost::makeServices();
	CHECK( static_cast<bool>( services.audioPreparation.detectSpeech ) );
	std::atomic<bool> cancellationFlag{ false };
	const CancellationToken cancellation( cancellationFlag );
	const int callsBefore = g_testDetectSileroSpeechCalls.load();
	const float sample = 0.25f;
	std::vector<SpeechRegion> regions;
	std::wstring error;
	CHECK( services.audioPreparation.detectSpeech(
		L"silero_vad.onnx", &sample, 1, regions, error, cancellation ) == E_NOTIMPL );
	CHECK( g_testDetectSileroSpeechCalls.load() == callsBefore + 1 );
	CHECK( g_testDetectSileroSpeechCancellation == cancellation.nativeFlag() );
}


void testVulkanJobServices( const TempDirectory& temp )
	{
		struct ModelSession final : WhisperDesktop::IVulkanModelSession
		{
			int reloads = 0, releases = 0;
			bool loaded = true;
			HRESULT reloadModel( Whisper::iModel** model ) noexcept override
			{ if( model == nullptr ) return E_POINTER; *model = nullptr; ++reloads; return S_OK; }
			void releaseModel() noexcept override { ++releases; }
			Whisper::iModel* currentModel() noexcept override
			{ return loaded ? reinterpret_cast<Whisper::iModel*>( 1 ) : nullptr; }
		} model;
		struct Events final : WhisperDesktop::IEngineExecutionEvents
		{
			WhisperDesktop::EngineExecutionStage stage = WhisperDesktop::EngineExecutionStage::Starting;
			std::uint64_t stageJobId = 0;
			double progress = 0;
			std::int32_t onNewSegments( Whisper::iContext*, std::uint32_t ) noexcept override { return 0; }
			std::int32_t onProgress( double value ) noexcept override { progress = value; return 0; }
			WhisperDesktop::EngineExecutionState executionState() const noexcept override
			{ return WhisperDesktop::EngineExecutionState::Running; }
			void onStage( WhisperDesktop::EngineExecutionStage value, std::uint64_t id ) noexcept override
			{ stage = value; stageJobId = id; }
		} events;
		struct RefProbe final : IUnknown
		{
			ULONG references = 1;
			HRESULT STDMETHODCALLTYPE QueryInterface( REFIID, void** value ) override
			{ if( value == nullptr ) return E_POINTER; *value = nullptr; return E_NOINTERFACE; }
			ULONG STDMETHODCALLTYPE AddRef() override { return ++references; }
			ULONG STDMETHODCALLTYPE Release() override { return --references; }
		} reader, buffer;
		std::atomic<bool> cancelled{ false };
		std::shared_ptr<WhisperDesktop::TranscriptionReviewHost> retainedReview;
		{
			WhisperDesktop::VulkanJobServices services( model, WhisperDesktop::CancellationToken( cancelled ), &events, 77, 1, false );
			retainedReview = services.reviewSnapshot();
			CHECK( retainedReview != nullptr );
			services.setAudioOwners( &reader, &buffer );
			CHECK( reader.references == 2 && buffer.references == 2 );
			const std::wstring transcriptPath = temp.file( L"vulkan-job-services-output.srt" );
			CAtlFile transcriptFile;
			CHECK( SUCCEEDED( transcriptFile.Create(
				transcriptPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ, CREATE_ALWAYS ) ) );
			services.setTranscriptFile( transcriptFile );
			auto execution = services.executionServices();
			CHECK( execution.releaseWhisperModel() == S_OK && model.releases == 1 );
			CHECK( execution.restoreWhisperModel() == S_OK && model.reloads == 1 );
			// With no built-in model loaded, restore is a no-op success:
			// external-only runs must not reload (or fail on) a model they never had.
			model.loaded = false;
			auto externalOnly = services.executionServices();
			CHECK( externalOnly.releaseWhisperModel() == S_OK && model.releases == 2 );
			CHECK( externalOnly.restoreWhisperModel() == S_OK && model.reloads == 1 );
			if( execution.onLoading ) execution.onLoading();
			if( execution.onProgress ) execution.onProgress( 0.25 );
			CHECK( events.stage == WhisperDesktop::EngineExecutionStage::LoadingEngine );
			CHECK( events.stageJobId == 77 && events.progress == 0.25 );
			auto output = services.outputServices();
			CHECK( output.reviewServices == retainedReview.get() );
			const std::vector<WhisperDesktop::TranscriptModel::Cue> modelCues{
				{ 0, 10'000'000, "job-scoped transcript writer" } };
			CHECK( output.writeTranscript( modelCues, WhisperDesktop::VulkanOutputCoordinator::OutputFormat::SubRip ) == S_OK );
			transcriptFile.Close();
			std::string serialized;
			CHECK( readFile( transcriptPath, serialized ) );
			CHECK( serialized.find( "job-scoped transcript writer" ) != std::string::npos );
			CHECK( output.writeTranscript( modelCues, WhisperDesktop::VulkanOutputCoordinator::OutputFormat::SubRip ) == E_HANDLE );
			CHECK( output.writeTranscript( modelCues, WhisperDesktop::VulkanOutputCoordinator::OutputFormat::SubRipWords ) == E_INVALIDARG );

			const std::wstring segmentPath = temp.file( L"vulkan-job-services-segments.srt" );
			CAtlFile segmentFile;
			CHECK( SUCCEEDED( segmentFile.Create(
				segmentPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ, CREATE_ALWAYS ) ) );
			services.setTranscriptFile( segmentFile );
			Whisper::sSegment segment{};
			segment.text = "segment writer";
			segment.time.begin.ticks = 0;
			segment.time.end.ticks = 10'000'000;
			CHECK( services.writeSegments( &segment, 1, WhisperDesktop::TranscriptSerializer::Format::SubRip ) == S_OK );
			segmentFile.Close();
			std::string segmentBytes;
			CHECK( readFile( segmentPath, segmentBytes ) );
			CHECK( segmentBytes.find( "segment writer" ) != std::string::npos );

			const std::wstring wordPath = temp.file( L"vulkan-job-services-words.srt" );
			CAtlFile wordFile;
			CHECK( SUCCEEDED( wordFile.Create(
				wordPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ, CREATE_ALWAYS ) ) );
			services.setTranscriptFile( wordFile );
			Whisper::sToken token{};
			token.text = " word";
			token.time.begin.ticks = 0;
			token.time.end.ticks = 10'000'000;
			token.timeDtwStart.ticks = 0;
			token.timeDtw.ticks = 10'000'000;
			token.vlen = 1.0f;
			segment.firstToken = 0;
			segment.countTokens = 1;
			CHECK( services.writeWordSegments( &segment, 1, &token ) == S_OK );
			wordFile.Close();
			std::string wordBytes;
			CHECK( readFile( wordPath, wordBytes ) );
			CHECK( wordBytes.find( "word" ) != std::string::npos );
			if( output.reportVerifyingStage ) output.reportVerifyingStage();
			CHECK( events.stage == WhisperDesktop::EngineExecutionStage::VerifyingAudio );
			CHECK( !output.cancellation.requested() );
			cancelled.store( true, std::memory_order_release );
			CHECK( output.cancellation.requested() );
		}
		CHECK( retainedReview != nullptr );
		CHECK( reader.references == 1 && buffer.references == 1 );
	}

	void testVulkanJobExecutorExecutionGate()
	{
		std::atomic<bool> cancellationFlag{ false };
		WhisperDesktop::CancellationToken cancellation( cancellationFlag );
		WhisperDesktop::VulkanJobExecutor::Result result;
		WhisperDesktop::VulkanExecutionResult execution;
		execution.outputCode = S_OK;

		CHECK( WhisperDesktop::VulkanJobExecutor::classifyExecution(
			execution, cancellation, result ) == WhisperDesktop::VulkanJobExecutor::Outcome::Succeeded );

		execution = WhisperDesktop::VulkanExecutionResult{};
		execution.processCode = S_FALSE;
		execution.diagnosticTail.push_back( "callback aborted" );
		result = WhisperDesktop::VulkanJobExecutor::Result{};
		CHECK( WhisperDesktop::VulkanJobExecutor::classifyExecution(
			execution, cancellation, result ) == WhisperDesktop::VulkanJobExecutor::Outcome::Failed );
		CHECK( result.code == E_ABORT );
		CHECK( result.errorMessage.find( L"callback" ) != std::wstring::npos );

		execution = WhisperDesktop::VulkanExecutionResult{};
		execution.processCode = E_ACCESSDENIED;
		result = WhisperDesktop::VulkanJobExecutor::Result{};
		CHECK( WhisperDesktop::VulkanJobExecutor::classifyExecution(
			execution, cancellation, result ) == WhisperDesktop::VulkanJobExecutor::Outcome::Failed );
		CHECK( result.code == E_ACCESSDENIED );

		execution = WhisperDesktop::VulkanExecutionResult{};
		execution.exitCode = 7;
		result = WhisperDesktop::VulkanJobExecutor::Result{};
		CHECK( WhisperDesktop::VulkanJobExecutor::classifyExecution(
			execution, cancellation, result ) == WhisperDesktop::VulkanJobExecutor::Outcome::Failed );
		CHECK( result.code == E_FAIL );

		execution = WhisperDesktop::VulkanExecutionResult{};
		execution.chunkedInput = true;
		execution.chunkCode = S_FALSE;
		execution.skipReason = L"chunk mode unsupported";
		result = WhisperDesktop::VulkanJobExecutor::Result{};
		CHECK( WhisperDesktop::VulkanJobExecutor::classifyExecution(
			execution, cancellation, result ) == WhisperDesktop::VulkanJobExecutor::Outcome::Unsupported );
		CHECK( result.code == S_FALSE );
		CHECK( result.skipReason == L"chunk mode unsupported" );

		execution = WhisperDesktop::VulkanExecutionResult{};
		execution.chunkedInput = true;
		execution.chunkCode = E_ACCESSDENIED;
		result = WhisperDesktop::VulkanJobExecutor::Result{};
		CHECK( WhisperDesktop::VulkanJobExecutor::classifyExecution(
			execution, cancellation, result ) == WhisperDesktop::VulkanJobExecutor::Outcome::Failed );
		CHECK( result.code == E_ACCESSDENIED );

		execution = WhisperDesktop::VulkanExecutionResult{};
		execution.outputCode = S_OK;
		result = WhisperDesktop::VulkanJobExecutor::Result{};
		CHECK( WhisperDesktop::VulkanJobExecutor::classifyExecution(
			execution, cancellation, result ) == WhisperDesktop::VulkanJobExecutor::Outcome::Succeeded );

		execution.outputCode = E_ACCESSDENIED;
		result = WhisperDesktop::VulkanJobExecutor::Result{};
		CHECK( WhisperDesktop::VulkanJobExecutor::classifyExecution(
			execution, cancellation, result ) == WhisperDesktop::VulkanJobExecutor::Outcome::Failed );
		CHECK( result.code == E_ACCESSDENIED );

		cancellationFlag.store( true, std::memory_order_relaxed );
		execution = WhisperDesktop::VulkanExecutionResult{};
		execution.stopped = true;
		result = WhisperDesktop::VulkanJobExecutor::Result{};
		CHECK( WhisperDesktop::VulkanJobExecutor::classifyExecution(
			execution, cancellation, result ) == WhisperDesktop::VulkanJobExecutor::Outcome::Cancelled );
		CHECK( result.code == S_OK );
	}

	void testVulkanJobExecutorPreflight( const TempDirectory& temp )
	{
		struct ModelSession final : WhisperDesktop::IVulkanModelSession
		{
			HRESULT reloadModel( Whisper::iModel** model ) noexcept override
			{ if( model == nullptr ) return E_POINTER; *model = nullptr; return S_OK; }
			void releaseModel() noexcept override { }
			Whisper::iModel* currentModel() noexcept override { return nullptr; }
		} model;
		std::atomic<bool> cancelled{ false };
		WhisperDesktop::VulkanJobServices services( model, WhisperDesktop::CancellationToken( cancelled ), nullptr, 9101, 1, false );
		WhisperDesktop::VulkanExecutionHost executionHost;
		const std::wstring stagingPath = temp.file( L"unsupported-output-staging.srt" );
		CAtlFile stagingFile;
		CHECK( SUCCEEDED( stagingFile.Create(
			stagingPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ, CREATE_ALWAYS ) ) );
		services.setTranscriptFile( stagingFile );
		const std::wstring modelPath = temp.file( L"unsupported-model-header.bin" );
		CHECK( writeFile( modelPath, "xxxx" ) );
		WhisperDesktop::VulkanJobExecutor::Request request;
		request.modelPath = modelPath;
		request.format = WhisperDesktop::VulkanOutputCoordinator::OutputFormat::SubRip;
		WhisperDesktop::VulkanJobExecutor::Result result;
		CHECK( WhisperDesktop::VulkanJobExecutor::run(
			request, executionHost, services, WhisperDesktop::VulkanJobExecutor::Services{}, result ) == S_FALSE );
		CHECK( result.outcome == WhisperDesktop::VulkanJobExecutor::Outcome::Unsupported );
		CHECK( result.skipReason == L"unknown model header" );
		ULONGLONG stagingSize = 0;
		CHECK( SUCCEEDED( stagingFile.GetSize( stagingSize ) ) );
		CHECK( stagingSize == 0 );

		// A CUDA backend must be rejected before the Vulkan host opens/parses a
		// model or can report Vulkan execution; CUDA has dedicated engine hosts.
		request.backend = WhisperDesktop::EngineBackend::ComputeBackend::Cuda;
		request.modelPath = temp.file( L"must-not-open-cuda-model.bin" );
		result = WhisperDesktop::VulkanJobExecutor::Result{};
		CHECK( WhisperDesktop::VulkanJobExecutor::run(
			request, executionHost, services, WhisperDesktop::VulkanJobExecutor::Services{}, result ) == S_FALSE );
		CHECK( result.outcome == WhisperDesktop::VulkanJobExecutor::Outcome::Unsupported );
		CHECK( result.skipReason == L"CUDA jobs must use their dedicated CUDA execution host; Vulkan parsing and CPU fallback are prohibited." );
		CHECK( !result.usedVulkan );
		CHECK( SUCCEEDED( stagingFile.GetSize( stagingSize ) ) );
		CHECK( stagingSize == 0 );
	}

	void testVulkanJobExecutorSourceReader( const TempDirectory& temp )
	{
		using WhisperDesktop::VulkanJobExecutor::acquireSourceReader;
		CComPtr<IMFSourceReader> resolved;
		CHECK( acquireSourceReader( nullptr, resolved ) == E_POINTER );
		CHECK( !resolved );

		const std::wstring sourcePath = temp.file( L"vulkan-source-reader.wav" );
		CHECK( createTestWav( sourcePath, 1 ) );
		CComPtr<IMFSourceReader> mediaReader;
		CHECK( SUCCEEDED( MFCreateSourceReaderFromURL( sourcePath.c_str(), nullptr, &mediaReader ) ) );
		if( !mediaReader )
			return;

		CComObject<TestWhisperAudioReader>* raw = nullptr;
		CHECK( SUCCEEDED( CComObject<TestWhisperAudioReader>::CreateInstance( &raw ) ) );
		if( raw == nullptr )
			return;
		raw->AddRef();
		raw->sourceReader = mediaReader;
		CComPtr<Whisper::iAudioReader> audioReader;
		audioReader.Attach( raw );

		CHECK( acquireSourceReader( audioReader, resolved ) == S_OK );
		CHECK( resolved.p == mediaReader.p );
		CHECK( raw->getReaderCalls == 1 );

		resolved.Release();
		raw->getReaderResult = E_FAIL;
		CHECK( acquireSourceReader( audioReader, resolved ) == E_FAIL );
		CHECK( !resolved );
		CHECK( raw->getReaderCalls == 2 );

		raw->getReaderResult = S_OK;
		raw->sourceReader.Release();
		CHECK( acquireSourceReader( audioReader, resolved ) == E_POINTER );
		CHECK( !resolved );
		CHECK( raw->getReaderCalls == 3 );
	}

	void testVulkanExecutionHost( const TempDirectory& temp )
	{
		using namespace WhisperDesktop;
		const std::wstring wavPath = temp.file( L"execution-host-input.wav" );
		const std::wstring modelPath = temp.file( L"execution-host-model.bin" );
		const std::wstring executablePath = temp.file( L"execution-host-vulkan.exe" );
		const std::wstring finalPath = temp.file( L"execution-host-output.srt" );
		CHECK( createTestWav( wavPath, 100 ) );
		CHECK( writeFile( modelPath, "execution host model" ) );
		CHECK( writeFile( executablePath, "execution host executable" ) );

		VulkanExecutionRequest request;
		request.wavPath = wavPath;
		request.sourcePath = wavPath;
		request.modelPath = modelPath;
		request.finalOutputPath = finalPath;
		request.executablePath = executablePath;
		request.workingDirectory = temp.path + L"\\";
		request.outputPath = temp.file( L"execution-host-output.srt" );
		request.options.executable = executablePath;
		request.options.model = modelPath;
		request.options.input = wavPath;
		request.options.outputPrefix = L"out";
		request.options.language = "en";
		request.options.device = 0;
		request.jobId = 9101;

		int releaseCalls = 0, restoreCalls = 0;
		std::vector<int> modelEvents;
		VulkanExecutionServices services;
		services.releaseWhisperModel = [&]() -> std::int32_t
		{
			++releaseCalls; modelEvents.push_back( 1 ); return S_OK;
		};
		services.restoreWhisperModel = [&]() -> std::int32_t
		{
			++restoreCalls; modelEvents.push_back( 2 ); return S_OK;
		};
		services.runProcess = [&]( const std::wstring&, const std::wstring&,
			const std::wstring&,
			const CancellationToken& cancellation, std::uint32_t& exitCode,
			const VulkanEngineProcess::LineHandler& onLine ) -> std::int32_t
		{
			CHECK( !cancellation.requested() );
			CHECK( onLine( "mock-process-finished" ) );
			exitCode = 0;
			return S_OK;
		};
		services.readOutput = []( const std::wstring&, std::string& contents ) -> std::int32_t
		{
			contents = "1\n00:00:10,000 --> 00:00:12,000\nhello\n\n";
			return S_OK;
		};

		VulkanExecutionHost oneShotHost;
		std::atomic<bool> cancel{ false };
		const VulkanExecutionResult oneShot = oneShotHost.execute(
			request, CancellationToken( cancel ), services );
		CHECK( !oneShot.chunkedInput );
		CHECK( oneShot.processCode == S_OK && oneShot.outputCode == S_OK );
		CHECK( oneShot.cues.size() == 1 );
		CHECK( releaseCalls == 1 && restoreCalls == 1 );
		CHECK( modelEvents.size() == 2 && modelEvents[0] == 1 && modelEvents[1] == 2 );

		VulkanExecutionHost cancelHost;
		std::atomic<bool> cancelDuringRun{ false };
		int cancelRelease = 0, cancelRestore = 0;
		VulkanExecutionServices cancelServices = services;
		cancelServices.releaseWhisperModel = [&] { ++cancelRelease; return S_OK; };
		cancelServices.restoreWhisperModel = [&] { ++cancelRestore; return S_OK; };
		cancelServices.runProcess = [&]( const std::wstring&, const std::wstring&,
			const std::wstring&,
			const CancellationToken&, std::uint32_t& exitCode,
			const VulkanEngineProcess::LineHandler& ) -> std::int32_t
		{
			cancelDuringRun.store( true, std::memory_order_release );
			exitCode = 0;
			return S_OK;
		};
		const VulkanExecutionResult cancelled = cancelHost.execute(
			request, CancellationToken( cancelDuringRun ), cancelServices );
		CHECK( cancelled.stopped );
		CHECK( cancelRelease == 1 && cancelRestore == 1 );

		VulkanExecutionHost restoreFailureHost;
		VulkanExecutionServices restoreFailureServices = services;
		restoreFailureServices.restoreWhisperModel = [] { return static_cast<std::int32_t>( E_FAIL ); };
		const VulkanExecutionResult restoreFailure = restoreFailureHost.execute(
			request, CancellationToken( cancel ), restoreFailureServices );
		CHECK( restoreFailure.restoreCode == E_FAIL );

		VulkanExecutionRequest chunkRequest = request;
		chunkRequest.jobId = 9102;
		chunkRequest.maximumChunkTicks = 60 * Chunking::ticksPerSecond;
		chunkRequest.overlapTicks = 10 * Chunking::ticksPerSecond;
		int chunkCalls = 0, chunkRelease = 0, chunkRestore = 0;
		VulkanExecutionServices chunkServices = services;
		chunkServices.releaseWhisperModel = [&] { ++chunkRelease; return S_OK; };
		chunkServices.restoreWhisperModel = [&] { ++chunkRestore; return S_OK; };
		chunkServices.runProcess = [&]( const std::wstring&, const std::wstring& directory,
			const std::wstring&,
			const CancellationToken& cancellation, std::uint32_t& exitCode,
			const VulkanEngineProcess::LineHandler& onLine ) -> std::int32_t
		{
			CHECK( !cancellation.requested() );
			CHECK( onLine( "mock-process-finished" ) );
			const std::wstring index = std::to_wstring( chunkCalls++ );
			const std::wstring resultPath = directory + L"chunk-000" + index + L".srt";
			CHECK( writeFile( resultPath, "1\n00:00:10,000 --> 00:00:12,000\nchunk\n\n" ) );
			exitCode = 0;
			return S_OK;
		};
		VulkanExecutionHost chunkHost;
		const VulkanExecutionResult chunked = chunkHost.execute(
			chunkRequest, CancellationToken( cancel ), chunkServices );
		CHECK( chunked.chunkedInput && chunked.chunkCode == S_OK );
		CHECK( chunked.outputCode == S_OK && !chunked.cues.empty() );
		CHECK( chunkCalls >= 2 && chunkRelease == 1 && chunkRestore == 1 );
		CHECK( chunkHost.hasWorkspaceLease() );
		const std::wstring completedWorkspace = chunkHost.workspaceDirectory();
		chunkHost.releaseResources( true );
		CHECK( !chunkHost.hasWorkspaceLease() );
		CHECK( GetFileAttributesW( completedWorkspace.c_str() ) == INVALID_FILE_ATTRIBUTES );

		// The job-scoped execution host now owns the temporary WAV workspace.
		// It must survive the Vulkan callback and be removed on every job exit path.
		std::wstring failedJobAudioDirectory;
		{
			VulkanExecutionHost failedJobHost;
			CHECK( SUCCEEDED( failedJobHost.createAudioInputWorkspace() ) );
			failedJobAudioDirectory = failedJobHost.audioInputWorkspacePath();
			CHECK( !failedJobAudioDirectory.empty() );
			const std::wstring marker = failedJobHost.audioInputWorkspaceFile( L"failure-marker.tmp" );
			CHECK( writeFile( marker, "failure path" ) );
			CHECK( GetFileAttributesW( marker.c_str() ) != INVALID_FILE_ATTRIBUTES );
			failedJobHost.releaseResources( false );
			CHECK( GetFileAttributesW( failedJobAudioDirectory.c_str() ) == INVALID_FILE_ATTRIBUTES );
		}

		std::wstring completedJobAudioDirectory;
		{
			VulkanExecutionHost completedJobHost;
			CHECK( SUCCEEDED( completedJobHost.createAudioInputWorkspace() ) );
			completedJobAudioDirectory = completedJobHost.audioInputWorkspacePath();
			const std::wstring marker = completedJobHost.audioInputWorkspaceFile( L"success-marker.tmp" );
			CHECK( writeFile( marker, "success path" ) );
			completedJobHost.releaseResources( true );
			CHECK( GetFileAttributesW( completedJobAudioDirectory.c_str() ) == INVALID_FILE_ATTRIBUTES );
		}

		std::wstring abandonedJobAudioDirectory;
		{
			VulkanExecutionHost abandonedJobHost;
			CHECK( SUCCEEDED( abandonedJobHost.createAudioInputWorkspace() ) );
			abandonedJobAudioDirectory = abandonedJobHost.audioInputWorkspacePath();
		}
		CHECK( GetFileAttributesW( abandonedJobAudioDirectory.c_str() ) == INVALID_FILE_ATTRIBUTES );
	}

	void testVulkanOutputCoordinatorIntegration( const TempDirectory& temp )
	{
		using namespace WhisperDesktop;
		const std::wstring wavPath = temp.file( L"output-coordinator-input.wav" );
		const std::wstring modelPath = temp.file( L"output-coordinator-model.bin" );
		const std::wstring executablePath = temp.file( L"output-coordinator-vulkan.exe" );
		CHECK( createTestWav( wavPath, 100 ) );
		CHECK( writeFile( modelPath, "output coordinator model" ) );
		CHECK( writeFile( executablePath, "output coordinator executable" ) );

		const std::string repeatedSrt =
			"1\n00:00:00,000 --> 00:00:01,000\nA repeated subtitle segment\n\n"
			"2\n00:00:01,000 --> 00:00:02,000\nA repeated subtitle segment\n\n"
			"3\n00:00:02,000 --> 00:00:03,000\nA repeated subtitle segment\n\n"
			"4\n00:00:03,000 --> 00:00:04,000\nA repeated subtitle segment\n\n";
		const std::string ordinarySrt = "1\n00:00:01,000 --> 00:00:02,000\nA single ordinary sentence\n\n";
		auto executeSrt = [&]( const std::string& srt, std::uint64_t jobId )
		{
			VulkanExecutionRequest request;
			request.wavPath = wavPath;
			request.sourcePath = wavPath;
			request.modelPath = modelPath;
			const std::wstring finalName = std::wstring( L"output-coordinator-final-" ) + std::to_wstring( jobId ) + L".srt";
			request.finalOutputPath = temp.file( finalName.c_str() );
			request.executablePath = executablePath;
			request.workingDirectory = temp.path + L"\\";
			const std::wstring outputName = std::wstring( L"output-coordinator-" ) + std::to_wstring( jobId ) + L".srt";
			request.outputPath = temp.file( outputName.c_str() );
			request.options.executable = executablePath;
			request.options.model = modelPath;
			request.options.input = wavPath;
			request.options.outputPrefix = L"coordinator";
			request.options.language = "en";
			request.options.device = 0;
			request.maximumChunkTicks = 600 * Chunking::ticksPerSecond;
			request.overlapTicks = 10 * Chunking::ticksPerSecond;
			request.jobId = jobId;

			VulkanExecutionServices executionServices;
			executionServices.releaseWhisperModel = [] { return S_OK; };
			executionServices.restoreWhisperModel = [] { return S_OK; };
			executionServices.runProcess = []( const std::wstring&, const std::wstring&,
				const std::wstring&,
				const CancellationToken& cancellation, std::uint32_t& exitCode,
				const VulkanEngineProcess::LineHandler& onLine ) -> std::int32_t
			{
				CHECK( !cancellation.requested() );
				CHECK( onLine( "mock Vulkan process completed" ) );
				exitCode = 0;
				return S_OK;
			};
			executionServices.readOutput = [srt]( const std::wstring&, std::string& contents ) -> std::int32_t
			{
				contents = srt;
				return S_OK;
			};
			VulkanExecutionHost host;
			std::atomic<bool> cancel{ false };
			return host.execute( request, CancellationToken( cancel ), executionServices );
		};

		// This is an integration path: the real job-scoped execution host runs the
		// process adapter and parses SRT before the output coordinator sees the cues.
		VulkanExecutionResult repeatedExecution = executeSrt( repeatedSrt, 9201 );
		CHECK( !repeatedExecution.chunkedInput );
		CHECK( repeatedExecution.processCode == S_OK && repeatedExecution.outputCode == S_OK );
		CHECK( repeatedExecution.cues.size() == 4 );
		CHECK( VulkanCli::repeating( repeatedExecution.cues ) );

		struct ReviewSink final : ITranscriptionReviewServices
		{
			int published = 0, persisted = 0;
			HRESULT persistResult = E_ACCESSDENIED;
			std::vector<int> order;
			void publishVerificationReview( const AudioVerify::Report&, const float*, std::size_t ) noexcept override
			{
				++published; order.push_back( 1 );
			}
			void publishUncertainIntervals( const Whisper::sTimeInterval*, std::uint32_t,
				const float*, std::size_t ) noexcept override { }
			HRESULT persistAuditReport( const AudioVerify::Report& ) noexcept override
			{
				++persisted; order.push_back( 2 ); return persistResult;
			}
		} reviewSink;

		std::vector<float> originalPcm( 16000u * 100u, 0.125f );
		std::vector<SpeechRegion> detectedSpeech;
		const std::vector<VadPlan::Chunk> vadTimeline{ { 16000u * 10u, 0u, 16000u * 4u } };
		VulkanOutputCoordinator::Request outputRequest;
		outputRequest.format = VulkanOutputCoordinator::OutputFormat::SubRip;
		outputRequest.verifyAudio = true;
		outputRequest.sourceTicks = 100ULL * Chunking::ticksPerSecond;
		outputRequest.mediaDuration = 100 * Chunking::ticksPerSecond;
		outputRequest.wavPath = wavPath;
		outputRequest.vadTimeline = &vadTimeline;
		outputRequest.originalPcm = originalPcm.data();
		outputRequest.originalSampleCount = originalPcm.size();
		outputRequest.detectedSpeech = &detectedSpeech;
		VulkanOutputCoordinator::Services outputServices;
		int wavLoads = 0, verifies = 0, writes = 0;
		outputServices.loadWavSamples = [&]( const std::wstring&, std::vector<float>& )
		{
			++wavLoads; return E_FAIL;
		};
		outputServices.verifyWithBuiltinWhisper = [&]( std::vector<VulkanOutputReview::Cue>& cues,
			const float* pcm, std::size_t samples, const std::vector<SpeechRegion>* )
		{
			++verifies;
			CHECK( pcm == originalPcm.data() && samples == originalPcm.size() );
			CHECK( !cues.empty() && cues[0].begin == 10ULL * Chunking::ticksPerSecond );
			AudioVerify::Report report;
			report.suspects = 1; report.tooBroken = true; report.unresolved = true;
			return report;
		};
		outputServices.cancellationRequested = [] { return false; };
		outputServices.reviewServices = &reviewSink;
		outputServices.writeTranscript = [&]( const std::vector<VulkanOutputReview::Cue>&,
			VulkanOutputCoordinator::OutputFormat ) { ++writes; return S_OK; };
		VulkanOutputCoordinator::Result outputResult;
		const HRESULT outputHr = VulkanOutputCoordinator::run(
			repeatedExecution, outputRequest, outputServices, outputResult );
		CHECK( outputHr == S_FALSE );
		CHECK( outputResult.disposition == VulkanOutputCoordinator::Disposition::UseBuiltin );
		CHECK( !outputResult.usedVulkan && outputResult.skipReason.find( L"too many to repair" ) != std::wstring::npos );
		CHECK( outputResult.skipReason.find( L"could not be written" ) != std::wstring::npos );
		CHECK( wavLoads == 0 && verifies == 1 && writes == 0 );
		CHECK( reviewSink.published == 1 && reviewSink.persisted == 1 );
		CHECK( reviewSink.order.size() == 2 && reviewSink.order[0] == 1 && reviewSink.order[1] == 2 );

		// audioVerify=0 retains the text-only repeat guard and never calls verification or the writer.
		VulkanExecutionResult textOnlyExecution = executeSrt( repeatedSrt, 9202 );
		VulkanOutputCoordinator::Request textOnlyRequest = outputRequest;
		textOnlyRequest.verifyAudio = false;
		textOnlyRequest.vadTimeline = nullptr;
		VulkanOutputCoordinator::Services textOnlyServices;
		int textOnlyWrites = 0;
		textOnlyServices.writeTranscript = [&]( const std::vector<VulkanOutputReview::Cue>&,
			VulkanOutputCoordinator::OutputFormat ) { ++textOnlyWrites; return S_OK; };
		VulkanOutputCoordinator::Result textOnlyResult;
		CHECK( VulkanOutputCoordinator::run( textOnlyExecution, textOnlyRequest,
			textOnlyServices, textOnlyResult ) == S_FALSE );
		CHECK( textOnlyResult.skipReason == L"repeating Vulkan subtitles" && textOnlyWrites == 0 );

		// Cancellation wins over a repeat fallback.
		textOnlyExecution.stopped = true;
		VulkanOutputCoordinator::Result cancelledResult;
		CHECK( VulkanOutputCoordinator::run( textOnlyExecution, textOnlyRequest,
			textOnlyServices, cancelledResult ) == S_OK );
		CHECK( cancelledResult.disposition == VulkanOutputCoordinator::Disposition::Cancelled );

		// Writer HRESULTs are propagated unchanged, while the result still records the Vulkan backend.
		VulkanExecutionResult ordinaryExecution = executeSrt( ordinarySrt, 9203 );
		VulkanOutputCoordinator::Request ordinaryRequest;
		ordinaryRequest.format = VulkanOutputCoordinator::OutputFormat::SubRip;
		ordinaryRequest.verifyAudio = false;
		ordinaryRequest.sourceTicks = 100ULL * Chunking::ticksPerSecond;
		ordinaryRequest.mediaDuration = 100 * Chunking::ticksPerSecond;
		VulkanOutputCoordinator::Services writerFailureServices;
		int failedWrites = 0;
		writerFailureServices.writeTranscript = [&]( const std::vector<VulkanOutputReview::Cue>&,
			VulkanOutputCoordinator::OutputFormat ) { ++failedWrites; return E_ACCESSDENIED; };
		VulkanOutputCoordinator::Result writerFailure;
		CHECK( VulkanOutputCoordinator::run( ordinaryExecution, ordinaryRequest,
			writerFailureServices, writerFailure ) == E_ACCESSDENIED );
		CHECK( writerFailure.disposition == VulkanOutputCoordinator::Disposition::Failed );
		CHECK( writerFailure.usedVulkan && writerFailure.outputUnits == 1 && failedWrites == 1 );

		// A failed process launch, callback abort without cancellation, or nonzero
		// child exit is an execution failure, never a built-in fallback decision.
		auto expectProcessFailure = [&]( std::int32_t processCode, std::uint32_t exitCode,
			HRESULT expected )
		{
			VulkanExecutionResult failedExecution = ordinaryExecution;
			failedExecution.processCode = processCode;
			failedExecution.outputCode = S_OK;
			failedExecution.exitCode = exitCode;
			int failureWrites = 0;
			VulkanOutputCoordinator::Services failureServices;
			failureServices.writeTranscript = [&]( const std::vector<VulkanOutputReview::Cue>&,
				VulkanOutputCoordinator::OutputFormat ) { ++failureWrites; return S_OK; };
			VulkanOutputCoordinator::Result failureResult;
			CHECK( VulkanOutputCoordinator::run( failedExecution, ordinaryRequest,
				failureServices, failureResult ) == expected );
			CHECK( failureResult.disposition == VulkanOutputCoordinator::Disposition::Failed );
			CHECK( failureResult.code == expected && !failureResult.usedVulkan );
			CHECK( failureWrites == 0 );
		};
		expectProcessFailure( E_ACCESSDENIED, 0, E_ACCESSDENIED );
		expectProcessFailure( S_FALSE, 0, E_ABORT );
		expectProcessFailure( S_OK, 7, E_FAIL );

		// A successful child process with a failed output read/parser is also a
		// hard failure; neither review nor the writer may run and no fallback is allowed.
		VulkanExecutionResult unreadableExecution = ordinaryExecution;
		unreadableExecution.processCode = S_OK;
		unreadableExecution.exitCode = 0;
		unreadableExecution.outputCode = E_ACCESSDENIED;
		int unreadableWrites = 0;
		VulkanOutputCoordinator::Services unreadableServices;
		unreadableServices.writeTranscript = [&]( const std::vector<VulkanOutputReview::Cue>&,
			VulkanOutputCoordinator::OutputFormat ) { ++unreadableWrites; return S_OK; };
		VulkanOutputCoordinator::Result unreadableResult;
		CHECK( VulkanOutputCoordinator::run( unreadableExecution, ordinaryRequest,
			unreadableServices, unreadableResult ) == E_ACCESSDENIED );
		CHECK( unreadableResult.disposition == VulkanOutputCoordinator::Disposition::Failed );
		CHECK( unreadableResult.code == E_ACCESSDENIED && unreadableWrites == 0 );

		CHECK( VulkanOutputCoordinator::requiresBuiltinOutput(
			VulkanOutputCoordinator::OutputFormat::SubRipWords ) );
		CHECK( !VulkanOutputCoordinator::requiresBuiltinOutput(
			VulkanOutputCoordinator::OutputFormat::None ) );
	}

	void testVulkanAudioInputHost( const TempDirectory& temp )
	{
		using namespace WhisperDesktop;
		using namespace WhisperDesktop::VulkanAudioInput;
		Workspace workspace;
		CHECK( SUCCEEDED( workspace.create() ) );
		CHECK( workspace.valid() );
		const std::wstring pcmPath = workspace.file( L"pcm.wav" );
		const float pcm[] = { -1.0f, -0.5f, 0.0f, 0.5f, 1.0f };
		CHECK( SUCCEEDED( Host::writeWavFromPcm( pcmPath, pcm, std::size( pcm ) ) ) );
		std::vector<float> decoded;
		CHECK( SUCCEEDED( Host::readWavSamples( pcmPath, decoded ) ) );
		CHECK( decoded.size() == std::size( pcm ) );
		if( decoded.size() == std::size( pcm ) )
		{
			CHECK( decoded[0] < -0.999f && decoded[0] > -1.0f );
			CHECK( decoded[1] == -0.5f );
			CHECK( decoded[2] == 0.0f );
			CHECK( decoded[3] == 0.5f );
			CHECK( decoded[4] > 0.999f && decoded[4] <= 1.0f );
		}
		CHECK( Host::writeWavFromPcm( workspace.file( L"invalid.wav" ), nullptr, 1 ) == E_POINTER );

		std::vector<float> longPcm( 1u << 20, 0.125f );
		std::atomic<bool> cancelPcmWrite{ false };
		int pcmWriteChunks = 0;
		const HRESULT pcmWriteHr = Host::writeWavFromPcm(
			workspace.file( L"cancel-during-pcm-write.wav" ), longPcm.data(), longPcm.size(),
			CancellationToken( cancelPcmWrite ), [&]( double )
			{
				if( ++pcmWriteChunks == 1 ) cancelPcmWrite.store( true, std::memory_order_release );
			} );
		CHECK( pcmWriteHr == HRESULT_FROM_WIN32( ERROR_CANCELLED ) );
		CHECK( pcmWriteChunks == 1 );

		const std::wstring longWavPath = workspace.file( L"long-read.wav" );
		CHECK( SUCCEEDED( Host::writeWavFromPcm( longWavPath, longPcm.data(), longPcm.size() ) ) );
		std::atomic<bool> cancelWavRead{ false };
		int wavReadChunks = 0;
		std::vector<float> partialRead;
		const HRESULT wavReadHr = Host::readWavSamples(
			longWavPath, partialRead, CancellationToken( cancelWavRead ), [&]( double )
			{
				if( ++wavReadChunks == 1 ) cancelWavRead.store( true, std::memory_order_release );
			} );
		CHECK( wavReadHr == HRESULT_FROM_WIN32( ERROR_CANCELLED ) );
		CHECK( wavReadChunks == 1 && partialRead.empty() );

		const std::wstring sourcePath = temp.file( L"mf-source.wav" );
		const std::wstring streamedPath = workspace.file( L"streamed.wav" );
		CHECK( createTestWav( sourcePath, 1 ) );
		CComPtr<IMFSourceReader> sourceReader;
		CHECK( SUCCEEDED( MFCreateSourceReaderFromURL( sourcePath.c_str(), nullptr, &sourceReader ) ) );
		if( sourceReader )
		{
			std::atomic<bool> cancellationFlag{ false };
			double lastProgress = 0.0;
			const HRESULT streamHr = Host::writeWavFromSourceReader(
				streamedPath, sourceReader, CancellationToken( cancellationFlag ), 10'000'000,
				[&]( double value ) { lastProgress = value; } );
			CHECK( SUCCEEDED( streamHr ) );
			CHECK( lastProgress == 1.0 );
			std::vector<float> streamed;
			CHECK( SUCCEEDED( Host::readWavSamples( streamedPath, streamed ) ) );
			CHECK( streamed.size() >= 15900 && streamed.size() <= 16100 );

			std::atomic<bool> cancelledBeforeStart{ true };
			const std::wstring cancelledPath = workspace.file( L"cancelled-stream.wav" );
			CHECK( Host::writeWavFromSourceReader(
				cancelledPath, sourceReader, CancellationToken( cancelledBeforeStart ), 10'000'000 ) ==
				HRESULT_FROM_WIN32( ERROR_CANCELLED ) );
			CHECK( GetFileAttributesW( cancelledPath.c_str() ) == INVALID_FILE_ATTRIBUTES );

			CComPtr<IMFSourceReader> midStreamReader;
			CHECK( SUCCEEDED( MFCreateSourceReaderFromURL( sourcePath.c_str(), nullptr, &midStreamReader ) ) );
			if( midStreamReader )
			{
				std::atomic<bool> cancelDuringStream{ false };
				int streamProgressCalls = 0;
				const HRESULT midStreamHr = Host::writeWavFromSourceReader(
					workspace.file( L"cancel-during-source-read.wav" ), midStreamReader,
					CancellationToken( cancelDuringStream ), 10'000'000,
					[&]( double )
					{
						if( ++streamProgressCalls == 1 )
							cancelDuringStream.store( true, std::memory_order_release );
					} );
				CHECK( midStreamHr == HRESULT_FROM_WIN32( ERROR_CANCELLED ) );
				CHECK( streamProgressCalls == 1 );
			}
		}

		const std::wstring workspacePath = workspace.path();
		CHECK( GetFileAttributesW( workspacePath.c_str() ) != INVALID_FILE_ATTRIBUTES );
		workspace.cleanup();
		CHECK( !workspace.valid() );
		CHECK( GetFileAttributesW( workspacePath.c_str() ) == INVALID_FILE_ATTRIBUTES );

		std::wstring automaticCleanupPath;
		{
			Workspace automaticCleanup;
			CHECK( SUCCEEDED( automaticCleanup.create() ) );
			automaticCleanupPath = automaticCleanup.path();
			CHECK( writeFile( automaticCleanup.file( L"owned.tmp" ), "owned" ) );
		}
		CHECK( GetFileAttributesW( automaticCleanupPath.c_str() ) == INVALID_FILE_ATTRIBUTES );
	}

	void testVulkanAudioPreparation()
	{
		using namespace WhisperDesktop;
		const std::size_t rate = VadPlan::sampleRate;
		std::vector<float> pcm( rate * 100, 0.25f );
		VulkanAudioPreparation::Request request;
		request.enabled = true;
		request.modelPath = L"silero-test.onnx";
		request.samples = pcm.data();
		request.sampleCount = pcm.size();
		std::atomic<bool> cancellationFlag{ false };
		int detectorCalls = 0;

		VulkanAudioPreparation::Services services;
		services.detectSpeech = [&]( const std::wstring& modelPath, const float* samples,
			std::size_t count, std::vector<SpeechRegion>& regions, std::wstring&,
			const CancellationToken& cancellation ) -> HRESULT
		{
			++detectorCalls;
			CHECK( modelPath == request.modelPath );
			CHECK( samples == pcm.data() && count == pcm.size() );
			CHECK( !cancellation.requested() );
			regions.push_back( { 0, rate * 10 } );
			regions.push_back( { rate * 80, rate * 90 } );
			return S_OK;
		};

		VulkanAudioPreparation::Result prepared;
		CHECK( VulkanAudioPreparation::prepare(
			request, CancellationToken( cancellationFlag ), services, prepared ) == S_OK );
		CHECK( detectorCalls == 1 );
		CHECK( !prepared.cancelled && prepared.usesPackedAudio );
		CHECK( prepared.detectedSpeech.size() == 2 );
		CHECK( prepared.timeline.size() == 2 );
		CHECK( prepared.sampleData( pcm.data() ) == prepared.packedPcm.data() );
		CHECK( prepared.sampleCount( pcm.size() ) == prepared.packedPcm.size() );
		CHECK( prepared.packedPcm.size() < pcm.size() );
		// The existing user-facing VAD note intentionally begins with a newline.
		CHECK( prepared.notes.find( L"Speech detection skipped " ) == 1 );

		// Disabled VAD must not call the detector or allocate a packed buffer.
		request.enabled = false;
		VulkanAudioPreparation::Result disabled;
		CHECK( VulkanAudioPreparation::prepare(
			request, CancellationToken( cancellationFlag ), services, disabled ) == S_OK );
		CHECK( detectorCalls == 1 );
		CHECK( !disabled.usesPackedAudio && disabled.timeline.empty() );
		CHECK( disabled.sampleData( pcm.data() ) == pcm.data() );
		CHECK( disabled.sampleCount( pcm.size() ) == pcm.size() );

		// Detector failure remains fail-open and preserves the original PCM.
		request.enabled = true;
		VulkanAudioPreparation::Services failedServices;
		failedServices.detectSpeech = []( const std::wstring&, const float*, std::size_t,
			std::vector<SpeechRegion>&, std::wstring&, const CancellationToken& ) -> HRESULT
		{
			return E_FAIL;
		};
		VulkanAudioPreparation::Result failedDetection;
		CHECK( VulkanAudioPreparation::prepare(
			request, CancellationToken( cancellationFlag ), failedServices, failedDetection ) == S_OK );
		CHECK( !failedDetection.cancelled && !failedDetection.usesPackedAudio );
		CHECK( failedDetection.timeline.empty() );
		CHECK( failedDetection.sampleData( pcm.data() ) == pcm.data() );
		CHECK( failedDetection.notes == L"\nSpeech detection failed, the whole recording was transcribed." );

		// No speech keeps the whole recording and reports the established note.
		VulkanAudioPreparation::Services noSpeechServices;
		noSpeechServices.detectSpeech = []( const std::wstring&, const float*, std::size_t,
			std::vector<SpeechRegion>&, std::wstring&, const CancellationToken& ) -> HRESULT
		{
			return S_OK;
		};
		VulkanAudioPreparation::Result noSpeech;
		CHECK( VulkanAudioPreparation::prepare(
			request, CancellationToken( cancellationFlag ), noSpeechServices, noSpeech ) == S_OK );
		CHECK( noSpeech.detectedSpeech.empty() && noSpeech.timeline.empty() );
		CHECK( !noSpeech.usesPackedAudio );
		CHECK( noSpeech.notes == L"\nNo speech was detected, the whole recording was transcribed." );

		// A plan saving less than ten percent is deliberately not used.
		VulkanAudioPreparation::Services smallSavingsServices;
		smallSavingsServices.detectSpeech = [&]( const std::wstring&, const float*, std::size_t,
			std::vector<SpeechRegion>& regions, std::wstring&, const CancellationToken& ) -> HRESULT
		{
			regions.push_back( { 0, rate * 95 } );
			return S_OK;
		};
		VulkanAudioPreparation::Result smallSavings;
		CHECK( VulkanAudioPreparation::prepare(
			request, CancellationToken( cancellationFlag ), smallSavingsServices, smallSavings ) == S_OK );
		CHECK( !smallSavings.usesPackedAudio && smallSavings.timeline.empty() );
		CHECK( smallSavings.notes == L"\nSilence is under 10% of the recording, it was transcribed whole." );

		// Cancellation during VAD stops preparation without packing or continuing.
		std::atomic<bool> cancelDuringDetection{ false };
		VulkanAudioPreparation::Services cancelServices;
		cancelServices.detectSpeech = []( const std::wstring&, const float*, std::size_t,
			std::vector<SpeechRegion>&, std::wstring&, const CancellationToken& cancellation ) -> HRESULT
		{
			cancellation.request();
			return HRESULT_FROM_WIN32( ERROR_CANCELLED );
		};
		VulkanAudioPreparation::Result cancelled;
		CHECK( VulkanAudioPreparation::prepare(
			request, CancellationToken( cancelDuringDetection ), cancelServices, cancelled ) == S_OK );
		CHECK( cancelled.cancelled && !cancelled.usesPackedAudio );
		CHECK( cancelled.timeline.empty() && cancelled.packedPcm.empty() );
	}

}

void testHeadlessEngineExecutionEvents()
{
	using namespace WhisperDesktop;
	HeadlessEngineExecutionEvents sink;
	CHECK( sink.onNewSegments( nullptr, 0 ) == 0 );
	CHECK( sink.onProgress( 0.25 ) == 0 );
	sink.onStage( EngineExecutionStage::Starting, 42 );
	CHECK( sink.executionState() == EngineExecutionState::Invalid );
}


void testModelManagerFileSafety( const TempDirectory& temp )
{
	using namespace WhisperDesktop;
	const std::wstring modelPath = temp.file( L"manager-source.bin" );
	const std::string bytes = std::string( "\x6c\x6d\x67\x67", 4 ) + "local test model payload";
	CHECK( writeFile( modelPath, bytes ) );

	const std::wstring ordinaryDirectory = temp.file( L"managed-directory" );
	CHECK( CreateDirectoryW( ordinaryDirectory.c_str(), nullptr ) != FALSE );
	HRESULT directoryError = S_OK;
	CHECK( WindowsModelStore::createDirectory( ordinaryDirectory, directoryError ) );
	const std::wstring junctionTarget = temp.file( L"junction-target" );
	CHECK( CreateDirectoryW( junctionTarget.c_str(), nullptr ) != FALSE );
	const std::wstring junctionPath = temp.file( L"managed-directory-link" );
	const DWORD junctionFlags = SYMBOLIC_LINK_FLAG_DIRECTORY | SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE;
	if( CreateSymbolicLinkW( junctionPath.c_str(), junctionTarget.c_str(), junctionFlags ) )
	{
		directoryError = S_OK;
		CHECK( !WindowsModelStore::createDirectory( junctionPath, directoryError ) );
		CHECK( directoryError == HRESULT_FROM_WIN32( ERROR_DIRECTORY ) );
		RemoveDirectoryW( junctionPath.c_str() );
	}

	HANDLE opened = INVALID_HANDLE_VALUE;
	CHECK( SUCCEEDED( WindowsFileHash::openRegularFileForRead( modelPath, opened ) ) );
	std::string handleDigest;
	if( opened != INVALID_HANDLE_VALUE )
	{
		LARGE_INTEGER zero{}, original{}, after{};
		CHECK( SetFilePointerEx( opened, zero, &original, FILE_CURRENT ) != FALSE );
		CHECK( SUCCEEDED( WindowsFileHash::sha256FileHandle( opened, handleDigest ) ) );
		CHECK( SetFilePointerEx( opened, zero, &after, FILE_CURRENT ) != FALSE );
		CHECK( original.QuadPart == after.QuadPart );
		CloseHandle( opened );
	}
	std::string pathDigest;
	CHECK( SUCCEEDED( WindowsFileHash::sha256File( modelPath, pathDigest ) ) );
	CHECK( handleDigest == pathDigest );

	ModelCatalogue::Record smallRecord = *ModelCatalogue::findById( "whisper.medium" );
	smallRecord.minimumBytes = 4;
	smallRecord.maximumBytes = 1024;
	smallRecord.sha256 = handleDigest.c_str();
	std::uint64_t verifiedBytes = 0;
	ModelCatalogue::Verification verification{};
	CHECK( SUCCEEDED( WindowsModelStore::verifyFile(
		smallRecord, modelPath, verifiedBytes, verification ) ) );
	CHECK( verifiedBytes == bytes.size() && verification == ModelCatalogue::Verification::Verified );

	HANDLE rejected = INVALID_HANDLE_VALUE;
	CHECK( FAILED( WindowsFileHash::openRegularFileForRead( temp.path, rejected ) ) );
	CHECK( rejected == INVALID_HANDLE_VALUE );

	const auto imported = WindowsModelImporter::importFileToDirectory(
		modelPath, temp.path, CancellationToken() );
	CHECK( imported.status == WindowsModelImporter::Status::Imported );
	CHECK( imported.error == S_OK && imported.bytes == bytes.size() );
	CHECK( imported.format == ModelCatalogue::FileFormat::ClassicGgml );
	CHECK( ModelCatalogue::equalsHexNoCase( imported.sha256, handleDigest ) );
	std::string originalAfter, importedBytes;
	CHECK( readFile( modelPath, originalAfter ) && originalAfter == bytes );
	CHECK( readFile( imported.path, importedBytes ) && importedBytes == bytes );

	const auto duplicate = WindowsModelImporter::importFileToDirectory(
		modelPath, temp.path, CancellationToken() );
	CHECK( duplicate.status == WindowsModelImporter::Status::AlreadyImported );
	CHECK( duplicate.path == imported.path && duplicate.sha256 == imported.sha256 );

	std::atomic<bool> cancelled{ true };
	const auto preCancelled = WindowsModelImporter::importFileToDirectory(
		modelPath, temp.path, CancellationToken( cancelled ) );
	CHECK( preCancelled.status == WindowsModelImporter::Status::Cancelled );
	CHECK( preCancelled.path.empty() );
	const auto cancelledDuringCopy = WindowsModelImporter::importFileToDirectory(
		modelPath, temp.path, CancellationToken(),
		[]( std::uint64_t, std::uint64_t, bool, void* ) noexcept { return false; } );
	CHECK( cancelledDuringCopy.status == WindowsModelImporter::Status::Cancelled );
	std::wstring partPattern = temp.path + L"\\local-import-*.part";
	WIN32_FIND_DATAW partData{};
	HANDLE partSearch = FindFirstFileW( partPattern.c_str(), &partData );
	CHECK( partSearch == INVALID_HANDLE_VALUE );
	if( partSearch != INVALID_HANDLE_VALUE ) FindClose( partSearch );
	CHECK( readFile( modelPath, originalAfter ) && originalAfter == bytes );

	const std::wstring invalidPath = temp.file( L"invalid-model.txt" );
	CHECK( writeFile( invalidPath, bytes ) );
	const auto invalid = WindowsModelImporter::importFileToDirectory(
		invalidPath, temp.path, CancellationToken() );
	CHECK( invalid.status == WindowsModelImporter::Status::Failed );
	CHECK( readFile( invalidPath, originalAfter ) && originalAfter == bytes );

	const std::wstring linkPath = temp.file( L"manager-source-link.bin" );
	if( CreateSymbolicLinkW( linkPath.c_str(), modelPath.c_str(), 0 ) )
	{
		rejected = INVALID_HANDLE_VALUE;
		CHECK( FAILED( WindowsFileHash::openRegularFileForRead( linkPath, rejected ) ) );
		CHECK( rejected == INVALID_HANDLE_VALUE );
		CHECK( FAILED( WindowsModelStore::verifyFile(
			smallRecord, linkPath, verifiedBytes, verification ) ) );
		const auto linkedImport = WindowsModelImporter::importFileToDirectory(
			linkPath, temp.path, CancellationToken() );
		CHECK( linkedImport.status == WindowsModelImporter::Status::Failed );
		DeleteFileW( linkPath.c_str() );
	}

	// Managed catalogue revisions are keyed by model ID, format and full SHA-256.
	const std::string managedLeaf = ModelCatalogue::managedFileName(smallRecord);
	CHECK( managedLeaf.find(handleDigest) != std::string::npos );
	std::string parsedPrefix;
	ModelCatalogue::FileFormat parsedFormat{};
	CHECK( ModelCatalogue::parseManagedRevisionFileName(
		"whisper.medium-" + handleDigest + ".bin", "whisper.medium", parsedPrefix, parsedFormat ) );
	CHECK( parsedPrefix == handleDigest && parsedFormat == ModelCatalogue::FileFormat::ClassicGgml );
	CHECK( ModelCatalogue::parseManagedRevisionFileName(
		"whisper.medium-" + handleDigest.substr(0, 12) + ".bin", "whisper.medium", parsedPrefix, parsedFormat ) );
	CHECK( parsedPrefix == handleDigest.substr(0, 12) );
	CHECK( !ModelCatalogue::parseManagedRevisionFileName(
		"whisper.medium-zzzzzzzzzzzz.bin", "whisper.medium", parsedPrefix, parsedFormat ) );

	const auto firstRevision = WindowsModelStore::installCatalogueRevisionFromFileToDirectory(
		smallRecord, modelPath, temp.path, CancellationToken() );
	if( FAILED(imported.error) || FAILED(firstRevision.error) )
	{
		std::printf("Model Manager diagnostics: import status=%u hr=0x%08lX; first revision status=%u hr=0x%08lX\n",
			static_cast<unsigned>(imported.status), static_cast<unsigned long>(imported.error),
			static_cast<unsigned>(firstRevision.status), static_cast<unsigned long>(firstRevision.error));
		HANDLE diagnosticDirectory = INVALID_HANDLE_VALUE;
		if( SUCCEEDED(WindowsModelStore::openManagedDirectory(temp.path, diagnosticDirectory)) )
		{
			wchar_t finalDirectory[4096]{};
			const DWORD finalLength = GetFinalPathNameByHandleW(diagnosticDirectory, finalDirectory,
				static_cast<DWORD>(std::size(finalDirectory)), FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
			std::printf("Model Manager paths: temp=%ls final=%ls(%lu) import=%ls(%zu, attrs=0x%08lX) update=%ls(%zu, attrs=0x%08lX)\n",
				temp.path.c_str(), finalDirectory, static_cast<unsigned long>(finalLength),
				imported.path.c_str(), imported.path.size(), static_cast<unsigned long>(GetFileAttributesW(imported.path.c_str())),
				firstRevision.path.c_str(), firstRevision.path.size(), static_cast<unsigned long>(GetFileAttributesW(firstRevision.path.c_str())));
			CloseHandle(diagnosticDirectory);
		}
	}
	CHECK( firstRevision.status == WindowsModelStore::InstallStatus::Installed );
	std::wstring wideHandleDigest;
	CHECK( WindowsModelStore::toWideUtf8(handleDigest, wideHandleDigest) );
	CHECK( firstRevision.error == S_OK && firstRevision.path.find(wideHandleDigest) != std::wstring::npos );
	std::string firstRevisionBytes;
	CHECK( readFile(firstRevision.path, firstRevisionBytes) && firstRevisionBytes == bytes );

	const std::wstring badUpdatePath = temp.file(L"manager-bad-update.bin");
	const std::string badBytes = std::string("\x6c\x6d\x67\x67", 4) + "different model payload";
	CHECK( writeFile(badUpdatePath, badBytes) );
	const std::string badDigest(64, '0');
	ModelCatalogue::Record badRecord = smallRecord;
	badRecord.sha256 = badDigest.c_str();
	const auto failedUpdate = WindowsModelStore::installCatalogueRevisionFromFileToDirectory(
		badRecord, badUpdatePath, temp.path, CancellationToken() );
	CHECK( failedUpdate.status == WindowsModelStore::InstallStatus::Failed );
	CHECK( readFile(firstRevision.path, firstRevisionBytes) && firstRevisionBytes == bytes );

	const std::wstring cancelledModelPath = temp.file(L"manager-cancelled-update.bin");
	const std::string cancelledBytes = std::string("\x6c\x6d\x67\x67", 4) + "cancelled model payload";
	CHECK( writeFile(cancelledModelPath, cancelledBytes) );
	std::string cancelledDigest;
	CHECK( SUCCEEDED(WindowsFileHash::sha256File(cancelledModelPath, cancelledDigest)) );
	ModelCatalogue::Record cancelledRecord = smallRecord;
	cancelledRecord.sha256 = cancelledDigest.c_str();
	const auto cancelledUpdate = WindowsModelStore::installCatalogueRevisionFromFileToDirectory(
		cancelledRecord, cancelledModelPath, temp.path, CancellationToken(),
		[]( std::uint64_t, std::uint64_t, bool, void* ) noexcept { return false; } );
	CHECK( cancelledUpdate.status == WindowsModelStore::InstallStatus::Cancelled );
	std::wstring cancelledLeaf;
	CHECK( WindowsModelStore::toWideUtf8(ModelCatalogue::managedFileName(cancelledRecord), cancelledLeaf) );
	const std::wstring cancelledTarget = temp.path + L"\\" + cancelledLeaf;
	CHECK( GetFileAttributesW(cancelledTarget.c_str()) == INVALID_FILE_ATTRIBUTES );
	CHECK( readFile(firstRevision.path, firstRevisionBytes) && firstRevisionBytes == bytes );
	std::wstring updatePartPattern = temp.path + L"\\model-update-*.part";
	WIN32_FIND_DATAW updatePartData{};
	HANDLE updatePartSearch = FindFirstFileW(updatePartPattern.c_str(), &updatePartData);
	CHECK( updatePartSearch == INVALID_HANDLE_VALUE );
	if( updatePartSearch != INVALID_HANDLE_VALUE ) FindClose(updatePartSearch);

	const std::wstring nextModelPath = temp.file(L"manager-next-revision.bin");
	const std::string nextBytes = std::string("\x6c\x6d\x67\x67", 4) + "next model revision";
	CHECK( writeFile(nextModelPath, nextBytes) );
	std::string nextDigest;
	CHECK( SUCCEEDED(WindowsFileHash::sha256File(nextModelPath, nextDigest)) );
	ModelCatalogue::Record nextRecord = smallRecord;
	nextRecord.sha256 = nextDigest.c_str();
	const auto secondRevision = WindowsModelStore::installCatalogueRevisionFromFileToDirectory(
		nextRecord, nextModelPath, temp.path, CancellationToken() );
	CHECK( secondRevision.status == WindowsModelStore::InstallStatus::Installed );
	CHECK( secondRevision.path != firstRevision.path );
	CHECK( readFile(firstRevision.path, firstRevisionBytes) && firstRevisionBytes == bytes );
	std::string secondRevisionBytes;
	CHECK( readFile(secondRevision.path, secondRevisionBytes) && secondRevisionBytes == nextBytes );

	const std::wstring legacyRevisionPath = temp.path + L"\\whisper.medium-" +
		std::wstring(wideHandleDigest.begin(), wideHandleDigest.begin() + 12) + L".bin";
	CHECK( CopyFileW(firstRevision.path.c_str(), legacyRevisionPath.c_str(), TRUE) != FALSE );
	std::vector<WindowsModelStore::ManagedRevision> inventory;
	CHECK( SUCCEEDED(WindowsModelStore::enumerateManagedRevisions(temp.path, inventory)) );
	bool foundFirst = false, foundSecond = false, foundLegacy = false;
	for( const auto& revision : inventory )
	{
		CHECK( revision.modelId == "whisper.medium" );
		CHECK( revision.format == ModelCatalogue::FileFormat::ClassicGgml );
		if( revision.digest == handleDigest ) foundFirst = true;
		if( revision.digest == nextDigest ) foundSecond = true;
		if( revision.digest == handleDigest.substr(0, 12) ) foundLegacy = true;
	}
	CHECK( foundFirst && foundSecond && foundLegacy );

	std::string legacyActualDigest;
	CHECK( SUCCEEDED(WindowsModelImporter::verifyFile(legacyRevisionPath,
		handleDigest.substr(0, 12), ModelCatalogue::FileFormat::ClassicGgml,
		verifiedBytes, &legacyActualDigest)) );
	CHECK( legacyActualDigest == handleDigest );
	HANDLE legacyDirectory = INVALID_HANDLE_VALUE, legacyFile = INVALID_HANDLE_VALUE;
	std::uint64_t legacyBytes = 0;
	CHECK( SUCCEEDED(WindowsModelStore::openVerifiedModelForLoad(
		legacyRevisionPath, legacyActualDigest, legacyDirectory, legacyFile, legacyBytes)) );
	CHECK( legacyBytes == bytes.size() );
	if( legacyFile != INVALID_HANDLE_VALUE ) CloseHandle(legacyFile);
	if( legacyDirectory != INVALID_HANDLE_VALUE ) CloseHandle(legacyDirectory);

	std::string actualDigest;
	CHECK( SUCCEEDED(WindowsModelImporter::verifyFile(firstRevision.path, handleDigest,
		ModelCatalogue::FileFormat::ClassicGgml, verifiedBytes, &actualDigest)) );
	CHECK( actualDigest == handleDigest );
	CHECK( WindowsModelStore::removeManagedFile(firstRevision.path, temp.path, firstRevision.path, handleDigest) ==
		HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED) );
	const std::string wrongRemovalDigest(64, '0');
	CHECK( FAILED(WindowsModelStore::removeManagedFile(secondRevision.path, temp.path, {}, wrongRemovalDigest)) );
	CHECK( GetFileAttributesW(secondRevision.path.c_str()) != INVALID_FILE_ATTRIBUTES );
	HANDLE protectedDirectory = INVALID_HANDLE_VALUE, protectedRevision = INVALID_HANDLE_VALUE;
	std::uint64_t protectedBytes = 0;
	CHECK( SUCCEEDED(WindowsModelStore::openVerifiedModelForLoad(
		firstRevision.path, handleDigest, protectedDirectory, protectedRevision, protectedBytes)) );
	CHECK( protectedBytes == bytes.size() );
	std::string wrongLoadDigest(64, '0');
	HANDLE rejectedDirectory = INVALID_HANDLE_VALUE, rejectedFile = INVALID_HANDLE_VALUE;
	std::uint64_t rejectedBytes = 0;
	CHECK( FAILED(WindowsModelStore::openVerifiedModelForLoad(
		firstRevision.path, wrongLoadDigest, rejectedDirectory, rejectedFile, rejectedBytes)) );
	CHECK( rejectedDirectory == INVALID_HANDLE_VALUE && rejectedFile == INVALID_HANDLE_VALUE && rejectedBytes == 0 );
	if( protectedRevision != INVALID_HANDLE_VALUE && protectedDirectory != INVALID_HANDLE_VALUE )
	{
		const std::wstring replacementPath = temp.file(L"manager-replacement.bin");
		CHECK( writeFile(replacementPath, nextBytes) );
		CHECK( !MoveFileExW(replacementPath.c_str(), firstRevision.path.c_str(), MOVEFILE_REPLACE_EXISTING) );
		CHECK( FAILED(WindowsModelStore::removeManagedFile(firstRevision.path, temp.path, {}, handleDigest)) );
		std::string protectedDigest;
		CHECK( SUCCEEDED(WindowsFileHash::sha256FileHandle(protectedRevision, protectedDigest)) );
		CHECK( protectedDigest == handleDigest );
		CloseHandle(protectedRevision);
		CloseHandle(protectedDirectory);
	}
	CHECK( SUCCEEDED(WindowsModelStore::removeManagedFile(firstRevision.path, temp.path, {}, handleDigest)) );
	CHECK( GetFileAttributesW(firstRevision.path.c_str()) == INVALID_FILE_ATTRIBUTES );
	CHECK( SUCCEEDED(WindowsModelStore::removeManagedFile(secondRevision.path, temp.path, {}, nextDigest)) );
}

int main( int argc, char** argv )
{
	if( argc == 2 && std::strcmp( argv[1], "--process-child-output" ) == 0 )
	{
		std::puts( "runner-line-one" );
		std::puts( "runner-line-two" );
		std::fflush( stdout );
		return 0;
	}
	if( argc == 2 && std::strcmp( argv[1], "--process-child-exit" ) == 0 )
	{
		std::puts( "runner-nonzero-exit" );
		std::fflush( stdout );
		return 7;
	}
	if( argc == 2 && std::strcmp( argv[1], "--process-child-slow" ) == 0 )
	{
		for( int i = 0; i < 200; ++i )
		{
			std::puts( "runner-slow-output" );
			std::fflush( stdout );
			Sleep( 50 );
		}
		return 0;
	}

	if( argc == 6 && std::strcmp( argv[1], "--mock-chunk-child" ) == 0 )
	{
		const std::wstring resultPath( argv[2], argv[2] + std::strlen( argv[2] ) );
		const std::wstring markerPath( argv[3], argv[3] + std::strlen( argv[3] ) );
		const std::string mode( argv[4] );
		const std::string content = mode == "first" ?
			"1\n00:00:10,000 --> 00:00:12,000\nfirst chunk\n\n" :
			( mode == "second" ? "1\n00:00:10,000 --> 00:00:12,000\nsecond chunk\n\n" : "not a valid SRT result\n" );
		if( !writeFile( resultPath, content ) ) return 8;
		std::string previous;
		int count = readFile( markerPath, previous ) ? std::atoi( previous.c_str() ) : 0;
		++count;
		if( !writeFile( markerPath, std::to_string( count ) ) ) return 9;
		std::puts( "mock-chunk-process-finished" );
		std::fflush( stdout );
		return std::atoi( argv[5] );
	}
	const HRESULT comHr = CoInitializeEx( nullptr, COINIT_MULTITHREADED );
	const bool uninitializeCom = SUCCEEDED( comHr );
	if( FAILED( comHr ) && comHr != RPC_E_CHANGED_MODE )
	{
		std::printf( "CoInitializeEx failed: 0x%08lX\n", (unsigned long)comHr );
		return 1;
	}
	const HRESULT mfHr = MFStartup( MF_VERSION );
	if( FAILED( mfHr ) )
	{
		std::printf( "MFStartup failed: 0x%08lX\n", (unsigned long)mfHr );
		if( uninitializeCom ) CoUninitialize();
		return 1;
	}
	CAppModule module;
	HRESULT hr = module.Init( nullptr, GetModuleHandleW( nullptr ) );
	if( FAILED( hr ) )
	{
		std::printf( "CAppModule::Init failed: 0x%08lX\n", (unsigned long)hr );
		return 1;
	}

	struct ModuleLifetime
	{
		CAppModule& module;
		~ModuleLifetime() { module.Term(); }
	} lifetime{ module };

	TempDirectory temp;
	CHECK( temp.create() );
	if( !temp.path.empty() )
	{
		testBuiltinWhisperParams();
		testBuiltinWhisperAudioBuffer();
		testCudaDeviceProbeProtocol();
		testVerifiedFileHashCache( temp );
		testOutputTransaction( temp );
		testTranscriptionJobHost( temp );
		testTranscriptionJobHostEngineComposition( temp );
		testWavChunk( temp );
		testJobWorkspace( temp );
		testCudaChunkSessionPublicationCleanup( temp );
		testChunkRestartLifecycle( temp );
		testCudaRuntimeDirectorySelection( temp );
			testCudaLargePeMemoryMapping( temp );
			testCudaPeImportStringSectionBoundary( temp );
		testCudaJournalIdentity();
		testCudaCompanionManifestAuthentication( temp );
		testTranscribeCudaProcessAndDeviceRegistry();
		testEngineOutputPartialCudaPolicy();
		testVulkanChunkEngineIdentity();
		testVulkanChunkRunnerLifecycle( temp );
		testTranscriptionAudioInputHost();
		testVulkanJobContext();
		testBuiltinWhisperExecutionHost();
		testVulkanJobExecutionHost();
		testEngineJobRuntimeProbe( temp );
		testEngineJobExecutionHost();
		testEngineJobObserverContract();
		testEngineJobLegacyServiceBoundary();
		testEngineJobExecutionServicesAdapterBoundary();
		testTranscriptionJobExecutionServices();
		testTranscriptionJobExecutionServicesFactory();
		testTranscriptionJobComposition();
		testHeadlessTranscriptionJobExecution();
		testHeadlessModelPathAndWindowsValidation();
		testHeadlessCancellationGateLifetime();
		testHeadlessEngineExecutionEvents();
		testVulkanJobServices( temp );
		testVulkanJobExecutorExecutionGate();
		testVulkanJobExecutorPreflight( temp );
		testVulkanJobExecutorSourceReader( temp );
		testVulkanExecutionHost( temp );
			testVulkanOutputCoordinatorIntegration( temp );
		testTranscriptionReviewHost( temp );
		testVulkanOutputReviewCoordinator();
		testVulkanAudioPreparation();
		testVulkanAudioInputHost( temp );
		testWindowsShortPath( temp );
		testCrispAsrEngineLocator( temp );
		testVulkanEngineLocator( temp );
		testExternalProcessRunner( temp );
		testModelManagerFileSafety( temp );
	}

	CComObject<ModuleProbe>* probe = nullptr;
	hr = CComObject<ModuleProbe>::CreateInstance( &probe );
	if( FAILED( hr ) || nullptr == probe )
	{
		std::printf( "CComObject::CreateInstance failed: 0x%08lX\n", (unsigned long)hr );
		return 2;
	}

	probe->AddRef();
	probe->Release();
	MFShutdown();
	if( uninitializeCom ) CoUninitialize();
	if( failures == 0 )
		std::puts( "ATL module and Stage 3 Windows file/journal tests passed." );
	else
		std::fprintf( stderr, "%d Windows test assertion(s) failed.\n", failures );
	return failures == 0 ? 0 : 1;
}
