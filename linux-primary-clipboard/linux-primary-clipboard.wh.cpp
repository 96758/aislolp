// ==WindhawkMod==
// @id              linux-primary-clipboard
// @name            Linux / Hyprland Primary Clipboard
// @description     Ultra-lightweight Hyprland/Linux-style primary selection: highlight text to copy into a separate buffer and middle-click (scroll click) to paste without overwriting Ctrl+C.
// @version         1.0.0
// @author          Antigravity
// @include         explorer.exe
// @compilerOptions -lgdi32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Linux / Hyprland Primary Clipboard

Brings the Linux / Hyprland **Primary Selection** workflow (`middle_click_paste`)
to Windows 11 (including IoT Enterprise LTSC 24H2) with minimal CPU and RAM use.

## How It Works
* **Highlight text** (drag-select, double-click, triple-click, or `Shift + Click`)
  to copy it into an independent **Primary Selection** buffer — your regular
  `Ctrl+C` clipboard (text, HTML, copied files, screenshots) is preserved.
* **Middle-click (scroll wheel click)** inside any text field, editor, address
  bar, or terminal to paste the Primary Selection right where you clicked.

## Ultra-Lightweight Architecture (~0% Idle CPU, < 0.5 MB RAM)
* **No global DLL injection**: Loads only into the single primary `explorer.exe`
  shell process (secondary Explorer processes stay dormant).
* **Zero UI Automation**: Never loads `UIAutomationCore.dll` and never wakes up
  Chromium/Electron accessibility trees (0 MB extra RAM in Chrome/Edge/VS Code/Discord).
* **Zero mouse-move overhead**: `WH_MOUSE_LL` returns on line 1 for `WM_MOUSEMOVE`,
  `WM_MOUSEWHEEL`, and `WM_MOUSEHWHEEL` — zero syscalls and zero locks even on
  1000Hz–8000Hz gaming mice.
* **2-thread non-blocking design**: The low-level mouse hook never sleeps, never
  touches the clipboard, and never calls `SendInput`; all clipboard and paste
  work runs asynchronously on a dedicated `HWND_MESSAGE` worker thread.
* **Windows Clipboard History friendly**: Temporary swaps are tagged with
  `ExcludeClipboardContentFromMonitorProcessing`, `CanIncludeInClipboardHistory=0`,
  and `CanUploadToCloudClipboard=0`.

## Native Compatibility
* **Taskbar & Windhawk mods**: Always passes through taskbar middle-clicks
  (100% compatible with *Middle click to close on the taskbar*, *Taskbar Volume
  Control*, *Windows 11 Taskbar Styler*, and *Hyprland UI Style*).
* **Browsers & Tabbed Apps**: Middle-clicking tabs closes them, and
  middle-clicking links (`Hand` cursor) opens them in a new tab as usual.
* **Terminals**: Uses `Ctrl+Shift+C` / `Ctrl+Shift+V` in Windows Terminal,
  Alacritty, WezTerm, Kitty, Tabby, Hyper, and Rio, and `Ctrl+Insert` /
  `Shift+Insert` in classic Console windows — never sends bare `Ctrl+C` (`SIGINT`).
* **Games & Password Managers**: Automatically skips fullscreen apps/games,
  Win32 password fields, and excluded processes.

> **Windows UIPI Note**: Because this mod runs inside the standard-privilege
> `explorer.exe` process (to avoid global injection and extra services), Windows
> security (UIPI) prevents intercepting clicks inside elevated (Administrator)
> windows. Normal applications work seamlessly.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- clipboardMode: primary
  $name: Clipboard mode
  $description: >-
    "Primary Selection" mimics Hyprland/Linux: highlighting copies into a
    separate buffer without overwriting Ctrl+C, and middle-click pastes it.
    "Direct System Clipboard" disables auto-copy on highlight and simply
    pastes your regular Ctrl+C clipboard on middle-click.
  $options:
  - primary: Primary Selection (Hyprland / Linux style)
  - systemClipboard: Direct System Clipboard (Paste Ctrl+C only)
- middleClickScope: smart
  $name: Middle-click paste detection
  $description: >-
    "Smart" pastes on I-beam text cursors, Win32 text fields, and terminals,
    while passing through browser tabs, links, empty pages, taskbar, and games.
    "Broad" pastes almost anywhere except tabs, links, taskbar, desktop, and
    fullscreen apps (useful for apps with custom non-standard text cursors).
  $options:
  - smart: Smart (Recommended)
  - broad: Broad (Include custom cursors)
- fallbackToSystemClipboard: true
  $name: Fallback to Ctrl+C clipboard when Primary is empty
  $description: >-
    If the Primary Selection buffer is empty (for example right after boot),
    middle-click pastes text from the standard Windows clipboard instead.
- focusClickBeforePaste: true
  $name: Click to focus and place caret before pasting
  $description: >-
    Mimics Linux/Hyprland by sending a left-click before pasting in non-terminal
    text fields so unfocused fields get focused and text inserts where you clicked.
- captureOnDoubleClick: true
  $name: Capture on double-click / triple-click
  $description: Automatically copies words/lines selected by double or triple clicking.
- captureOnShiftClick: true
  $name: Capture on Shift + Left-click
  $description: Automatically copies text selections extended with Shift + Click.
- dragThresholdPx: 6
  $name: Drag selection threshold (px)
  $description: Minimum mouse movement in pixels during a left-button drag to count as a text selection (2-50).
- clipboardRestoreDelayMs: 120
  $name: Clipboard restore delay after paste (ms)
  $description: >-
    Time to wait after sending paste before restoring your original Ctrl+C
    clipboard (40-500). Increase slightly if slow Electron apps paste the old clipboard.
- maxSelectionKB: 512
  $name: Max Primary buffer size (KB)
  $description: Caps memory kept in the Primary Selection buffer (16-4096 KB).
- maxClipboardBackupMB: 8
  $name: Max temporary clipboard backup size (MB)
  $description: >-
    Maximum size of existing clipboard data (such as screenshots) temporarily
    backed up during copy/paste and immediately freed afterward (0-64 MB).
    Set to 0 to back up text/file paths only.
- ignoreFullscreen: true
  $name: Ignore fullscreen apps and games
  $description: Automatically passes through all mouse clicks in fullscreen apps.
- excludedProcesses:
  - obs64.exe
  - Taskmgr.exe
  - KeePass.exe
  - KeePassXC.exe
  - 1Password.exe
  - Bitwarden.exe
  - blender.exe
  $name: Excluded processes
  $description: Executable names completely ignored by this mod (case-insensitive).
- ctrlShiftTerminals:
  - WindowsTerminal.exe
  - alacritty.exe
  - wezterm-gui.exe
  - kitty.exe
  - tabby.exe
  - hyper.exe
  - rio.exe
  $name: Modern terminals (Ctrl+Shift+C / Ctrl+Shift+V)
  $description: >-
    Terminal executables that use Ctrl+Shift+C and Ctrl+Shift+V so bare Ctrl+C
    is never sent to running commands.
*/
// ==/WindhawkModSettings==

#include <windhawk_utils.h>

#include <windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <cwctype>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_set>
#include <vector>

namespace {

constexpr wchar_t kSingleInstanceMutex[] = L"Local\\WindhawkLinuxPrimaryClipboard_Primary";
constexpr wchar_t kWorkerWindowClass[] = L"WindhawkLinuxPrimaryClipboard_Worker";
constexpr ULONG_PTR kSyntheticTag = 0x57484C50434C4950ULL;  // "WHLPCLIP"
constexpr DWORD kThreadStackReserve = 262144;               // 256 KB reservation

constexpr UINT WM_APP_CAPTURE = WM_APP + 1;
constexpr UINT WM_APP_PASTE = WM_APP + 2;
constexpr UINT WM_APP_RELOAD_SETTINGS = WM_APP + 3;
constexpr UINT WM_APP_SHUTDOWN = WM_APP + 4;

constexpr UINT_PTR TIMER_CAPTURE = 1;
constexpr UINT_PTR TIMER_RESTORE_CLIPBOARD = 2;

constexpr UINT kCaptureDebounceMs = 35;
constexpr UINT kShiftRetryMs = 35;
constexpr int kMaxShiftRetries = 8;
constexpr DWORD kMButtonSuppressTimeoutMs = 3000;
constexpr ULONGLONG kPidCacheTtlMs = 60000;
constexpr ULONGLONG kSysCursorRefreshMs = 30000;

enum class ClipboardMode : uint8_t {
    Primary = 0,
    SystemClipboard = 1,
};

enum class MiddleClickScope : uint8_t {
    Smart = 0,
    Broad = 1,
};

enum class CursorKind : uint8_t {
    Unknown = 0,
    IBeam = 1,
    Hand = 2,
    Arrow = 3,
    ResizeOrBusy = 4,
};

enum class TargetAppKind : uint8_t {
    Normal = 0,
    ModernTerminal = 1,      // Ctrl+Shift+C / Ctrl+Shift+V
    ClassicConsole = 2,      // Ctrl+Insert / Shift+Insert
    ShiftInsertTerminal = 3, // Auto-copy / Shift+Insert (PuTTY, mintty)
    TabbedApp = 4,           // Browsers, Explorer, Notepad, Electron editors
};

struct ModSettings {
    ClipboardMode clipboardMode = ClipboardMode::Primary;
    MiddleClickScope middleClickScope = MiddleClickScope::Smart;
    bool fallbackToSystemClipboard = true;
    bool focusClickBeforePaste = true;
    bool captureOnDoubleClick = true;
    bool captureOnShiftClick = true;
    int dragThresholdPx = 6;
    int clipboardRestoreDelayMs = 120;
    int maxSelectionKB = 512;
    int maxClipboardBackupMB = 8;
    bool ignoreFullscreen = true;
    std::unordered_set<std::wstring> excludedProcesses;
    std::unordered_set<std::wstring> ctrlShiftTerminals;
};

struct CaptureRequest {
    HWND targetHwnd = nullptr;
    HWND rootHwnd = nullptr;
    POINT downPt{};
    POINT upPt{};
    TargetAppKind appKind = TargetAppKind::Normal;
    DWORD clipSeqAtDown = 0;
    bool shiftWasDown = false;
    bool isWin32Edit = false;
};

struct PasteRequest {
    HWND targetHwnd = nullptr;
    HWND rootHwnd = nullptr;
    POINT pt{};
    TargetAppKind appKind = TargetAppKind::Normal;
};

struct SavedClipboardFormat {
    UINT format = 0;
    std::vector<uint8_t> data;
};

struct ClipboardBackup {
    bool valid = false;
    bool truncatedLargeBinary = false;
    std::vector<SavedClipboardFormat> formats;

