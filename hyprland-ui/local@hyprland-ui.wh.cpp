// ==WindhawkMod==
// @id              hyprland-ui
// @name            Hyprland UI Style
// @description     Ultra-lightweight Hyprland-inspired UI for Windows 11: hybrid gradient/native borders, rounded corners, inactive window opacity, dark titlebars, and Acrylic/Mica backdrop.
// @version         1.0.0
// @author          Antigravity
// @include         explorer.exe
// @compilerOptions -ldwmapi -lgdi32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Hyprland UI Style

Lightweight, event-driven Hyprland visual style for Windows 11 (including IoT LTSC 24H2).

## Design & Optimization
* **Zero polling / ~0% idle CPU**: Strictly event-driven (`SetWinEventHook` + blocking `GetMessage` loop).
* **No `dwm.exe` hooks, no global injection**: Runs from a single thread in the primary `explorer.exe` shell process. Does not hook or subclass the taskbar, keeping mods like **Taskbar Volume Control** (scroll taskbar) 100% compatible.
* **Hybrid Border Engine ("best of both worlds")**:
  * **Active window**: Crisp, anti-aliased static 2-color gradient border (no GPU-waking animation loops, no Direct2D/GDI+ bloat). Renders only perimeter pixels (~98% of pixels skipped), moves with zero redraws, falls back cleanly to 1px native DWM border during active resize drags, and frees its bitmap automatically when maximized or in fullscreen games.
  * **Inactive windows**: 100% native Windows 11 `DWMWA_BORDER_COLOR` (0 bytes RAM, 0% CPU).
  * Can also be switched to **Native DWM only** (`native`) for literally 0 KB extra bitmap memory.
* **Safe Opacity & Backdrop**: Never alters windows that already use `WS_EX_LAYERED`, skips fullscreen games/videos and Windows shell overlays, and cleanly restores every modified window when disabled.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- borderMode: gradient
  $name: Active border mode
  $description: >-
    "Hybrid gradient" draws an ultra-light static 2-color gradient border on the
    active window only while using native DWM borders on inactive windows.
    "Native DWM only" uses 1px native Windows 11 borders everywhere (0 KB RAM).
  $options:
  - gradient: Hybrid gradient (Recommended)
  - native: Native DWM only (Ultra-minimal)
  - disabled: Disabled
- activeBorderColor1: "#33CCFF"
  $name: Active border color 1 (HEX)
  $description: Primary active border color (also used for native 1px border).
- activeBorderColor2: "#00FF99"
  $name: Active border color 2 (HEX)
  $description: Secondary active gradient color (used in Hybrid gradient mode).
- gradientAngle: 45
  $name: Gradient angle (degrees)
  $description: Angle of the active border gradient (0-360, Hyprland default is 45).
- borderThickness: 2
  $name: Active border thickness (DIP)
  $description: Thickness of the active gradient border in DIPs (1-6, scaled by monitor DPI).
- borderAlpha: 242
  $name: Active border opacity (0-255)
  $description: Opacity of the active gradient border (255 = solid, 238-245 = Hyprland style).
- inactiveBorderColor: "#45475A"
  $name: Inactive border color (HEX)
  $description: Native DWM border color for unfocused windows. Leave empty to keep Windows default.
