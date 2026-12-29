#pragma once

#include <cstddef>
#include <cstdint>
#include <cwchar>
#include <string>
#include <utility>
#include <vector>

namespace WhisperDesktop
{
namespace HeadlessJob
{
	enum class OutputMode : std::uint8_t { File, None };
	enum class OutputFormat : std::uint8_t { Text, TextTimestamps, SubRip, WebVtt, SubRipWords };
		enum class Engine : std::uint8_t
		{
			BuiltinWhisper, AutoVulkan, WhisperCppVulkan, TranscribeCppVulkan,
			WhisperCppCuda, TranscribeCppCuda
		};
	enum class VadMode : std::uint8_t { SavedDefault, Disabled, ExplicitModel };
	enum class AudioVerification : std::uint8_t { SavedDefault, Enabled, Disabled };

	struct Request
	{
		std::wstring inputPath;
		std::wstring outputPath;
		std::wstring modelPathOverride;
		std::wstring languageCode = L"en";
		std::wstring vadModelPath;
		OutputMode outputMode = OutputMode::File;
		OutputFormat outputFormat = OutputFormat::SubRip;
		Engine engine = Engine::BuiltinWhisper;
		VadMode vadMode = VadMode::SavedDefault;
		AudioVerification audioVerification = AudioVerification::SavedDefault;
		bool translate = false;
		bool replaceOutput = false;
		bool outputChoiceSpecified = false;
		bool formatSpecified = false;
		bool languageSpecified = false;
		bool translateSpecified = false;
		bool engineSpecified = false;
	};

	enum class ParseStatus : std::uint8_t { Success, HelpRequested, InvalidArguments };
	enum class ParseError : std::uint8_t
	{
		None,
		InvalidArgumentVector,
		HelpWithOtherArguments,
		UnknownOption,
		UnexpectedArgument,
		MissingOptionValue,
		DuplicateOption,
		ConflictingOptions,
		MissingInput,
		MissingOutputChoice,
		InvalidPath,
		InputAndOutputAreSame,
		InvalidFormat,
		InvalidEngine,
		UnsupportedEngine,
		InvalidLanguage,
		InvalidCombination
	};

	struct ParseResult
	{
		ParseStatus status = ParseStatus::InvalidArguments;
		ParseError error = ParseError::None;
		std::size_t argumentIndex = 0;
	};

	inline bool startsWithOption( const wchar_t* value ) noexcept
	{
		return value != nullptr && value[ 0 ] == L'-' && value[ 1 ] == L'-';
	}

	inline bool validPathArgument( const std::wstring& value ) noexcept
	{
		if( value.empty() ) return false;
		for( wchar_t ch : value )
		{
			if( ch < 32 || ch == L'<' || ch == L'>' || ch == L'"' ||
				ch == L'|' || ch == L'*' || ch == L'?' )
				return false;
		}
		return true;
	}

	inline wchar_t foldPathCharacter( wchar_t ch ) noexcept
	{
		if( ch == L'/' ) return L'\\';
		if( ch >= L'A' && ch <= L'Z' ) return static_cast<wchar_t>( ch - L'A' + L'a' );
		return ch;
	}

	inline bool samePathText( const std::wstring& left, const std::wstring& right ) noexcept
	{
		if( left.size() != right.size() ) return false;
		for( std::size_t i = 0; i < left.size(); ++i )
			if( foldPathCharacter( left[ i ] ) != foldPathCharacter( right[ i ] ) )
				return false;
		return true;
	}

	inline bool parseFormat( const std::wstring& value, OutputFormat& format ) noexcept
	{
		if( value == L"text" ) format = OutputFormat::Text;
		else if( value == L"text-timestamps" ) format = OutputFormat::TextTimestamps;
		else if( value == L"srt" ) format = OutputFormat::SubRip;
		else if( value == L"vtt" ) format = OutputFormat::WebVtt;
		else if( value == L"srt-words" ) format = OutputFormat::SubRipWords;
		else return false;
		return true;
	}

	inline bool parseEngine( const std::wstring& value, Engine& engine, ParseError& error ) noexcept
	{
		if( value == L"builtin" ) engine = Engine::BuiltinWhisper;
		else if( value == L"auto-vulkan" ) engine = Engine::AutoVulkan;
		else if( value == L"whispercpp-vulkan" ) engine = Engine::WhisperCppVulkan;
		else if( value == L"transcribecpp-vulkan" ) engine = Engine::TranscribeCppVulkan;
		else if( value == L"whispercpp-cuda" ) engine = Engine::WhisperCppCuda;
		else if( value == L"transcribecpp-cuda" ) engine = Engine::TranscribeCppCuda;
		else if( value == L"crispasr" ) { error = ParseError::UnsupportedEngine; return false; }
		else { error = ParseError::InvalidEngine; return false; }
		return true;
	}

