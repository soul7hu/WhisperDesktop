#pragma once
#include <cstddef>
#include <deque>
#include <string>
#include <vector>
#include "VulkanChunkResult.h"

namespace WhisperDesktop { namespace VulkanProcessOutput
{
	// Collects and classifies one Vulkan child-process attempt. It deliberately
	// has no WTL, Win32 process or UI dependency; callbacks report UI progress.
	struct ProcessOutput
	{
		std::deque<std::string> tail;
		std::string resultData;
		VulkanChunkResult::GgufJsonlBatch batch;
		std::vector<VulkanCli::Device> devices;
		int declaredDeviceCount = 0;
		int betterDevice = -1;
		bool reportedTranscribing = false;

		void resetAttempt()
		{
			tail.clear();
			resultData.clear();
			batch.reset();
			devices.clear();
			declaredDeviceCount = 0;
			betterDevice = -1;
			reportedTranscribing = false;
		}

		template<class OnRunning, class OnProgress>
		bool consumeLine( const std::string& line, bool gguf, const std::string& inputFile,
			std::size_t chunkIndex, std::size_t chunkCount, int attempt, int selectedDevice,
			OnRunning&& onRunning, OnProgress&& onProgress )
		{
			if( chunkCount == 0 )
				return false;

			if( gguf )
			{
				if( !line.empty() && line.front() == '{' )
				{
					if( !batch.consumeLine( line, inputFile ) )
						return false;
					resultData += line;
					resultData.push_back( '\n' );
					onRunning();
					onProgress( 0.1 + 0.9 *
						( static_cast<double>( chunkIndex ) + ( batch.received() ? 0.95 : 0.15 ) ) /
						static_cast<double>( chunkCount ) );
				}
				return true;
			}

			int percent = 0;
			if( VulkanCli::parseProgress( line, percent ) )
			{
				if( !reportedTranscribing )
				{
					onRunning();
					reportedTranscribing = true;
				}
				onProgress( 0.1 + 0.9 *
					( static_cast<double>( chunkIndex ) + static_cast<double>( percent ) / 100.0 ) /
					static_cast<double>( chunkCount ) );
				return true;
			}

			tail.push_back( line );
			if( tail.size() > 12 )
				tail.pop_front();

			int count = 0;
			VulkanCli::Device device;
			if( VulkanCli::parseDeviceCount( line, count ) )
				declaredDeviceCount = count;
			else if( VulkanCli::parseDevice( line, device ) )
			{
				devices.push_back( device );
				if( attempt == 0 && selectedDevice < 0 && declaredDeviceCount > 0 &&
					static_cast<int>( devices.size() ) == declaredDeviceCount )
				{
					betterDevice = VulkanCli::betterDevice( devices, 0 );
					if( betterDevice >= 0 )
						return false;
				}
			}
			return true;
		}
	};
} }