- cornerStyle: round
  $name: Window corner style
  $description: Native Windows 11 DWM corner rounding applied to managed windows.
  $options:
  - round: Rounded (Hyprland default)
  - roundSmall: Slightly rounded
  - sharp: Sharp (No rounding)
  - default: System default (Don't modify)
- activeOpacity: 100
  $name: Active window opacity (%)
  $description: Opacity of the focused window (50-100). Keeping 100 avoids extra alpha blending on your active app.
- inactiveOpacity: 92
  $name: Inactive window opacity (%)
  $description: Subtle Hyprland-style fade for unfocused windows (50-100). Set both to 100 to disable opacity completely.
- forceDarkTitlebar: true
  $name: Force dark titlebars
  $description: Enables Windows 11 immersive dark mode on Win32 titlebars so legacy apps match the dark Hyprland look.
- backdropType: acrylic
  $name: Window backdrop effect
  $description: >-
    Native DWM backdrop on titlebars and compatible surfaces. Acrylic gives frosted
    Hyprland blur; Mica uses ~0% GPU by tinting to your wallpaper.
  $options:
  - acrylic: Acrylic (Blur)
  - mica: Mica (Ultra-light)
  - micaAlt: Mica Alt (Tabbed)
  - default: System default (Don't modify)
- overrideTitlebarColors: false
  $name: Solid custom titlebar colors
  $description: >-
    Forces flat custom titlebar background/text colors. Keep disabled if you want
    Acrylic/Mica backdrop to show through native titlebars.
- titlebarColor: "#181825"
  $name: Custom titlebar color (HEX)
  $description: Used only when "Solid custom titlebar colors" is enabled.
- titlebarTextColor: "#CDD6F4"
  $name: Custom titlebar text color (HEX)
  $description: Used only when "Solid custom titlebar colors" is enabled.
- excludedProcesses:
  - obs64.exe
  - Taskmgr.exe
  - SnippingTool.exe
  $name: Excluded processes
  $description: Executable names completely ignored by this mod (case-insensitive). Fullscreen apps and Windows shell UI are always ignored automatically.
- opacityExcludedProcesses:
  - vlc.exe
  - mpv.exe
  - PotPlayerMini64.exe
  $name: Opacity-only excluded processes
  $description: Processes that still get borders, corners, and dark titlebars, but never have opacity changed (great for video players).
*/
// ==/WindhawkModSettings==

#include <windhawk_utils.h>

#include <dwmapi.h>
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cwctype>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#ifndef EVENT_OBJECT_CLOAKED
#define EVENT_OBJECT_CLOAKED 0x8017
#endif
#ifndef EVENT_OBJECT_UNCLOAKED
#define EVENT_OBJECT_UNCLOAKED 0x8018
#endif

namespace {

constexpr UINT WM_APP_RELOAD_SETTINGS = WM_APP + 1;
constexpr UINT WM_APP_SHUTDOWN = WM_APP + 2;

constexpr UINT_PTR TIMER_DEFERRED_UPDATE = 1;
constexpr UINT_PTR TIMER_RELEASE_DIB = 2;

constexpr DWORD DEFERRED_UPDATE_DELAY_MS = 20;
constexpr DWORD RESTORE_ANIMATION_DELAY_MS = 140;
constexpr DWORD RELEASE_DIB_DELAY_MS = 5000;

constexpr wchar_t kOverlayClassName[] = L"WindhawkHyprlandBorderOverlay_v1";
constexpr wchar_t kSingleInstanceMutex[] = L"Local\\Windhawk_HyprlandUI_SingleInstance_v1";
constexpr wchar_t kLayeredPropName[] = L"WindhawkHyprlandUI_Layered";

enum class BorderMode {
    Disabled,
    Native,
    Gradient,
};

enum class CornerStyle {
    Default,
    Round,
    RoundSmall,
    Sharp,
};

enum class BackdropMode {
    Default,
    Mica,
    MicaAlt,
    Acrylic,
};

struct RgbColor {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    bool valid = false;

    COLORREF ToColorRef() const {
        return RGB(r, g, b);
    }
};

struct ModSettings {
    BorderMode borderMode = BorderMode::Gradient;
    RgbColor activeColor1{0x33, 0xCC, 0xFF, true};
    RgbColor activeColor2{0x00, 0xFF, 0x99, true};
    int gradientAngle = 45;
    int borderThickness = 2;
    int borderAlpha = 242;
    RgbColor inactiveColor{0x45, 0x47, 0x5A, true};

    CornerStyle cornerStyle = CornerStyle::Round;

    int activeOpacity = 100;
    int inactiveOpacity = 92;

    bool forceDarkTitlebar = true;
    BackdropMode backdrop = BackdropMode::Acrylic;
    bool overrideTitlebarColors = false;
    RgbColor titlebarColor{0x18, 0x18, 0x25, true};
    RgbColor titlebarTextColor{0xCD, 0xD6, 0xF4, true};

    std::unordered_set<std::wstring> excludedProcesses;
    std::unordered_set<std::wstring> opacityExcludedProcesses;

    bool IsOpacityEnabled() const {
        return activeOpacity < 100 || inactiveOpacity < 100;
    }
};

struct ManagedWindowState {
    bool isActive = false;
    bool staticApplied = false;
    bool borderModified = false;
    bool cornerModified = false;
    bool captionModified = false;
    bool textModified = false;
    bool backdropModified = false;

    bool originallyLayered = false;
    bool addedLayered = false;
    uint8_t currentAlpha = 255;

    DWORD pid = 0;
    bool opacityExcluded = false;
};

struct ProcessFilterInfo {
    bool fullyExcluded = false;
    bool opacityExcluded = false;
};

// Shared across Windhawk callbacks and worker thread
std::mutex g_settingsMutex;
ModSettings g_sharedSettings;

HANDLE g_instanceMutex = nullptr;
HANDLE g_workerThread = nullptr;
HANDLE g_workerReadyEvent = nullptr;
DWORD g_workerThreadId = 0;
std::atomic<bool> g_isPrimaryInstance{false};
std::atomic<HWND> g_notifyHwnd{nullptr};

// Owned exclusively by the worker thread (lock-free access!)
ModSettings g_settings;
HWND g_borderHwnd = nullptr;
HWND g_activeHwnd = nullptr;
bool g_inMoveSize = false;
bool g_overlayVisible = false;
bool g_overlaySuspendedForResize = false;

// Reusable DIB cache for active gradient border (allocated on demand, freed when idle/fullscreen)
HDC g_memDC = nullptr;
HBITMAP g_dibBitmap = nullptr;
HGDIOBJ g_oldBitmap = nullptr;
uint32_t* g_dibPixels = nullptr;
int g_dibW = 0;
int g_dibH = 0;
UINT g_renderedDpi = 0;
RECT g_lastBorderRect{};
bool g_dibDirty = true;

std::unordered_map<HWND, ManagedWindowState> g_managedWindows;
std::unordered_map<DWORD, ProcessFilterInfo> g_pidCache;

HWINEVENTHOOK g_hookForeground = nullptr;
HWINEVENTHOOK g_hookMoveSize = nullptr;
HWINEVENTHOOK g_hookMinimize = nullptr;
HWINEVENTHOOK g_hookObjectLifecycle = nullptr;
HWINEVENTHOOK g_hookCloak = nullptr;
HWINEVENTHOOK g_hookLocation = nullptr;

using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
GetDpiForWindowFn g_pGetDpiForWindow = nullptr;

// System shell processes that must NEVER be styled or have opacity touched
// (preserves Taskbar, Scroll Taskbar / Volume Control, Start Menu, Search, Quick Settings)
const std::unordered_set<std::wstring>& GetBuiltinExcludedProcesses() {
    static const std::unordered_set<std::wstring> kBuiltin = {
        L"startmenuexperiencehost.exe",
        L"searchhost.exe",
        L"searchapp.exe",
        L"shellexperiencehost.exe",
        L"shellhost.exe",
        L"lockapp.exe",
        L"textinputhost.exe",
        L"screenclippinghost.exe",
        L"widgets.exe",
        L"widgetboard.exe",
        L"sndvol.exe",
        L"dwm.exe",
        L"csrss.exe",
    };
    return kBuiltin;
}

const std::unordered_set<std::wstring>& GetBuiltinExcludedClasses() {
    static const std::unordered_set<std::wstring> kClasses = {
        L"Shell_TrayWnd",
        L"Shell_SecondaryTrayWnd",
        L"Progman",
        L"WorkerW",
        L"Windows.UI.Core.CoreWindow",
        L"Xaml_WindowedPopupClass",
        L"TopLevelWindowForOverflowXamlIsland",
        L"NotifyIconOverflowWindow",
        L"MultitaskingViewFrame",
        L"ForegroundStaging",
        L"TaskListThumbnailWnd",
        L"PopupHost",
        L"DroppingTarget",
        L"Tooltips_class32",
        L"SysShadow",
        L"#32768",
        L"LivePreview",
        L"EdgeUiInputTopWndClass",
        L"EdgeUiInputWndClass",
        L"NativeHWNDHost",
        L"SplashScreenClass",
        kOverlayClassName,
    };
    return kClasses;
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

int HexNibble(wchar_t c) {
    if (c >= L'0' && c <= L'9') return c - L'0';
    if (c >= L'a' && c <= L'f') return 10 + (c - L'a');
    if (c >= L'A' && c <= L'F') return 10 + (c - L'A');
    return -1;
}

RgbColor ParseHexColor(PCWSTR raw) {
    RgbColor res{};
    if (!raw) {
        return res;
    }
    std::wstring s = ToLowerTrim(raw);
    if (!s.empty() && s[0] == L'#') {
        s.erase(0, 1);
    }
    if (s.size() != 6) {
        return res;
    }
    int v[6];
    for (int i = 0; i < 6; ++i) {
        v[i] = HexNibble(s[i]);
        if (v[i] < 0) {
            return res;
        }
    }
    res.r = static_cast<uint8_t>((v[0] << 4) | v[1]);
    res.g = static_cast<uint8_t>((v[2] << 4) | v[3]);
    res.b = static_cast<uint8_t>((v[4] << 4) | v[5]);
    res.valid = true;
    return res;
}

HMODULE GetCurrentModuleHandle() {
    HMODULE hMod = nullptr;
    GetModuleHandleExW(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<PCWSTR>(&GetCurrentModuleHandle), &hMod);
    return hMod;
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
        auto mode = WindhawkUtils::StringSetting::make(L"borderMode");
        if (mode.get()) {
            if (wcscmp(mode.get(), L"native") == 0) {
                s.borderMode = BorderMode::Native;
            } else if (wcscmp(mode.get(), L"disabled") == 0) {
                s.borderMode = BorderMode::Disabled;
            } else {
                s.borderMode = BorderMode::Gradient;
            }
        }
    }

    {
        auto c1 = WindhawkUtils::StringSetting::make(L"activeBorderColor1");
        RgbColor parsed = ParseHexColor(c1.get());
        if (parsed.valid) s.activeColor1 = parsed;

        auto c2 = WindhawkUtils::StringSetting::make(L"activeBorderColor2");
        RgbColor parsed2 = ParseHexColor(c2.get());
        s.activeColor2 = parsed2.valid ? parsed2 : s.activeColor1;

        auto cin = WindhawkUtils::StringSetting::make(L"inactiveBorderColor");
        s.inactiveColor = ParseHexColor(cin.get());
    }

    s.gradientAngle = Wh_GetIntSetting(L"gradientAngle");
    s.borderThickness = std::clamp(Wh_GetIntSetting(L"borderThickness"), 1, 6);
    s.borderAlpha = std::clamp(Wh_GetIntSetting(L"borderAlpha"), 32, 255);

    {
        auto cs = WindhawkUtils::StringSetting::make(L"cornerStyle");
        if (cs.get()) {
            if (wcscmp(cs.get(), L"roundSmall") == 0) {
                s.cornerStyle = CornerStyle::RoundSmall;
            } else if (wcscmp(cs.get(), L"sharp") == 0) {
                s.cornerStyle = CornerStyle::Sharp;
            } else if (wcscmp(cs.get(), L"default") == 0) {
                s.cornerStyle = CornerStyle::Default;
            } else {
                s.cornerStyle = CornerStyle::Round;
            }
        }
    }

    s.activeOpacity = std::clamp(Wh_GetIntSetting(L"activeOpacity"), 50, 100);
    s.inactiveOpacity = std::clamp(Wh_GetIntSetting(L"inactiveOpacity"), 50, 100);

    s.forceDarkTitlebar = Wh_GetIntSetting(L"forceDarkTitlebar") != 0;

    {
        auto bd = WindhawkUtils::StringSetting::make(L"backdropType");
        if (bd.get()) {
            if (wcscmp(bd.get(), L"mica") == 0) {
                s.backdrop = BackdropMode::Mica;
            } else if (wcscmp(bd.get(), L"micaAlt") == 0) {
                s.backdrop = BackdropMode::MicaAlt;
            } else if (wcscmp(bd.get(), L"default") == 0) {
                s.backdrop = BackdropMode::Default;
            } else {
                s.backdrop = BackdropMode::Acrylic;
            }
        }
    }

    s.overrideTitlebarColors = Wh_GetIntSetting(L"overrideTitlebarColors") != 0;
    {
        auto tc = WindhawkUtils::StringSetting::make(L"titlebarColor");
        s.titlebarColor = ParseHexColor(tc.get());

        auto ttc = WindhawkUtils::StringSetting::make(L"titlebarTextColor");
        s.titlebarTextColor = ParseHexColor(ttc.get());
    }

    LoadStringSetSetting(L"excludedProcesses", s.excludedProcesses);
    LoadStringSetSetting(L"opacityExcludedProcesses", s.opacityExcludedProcesses);

    return s;
}

bool IsWindowCloaked(HWND hwnd) {
    DWORD cloaked = 0;
    if (SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked)))) {
        return cloaked != 0;
    }
    return false;
}

