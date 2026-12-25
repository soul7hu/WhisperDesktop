#pragma once
#include <windows.h>

class AppState;

// Opens the existing CrispASR options dialog without duplicating its controls or settings.
void showCrispAsrOptions( AppState& state, HWND owner );