    void Clear() {
        valid = false;
        truncatedLargeBinary = false;
        formats.clear();
        formats.shrink_to_fit();
    }
};

// Dynamic user32 function pointer (avoids import dependency issues)
using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
GetDpiForWindowFn g_pGetDpiForWindow = nullptr;

// Registered clipboard formats (initialized once on worker thread)
UINT g_cfExcludeMonitor = 0;
UINT g_cfCanIncludeHistory = 0;
UINT g_cfCanUploadCloud = 0;
UINT g_cfPreferredDropEffect = 0;
UINT g_cfHtml = 0;
UINT g_cfRtf = 0;
UINT g_cfPng = 0;

// Shared lifecycle & cross-thread handoff state
HANDLE g_instanceMutex = nullptr;
HANDLE g_workerThread = nullptr;
HANDLE g_hookThread = nullptr;
HANDLE g_workerReadyEvent = nullptr;
HANDLE g_hookReadyEvent = nullptr;
DWORD g_workerThreadId = 0;
DWORD g_hookThreadId = 0;
std::atomic<bool> g_isPrimaryInstance{false};
std::atomic<HWND> g_workerHwnd{nullptr};
std::atomic<bool> g_hasPrimaryText{false};
std::atomic<bool> g_hookInstalled{false};

std::mutex g_settingsMutex;
ModSettings g_sharedSettings;

// Single-slot mailboxes (HookThread writes under tiny lock, WorkerThread reads)
std::mutex g_captureReqMutex;
CaptureRequest g_pendingCaptureMailbox{};

std::mutex g_pasteReqMutex;
PasteRequest g_pendingPasteMailbox{};

// ---------------------------------------------------------------------------
// Utility Helpers
// ---------------------------------------------------------------------------

HMODULE GetCurrentModuleHandle() {
    HMODULE hMod = nullptr;
    GetModuleHandleExW(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<PCWSTR>(&GetCurrentModuleHandle), &hMod);
    return hMod;
}

std::wstring ToLowerTrim(PCWSTR str) {
    if (!str) {
        return {};
    }
    std::wstring s(str);
    size_t start = 0;
    while (start < s.size() && std::iswspace(s[start])) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && std::iswspace(s[end - 1])) {
        --end;
    }
    std::wstring out = s.substr(start, end - start);
    for (wchar_t& ch : out) {
        ch = static_cast<wchar_t>(std::towlower(ch));
    }
    return out;
}

bool EqualsIgnoreCase(const wchar_t* a, const wchar_t* b) {
    if (!a || !b) {
        return false;
    }
    return _wcsicmp(a, b) == 0;
}

bool StartsWithIgnoreCase(const wchar_t* str, const wchar_t* prefix) {
    if (!str || !prefix) {
        return false;
    }
    size_t len = wcslen(prefix);
    return _wcsnicmp(str, prefix, len) == 0;
}

UINT GetWindowDpiSafe(HWND hwnd) {
    if (g_pGetDpiForWindow && hwnd) {
        UINT dpi = g_pGetDpiForWindow(hwnd);
        if (dpi >= 72 && dpi <= 480) {
            return dpi;
        }
    }
    return 96;
}

void LoadStringSetSetting(PCWSTR settingName, std::unordered_set<std::wstring>& outSet) {
    outSet.clear();
    for (int i = 0;; ++i) {
        auto val = WindhawkUtils::StringSetting::make(L"%s[%d]", settingName, i);
        if (!val.get() || !*val.get()) {
            break;
        }
        std::wstring lower = ToLowerTrim(val.get());
        if (!lower.empty()) {
            outSet.insert(std::move(lower));
        }
    }
}

ModSettings ReadModSettings() {
    ModSettings s;

    {
        auto mode = WindhawkUtils::StringSetting::make(L"clipboardMode");
        if (mode.get() && wcscmp(mode.get(), L"systemClipboard") == 0) {
            s.clipboardMode = ClipboardMode::SystemClipboard;
        } else {
            s.clipboardMode = ClipboardMode::Primary;
        }
    }

    {
        auto scope = WindhawkUtils::StringSetting::make(L"middleClickScope");
        if (scope.get() && wcscmp(scope.get(), L"broad") == 0) {
            s.middleClickScope = MiddleClickScope::Broad;
        } else {
            s.middleClickScope = MiddleClickScope::Smart;
        }
    }

    s.fallbackToSystemClipboard = Wh_GetIntSetting(L"fallbackToSystemClipboard") != 0;
    s.focusClickBeforePaste = Wh_GetIntSetting(L"focusClickBeforePaste") != 0;
    s.captureOnDoubleClick = Wh_GetIntSetting(L"captureOnDoubleClick") != 0;
    s.captureOnShiftClick = Wh_GetIntSetting(L"captureOnShiftClick") != 0;
    s.dragThresholdPx = std::clamp(Wh_GetIntSetting(L"dragThresholdPx"), 2, 50);
    s.clipboardRestoreDelayMs = std::clamp(Wh_GetIntSetting(L"clipboardRestoreDelayMs"), 40, 500);
    s.maxSelectionKB = std::clamp(Wh_GetIntSetting(L"maxSelectionKB"), 16, 4096);
    s.maxClipboardBackupMB = std::clamp(Wh_GetIntSetting(L"maxClipboardBackupMB"), 0, 64);
    s.ignoreFullscreen = Wh_GetIntSetting(L"ignoreFullscreen") != 0;

    LoadStringSetSetting(L"excludedProcesses", s.excludedProcesses);
    LoadStringSetSetting(L"ctrlShiftTerminals", s.ctrlShiftTerminals);

    return s;
}

bool IsKeyPhysicallyDown(int vk) {
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

bool IsAnyCtrlAltWinDown() {
    return IsKeyPhysicallyDown(VK_CONTROL) ||
           IsKeyPhysicallyDown(VK_MENU) ||
           IsKeyPhysicallyDown(VK_LWIN) ||
           IsKeyPhysicallyDown(VK_RWIN);
}

bool IsShiftPhysicallyDown() {
    return IsKeyPhysicallyDown(VK_SHIFT);
}

// ---------------------------------------------------------------------------
// Window & Process Classification (Zero UIA, Zero Cross-Process SendMessage)
// ---------------------------------------------------------------------------

bool IsShellOrTaskbarClass(const wchar_t* cls) {
    if (!cls || !*cls) {
        return false;
    }
    static constexpr const wchar_t* kShellClasses[] = {
        L"Shell_TrayWnd",
        L"Shell_SecondaryTrayWnd",
        L"TaskListThumbnailWnd",
        L"NotifyIconOverflowWindow",
        L"TopLevelWindowForOverflowXamlIsland",
        L"Progman",
        L"WorkerW",
        L"MultitaskingViewFrame",
        L"ForegroundStaging",
        L"LivePreview",
        L"TaskManagerWindow",
        L"MSTaskSwWClass",
        L"MSTaskListWClass",
        L"TrayNotifyWnd",
        L"ReBarWindow32",
        L"Start",
        L"SysShadow",
        L"Tooltips_class32",
    };
    for (const wchar_t* name : kShellClasses) {
        if (EqualsIgnoreCase(cls, name)) {
            return true;
        }
    }
    return false;
}

bool IsNonTextWin32ControlClass(const wchar_t* cls) {
    if (!cls || !*cls) {
        return false;
    }
    static constexpr const wchar_t* kNonText[] = {
        L"Button",
        L"ScrollBar",
        L"ToolbarWindow32",
        L"msctls_trackbar32",
        L"SysHeader32",
        L"SysTabControl32",
        L"SysListView32",
        L"SysTreeView32",
        L"msctls_statusbar32",
    };
    for (const wchar_t* name : kNonText) {
        if (EqualsIgnoreCase(cls, name)) {
            return true;
        }
    }
    return false;
}

bool IsWin32EditClass(const wchar_t* cls) {
    return cls && EqualsIgnoreCase(cls, L"Edit");
}

bool IsKnownTextControlClass(const wchar_t* cls) {
    if (!cls || !*cls) {
        return false;
    }
    return EqualsIgnoreCase(cls, L"Edit") ||
           StartsWithIgnoreCase(cls, L"RichEdit") ||
           EqualsIgnoreCase(cls, L"Scintilla") ||
           EqualsIgnoreCase(cls, L"RICHEDIT50W") ||
           EqualsIgnoreCase(cls, L"RichEditD2DPT");
}

bool IsBuiltinExcludedProcess(const std::wstring& lowerExe) {
    static const std::unordered_set<std::wstring> kBuiltin = {
        L"shellexperiencehost.exe",
        L"shellhost.exe",
        L"lockapp.exe",
        L"screenclippinghost.exe",
        L"sndvol.exe",
        L"dwm.exe",
        L"csrss.exe",
        L"credentialuibroker.exe",
    };
    return kBuiltin.find(lowerExe) != kBuiltin.end();
}

bool IsKnownTabbedProcess(const std::wstring& lowerExe) {
    static const std::unordered_set<std::wstring> kTabbed = {
        L"chrome.exe",
        L"msedge.exe",
        L"brave.exe",
        L"firefox.exe",
        L"zen.exe",
        L"vivaldi.exe",
        L"opera.exe",
        L"opera_gx.exe",
        L"arc.exe",
        L"thorium.exe",
        L"floorp.exe",
        L"waterfox.exe",
        L"librewolf.exe",
        L"chromium.exe",
        L"explorer.exe",
        L"notepad.exe",
        L"notepad++.exe",
        L"code.exe",
        L"cursor.exe",
        L"antigravity.exe",
        L"sublime_text.exe",
        L"obsidian.exe",
    };
    return kTabbed.find(lowerExe) != kTabbed.end();
}

bool IsShiftInsertTerminalProcess(const std::wstring& lowerExe) {
    return lowerExe == L"mintty.exe" ||
           lowerExe == L"putty.exe" ||
           lowerExe == L"kitty_portable.exe";
}

bool IsFullscreenWindow(HWND rootHwnd) {
    if (!rootHwnd || !IsWindowVisible(rootHwnd)) {
        return false;
    }
    if (IsIconic(rootHwnd)) {
        return false;
    }

    // Standard framed/maximized windows are not exclusive/borderless fullscreen
    LONG_PTR style = GetWindowLongPtrW(rootHwnd, GWL_STYLE);
    if ((style & WS_CAPTION) == WS_CAPTION && (style & WS_THICKFRAME) != 0) {
        return false;
    }

    RECT rc{};
    if (!GetWindowRect(rootHwnd, &rc)) {
        return false;
    }

    HMONITOR hMon = MonitorFromWindow(rootHwnd, MONITOR_DEFAULTTONEAREST);
    if (!hMon) {
        return false;
    }
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(hMon, &mi)) {
        return false;
    }

    return rc.left <= mi.rcMonitor.left &&
           rc.top <= mi.rcMonitor.top &&
           rc.right >= mi.rcMonitor.right &&
           rc.bottom >= mi.rcMonitor.bottom;
}