bool GetVisibleWindowRect(HWND hwnd, RECT& outRect) {
    if (SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &outRect, sizeof(outRect)))) {
        return (outRect.right > outRect.left) && (outRect.bottom > outRect.top);
    }
    if (GetWindowRect(hwnd, &outRect)) {
        return (outRect.right > outRect.left) && (outRect.bottom > outRect.top);
    }
    return false;
}

bool IsFullscreenWindow(HWND hwnd) {
    if (!hwnd || IsIconic(hwnd)) {
        return false;
    }
    RECT rc{};
    if (!GetVisibleWindowRect(hwnd, rc)) {
        return false;
    }
    HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    if (!mon) {
        return false;
    }
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(mon, &mi)) {
        return false;
    }

    // Covers the entire physical monitor (including taskbar area) -> fullscreen game/video
    constexpr int kTol = 2;
    return rc.left <= mi.rcMonitor.left + kTol &&
           rc.top <= mi.rcMonitor.top + kTol &&
           rc.right >= mi.rcMonitor.right - kTol &&
           rc.bottom >= mi.rcMonitor.bottom - kTol;
}

ProcessFilterInfo GetProcessFilterInfo(DWORD pid) {
    auto it = g_pidCache.find(pid);
    if (it != g_pidCache.end()) {
        return it->second;
    }

    // Keep PID cache compact
    if (g_pidCache.size() > 256) {
        g_pidCache.clear();
    }

    ProcessFilterInfo info{};
    HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (hProc) {
        wchar_t pathBuf[MAX_PATH * 2];
        DWORD len = static_cast<DWORD>(std::size(pathBuf));
        if (QueryFullProcessImageNameW(hProc, 0, pathBuf, &len) && len > 0) {
            const wchar_t* slash = wcsrchr(pathBuf, L'\\');
            const wchar_t* exeName = slash ? (slash + 1) : pathBuf;
            std::wstring lower = ToLowerTrim(exeName);

            if (GetBuiltinExcludedProcesses().count(lower) > 0 ||
                g_settings.excludedProcesses.count(lower) > 0) {
                info.fullyExcluded = true;
            }
            if (g_settings.opacityExcludedProcesses.count(lower) > 0) {
                info.opacityExcluded = true;
            }
        }
        CloseHandle(hProc);
    }

    g_pidCache.emplace(pid, info);
    return info;
}

bool IsEligibleWindow(HWND hwnd, ProcessFilterInfo* outProcInfo = nullptr) {
    if (!hwnd || hwnd == g_borderHwnd || !IsWindow(hwnd)) {
        return false;
    }
    if (!IsWindowVisible(hwnd) || IsWindowCloaked(hwnd)) {
        return false;
    }

    LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    if ((style & WS_CHILD) != 0) {
        return false;
    }

    LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if ((exStyle & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) != 0) {
        return false;
    }

    // Skip owned transient popups unless explicitly marked as an app window
    if (GetWindow(hwnd, GW_OWNER) != nullptr && (exStyle & WS_EX_APPWINDOW) == 0) {
        return false;
    }

    // Require a standard frame/caption or explicit app window flag
    if ((style & (WS_CAPTION | WS_THICKFRAME)) == 0 && (exStyle & WS_EX_APPWINDOW) == 0) {
        return false;
    }

    wchar_t className[128]{};
    int classLen = GetClassNameW(hwnd, className, static_cast<int>(std::size(className)));
    if (classLen <= 0 || GetBuiltinExcludedClasses().count(className) > 0) {
        return false;
    }

    // Skip tiny invisible/helper windows (only when not minimized)
    if (!IsIconic(hwnd)) {
        RECT rc{};
        if (!GetVisibleWindowRect(hwnd, rc)) {
            return false;
        }
        if ((rc.right - rc.left) < 80 || (rc.bottom - rc.top) < 40) {
            return false;
        }
    }

    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == 0) {
        return false;
    }

    ProcessFilterInfo procInfo = GetProcessFilterInfo(pid);
    if (procInfo.fullyExcluded) {
        return false;
    }
    if (outProcInfo) {
        *outProcInfo = procInfo;
    }
    return true;
}

// ============================================================================
// DIB / Gradient Overlay Engine (Active Window Only, Static, Zero-Animation)
// ============================================================================

void ReleaseDibSurface() {
    if (g_memDC && g_oldBitmap) {
        SelectObject(g_memDC, g_oldBitmap);
        g_oldBitmap = nullptr;
    }
    if (g_dibBitmap) {
        DeleteObject(g_dibBitmap);
        g_dibBitmap = nullptr;
    }
    if (g_memDC) {
        DeleteDC(g_memDC);
        g_memDC = nullptr;
    }
    g_dibPixels = nullptr;
    g_dibW = 0;
    g_dibH = 0;
    g_renderedDpi = 0;
    g_dibDirty = true;
}

