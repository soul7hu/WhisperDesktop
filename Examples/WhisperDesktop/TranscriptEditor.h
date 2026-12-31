#pragma once
#include <windows.h>
#include <string>
#include "TechnicalRefinement.h"

// Everything the host hands to the embedded editor page. Both destinations
// are optional: an empty path disables the matching save button.
struct TranscriptEditorRequest
{
    std::string initialText;
    WhisperDesktop::Refinement::Format format = WhisperDesktop::Refinement::Format::Srt;
    std::wstring sourcePath;          // "Replace original" target; empty disables that button
    std::wstring refinedCopyPath;     // "Save a copy" target; empty disables that button
    std::wstring terminologyPayload;  // TSV lines for the Toolbox Terminology section; may be empty
    std::wstring silencePayload;      // comma-separated quiet-moment timestamps (ms); may be empty
    std::wstring audioPath;           // optional media file for in-editor cue playback (virtual-host mapped); empty disables it
};

struct TranscriptEditorResult
{
    std::string editedText;
    std::wstring savedPath;
    bool saved = false;
    bool replacedOriginal = false;
};

// Opens the modal transcript editor. Saves happen inside the editor host
// (the page stays open and reports the saved path), so on S_OK the caller
// only needs to reflect result.savedPath / result.replacedOriginal.
HRESULT showTranscriptEditor(HWND owner, const TranscriptEditorRequest& request, TranscriptEditorResult& result);
