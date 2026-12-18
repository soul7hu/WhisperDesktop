# Refine an existing Persian transcript

Build WhisperCpp.sln in Release x64. In Transcribe Audio File, choose **Refine existing output...** and select a UTF-8 TXT, segment SRT or VTT export (up to 4 MiB). This is separate from transcription and does not open the original media. The normal application still requires loading a model to reach this dialog.

The offline engine has two conservative sources of suggestions:

- A spelled-letter matcher for common acronyms (VPN, DNS, API, AES, GGUF, VAD, ASR, and others). If the uppercase acronym occurs elsewhere in the same file, that is only supporting context; it does not verify the current occurrence.
- A small curated Persian-to-English pronunciation list for terms such as «ریوز» → Reuse and «یوزج» → Usage. These are exact phrase candidates, not fuzzy guesses. The list is deliberately small and is intended to grow into a user-editable terminology file after testing.

No AI model, internet connection, audio analysis, or automatic replacement is used. Every proposed edit requires explicit approval. The original file is never overwritten; a separate numbered `.refined` copy is created only when at least one change is accepted. Cancel discards all decisions.

Offsets are byte-based and edits are restricted to transcript payload lines. Timestamps, cue numbering, line endings and all unaccepted text are copied unchanged. Arabic yeh/kaf variants, zero-width non-joiners, and common Persian punctuation are normalized only for matching, not in the output.

Use segment-level SRT, not word-level SRT. The SRT format itself does not identify whether cues came from segment or word output, so this tool cannot reliably infer that distinction. VTT metadata blocks and subtitle lines containing markup are skipped. This is a review assistant, not a proofreader: candidates are not acoustic evidence and may be wrong.

Portable tests:
```sh
g++ -std=c++17 -O2 Tools/PortableTests/main.cpp -o portable-tests
./portable-tests
```

Windows manual checks: test TXT, timestamped TXT, segment SRT and VTT; confirm Cancel, no-match, repeated saves, filename collisions, invalid UTF-8, Arabic-script variants, and byte-compare unchanged timestamps and unaccepted content. Also test with the source audio moved away.