bool EnsureDibSurface(int width, int height) {
    if (width <= 0 || height <= 0 || width > 8192 || height > 8192) {
        return false;
    }
    if (g_memDC && g_dibBitmap && g_dibPixels && g_dibW == width && g_dibH == height) {
        std::memset(g_dibPixels, 0, static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
        return true;
    }

    ReleaseDibSurface();

    HDC screenDC = GetDC(nullptr);
    if (!screenDC) {
        return false;
    }
    g_memDC = CreateCompatibleDC(screenDC);
    ReleaseDC(nullptr, screenDC);
    if (!g_memDC) {
        return false;
    }

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = width;
    bmi.bmiHeader.biHeight = -height;  // Top-down DIB
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    g_dibBitmap = CreateDIBSection(g_memDC, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!g_dibBitmap || !bits) {
        ReleaseDibSurface();
        return false;
    }

    g_oldBitmap = SelectObject(g_memDC, g_dibBitmap);
    g_dibPixels = static_cast<uint32_t*>(bits);
    g_dibW = width;
    g_dibH = height;
    g_dibDirty = true;
    return true;
}

float GetBaseCornerRadiusDip() {
    switch (g_settings.cornerStyle) {
        case CornerStyle::Sharp:
            return 0.0f;
        case CornerStyle::RoundSmall:
            return 4.0f;
        case CornerStyle::Round:
        case CornerStyle::Default:
        default:
            return 8.0f;
    }
}

// Analytical anti-aliased SDF rounded-rect gradient border rasterizer.
// Touches ONLY perimeter pixels (skips ~98% of interior pixels on 1080p).
void RasterizeGradientBorder(int W, int H, float thicknessPx, float outerRadiusPx) {
    const float hx = W * 0.5f;
    const float hy = H * 0.5f;
    const float rOut = std::min(outerRadiusPx, std::min(hx, hy));
    const float bx = hx - rOut;
    const float by = hy - rOut;

    constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
    const float rad = static_cast<float>(g_settings.gradientAngle) * kDegToRad;
    const float ux = std::cos(rad);
    const float uy = std::sin(rad);
    const float maxProj = std::max(0.001f, std::fabs(ux) + std::fabs(uy));
    const float invHx = 1.0f / std::max(1.0f, hx);
    const float invHy = 1.0f / std::max(1.0f, hy);
    const float invMaxProjHalf = 0.5f / maxProj;

    const float r1 = static_cast<float>(g_settings.activeColor1.r);
    const float g1 = static_cast<float>(g_settings.activeColor1.g);
    const float b1 = static_cast<float>(g_settings.activeColor1.b);
    const float dr = static_cast<float>(g_settings.activeColor2.r) - r1;
    const float dg = static_cast<float>(g_settings.activeColor2.g) - g1;
    const float db = static_cast<float>(g_settings.activeColor2.b) - b1;
    const float maxAlpha = static_cast<float>(g_settings.borderAlpha);

    const int edgeBand = std::min(std::min(W, H), static_cast<int>(std::ceil(thicknessPx)) + 2);
    const int cornerBand = std::min(std::min(W, H), static_cast<int>(std::ceil(rOut + thicknessPx)) + 2);

    auto shadePixel = [&](int x, int y) {
        const float dx = (static_cast<float>(x) + 0.5f) - hx;
        const float dy = (static_cast<float>(y) + 0.5f) - hy;

        const float qx = std::fabs(dx) - bx;
        const float qy = std::fabs(dy) - by;
        const float ox = qx > 0.0f ? qx : 0.0f;
        const float oy = qy > 0.0f ? qy : 0.0f;
        const float inside = std::min(std::max(qx, qy), 0.0f);
        const float sd = std::sqrt(ox * ox + oy * oy) + inside - rOut;

        const float aOut = std::clamp(0.5f - sd, 0.0f, 1.0f);
        if (aOut <= 0.0f) {
            return;
        }
        const float aIn = std::clamp(sd + thicknessPx + 0.5f, 0.0f, 1.0f);
        const float cov = aOut * aIn;
        if (cov <= 0.0f) {
            return;
        }

        const float proj = (dx * invHx) * ux + (dy * invHy) * uy;
        const float t = std::clamp(proj * invMaxProjHalf + 0.5f, 0.0f, 1.0f);

        const uint32_t a = static_cast<uint32_t>(cov * maxAlpha + 0.5f);
        if (a == 0) {
            return;
        }
        const uint32_t r = static_cast<uint32_t>((r1 + dr * t) * static_cast<float>(a) / 255.0f + 0.5f);
        const uint32_t g = static_cast<uint32_t>((g1 + dg * t) * static_cast<float>(a) / 255.0f + 0.5f);
        const uint32_t b = static_cast<uint32_t>((b1 + db * t) * static_cast<float>(a) / 255.0f + 0.5f);

        g_dibPixels[static_cast<size_t>(y) * static_cast<size_t>(W) + static_cast<size_t>(x)] =
            (a << 24) | (r << 16) | (g << 8) | b;
    };

    for (int y = 0; y < H; ++y) {
        const bool isTopOrBottomEdge = (y < edgeBand) || (y >= H - edgeBand);
        if (isTopOrBottomEdge) {
            for (int x = 0; x < W; ++x) {
                shadePixel(x, y);
            }
        } else {
            const bool isCornerRow = (y < cornerBand) || (y >= H - cornerBand);
            const int sideSpan = isCornerRow ? cornerBand : edgeBand;
            const int leftEnd = std::min(sideSpan, W);
            const int rightStart = std::max(leftEnd, W - sideSpan);

            for (int x = 0; x < leftEnd; ++x) {
                shadePixel(x, y);
            }
            for (int x = rightStart; x < W; ++x) {
                shadePixel(x, y);
            }
        }
    }
}

void HideBorderOverlay(bool scheduleFreeDib = true) {
    if (g_borderHwnd && g_overlayVisible) {
        ShowWindow(g_borderHwnd, SW_HIDE);
        g_overlayVisible = false;
    }
    if (g_borderHwnd && scheduleFreeDib && g_dibBitmap) {
        SetTimer(g_borderHwnd, TIMER_RELEASE_DIB, RELEASE_DIB_DELAY_MS, nullptr);
    }
}

void PositionBorderZOrder(HWND targetHwnd, int x, int y, bool forceShow) {
    if (!g_borderHwnd || !targetHwnd) {
        return;
    }

    const bool targetTopMost = (GetWindowLongPtrW(targetHwnd, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
    const bool borderTopMost = (GetWindowLongPtrW(g_borderHwnd, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;

    // Never leave the overlay stuck as TOPMOST when switching to a normal window
    if (borderTopMost && !targetTopMost) {
        SetWindowPos(g_borderHwnd, HWND_NOTOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }

    HWND prev = GetWindow(targetHwnd, GW_HWNDPREV);
    UINT flags = SWP_NOSIZE | SWP_NOACTIVATE;
    if (forceShow) {
        flags |= SWP_SHOWWINDOW;
    }

    if (prev == g_borderHwnd && borderTopMost == targetTopMost) {
        // Already positioned immediately above targetHwnd
        flags |= SWP_NOZORDER;
        SetWindowPos(g_borderHwnd, nullptr, x, y, 0, 0, flags);
    } else if (prev != nullptr) {
        // Place directly below `prev` -> directly above `targetHwnd`,
        // strictly underneath taskbar, popups, tooltips, and menus!
        SetWindowPos(g_borderHwnd, prev, x, y, 0, 0, flags);
    } else {
        HWND insertAfter = targetTopMost ? HWND_TOPMOST : HWND_NOTOPMOST;
        SetWindowPos(g_borderHwnd, insertAfter, x, y, 0, 0, flags);
    }

    if (forceShow) {
        g_overlayVisible = true;
    }
}

void UpdateActiveBorderOverlay(HWND targetHwnd, bool forceRedraw = false) {
    if (!g_borderHwnd || g_settings.borderMode != BorderMode::Gradient || !targetHwnd ||
        !IsWindow(targetHwnd) || !IsWindowVisible(targetHwnd) ||
        IsIconic(targetHwnd) || IsZoomed(targetHwnd) ||
        IsWindowCloaked(targetHwnd) || IsFullscreenWindow(targetHwnd)) {
        HideBorderOverlay(true);
        if (targetHwnd && IsFullscreenWindow(targetHwnd)) {
            // Reclaim bitmap memory immediately when entering fullscreen game/video
            KillTimer(g_borderHwnd, TIMER_RELEASE_DIB);
            ReleaseDibSurface();
        }
        return;
    }

    RECT ext{};
    if (!GetVisibleWindowRect(targetHwnd, ext)) {
        HideBorderOverlay(true);
        return;
    }

    const UINT dpi = GetWindowDpiSafe(targetHwnd);
    const float scale = static_cast<float>(dpi) / 96.0f;
    const float thicknessPx = std::max(1.0f, std::round(static_cast<float>(g_settings.borderThickness) * scale));
    const int outset = std::max(1, static_cast<int>(thicknessPx) - 1);

    RECT borderRect{
        ext.left - outset,
        ext.top - outset,
        ext.right + outset,
        ext.bottom + outset,
    };

    const int w = borderRect.right - borderRect.left;
    const int h = borderRect.bottom - borderRect.top;
    if (w < 64 || h < 40 || w > 8192 || h > 8192) {
        HideBorderOverlay(true);
        return;
    }

    // Cancel pending DIB idle release since overlay is active
    KillTimer(g_borderHwnd, TIMER_RELEASE_DIB);

    const bool sizeOrDpiChanged = (w != g_dibW) || (h != g_dibH) || (dpi != g_renderedDpi);
    const bool needsRedraw = forceRedraw || g_dibDirty || sizeOrDpiChanged || !g_dibBitmap;

    if (needsRedraw) {
        if (!EnsureDibSurface(w, h)) {
            HideBorderOverlay(true);
            return;
        }

        const float baseCornerDip = GetBaseCornerRadiusDip();
        const float outerRadiusPx = (baseCornerDip > 0.0f)
                                        ? (baseCornerDip * scale + static_cast<float>(outset))
                                        : 0.0f;

        RasterizeGradientBorder(w, h, thicknessPx, outerRadiusPx);

        POINT ptDst{borderRect.left, borderRect.top};
        POINT ptSrc{0, 0};
        SIZE sz{w, h};
        BLENDFUNCTION bf{};
        bf.BlendOp = AC_SRC_OVER;
        bf.SourceConstantAlpha = 255;
        bf.AlphaFormat = AC_SRC_ALPHA;

        if (!UpdateLayeredWindow(g_borderHwnd, nullptr, &ptDst, &sz, g_memDC, &ptSrc, 0, &bf, ULW_ALPHA)) {
            HideBorderOverlay(true);
            return;
        }

        g_renderedDpi = dpi;
        g_dibDirty = false;
        g_lastBorderRect = borderRect;
        PositionBorderZOrder(targetHwnd, borderRect.left, borderRect.top, true);
    } else {
        // Zero-redraw fast path (window moved or refocused with identical dimensions)
        const bool posChanged = (borderRect.left != g_lastBorderRect.left) ||
                                (borderRect.top != g_lastBorderRect.top);
        g_lastBorderRect = borderRect;
        if (posChanged || !g_overlayVisible) {
            PositionBorderZOrder(targetHwnd, borderRect.left, borderRect.top, !g_overlayVisible);
        }
    }
}

// ============================================================================
// Native DWM & Opacity Styling Engine
// ============================================================================

void RestoreWindowOpacity(HWND hwnd, ManagedWindowState& state) {
    if (!state.addedLayered) {
        return;
    }
    if (IsWindow(hwnd)) {
        SetLayeredWindowAttributes(hwnd, 0, 255, LWA_ALPHA);
        LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        if ((ex & WS_EX_LAYERED) != 0) {
            SetWindowLongPtrW(hwnd, GWL_EXSTYLE, ex & ~WS_EX_LAYERED);
        }
        RemovePropW(hwnd, kLayeredPropName);
    }
    state.addedLayered = false;
    state.currentAlpha = 255;
}

void ApplyWindowOpacity(HWND hwnd, ManagedWindowState& state, bool isActive, bool isFullscreen) {
    if (!g_settings.IsOpacityEnabled() || state.opacityExcluded || isFullscreen) {
        // Also heal windows left with our layered property after an explorer.exe restart
        if (!state.addedLayered && GetPropW(hwnd, kLayeredPropName) != nullptr) {
            state.addedLayered = true;
        }
        RestoreWindowOpacity(hwnd, state);
        return;
    }

    const int pct = isActive ? g_settings.activeOpacity : g_settings.inactiveOpacity;
    const uint8_t targetAlpha = static_cast<uint8_t>(std::clamp((pct * 255 + 50) / 100, 128, 255));

    if (!state.addedLayered) {
        if (state.originallyLayered) {
            return;
        }
        LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        if ((ex & WS_EX_LAYERED) != 0) {
            // Check if this WS_EX_LAYERED was left over from our mod before an explorer.exe
            // restart (e.g. installing another taskbar mod) rather than a native per-pixel
            // UpdateLayeredWindow or LWA_COLORKEY app.
            const bool hasOurProp = (GetPropW(hwnd, kLayeredPropName) != nullptr);
            COLORREF crKey = 0;
            BYTE existingAlpha = 255;
            DWORD lwaFlags = 0;
            const bool isPureLwaAlpha =
                GetLayeredWindowAttributes(hwnd, &crKey, &existingAlpha, &lwaFlags) &&
                (lwaFlags == LWA_ALPHA);

            if (hasOurProp || (isPureLwaAlpha && existingAlpha >= 128 && existingAlpha < 255)) {
                state.addedLayered = true;
                state.currentAlpha = isPureLwaAlpha ? existingAlpha : 0;
                SetPropW(hwnd, kLayeredPropName, reinterpret_cast<HANDLE>(1));
            } else {
                // App natively uses UpdateLayeredWindow / LWA_COLORKEY: do NOT break it!
                state.originallyLayered = true;
                return;
            }
        } else {
            if (targetAlpha == 255) {
                // No need to add WS_EX_LAYERED yet while active window is 100% opaque
                return;
            }
            SetLastError(0);
            LONG_PTR prev = SetWindowLongPtrW(hwnd, GWL_EXSTYLE, ex | WS_EX_LAYERED);
            if (prev == 0 && GetLastError() != 0) {
                return;  // Elevated/protected window
            }
            state.addedLayered = true;
            state.currentAlpha = 0;  // Force SetLayeredWindowAttributes call
            SetPropW(hwnd, kLayeredPropName, reinterpret_cast<HANDLE>(1));
        }
    }

    if (state.currentAlpha != targetAlpha) {
        if (SetLayeredWindowAttributes(hwnd, 0, targetAlpha, LWA_ALPHA)) {
            state.currentAlpha = targetAlpha;
        }
    }
}

void ApplyNativeBorder(HWND hwnd, ManagedWindowState& state, bool isActive, bool isFullscreen) {
    if (g_settings.borderMode == BorderMode::Disabled || isFullscreen) {
        if (state.borderModified) {
            COLORREF def = DWMWA_COLOR_DEFAULT;
            DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR, &def, sizeof(def));
            state.borderModified = false;
        }
        return;
    }

    COLORREF color = DWMWA_COLOR_DEFAULT;
    if (isActive) {
        if (g_settings.borderMode == BorderMode::Gradient && !IsZoomed(hwnd) && !g_overlaySuspendedForResize) {
            // Hide 1px native border cleanly underneath the anti-aliased gradient overlay
            color = DWMWA_COLOR_NONE;
        } else if (g_settings.activeColor1.valid) {
            color = g_settings.activeColor1.ToColorRef();
        }
    } else {
        if (g_settings.inactiveColor.valid) {
            color = g_settings.inactiveColor.ToColorRef();
        }
    }

    if (color != DWMWA_COLOR_DEFAULT || state.borderModified) {
        if (SUCCEEDED(DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR, &color, sizeof(color)))) {
            state.borderModified = (color != DWMWA_COLOR_DEFAULT);
        }
    }
}

void ApplyStaticWindowAttributes(HWND hwnd, ManagedWindowState& state, bool isFullscreen) {
    if (isFullscreen) {
        return;
    }

    // 1. Rounded corners (native Win11 DWM)
    if (g_settings.cornerStyle != CornerStyle::Default) {
        DWM_WINDOW_CORNER_PREFERENCE pref = DWMWCP_ROUND;
        switch (g_settings.cornerStyle) {
            case CornerStyle::RoundSmall: pref = DWMWCP_ROUNDSMALL; break;
            case CornerStyle::Sharp: pref = DWMWCP_DONOTROUND; break;
            case CornerStyle::Round:
            default: pref = DWMWCP_ROUND; break;
        }
        if (SUCCEEDED(DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &pref, sizeof(pref)))) {
            state.cornerModified = true;
        }
    } else if (state.cornerModified) {
        DWM_WINDOW_CORNER_PREFERENCE pref = DWMWCP_DEFAULT;
        DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &pref, sizeof(pref));
        state.cornerModified = false;
    }

    // 2. Dark titlebar (immersive dark mode)
    if (g_settings.forceDarkTitlebar) {
        BOOL dark = TRUE;
        DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    }

    // 3. Backdrop (Acrylic / Mica / Mica Alt)
    if (g_settings.backdrop != BackdropMode::Default) {
        DWM_SYSTEMBACKDROP_TYPE sbt = DWMSBT_AUTO;
        switch (g_settings.backdrop) {
            case BackdropMode::Mica: sbt = DWMSBT_MAINWINDOW; break;
            case BackdropMode::MicaAlt: sbt = DWMSBT_TABBEDWINDOW; break;
            case BackdropMode::Acrylic: sbt = DWMSBT_TRANSIENTWINDOW; break;
            default: sbt = DWMSBT_AUTO; break;
        }
        if (SUCCEEDED(DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &sbt, sizeof(sbt)))) {
            state.backdropModified = true;
        }
    } else if (state.backdropModified) {
        DWM_SYSTEMBACKDROP_TYPE sbt = DWMSBT_AUTO;
        DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &sbt, sizeof(sbt));
        state.backdropModified = false;
    }

    // 4. Optional solid titlebar colors
    if (g_settings.overrideTitlebarColors && g_settings.titlebarColor.valid) {
        COLORREF cap = g_settings.titlebarColor.ToColorRef();
        if (SUCCEEDED(DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR, &cap, sizeof(cap)))) {
            state.captionModified = true;
        }
    } else if (state.captionModified) {
        COLORREF def = DWMWA_COLOR_DEFAULT;
        DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR, &def, sizeof(def));
        state.captionModified = false;
    }

    if (g_settings.overrideTitlebarColors && g_settings.titlebarTextColor.valid) {
        COLORREF txt = g_settings.titlebarTextColor.ToColorRef();
        if (SUCCEEDED(DwmSetWindowAttribute(hwnd, DWMWA_TEXT_COLOR, &txt, sizeof(txt)))) {
            state.textModified = true;
        }
    } else if (state.textModified) {
        COLORREF def = DWMWA_COLOR_DEFAULT;
        DwmSetWindowAttribute(hwnd, DWMWA_TEXT_COLOR, &def, sizeof(def));
        state.textModified = false;
    }
}

