#pragma once
#include <windows.h>
#include <string>
#include "TechnicalRefinement.h"
HRESULT showTranscriptEditor(HWND owner, const std::string& initialText,
    WhisperDesktop::Refinement::Format format, std::string& editedText);