bool IsPointInTopTabStrip(HWND rootHwnd, POINT pt, int dipHeight = 46) {
    RECT rc{};
    if (!GetWindowRect(rootHwnd, &rc)) {
        return false;
    }
    UINT dpi = GetWindowDpiSafe(rootHwnd);
    int stripPx = MulDiv(dipHeight, static_cast<int>(dpi), 96);
    return pt.y >= rc.top && pt.y < (rc.top + stripPx);
}

bool IsPointInClientArea(HWND hwnd, POINT screenPt) {
    RECT clientRc{};
    if (!GetClientRect(hwnd, &clientRc)) {
        return false;
    }
    POINT localPt = screenPt;
    if (!ScreenToClient(hwnd, &localPt)) {
        return false;
    }
    return PtInRect(&clientRc, localPt) != FALSE;
}

// ---------------------------------------------------------------------------
// HookThread-Owned Fast Caches (Lock-Free, Fixed-Size, Zero Heap Churn)
// ---------------------------------------------------------------------------

struct HookThreadState {
    ModSettings settings;

    // System cursor handles + hashes (refreshed lazily every 30s)
    ULONGLONG lastSysCursorRefreshTick = 0;
    HCURSOR hSysIBeam = nullptr;
    HCURSOR hSysHand = nullptr;
    HCURSOR hSysArrow = nullptr;
    HCURSOR hSysSizeNS = nullptr;
    HCURSOR hSysSizeWE = nullptr;
    HCURSOR hSysSizeNWSE = nullptr;
    HCURSOR hSysSizeNESW = nullptr;
    HCURSOR hSysSizeAll = nullptr;
    HCURSOR hSysWait = nullptr;
    HCURSOR hSysNo = nullptr;
    uint64_t hashSysIBeam = 0;
    uint64_t hashSysHand = 0;
    uint64_t hashSysArrow = 0;

    // Fixed 32-entry cursor classification ring cache
    struct CursorCacheEntry {
        HCURSOR handle = nullptr;
        CursorKind kind = CursorKind::Unknown;
    };
    std::array<CursorCacheEntry, 32> cursorCache{};
    size_t cursorCacheNext = 0;

    // Fixed 32-entry PID metadata ring cache
    struct PidCacheEntry {
        DWORD pid = 0;
        ULONGLONG tick = 0;
        bool excluded = false;
        TargetAppKind appKind = TargetAppKind::Normal;
    };
    std::array<PidCacheEntry, 32> pidCache{};
    size_t pidCacheNext = 0;

    // Left-button selection tracking
    bool lButtonDown = false;
    POINT lDownPt{};
    DWORD lDownTime = 0;
    HWND lDownHwnd = nullptr;
    HWND lDownRootHwnd = nullptr;
    RECT lDownRootRect{};
    CursorKind lDownCursor = CursorKind::Unknown;
    bool lDownShift = false;
    bool lDownInTabStrip = false;
    DWORD lDownClipSeq = 0;

    // Multi-click tracking
    POINT lastClickPt{};
    DWORD lastClickTime = 0;
    int clickCount = 0;

    // Middle-button interception state
    bool suppressMButtonUp = false;
    DWORD mDownTime = 0;
    PasteRequest pendingPaste{};

    static uint64_t HashBitmap(HBITMAP hbm) {
        if (!hbm) {
            return 0;
        }
        BITMAP bm{};
        if (GetObjectW(hbm, sizeof(bm), &bm) != sizeof(bm)) {
            return 0;
        }
        if (bm.bmWidth <= 0 || bm.bmHeight <= 0 || bm.bmWidthBytes <= 0) {
            return 0;
        }
        size_t byteCount = static_cast<size_t>(bm.bmWidthBytes) * static_cast<size_t>(bm.bmHeight);
        if (byteCount == 0 || byteCount > 65536) {
            return 0;
        }
        // Stack buffer avoids heap allocation for standard cursor sizes (<= 64x64 RGBA = 16KB)
        uint8_t stackBuf[16384];
        std::vector<uint8_t> heapBuf;
        uint8_t* bytes = stackBuf;
        if (byteCount > sizeof(stackBuf)) {
            heapBuf.resize(byteCount);
            bytes = heapBuf.data();
        }
        LONG copied = GetBitmapBits(hbm, static_cast<LONG>(byteCount), bytes);
        if (copied <= 0) {
            return 0;
        }
        uint64_t h = 14695981039346656037ULL;
        auto mix = [&h](uint64_t v) {
            h ^= v;
            h *= 1099511628211ULL;
        };
        mix(static_cast<uint64_t>(bm.bmWidth));
        mix(static_cast<uint64_t>(bm.bmHeight));
        mix(static_cast<uint64_t>(bm.bmBitsPixel));
        for (LONG i = 0; i < copied; ++i) {
            h ^= bytes[i];
            h *= 1099511628211ULL;
        }
        return h;
    }

    static uint64_t ComputeCursorHash(HCURSOR hCur, WORD* outResId = nullptr) {
        if (outResId) {
            *outResId = 0;
        }
        if (!hCur) {
            return 0;
        }
        ICONINFOEXW info{};
        info.cbSize = sizeof(info);
        if (!GetIconInfoExW(hCur, &info)) {
            return 0;
        }
        struct BitmapGuard {
            HBITMAP m;
            HBITMAP c;
            ~BitmapGuard() {
                if (m) DeleteObject(m);
                if (c) DeleteObject(c);
            }
        } guard{info.hbmMask, info.hbmColor};

        if (outResId) {
            *outResId = info.wResID;
        }

        uint64_t h = 14695981039346656037ULL;
        auto mix = [&h](uint64_t v) {
            h ^= v;
            h *= 1099511628211ULL;
        };
        mix(info.xHotspot);
        mix(info.yHotspot);
        mix(HashBitmap(info.hbmMask));
        mix(HashBitmap(info.hbmColor));
        return h;
    }

    void RefreshSystemCursorsIfNeeded(bool force = false) {
        ULONGLONG now = GetTickCount64();
        if (!force && lastSysCursorRefreshTick != 0 &&
            (now - lastSysCursorRefreshTick) < kSysCursorRefreshMs) {
            return;
        }
        lastSysCursorRefreshTick = now;

        HCURSOR newIBeam = LoadCursorW(nullptr, IDC_IBEAM);
        HCURSOR newHand = LoadCursorW(nullptr, IDC_HAND);
        HCURSOR newArrow = LoadCursorW(nullptr, IDC_ARROW);
        bool changed = (newIBeam != hSysIBeam || newHand != hSysHand || newArrow != hSysArrow);

        hSysIBeam = newIBeam;
        hSysHand = newHand;
        hSysArrow = newArrow;
        hSysSizeNS = LoadCursorW(nullptr, IDC_SIZENS);
        hSysSizeWE = LoadCursorW(nullptr, IDC_SIZEWE);
        hSysSizeNWSE = LoadCursorW(nullptr, IDC_SIZENWSE);
        hSysSizeNESW = LoadCursorW(nullptr, IDC_SIZENESW);
        hSysSizeAll = LoadCursorW(nullptr, IDC_SIZEALL);
        hSysWait = LoadCursorW(nullptr, IDC_WAIT);
        hSysNo = LoadCursorW(nullptr, IDC_NO);

        if (changed || force) {
            hashSysIBeam = ComputeCursorHash(hSysIBeam);
            hashSysHand = ComputeCursorHash(hSysHand);
            hashSysArrow = ComputeCursorHash(hSysArrow);
            cursorCache.fill({});
            cursorCacheNext = 0;
        }
    }