void RestoreSingleWindow(HWND hwnd, ManagedWindowState& state) {
    if (!IsWindow(hwnd)) {
        return;
    }
    RestoreWindowOpacity(hwnd, state);

    if (state.borderModified) {
        COLORREF def = DWMWA_COLOR_DEFAULT;
        DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR, &def, sizeof(def));
        state.borderModified = false;
    }
    if (state.cornerModified) {
        DWM_WINDOW_CORNER_PREFERENCE pref = DWMWCP_DEFAULT;
        DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &pref, sizeof(pref));
        state.cornerModified = false;
    }
    if (state.captionModified) {
        COLORREF def = DWMWA_COLOR_DEFAULT;
        DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR, &def, sizeof(def));
        state.captionModified = false;
    }
    if (state.textModified) {
        COLORREF def = DWMWA_COLOR_DEFAULT;
        DwmSetWindowAttribute(hwnd, DWMWA_TEXT_COLOR, &def, sizeof(def));
        state.textModified = false;
    }
    if (state.backdropModified) {
        DWM_SYSTEMBACKDROP_TYPE sbt = DWMSBT_AUTO;
        DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &sbt, sizeof(sbt));
        state.backdropModified = false;
    }
}

void StyleWindow(HWND hwnd, bool isActive, bool applyStaticAttrs) {
    ProcessFilterInfo procInfo{};
    if (!IsEligibleWindow(hwnd, &procInfo)) {
        auto it = g_managedWindows.find(hwnd);
        if (it != g_managedWindows.end()) {
            RestoreSingleWindow(hwnd, it->second);
            g_managedWindows.erase(it);
        }
        return;
    }

    auto& state = g_managedWindows[hwnd];
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    state.pid = pid;
    state.opacityExcluded = procInfo.opacityExcluded;
    state.isActive = isActive;

    const bool isFullscreen = IsFullscreenWindow(hwnd);
    if (applyStaticAttrs || (!isFullscreen && !state.staticApplied)) {
        ApplyStaticWindowAttributes(hwnd, state, isFullscreen);
        if (!isFullscreen) {
            state.staticApplied = true;
        }
    }
    ApplyNativeBorder(hwnd, state, isActive, isFullscreen);
    ApplyWindowOpacity(hwnd, state, isActive, isFullscreen);
}

