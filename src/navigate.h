#pragma once
#include <windows.h>
#include <string>

enum TargetKind { TARGET_NONE = 0, TARGET_EXPLORER, TARGET_TC, TARGET_DIALOG };

// Classifies a top-level window as a supported target.
TargetKind ClassifyWindow(HWND root);

// Folder currently shown by the target (filesystem path), or empty if unknown/virtual.
std::wstring GetCurrentFolder(HWND root, TargetKind kind);

// Opens a folder in a new Explorer window.
bool OpenInNewExplorer(const std::wstring& path);

// Switches the given target window to a folder. Fails silently.
bool NavigateTo(HWND root, TargetKind kind, const std::wstring& path);
