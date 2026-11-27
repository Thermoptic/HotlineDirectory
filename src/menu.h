#pragma once
#include <windows.h>
#include <string>

// Shows the folder menu at pt (screen coords). Returns the chosen path, or empty if cancelled.
std::wstring ShowFolderMenu(HWND owner, POINT pt);
