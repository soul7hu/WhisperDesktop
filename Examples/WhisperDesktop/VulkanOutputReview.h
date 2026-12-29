#pragma once

// Compatibility namespace for the existing Vulkan service adapter. The
// implementation is now shared by every external engine.
#include "TranscriptionReviewPipeline.h"

namespace WhisperDesktop
{
	namespace VulkanOutputReview = TranscriptionReviewPipeline;
}
