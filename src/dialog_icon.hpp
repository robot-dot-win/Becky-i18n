#pragma once

// Shared helper: apply the plug-in's application icon to a dialog title bar.
// Used by every dialog created from an in-memory template (About, Language).

#include <windows.h>
#include "resource.h"

namespace bki18n {

inline void apply_dialog_icon(HWND hDlg) {
    // The dialog is created by this DLL through DialogBoxIndirectParamW, so its
    // GWLP_HINSTANCE is the module handle used to load the embedded icon.
    HINSTANCE hInst = reinterpret_cast<HINSTANCE>(
        ::GetWindowLongPtrW(hDlg, GWLP_HINSTANCE));
    HICON hIcon = ::LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON));
    if (!hIcon) return;
    ::SendMessageW(hDlg, WM_SETICON, ICON_SMALL,
                   reinterpret_cast<LPARAM>(hIcon));
    ::SendMessageW(hDlg, WM_SETICON, ICON_BIG,
                   reinterpret_cast<LPARAM>(hIcon));
}

} // namespace bki18n