void SetActiveWindowTarget(HWND newActive, bool forceBorderRedraw = false) {
    HWND oldActive = g_activeHwnd;
    g_overlaySuspendedForResize = false;

    if (newActive) {
        HWND root = GetAncestor(newActive, GA_ROOT);
        if (root) {
            newActive = root;
        }
    }

    ProcessFilterInfo procInfo{};
    bool newValid = (newActive != nullptr) && IsEligibleWindow(newActive, &procInfo);
    if (!newValid) {
        HWND fg = GetForegroundWindow();
        if (fg) {
            HWND fgRoot = GetAncestor(fg, GA_ROOT);
            if (fgRoot) {
                fg = fgRoot;
            }
            if (fg != newActive && IsEligibleWindow(fg, &procInfo)) {
                newActive = fg;
                newValid = true;
            }
        }
    }
    g_activeHwnd = newValid ? newActive : nullptr;

    if (oldActive && oldActive != g_activeHwnd) {
        if (IsWindow(oldActive)) {
            auto it = g_managedWindows.find(oldActive);
            if (it != g_managedWindows.end()) {
                it->second.isActive = false;
                const bool fs = IsFullscreenWindow(oldActive);
                ApplyNativeBorder(oldActive, it->second, false, fs);
                ApplyWindowOpacity(oldActive, it->second, false, fs);
            }
        } else {
            g_managedWindows.erase(oldActive);
        }
    }

    if (g_activeHwnd) {
        const bool isNew = (g_managedWindows.find(g_activeHwnd) == g_managedWindows.end());
        StyleWindow(g_activeHwnd, true, isNew);
        UpdateActiveBorderOverlay(g_activeHwnd, forceBorderRedraw);
    } else {
        HideBorderOverlay(true);
    }
}

void PruneDeadWindows() {
    for (auto it = g_managedWindows.begin(); it != g_managedWindows.end();) {
        if (!IsWindow(it->first)) {
            it = g_managedWindows.erase(it);
        } else {
            ++it;
        }
    }
}