    CursorKind ClassifyCurrentCursor() {
        CURSORINFO ci{};
        ci.cbSize = sizeof(ci);
        if (!GetCursorInfo(&ci) || (ci.flags & CURSOR_SHOWING) == 0 || !ci.hCursor) {
            return CursorKind::Unknown;
        }

        RefreshSystemCursorsIfNeeded(false);
        HCURSOR hCur = ci.hCursor;

        // Ultra-fast direct handle checks
        if (hCur == hSysIBeam) return CursorKind::IBeam;
        if (hCur == hSysHand) return CursorKind::Hand;
        if (hCur == hSysArrow) return CursorKind::Arrow;
        if (hCur == hSysSizeNS || hCur == hSysSizeWE ||
            hCur == hSysSizeNWSE || hCur == hSysSizeNESW ||
            hCur == hSysSizeAll || hCur == hSysWait || hCur == hSysNo) {
            return CursorKind::ResizeOrBusy;
        }

        // Fast 32-entry cache check
        for (const auto& entry : cursorCache) {
            if (entry.handle == hCur) {
                return entry.kind;
            }
        }

        // One-time structural inspection for app-local/DPI-cloned cursor handles
        WORD resId = 0;
        uint64_t hash = ComputeCursorHash(hCur, &resId);
        CursorKind kind = CursorKind::Unknown;

        if (resId == 32513) {  // OCR_IBEAM
            kind = CursorKind::IBeam;
        } else if (resId == 32649) {  // OCR_HAND
            kind = CursorKind::Hand;
        } else if (resId == 32512) {  // OCR_NORMAL
            kind = CursorKind::Arrow;
        } else if (resId == 32642 || resId == 32643 || resId == 32644 ||
                   resId == 32645 || resId == 32646 || resId == 32514 || resId == 32648) {
            kind = CursorKind::ResizeOrBusy;
        } else if (hash != 0) {
            if (hash == hashSysIBeam) {
                kind = CursorKind::IBeam;
            } else if (hash == hashSysHand) {
                kind = CursorKind::Hand;
            } else if (hash == hashSysArrow) {
                kind = CursorKind::Arrow;
            }
        }

        cursorCache[cursorCacheNext] = {hCur, kind};
        cursorCacheNext = (cursorCacheNext + 1) % cursorCache.size();
        return kind;
    }

    void ClearPidCache() {
        pidCache.fill({});
        pidCacheNext = 0;
    }

    void QueryProcessInfo(DWORD pid, bool& outExcluded, TargetAppKind& outAppKind) {
        outExcluded = false;
        outAppKind = TargetAppKind::Normal;
        if (pid == 0) {
            return;
        }

        ULONGLONG now = GetTickCount64();
        for (const auto& entry : pidCache) {
            if (entry.pid == pid && (now - entry.tick) < kPidCacheTtlMs) {
                outExcluded = entry.excluded;
                outAppKind = entry.appKind;
                return;
            }
        }

        std::wstring lowerExe;
        HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (hProc) {
            wchar_t pathBuf[MAX_PATH * 2];
            DWORD len = static_cast<DWORD>(std::size(pathBuf));
            if (QueryFullProcessImageNameW(hProc, 0, pathBuf, &len) && len > 0) {
                const wchar_t* base = wcsrchr(pathBuf, L'\\');
                lowerExe = ToLowerTrim(base ? base + 1 : pathBuf);
            }
            CloseHandle(hProc);
        }

        if (!lowerExe.empty()) {
            if (IsBuiltinExcludedProcess(lowerExe) ||
                settings.excludedProcesses.find(lowerExe) != settings.excludedProcesses.end()) {
                outExcluded = true;
            } else if (settings.ctrlShiftTerminals.find(lowerExe) !=
                       settings.ctrlShiftTerminals.end()) {
                outAppKind = TargetAppKind::ModernTerminal;
            } else if (IsShiftInsertTerminalProcess(lowerExe)) {
                outAppKind = TargetAppKind::ShiftInsertTerminal;
            } else if (IsKnownTabbedProcess(lowerExe)) {
                outAppKind = TargetAppKind::TabbedApp;
            }
        }

        pidCache[pidCacheNext] = {pid, now, outExcluded, outAppKind};
        pidCacheNext = (pidCacheNext + 1) % pidCache.size();
    }

    bool InspectWindowAtPoint(POINT pt,
                              HWND& outHwnd,
                              HWND& outRootHwnd,
                              wchar_t (&outCls)[64],
                              wchar_t (&outRootCls)[64],
                              bool& outExcluded,
                              TargetAppKind& outAppKind) {
        outHwnd = WindowFromPoint(pt);
        if (!outHwnd) {
            return false;
        }
        outRootHwnd = GetAncestor(outHwnd, GA_ROOT);
        if (!outRootHwnd) {
            outRootHwnd = outHwnd;
        }

        outCls[0] = L'\0';
        outRootCls[0] = L'\0';
        GetClassNameW(outHwnd, outCls, static_cast<int>(std::size(outCls)));
        GetClassNameW(outRootHwnd, outRootCls, static_cast<int>(std::size(outRootCls)));

        // Never interfere with taskbar, desktop, start menu, or shell overlays
        if (IsShellOrTaskbarClass(outRootCls) || IsShellOrTaskbarClass(outCls)) {
            outExcluded = true;
            return false;
        }

        if (settings.ignoreFullscreen && IsFullscreenWindow(outRootHwnd)) {
            outExcluded = true;
            return false;
        }

        DWORD pid = 0;
        GetWindowThreadProcessId(outRootHwnd, &pid);
        QueryProcessInfo(pid, outExcluded, outAppKind);
        if (outExcluded) {
            return false;
        }

        // Refine terminal classification by window class (catches ConHost / Windows Terminal reliably)
        if (EqualsIgnoreCase(outRootCls, L"ConsoleWindowClass")) {
            outAppKind = TargetAppKind::ClassicConsole;
        } else if (EqualsIgnoreCase(outRootCls, L"CASCADIA_HOSTING_WINDOW_CLASS")) {
            outAppKind = TargetAppKind::ModernTerminal;
        } else if (EqualsIgnoreCase(outRootCls, L"PuTTY") || EqualsIgnoreCase(outRootCls, L"mintty")) {
            outAppKind = TargetAppKind::ShiftInsertTerminal;
        } else if (outAppKind == TargetAppKind::Normal &&
                   (EqualsIgnoreCase(outRootCls, L"Chrome_WidgetWin_1") ||
                    EqualsIgnoreCase(outRootCls, L"MozillaWindowClass") ||
                    EqualsIgnoreCase(outRootCls, L"CabinetWClass") ||
                    EqualsIgnoreCase(outRootCls, L"Notepad"))) {
            outAppKind = TargetAppKind::TabbedApp;
        }

        return true;
    }

    static bool IsTerminalKind(TargetAppKind kind) {
        return kind == TargetAppKind::ModernTerminal ||
               kind == TargetAppKind::ClassicConsole ||
               kind == TargetAppKind::ShiftInsertTerminal;
    }
};

// Owned exclusively by HookThreadProc
HookThreadState g_hookState;
HHOOK g_mouseHook = nullptr;

// ---------------------------------------------------------------------------
// Low-Level Mouse Hook (Hot Path — Must Return in Microseconds!)
// ---------------------------------------------------------------------------

