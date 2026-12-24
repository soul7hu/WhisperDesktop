#pragma once
// Parser for the exact transcribe.cpp pinned CLI --list-devices protocol.
// A listed Vulkan GPU/IGPU proves that the child initialized its Vulkan backend
// and registered a physical device. Absence cannot identify the failed layer.
#include <cctype>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "EngineReadiness.h"

namespace WhisperDesktop { namespace TranscribeDeviceProbe
{
	struct Device
	{
		int index = -1;
		std::string description;
		std::string backendName;
		std::string type;
	};

	class Parser final
	{
		std::vector<Device> devices_;
		int pendingIndex_ = -1;
		std::string pendingDescription_;
		bool completed_ = false;

		static std::string_view trim( std::string_view value ) noexcept
		{
			while( !value.empty() && std::isspace( static_cast<unsigned char>( value.front() ) ) )
				value.remove_prefix( 1 );
			while( !value.empty() && std::isspace( static_cast<unsigned char>( value.back() ) ) )
				value.remove_suffix( 1 );
			return value;
		}

		static bool field( std::string_view line, std::string_view key, std::string_view& value ) noexcept
		{
			std::string token;
			token.reserve( key.size() + 1 );
			token.append( key );
			token.push_back( '=' );
			const std::size_t at = line.find( token );
			if( at == std::string_view::npos ||
				( at != 0 && !std::isspace( static_cast<unsigned char>( line[ at - 1 ] ) ) ) )
				return false;
			const std::size_t begin = at + token.size();
			std::size_t end = begin;
			while( end < line.size() && !std::isspace( static_cast<unsigned char>( line[ end ] ) ) )
				++end;
			if( end == begin )
				return false;
			value = line.substr( begin, end - begin );
			return true;
		}

		bool parseHeading( std::string_view line ) noexcept
		{
			line = trim( line );
			if( line.size() < 3 || line.front() != '[' )
				return false;
			std::size_t i = 1;
			int index = 0;
			std::size_t digits = 0;
			while( i < line.size() && std::isdigit( static_cast<unsigned char>( line[ i ] ) ) )
			{
				if( digits >= 6 )
					return false;
				index = index * 10 + ( line[ i ] - '0' );
				++i;
				++digits;
			}
			if( digits == 0 || i >= line.size() || line[ i ] != ']' )
				return false;
			++i;
			pendingIndex_ = index;
			pendingDescription_ = std::string( trim( line.substr( i ) ) );
			return true;
		}

	public:
		void consumeLine( std::string_view rawLine )
		{
			const std::string_view line = trim( rawLine );
			if( line.empty() )
				return;
			if( parseHeading( line ) )
				return;

			std::string_view kind, type, name;
			if( !field( line, "kind", kind ) || !field( line, "type", type ) )
				return;

			if( kind == "vulkan" && ( type == "gpu" || type == "igpu" ) &&
				field( line, "name", name ) )
			{
				Device device;
				device.index = pendingIndex_;
				device.description = pendingDescription_.empty()
					? std::string( name ) : pendingDescription_;
				device.backendName = std::string( name );
				device.type = std::string( type );
				bool duplicate = false;
				for( const Device& existing : devices_ )
					if( device.index >= 0 && existing.index == device.index )
						duplicate = true;
				if( !duplicate )
					devices_.push_back( std::move( device ) );
			}
			pendingIndex_ = -1;
			pendingDescription_.clear();
		}

		bool finish( int processExitCode ) noexcept
		{
			completed_ = processExitCode == 0;
			return completed_;
		}

		bool completed() const noexcept { return completed_; }
		bool hasVulkanDevice() const noexcept { return completed_ && !devices_.empty(); }
		const std::vector<Device>& devices() const noexcept { return devices_; }

		void applyEvidence( EngineReadiness::EvidenceSet& evidence ) const noexcept
		{
			// A positive Vulkan device enumeration proves the backend initialized,
			// driver-facing enumeration succeeded, and a GPU/IGPU was registered.
			// Negative or failed results cannot safely identify which layer is absent.
			if( hasVulkanDevice() )
			{
				evidence.runtime = EngineReadiness::Evidence::Present;
				evidence.driver = EngineReadiness::Evidence::Present;
				evidence.device = EngineReadiness::Evidence::Present;
			}
		}
	};
} }
