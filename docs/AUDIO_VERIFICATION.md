# Conservative audio verification of repeated subtitles

The audio check is deliberately limited to suspicious repeated subtitle spans. It does not
attempt to repair silent cues, missing speech, fast text, or timeline problems.

## Decision process

1. Detect near-identical consecutive cues, repeated short cycles (for example `A, B, A, B, A, B`),
   and a phrase repeated many times inside one cue.
2. Compare only cues whose normalized text matches. MFCC features and DTW compare their audio,
   relative to a baseline built from unrelated cues in the same recording. This is important for
   multi-line refrains: the checker compares A with A and B with B, not A with B.
3. If the matching audio is similar, preserve the original subtitles as a likely genuine refrain.
4. If the acoustic comparison is uncertain or cannot be calibrated from the recording, preserve
   the entire original span. No subtitle is deleted or collapsed in this case.
5. Only when the repeated-text cues have clearly different audio does the app run a fresh
   no-context decode of the suspicious span with the already-loaded built-in Whisper model. It
   tries shorter clips at detected pauses if the first decode is unusable.
6. A replacement is accepted only when the decode is non-empty, non-repeating, has mean token
   probability of at least 0.75, covers at least 65% of speech frames when the speech map is reliable,
   and differs from the original repeated text. Otherwise, the original subtitle span is preserved.

The verifier stages changes and applies them only after all spans have been checked. Cancellation,
failed decoding, low confidence, unclear acoustic evidence, or excessive suspicion leaves the
original subtitle cues unchanged. It never automatically drops a cue, collapses a refrain to one
copy, or inserts missing speech.

## Diagnostics and control

When a span is checked, `<output file>.audit.txt` records the span, decision, acoustic distance ratio,
text agreement, confidence and decoded text. These reports are useful for assessing thresholds on
real recordings.

Audio verification is enabled by default. Set the DWORD value
`HKCU\SOFTWARE\const.me\WhisperDesktop\audioVerify` to `0` to disable it and restore the previous
text-only Vulkan loop fallback.

## Conservative built-in silence fast path

The built-in DirectCompute engine also checks each resident PCM window before decoding.
It skips a window only when every sample is at or below 1e-7 in normalized float amplitude
(near digital zero). The checked interval is clipped to the selected transcription range and is
at most 30 seconds. This is intentionally much stricter than a speech/noise threshold: quiet
speech, music, and ordinary background audio continue through the decoder. The gate is
allocation-free, clears the previous text prompt across a confirmed silent gap, and reports the
skipped duration in the log. It is available for full-buffer runs; streamed runs do not expose
the PCM window to this check.

The same strict measurement now applies to streamed audio. The MEL streamer measures the exact
10 ms PCM chunks belonging to a complete window before the decoder runs. The single-threaded
streamer loads only the required PCM chunks and reuses them if decoding is needed; the
multi-threaded streamer waits for the corresponding queued chunks under its existing lock. A
partial, unavailable or non-finite window fails open and is decoded normally.

## Uncertain decode intervals

When all six built-in decode attempts fail, the one-second interval that is skipped is retained
as a diagnostic time range. Adjacent or overlapping skips are combined, and the context exposes
the ranges through a read-only native diagnostics method. The Windows app includes the exact
ranges in its completion note. These intervals are not inserted into subtitles or treated as
proven silence; they mean the decoder could not produce a trustworthy result for that part.

This is a performance and hallucination-prevention guard for confirmed digital silence, not a
general VAD, a CPU reroute, or a watchdog. It does not decide whether a non-zero window contains
speech.

## Limits

The acoustic thresholds are provisional and have only been exercised with synthetic speech-like
audio. MFCC/DTW is supporting evidence, not a speech recognizer: music, accompaniment, room noise
and vocal performance changes can affect the comparison. The fresh decode uses the same loaded
Whisper model, so it is not an independent model opinion. When any evidence is uncertain, the
original subtitle span is retained. Real recordings, especially Persian speech and music, must be
tested before considering the thresholds calibrated.

## Built-in decoder repeat guard

The built-in decoder distinguishes repetition inside one audio window from similarity between
adjacent windows. A long periodic token tail within a single window can still trigger the normal
retry sequence. Similar or identical text in the preceding accepted window is only written to
the debug log: it is not grounds for rejecting the current decode, because repeated lyrics and
genuine refrains are common. The accepted text is retained, while prompt history is cleared
before the next window so one refrain does not bias the following decode.
