#pragma once
#include <windows.h>
#include <string>

enum MenuAction { MA_NONE, MA_NAVIGATE, MA_COPY, MA_ADD, MA_REMOVE, MA_CONFIGURE };

struct MenuResult {
    MenuAction action = MA_NONE;
    std::wstring path;   // raw (unexpanded) path for MA_NAVIGATE / MA_COPY
};

// Shows the folder menu at pt (screen coords). current = folder of the target window ("" if unknown).
MenuResult ShowFolderMenu(HWND owner, POINT pt, const std::wstring& current);

// Handles WM_MENUCHAR (digits 1-9 pick items). Returns the value for the window procedure.
LRESULT MenuOnMenuChar(WPARAM wp, LPARAM lp);
