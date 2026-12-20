# Third-party notices

## Silero VAD v6.2.1

The optional speech-activity model `silero_vad.onnx` is from the Silero VAD project:
https://github.com/snakers4/silero-vad/tree/v6.2.1

Copyright (c) 2020-present Silero Team.

Licensed under the MIT License:

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

## ONNX Runtime 1.32.0

The CPU inference runtime is the Microsoft ONNX Runtime NuGet package:
https://www.nuget.org/packages/Microsoft.ML.OnnxRuntime/1.32.0

Copyright (c) Microsoft Corporation. Licensed under the MIT License.

## whisper.cpp v1.9.6 (optional Vulkan engine)

The optional `vulkan\whisper-cli.exe` is built from https://github.com/ggml-org/whisper.cpp/tree/v1.9.6 with its Vulkan backend.

MIT License

Copyright (c) 2023-2026 The ggml authors

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

## Optional GGUF engine

https://github.com/handy-computer/transcribe.cpp at fcdf11ce393741db1bf7a84c9d3b6d74c6684866.
See gguf-vulkan/LICENSE, LICENSE-ggml and THIRD-PARTY-LICENSES.md when packaged.

## JSON for Modern C++ 3.12.0
https://github.com/nlohmann/json/tree/v3.12.0

MIT License

Copyright (c) 2013-2025 Niels Lohmann

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.


## CrispASR (optional Vulkan engine)

The official Windows x86-64 Vulkan distribution is obtained from
https://github.com/CrispStrobe/CrispASR. Its exact release tag, asset size, and
SHA-256 digest are pinned in `.github/crispasr.lock.json`. The update helper is
`tools/update-crispasr.ps1`; the CI workflow verifies the digest before extraction.
The distribution's LICENSE file is bundled in the `CrispASR` application folder.
CrispASR engine code is licensed under MIT.

Models are downloaded separately and retain their own licenses. The engine's MIT
license does not apply to model weights. In particular, Quds v4 is CC-BY-NC-4.0
(non-commercial use only); check the selected model card before use.
