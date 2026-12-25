# Third-party notices and licensing

This project is a personal-use fork of `Const-me/Whisper`, with the intermediate fork `sffxzzp/WhisperDesktop` as its immediate source. The upstream project identifies its source licence as Mozilla Public License 2.0 (MPL-2.0). The original `LICENSE` file is retained; do not remove or replace it.

- Original project: https://github.com/Const-me/Whisper
- Intermediate fork: https://github.com/sffxzzp/WhisperDesktop
- This fork: https://github.com/soul7hu/WhisperDesktop
- Whisper implementation ancestry: https://github.com/ggml-org/whisper.cpp

The original project README describes this as a Windows port of `whisper.cpp`, which in turn implements OpenAI Whisper. The existing source and copyright/license notices are retained. The reviewed changes and additional fixes in this test branch are modifications to the existing MPL-2.0-covered source; the MPL-2.0 obligations continue to apply to covered files and their modifications.

The VAD source already contains an attribution comment linking the algorithm to Mohammad Moattar and Mahdi Homayoonpoor's 2009 article and the `panmasuo/voice-activity-detection` implementation. That attribution is retained. No new external implementation has been copied into this patch set.

No new code has been copied from `whisper.cpp`, Voxora, or other third-party repositories in this work. They were reviewed only as possible references. If code is later borrowed, record the exact repository, commit, file, licence, copyright notice, and any required attribution before merging it.

This notice is informational and is not a substitute for the licence texts included with the respective projects.
