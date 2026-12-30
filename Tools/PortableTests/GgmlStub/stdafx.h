#pragma once
// Intentionally empty PCH stub for the portable (g++) test builds.
//
// Whisper/Whisper/ggmlQuants.cpp starts with #include "stdafx.h" because the
// MSVC production build uses a precompiled header. The real
// Whisper/stdafx.h pulls in the Windows SDK and DirectX headers, which do
// not exist in the Linux/MinGW portable-test environment. ggmlQuants.cpp is
// otherwise self-contained (it includes ggmlQuants.h, <immintrin.h>,
// <string.h>, <assert.h> and <algorithm> itself), so an empty stub found
// via -ITools/PortableTests/GgmlStub is sufficient for the test TU that
// includes ggmlQuants.cpp (see GgmlDequantTests.cpp). Nothing in the
// production build sees this file.