LRESULT CALLBACK LowLevelMouseProc(int nCode, WPARAM wParam, LPARAM lParam) {
    // FAST PATH: 99.9% of events are WM_MOUSEMOVE / WM_MOUSEWHEEL / WM_MOUSEHWHEEL.
    // Short-circuit immediately with zero syscalls, zero locks, zero allocations!
    if (nCode != HC_ACTION ||
        wParam == WM_MOUSEMOVE ||
        wParam == WM_MOUSEWHEEL ||
        wParam == WM_MOUSEHWHEEL) {
        return CallNextHookEx(nullptr, nCode, wParam, lParam);
    }

    const auto* ms = reinterpret_cast<const MSLLHOOKSTRUCT*>(lParam);
    if (!ms || (ms->flags & LLMHF_INJECTED) != 0 || ms->dwExtraInfo == kSyntheticTag) {
        return CallNextHookEx(nullptr, nCode, wParam, lParam);
    }

    switch (wParam) {
        case WM_LBUTTONDOWN: {
            if (g_hookState.settings.clipboardMode != ClipboardMode::Primary) {
                g_hookState.lButtonDown = false;
                break;
            }

            DWORD now = ms->time;
            DWORD dblTime = GetDoubleClickTime();
            int dblCx = std::max(4, GetSystemMetrics(SM_CXDOUBLECLK));
            int dblCy = std::max(4, GetSystemMetrics(SM_CYDOUBLECLK));

            if (g_hookState.lastClickTime != 0 &&
                (now - g_hookState.lastClickTime) <= dblTime &&
                std::abs(ms->pt.x - g_hookState.lastClickPt.x) <= dblCx &&
                std::abs(ms->pt.y - g_hookState.lastClickPt.y) <= dblCy) {
                g_hookState.clickCount = std::min(g_hookState.clickCount + 1, 3);
            } else {
                g_hookState.clickCount = 1;
            }
            g_hookState.lastClickTime = now;
            g_hookState.lastClickPt = ms->pt;

            g_hookState.lButtonDown = true;
            g_hookState.lDownPt = ms->pt;
            g_hookState.lDownTime = now;
            g_hookState.lDownShift = IsShiftPhysicallyDown();
            g_hookState.lDownCursor = g_hookState.ClassifyCurrentCursor();
            g_hookState.lDownClipSeq = GetClipboardSequenceNumber();

            HWND hwnd = WindowFromPoint(ms->pt);
            HWND root = hwnd ? GetAncestor(hwnd, GA_ROOT) : nullptr;
            if (!root) root = hwnd;
            g_hookState.lDownHwnd = hwnd;
            g_hookState.lDownRootHwnd = root;
            if (root) {
                GetWindowRect(root, &g_hookState.lDownRootRect);
                g_hookState.lDownInTabStrip = IsPointInTopTabStrip(root, ms->pt, 46);
            } else {
                g_hookState.lDownRootRect = {};
                g_hookState.lDownInTabStrip = false;
            }
            break;
        }

        case WM_LBUTTONUP: {
            if (!g_hookState.lButtonDown) {
                break;
            }
            g_hookState.lButtonDown = false;

            if (g_hookState.settings.clipboardMode != ClipboardMode::Primary) {
                break;
            }
            if (IsAnyCtrlAltWinDown()) {
                break;
            }

            int dx = std::abs(ms->pt.x - g_hookState.lDownPt.x);
            int dy = std::abs(ms->pt.y - g_hookState.lDownPt.y);
            bool isDrag = (dx >= g_hookState.settings.dragThresholdPx ||
                           dy >= g_hookState.settings.dragThresholdPx);
            bool isMultiClick = (g_hookState.clickCount >= 2 &&
                                 g_hookState.settings.captureOnDoubleClick);
            bool isShiftClick = (g_hookState.lDownShift &&
                                 g_hookState.settings.captureOnShiftClick);

            if (!isDrag && !isMultiClick && !isShiftClick) {
                break;
            }

            // Skip if the user dragged or resized the window itself
            if (g_hookState.lDownRootHwnd && IsWindow(g_hookState.lDownRootHwnd)) {
                RECT upRect{};
                if (GetWindowRect(g_hookState.lDownRootHwnd, &upRect) &&
                    memcmp(&upRect, &g_hookState.lDownRootRect, sizeof(RECT)) != 0) {
                    break;
                }
            }

            CursorKind upCursor = g_hookState.ClassifyCurrentCursor();

            // Skip link clicks, resize drags, busy cursors
            if (g_hookState.lDownCursor == CursorKind::Hand ||
                g_hookState.lDownCursor == CursorKind::ResizeOrBusy ||
                upCursor == CursorKind::ResizeOrBusy) {
                break;
            }

            // Inspect the window where the drag/click STARTED, because Windows
            // routes mouse capture to the LBUTTONDOWN window even if the pointer
            // overshoots past the window border before LBUTTONUP.
            HWND hwnd = nullptr;
            HWND rootHwnd = nullptr;
            wchar_t cls[64]{};
            wchar_t rootCls[64]{};
            bool excluded = false;
            TargetAppKind appKind = TargetAppKind::Normal;
            if (!g_hookState.InspectWindowAtPoint(g_hookState.lDownPt, hwnd, rootHwnd, cls, rootCls,
                                                  excluded, appKind)) {
                break;
            }
            if (IsNonTextWin32ControlClass(cls)) {
                break;
            }

            bool isTerminal = HookThreadState::IsTerminalKind(appKind);
            bool isKnownText = IsKnownTextControlClass(cls);
            bool cursorIsIBeam = (g_hookState.lDownCursor == CursorKind::IBeam ||
                                  upCursor == CursorKind::IBeam);

            // Prevent dragging tabs/titlebars that happen to end over text
            if (g_hookState.lDownInTabStrip && g_hookState.lDownCursor != CursorKind::IBeam &&
                (appKind == TargetAppKind::TabbedApp || appKind == TargetAppKind::ModernTerminal)) {
                break;
            }

            bool shouldCapture = false;
            if (cursorIsIBeam || isKnownText) {
                shouldCapture = true;
            } else if (isTerminal) {
                if (appKind == TargetAppKind::ModernTerminal) {
                    shouldCapture = !g_hookState.lDownInTabStrip;
                } else {
                    shouldCapture = IsPointInClientArea(rootHwnd, g_hookState.lDownPt);
                }
            }

            if (!shouldCapture) {
                break;
            }

            HWND worker = g_workerHwnd.load(std::memory_order_acquire);
            if (worker) {
                CaptureRequest req{};
                req.targetHwnd = hwnd;
                req.rootHwnd = rootHwnd;
                req.downPt = g_hookState.lDownPt;
                req.upPt = ms->pt;
                req.appKind = appKind;
                req.clipSeqAtDown = g_hookState.lDownClipSeq;
                req.shiftWasDown = g_hookState.lDownShift;
                req.isWin32Edit = IsWin32EditClass(cls);

                {
                    std::lock_guard<std::mutex> lock(g_captureReqMutex);
                    g_pendingCaptureMailbox = req;
                }
                PostMessageW(worker, WM_APP_CAPTURE, 0, 0);
            }
            break;
        }

        case WM_MBUTTONDOWN: {
            g_hookState.suppressMButtonUp = false;

            // Pass through if any modifier key is held (Ctrl/Alt/Win/Shift)
            if (IsAnyCtrlAltWinDown() || IsShiftPhysicallyDown()) {
                break;
            }

            // Fast check: do we have anything to paste?
            bool hasTextToPaste = false;
            if (g_hookState.settings.clipboardMode == ClipboardMode::SystemClipboard) {
                hasTextToPaste = IsClipboardFormatAvailable(CF_UNICODETEXT) != FALSE;
            } else {
                hasTextToPaste = g_hasPrimaryText.load(std::memory_order_acquire) ||
                                 (g_hookState.settings.fallbackToSystemClipboard &&
                                  IsClipboardFormatAvailable(CF_UNICODETEXT) != FALSE);
            }
            if (!hasTextToPaste) {
                break;
            }

            CursorKind curKind = g_hookState.ClassifyCurrentCursor();
            // ALWAYS pass through links/buttons (Hand) and resize/busy cursors
            if (curKind == CursorKind::Hand || curKind == CursorKind::ResizeOrBusy) {
                break;
            }

            HWND hwnd = nullptr;
            HWND rootHwnd = nullptr;
            wchar_t cls[64]{};
            wchar_t rootCls[64]{};
            bool excluded = false;
            TargetAppKind appKind = TargetAppKind::Normal;
            if (!g_hookState.InspectWindowAtPoint(ms->pt, hwnd, rootHwnd, cls, rootCls, excluded,
                                                  appKind)) {
                break;
            }
            if (IsNonTextWin32ControlClass(cls)) {
                break;
            }

            bool isTerminal = HookThreadState::IsTerminalKind(appKind);
            bool isKnownText = IsKnownTextControlClass(cls);
            bool inTopTabStrip = IsPointInTopTabStrip(rootHwnd, ms->pt, 46);

            bool shouldIntercept = false;
            if (curKind == CursorKind::IBeam) {
                // Text field, editor, address bar, search box, etc.
                shouldIntercept = true;
            } else if (isKnownText && !inTopTabStrip) {
                shouldIntercept = true;
            } else if (isTerminal) {
                // Terminal viewport (below tab strip / inside client area)
                if (appKind == TargetAppKind::ModernTerminal) {
                    shouldIntercept = !inTopTabStrip;
                } else {
                    shouldIntercept = IsPointInClientArea(rootHwnd, ms->pt);
                }
            } else if (g_hookState.settings.middleClickScope == MiddleClickScope::Broad) {
                // Broad mode: allow everywhere except titlebar/tab strip
                if (IsPointInClientArea(rootHwnd, ms->pt)) {
                    if (appKind == TargetAppKind::TabbedApp && inTopTabStrip) {
                        shouldIntercept = false;
                    } else {
                        shouldIntercept = true;
                    }
                }
            }

            if (!shouldIntercept) {
                break;
            }

            g_hookState.suppressMButtonUp = true;
            g_hookState.mDownTime = ms->time;
            g_hookState.pendingPaste = {hwnd, rootHwnd, ms->pt, appKind};

            // Suppress WM_MBUTTONDOWN to prevent browser autoscroll / unwanted actions
            return 1;
        }

        case WM_MBUTTONUP: {
            if (!g_hookState.suppressMButtonUp) {
                break;
            }
            g_hookState.suppressMButtonUp = false;

            // Guard against stale suppression if an elevation prompt ate an earlier up event
            if ((ms->time - g_hookState.mDownTime) > kMButtonSuppressTimeoutMs) {
                break;
            }

            HWND worker = g_workerHwnd.load(std::memory_order_acquire);
            if (worker) {
                {
                    std::lock_guard<std::mutex> lock(g_pasteReqMutex);
                    g_pendingPasteMailbox = g_hookState.pendingPaste;
                }
                PostMessageW(worker, WM_APP_PASTE, 0, 0);
            }

            // Suppress WM_MBUTTONUP to complete the intercepted middle-click
            return 1;
        }

        default:
            break;
    }

    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

DWORD WINAPI HookThreadProc(LPVOID /*param*/) {
    // Reset transient hook state cleanly on startup
    g_hookState = HookThreadState{};
    g_hookInstalled.store(false, std::memory_order_release);

    // Load initial settings copy owned exclusively by HookThread
    {
        std::lock_guard<std::mutex> lock(g_settingsMutex);
        g_hookState.settings = g_sharedSettings;
    }
    g_hookState.RefreshSystemCursorsIfNeeded(true);

    // Ensure message queue exists before signaling ready
    MSG msg{};
    PeekMessageW(&msg, nullptr, WM_USER, WM_USER, PM_NOREMOVE);

    g_mouseHook = SetWindowsHookExW(WH_MOUSE_LL, LowLevelMouseProc, GetCurrentModuleHandle(), 0);
    if (!g_mouseHook) {
        Wh_Log(L"Failed to install WH_MOUSE_LL hook (err=%lu)", GetLastError());
    } else {
        g_hookInstalled.store(true, std::memory_order_release);
    }

    if (g_hookReadyEvent) {
        SetEvent(g_hookReadyEvent);
    }

    if (!g_mouseHook) {
        return 1;
    }

    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_APP_RELOAD_SETTINGS) {
            std::lock_guard<std::mutex> lock(g_settingsMutex);
            g_hookState.settings = g_sharedSettings;
            g_hookState.ClearPidCache();
            g_hookState.RefreshSystemCursorsIfNeeded(true);
            continue;
        }
        if (msg.message == WM_APP_SHUTDOWN) {
            break;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_mouseHook) {
        UnhookWindowsHookEx(g_mouseHook);
        g_mouseHook = nullptr;
    }
    return 0;
}

// ---------------------------------------------------------------------------
// WorkerThread: Clipboard Preservation, Capture, and Paste
// ---------------------------------------------------------------------------