	inline bool validLanguageCode( std::wstring& value ) noexcept
	{
		if( value.size() != 2 && value.size() != 3 ) return false;
		for( wchar_t& ch : value )
		{
			if( ch >= L'A' && ch <= L'Z' ) ch = static_cast<wchar_t>( ch - L'A' + L'a' );
			if( ch < L'a' || ch > L'z' ) return false;
		}
		return true;
	}

	inline ParseResult parseArguments( int argc, const wchar_t* const argv[], Request& request )
	{
		if( argc < 1 || argv == nullptr )
			return { ParseStatus::InvalidArguments, ParseError::InvalidArgumentVector, 0 };

		Request parsed;
		enum : std::uint32_t
		{
			Input = 1u << 0, Output = 1u << 1, NoOutput = 1u << 2, Format = 1u << 3,
			EngineOption = 1u << 4, Language = 1u << 5, Model = 1u << 6,
			Translate = 1u << 7, NoTranslate = 1u << 8, VadModel = 1u << 9,
			NoVad = 1u << 10, VerifyAudio = 1u << 11, NoVerifyAudio = 1u << 12,
			Replace = 1u << 13
		};
		std::uint32_t seen = 0;
		auto fail = []( ParseError error, std::size_t index ) noexcept
		{
			return ParseResult{ ParseStatus::InvalidArguments, error, index };
		};
		auto setSeen = [&]( std::uint32_t bit, std::size_t index ) noexcept -> bool
		{
			if( ( seen & bit ) != 0 ) return false;
			seen |= bit;
			(void)index;
			return true;
		};
		auto valueFor = [&]( int& index, std::wstring& value ) -> bool
		{
			if( index + 1 >= argc || argv[ index + 1 ] == nullptr ||
				startsWithOption( argv[ index + 1 ] ) )
				return false;
			value.assign( argv[ ++index ] );
			return !value.empty();
		};

		if( argc == 2 && argv[ 1 ] != nullptr && std::wcscmp( argv[ 1 ], L"--help" ) == 0 )
			return { ParseStatus::HelpRequested, ParseError::None, 1 };
		for( int i = 1; i < argc; ++i )
		{
			if( argv[ i ] == nullptr ) return fail( ParseError::InvalidArgumentVector, static_cast<std::size_t>( i ) );
			const std::wstring option( argv[ i ] );
			if( option == L"--help" ) return fail( ParseError::HelpWithOtherArguments, static_cast<std::size_t>( i ) );
			std::wstring value;
			if( option == L"--input" )
			{
				if( !setSeen( Input, i ) ) return fail( ParseError::DuplicateOption, i );
				if( !valueFor( i, value ) ) return fail( ParseError::MissingOptionValue, i );
				if( !validPathArgument( value ) ) return fail( ParseError::InvalidPath, i );
				parsed.inputPath = value;
			}
			else if( option == L"--output" )
			{
				if( !setSeen( Output, i ) ) return fail( ParseError::DuplicateOption, i );
				if( !valueFor( i, value ) ) return fail( ParseError::MissingOptionValue, i );
				if( !validPathArgument( value ) ) return fail( ParseError::InvalidPath, i );
				parsed.outputPath = value;
				parsed.outputMode = OutputMode::File;
				parsed.outputChoiceSpecified = true;
			}
			else if( option == L"--no-output" )
			{
				if( !setSeen( NoOutput, i ) ) return fail( ParseError::DuplicateOption, i );
				parsed.outputMode = OutputMode::None;
				parsed.outputChoiceSpecified = true;
			}
			else if( option == L"--format" )
			{
				if( !setSeen( Format, i ) ) return fail( ParseError::DuplicateOption, i );
				if( !valueFor( i, value ) ) return fail( ParseError::MissingOptionValue, i );
				if( !parseFormat( value, parsed.outputFormat ) ) return fail( ParseError::InvalidFormat, i );
				parsed.formatSpecified = true;
			}
			else if( option == L"--engine" )
			{
				if( !setSeen( EngineOption, i ) ) return fail( ParseError::DuplicateOption, i );
				if( !valueFor( i, value ) ) return fail( ParseError::MissingOptionValue, i );
				ParseError engineError = ParseError::InvalidEngine;
				if( !parseEngine( value, parsed.engine, engineError ) ) return fail( engineError, i );
				parsed.engineSpecified = true;
			}
			else if( option == L"--language" )
			{
				if( !setSeen( Language, i ) ) return fail( ParseError::DuplicateOption, i );
				if( !valueFor( i, value ) ) return fail( ParseError::MissingOptionValue, i );
				if( !validLanguageCode( value ) ) return fail( ParseError::InvalidLanguage, i );
				parsed.languageCode = value;
				parsed.languageSpecified = true;
			}
			else if( option == L"--model" )
			{
				if( !setSeen( Model, i ) ) return fail( ParseError::DuplicateOption, i );
				if( !valueFor( i, value ) ) return fail( ParseError::MissingOptionValue, i );
				if( !validPathArgument( value ) ) return fail( ParseError::InvalidPath, i );
				parsed.modelPathOverride = value;
			}
			else if( option == L"--translate" )
			{
				if( !setSeen( Translate, i ) ) return fail( ParseError::DuplicateOption, i );
				parsed.translate = true;
				parsed.translateSpecified = true;
			}
			else if( option == L"--no-translate" )
			{
				if( !setSeen( NoTranslate, i ) ) return fail( ParseError::DuplicateOption, i );
				parsed.translate = false;
				parsed.translateSpecified = true;
			}
			else if( option == L"--vad-model" )
			{
				if( !setSeen( VadModel, i ) ) return fail( ParseError::DuplicateOption, i );
				if( !valueFor( i, value ) ) return fail( ParseError::MissingOptionValue, i );
				if( !validPathArgument( value ) ) return fail( ParseError::InvalidPath, i );
				parsed.vadMode = VadMode::ExplicitModel;
				parsed.vadModelPath = value;
			}
			else if( option == L"--no-vad" )
			{
				if( !setSeen( NoVad, i ) ) return fail( ParseError::DuplicateOption, i );
				parsed.vadMode = VadMode::Disabled;
			}
			else if( option == L"--verify-audio" )
			{
				if( !setSeen( VerifyAudio, i ) ) return fail( ParseError::DuplicateOption, i );
				parsed.audioVerification = AudioVerification::Enabled;
			}
			else if( option == L"--no-audio-verification" )
			{
				if( !setSeen( NoVerifyAudio, i ) ) return fail( ParseError::DuplicateOption, i );
				parsed.audioVerification = AudioVerification::Disabled;
			}
			else if( option == L"--replace-output" )
			{
				if( !setSeen( Replace, i ) ) return fail( ParseError::DuplicateOption, i );
				parsed.replaceOutput = true;
			}
			else
				return fail( startsWithOption( argv[ i ] ) ? ParseError::UnknownOption : ParseError::UnexpectedArgument, i );
		}

		if( ( seen & Output ) && ( seen & NoOutput ) )
			return fail( ParseError::ConflictingOptions, 0 );
		if( ( seen & Translate ) && ( seen & NoTranslate ) )
			return fail( ParseError::ConflictingOptions, 0 );
		if( ( seen & VadModel ) && ( seen & NoVad ) )
			return fail( ParseError::ConflictingOptions, 0 );
		if( ( seen & VerifyAudio ) && ( seen & NoVerifyAudio ) )
			return fail( ParseError::ConflictingOptions, 0 );
		if( parsed.inputPath.empty() ) return fail( ParseError::MissingInput, 0 );
		if( !parsed.outputChoiceSpecified ) return fail( ParseError::MissingOutputChoice, 0 );
		if( parsed.outputMode == OutputMode::None )
		{
			if( ( seen & Format ) || parsed.replaceOutput )
				return fail( ParseError::InvalidCombination, 0 );
			parsed.outputFormat = OutputFormat::SubRip;
			parsed.outputPath.clear();
		}
		else
		{
			if( parsed.outputPath.empty() ) return fail( ParseError::MissingOutputChoice, 0 );
			if( samePathText( parsed.inputPath, parsed.outputPath ) )
				return fail( ParseError::InputAndOutputAreSame, 0 );
		}
		if( parsed.replaceOutput && parsed.outputMode != OutputMode::File )
			return fail( ParseError::InvalidCombination, 0 );
		request = std::move( parsed );
		return { ParseStatus::Success, ParseError::None, 0 };
	}
}
}
