#pragma once

#include <array>
#include <cstddef>
#include <limits>

namespace WhisperDesktop
{
	namespace ModelLoading
	{
		inline bool checkedTensorElementCount( const int* dimensions, size_t& elements ) noexcept
		{
			if( nullptr == dimensions )
				return false;
			elements = 1;
			for( size_t i = 0; i < 4; i++ )
			{
				if( dimensions[ i ] <= 0 )
					return false;
				const size_t value = static_cast<size_t>( dimensions[ i ] );
				if( elements > std::numeric_limits<size_t>::max() / value )
					return false;
				elements *= value;
			}
			return true;
		}

		inline bool checkedTensorElementCount( const std::array<int, 4>& dimensions, size_t& elements ) noexcept
		{
			return checkedTensorElementCount( dimensions.data(), elements );
		}

		inline bool checkedTensorByteCount( size_t elements, size_t blockSize, size_t typeSize, size_t& bytes ) noexcept
		{
			bytes = 0;
			if( 0 == blockSize || 0 == typeSize || 0 != elements % blockSize )
				return false;
			const size_t blocks = elements / blockSize;
			if( blocks > std::numeric_limits<size_t>::max() / typeSize )
				return false;
			bytes = blocks * typeSize;
			return true;
		}
	}
}