struct WorkerThreadState {
    ModSettings settings;
    HWND hwnd = nullptr;

    std::wstring primaryText;
    ClipboardBackup savedClipboard;
    bool restorePending = false;
    DWORD expectedClipboardSeq = 0;

    bool captureScheduled = false;
    int shiftRetryCount = 0;
    CaptureRequest activeCapture{};
};

WorkerThreadState g_worker;

bool TryOpenClipboard(HWND ownerHwnd, int maxAttempts = 6, DWORD retryDelayMs = 5) {
    for (int i = 0; i < maxAttempts; ++i) {
        if (OpenClipboard(ownerHwnd)) {
            return true;
        }
        if (i + 1 < maxAttempts) {
            Sleep(retryDelayMs);
        }
    }
    return false;
}

void SetClipboardDwordMarker(UINT format, DWORD value) {
    if (format == 0) {
        return;
    }
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, sizeof(DWORD));
    if (!hMem) {
        return;
    }
    void* ptr = GlobalLock(hMem);
    if (ptr) {
        memcpy(ptr, &value, sizeof(DWORD));
        GlobalUnlock(hMem);
        if (!SetClipboardData(format, hMem)) {
            GlobalFree(hMem);
        }
    } else {
        GlobalFree(hMem);
    }
}

void TagClipboardAsInternal() {
    SetClipboardDwordMarker(g_cfExcludeMonitor, 0);
    SetClipboardDwordMarker(g_cfCanIncludeHistory, 0);
    SetClipboardDwordMarker(g_cfCanUploadCloud, 0);
}

ClipboardBackup SnapshotSystemClipboard(HWND ownerHwnd, size_t maxBytes) {
    ClipboardBackup backup;
    if (!TryOpenClipboard(ownerHwnd)) {
        return backup;
    }

    backup.valid = true;

    // Prioritize lightweight & essential formats first; cap total transient RAM strictly
    size_t textFileBudget = std::max<size_t>(maxBytes, 512 * 1024);  // Always preserve text/file paths up to 512KB
    size_t remainingTotal = std::max<size_t>(maxBytes, 512 * 1024);
    size_t imageBudget = maxBytes;

    auto trySaveFormat = [&](UINT fmt, size_t& budget) -> bool {
        if (fmt == 0 || !IsClipboardFormatAvailable(fmt)) {
            return false;
        }
        HANDLE hData = GetClipboardData(fmt);
        if (!hData) {
            return false;
        }
        // Verify handle is a genuine HGLOBAL (never touch GDI handles)
        if (GlobalFlags(hData) == GMEM_INVALID_HANDLE) {
            return false;
        }
        SIZE_T sz = GlobalSize(hData);
        if (sz == 0) {
            return false;
        }
        if (sz > budget || sz > remainingTotal) {
            return false;
        }
        const void* ptr = GlobalLock(hData);
        if (!ptr) {
            return false;
        }
        SavedClipboardFormat item;
        item.format = fmt;
        item.data.resize(sz);
        memcpy(item.data.data(), ptr, sz);
        GlobalUnlock(hData);

        budget -= sz;
        remainingTotal -= sz;
        backup.formats.push_back(std::move(item));
        return true;
    };

    // 1. Text & locale
    bool savedUnicode = trySaveFormat(CF_UNICODETEXT, textFileBudget);
    if (savedUnicode) {
        trySaveFormat(CF_LOCALE, textFileBudget);
    } else {
        trySaveFormat(CF_TEXT, textFileBudget);
    }

    // 2. Copied/cut files in Explorer
    if (trySaveFormat(CF_HDROP, textFileBudget)) {
        trySaveFormat(g_cfPreferredDropEffect, textFileBudget);
    }

    // 3. Rich text / HTML (only within image/general budget if maxBytes > 0)
    if (maxBytes > 0) {
        trySaveFormat(g_cfHtml, imageBudget);
        trySaveFormat(g_cfRtf, imageBudget);

        // 4. Images: prefer compact PNG first; fall back to DIB/DIBV5 if within budget
        bool savedPng = trySaveFormat(g_cfPng, imageBudget);
        bool savedDib = false;
        if (!savedPng) {
            savedDib = trySaveFormat(CF_DIB, imageBudget);
            if (!savedDib) {
                savedDib = trySaveFormat(CF_DIBV5, imageBudget);
            }
        }
        if (!savedPng && !savedDib &&
            (IsClipboardFormatAvailable(CF_DIB) || IsClipboardFormatAvailable(CF_DIBV5) ||
             (g_cfPng && IsClipboardFormatAvailable(g_cfPng)))) {
            backup.truncatedLargeBinary = true;
        }
    } else if (IsClipboardFormatAvailable(CF_DIB) || IsClipboardFormatAvailable(CF_DIBV5) ||
               (g_cfPng && IsClipboardFormatAvailable(g_cfPng))) {
        backup.truncatedLargeBinary = true;
    }

    CloseClipboard();
    return backup;
}

void RestoreSystemClipboard(HWND ownerHwnd, ClipboardBackup& backup) {
    if (!backup.valid) {
        backup.Clear();
        return;
    }

    if (TryOpenClipboard(ownerHwnd)) {
        EmptyClipboard();
        for (const auto& item : backup.formats) {
            if (item.data.empty()) {
                continue;
            }
            HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, item.data.size());
            if (!hMem) {
                continue;
            }
            void* dst = GlobalLock(hMem);
            if (dst) {
                memcpy(dst, item.data.data(), item.data.size());
                GlobalUnlock(hMem);
                if (!SetClipboardData(item.format, hMem)) {
                    GlobalFree(hMem);
                }
            } else {
                GlobalFree(hMem);
            }
        }
        TagClipboardAsInternal();
        CloseClipboard();
    }

    backup.Clear();
}

bool ReadClipboardUnicodeText(HWND ownerHwnd, size_t maxChars, std::wstring& outText) {
    outText.clear();
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT)) {
        return false;
    }
    if (!TryOpenClipboard(ownerHwnd)) {
        return false;
    }

    bool ok = false;
    HANDLE hData = GetClipboardData(CF_UNICODETEXT);
    if (hData && GlobalFlags(hData) != GMEM_INVALID_HANDLE) {
        SIZE_T bytes = GlobalSize(hData);
        const wchar_t* src = static_cast<const wchar_t*>(GlobalLock(hData));
        if (src && bytes >= sizeof(wchar_t)) {
            size_t maxWide = bytes / sizeof(wchar_t);
            size_t len = wcsnlen(src, std::min(maxWide, maxChars));
            if (len > 0) {
                outText.assign(src, len);
                ok = true;
            }
            GlobalUnlock(hData);
        }
    }
    CloseClipboard();
    return ok;
}

bool WritePrimaryTextToClipboard(HWND ownerHwnd, const std::wstring& text) {
    if (text.empty()) {
        return false;
    }
    if (!TryOpenClipboard(ownerHwnd)) {
        return false;
    }

    bool ok = false;
    EmptyClipboard();

    size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (hMem) {
        void* dst = GlobalLock(hMem);
        if (dst) {
            memcpy(dst, text.c_str(), bytes);
            GlobalUnlock(hMem);
            if (SetClipboardData(CF_UNICODETEXT, hMem)) {
                ok = true;
            } else {
                GlobalFree(hMem);
            }
        } else {
            GlobalFree(hMem);
        }
    }

    TagClipboardAsInternal();
    CloseClipboard();
    return ok;
}

void SendKeyShortcut(bool ctrl, bool shift, WORD vk, bool extended = false) {
    INPUT inputs[6]{};
    UINT count = 0;

    auto pushKey = [&](WORD key, bool up, bool ext) {
        INPUT& in = inputs[count++];
        in.type = INPUT_KEYBOARD;
        in.ki.wVk = key;
        in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(key, MAPVK_VK_TO_VSC));
        in.ki.dwFlags = (up ? KEYEVENTF_KEYUP : 0) | (ext ? KEYEVENTF_EXTENDEDKEY : 0);
        in.ki.dwExtraInfo = kSyntheticTag;
    };

    if (ctrl) pushKey(VK_LCONTROL, false, false);
    if (shift) pushKey(VK_LSHIFT, false, false);
    pushKey(vk, false, extended);
    pushKey(vk, true, extended);
    if (shift) pushKey(VK_LSHIFT, true, false);
    if (ctrl) pushKey(VK_LCONTROL, true, false);

    SendInput(count, inputs, sizeof(INPUT));
}

