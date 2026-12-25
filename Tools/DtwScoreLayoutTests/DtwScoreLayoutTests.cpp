#include "../../Whisper/Whisper/DtwStaging.h"

#include <cstdio>
#include <vector>

namespace
{
	bool runCase( uint32_t frames, uint32_t tokens, size_t allHeads, size_t firstHead, size_t selectedHeads )
	{
		const float untouched = -1234567.0f;
		const size_t slab = (size_t)frames * tokens;
		std::vector<float> staged( slab * selectedHeads );
		for( size_t head = 0; head < selectedHeads; head++ )
		{
			for( uint32_t token = 0; token < tokens; token++ )
			{
				for( uint32_t frame = 0; frame < frames; frame++ )
				{
					const size_t offset = head * slab + (size_t)token * frames + frame;
					staged[ offset ] = (float)( 100000 * head + 1000 * token + frame + 1 );
				}
			}
		}

		std::vector<float> actual( (size_t)tokens * frames * allHeads, untouched );
		DirectCompute::scatterDtwAttentionScores(
			staged.data(), actual.data(), frames, tokens, allHeads, firstHead, selectedHeads );

		for( uint32_t token = 0; token < tokens; token++ )
		{
			for( uint32_t frame = 0; frame < frames; frame++ )
			{
				for( size_t head = 0; head < allHeads; head++ )
				{
					const size_t destinationOffset =
						((size_t)token * frames + frame) * allHeads + head;
					float expected = untouched;
					if( head >= firstHead && head < firstHead + selectedHeads )
					{
						const size_t sourceHead = head - firstHead;
						const size_t sourceOffset =
							sourceHead * slab + (size_t)token * frames + frame;
						expected = staged[ sourceOffset ];
					}
					if( actual[ destinationOffset ] != expected )
					{
						std::printf(
							"Mismatch: M=%u N=%u token=%u frame=%u head=%zu expected=%g got=%g\n",
							frames, tokens, token, frame, head, expected, actual[ destinationOffset ] );
						return false;
					}
				}
			}
		}
		return true;
	}
}

int main()
{
	// Non-square shapes are intentional: they catch frame/token stride swaps.
	if( !runCase( 17, 5, 4, 1, 2 ) ||
		!runCase( 6, 13, 5, 2, 2 ) ||
		!runCase( 31, 3, 6, 0, 3 ) )
		return 1;

	std::puts( "DTW capture layout regression tests passed (3 non-square, multi-head cases)." );
	return 0;
}