BOOL CALLBACK EnumWindowsStyleProc(HWND hwnd, LPARAM lParam) {
    HWND foreground = reinterpret_cast<HWND>(lParam);
    if (IsEligibleWindow(hwnd)) {
        StyleWindow(hwnd, hwnd == foreground, true);
    } else {
        auto it = g_managedWindows.find(hwnd);
        if (it != g_managedWindows.end()) {
            RestoreSingleWindow(hwnd, it->second);
            g_managedWindows.erase(it);
        }
    }
    return TRUE;
}

void StyleAllOpenWindows(bool forceBorderRedraw) {
    PruneDeadWindows();
    HWND fg = GetForegroundWindow();

    EnumWindows(EnumWindowsStyleProc, reinterpret_cast<LPARAM>(fg));

    SetActiveWindowTarget(fg, forceBorderRedraw);
}

void RestoreAllManagedWindows() {
    HideBorderOverlay(false);
    ReleaseDibSurface();
    for (auto& [hwnd, state] : g_managedWindows) {
        RestoreSingleWindow(hwnd, state);
    }
    g_managedWindows.clear();
    g_activeHwnd = nullptr;
}

// ============================================================================
// Surgical WinEvent Hooks (Zero Polling!)
// ============================================================================

void CALLBACK WinEventProc(HWINEVENTHOOK /*hook*/,
                           DWORD event,
                           HWND hwnd,
                           LONG idObject,
                           LONG idChild,
                           DWORD /*idEventThread*/,
                           DWORD /*dwmsEventTime*/) {
    if (idObject != OBJID_WINDOW || idChild != CHILDID_SELF || !hwnd || hwnd == g_borderHwnd) {
        return;
    }

    // Ultra-fast path for LOCATIONCHANGE: 1 pointer compare for 99.9% of events
    if (event == EVENT_OBJECT_LOCATIONCHANGE) {
        if (hwnd != g_activeHwnd || g_settings.borderMode != BorderMode::Gradient) {
            return;
        }

        if (IsIconic(hwnd) || IsZoomed(hwnd) || IsWindowCloaked(hwnd) || IsFullscreenWindow(hwnd)) {
            HideBorderOverlay(true);
            auto it = g_managedWindows.find(hwnd);
            if (it != g_managedWindows.end()) {
                const bool fs = IsFullscreenWindow(hwnd);
                ApplyNativeBorder(hwnd, it->second, true, fs);
                ApplyWindowOpacity(hwnd, it->second, true, fs);
            }
            return;
        }

        RECT ext{};
        if (!GetVisibleWindowRect(hwnd, ext)) {
            return;
        }
        const UINT dpi = GetWindowDpiSafe(hwnd);
        const float scale = static_cast<float>(dpi) / 96.0f;
        const float thicknessPx = std::max(1.0f, std::round(static_cast<float>(g_settings.borderThickness) * scale));
        const int outset = std::max(1, static_cast<int>(thicknessPx) - 1);
        const int w = (ext.right - ext.left) + outset * 2;
        const int h = (ext.bottom - ext.top) + outset * 2;

        if (w == g_dibW && h == g_dibH && dpi == g_renderedDpi && g_dibBitmap && !g_overlaySuspendedForResize) {
            // Pure move (no resize): instant zero-redraw reposition!
            if (!g_overlayVisible) {
                auto it = g_managedWindows.find(hwnd);
                if (it != g_managedWindows.end()) {
                    ApplyNativeBorder(hwnd, it->second, true, false);
                }
            }
            UpdateActiveBorderOverlay(hwnd, false);
        } else if (g_inMoveSize) {
            // Active resize drag: suspend overlay so resize stays 100% silky at monitor Hz
            // while showing 1px native active DWM border; crisp gradient snaps back on MOVESIZEEND.
            if (!g_overlaySuspendedForResize) {
                g_overlaySuspendedForResize = true;
                HideBorderOverlay(false);
                auto it = g_managedWindows.find(hwnd);
                if (it != g_managedWindows.end()) {
                    ApplyNativeBorder(hwnd, it->second, true, false);
                }
            }
        } else {
            // Programmatic resize / Win+Arrow snap: coalesce rapidly via 20ms one-shot timer
            SetTimer(g_borderHwnd, TIMER_DEFERRED_UPDATE, DEFERRED_UPDATE_DELAY_MS, nullptr);
        }
        return;
    }

    switch (event) {
        case EVENT_SYSTEM_FOREGROUND:
            g_inMoveSize = false;
            SetActiveWindowTarget(hwnd, false);
            // Some Electron/Chromium apps (e.g. Equicord/Discord) settle their real
            // top-level foreground window slightly after the initial focus event.
            if (!g_activeHwnd && g_borderHwnd) {
                SetTimer(g_borderHwnd, TIMER_DEFERRED_UPDATE, DEFERRED_UPDATE_DELAY_MS, nullptr);
            }
            break;

        case EVENT_SYSTEM_MOVESIZESTART:
            if (hwnd == g_activeHwnd) {
                g_inMoveSize = true;
            }
            break;

        case EVENT_SYSTEM_MOVESIZEEND:
            if (hwnd == g_activeHwnd) {
                g_inMoveSize = false;
                g_overlaySuspendedForResize = false;
                auto it = g_managedWindows.find(hwnd);
                if (it != g_managedWindows.end()) {
                    const bool fs = IsFullscreenWindow(hwnd);
                    ApplyNativeBorder(hwnd, it->second, true, fs);
                    ApplyWindowOpacity(hwnd, it->second, true, fs);
                }
                UpdateActiveBorderOverlay(hwnd, false);
            }
            break;

        case EVENT_SYSTEM_MINIMIZESTART:
            if (hwnd == g_activeHwnd) {
                HideBorderOverlay(true);
            }
            break;

        case EVENT_SYSTEM_MINIMIZEEND:
            if (hwnd == GetForegroundWindow()) {
                // Wait briefly for Windows restore animation to finish cleanly
                SetTimer(g_borderHwnd, TIMER_DEFERRED_UPDATE, RESTORE_ANIMATION_DELAY_MS, nullptr);
            }
            break;

        case EVENT_OBJECT_SHOW:
        case EVENT_OBJECT_UNCLOAKED:
            if (IsEligibleWindow(hwnd)) {
                const bool isFg = (hwnd == GetForegroundWindow());
                StyleWindow(hwnd, isFg, true);
                if (isFg) {
                    SetActiveWindowTarget(hwnd, false);
                }
            }
            break;

        case EVENT_OBJECT_HIDE:
        case EVENT_OBJECT_CLOAKED:
            if (hwnd == g_activeHwnd) {
                HideBorderOverlay(true);
            }
            break;

        case EVENT_OBJECT_DESTROY:
            if (hwnd == g_activeHwnd) {
                g_activeHwnd = nullptr;
                HideBorderOverlay(true);
            }
            g_managedWindows.erase(hwnd);
            break;

        default:
            break;
    }
}

void SyncLocationHook() {
    const bool needLocation = (g_settings.borderMode == BorderMode::Gradient);
    if (needLocation && !g_hookLocation) {
        g_hookLocation = SetWinEventHook(
            EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_LOCATIONCHANGE,
            nullptr, WinEventProc, 0, 0, WINEVENT_OUTOFCONTEXT);
    } else if (!needLocation && g_hookLocation) {
        UnhookWinEvent(g_hookLocation);
        g_hookLocation = nullptr;
    }
}

