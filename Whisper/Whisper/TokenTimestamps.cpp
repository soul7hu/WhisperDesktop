#include "stdafx.h"
#include "TokenTimestamps.h"

namespace
{
	using Whisper::sModelParams;
	using HeadList = std::vector<std::pair<uint32_t, uint32_t>>;

	// [EXPERIMENTAL] Token-level timestamps with DTW: alignment heads of the models,
	// ported from whisper.cpp v1.7.6, which ported them from OpenAI whisper.timing.
	// English-only (.en) and multilingual models of the same size have different heads.

	const HeadList& aheadsTinyEn()
	{
		static const HeadList heads = { { 1, 0 }, { 2, 0 }, { 2, 5 }, { 3, 0 }, { 3, 1 }, { 3, 2 }, { 3, 3 }, { 3, 4 } };
		return heads;
	}

	const HeadList& aheadsTiny()
	{
		static const HeadList heads = { { 2, 2 }, { 3, 0 }, { 3, 2 }, { 3, 3 }, { 3, 4 }, { 3, 5 } };
		return heads;
	}

	const HeadList& aheadsBaseEn()
	{
		static const HeadList heads = { { 3, 3 }, { 4, 7 }, { 5, 1 }, { 5, 5 }, { 5, 7 } };
		return heads;
	}

	const HeadList& aheadsBase()
	{
		static const HeadList heads = { { 3, 1 }, { 4, 2 }, { 4, 3 }, { 4, 7 }, { 5, 1 }, { 5, 2 }, { 5, 4 }, { 5, 6 } };
		return heads;
	}

	const HeadList& aheadsSmallEn()
	{
		static const HeadList heads = { { 6, 6 }, { 7, 0 }, { 7, 3 }, { 7, 8 }, { 8, 2 }, { 8, 5 }, { 8, 7 }, { 9, 0 }, { 9, 4 }, { 9, 8 }, { 9, 10 }, { 10, 0 }, { 10, 1 }, { 10, 2 }, { 10, 3 }, { 10, 6 }, { 10, 11 }, { 11, 2 }, { 11, 4 } };
		return heads;
	}

	const HeadList& aheadsSmall()
	{
		static const HeadList heads = { { 5, 3 }, { 5, 9 }, { 8, 0 }, { 8, 4 }, { 8, 7 }, { 8, 8 }, { 9, 0 }, { 9, 7 }, { 9, 9 }, { 10, 5 } };
		return heads;
	}

	const HeadList& aheadsMediumEn()
	{
		static const HeadList heads = { { 11, 4 }, { 14, 1 }, { 14, 12 }, { 14, 14 }, { 15, 4 }, { 16, 0 }, { 16, 4 }, { 16, 9 }, { 17, 12 }, { 17, 14 }, { 18, 7 }, { 18, 10 }, { 18, 15 }, { 20, 0 }, { 20, 3 }, { 20, 9 }, { 20, 14 }, { 21, 12 } };
		return heads;
	}

	const HeadList& aheadsMedium()
	{
		static const HeadList heads = { { 13, 15 }, { 15, 4 }, { 15, 15 }, { 16, 1 }, { 20, 0 }, { 23, 4 } };
		return heads;
	}

	const HeadList& aheadsLargeV1()
	{
		static const HeadList heads = { { 9, 19 }, { 11, 2 }, { 11, 4 }, { 11, 17 }, { 22, 7 }, { 22, 11 }, { 22, 17 }, { 23, 2 }, { 23, 15 } };
		return heads;
	}

	const HeadList& aheadsLargeV2()
	{
		static const HeadList heads = { { 10, 12 }, { 13, 17 }, { 16, 11 }, { 16, 12 }, { 16, 13 }, { 17, 15 }, { 17, 16 }, { 18, 4 }, { 18, 11 }, { 18, 19 }, { 19, 11 }, { 21, 2 }, { 21, 3 }, { 22, 3 }, { 22, 9 }, { 22, 12 }, { 23, 5 }, { 23, 7 }, { 23, 13 }, { 25, 5 }, { 26, 1 }, { 26, 12 }, { 27, 15 } };
		return heads;
	}

	const HeadList& aheadsLargeV3()
	{
		static const HeadList heads = { { 7, 0 }, { 10, 17 }, { 12, 18 }, { 13, 12 }, { 16, 1 }, { 17, 14 }, { 19, 11 }, { 21, 4 }, { 24, 1 }, { 25, 6 } };
		return heads;
	}

	const HeadList& aheadsLargeV3Turbo()
	{
		static const HeadList heads = { { 2, 4 }, { 2, 11 }, { 3, 3 }, { 3, 6 }, { 3, 11 }, { 3, 14 } };
		return heads;
	}
}

namespace Whisper
{
	bool alignmentHeads( const sModelParams& mp, std::vector<std::pair<uint32_t, uint32_t>>& heads )
	{
		heads.clear();
		const bool multilingual = mp.n_vocab >= 51865;
		const int layers = mp.n_text_layer;
		const int headsPerLayer = mp.n_text_head;

		const HeadList* preset = nullptr;
		if( layers == 4 && mp.n_text_state == 1280 && headsPerLayer == 20 && mp.n_mels == 128 )
		    preset = &aheadsLargeV3Turbo();
		else if( layers == 32 )
		{
		    if( mp.n_text_state != 1280 || headsPerLayer != 20 )
		        return false;
		    preset = ( mp.n_mels == 128 ) ? &aheadsLargeV3() : &aheadsLargeV2();
		}
		else if( layers == 24 )
		{
		    if( mp.n_text_state != 1024 || headsPerLayer != 16 )
		        return false;
		    preset = multilingual ? &aheadsMedium() : &aheadsMediumEn();
		}
		else if( layers == 12 )
		{
		    if( mp.n_text_state != 768 || headsPerLayer != 12 )
		        return false;
		    preset = multilingual ? &aheadsSmall() : &aheadsSmallEn();
		}
		else if( layers == 6 )
		{
		    if( mp.n_text_state != 512 || headsPerLayer != 8 )
		        return false;
		    preset = multilingual ? &aheadsBase() : &aheadsBaseEn();
		}
		else if( layers == 4 )
		{
		    if( mp.n_text_state != 384 || headsPerLayer != 6 )
		        return false;
		    preset = multilingual ? &aheadsTiny() : &aheadsTinyEn();
		}
		else
		    return false;

		heads = *preset;
		// All heads must fit the model
		for( const auto& h : heads )
		{
			if( h.first >= (uint32_t)layers || h.second >= (uint32_t)headsPerLayer )
			{
				heads.clear();
				return false;
			}
		}
		return true;
	}
}
