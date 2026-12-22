# Opt-in serializer benchmark (Patch 65)

This standalone developer tool compares the production TranscriptSerializer with a benchmark-only reconstruction of the pre-Patch64 formatting path. The reference logic is based on the serializer at commit 01ef2daaf7dd4c7acd69ac6b7bb3fc55d9b832a4 (blob 7826bafe89273c7c12813d34a6f7085f7075f634). It is not part of transcription or the application and is not a pass/fail performance gate.

## Scope

Both writers consume the same deterministic, prebuilt cue collection and exercise Text, timestamped Text, SubRip/SRT, and WebVTT. The benchmark does not measure transcription, GPU inference, file output, or application runtime.

## Build and run

From the repository root, use a Visual Studio Developer PowerShell for MSVC:

    cl /nologo /std:c++17 /EHsc /O2 /DNDEBUG /utf-8 /I Examples\WhisperDesktop Tools\SerializerBenchmark\main.cpp /Fe:SerializerBenchmark.exe
    .\SerializerBenchmark.exe

Or use GCC/Clang:

    g++ -std=c++17 -O3 -DNDEBUG -Wall -Wextra -Wpedantic -I Examples/WhisperDesktop Tools/SerializerBenchmark/main.cpp -o serializer-benchmark
    ./serializer-benchmark

Optional arguments are [cue-count] [repetitions-per-sample] [odd-sample-count]. Defaults are 50000, 3, and 7; sample count must be odd and between 3 and 31. Cue count is limited to 2,000,000 and repetitions to 100. Example:

    ./serializer-benchmark 100000 5 9

## Method and interpretation

- English and Persian cue data is prepared before measurement and reused by both implementations.
- Complete output strings are compared byte-for-byte before timing. A byte count and FNV-1a digest are also checked through a non-allocating sink; mismatch aborts the benchmark.
- Both writers are warmed. The implementation order alternates across repeated samples, and median plus max-minus-min spread are reported.
- The timed sink only counts bytes and updates a hash; it does not construct an output string. Ordinary global C++ new/new[] allocations are counted in a separate untimed pass.
- Output includes cues/second, bytes/second, and ordinary global-new requests/bytes per serialization.

There is deliberately no timing threshold. Compare optimized builds on the same otherwise-idle machine with identical compiler and flags. Hosted CI timings are informational and noisy. Allocation counts are implementation-specific: the counter intercepts ordinary global C++ new/new[]; aligned allocation forms and direct C allocator calls such as malloc are not counted.

The tool writes only to stdout/stderr and does not create or modify transcript files.
