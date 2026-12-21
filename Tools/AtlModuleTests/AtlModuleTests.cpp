#include "../../Examples/WhisperDesktop/framework.h"
#include "../../Examples/WhisperDesktop/Utils/WTL/atlapp.h"
#include <atlcom.h>
#include <algorithm>
#include <atomic>
#include <thread>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "../../Examples/WhisperDesktop/JobWorkspace.h"
#include "../../Examples/WhisperDesktop/WavChunk.h"
#include "../../Examples/WhisperDesktop/OutputTransaction.h"
#include "../../Examples/WhisperDesktop/ChunkPlan.h"
#include "../../Examples/WhisperDesktop/ExternalProcessRunner.h"
#include "../../Examples/WhisperDesktop/WindowsShortPath.h"
#include "../../Examples/WhisperDesktop/WindowsVulkanEngineLocator.h"
#include "../../Examples/WhisperDesktop/CrispAsrEngineLocator.h"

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
#define CHECK( expression ) do { if( !( expression ) ) { std::printf( "FAIL line %d: %s\n", __LINE__, #expression ); ++failures; } } while( 0 )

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

	bool createTestWav( const std::wstring& path )
	{
		const std::uint32_t dataBytes = 16 * 2;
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
			WhisperDesktop::OutputTransaction transaction;
			CHECK( SUCCEEDED( transaction.begin( finalPath ) ) );
			CHECK( SUCCEEDED( transaction.file().Write( "new transcript", 14 ) ) );
			CHECK( writeFile( transaction.stagingPath() + L".audit.txt", "checked: 1" ) );
			CHECK( SUCCEEDED( transaction.publishTranscript( true ) ) );
			CHECK( SUCCEEDED( transaction.publishAuditReport() ) );
		}
		CHECK( readFile( finalPath, content ) && content == "new transcript" );
		CHECK( readFile( auditPath, content ) && content == "checked: 1" );

		{
			WhisperDesktop::OutputTransaction empty;
			CHECK( SUCCEEDED( empty.begin( finalPath ) ) );
			CHECK( FAILED( empty.publishTranscript( true ) ) );
		}
		CHECK( readFile( finalPath, content ) && content == "new transcript" );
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
		testOutputTransaction( temp );
		testWavChunk( temp );
		testJobWorkspace( temp );
		testWindowsShortPath( temp );
		testCrispAsrEngineLocator( temp );
		testVulkanEngineLocator( temp );
		testExternalProcessRunner( temp );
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
	if( failures == 0 )
		std::puts( "ATL module and Stage 3 Windows file/journal tests passed." );
	else
		std::printf( "%d Windows test assertion(s) failed.\n", failures );
	return failures == 0 ? 0 : 1;
}