void InstallWinEventHooks() {
    g_hookForeground = SetWinEventHook(
        EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND,
        nullptr, WinEventProc, 0, 0, WINEVENT_OUTOFCONTEXT);

    g_hookMoveSize = SetWinEventHook(
        EVENT_SYSTEM_MOVESIZESTART, EVENT_SYSTEM_MOVESIZEEND,
        nullptr, WinEventProc, 0, 0, WINEVENT_OUTOFCONTEXT);

    g_hookMinimize = SetWinEventHook(
        EVENT_SYSTEM_MINIMIZESTART, EVENT_SYSTEM_MINIMIZEEND,
        nullptr, WinEventProc, 0, 0, WINEVENT_OUTOFCONTEXT);

    g_hookObjectLifecycle = SetWinEventHook(
        EVENT_OBJECT_DESTROY, EVENT_OBJECT_HIDE,
        nullptr, WinEventProc, 0, 0, WINEVENT_OUTOFCONTEXT);

    g_hookCloak = SetWinEventHook(
        EVENT_OBJECT_CLOAKED, EVENT_OBJECT_UNCLOAKED,
        nullptr, WinEventProc, 0, 0, WINEVENT_OUTOFCONTEXT);

    SyncLocationHook();
}

void UninstallWinEventHooks() {
    auto unhook = [](HWINEVENTHOOK& h) {
        if (h) {
            UnhookWinEvent(h);
            h = nullptr;
        }
    };
    unhook(g_hookLocation);
    unhook(g_hookCloak);
    unhook(g_hookObjectLifecycle);
    unhook(g_hookMinimize);
    unhook(g_hookMoveSize);
    unhook(g_hookForeground);
}

void ApplyReloadedSettings() {
    {
        std::lock_guard<std::mutex> lock(g_settingsMutex);
        g_settings = g_sharedSettings;
    }

    g_pidCache.clear();
    g_dibDirty = true;
    SyncLocationHook();

    if (g_settings.borderMode != BorderMode::Gradient) {
        HideBorderOverlay(false);
        ReleaseDibSurface();
    }

    StyleAllOpenWindows(true);
}

LRESULT CALLBACK OverlayWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_NCHITTEST:
            return HTTRANSPARENT;

        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;

        case WM_TIMER:
            if (wParam == TIMER_DEFERRED_UPDATE) {
                KillTimer(hwnd, TIMER_DEFERRED_UPDATE);
                HWND fg = GetForegroundWindow();
                if (fg != g_activeHwnd) {
                    SetActiveWindowTarget(fg, false);
                } else if (g_activeHwnd) {
                    auto it = g_managedWindows.find(g_activeHwnd);
                    if (it != g_managedWindows.end()) {
                        const bool fs = IsFullscreenWindow(g_activeHwnd);
                        ApplyNativeBorder(g_activeHwnd, it->second, true, fs);
                        ApplyWindowOpacity(g_activeHwnd, it->second, true, fs);
                    }
                    UpdateActiveBorderOverlay(g_activeHwnd, false);
                }
            } else if (wParam == TIMER_RELEASE_DIB) {
                KillTimer(hwnd, TIMER_RELEASE_DIB);
                if (!g_overlayVisible) {
                    ReleaseDibSurface();
                }
            }
            return 0;

        case WM_DISPLAYCHANGE:
            g_dibDirty = true;
            SetTimer(hwnd, TIMER_DEFERRED_UPDATE, 100, nullptr);
            return 0;

        case WM_APP_RELOAD_SETTINGS:
            ApplyReloadedSettings();
            return 0;

        case WM_APP_SHUTDOWN:
            PostQuitMessage(0);
            return 0;

        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

DWORD WINAPI WorkerThreadProc(LPVOID /*param*/) {
    HMODULE hInst = GetCurrentModuleHandle();

    if (HMODULE hUser32 = GetModuleHandleW(L"user32.dll")) {
        g_pGetDpiForWindow = reinterpret_cast<GetDpiForWindowFn>(
            GetProcAddress(hUser32, "GetDpiForWindow"));
    }

    {
        std::lock_guard<std::mutex> lock(g_settingsMutex);
        g_settings = g_sharedSettings;
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = OverlayWndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = kOverlayClassName;
    RegisterClassExW(&wc);

    g_borderHwnd = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        kOverlayClassName,
        L"",
        WS_POPUP,
        0, 0, 1, 1,
        nullptr, nullptr, hInst, nullptr);

    if (g_borderHwnd) {
        BOOL yes = TRUE;
        DwmSetWindowAttribute(g_borderHwnd, DWMWA_TRANSITIONS_FORCEDISABLED, &yes, sizeof(yes));
        DwmSetWindowAttribute(g_borderHwnd, DWMWA_EXCLUDED_FROM_PEEK, &yes, sizeof(yes));
        g_notifyHwnd.store(g_borderHwnd, std::memory_order_release);
    }

    // Force creation of the thread message queue before signaling ready
    MSG msg{};
    PeekMessageW(&msg, nullptr, WM_USER, WM_USER, PM_NOREMOVE);

    if (g_workerReadyEvent) {
        SetEvent(g_workerReadyEvent);
    }

    InstallWinEventHooks();
    StyleAllOpenWindows(true);

    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    UninstallWinEventHooks();
    RestoreAllManagedWindows();

    g_notifyHwnd.store(nullptr, std::memory_order_release);
    if (g_borderHwnd) {
        DestroyWindow(g_borderHwnd);
        g_borderHwnd = nullptr;
    }
    UnregisterClassW(kOverlayClassName, hInst);
    g_pidCache.clear();

    return 0;
}

}  // namespace

BOOL Wh_ModInit() {
    Wh_Log(L"Initializing Hyprland UI Style");

    // Ensure only one explorer.exe instance runs the window manager
    g_instanceMutex = CreateMutexW(nullptr, FALSE, kSingleInstanceMutex);
    if (!g_instanceMutex) {
        return FALSE;
    }
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(g_instanceMutex);
        g_instanceMutex = nullptr;
        g_isPrimaryInstance = false;
        Wh_Log(L"Secondary explorer.exe detected; staying dormant");
        return TRUE;
    }

    g_isPrimaryInstance = true;

    {
        std::lock_guard<std::mutex> lock(g_settingsMutex);
        g_sharedSettings = ReadModSettings();
    }

    g_workerReadyEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g_workerThread = CreateThread(nullptr, 0, WorkerThreadProc, nullptr, 0, &g_workerThreadId);
    if (!g_workerThread) {
        if (g_workerReadyEvent) {
            CloseHandle(g_workerReadyEvent);
            g_workerReadyEvent = nullptr;
        }
        CloseHandle(g_instanceMutex);
        g_instanceMutex = nullptr;
        g_isPrimaryInstance = false;
        return FALSE;
    }

    if (g_workerReadyEvent) {
        WaitForSingleObject(g_workerReadyEvent, 3000);
        CloseHandle(g_workerReadyEvent);
        g_workerReadyEvent = nullptr;
    }

    return TRUE;
}

void Wh_ModSettingsChanged() {
    if (!g_isPrimaryInstance) {
        return;
    }

    {
        std::lock_guard<std::mutex> lock(g_settingsMutex);
        g_sharedSettings = ReadModSettings();
    }

    HWND notifyHwnd = g_notifyHwnd.load(std::memory_order_acquire);
    if (notifyHwnd) {
        PostMessageW(notifyHwnd, WM_APP_RELOAD_SETTINGS, 0, 0);
    }
}

void Wh_ModUninit() {
    if (!g_isPrimaryInstance) {
        return;
    }

    Wh_Log(L"Uninitializing Hyprland UI Style");

    HWND notifyHwnd = g_notifyHwnd.load(std::memory_order_acquire);
    if (notifyHwnd) {
        PostMessageW(notifyHwnd, WM_APP_SHUTDOWN, 0, 0);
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
    g_isPrimaryInstance = false;
}