void SendSyntheticLeftClick() {
    INPUT inputs[2]{};
    inputs[0].type = INPUT_MOUSE;
    inputs[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
    inputs[0].mi.dwExtraInfo = kSyntheticTag;
    inputs[1].type = INPUT_MOUSE;
    inputs[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
    inputs[1].mi.dwExtraInfo = kSyntheticTag;
    SendInput(2, inputs, sizeof(INPUT));
}

void SendUnicodeStringDirectly(const std::wstring& text) {
    if (text.empty()) {
        return;
    }
    std::vector<INPUT> inputs;
    inputs.reserve(text.size() * 2);
    for (wchar_t ch : text) {
        INPUT down{};
        down.type = INPUT_KEYBOARD;
        down.ki.wScan = static_cast<WORD>(ch);
        down.ki.dwFlags = KEYEVENTF_UNICODE;
        down.ki.dwExtraInfo = kSyntheticTag;
        inputs.push_back(down);

        INPUT up = down;
        up.ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
        inputs.push_back(up);
    }
    SendInput(static_cast<UINT>(inputs.size()), inputs.data(), sizeof(INPUT));
}

void SendAppCopyShortcut(TargetAppKind kind) {
    switch (kind) {
        case TargetAppKind::ModernTerminal:
            SendKeyShortcut(true, true, 'C', false);
            break;
        case TargetAppKind::ClassicConsole:
            SendKeyShortcut(true, false, VK_INSERT, true);
            break;
        case TargetAppKind::ShiftInsertTerminal:
            // PuTTY/mintty auto-copy on select; Ctrl+Insert as safe non-SIGINT fallback
            SendKeyShortcut(true, false, VK_INSERT, true);
            break;
        default:
            SendKeyShortcut(true, false, 'C', false);
            break;
    }
}

void SendAppPasteShortcut(TargetAppKind kind) {
    switch (kind) {
        case TargetAppKind::ModernTerminal:
            SendKeyShortcut(true, true, 'V', false);
            break;
        case TargetAppKind::ClassicConsole:
        case TargetAppKind::ShiftInsertTerminal:
            SendKeyShortcut(false, true, VK_INSERT, true);
            break;
        default:
            SendKeyShortcut(true, false, 'V', false);
            break;
    }
}

bool TryReadWin32EditSelection(HWND hwnd, size_t maxChars, std::wstring& outText) {
    outText.clear();
    if (!hwnd || !IsWindow(hwnd)) {
        return false;
    }

    // Never capture from password fields
    LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    if ((style & ES_PASSWORD) != 0) {
        return true;  // Handled (explicitly refused)
    }
    DWORD_PTR pwChar = 0;
    if (SendMessageTimeoutW(hwnd, EM_GETPASSWORDCHAR, 0, 0, SMTO_ABORTIFHUNG, 40, &pwChar) &&
        pwChar != 0) {
        return true;  // Handled (explicitly refused)
    }

    DWORD selStart = 0;
    DWORD selEnd = 0;
    if (!SendMessageTimeoutW(hwnd, EM_GETSEL, reinterpret_cast<WPARAM>(&selStart),
                             reinterpret_cast<LPARAM>(&selEnd), SMTO_ABORTIFHUNG, 50, nullptr)) {
        return false;
    }
    if (selEnd <= selStart) {
        return true;  // Handled: Edit control has no active selection
    }

    DWORD_PTR totalLen = 0;
    if (!SendMessageTimeoutW(hwnd, WM_GETTEXTLENGTH, 0, 0, SMTO_ABORTIFHUNG, 50, &totalLen)) {
        return false;
    }
    if (totalLen == 0 || totalLen > maxChars || selEnd > totalLen) {
        return false;
    }

    std::wstring buf(static_cast<size_t>(totalLen) + 1, L'\0');
    DWORD_PTR copied = 0;
    if (!SendMessageTimeoutW(hwnd, WM_GETTEXT, totalLen + 1,
                             reinterpret_cast<LPARAM>(buf.data()), SMTO_ABORTIFHUNG, 60, &copied)) {
        return false;
    }
    if (selEnd <= copied) {
        outText.assign(buf.data() + selStart, selEnd - selStart);
        return true;
    }
    return false;
}

void FlushPendingClipboardRestoreIfSafe(bool force = false) {
    if (!g_worker.restorePending) {
        return;
    }
    KillTimer(g_worker.hwnd, TIMER_RESTORE_CLIPBOARD);
    g_worker.restorePending = false;

    DWORD currentSeq = GetClipboardSequenceNumber();
    if (force || currentSeq == g_worker.expectedClipboardSeq) {
        RestoreSystemClipboard(g_worker.hwnd, g_worker.savedClipboard);
    } else {
        // User manually copied something new during the restore window — keep their new clipboard!
        g_worker.savedClipboard.Clear();
    }
}

void StorePrimarySelection(std::wstring&& text) {
    if (text.empty()) {
        return;
    }
    size_t maxChars = static_cast<size_t>(g_worker.settings.maxSelectionKB) * 512;  // 1 KB = 512 UTF-16 chars
    if (text.size() > maxChars) {
        text.resize(maxChars);
    }
    g_worker.primaryText = std::move(text);
    g_hasPrimaryText.store(!g_worker.primaryText.empty(), std::memory_order_release);
}

void ExecuteCapture(const CaptureRequest& req) {
    if (g_worker.settings.clipboardMode != ClipboardMode::Primary) {
        return;
    }

    // Abort if any mouse button or conflicting modifier is currently held
    if (IsKeyPhysicallyDown(VK_LBUTTON) || IsKeyPhysicallyDown(VK_RBUTTON) ||
        IsKeyPhysicallyDown(VK_MBUTTON) || IsAnyCtrlAltWinDown()) {
        return;
    }

    // If Shift is still held (e.g. Shift+Click selection), wait briefly for release
    // so sending Ctrl+C doesn't accidentally become Ctrl+Shift+C (Browser DevTools!)
    if (IsShiftPhysicallyDown()) {
        if (g_worker.shiftRetryCount < kMaxShiftRetries) {
            ++g_worker.shiftRetryCount;
            SetTimer(g_worker.hwnd, TIMER_CAPTURE, kShiftRetryMs, nullptr);
            return;
        }
        return;
    }

    HWND fg = GetForegroundWindow();
    if (!fg || (req.rootHwnd && fg != req.rootHwnd)) {
        return;
    }

    size_t maxChars = static_cast<size_t>(g_worker.settings.maxSelectionKB) * 512;

    // Fast path 1: Native Win32 Edit control read (0 clipboard touches, 0 synthetic keys!)
    if (req.isWin32Edit) {
        std::wstring directText;
        if (TryReadWin32EditSelection(req.targetHwnd, maxChars, directText)) {
            if (!directText.empty()) {
                StorePrimarySelection(std::move(directText));
            }
            return;
        }
    }

    // Fast path 2: App already auto-copied on mouse-up (Windows Terminal copyOnSelect, PuTTY, mintty)
    if (GetClipboardSequenceNumber() != req.clipSeqAtDown) {
        std::wstring autoCopied;
        if (ReadClipboardUnicodeText(g_worker.hwnd, maxChars, autoCopied)) {
            StorePrimarySelection(std::move(autoCopied));
        }
        return;
    }

    // Before touching clipboard, ensure any pending paste restore is cleanly resolved
    // so we snapshot the user's true original Ctrl+C clipboard
    if (g_worker.restorePending) {
        FlushPendingClipboardRestoreIfSafe(false);
    }

    size_t maxBackupBytes = static_cast<size_t>(g_worker.settings.maxClipboardBackupMB) * 1024 * 1024;
    ClipboardBackup backup = SnapshotSystemClipboard(g_worker.hwnd, maxBackupBytes);
    if (!backup.valid) {
        return;
    }

    // Protect huge un-snapshottable binary clipboard data (e.g. giant uncompressed 4K bitmap)
    if (backup.truncatedLargeBinary) {
        backup.Clear();
        return;
    }

    DWORD seqBefore = GetClipboardSequenceNumber();
    SendAppCopyShortcut(req.appKind);

    bool changed = false;
    for (int i = 0; i < 16; ++i) {
        if (GetClipboardSequenceNumber() != seqBefore) {
            changed = true;
            break;
        }
        Sleep(5);
    }

    if (changed) {
        std::wstring captured;
        if (ReadClipboardUnicodeText(g_worker.hwnd, maxChars, captured)) {
            StorePrimarySelection(std::move(captured));
        }
        RestoreSystemClipboard(g_worker.hwnd, backup);
    } else {
        backup.Clear();
    }
}

void ExecutePaste(const PasteRequest& req) {
    // Cancel any pending capture so it cannot race with paste
    if (g_worker.captureScheduled) {
        KillTimer(g_worker.hwnd, TIMER_CAPTURE);
        g_worker.captureScheduled = false;
        g_worker.shiftRetryCount = 0;
    }

    bool useSystemDirect = (g_worker.settings.clipboardMode == ClipboardMode::SystemClipboard);
    if (!useSystemDirect && g_worker.primaryText.empty()) {
        if (g_worker.settings.fallbackToSystemClipboard &&
            IsClipboardFormatAvailable(CF_UNICODETEXT)) {
            useSystemDirect = true;
        } else {
            return;
        }
    }

    bool isTerminal = HookThreadState::IsTerminalKind(req.appKind);
    HWND fgBefore = GetForegroundWindow();
    bool targetAlreadyFocused = (req.rootHwnd && fgBefore == req.rootHwnd);

    // Focus unfocused window / move caret to clicked point (Hyprland/Linux behavior)
    bool shouldFocusClick = false;
    if (isTerminal) {
        // In terminals: only click if unfocused (never disturb tmux/vim inside focused terminal)
        shouldFocusClick = !targetAlreadyFocused;
    } else {
        shouldFocusClick = g_worker.settings.focusClickBeforePaste || !targetAlreadyFocused;
    }

    if (shouldFocusClick) {
        SendSyntheticLeftClick();
        if (!targetAlreadyFocused && req.rootHwnd) {
            for (int i = 0; i < 12; ++i) {
                Sleep(5);
                if (GetForegroundWindow() == req.rootHwnd) {
                    Sleep(10);
                    break;
                }
            }
        } else {
            Sleep(15);
        }
    }

    if (useSystemDirect) {
        // Pasting directly from Windows Ctrl+C clipboard — no swap/restore needed!
        SendAppPasteShortcut(req.appKind);
        return;
    }

    // Preserve the user's original Ctrl+C clipboard.
    // If a rapid previous middle-click already saved the original clipboard, keep that backup!
    if (!g_worker.restorePending) {
        size_t maxBackupBytes =
            static_cast<size_t>(g_worker.settings.maxClipboardBackupMB) * 1024 * 1024;
        g_worker.savedClipboard = SnapshotSystemClipboard(g_worker.hwnd, maxBackupBytes);

        // If the clipboard holds a huge raw image exceeding maxClipboardBackupMB and our
        // Primary text is short single-line text, type via Unicode SendInput so the huge
        // image stays completely untouched!
        if (g_worker.savedClipboard.truncatedLargeBinary &&
            g_worker.primaryText.size() <= 256 &&
            g_worker.primaryText.find_first_of(L"\r\n") == std::wstring::npos) {
            g_worker.savedClipboard.Clear();
            SendUnicodeStringDirectly(g_worker.primaryText);
            return;
        }
    } else {
        KillTimer(g_worker.hwnd, TIMER_RESTORE_CLIPBOARD);
    }

    if (!WritePrimaryTextToClipboard(g_worker.hwnd, g_worker.primaryText)) {
        if (!g_worker.restorePending) {
            g_worker.savedClipboard.Clear();
        }
        return;
    }

    g_worker.expectedClipboardSeq = GetClipboardSequenceNumber();
    g_worker.restorePending = true;

    SendAppPasteShortcut(req.appKind);

    // Non-blocking restore timer so rapid middle-clicks never stall and slow apps finish reading
    SetTimer(g_worker.hwnd, TIMER_RESTORE_CLIPBOARD,
             static_cast<UINT>(g_worker.settings.clipboardRestoreDelayMs), nullptr);
}

LRESULT CALLBACK WorkerWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_APP_CAPTURE: {
            {
                std::lock_guard<std::mutex> lock(g_captureReqMutex);
                g_worker.activeCapture = g_pendingCaptureMailbox;
            }
            g_worker.captureScheduled = true;
            g_worker.shiftRetryCount = 0;
            SetTimer(hwnd, TIMER_CAPTURE, kCaptureDebounceMs, nullptr);
            return 0;
        }

        case WM_APP_PASTE: {
            PasteRequest req{};
            {
                std::lock_guard<std::mutex> lock(g_pasteReqMutex);
                req = g_pendingPasteMailbox;
            }
            ExecutePaste(req);
            return 0;
        }

        case WM_TIMER: {
            if (wParam == TIMER_CAPTURE) {
                KillTimer(hwnd, TIMER_CAPTURE);
                g_worker.captureScheduled = false;
                ExecuteCapture(g_worker.activeCapture);
                return 0;
            }
            if (wParam == TIMER_RESTORE_CLIPBOARD) {
                FlushPendingClipboardRestoreIfSafe(false);
                return 0;
            }
            break;
        }

        case WM_APP_RELOAD_SETTINGS: {
            {
                std::lock_guard<std::mutex> lock(g_settingsMutex);
                g_worker.settings = g_sharedSettings;
            }
            size_t maxChars = static_cast<size_t>(g_worker.settings.maxSelectionKB) * 512;
            if (g_worker.primaryText.size() > maxChars) {
                g_worker.primaryText.resize(maxChars);
                g_worker.primaryText.shrink_to_fit();
            }
            return 0;
        }

        case WM_APP_SHUTDOWN: {
            if (g_worker.captureScheduled) {
                KillTimer(hwnd, TIMER_CAPTURE);
                g_worker.captureScheduled = false;
            }
            FlushPendingClipboardRestoreIfSafe(true);
            PostQuitMessage(0);
            return 0;
        }

        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

DWORD WINAPI WorkerThreadProc(LPVOID /*param*/) {
    g_worker = WorkerThreadState{};
    HMODULE hInst = GetCurrentModuleHandle();

    g_cfExcludeMonitor =
        RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing");
    g_cfCanIncludeHistory = RegisterClipboardFormatW(L"CanIncludeInClipboardHistory");
    g_cfCanUploadCloud = RegisterClipboardFormatW(L"CanUploadToCloudClipboard");
    g_cfPreferredDropEffect = RegisterClipboardFormatW(L"Preferred DropEffect");
    g_cfHtml = RegisterClipboardFormatW(L"HTML Format");
    g_cfRtf = RegisterClipboardFormatW(L"Rich Text Format");
    g_cfPng = RegisterClipboardFormatW(L"PNG");

    {
        std::lock_guard<std::mutex> lock(g_settingsMutex);
        g_worker.settings = g_sharedSettings;
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WorkerWndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = kWorkerWindowClass;
    RegisterClassExW(&wc);

    // Message-only window: zero GDI/DWM/VRAM overhead
    g_worker.hwnd = CreateWindowExW(0, kWorkerWindowClass, L"", 0, 0, 0, 0, 0, HWND_MESSAGE,
                                    nullptr, hInst, nullptr);
    g_workerHwnd.store(g_worker.hwnd, std::memory_order_release);

    MSG msg{};
    PeekMessageW(&msg, nullptr, WM_USER, WM_USER, PM_NOREMOVE);

    if (g_workerReadyEvent) {
        SetEvent(g_workerReadyEvent);
    }

    if (!g_worker.hwnd) {
        UnregisterClassW(kWorkerWindowClass, hInst);
        return 1;
    }

    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    FlushPendingClipboardRestoreIfSafe(true);
    g_worker.primaryText.clear();
    g_worker.primaryText.shrink_to_fit();
    g_hasPrimaryText.store(false, std::memory_order_release);

    g_workerHwnd.store(nullptr, std::memory_order_release);
    if (g_worker.hwnd) {
        DestroyWindow(g_worker.hwnd);
        g_worker.hwnd = nullptr;
    }
    UnregisterClassW(kWorkerWindowClass, hInst);
    return 0;
}

}  // namespace

// ---------------------------------------------------------------------------
// Windhawk Lifecycle Entry Points
// ---------------------------------------------------------------------------

void Wh_ModUninit();

BOOL Wh_ModInit() {
    Wh_Log(L"Initializing Linux / Hyprland Primary Clipboard");

    if (HMODULE hUser32 = GetModuleHandleW(L"user32.dll")) {
        g_pGetDpiForWindow =
            reinterpret_cast<GetDpiForWindowFn>(GetProcAddress(hUser32, "GetDpiForWindow"));
    }

    // Ensure only the primary explorer.exe instance runs the hook and worker
    g_instanceMutex = CreateMutexW(nullptr, FALSE, kSingleInstanceMutex);
    if (!g_instanceMutex) {
        return FALSE;
    }
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(g_instanceMutex);
        g_instanceMutex = nullptr;
        g_isPrimaryInstance.store(false, std::memory_order_release);
        Wh_Log(L"Secondary explorer.exe detected; staying dormant");
        return TRUE;
    }

    g_isPrimaryInstance.store(true, std::memory_order_release);

    {
        std::lock_guard<std::mutex> lock(g_settingsMutex);
        g_sharedSettings = ReadModSettings();
    }

    g_workerReadyEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g_workerThread = CreateThread(nullptr, kThreadStackReserve, WorkerThreadProc, nullptr,
                                  STACK_SIZE_PARAM_IS_A_RESERVATION, &g_workerThreadId);
    if (!g_workerThread) {
        if (g_workerReadyEvent) {
            CloseHandle(g_workerReadyEvent);
            g_workerReadyEvent = nullptr;
        }
        CloseHandle(g_instanceMutex);
        g_instanceMutex = nullptr;
        g_isPrimaryInstance.store(false, std::memory_order_release);
        return FALSE;
    }

    if (g_workerReadyEvent) {
        WaitForSingleObject(g_workerReadyEvent, 3000);
        CloseHandle(g_workerReadyEvent);
        g_workerReadyEvent = nullptr;
    }

    g_hookReadyEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g_hookThread = CreateThread(nullptr, kThreadStackReserve, HookThreadProc, nullptr,
                                STACK_SIZE_PARAM_IS_A_RESERVATION, &g_hookThreadId);
    if (!g_hookThread) {
        if (g_hookReadyEvent) {
            CloseHandle(g_hookReadyEvent);
            g_hookReadyEvent = nullptr;
        }
        Wh_ModUninit();
        return FALSE;
    }

    if (g_hookReadyEvent) {
        WaitForSingleObject(g_hookReadyEvent, 3000);
        CloseHandle(g_hookReadyEvent);
        g_hookReadyEvent = nullptr;
    }

    if (!g_hookInstalled.load(std::memory_order_acquire)) {
        Wh_ModUninit();
        return FALSE;
    }

    return TRUE;
}

void Wh_ModSettingsChanged() {
    if (!g_isPrimaryInstance.load(std::memory_order_acquire)) {
        return;
    }

    {
        std::lock_guard<std::mutex> lock(g_settingsMutex);
        g_sharedSettings = ReadModSettings();
    }

    HWND worker = g_workerHwnd.load(std::memory_order_acquire);
    if (worker) {
        PostMessageW(worker, WM_APP_RELOAD_SETTINGS, 0, 0);
    }
    if (g_hookThreadId != 0) {
        PostThreadMessageW(g_hookThreadId, WM_APP_RELOAD_SETTINGS, 0, 0);
    }
}

void Wh_ModUninit() {
    if (!g_isPrimaryInstance.load(std::memory_order_acquire)) {
        return;
    }

    Wh_Log(L"Uninitializing Linux / Hyprland Primary Clipboard");

    // 1. Stop mouse hook first so no new events are posted
    if (g_hookThreadId != 0) {
        PostThreadMessageW(g_hookThreadId, WM_APP_SHUTDOWN, 0, 0);
    }
    if (g_hookThread) {
        WaitForSingleObject(g_hookThread, 3000);
        CloseHandle(g_hookThread);
        g_hookThread = nullptr;
    }
    g_hookThreadId = 0;

    // 2. Stop worker thread (flushes any pending clipboard restore cleanly)
    HWND worker = g_workerHwnd.load(std::memory_order_acquire);
    if (worker) {
        PostMessageW(worker, WM_APP_SHUTDOWN, 0, 0);
    } else if (g_workerThreadId != 0) {
        PostThreadMessageW(g_workerThreadId, WM_QUIT, 0, 0);
    }
    if (g_workerThread) {
        WaitForSingleObject(g_workerThread, 3000);
        CloseHandle(g_workerThread);
        g_workerThread = nullptr;
    }
    g_workerThreadId = 0;

    if (g_instanceMutex) {
        CloseHandle(g_instanceMutex);
        g_instanceMutex = nullptr;
    }
    g_isPrimaryInstance.store(false, std::memory_order_release);
}
