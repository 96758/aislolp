// ==WindhawkMod==
// @id              multiwm-animations
// @name            MultiWM Animations
// @description     Hyprland-style animations for opening, closing, minimizing and moving windows. MultiWM not required.
// @version         1.0.0-opt
// @author          meteoni
// @github          https://github.com/Meteoni
// @include         *
// @exclude         ShellExperienceHost.exe
// @exclude         StartMenuExperienceHost.exe
// @exclude         SearchHost.exe
// @exclude         SearchApp.exe
// @exclude         LockApp.exe
// @exclude         TextInputHost.exe
// @exclude         Widgets.exe
// @exclude         WidgetBoard.exe
// @exclude         SystemSettings.exe
// @exclude         PhoneExperienceHost.exe
// @exclude         GameBarPresenceWriter.exe
// @exclude         RuntimeBroker.exe
// @exclude         dllhost.exe
// @exclude         sihost.exe
// @exclude         taskhostw.exe
// @exclude         ctfmon.exe
// @exclude         CredentialUIBroker.exe
// @exclude         backgroundTaskHost.exe
// @exclude         SecurityHealthSystray.exe
// @exclude         msedgewebview2.exe
// @exclude         dwm.exe
// @exclude         ShellHost.exe
// @exclude         PickerHost.exe
// @exclude         DataExchangeHost.exe
// @exclude         CompPkgSrv.exe
// @exclude         SettingSyncHost.exe
// @exclude         smartscreen.exe
// @exclude         UserOOBEBroker.exe
// @exclude         MoUsoCoreWorker.exe
// @exclude         WmiPrvSE.exe
// @exclude         SearchIndexer.exe
// @compilerOptions -lcomctl32 -ldwmapi -luser32 -limm32
// @license         MIT
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# MultiWM Animations (Optimized)

Hyprland- and niri-style animations for opening, closing, minimizing, restoring
and moving windows on Windows 11. MultiWM is not required.

Optimized for low idle RAM/VRAM/CPU usage: lazily initializes DirectComposition
and overlay windows, automatically releases idle overlays/DComp/vsync threads,
and prevents WH_CALLWNDPROC from remaining attached to idle UI threads.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- preset: hyprland
  $name: Preset
  $description: Built-in animation profile or Custom settings below.
  $options:
    - hyprland: Hyprland
    - niri: niri
    - custom: Custom
- openAnimation: true
  $name: Open animation
  $description: Animate windows when opening.
- closeAnimation: true
  $name: Close animation
  $description: Animate windows when closing.
- minimizeRestore: true
  $name: Minimize and restore
  $description: Animate minimizing and restoring windows.
- minimizeStyle: popin
  $name: Minimize style
  $description: Pop in/out around center or animate toward the taskbar.
  $options:
    - popin: Popin
    - taskbar: Taskbar
- windowMoves: true
  $name: Window moves
  $description: Animate window moves and resizes made by another process (e.g. MultiWM). Disable if not using a tiling WM to save resources.
- hideAsClose: true
  $name: Animate hide as close
  $description: Play close animation when an app hides its window instead of destroying it.
- animateDialogs: false
  $name: Animate dialogs
  $description: Also animate owned windows and standard dialogs.
- maxWait: 5000
  $name: Max wait for first frame (ms)
  $description: Maximum time to wait for a newly opened window to draw before revealing it (0-8000).
- cornerRadius: 8
  $name: Corner radius (px)
  $description: Window corner radius at 100% DPI (0-64).
- custom:
    - openScale: 87
      $name: Open scale (percent)
      $description: Starting size percentage when opening (10-100).
    - openCurve: spring
      $name: Open curve
      $options:
        - spring: Spring (Hyprland)
        - niriSpring: Spring (niri)
        - easeOutQuint: Ease out quint
        - easeOutExpo: Ease out expo
        - easeOutCubic: Ease out cubic
        - easeOutQuad: Ease out quad
        - almostLinear: Almost linear
        - linear: Linear
    - openDuration: 410
      $name: Open duration (ms)
      $description: Duration for non-spring open curves (0-3000).
    - fadeInDuration: 173
      $name: Fade-in duration (ms)
      $description: Separate fade-in duration; 0 fades with the motion curve (0-3000).
    - closeScale: 87
      $name: Close scale (percent)
      $description: Ending size percentage when closing (10-100).
    - closeCurve: linear
      $name: Close curve
      $options:
        - spring: Spring (Hyprland)
        - niriSpring: Spring (niri)
        - easeOutQuint: Ease out quint
        - easeOutExpo: Ease out expo
        - easeOutCubic: Ease out cubic
        - easeOutQuad: Ease out quad
        - almostLinear: Almost linear
        - linear: Linear
    - closeDuration: 149
      $name: Close duration (ms)
      $description: Duration for non-spring close curves (0-3000).
    - fadeOutDuration: 146
      $name: Fade-out duration (ms)
      $description: Separate fade-out duration; 0 fades with the motion curve (0-3000).
    - moveCurve: spring
      $name: Move curve
      $options:
        - spring: Spring (Hyprland)
        - niriSpring: Spring (niri)
        - easeOutQuint: Ease out quint
        - easeOutExpo: Ease out expo
        - easeOutCubic: Ease out cubic
        - easeOutQuad: Ease out quad
        - almostLinear: Almost linear
        - linear: Linear
    - moveDuration: 479
      $name: Move duration (ms)
      $description: Duration for non-spring move curves (0-3000).
  $name: Custom animation
  $description: Used when Preset is set to Custom.
*/
// ==/WindhawkModSettings==

#ifndef MULTIWM_SHARED_ANIMATION_PROTOCOL_H
#define MULTIWM_SHARED_ANIMATION_PROTOCOL_H

#include <windows.h>

namespace AnimationProtocol {

inline constexpr wchar_t kCloakProperty[] = L"MultiWM.AnimationCloak";
inline constexpr DWORD kCloakMaxAgeMs = 10000;

inline constexpr wchar_t kAnimatorClass[] = L"WhCompositorWindowAnimationsAnimator";
inline constexpr UINT kPrepareMoveMsg = WM_APP + 2;

}  // namespace AnimationProtocol

#endif  // MULTIWM_SHARED_ANIMATION_PROTOCOL_H

#include <windhawk_utils.h>
#include <windows.h>
#include <dwmapi.h>
#include <imm.h>
#include <dcomp.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <utility>
#include <vector>

#ifndef DWMWA_CLOAK
#define DWMWA_CLOAK 13
#endif
#ifndef DWMWA_CLOAKED
#define DWMWA_CLOAKED 14
#endif
#ifndef DWM_CLOAKED_APP
#define DWM_CLOAKED_APP 0x1
#endif
#ifndef WS_EX_NOREDIRECTIONBITMAP
#define WS_EX_NOREDIRECTIONBITMAP 0x00200000L
#endif

// ---------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------

struct Motion {
  double scale = 0.87;
  int curve = 0;    // see Curve
  int ms = 410;     // a curve's duration; for the spring, its settling time
  int fadeMs = 0;   // the fade's own duration; 0 fades with the motion (niri)
};

struct Settings {
  bool open = true;
  bool close = true;
  bool minimizeRestore = true;
  bool viaTaskbar = false;  // minimize into the taskbar and restore out of it
  bool hideAsClose = true;
  bool dialogs = false;
  bool moves = true;  // moves and resizes made from another process
  Motion in;          // open and restore
  Motion out;         // close, hide and minimize
  Motion move;        // scale and fade unused
  int maxWaitMs = 5000;
  int cornerRadius = 8;
};

static int FadeOutMs(const Settings& s) {
  return s.out.fadeMs > 0 ? s.out.fadeMs : s.out.ms;
}

static SRWLOCK g_settingsLock = SRWLOCK_INIT;
static Settings g_settings;
// Read by the hooks on every call, so kept outside the lock.
static std::atomic<bool> g_anyEnabled{true};
static std::atomic<bool> g_movesEnabled{true};
static bool g_isAppFrameHost = false;

static int ClampInt(int v, int lo, int hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}

// Cached for 2s to avoid repeated kernel syscalls on hot hook paths.
static std::atomic<ULONGLONG> g_animCheckTick{0};
static std::atomic<bool> g_winWantsAnim{true};

static bool WindowsWantsAnimations() {
  const ULONGLONG now = GetTickCount64();
  const ULONGLONG last = g_animCheckTick.load(std::memory_order_relaxed);
  if (last && now - last < 2000) return g_winWantsAnim.load(std::memory_order_relaxed);
  BOOL effects = TRUE;
  SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &effects, 0);
  const bool wants = effects && !GetSystemMetrics(SM_REMOTESESSION);
  g_winWantsAnim.store(wants, std::memory_order_relaxed);
  g_animCheckTick.store(now ? now : 1, std::memory_order_relaxed);
  return wants;
}

static Settings GetSettings() {
  AcquireSRWLockShared(&g_settingsLock);
  Settings s = g_settings;
  ReleaseSRWLockShared(&g_settingsLock);
  if (!WindowsWantsAnimations()) s.open = s.close = s.moves = false;
  return s;
}

// ---------------------------------------------------------------------------
// Globals shared by the hooks and the animation thread
// ---------------------------------------------------------------------------

static HINSTANCE g_module = nullptr;
static std::atomic<bool> g_unloading{false};

// Set on the animation thread for its whole life, and around the calls a hook
// makes itself, so that those pass straight through.
static thread_local bool t_bypass = false;

using DwmSetWindowAttribute_t = decltype(&DwmSetWindowAttribute);
static DwmSetWindowAttribute_t g_origDwmSetWindowAttribute = DwmSetWindowAttribute;

static bool SetCloak(HWND hwnd, bool cloak) {
  BOOL v = cloak ? TRUE : FALSE;
  return SUCCEEDED(g_origDwmSetWindowAttribute(hwnd, DWMWA_CLOAK, &v, sizeof(v)));
}

static void SetTransitionsDisabled(HWND hwnd, bool disabled) {
  BOOL v = disabled ? TRUE : FALSE;
  g_origDwmSetWindowAttribute(hwnd, DWMWA_TRANSITIONS_FORCEDISABLED, &v, sizeof(v));
}

static void MarkAnimationCloak(HWND hwnd) {
  const DWORD now = GetTickCount();
  SetPropW(hwnd, AnimationProtocol::kCloakProperty, (HANDLE)(ULONG_PTR)(now ? now : 1));
}

static void ClearAnimationCloak(HWND hwnd) {
  RemovePropW(hwnd, AnimationProtocol::kCloakProperty);
}

static DWORD GetCloakedFlags(HWND hwnd) {
  DWORD v = 0;
  if (FAILED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &v, sizeof(v)))) return 0;
  return v;
}

// ---------------------------------------------------------------------------
// Time
// ---------------------------------------------------------------------------

static long long g_qpcFreq = 1;

static long long QpcNow() {
  LARGE_INTEGER li;
  QueryPerformanceCounter(&li);
  return li.QuadPart;
}

static double QpcToMs(long long ticks) {
  return (double)ticks * 1000.0 / (double)g_qpcFreq;
}

// ---------------------------------------------------------------------------
// Motion curves
// ---------------------------------------------------------------------------

static double Clamp01(double v) {
  return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v);
}

static double Lerp(double a, double b, double e) {
  return a + (b - a) * e;
}

struct Bezier {
  double x1, y1, x2, y2;

  static double Axis(double t, double p1, double p2) {
    const double mt = 1.0 - t;
    return 3.0 * mt * mt * t * p1 + 3.0 * mt * t * t * p2 + t * t * t;
  }

  double operator()(double x) const {
    if (x <= 0.0) return 0.0;
    if (x >= 1.0) return 1.0;
    double t = x;
    for (int i = 0; i < 8; i++) {
      const double err = Axis(t, x1, x2) - x;
      if (std::fabs(err) < 1e-6) break;
      const double mt = 1.0 - t;
      const double slope = 3.0 * mt * mt * x1 + 6.0 * mt * t * (x2 - x1) + 3.0 * t * t * (1.0 - x2);
      if (std::fabs(slope) < 1e-6) break;
      t = Clamp01(t - err / slope);
    }
    double lo = 0.0, hi = 1.0;
    for (int i = 0; i < 20 && std::fabs(Axis(t, x1, x2) - x) > 1e-5; i++) {
      if (Axis(t, x1, x2) < x) lo = t; else hi = t;
      t = (lo + hi) / 2.0;
    }
    return Axis(t, y1, y2);
  }
};

enum Curve { kSpring, kEaseOutQuint, kEaseOutExpo, kEaseOutCubic, kEaseOutQuad, kAlmostLinear, kLinear, kNiriSpring };
static const wchar_t* const kCurveNames[] = {
    L"spring", L"easeOutQuint", L"easeOutExpo", L"easeOutCubic", L"easeOutQuad", L"almostLinear", L"linear",
    L"niriSpring",
};
static_assert(sizeof(kCurveNames) / sizeof(kCurveNames[0]) == kNiriSpring + 1, "every curve has a name");

static int CurveIndex(PCWSTR name, int fallback) {
  for (int i = 0; i <= kNiriSpring; i++) {
    if (wcscmp(name, kCurveNames[i]) == 0) return i;
  }
  return fallback;
}

static const Bezier kQuintBezier = {0.23, 1.0, 0.32, 1.0};
static const Bezier kAlmostLinearBezier = {0.5, 0.5, 0.75, 1.0};

static double Ease(int curve, double x) {
  x = Clamp01(x);
  const double u = 1.0 - x;
  switch (curve) {
    case kEaseOutQuint: return kQuintBezier(x);
    case kEaseOutExpo: return x >= 1.0 ? 1.0 : 1.0 - std::pow(2.0, -10.0 * x);
    case kEaseOutCubic: return 1.0 - u * u * u;
    case kEaseOutQuad: return 1.0 - u * u;
    case kAlmostLinear: return kAlmostLinearBezier(x);
  }
  return x;
}

static bool IsSpring(int curve) {
  return curve == kSpring || curve == kNiriSpring;
}

static void AdvanceSpring(int curve, double* value, double* velocity, double dtS) {
  if (dtS <= 0.0) return;
  const double x = *value - 1.0;
  const double v = *velocity;
  if (curve == kNiriSpring) {
    // Critically damped, stiffness 800, damping 2*sqrt(800), unit mass.
    constexpr double g = 28.284271247461902;  // sqrt(800.0)
    const double e = std::exp(-g * dtS);
    const double b = v + g * x;
    *value = 1.0 + e * (x + b * dtS);
    *velocity = e * (v - g * b * dtS);
    return;
  }
  // Hyprland's default spring ("easy"): stiffness 238.1191, damping 24.21279333.
  constexpr double kStiffness = 238.1191;
  constexpr double g = 12.106396665;          // damping / 2
  constexpr double wd = 9.5683990191503234;   // sqrt(stiffness - g*g)
  constexpr double invWd = 1.0 / wd;
  const double e = std::exp(-g * dtS);
  const double s = std::sin(wd * dtS);
  const double c = std::cos(wd * dtS);
  *value = 1.0 + e * (x * c + (v + g * x) * invWd * s);
  *velocity = e * (v * c - (g * v + kStiffness * x) * invWd * s);
}

// Precomputed exact settling times (matching 1ms simulation to |1-v|<=0.002 & |vel|<=0.2).
static int SpringSettleMs(int curve) {
  return curve == kNiriSpring ? 300 : 516;
}

// ---------------------------------------------------------------------------
// DirectComposition & Overlay pool
// ---------------------------------------------------------------------------

#ifdef __CRT_UUID_DECL
__CRT_UUID_DECL(IDCompositionVisual, 0x4d93059d, 0x097b, 0x4651, 0x9a, 0x60, 0xf0, 0xf2, 0x51,
                0x16, 0xe2, 0xf3)
#endif

static const wchar_t kOverlayClass[] = L"MultiWMAnimationsOverlay";

static LRESULT CALLBACK OverlayWndProc(HWND hwnd, UINT msg, WPARAM wParam,
                                       LPARAM lParam) {
  switch (msg) {
    case WM_NCDESTROY:
      RemovePropW(hwnd, L"NonRudeHWND");
      break;
    case WM_NCHITTEST:
      return HTTRANSPARENT;
    case WM_MOUSEACTIVATE:
      return MA_NOACTIVATE;
    case WM_ERASEBKGND:
      return 1;
    case WM_PAINT: {
      PAINTSTRUCT ps;
      BeginPaint(hwnd, &ps);
      EndPaint(hwnd, &ps);
      return 0;
    }
  }
  return DefWindowProcW(hwnd, msg, wParam, lParam);
}

using CreateSharedThumbnailVisual_t = HRESULT(WINAPI*)(HWND dst, HWND src, DWORD flags,
                                                       DWM_THUMBNAIL_PROPERTIES* props,
                                                       void* device, void** visual,
                                                       HTHUMBNAIL* thumb);
using QueryWindowThumbnailSourceSize_t = HRESULT(WINAPI*)(HWND src, BOOL clientOnly, SIZE* size);
using DCompositionCreateDevice3_t = HRESULT(WINAPI*)(IUnknown* renderingDevice, REFIID iid,
                                                     void** device);

static CreateSharedThumbnailVisual_t g_createSharedThumbnail = nullptr;
static QueryWindowThumbnailSourceSize_t g_queryThumbnailSourceSize = nullptr;
static HMODULE g_dcompModule = nullptr;
static IDCompositionDesktopDevice* g_dcomp = nullptr;
static bool g_dcompTried = false;

static bool InitDComp() {
  if (g_dcompTried) return g_dcomp != nullptr;
  g_dcompTried = true;
  HMODULE dwm = GetModuleHandleW(L"dwmapi.dll");
  if (!dwm) return false;
  g_createSharedThumbnail =
      (CreateSharedThumbnailVisual_t)GetProcAddress(dwm, MAKEINTRESOURCEA(147));
  g_queryThumbnailSourceSize =
      (QueryWindowThumbnailSourceSize_t)GetProcAddress(dwm, MAKEINTRESOURCEA(162));
  if (!g_createSharedThumbnail || !g_queryThumbnailSourceSize) return false;
  const long long q0 = QpcNow();
  g_dcompModule = LoadLibraryExW(L"dcomp.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
  auto create = g_dcompModule ? (DCompositionCreateDevice3_t)GetProcAddress(
                                    g_dcompModule, "DCompositionCreateDevice3")
                              : nullptr;
  if (!create ||
      FAILED(create(nullptr, __uuidof(IDCompositionDesktopDevice), (void**)&g_dcomp))) {
    g_dcomp = nullptr;
    if (g_dcompModule) {
      FreeLibrary(g_dcompModule);
      g_dcompModule = nullptr;
    }
  }
  Wh_Log(L"DirectComposition %s (%.2f ms)", g_dcomp ? L"ready" : L"unavailable",
         QpcToMs(QpcNow() - q0));
  return g_dcomp != nullptr;
}

static void FreeDComp(bool allowRetry = true) {
  if (g_dcomp) g_dcomp->Release();
  g_dcomp = nullptr;
  if (g_dcompModule) FreeLibrary(g_dcompModule);
  g_dcompModule = nullptr;
  if (allowRetry) g_dcompTried = false;
}

struct Layer {
  IDCompositionVisual2* holder = nullptr;
  IDCompositionVisual* thumbVisual = nullptr;
  HTHUMBNAIL thumb = nullptr;
};

static void ClearLayerThumb(Layer& l) {
  if (l.thumbVisual) {
    if (l.holder) l.holder->RemoveVisual(l.thumbVisual);
    l.thumbVisual->Release();
    l.thumbVisual = nullptr;
  }
  if (l.thumb) DwmUnregisterThumbnail(l.thumb);
  l.thumb = nullptr;
}

static void FreeLayer(Layer& l) {
  ClearLayerThumb(l);
  if (l.holder) l.holder->Release();
  l = Layer();
}

static bool SetLayerThumb(HWND host, Layer& l, HWND from, RECT src, bool fit = false) {
  ClearLayerThumb(l);
  DWM_THUMBNAIL_PROPERTIES p = {};
  p.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_OPACITY | DWM_TNP_VISIBLE |
              DWM_TNP_SOURCECLIENTAREAONLY | (fit ? 0 : DWM_TNP_RECTSOURCE);
  p.rcSource = src;
  p.rcDestination = {0, 0, src.right - src.left, src.bottom - src.top};
  p.opacity = 255;
  p.fVisible = TRUE;
  p.fSourceClientAreaOnly = FALSE;
  IUnknown* visual = nullptr;
  if (FAILED(g_createSharedThumbnail(host, from, 2, &p, g_dcomp, (void**)&visual, &l.thumb)) ||
      !visual) {
    if (l.thumb) DwmUnregisterThumbnail(l.thumb);
    l.thumb = nullptr;
    return false;
  }
  const HRESULT hr = visual->QueryInterface(__uuidof(IDCompositionVisual), (void**)&l.thumbVisual);
  visual->Release();
  if (FAILED(hr) || FAILED(l.holder->AddVisual(l.thumbVisual, FALSE, nullptr))) {
    ClearLayerThumb(l);
    return false;
  }
  return true;
}

static void SetLayerTransform(Layer& l, float sx, float sy, float dx, float dy) {
  if (!l.holder) return;
  const D2D_MATRIX_3X2_F m = {sx, 0.0f, 0.0f, sy, dx, dy};
  l.holder->SetTransform(m);
}

struct Overlay {
  HWND host = nullptr;
  RECT hostRect{};
  bool busy = false;
  IDCompositionTarget* target = nullptr;
  IDCompositionVisual2* blob = nullptr;
  IDCompositionRectangleClip* clip = nullptr;
  IDCompositionEffectGroup* blobFx = nullptr;
  int blobAlpha = -1;
  // Cached clip & transform values to skip redundant COM calls and DWM commits.
  float clipL = 0.0f, clipT = 0.0f, clipR = 0.0f, clipB = 0.0f, clipRR = -1.0f;
  bool clipValid = false;
  float txSx = 0.0f, txSy = 0.0f, txDx = 0.0f, txDy = 0.0f;
  bool txValid = false;
  bool thumbDirty = false;
  Layer contentLayer;
};

static const int kMaxOverlays = 8;
static Overlay g_overlays[kMaxOverlays];

static void FreeComposition(Overlay* o) {
  FreeLayer(o->contentLayer);
  if (o->clip) o->clip->Release();
  if (o->blobFx) o->blobFx->Release();
  if (o->blob) o->blob->Release();
  if (o->target) o->target->Release();
  o->clip = nullptr;
  o->blobFx = nullptr;
  o->blob = nullptr;
  o->target = nullptr;
  o->blobAlpha = -1;
  o->clipValid = false;
  o->txValid = false;
  o->thumbDirty = false;
}

static void DestroyOverlay(Overlay* o) {
  const bool hadComp = o->target || o->blob || o->clip || o->blobFx || o->contentLayer.holder;
  FreeComposition(o);
  if (hadComp && g_dcomp) g_dcomp->Commit();
  if (o->host) DestroyWindow(o->host);
  *o = Overlay();
}

static bool SetBlobAlpha(Overlay* o, int alpha) {
  alpha = ClampInt(alpha, 0, 255);
  if (alpha == o->blobAlpha || !o->blobFx) return false;
  o->blobFx->SetOpacity(alpha / 255.0f);
  o->blobAlpha = alpha;
  return true;
}

static bool CreateComposition(Overlay* o) {
  if (FAILED(g_dcomp->CreateTargetForHwnd(o->host, TRUE, &o->target)) ||
      FAILED(g_dcomp->CreateVisual(&o->blob)) || FAILED(g_dcomp->CreateRectangleClip(&o->clip)) ||
      FAILED(g_dcomp->CreateEffectGroup(&o->blobFx)) ||
      FAILED(g_dcomp->CreateVisual(&o->contentLayer.holder))) {
    return false;
  }
  o->blob->SetClip(o->clip);
  o->blob->SetEffect(o->blobFx);
  SetBlobAlpha(o, 0);
  o->blob->SetBorderMode(DCOMPOSITION_BORDER_MODE_SOFT);
  o->contentLayer.holder->SetBorderMode(DCOMPOSITION_BORDER_MODE_SOFT);
  return SUCCEEDED(o->blob->AddVisual(o->contentLayer.holder, FALSE, nullptr)) &&
         SUCCEEDED(o->target->SetRoot(o->blob)) && SUCCEEDED(g_dcomp->Commit());
}

static std::atomic<bool> g_overlayBlocked{false};

static bool CreateOverlay(Overlay* o) {
  if (!InitDComp()) return false;
  o->host = CreateWindowExW(WS_EX_NOREDIRECTIONBITMAP | WS_EX_LAYERED | WS_EX_TRANSPARENT |
                                WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                            kOverlayClass, L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr,
                            g_module, nullptr);
  if (!o->host) return false;
  if (!(GetWindowLongW(o->host, GWL_EXSTYLE) & WS_EX_NOREDIRECTIONBITMAP)) {
    Wh_Log(L"Another mod changed the overlay's style; windows of this process won't animate");
    g_overlayBlocked.store(true);
    DestroyOverlay(o);
    return false;
  }
  SetPropW(o->host, L"NonRudeHWND", (HANDLE)TRUE);
  SetLayeredWindowAttributes(o->host, 0, 255, LWA_ALPHA);
  if (!CreateComposition(o)) {
    DestroyOverlay(o);
    return false;
  }
  return true;
}

static Overlay* AcquireOverlay() {
  for (Overlay& o : g_overlays) {
    if (!o.busy && o.host) {
      o.busy = true;
      return &o;
    }
  }
  for (Overlay& o : g_overlays) {
    if (!o.busy && !o.host) {
      if (!CreateOverlay(&o)) return nullptr;
      o.busy = true;
      return &o;
    }
  }
  return nullptr;
}

static void ReleaseOverlay(Overlay* o) {
  if (!o) return;
  const bool hadThumb = o->contentLayer.thumbVisual != nullptr || o->contentLayer.thumb != nullptr;
  ClearLayerThumb(o->contentLayer);
  const bool alphaChanged = SetBlobAlpha(o, 0);
  o->clipValid = false;
  o->txValid = false;
  o->thumbDirty = false;
  if ((hadThumb || alphaChanged) && g_dcomp) g_dcomp->Commit();
  SetWindowPos(o->host, nullptr, 0, 0, 0, 0,
               SWP_HIDEWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
  o->busy = false;
}

static bool HasExtraOverlays() {
  for (int i = 1; i < kMaxOverlays; i++) {
    if (g_overlays[i].host) return true;
  }
  return false;
}

static bool HasAnyOverlay() {
  for (const Overlay& o : g_overlays) {
    if (o.host) return true;
  }
  return false;
}

static bool HasBusyOverlay() {
  for (const Overlay& o : g_overlays) {
    if (o.busy) return true;
  }
  return false;
}

static void TrimExtraOverlays() {
  for (int i = 1; i < kMaxOverlays; i++) {
    if (!g_overlays[i].busy && g_overlays[i].host) DestroyOverlay(&g_overlays[i]);
  }
}

static void DestroyOverlays() {
  const bool hadDComp = g_dcomp != nullptr;
  for (Overlay& o : g_overlays) DestroyOverlay(&o);
  FreeDComp(hadDComp);
}

// ---------------------------------------------------------------------------
// Store apps
// ---------------------------------------------------------------------------

static bool IsStoreFrame(HWND h) {
  wchar_t cls[32] = L"";
  return GetClassNameW(h, cls, 32) && wcscmp(cls, L"ApplicationFrameWindow") == 0;
}

static bool MakeTransparent(HWND frame) {
  const LONG ex = GetWindowLongW(frame, GWL_EXSTYLE);
  if (ex & WS_EX_LAYERED) return false;
  SetWindowLongW(frame, GWL_EXSTYLE, ex | WS_EX_LAYERED);
  return SetLayeredWindowAttributes(frame, 0, 0, LWA_ALPHA);
}

static void MakeOpaque(HWND frame) {
  SetLayeredWindowAttributes(frame, 0, 255, LWA_ALPHA);
}

static void EndTransparency(HWND frame) {
  if (!IsWindow(frame)) return;
  BYTE alpha = 0;
  if (!GetLayeredWindowAttributes(frame, nullptr, &alpha, nullptr) || alpha != 255) return;
  SetWindowLongW(frame, GWL_EXSTYLE, GetWindowLongW(frame, GWL_EXSTYLE) & ~WS_EX_LAYERED);
}

static bool IsProcess(PCWSTR name) {
  wchar_t path[MAX_PATH] = L"";
  GetModuleFileNameW(nullptr, path, MAX_PATH);
  const wchar_t* file = wcsrchr(path, L'\\');
  return file && _wcsicmp(file + 1, name) == 0;
}

using TransitionWindow_t = HRESULT(WINAPI*)(HWND, DWORD);
static const DWORD kOpeningTransition = 0x5d;
static const DWORD kClosingTransition = 0x20000055;
static const DWORD kClosingMs = 1000;

static bool ContainsCaseInsensitive(const char* haystack, size_t maxLen, const char* needle) {
  const size_t nlen = strlen(needle);
  if (nlen == 0 || maxLen < nlen) return false;
  for (size_t i = 0; i + nlen <= maxLen && haystack[i]; i++) {
    if (_strnicmp(haystack + i, needle, nlen) == 0) return true;
  }
  return false;
}

static WORD DwmImportNumber(const BYTE* base, DWORD imageSize, const void* slot) {
  const auto* dos = (const IMAGE_DOS_HEADER*)base;
  const auto* nt = (const IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
  const auto* directories = nt->OptionalHeader.DataDirectory;
  const BYTE* const end = base + imageSize;
  const auto find = [&](DWORD dll, DWORD slotsAt, DWORD namesAt) -> WORD {
    if (!dll || !slotsAt || !namesAt || dll >= imageSize || slotsAt >= imageSize || namesAt >= imageSize) {
      return 0;
    }
    if (!ContainsCaseInsensitive((const char*)(base + dll), imageSize - dll, "dwmapi")) return 0;
    const auto* slots = (const IMAGE_THUNK_DATA*)(base + slotsAt);
    const auto* names = (const IMAGE_THUNK_DATA*)(base + namesAt);
    for (; (const BYTE*)(names + 1) <= end && (const BYTE*)(slots + 1) <= end && names->u1.AddressOfData;
         slots++, names++) {
      if (slots == slot) {
        return IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal) ? IMAGE_ORDINAL(names->u1.Ordinal) : 0;
      }
    }
    return 0;
  };
  if (const DWORD at = directories[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress; at && at < imageSize) {
    for (const auto* d = (const IMAGE_IMPORT_DESCRIPTOR*)(base + at);
         (const BYTE*)(d + 1) <= end && d->Name; d++) {
      if (const WORD number = find(d->Name, d->FirstThunk, d->OriginalFirstThunk)) return number;
    }
  }
  if (const DWORD at = directories[IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT].VirtualAddress; at && at < imageSize) {
    for (const auto* d = (const IMAGE_DELAYLOAD_DESCRIPTOR*)(base + at);
         (const BYTE*)(d + 1) <= end && d->DllNameRVA; d++) {
      if (const WORD number = find(d->DllNameRVA, d->ImportAddressTableRVA, d->ImportNameTableRVA)) return number;
    }
  }
  return 0;
}

#if defined(_M_X64) || defined(__x86_64__)

static bool LoadsClosing(const BYTE* code, const BYTE*, const BYTE* end) {
  const BYTE load[] = {0xba, 0x55, 0x00, 0x00, 0x20};  // mov edx, kClosingTransition
  return end - code >= (ptrdiff_t)sizeof(load) && memcmp(code, load, sizeof(load)) == 0;
}

static const void* NextCallSlot(const BYTE* code, const BYTE*, const BYTE* end) {
  for (int i = 0; i < 8 && code < end; i++) {
    WH_DISASM_RESULT instruction;
    if (!Wh_Disasm((void*)code, &instruction) || !instruction.length) return nullptr;
    if (strncmp(instruction.text, "call", 4) == 0) {
      unsigned long long slot = 0;
      return sscanf(instruction.text, "call [0x%llx]", &slot) == 1 ? (const void*)slot : nullptr;
    }
    code += instruction.length;
  }
  return nullptr;
}

#elif defined(_M_ARM64) || defined(__aarch64__)

static const int kCodeStep = 4;

static ptrdiff_t Offset19(DWORD instruction) {
  return (LONG)(instruction << 8) >> 13;
}

static bool LoadsClosing(const BYTE* code, const BYTE* begin, const BYTE* end) {
  const DWORD load = *(const DWORD*)code;
  if ((load & 0xff00001f) != 0x18000001) return false;
  const BYTE* const value = code + Offset19(load) * 4;
  return value >= begin && end - value >= 4 && *(const DWORD*)value == kClosingTransition;
}

static const void* NextCallSlot(const BYTE* code, const BYTE* begin, const BYTE* end) {
  for (int i = 0; i < 8 && end - code >= 4; i++, code += 4) {
    const DWORD call = *(const DWORD*)code;
    if ((call & 0xfc000000) != 0x94000000) continue;
    const BYTE* const at = code + ((LONG)(call << 6) >> 6) * (ptrdiff_t)4;
    if (at < begin || end - at < 12) return nullptr;
    const auto* stub = (const DWORD*)at;
    if ((stub[0] & 0x9f00001f) != 0x90000010 ||
        (stub[1] & 0xffc003ff) != 0xf9400210 ||
        stub[2] != 0xd61f0200) {
      return nullptr;
    }
    const ptrdiff_t pages = Offset19(stub[0]) * 4 + (stub[0] >> 29 & 3);
    return (const BYTE*)((ULONG_PTR)at & ~(ULONG_PTR)0xfff) + pages * 0x1000 + (stub[1] >> 10 & 0xfff) * 8;
  }
  return nullptr;
}

#else

static const int kCodeStep = 1;

static bool LoadsClosing(const BYTE*, const BYTE*, const BYTE*) {
  return false;
}

static const void* NextCallSlot(const BYTE*, const BYTE*, const BYTE*) {
  return nullptr;
}

#endif

static WORD FindTransitionNumber(const BYTE* base) {
  const auto* dos = (const IMAGE_DOS_HEADER*)base;
  if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0) return 0;
  const auto* nt = (const IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
  if (nt->Signature != IMAGE_NT_SIGNATURE) return 0;
  const DWORD imageSize = nt->OptionalHeader.SizeOfImage;
  const auto* section = IMAGE_FIRST_SECTION(nt);
  WORD number = 0;
  for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, section++) {
    if (!(section->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
    if (section->VirtualAddress >= imageSize) continue;
    const DWORD maxLen = imageSize - section->VirtualAddress;
    const DWORD len = section->Misc.VirtualSize < maxLen ? section->Misc.VirtualSize : maxLen;
    const BYTE* const begin = base + section->VirtualAddress;
    const BYTE* const end = begin + len;
#if defined(_M_X64) || defined(__x86_64__)
    for (const BYTE* p = begin; end - p >= 5; ) {
      p = (const BYTE*)memchr(p, 0xba, (size_t)(end - p));
      if (!p || end - p < 5) break;
      if (!LoadsClosing(p, begin, end)) {
        p++;
        continue;
      }
      const void* const slot = NextCallSlot(p, base, end);
      const WORD found = slot ? DwmImportNumber(base, imageSize, slot) : 0;
      p++;
      if (!found) continue;
      if (number && number != found) {
        Wh_Log(L"Store apps: transition function not certain (%d or %d)", number, found);
        return 0;
      }
      number = found;
    }
#else
    const BYTE* const moduleEnd = base + imageSize;
    for (const BYTE* p = begin; end - p >= 4; p += kCodeStep) {
      if (!LoadsClosing(p, begin, end)) continue;
      const void* const slot = NextCallSlot(p, base, moduleEnd);
      const WORD found = slot ? DwmImportNumber(base, imageSize, slot) : 0;
      if (!found) continue;
      if (number && number != found) {
        Wh_Log(L"Store apps: transition function not certain (%d or %d)", number, found);
        return 0;
      }
      number = found;
    }
#endif
  }
  return number;
}

static TransitionWindow_t FindTransitionWindow() {
  const HMODULE dwm = GetModuleHandleW(L"dwmapi.dll");
  if (!dwm) return nullptr;
  const HMODULE module = LoadLibraryExW(L"twinui.pcshell.dll", nullptr,
                                        LOAD_LIBRARY_AS_IMAGE_RESOURCE | LOAD_LIBRARY_SEARCH_SYSTEM32);
  if (!module) return nullptr;
  const WORD number = FindTransitionNumber((const BYTE*)((ULONG_PTR)module & ~(ULONG_PTR)3));
  FreeLibrary(module);
  Wh_Log(L"Store apps: transition function %d", number);
  if (!number) return nullptr;
  return (TransitionWindow_t)GetProcAddress(dwm, MAKEINTRESOURCEA(number));
}

struct UncloakedFrame {
  HWND frame;
  HANDLE timer;
};
static SRWLOCK g_uncloakedLock = SRWLOCK_INIT;
static std::vector<UncloakedFrame> g_uncloaked;
static HANDLE g_uncloakedTimers = nullptr;

static bool RemoveUncloaked(HWND frame) {
  const auto it = std::find_if(g_uncloaked.begin(), g_uncloaked.end(),
                               [&](const UncloakedFrame& u) { return u.frame == frame; });
  if (it == g_uncloaked.end()) return false;
  if (g_uncloakedTimers) (void)DeleteTimerQueueTimer(g_uncloakedTimers, it->timer, nullptr);
  g_uncloaked.erase(it);
  return true;
}

static void CloakLeftover(HWND frame) {
  AcquireSRWLockExclusive(&g_uncloakedLock);
  if (RemoveUncloaked(frame) && IsStoreFrame(frame)) {
    Wh_Log(L"Store apps: closed frame %p still there, cloaked now", (void*)frame);
    SetCloak(frame, true);
  }
  ReleaseSRWLockExclusive(&g_uncloakedLock);
}

static void CALLBACK OnUncloakedTimer(void* frame, BOOLEAN) {
  CloakLeftover((HWND)frame);
}

static bool LeaveUncloaked(HWND frame) {
  AcquireSRWLockExclusive(&g_uncloakedLock);
  RemoveUncloaked(frame);
  HANDLE timer = nullptr;
  const bool left = g_uncloakedTimers && CreateTimerQueueTimer(&timer, g_uncloakedTimers, OnUncloakedTimer, frame,
                                                               kClosingMs, 0, WT_EXECUTEONLYONCE);
  if (left) g_uncloaked.push_back({frame, timer});
  ReleaseSRWLockExclusive(&g_uncloakedLock);
  return left;
}

static void ForgetUncloaked(HWND frame) {
  AcquireSRWLockExclusive(&g_uncloakedLock);
  RemoveUncloaked(frame);
  ReleaseSRWLockExclusive(&g_uncloakedLock);
}

static void CloakLeftovers() {
  AcquireSRWLockExclusive(&g_uncloakedLock);
  const HANDLE timers = std::exchange(g_uncloakedTimers, nullptr);
  ReleaseSRWLockExclusive(&g_uncloakedLock);
  if (!timers) return;
  DeleteTimerQueueEx(timers, INVALID_HANDLE_VALUE);
  while (!g_uncloaked.empty()) CloakLeftover(g_uncloaked.back().frame);
}

// ---------------------------------------------------------------------------
// Animation slots & engine
// ---------------------------------------------------------------------------

enum Kind { kOpen, kRestore, kClose, kHide, kMinimize, kMove };

static bool IsOpenKind(int kind) {
  return kind == kOpen || kind == kRestore;
}

static bool HoldsCloak(int kind) {
  return IsOpenKind(kind) || kind == kMove;
}

static const wchar_t* KindName(int kind) {
  switch (kind) {
    case kOpen: return L"open";
    case kRestore: return L"restore";
    case kClose: return L"close";
    case kHide: return L"hide";
    case kMinimize: return L"minimize";
    case kMove: return L"move";
  }
  return L"?";
}

enum SlotState { kFree, kClaimed, kShowing, kPending, kActive };
enum Phase { kWaitShown, kWaitReady, kCover, kAnimate, kHandoff };
enum Gate { kGateWaiting, kGateCovered, kGateAbandoned, kGateFailed };
enum Step { kStepDone, kStepAnimating, kStepHolding, kStepWaiting };

static const int kMaxSlots = 16;

struct Look {
  double l, t, r, b;
  double radius;
  double alpha;
};

struct Cloak {
  bool ours = false;
  int app = -1;
  bool transparent = false;
};

struct Animation {
  int phase = kAnimate;
  Overlay* ov = nullptr;
  POINT hostOrg{};
  bool contentLive = false;
  double scale = 1.0;
  RECT frame{};
  RECT insets{};
  SIZE winSize{};
  double srcX = 0.0, srcY = 0.0, srcW = 1.0, srcH = 1.0;
  SIZE contentSize{};
  bool measured = false;
  bool measureFailed = false;
  bool srcWindowShaped = false;
  double srcSx = 1.0, srcSy = 1.0;
  double drawnW = 0.0, drawnH = 0.0;
  double rWin = 0.0;
  Motion m;
  Look from{};
  Look cur{};
  RECT closeTarget{};
  double closeRadius = 0.0;
  double clockMs = 0.0;
  double speed = 1.0;
  double springP = 0.0, springV = 0.0;
  double springPx = 1.0;
  bool springDone = false;
  bool adopted = false;
  double adoptVelPx = 0.0;
  long long lastStepQpc = 0;
  bool moved = false;
  long long takenOverQpc = 0;
  long long readyQpc = 0;
  int handoffFrames = 0;
  int coverFrames = 0;
  long long hiddenSince = 0;
  long long visibleSince = 0;
  long long startQpc = 0;
  long long shownQpc = 0;
  int frames = 0;
  double maxStepMs = 0.0;
};

struct Slot : Animation {
  std::atomic<int> state{kFree};
  std::atomic<int> refs{0};
  std::atomic<HWND> key{nullptr};

  HWND target = nullptr;
  int kind = kOpen;
  Settings s;
  long long requestQpc = 0;

  std::atomic<bool> cloakedByUs{false};
  std::atomic<int> appCloak{-1};
  std::atomic<bool> transparent{false};
  std::atomic<bool> appUncloaked{false};
  std::atomic<long long> lastPaint{0};
  std::atomic<bool> paintDone{false};
  std::atomic<int> gate{kGateWaiting};
  HANDLE gateEvent = nullptr;
  std::atomic<bool> showingContent{false};
  std::atomic<bool> dropContent{false};
  HANDLE contentEvent = nullptr;
  std::atomic<long long> leaving{0};
};

static Slot g_slots[kMaxSlots];
static std::atomic<int> g_activeSlots{0};
static std::atomic<int> g_openSlots{0};
static std::atomic<int> g_leavingCount{0};
static std::atomic<HANDLE> g_wakeEvent{nullptr};
static HANDLE g_animThread = nullptr;
static std::atomic<bool> g_animThreadRunning{false};
static SRWLOCK g_threadLock = SRWLOCK_INIT;
static DWORD g_pid = 0;

static Slot* FindSlot(HWND hwnd) {
  if (!hwnd || g_activeSlots.load(std::memory_order_acquire) == 0) return nullptr;
  for (Slot& a : g_slots) {
    if (a.key.load(std::memory_order_acquire) == hwnd) return &a;
  }
  return nullptr;
}

static Slot* ClaimSlot(HWND hwnd, int kind, const Settings& s) {
  for (Slot& a : g_slots) {
    int expected = kFree;
    if (!a.state.compare_exchange_strong(expected, kClaimed)) continue;
    static_cast<Animation&>(a) = {};
    a.target = hwnd;
    a.kind = kind;
    a.s = s;
    a.requestQpc = QpcNow();
    a.cloakedByUs.store(false);
    a.appCloak.store(-1);
    a.transparent.store(false);
    a.appUncloaked.store(false);
    a.lastPaint.store(0);
    a.paintDone.store(false);
    a.gate.store(kGateWaiting);
    a.showingContent.store(false);
    a.dropContent.store(false);
    a.leaving.store(0);
    a.refs.store(1);
    if (!a.gateEvent) a.gateEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (a.gateEvent) ResetEvent(a.gateEvent);
    if (!a.contentEvent) a.contentEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (a.contentEvent) ResetEvent(a.contentEvent);
    if (kind == kOpen) g_openSlots.fetch_add(1, std::memory_order_acq_rel);
    g_activeSlots.fetch_add(1, std::memory_order_acq_rel);
    a.key.store(hwnd, std::memory_order_release);
    return &a;
  }
  return nullptr;
}

static void ReleaseSlot(Slot* a) {
  const bool wasOpen = a->kind == kOpen;
  a->key.store(nullptr, std::memory_order_release);
  a->target = nullptr;
  if (wasOpen) g_openSlots.fetch_sub(1, std::memory_order_acq_rel);
  g_activeSlots.fetch_sub(1, std::memory_order_acq_rel);
  a->state.store(kFree, std::memory_order_release);
}

static void UnrefSlot(Slot* a) {
  if (a->refs.fetch_sub(1, std::memory_order_acq_rel) == 1) ReleaseSlot(a);
}

static Cloak CloakOf(Slot* a) {
  return {a->cloakedByUs.load(), a->appCloak.load(), a->transparent.load()};
}

static void GiveBackWindow(HWND h, const Cloak& c) {
  if (!IsWindow(h)) return;
  if (c.ours || c.app != -1) SetCloak(h, c.app == 1);
  if (c.transparent) MakeOpaque(h);
  ClearAnimationCloak(h);
  SetTransitionsDisabled(h, false);
}

static CRITICAL_SECTION g_cloakLock;

static bool TakeOver(Slot* a, HWND h, Cloak* cloak) {
  EnterCriticalSection(&g_cloakLock);
  HWND expected = h;
  const bool owned = a->key.compare_exchange_strong(expected, nullptr);
  if (owned) *cloak = CloakOf(a);
  LeaveCriticalSection(&g_cloakLock);
  return owned;
}

static bool HandBack(Slot* a) {
  EnterCriticalSection(&g_cloakLock);
  Cloak cloak;
  const bool owned = TakeOver(a, a->target, &cloak);
  if (owned) GiveBackWindow(a->target, cloak);
  LeaveCriticalSection(&g_cloakLock);
  return owned;
}

static bool TakenOver(Slot* a) {
  return HoldsCloak(a->kind) && a->phase != kHandoff && !a->key.load(std::memory_order_acquire);
}

static void FinishLeaving(Slot* a) {
  if (!a->leaving.exchange(0, std::memory_order_acq_rel)) return;
  g_leavingCount.fetch_sub(1, std::memory_order_acq_rel);
  GiveBackWindow(a->target, CloakOf(a));
  UnrefSlot(a);
}

static void FinishLeaving(HWND h) {
  if (g_leavingCount.load(std::memory_order_acquire) == 0) return;
  for (Slot& a : g_slots) {
    if (a.leaving.load(std::memory_order_acquire) && a.target == h) FinishLeaving(&a);
  }
}

static bool IsLeaving(HWND h) {
  if (g_leavingCount.load(std::memory_order_acquire) == 0) return false;
  for (Slot& a : g_slots) {
    if (a.leaving.load(std::memory_order_acquire) && a.target == h) return true;
  }
  return false;
}

static DWORD WINAPI AnimThreadProc(void*);
static void AnswerSentMessages();

static bool EnsureAnimThread() {
  if (g_animThreadRunning.load(std::memory_order_acquire)) return true;
  AcquireSRWLockExclusive(&g_threadLock);
  if (!g_animThread && !g_unloading.load(std::memory_order_acquire)) {
    if (!g_wakeEvent.load(std::memory_order_relaxed)) {
      g_wakeEvent.store(CreateEventW(nullptr, FALSE, FALSE, nullptr), std::memory_order_release);
    }
    if (g_wakeEvent.load(std::memory_order_relaxed)) {
      g_animThread = CreateThread(nullptr, 0, AnimThreadProc, nullptr, 0, nullptr);
      if (g_animThread) g_animThreadRunning.store(true, std::memory_order_release);
    }
  }
  const bool ok = g_animThread != nullptr;
  ReleaseSRWLockExclusive(&g_threadLock);
  return ok;
}

static void Wake() {
  HANDLE ev = g_wakeEvent.load(std::memory_order_acquire);
  if (ev) SetEvent(ev);
}

static void Leave(Slot* a) {
  if (!a->leaving.exchange(QpcNow(), std::memory_order_acq_rel)) {
    g_leavingCount.fetch_add(1, std::memory_order_acq_rel);
  }
  Wake();
}

static void PublishSlot(Slot* a) {
  a->state.store(kPending, std::memory_order_release);
  Wake();
}

// ---------------------------------------------------------------------------
// Geometry
// ---------------------------------------------------------------------------

static bool CursorOnTaskbar(POINT* pt) {
  if (!GetCursorPos(pt)) return false;
  static const wchar_t* const kClasses[] = {
      L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd", L"NotifyIconOverflowWindow",
      L"TopLevelWindowForOverflowXamlIsland"};
  for (const wchar_t* cls : kClasses) {
    HWND w = nullptr;
    while ((w = FindWindowExW(nullptr, w, cls, nullptr))) {
      RECT r;
      if (IsWindowVisible(w) && GetWindowRect(w, &r) && PtInRect(&r, *pt)) return true;
    }
  }
  return false;
}

static POINT TaskbarPoint(const RECT& f, const MONITORINFO& mi) {
  const RECT& m = mi.rcMonitor;
  const RECT& w = mi.rcWork;
  const int cx = ClampInt((f.left + f.right) / 2, m.left, m.right - 1);
  const int cy = ClampInt((f.top + f.bottom) / 2, m.top, m.bottom - 1);
  if (w.bottom < m.bottom) return {cx, (w.bottom + m.bottom) / 2};
  if (w.top > m.top) return {cx, (m.top + w.top) / 2};
  if (w.left > m.left) return {(m.left + w.left) / 2, cy};
  if (w.right < m.right) return {(w.right + m.right) / 2, cy};
  return {cx, m.bottom - 1};
}

static RECT TaskbarRect(Slot* a) {
  POINT pt;
  if (!CursorOnTaskbar(&pt)) {
    MONITORINFO mi = {sizeof(mi), {}, {}, 0};
    GetMonitorInfoW(MonitorFromRect(&a->frame, MONITOR_DEFAULTTONEAREST), &mi);
    pt = TaskbarPoint(a->frame, mi);
  }
  const double fw = a->frame.right - a->frame.left;
  const double fh = a->frame.bottom - a->frame.top;
  const double k = 64.0 * a->scale / (fw > fh ? fw : fh);
  const double hw = fw * k / 2.0;
  const double hh = fh * k / 2.0;
  return {(LONG)std::lround(pt.x - hw), (LONG)std::lround(pt.y - hh), (LONG)std::lround(pt.x + hw),
          (LONG)std::lround(pt.y + hh)};
}

static double WindowRadius(Slot* a) {
  HWND h = a->target;
  if (IsZoomed(h)) return 0.0;
  DWORD pref = 0;
  DwmGetWindowAttribute(h, DWMWA_WINDOW_CORNER_PREFERENCE, &pref, sizeof(pref));
  if (pref == DWMWCP_DONOTROUND) return 0.0;
  MONITORINFO mi = {sizeof(mi), {}, {}, 0};
  if (GetMonitorInfoW(MonitorFromRect(&a->frame, MONITOR_DEFAULTTONEAREST), &mi)) {
    const RECT& m = mi.rcMonitor;
    if (a->frame.left <= m.left && a->frame.top <= m.top && a->frame.right >= m.right &&
        a->frame.bottom >= m.bottom) {
      return 0.0;
    }
  }
  double r = a->s.cornerRadius * a->scale;
  if (pref == DWMWCP_ROUNDSMALL) r *= 0.5;
  return r;
}

static void ReleaseContent(Slot* a);

static void UpdateSourceScale(Slot* a) {
  const double fw = a->frame.right - a->frame.left;
  const double fh = a->frame.bottom - a->frame.top;
  const double ww = a->winSize.cx;
  const double wh = a->winSize.cy;
  SIZE src = {};
  const bool sized = SUCCEEDED(g_queryThumbnailSourceSize(a->target, FALSE, &src));
  if (!sized || src.cx <= 0 || src.cy <= 0 || fw <= 0 || fh <= 0 || ww <= 0 || wh <= 0) {
    if (a->measured) {
      if (!a->measureFailed) {
        Wh_Log(L"%s: source size %s %ldx%ld, the last one kept", KindName(a->kind), sized ? L"ok" : L"failed",
               src.cx, src.cy);
      }
      a->measureFailed = true;
      return;
    }
    Wh_Log(L"%s: no content, source size %s %ldx%ld", KindName(a->kind), sized ? L"ok" : L"failed",
           src.cx, src.cy);
    ReleaseContent(a);
    return;
  }
  a->measured = true;
  a->measureFailed = false;
  const double frameErr = std::fabs(src.cx * fh - src.cy * fw);
  const double windowErr = std::fabs(src.cx * wh - src.cy * ww);
  const bool windowShaped = windowErr < frameErr;
  if (a->kind == kMove) {
    if (!a->contentSize.cx) {
      a->srcWindowShaped = windowShaped;
      a->srcSx = src.cx / (a->srcWindowShaped ? ww : fw);
      a->srcSy = src.cy / (a->srcWindowShaped ? wh : fh);
      if (!SetLayerThumb(a->ov->host, a->ov->contentLayer, a->target, {0, 0, src.cx, src.cy}, true)) {
        Wh_Log(L"%s: no content, composition thumbnail failed", KindName(a->kind));
        ReleaseContent(a);
        return;
      }
      a->contentSize = src;
      a->ov->thumbDirty = true;
    }
    const double insW = a->insets.left + a->insets.right;
    const double insH = a->insets.top + a->insets.bottom;
    a->drawnW = src.cx / a->srcSx + (a->srcWindowShaped ? 0.0 : insW);
    a->drawnH = src.cy / a->srcSy + (a->srcWindowShaped ? 0.0 : insH);
    const double D = a->contentSize.cx, E = a->contentSize.cy;
    a->srcX = a->srcWindowShaped ? a->insets.left * D / ww : 0.0;
    a->srcY = a->srcWindowShaped ? a->insets.top * E / wh : 0.0;
    a->srcW = a->srcWindowShaped ? fw * D / ww : D;
    a->srcH = a->srcWindowShaped ? fh * E / wh : E;
    return;
  }
  const double sx = windowShaped ? src.cx / ww : src.cx / fw;
  const double sy = windowShaped ? src.cy / wh : src.cy / fh;
  a->srcX = a->insets.left * sx;
  a->srcY = a->insets.top * sy;
  a->srcW = fw * sx;
  a->srcH = fh * sy;
  const SIZE whole = {(LONG)std::lround(ww * sx), (LONG)std::lround(wh * sy)};
  if (whole.cx != a->contentSize.cx || whole.cy != a->contentSize.cy) {
    if (SetLayerThumb(a->ov->host, a->ov->contentLayer, a->target, {0, 0, whole.cx, whole.cy})) {
      a->contentSize = whole;
      a->ov->thumbDirty = true;
    } else {
      Wh_Log(L"%s: no content, composition thumbnail failed", KindName(a->kind));
      ReleaseContent(a);
    }
  }
}

static bool ReadFrame(Slot* a, bool force, bool computeRadius = true) {
  RECT wr;
  if (!GetWindowRect(a->target, &wr) || wr.right <= wr.left || wr.bottom <= wr.top) {
    return false;
  }
  const SIZE size = {wr.right - wr.left, wr.bottom - wr.top};
  const bool resized = size.cx != a->winSize.cx || size.cy != a->winSize.cy;
  if (force || resized) {
    RECT fr;
    if (FAILED(DwmGetWindowAttribute(a->target, DWMWA_EXTENDED_FRAME_BOUNDS, &fr,
                                     sizeof(fr))) ||
        fr.right <= fr.left || fr.bottom <= fr.top) {
      fr = wr;
    }
    a->insets = {fr.left - wr.left, fr.top - wr.top, wr.right - fr.right,
                 wr.bottom - fr.bottom};
    a->winSize = size;
  }
  a->frame = {wr.left + a->insets.left, wr.top + a->insets.top,
              wr.right - a->insets.right, wr.bottom - a->insets.bottom};
  if (resized || force) {
    if (computeRadius) a->rWin = WindowRadius(a);
    if (a->contentLive) UpdateSourceScale(a);
  } else if (a->contentLive && a->measureFailed) {
    UpdateSourceScale(a);
  }
  return a->frame.right > a->frame.left && a->frame.bottom > a->frame.top;
}

// ---------------------------------------------------------------------------
// Applying a frame (only commits changed DComp properties)
// ---------------------------------------------------------------------------

static void ApplyLook(Slot* a, const Look& k) {
  a->cur = k;
  Overlay* o = a->ov;
  const double L = k.l - a->hostOrg.x;
  const double T = k.t - a->hostOrg.y;
  const double R = k.r - a->hostOrg.x > L + 2.0 ? k.r - a->hostOrg.x : L + 2.0;
  const double B = k.b - a->hostOrg.y > T + 2.0 ? k.b - a->hostOrg.y : T + 2.0;
  const double w = R - L;
  const double h = B - T;
  const double half = (w < h ? w : h) / 2.0;
  const float fL = (float)L;
  const float fT = (float)T;
  const float fR = (float)R;
  const float fB = (float)B;
  const float rr = (float)(k.radius < 0.0 ? 0.0 : (k.radius > half ? half : k.radius));

  bool dirty = false;
  IDCompositionRectangleClip* c = o->clip;
  if (!o->clipValid || fL != o->clipL) { c->SetLeft(fL); o->clipL = fL; dirty = true; }
  if (!o->clipValid || fT != o->clipT) { c->SetTop(fT); o->clipT = fT; dirty = true; }
  if (!o->clipValid || fR != o->clipR) { c->SetRight(fR); o->clipR = fR; dirty = true; }
  if (!o->clipValid || fB != o->clipB) { c->SetBottom(fB); o->clipB = fB; dirty = true; }
  if (!o->clipValid || rr != o->clipRR) {
    c->SetTopLeftRadiusX(rr);
    c->SetTopLeftRadiusY(rr);
    c->SetTopRightRadiusX(rr);
    c->SetTopRightRadiusY(rr);
    c->SetBottomLeftRadiusX(rr);
    c->SetBottomLeftRadiusY(rr);
    c->SetBottomRightRadiusX(rr);
    c->SetBottomRightRadiusY(rr);
    o->clipRR = rr;
    dirty = true;
  }
  o->clipValid = true;

  if (a->contentLive) {
    const double kx = w / a->srcW;
    const double ky = h / a->srcH;
    float sx, sy, dx, dy;
    if (a->kind == kMove) {
      sx = (float)kx;
      sy = (float)ky;
      dx = (float)(L - a->srcX * kx);
      dy = (float)(T - a->srcY * ky);
    } else {
      const double kk = kx > ky ? kx : ky;
      const double cx0 = a->srcX + (a->srcW - w / kk) / 2.0;
      const double cy0 = a->srcY + (a->srcH - h / kk) / 2.0;
      sx = sy = (float)kk;
      dx = (float)(L - cx0 * kk);
      dy = (float)(T - cy0 * kk);
    }
    if (!o->txValid || sx != o->txSx || sy != o->txSy || dx != o->txDx || dy != o->txDy) {
      SetLayerTransform(o->contentLayer, sx, sy, dx, dy);
      o->txSx = sx;
      o->txSy = sy;
      o->txDx = dx;
      o->txDy = dy;
      o->txValid = true;
      dirty = true;
    }
  }
  if (SetBlobAlpha(o, (int)std::lround(255.0 * Clamp01(k.alpha)))) dirty = true;
  if (o->thumbDirty) {
    dirty = true;
    o->thumbDirty = false;
  }
  if (dirty && g_dcomp) g_dcomp->Commit();
}

// ---------------------------------------------------------------------------
// Motion
// ---------------------------------------------------------------------------

static RECT ScaleRect(const RECT& r, double s) {
  const double cx = (r.left + r.right) / 2.0;
  const double cy = (r.top + r.bottom) / 2.0;
  const double hw = (r.right - r.left) * s / 2.0;
  const double hh = (r.bottom - r.top) * s / 2.0;
  return {(LONG)std::lround(cx - hw), (LONG)std::lround(cy - hh), (LONG)std::lround(cx + hw),
          (LONG)std::lround(cy + hh)};
}

static Look LookAt(const RECT& r, double radius, double alpha) {
  return {(double)r.left, (double)r.top, (double)r.right, (double)r.bottom, radius, alpha};
}

static const RECT& MotionTarget(Slot* a) {
  return HoldsCloak(a->kind) ? a->frame : a->closeTarget;
}

static bool ViaTaskbar(Slot* a) {
  return a->s.viaTaskbar && (a->kind == kMinimize || a->kind == kRestore);
}

static Look FreshStart(Slot* a) {
  if (!IsOpenKind(a->kind)) return LookAt(a->frame, a->rWin, 1.0);
  if (ViaTaskbar(a)) return LookAt(TaskbarRect(a), 0.0, 0.0);
  return LookAt(ScaleRect(a->frame, a->m.scale), a->rWin, 0.0);
}

static void StartMotion(Slot* a, const Look& from) {
  a->from = from;
  const RECT& to = MotionTarget(a);
  a->clockMs = 0.0;
  a->springP = a->springV = 0.0;
  a->springDone = false;
  const double travel = std::fmax(std::fmax(std::fabs(a->from.l - to.left), std::fabs(a->from.t - to.top)),
                                  std::fmax(std::fabs(a->from.r - to.right), std::fabs(a->from.b - to.bottom)));
  a->springPx = travel > 1.0 ? travel : 1.0;
}

static void BeginMotion(Slot* a) {
  if (!a->adopted) {
    StartMotion(a, FreshStart(a));
    return;
  }
  StartMotion(a, a->from);
  const RECT& to = MotionTarget(a);
  const double dw = (to.right - to.left) - (a->from.r - a->from.l);
  if (std::fabs(dw) >= 1.0) a->springV = a->adoptVelPx / dw;
}

static void AdvanceMotion(Slot* a, double dtMs) {
  const double dt = dtMs * a->speed;
  a->clockMs += dt;
  if (!IsSpring(a->m.curve) || a->springDone) return;
  AdvanceSpring(a->m.curve, &a->springP, &a->springV, dt / 1000.0);
  if (std::fabs(1.0 - a->springP) * a->springPx <= 0.25 &&
      std::fabs(a->springV) * a->springPx <= 15.0) {
    a->springP = 1.0;
    a->springV = 0.0;
    a->springDone = true;
  }
}

static double MotionProgress(Slot* a) {
  if (IsSpring(a->m.curve)) return a->springP;
  return a->m.ms > 0 ? Ease(a->m.curve, a->clockMs / a->m.ms) : 1.0;
}

static bool MotionDone(Slot* a) {
  const bool moved = IsSpring(a->m.curve) ? a->springDone : a->clockMs >= a->m.ms;
  return moved && (a->m.fadeMs <= 0 || a->clockMs >= a->m.fadeMs);
}

static Look MotionLook(Slot* a, double radius, double alphaTo) {
  const RECT& to = MotionTarget(a);
  const double p = MotionProgress(a);
  const double f = a->m.fadeMs > 0 ? Ease(kAlmostLinear, a->clockMs / a->m.fadeMs) : Clamp01(p);
  return {Lerp(a->from.l, to.left, p),  Lerp(a->from.t, to.top, p),
          Lerp(a->from.r, to.right, p), Lerp(a->from.b, to.bottom, p),
          Lerp(a->from.radius, radius, p), Lerp(a->from.alpha, alphaTo, f)};
}

static double ProgressRate(Slot* a) {
  if (IsSpring(a->m.curve)) return a->springV * a->speed;
  if (a->m.ms <= 0 || a->clockMs >= a->m.ms) return 0.0;
  const double x = a->clockMs / a->m.ms;
  const double h = 0.001;
  return (Ease(a->m.curve, x + h) - Ease(a->m.curve, x)) / h * 1000.0 / a->m.ms * a->speed;
}

static double WidthVelocity(Slot* a) {
  if (a->phase != kAnimate) return 0.0;
  const RECT& to = MotionTarget(a);
  return ProgressRate(a) * ((to.right - to.left) - (a->from.r - a->from.l));
}

static void Retarget(Slot* a, const RECT& oldTo) {
  const double rate = ProgressRate(a);
  const double oldD[4] = {oldTo.left - a->from.l, oldTo.top - a->from.t, oldTo.right - a->from.r,
                          oldTo.bottom - a->from.b};
  StartMotion(a, a->cur);
  a->readyQpc = 0;
  EnterCriticalSection(&g_cloakLock);
  if (a->key.load(std::memory_order_acquire)) MarkAnimationCloak(a->target);
  LeaveCriticalSection(&g_cloakLock);
  const RECT& to = a->frame;
  const double d[4] = {to.left - a->from.l, to.top - a->from.t, to.right - a->from.r,
                       to.bottom - a->from.b};
  int e = 0;
  for (int i = 1; i < 4; i++) {
    if (std::fabs(d[i]) > std::fabs(d[e])) e = i;
  }
  if (IsSpring(a->m.curve) && std::fabs(d[e]) >= 1.0) a->springV = rate * oldD[e] / d[e];
}

static bool IsReady(Slot* a, long long now) {
  if (a->kind == kRestore) return true;
  const double elapsed = QpcToMs(now - a->requestQpc);
  if (elapsed >= a->s.maxWaitMs) return true;
  if (a->appCloak.load() == 1) return false;
  if (a->appUncloaked.load()) return true;
  RECT ur;
  if (GetUpdateRect(a->target, &ur, FALSE)) return false;
  if (a->paintDone.load()) return true;
  const long long lp = a->lastPaint.load();
  if (lp) return QpcToMs(now - lp) >= 50.0;
  return a->shownQpc && QpcToMs(now - a->shownQpc) >= 40.0;
}

static bool CoverClosing(Slot* a) {
  int expected = kGateWaiting;
  if (!a->gate.compare_exchange_strong(expected, kGateCovered)) return false;
  if (SetCloak(a->target, true)) {
    a->cloakedByUs.store(true);
    if (a->transparent.load()) MakeOpaque(a->target);
  }
  a->phase = kAnimate;
  if (a->kind == kMinimize) a->key.store(nullptr, std::memory_order_release);
  SetEvent(a->gateEvent);
  return true;
}

static void LetGo(Slot* a) {
  if (HoldsCloak(a->kind)) {
    HandBack(a);
    return;
  }
  int expected = kGateWaiting;
  a->gate.compare_exchange_strong(expected, kGateFailed);
  SetEvent(a->gateEvent);
}

static void SettleContentRelease(Slot* a) {
  if (a->contentLive || !a->showingContent.load()) return;
  if (g_dcomp) g_dcomp->WaitForCommitCompletion();
  a->showingContent.store(false);
  SetEvent(a->contentEvent);
}

static void ReleaseContent(Slot* a) {
  if (a->ov && a->contentLive) {
    ClearLayerThumb(a->ov->contentLayer);
    a->ov->thumbDirty = false;
    if (g_dcomp) g_dcomp->Commit();
  }
  a->contentLive = false;
  a->contentSize = {};
}

// ---------------------------------------------------------------------------
// Slot lifecycle on the animation thread
// ---------------------------------------------------------------------------

static void FinishSlot(Slot* a) {
  if (HoldsCloak(a->kind)) LetGo(a);
  ReleaseContent(a);
  SettleContentRelease(a);
  ReleaseOverlay(a->ov);
  a->ov = nullptr;
  if (!HoldsCloak(a->kind)) LetGo(a);
  if (a->transparent.load()) EndTransparency(a->target);
  if (a->startQpc) {
    Wh_Log(L"%s done: %d frames, max step %.2f ms, total %.0f ms", KindName(a->kind),
           a->frames, a->maxStepMs, QpcToMs(QpcNow() - a->requestQpc));
  }
  a->key.store(nullptr, std::memory_order_release);
  a->state.store(kClaimed, std::memory_order_release);
  UnrefSlot(a);
}

static Slot* FindDonor(Slot* a) {
  if (a->kind == kMove) return nullptr;
  for (Slot& b : g_slots) {
    if (&b == a || b.state.load(std::memory_order_acquire) != kActive || b.target != a->target || !b.ov) continue;
    if (IsOpenKind(a->kind) ? !HoldsCloak(b.kind) : TakenOver(&b)) return &b;
  }
  return nullptr;
}

static void Adopt(Slot* a, Slot* donor) {
  a->ov = donor->ov;
  donor->ov = nullptr;
  a->hostOrg = donor->hostOrg;
  if (donor->contentLive) {
    donor->contentLive = false;
    a->contentLive = true;
    a->contentSize = donor->contentSize;
    a->showingContent.store(donor->showingContent.exchange(false));
  }
  a->from = donor->cur;
  a->cur = donor->cur;
  a->adoptVelPx = WidthVelocity(donor);
  a->adopted = true;
  Wh_Log(L"%s continues the %s animation", KindName(a->kind), KindName(donor->kind));
  FinishSlot(donor);
}

static bool StartSlot(Slot* a) {
  HWND h = a->target;
  const bool opening = IsOpenKind(a->kind);
  a->phase = opening ? kWaitShown : (a->kind == kMove ? kAnimate : kCover);
  a->m = opening ? a->s.in : (a->kind == kMove ? a->s.move : a->s.out);
  a->startQpc = QpcNow();
  if (!IsWindow(h)) return false;
  if (!ReadFrame(a, true, false)) return false;

  MONITORINFO mi = {sizeof(mi), {}, {}, 0};
  if (!GetMonitorInfoW(MonitorFromRect(&a->frame, MONITOR_DEFAULTTONEAREST), &mi)) {
    return false;
  }

  if (Slot* donor = FindDonor(a)) Adopt(a, donor);

  AnswerSentMessages();
  if (!a->ov) {
    a->ov = AcquireOverlay();
    if (!a->ov) return false;
    RECT hostRect;
    UnionRect(&hostRect, &mi.rcMonitor, &a->frame);
    if (!EqualRect(&hostRect, &a->ov->hostRect)) {
      SetWindowPos(a->ov->host, nullptr, hostRect.left, hostRect.top,
                   hostRect.right - hostRect.left, hostRect.bottom - hostRect.top,
                   SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOREDRAW);
      a->ov->hostRect = hostRect;
    }
    a->hostOrg = {hostRect.left, hostRect.top};
  }
  const UINT dpi = GetDpiForWindow(a->ov->host);
  a->scale = dpi ? dpi / 96.0 : 1.0;
  a->rWin = WindowRadius(a);
  a->closeTarget = ViaTaskbar(a) && !opening ? TaskbarRect(a) : ScaleRect(a->frame, a->m.scale);
  a->closeRadius = ViaTaskbar(a) ? 0.0 : a->rWin;

  AnswerSentMessages();
  a->contentLive = true;
  UpdateSourceScale(a);
  if (!a->contentLive) return false;
  a->showingContent.store(true);

  a->lastStepQpc = QpcNow();
  BeginMotion(a);
  if (!a->adopted) {
    ApplyLook(a, a->from);
  } else if (!opening) {
    if (!CoverClosing(a)) return false;
  }
  AnswerSentMessages();
  if (a->kind == kMove) {
    HWND above = GetWindow(h, GW_HWNDPREV);
    if (above == a->ov->host) above = GetWindow(above, GW_HWNDPREV);
    const bool topmost = (GetWindowLongW(h, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
    if (!topmost) {
      SetWindowPos(a->ov->host, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    SetWindowPos(a->ov->host, above ? above : HWND_TOP, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
  } else {
    SetWindowPos(a->ov->host, HWND_TOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
  }
  wchar_t cls[64] = L"";
  GetClassNameW(h, cls, 64);
  Wh_Log(L"%s start: setup %.2f ms, %ldx%ld, radius %.1f, dpi %u, class %s", KindName(a->kind),
         QpcToMs(QpcNow() - a->startQpc), a->frame.right - a->frame.left,
         a->frame.bottom - a->frame.top, a->rWin, dpi, cls);
  return true;
}

static int Reveal(Slot* a) {
  if (!HandBack(a)) return kStepHolding;
  a->phase = kHandoff;
  return kStepAnimating;
}

static int StepOpen(Slot* a, long long now, double dtMs) {
  HWND h = a->target;
  const bool shown = IsWindowVisible(h) && !IsIconic(h);
  const bool wasAnimating = a->phase == kAnimate;

  if (a->phase == kWaitShown) {
    if (!shown) {
      if (QpcToMs(now - a->startQpc) > 1000) return kStepDone;
      return kStepWaiting;
    }
    a->shownQpc = now;
    ReadFrame(a, true);
    a->phase = a->kind == kOpen && !a->adopted ? kWaitReady : kAnimate;
    BeginMotion(a);
  }

  if (!shown) {
    if (IsIconic(h)) return kStepDone;
    if (!a->hiddenSince) a->hiddenSince = now;
    if (QpcToMs(now - a->hiddenSince) > 1000) return kStepDone;
    return kStepHolding;
  }
  a->hiddenSince = 0;
  ReadFrame(a, false);
  if (!a->contentLive) return Reveal(a);
  if (!a->readyQpc && IsReady(a, now)) a->readyQpc = now;

  if (a->phase == kWaitReady) {
    if (!a->readyQpc) return kStepHolding;
    const double total = a->m.ms > a->m.fadeMs ? a->m.ms : a->m.fadeMs;
    const double left = total - QpcToMs(now - a->shownQpc);
    a->speed = left > total * 0.01 ? total / left : 1e6;
    a->phase = kAnimate;
    BeginMotion(a);
  } else if (wasAnimating) {
    AdvanceMotion(a, dtMs);
  }

  ApplyLook(a, MotionLook(a, a->rWin, 1.0));
  if (!MotionDone(a)) return kStepAnimating;
  if (!a->readyQpc) return kStepHolding;
  Wh_Log(L"%s reveal: shown at %.0f ms, ready at %.0f ms, revealed at %.0f ms",
         KindName(a->kind), QpcToMs(a->shownQpc - a->requestQpc),
         QpcToMs(a->readyQpc - a->requestQpc), QpcToMs(now - a->requestQpc));
  return Reveal(a);
}

static int StepClose(Slot* a, double dtMs) {
  if (a->contentLive && (a->dropContent.load() || !IsWindow(a->target))) {
    Wh_Log(L"%s: content dropped (%s)", KindName(a->kind), a->dropContent.load() ? L"asked" : L"window gone");
    ReleaseContent(a);
  }
  if (!a->contentLive) return a->showingContent.load() ? kStepAnimating : kStepDone;
  const bool wasAnimating = a->phase == kAnimate;
  if (a->phase == kCover) {
    if (++a->coverFrames < 2) return kStepAnimating;
    if (!CoverClosing(a)) return kStepDone;
  }
  if (wasAnimating) AdvanceMotion(a, dtMs);
  const Look k = MotionLook(a, a->closeRadius, 0.0);
  ApplyLook(a, k);
  if (k.alpha <= 0.0 || MotionDone(a)) {
    ReleaseContent(a);
    a->key.store(nullptr, std::memory_order_release);
  }
  return kStepAnimating;
}

static int StepMove(Slot* a, long long now, double dtMs) {
  if (!IsWindowVisible(a->target) || IsIconic(a->target)) return kStepDone;
  const RECT before = a->frame;
  const SIZE prevSize = a->winSize;
  ReadFrame(a, false);
  const bool resized = prevSize.cx != a->winSize.cx || prevSize.cy != a->winSize.cy;
  if (!EqualRect(&before, &a->frame)) {
    Retarget(a, before);
    a->moved = true;
  } else {
    AdvanceMotion(a, dtMs);
  }
  // Only poll DWM thumbnail source size while waiting for a resized app to draw its new size.
  const bool needsDrawCheck = a->moved && !resized &&
      (std::fabs(a->drawnW - a->winSize.cx) > 2.0 || std::fabs(a->drawnH - a->winSize.cy) > 2.0);
  if (needsDrawCheck) UpdateSourceScale(a);
  if (!a->contentLive) return Reveal(a);
  ApplyLook(a, MotionLook(a, a->rWin, 1.0));
  if (!a->moved) return QpcToMs(now - a->startQpc) > 250 ? Reveal(a) : kStepAnimating;
  if (!MotionDone(a)) return kStepAnimating;
  if (!a->readyQpc) a->readyQpc = now;
  const bool drawn = std::fabs(a->drawnW - a->winSize.cx) <= 2.0 &&
                     std::fabs(a->drawnH - a->winSize.cy) <= 2.0;
  if (!drawn && QpcToMs(now - a->readyQpc) < 500) return kStepHolding;
  return Reveal(a);
}

static int StepSlot(Slot* a, long long now) {
  SettleContentRelease(a);
  const double dtMs = QpcToMs(now - a->lastStepQpc);
  a->lastStepQpc = now;
  if (!HoldsCloak(a->kind)) return StepClose(a, dtMs);

  if (a->dropContent.load() || !IsWindow(a->target)) return kStepDone;
  if (a->phase == kHandoff) {
    if (++a->handoffFrames >= 2 || !ReadFrame(a, false)) return kStepDone;
    ApplyLook(a, LookAt(a->frame, a->rWin, 1.0));
    return kStepAnimating;
  }
  if (TakenOver(a)) {
    if (!a->takenOverQpc) a->takenOverQpc = now;
    return QpcToMs(now - a->takenOverQpc) > 250 ? kStepDone : kStepHolding;
  }
  return a->kind == kMove ? StepMove(a, now, dtMs) : StepOpen(a, now, dtMs);
}

static void PumpMessages() {
  MSG msg;
  for (int i = 0; i < 32 && PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE); i++) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
}

static void AnswerSentMessages() {
  MSG msg;
  PeekMessageW(&msg, nullptr, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE);
}

// ---------------------------------------------------------------------------
// Frame pacing (lazy Vsync thread, auto-stopped when idle)
// ---------------------------------------------------------------------------

static HANDLE g_vsyncThread = nullptr;
static HANDLE g_vsyncRun = nullptr;
static HANDLE g_frameEvent = nullptr;
static std::atomic<bool> g_vsyncStop{false};

static std::atomic<long long> g_lastComposeQpc{0};
static std::atomic<long long> g_refreshQpc{0};

static void RefreshPeriod() {
  DWM_TIMING_INFO ti = {};
  ti.cbSize = sizeof(ti);
  if (SUCCEEDED(DwmGetCompositionTimingInfo(nullptr, &ti)) && ti.qpcRefreshPeriod) {
    g_refreshQpc.store((long long)ti.qpcRefreshPeriod, std::memory_order_relaxed);
  }
}

static DWORD WINAPI VsyncThreadProc(void*) {
  long long lastPeriodCheck = 0;
  while (!g_unloading.load(std::memory_order_acquire) &&
         !g_vsyncStop.load(std::memory_order_acquire)) {
    WaitForSingleObject(g_vsyncRun, INFINITE);
    if (g_unloading.load(std::memory_order_acquire) ||
        g_vsyncStop.load(std::memory_order_acquire)) {
      break;
    }
    if (FAILED(DwmFlush())) Sleep(8);
    const long long now = QpcNow();
    g_lastComposeQpc.store(now, std::memory_order_relaxed);
    if (QpcToMs(now - lastPeriodCheck) > 1000) {
      RefreshPeriod();
      lastPeriodCheck = now;
    }
    SetEvent(g_frameEvent);
  }
  return 0;
}

static long long PresentTime() {
  const long long now = QpcNow();
  const long long last = g_lastComposeQpc.load(std::memory_order_relaxed);
  const long long period = g_refreshQpc.load(std::memory_order_relaxed);
  if (!last || period <= 0 || now - last > 4 * period) return now;
  return last + ((now - last) / period + 1) * period;
}

static void CloseHandleAndClear(HANDLE& h) {
  if (h) CloseHandle(h);
  h = nullptr;
}

static bool EnsureVsyncThread() {
  if (g_vsyncThread) return true;
  if (!g_vsyncRun) g_vsyncRun = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  if (!g_frameEvent) g_frameEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
  if (!g_vsyncRun || !g_frameEvent) return false;
  g_vsyncStop.store(false, std::memory_order_release);
  g_vsyncThread = CreateThread(nullptr, 128 * 1024, VsyncThreadProc, nullptr,
                               STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
  return g_vsyncThread != nullptr;
}

static void StopVsyncThread() {
  if (!g_vsyncThread) return;
  g_vsyncStop.store(true, std::memory_order_release);
  SetEvent(g_vsyncRun);
  WaitForSingleObject(g_vsyncThread, INFINITE);
  CloseHandleAndClear(g_vsyncThread);
  ResetEvent(g_vsyncRun);
  ResetEvent(g_frameEvent);
  g_vsyncStop.store(false, std::memory_order_release);
}

static bool ShowSettled(Slot* a, long long now) {
  if (!IsWindowVisible(a->target) || IsIconic(a->target)) return false;
  if (!a->cloakedByUs.load() && a->appCloak.load() == -1 && !a->transparent.load()) return false;
  if (!a->visibleSince) a->visibleSince = now;
  return QpcToMs(now - a->visibleSince) >= 16.0;
}

static const UINT kMoveRequestMsg = WM_APP + 1;
static const UINT kOpenRequestMsg = WM_APP + 3;
enum MoveAnswer { kMoveUncovered, kMoveCovered, kMovePreparing };
static bool g_inSlotWork = false;
static void CoverForMove(HWND animator, HWND h);
static bool IsCovered(HWND h);
static void AnimateStoreOpen(HWND h);

static LRESULT CALLBACK AnimatorWndProc(HWND w, UINT msg, WPARAM wParam, LPARAM lParam) {
  if (msg == kMoveRequestMsg || msg == AnimationProtocol::kPrepareMoveMsg) {
    if (g_inSlotWork) return kMovePreparing;
    g_inSlotWork = true;
    CoverForMove(w, (HWND)wParam);
    g_inSlotWork = false;
    return IsCovered((HWND)wParam) ? kMoveCovered : kMoveUncovered;
  }
  if (msg == kOpenRequestMsg) {
    AnimateStoreOpen((HWND)wParam);
    return IsCovered((HWND)wParam) ? kMoveCovered : kMoveUncovered;
  }
  return DefWindowProcW(w, msg, wParam, lParam);
}

static HWND FindAnimator(DWORD pid) {
  HWND w = nullptr;
  while ((w = FindWindowExW(HWND_MESSAGE, w, AnimationProtocol::kAnimatorClass, nullptr))) {
    DWORD owner = 0;
    if (GetWindowThreadProcessId(w, &owner) && owner == pid) break;
  }
  return w;
}

static void RegisterWindowClass(PCWSTR name, WNDPROC proc) {
  WNDCLASSEXW wc = {sizeof(wc)};
  wc.lpfnWndProc = proc;
  wc.hInstance = g_module;
  wc.lpszClassName = name;
  RegisterClassExW(&wc);
}

static DWORD WINAPI AnimThreadProc(void*) {
  t_bypass = true;
  ImmDisableIME(GetCurrentThreadId());
  SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  RegisterWindowClass(kOverlayClass, OverlayWndProc);
  RegisterWindowClass(AnimationProtocol::kAnimatorClass, AnimatorWndProc);
  const HWND animator = CreateWindowExW(0, AnimationProtocol::kAnimatorClass, L"", 0, 0, 0, 0, 0, HWND_MESSAGE,
                                        nullptr, g_module, nullptr);

  bool pacing = false;
  long long lastActivityQpc = 0;
  while (!g_unloading.load(std::memory_order_acquire)) {
    bool animating = false;
    bool holding = false;
    bool waiting = false;
    DWORD waitMs = 8;
    const long long frameTime = PresentTime();
    const long long nowQpc = QpcNow();
    g_inSlotWork = true;
    for (Slot& a : g_slots) {
      int st = a.state.load(std::memory_order_acquire);
      if (const long long since = a.leaving.load(std::memory_order_acquire)) {
        holding = true;
        if (!IsWindow(a.target) || QpcToMs(nowQpc - since) > 1000) FinishLeaving(&a);
      }
      if (st == kShowing) {
        if (!a.key.load(std::memory_order_acquire) ||
            (!a.visibleSince && QpcToMs(nowQpc - a.requestQpc) > 1000)) {
          FinishSlot(&a);
          continue;
        }
        waiting = true;
        if (!ShowSettled(&a, nowQpc)) {
          if (a.visibleSince) {
            const double rem = 16.0 - QpcToMs(nowQpc - a.visibleSince);
            const DWORD rMs = rem > 1.0 ? (DWORD)std::ceil(rem) : 1;
            if (rMs < waitMs) waitMs = rMs;
          } else if (4 < waitMs) {
            waitMs = 4;
          }
          continue;
        }
        a.state.store(st = kPending, std::memory_order_release);
      }
      if (st == kPending) {
        a.state.store(kActive, std::memory_order_release);
        if (!StartSlot(&a)) {
          FinishSlot(&a);
          continue;
        }
        st = kActive;
      }
      if (st != kActive) continue;
      const long long t0 = QpcNow();
      const int r = StepSlot(&a, frameTime);
      const double cost = QpcToMs(QpcNow() - t0);
      if (cost > a.maxStepMs) a.maxStepMs = cost;
      a.frames++;
      if (r == kStepDone) {
        FinishSlot(&a);
      } else if (r == kStepAnimating) {
        animating = true;
      } else if (r == kStepWaiting) {
        waiting = true;
        if (4 < waitMs) waitMs = 4;
      } else {
        holding = true;
      }
    }
    g_inSlotWork = false;
    PumpMessages();

    const bool hasActiveSlots = g_activeSlots.load(std::memory_order_acquire) > 0;
    if (animating || holding || waiting || hasActiveSlots) {
      lastActivityQpc = QpcNow();
    }

    if (animating && EnsureVsyncThread()) {
      if (!pacing) {
        SetEvent(g_vsyncRun);
        pacing = true;
      }
      HANDLE handles[2] = {g_frameEvent, g_wakeEvent.load(std::memory_order_acquire)};
      for (;;) {
        const DWORD r = MsgWaitForMultipleObjects(2, handles, FALSE, 50, QS_ALLINPUT);
        if (r != WAIT_OBJECT_0 + 2 || g_unloading.load(std::memory_order_acquire)) break;
        PumpMessages();
      }
      continue;
    }
    if (pacing) {
      ResetEvent(g_vsyncRun);
      pacing = false;
    }
    if (animating) {
      if (FAILED(DwmFlush())) Sleep(8);
      continue;
    }

    // A message dispatched in PumpMessages() (e.g. CoverForMove) may have just created a slot.
    if (!waiting && !holding && hasActiveSlots) continue;

    DWORD sleepMs = INFINITE;
    if (waiting) {
      sleepMs = waitMs;
    } else if (holding) {
      sleepMs = 16;
    } else if (!HasBusyOverlay()) {
      // Reclaim vsync thread & extra overlays after 5s idle; release all overlays & DComp after 30s idle.
      const bool hasShortIdleRes = g_vsyncThread != nullptr || HasExtraOverlays();
      const bool hasAnyRes = hasShortIdleRes || HasAnyOverlay() || g_dcomp != nullptr;
      if (hasAnyRes) {
        const long long now = QpcNow();
        if (!lastActivityQpc) lastActivityQpc = now;
        const double idleMs = QpcToMs(now - lastActivityQpc);
        if (idleMs >= 30000.0) {
          StopVsyncThread();
          DestroyOverlays();
          lastActivityQpc = 0;
          sleepMs = INFINITE;
        } else if (idleMs >= 5000.0 && hasShortIdleRes) {
          StopVsyncThread();
          TrimExtraOverlays();
          const double rem = 30000.0 - idleMs;
          sleepMs = rem > 50.0 ? (DWORD)rem : 50;
        } else {
          const double target = hasShortIdleRes ? 5000.0 : 30000.0;
          const double rem = target - idleMs;
          sleepMs = rem > 50.0 ? (DWORD)rem : 50;
        }
      }
    }

    HANDLE wake = g_wakeEvent.load(std::memory_order_acquire);
    MsgWaitForMultipleObjects(1, &wake, FALSE, sleepMs, QS_ALLINPUT);
  }

  for (Slot& a : g_slots) {
    const int st = a.state.load(std::memory_order_acquire);
    if (st == kShowing || st == kPending || st == kActive) FinishSlot(&a);
  }
  if (animator) DestroyWindow(animator);
  StopVsyncThread();
  DestroyOverlays();
  UnregisterClassW(AnimationProtocol::kAnimatorClass, g_module);
  UnregisterClassW(kOverlayClass, g_module);
  CloseHandleAndClear(g_vsyncRun);
  CloseHandleAndClear(g_frameEvent);
  return 0;
}

// ---------------------------------------------------------------------------
// Settings loading
// ---------------------------------------------------------------------------

static int CurveSetting(PCWSTR name, int fallback) {
  PCWSTR value = Wh_GetStringSetting(name);
  const int index = CurveIndex(value, fallback);
  Wh_FreeStringSetting(value);
  return index;
}

static Motion CustomMotion(PCWSTR scale, PCWSTR curve, int curveFallback, PCWSTR duration,
                           PCWSTR fade) {
  Motion m;
  m.scale = ClampInt(Wh_GetIntSetting(scale), 10, 100) / 100.0;
  m.curve = CurveSetting(curve, curveFallback);
  m.ms = ClampInt(Wh_GetIntSetting(duration), 0, 3000);
  m.fadeMs = ClampInt(Wh_GetIntSetting(fade), 0, 3000);
  return m;
}

static void LoadSettings() {
  Settings s;
  s.open = Wh_GetIntSetting(L"openAnimation") != 0;
  s.close = Wh_GetIntSetting(L"closeAnimation") != 0;
  s.minimizeRestore = Wh_GetIntSetting(L"minimizeRestore") != 0;
  PCWSTR minimizeStyle = Wh_GetStringSetting(L"minimizeStyle");
  s.viaTaskbar = wcscmp(minimizeStyle, L"taskbar") == 0;
  Wh_FreeStringSetting(minimizeStyle);
  s.moves = Wh_GetIntSetting(L"windowMoves") != 0;
  s.hideAsClose = Wh_GetIntSetting(L"hideAsClose") != 0;
  s.dialogs = Wh_GetIntSetting(L"animateDialogs") != 0;
  s.maxWaitMs = ClampInt(Wh_GetIntSetting(L"maxWait"), 0, 8000);
  s.cornerRadius = ClampInt(Wh_GetIntSetting(L"cornerRadius"), 0, 64);
  PCWSTR preset = Wh_GetStringSetting(L"preset");
  if (wcscmp(preset, L"niri") == 0) {
    s.in = {0.5, kEaseOutExpo, 150, 0};
    s.out = {0.8, kEaseOutQuad, 150, 0};
    s.move = {1.0, kNiriSpring, 0, 0};
  } else if (wcscmp(preset, L"custom") == 0) {
    s.in = CustomMotion(L"custom.openScale", L"custom.openCurve", kSpring, L"custom.openDuration",
                        L"custom.fadeInDuration");
    s.out = CustomMotion(L"custom.closeScale", L"custom.closeCurve", kLinear,
                         L"custom.closeDuration", L"custom.fadeOutDuration");
    s.move = {1.0, CurveSetting(L"custom.moveCurve", kSpring),
              ClampInt(Wh_GetIntSetting(L"custom.moveDuration"), 0, 3000), 0};
  } else {
    s.in = {0.87, kSpring, 0, 173};
    s.out = {0.87, kLinear, 149, 146};
    s.move = {1.0, kSpring, 0, 0};
  }
  Wh_FreeStringSetting(preset);
  for (Motion* m : {&s.in, &s.out, &s.move}) {
    if (IsSpring(m->curve)) m->ms = SpringSettleMs(m->curve);
  }

  AcquireSRWLockExclusive(&g_settingsLock);
  g_settings = s;
  ReleaseSRWLockExclusive(&g_settingsLock);
  g_animCheckTick.store(0, std::memory_order_relaxed);
  g_movesEnabled.store(s.moves, std::memory_order_relaxed);
  g_anyEnabled.store(s.open || s.close || s.moves, std::memory_order_relaxed);
}

// ---------------------------------------------------------------------------
// Which windows animate
// ---------------------------------------------------------------------------

static const wchar_t* const kExcludedClasses[] = {
    L"Windows.UI.Core.CoreWindow",
    L"Microsoft.UI.Content.PopupWindowSiteBridge",
    L"XamlExplorerHostIslandWindow",
    L"Windows.UI.Composition.DesktopWindowContentBridge",
    L"Shell_TrayWnd",
    L"Shell_SecondaryTrayWnd",
    L"NotifyIconOverflowWindow",
    L"Progman",
    L"WorkerW",
    L"TaskListThumbnailWnd",
    L"MultitaskingViewFrame",
    L"ForegroundStaging",
    L"#32768",
    L"Ghost",
    L"MsoSplash",
    L"CEF-OSC-WIDGET",
    kOverlayClass,
};

static bool HasAppFrame(LONG style) {
  return (style & WS_CAPTION) == WS_CAPTION ||
         ((style & WS_THICKFRAME) && (style & (WS_MINIMIZEBOX | WS_MAXIMIZEBOX)));
}

static bool IsExcludedClass(HWND h) {
  wchar_t cls[96] = L"";
  if (!GetClassNameW(h, cls, 96)) return true;
  for (const wchar_t* c : kExcludedClasses) {
    if (wcscmp(cls, c) == 0) return true;
  }
  return false;
}

static bool IsWatchCandidate(HWND h) {
  const LONG style = GetWindowLongW(h, GWL_STYLE);
  if ((style & WS_CHILD) || !HasAppFrame(style)) return false;
  const LONG ex = GetWindowLongW(h, GWL_EXSTYLE);
  if (ex & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) return false;
  return !IsExcludedClass(h);
}

static bool IsCandidate(HWND h, const Settings& s, DWORD cloaks) {
  if (g_overlayBlocked.load(std::memory_order_relaxed)) return false;
  DWORD pid = 0;
  if (!GetWindowThreadProcessId(h, &pid) || pid != g_pid) return false;
  const LONG style = GetWindowLongW(h, GWL_STYLE);
  if (style & WS_CHILD) return false;
  const LONG ex = GetWindowLongW(h, GWL_EXSTYLE);
  if (ex & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) return false;
  if (!HasAppFrame(style)) return false;
  if (!s.dialogs) {
    HWND owner = GetWindow(h, GW_OWNER);
    if (owner && IsWindowVisible(owner)) return false;
  }
  wchar_t cls[96] = L"";
  if (!GetClassNameW(h, cls, 96)) return false;
  if (!s.dialogs && wcscmp(cls, L"#32770") == 0) return false;
  for (const wchar_t* c : kExcludedClasses) {
    if (wcscmp(cls, c) == 0) return false;
  }
  if (!IsIconic(h)) {
    RECT r;
    if (!GetWindowRect(h, &r) || r.right - r.left < 160 || r.bottom - r.top < 100) {
      return false;
    }
  }
  return (GetCloakedFlags(h) & ~cloaks) == 0;
}

using RtlDllShutdownInProgress_t = BOOLEAN(NTAPI*)();
static RtlDllShutdownInProgress_t g_shutdownInProgress = nullptr;

// ---------------------------------------------------------------------------
// Open
// ---------------------------------------------------------------------------

static void CloakForOpen(Slot* a) {
  HWND h = a->target;
  if (GetCloakedFlags(h) & DWM_CLOAKED_APP) {
    int none = -1;
    a->appCloak.compare_exchange_strong(none, 1);
  } else if (SetCloak(h, true)) {
    a->cloakedByUs.store(true);
  } else {
    ClearAnimationCloak(h);
  }
}

static void AnimateOpen(HWND h) {
  const Settings s = GetSettings();
  const int kind = IsWindowVisible(h) ? kRestore : kOpen;
  if (!s.open || (kind == kRestore && !s.minimizeRestore)) return;
  if (FindSlot(h) || !IsCandidate(h, s, DWM_CLOAKED_APP) || !EnsureAnimThread()) return;
  Slot* a = ClaimSlot(h, kind, s);
  if (!a) return;
  MarkAnimationCloak(h);
  CloakForOpen(a);
  SetTransitionsDisabled(h, true);
  a->state.store(kShowing, std::memory_order_release);
  Wake();
}

static void AnimateStoreOpen(HWND h) {
  const Settings s = GetSettings();
  if (!s.open || g_unloading.load(std::memory_order_acquire) || !IsWindowVisible(h) || IsIconic(h)) return;
  if (FindSlot(h) || !IsCandidate(h, s, DWM_CLOAKED_SHELL)) return;
  Slot* a = ClaimSlot(h, kOpen, s);
  if (!a) return;
  if (MakeTransparent(h)) a->transparent.store(true);
  if (!a->transparent.load() || !(GetCloakedFlags(h) & DWM_CLOAKED_SHELL)) {
    FinishSlot(a);
    return;
  }
  SetTransitionsDisabled(h, true);
  a->state.store(kShowing, std::memory_order_release);
  Wake();
}

// ---------------------------------------------------------------------------
// Close
// ---------------------------------------------------------------------------

static void WaitAnsweringSent(HANDLE ev, ULONGLONG end) {
  for (;;) {
    const ULONGLONG now = GetTickCount64();
    if (now >= end) return;
    const DWORD r = MsgWaitForMultipleObjectsEx(1, &ev, (DWORD)(end - now), QS_SENDMESSAGE, 0);
    if (r != WAIT_OBJECT_0 + 1) return;
    MSG msg;
    PeekMessageW(&msg, nullptr, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE);
  }
}

static void WaitForContentGone(Slot* a, ULONGLONG deadline) {
  if (!a->showingContent.load()) return;
  WaitAnsweringSent(a->contentEvent, deadline);
  if (!a->showingContent.load()) return;
  Wh_Log(L"%s: window going away, its content dropped", KindName(a->kind));
  a->dropContent.store(true);
  Wake();
  WaitAnsweringSent(a->contentEvent, GetTickCount64() + 100);
}

static ULONGLONG HoldDeadline(const Settings& s) {
  return GetTickCount64() + 300 + FadeOutMs(s);
}

static void WaitForContentRelease(HWND h) {
  if (g_activeSlots.load(std::memory_order_acquire) == 0) return;
  if (IsWindowVisible(h) && !IsIconic(h)) return;
  for (Slot& a : g_slots) {
    if (a.state.load(std::memory_order_acquire) != kActive || a.target != h) continue;
    int r = a.refs.load();
    do {
      if (r <= 0) break;
    } while (!a.refs.compare_exchange_weak(r, r + 1));
    if (r <= 0) continue;
    if (a.state.load(std::memory_order_acquire) == kActive && a.target == h) {
      WaitForContentGone(&a, HoldsCloak(a.kind) ? 0 : HoldDeadline(a.s));
    }
    UnrefSlot(&a);
  }
}

static bool IsOwnedBy(HWND w, HWND owner) {
  while ((w = GetWindow(w, GW_OWNER))) {
    if (w == owner) return true;
  }
  return false;
}

static bool FocusAnimatingNext(HWND h) {
  if (GetForegroundWindow() != h) return false;
  HWND owner = GetWindow(h, GW_OWNER);
  if (owner && IsWindowVisible(owner)) return false;
  for (HWND next = GetWindow(h, GW_HWNDNEXT); next; next = GetWindow(next, GW_HWNDNEXT)) {
    if (!IsWindowVisible(next) || IsIconic(next) || !IsWindowEnabled(next) ||
        (GetWindowLongW(next, GWL_EXSTYLE) & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) || IsOwnedBy(next, h)) {
      continue;
    }
    const DWORD cloaked = GetCloakedFlags(next);
    if (!cloaked) return false;
    if (cloaked == DWM_CLOAKED_APP && GetPropW(next, AnimationProtocol::kCloakProperty)) {
      return SetForegroundWindow(next);
    }
  }
  return false;
}

static Slot* HoldForFade(HWND h, int kind, const Settings& s, Cloak cloak) {
  Slot* a = ClaimSlot(h, kind, s);
  bool covered = false;
  if (a && EnsureAnimThread()) {
    a->cloakedByUs.store(cloak.ours);
    a->appCloak.store(cloak.app);
    a->transparent.store(cloak.transparent);
    SetTransitionsDisabled(h, true);
    const ULONGLONG deadline = HoldDeadline(s);
    a->refs.fetch_add(1);
    PublishSlot(a);
    WaitAnsweringSent(a->gateEvent, deadline);
    int g = kGateWaiting;
    covered = !a->gate.compare_exchange_strong(g, kGateAbandoned) && g == kGateCovered;
    if (covered && kind != kMinimize) WaitForContentGone(a, deadline);
    cloak = CloakOf(a);
  }
  if (covered) return a;
  if (a) UnrefSlot(a);
  GiveBackWindow(h, cloak);
  return nullptr;
}

static Slot* AnimateAway(HWND h, int kind, const Settings& s) {
  if (g_shutdownInProgress && g_shutdownInProgress()) return nullptr;
  Cloak cloak;
  bool taken = false;
  if (Slot* opening = FindSlot(h)) {
    if (!HoldsCloak(opening->kind) || !TakeOver(opening, h, &cloak)) return nullptr;
    taken = true;
    Wake();
  }
  if (IsCandidate(h, s, taken ? DWM_CLOAKED_APP : 0)) return HoldForFade(h, kind, s, cloak);
  if (taken) GiveBackWindow(h, cloak);
  return nullptr;
}

// ---------------------------------------------------------------------------
// Move
// ---------------------------------------------------------------------------

static Slot* StartMove(HWND h, const Settings& s) {
  if (!IsWindow(h) || FindSlot(h)) return nullptr;
  if (!IsWindowVisible(h) || IsIconic(h) || IsZoomed(h) || !IsCandidate(h, s, 0)) return nullptr;
  Slot* a = ClaimSlot(h, kMove, s);
  if (!a) return nullptr;
  MarkAnimationCloak(h);
  a->state.store(kActive, std::memory_order_release);
  if (StartSlot(a)) return a;
  FinishSlot(a);
  return nullptr;
}

static void CoverForMove(HWND animator, HWND h) {
  const Settings s = GetSettings();
  if (!s.moves || g_unloading.load(std::memory_order_acquire)) return;
  Slot* started[kMaxSlots];
  int count = 0;
  const long long t0 = QpcNow();
  if (Slot* a = StartMove(h, s)) started[count++] = a;
  MSG msg;
  while (count < kMaxSlots && QpcToMs(QpcNow() - t0) < 40.0 &&
         PeekMessageW(&msg, animator, AnimationProtocol::kPrepareMoveMsg,
                      AnimationProtocol::kPrepareMoveMsg, PM_REMOVE)) {
    if (Slot* a = StartMove((HWND)msg.wParam, s)) started[count++] = a;
  }
  if (!count) return;
  if (g_dcomp) g_dcomp->WaitForCommitCompletion();
  for (int i = 0; i < count; i++) {
    Slot* a = started[i];
    if (!SetCloak(a->target, true)) {
      FinishSlot(a);
      continue;
    }
    a->cloakedByUs.store(true);
    SetTransitionsDisabled(a->target, true);
  }
  Wake();
}

static bool IsCovered(HWND h) {
  Slot* a = FindSlot(h);
  return a && HoldsCloak(a->kind);
}

static bool HooksActive() {
  return !t_bypass && g_anyEnabled.load(std::memory_order_relaxed) &&
         !g_unloading.load(std::memory_order_relaxed);
}

// ---------------------------------------------------------------------------
// Window lifecycle hooks
// ---------------------------------------------------------------------------

static bool IsMinimizeCmd(int cmd) {
  return cmd == SW_MINIMIZE || cmd == SW_SHOWMINIMIZED || cmd == SW_SHOWMINNOACTIVE ||
         cmd == SW_FORCEMINIMIZE;
}

static bool IsOnScreen(HWND h) {
  return IsWindowVisible(h) && !IsIconic(h);
}

static thread_local HWND t_destroying = nullptr;
static thread_local HWND t_withOwner = nullptr;

static bool GoesWithDestroyed(HWND h) {
  return t_destroying && IsWindow(t_destroying) && IsOwnedBy(h, t_destroying);
}

static thread_local HWND t_passedFocus = nullptr;

static void OnHiding(HWND h) {
  if (!IsOnScreen(h) || IsLeaving(h) || GoesWithDestroyed(h)) return;
  const Settings s = GetSettings();
  Slot* a = s.close && (s.hideAsClose || IsStoreFrame(h)) ? AnimateAway(h, kHide, s) : nullptr;
  if (FocusAnimatingNext(h)) t_passedFocus = h;
  if (a) Leave(a);
}

static void OnDestroying(HWND h) {
  if (GetWindowLongW(h, GWL_STYLE) & WS_CHILD) return;
  WaitForContentRelease(h);
  if (!IsOnScreen(h) || IsLeaving(h) || GoesWithDestroyed(h)) return;
  t_destroying = h;
  const Settings s = GetSettings();
  Slot* a = s.close ? AnimateAway(h, kClose, s) : nullptr;
  FocusAnimatingNext(h);
  if (a) Leave(a);
}

static bool OnMinimizing(HWND h, int cmd) {
  const Settings s = GetSettings();
  Slot* a = s.close && s.minimizeRestore ? AnimateAway(h, kMinimize, s) : nullptr;
  const bool passed = FocusAnimatingNext(h);
  if (!a && !passed) return false;
  t_bypass = true;
  ShowWindow(h, passed ? SW_SHOWMINNOACTIVE : cmd);
  t_bypass = false;
  if (a) {
    GiveBackWindow(h, CloakOf(a));
    UnrefSlot(a);
  }
  return true;
}

static thread_local HWND t_postponed = nullptr;
static thread_local bool t_postponedDropped = false;

static bool PostponeMinimize(HWND h, int cmd) {
  if (t_postponed == h) {
    t_postponed = nullptr;
    return t_postponedDropped;
  }
  if (IsWindowVisible(h) || !IsIconic(h)) return false;
  t_postponed = h;
  t_postponedDropped = false;
  if (!ShowWindowAsync(h, cmd)) t_postponed = nullptr;
  Wh_Log(L"minimize of a hidden, minimized window put off (command %d)", cmd);
  return t_postponed == h;
}

static std::atomic<int> g_inThreadHook{0};
struct ThreadHookScope {
  ThreadHookScope() { g_inThreadHook.fetch_add(1, std::memory_order_acq_rel); }
  ~ThreadHookScope() { g_inThreadHook.fetch_sub(1, std::memory_order_acq_rel); }
};

static void OnShowOrHide(HWND h, bool show) {
  if (t_withOwner == h || (GetWindowLongW(h, GWL_STYLE) & WS_CHILD)) return;
  if (!show) {
    OnHiding(h);
  } else if (!IsWindowVisible(h) && !IsIconic(h)) {
    AnimateOpen(h);
  }
}

static bool TellsOfShowOrHide(UINT message) {
  return message == WM_WINDOWPOSCHANGING || message == WM_WINDOWPOSCHANGED || message == WM_SHOWWINDOW ||
         message == WM_QUERYOPEN;
}

static bool IsShow(UINT message, WPARAM wParam, LPARAM lParam) {
  return message == WM_SHOWWINDOW ? wParam != 0
                                  : message == WM_WINDOWPOSCHANGING && lParam &&
                                        (((const WINDOWPOS*)lParam)->flags & SWP_SHOWWINDOW);
}

static void OnWindowMessage(HWND h, UINT message, WPARAM wParam, LPARAM lParam) {
  if (message == WM_WINDOWPOSCHANGED) {
    FinishLeaving(h);
    if (t_withOwner == h) t_withOwner = nullptr;
    if (t_passedFocus == h) t_passedFocus = nullptr;
    if (g_activeSlots.load(std::memory_order_relaxed) > 0) Wake();
  } else if (HooksActive()) {
    if (message == WM_SHOWWINDOW) {
      if (lParam) {
        t_withOwner = h;
      } else {
        OnShowOrHide(h, wParam != 0);
      }
    } else if (message == WM_WINDOWPOSCHANGING && lParam) {
      const UINT flags = ((const WINDOWPOS*)lParam)->flags;
      if (flags & (SWP_SHOWWINDOW | SWP_HIDEWINDOW)) OnShowOrHide(h, (flags & SWP_SHOWWINDOW) != 0);
    } else if (message == WM_QUERYOPEN && IsIconic(h)) {
      AnimateOpen(h);
    }
  }
}

struct WatchedWindow {
  HWND h;
  bool byHook;
};
static SRWLOCK g_watchedLock = SRWLOCK_INIT;
static std::vector<WatchedWindow> g_watched;
static std::atomic<int> g_byHookCount{0};
static std::atomic<LONG_PTR> g_subclassProc{0};

enum class Watch { None, BySubclass, ByHook };

static Watch WatchOf(HWND h) {
  Watch watch = Watch::None;
  AcquireSRWLockShared(&g_watchedLock);
  for (const WatchedWindow& w : g_watched) {
    if (w.h == h) {
      watch = w.byHook ? Watch::ByHook : Watch::BySubclass;
      break;
    }
  }
  ReleaseSRWLockShared(&g_watchedLock);
  return watch;
}

static void SetWatch(HWND h, Watch watch) {
  AcquireSRWLockExclusive(&g_watchedLock);
  int byHook = 0;
  std::erase_if(g_watched, [&](const WatchedWindow& w) {
    if (w.h == h || !IsWindow(w.h)) return true;
    if (w.byHook) byHook++;
    return false;
  });
  if (watch != Watch::None) {
    const bool bh = watch == Watch::ByHook;
    g_watched.push_back({h, bh});
    if (bh) byHook++;
  }
  g_byHookCount.store(byHook, std::memory_order_relaxed);
  ReleaseSRWLockExclusive(&g_watchedLock);
}

static LRESULT CALLBACK WatchProc(HWND h, UINT message, WPARAM wParam, LPARAM lParam, DWORD_PTR) {
  if (message == WM_WINDOWPOSCHANGING) {
    if (lParam && (((const WINDOWPOS*)lParam)->flags & (SWP_SHOWWINDOW | SWP_HIDEWINDOW))) {
      ThreadHookScope scope;
      if (g_byHookCount.load(std::memory_order_relaxed) == 0 || WatchOf(h) == Watch::BySubclass) {
        OnWindowMessage(h, message, wParam, lParam);
      }
    }
  } else if (message == WM_WINDOWPOSCHANGED) {
    if (g_leavingCount.load(std::memory_order_relaxed) > 0 || t_withOwner == h || t_passedFocus == h ||
        g_activeSlots.load(std::memory_order_relaxed) > 0) {
      ThreadHookScope scope;
      if (g_byHookCount.load(std::memory_order_relaxed) == 0 || WatchOf(h) == Watch::BySubclass) {
        OnWindowMessage(h, message, wParam, lParam);
      }
    }
  } else if (message == WM_SHOWWINDOW || message == WM_QUERYOPEN) {
    ThreadHookScope scope;
    if (g_byHookCount.load(std::memory_order_relaxed) == 0 || WatchOf(h) == Watch::BySubclass) {
      OnWindowMessage(h, message, wParam, lParam);
    }
  } else if (message == WM_NCDESTROY) {
    ThreadHookScope scope;
    if (t_destroying == h) t_destroying = nullptr;
    SetWatch(h, Watch::None);
  }
  return DefSubclassProc(h, message, wParam, lParam);
}

// Fast cached check for comctl32's MasterSubclassProc; avoids PEB loader lock on focus changes.
static bool IsSubclassInFront(HWND h) {
  const LONG_PTR proc = GetWindowLongPtrW(h, GWLP_WNDPROC);
  if (!proc) return false;
  const LONG_PTR cached = g_subclassProc.load(std::memory_order_relaxed);
  if (cached && proc == cached) return true;
  HMODULE module = nullptr;
  wchar_t path[MAX_PATH];
  if (!GetModuleHandleExW(
          GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
          (LPCWSTR)proc, &module)) {
    return false;
  }
  const DWORD length = GetModuleFileNameW(module, path, MAX_PATH);
  const wchar_t* name = length && length < MAX_PATH ? wcsrchr(path, L'\\') : nullptr;
  if (name && _wcsicmp(name + 1, L"comctl32.dll") == 0) {
    g_subclassProc.store(proc, std::memory_order_relaxed);
    return true;
  }
  return false;
}

static void WatchWindow(HWND h) {
  const Watch before = WatchOf(h);
  if (before == Watch::ByHook || g_unloading.load(std::memory_order_acquire)) return;
  if (before == Watch::None) {
    SetWatch(h, Watch::BySubclass);
    if (!WindhawkUtils::SetWindowSubclassFromAnyThread(h, WatchProc, 0)) {
      SetWatch(h, Watch::None);
      return;
    }
  }
  if (!IsSubclassInFront(h)) SetWatch(h, Watch::ByHook);
}

static void UnwatchWindows() {
  std::vector<WatchedWindow> watched;
  AcquireSRWLockExclusive(&g_watchedLock);
  watched.swap(g_watched);
  g_byHookCount.store(0, std::memory_order_relaxed);
  ReleaseSRWLockExclusive(&g_watchedLock);
  for (const WatchedWindow& w : watched) {
    DWORD pid = 0;
    if (GetWindowThreadProcessId(w.h, &pid) && pid == g_pid) {
      WindhawkUtils::RemoveWindowSubclassFromAnyThread(w.h, WatchProc);
    }
  }
}

static LRESULT CALLBACK CbtHook(int code, WPARAM wParam, LPARAM lParam);
static LRESULT CALLBACK SentMessageHook(int code, WPARAM wParam, LPARAM lParam);

struct HookedThread {
  DWORD id;
  HANDLE thread;
  HHOOK cbt;
  HHOOK sent;
};
static SRWLOCK g_hookedLock = SRWLOCK_INIT;
static std::vector<HookedThread> g_hooked;

static void HookThread(DWORD id, bool messages) {
  AcquireSRWLockExclusive(&g_hookedLock);
  std::erase_if(g_hooked, [](const HookedThread& t) {
    if (WaitForSingleObject(t.thread, 0) != WAIT_OBJECT_0) return false;
    CloseHandle(t.thread);
    return true;
  });
  if (!g_unloading.load(std::memory_order_acquire)) {
    auto it = std::find_if(g_hooked.begin(), g_hooked.end(), [&](const HookedThread& t) { return t.id == id; });
    if (it == g_hooked.end()) {
      if (HANDLE thread = OpenThread(SYNCHRONIZE, FALSE, id)) {
        it = g_hooked.insert(it, {id, thread, SetWindowsHookExW(WH_CBT, CbtHook, nullptr, id), nullptr});
      }
    }
    if (it != g_hooked.end() && messages != (it->sent != nullptr)) {
      if (messages) {
        it->sent = SetWindowsHookExW(WH_CALLWNDPROC, SentMessageHook, nullptr, id);
      } else {
        UnhookWindowsHookEx(it->sent);
        it->sent = nullptr;
      }
    }
  }
  ReleaseSRWLockExclusive(&g_hookedLock);
}

static void UnhookThreads() {
  AcquireSRWLockExclusive(&g_hookedLock);
  for (const HookedThread& t : g_hooked) {
    if (t.cbt) UnhookWindowsHookEx(t.cbt);
    if (t.sent) UnhookWindowsHookEx(t.sent);
    CloseHandle(t.thread);
  }
  g_hooked.clear();
  ReleaseSRWLockExclusive(&g_hookedLock);
}

struct MessageHookNeed {
  HWND leaving;
  bool needed;
};

static BOOL CALLBACK FindMessageHookNeed(HWND h, LPARAM param) {
  MessageHookNeed& need = *(MessageHookNeed*)param;
  if (h == need.leaving) return TRUE;
  const Watch watch = WatchOf(h);
  need.needed = watch == Watch::ByHook || (watch == Watch::None && IsWatchCandidate(h));
  return !need.needed;
}

static void HookThreadAsNeeded(DWORD id, HWND leaving = nullptr) {
  MessageHookNeed need{leaving, false};
  EnumThreadWindows(id, FindMessageHookNeed, (LPARAM)&need);
  HookThread(id, need.needed);
}

static thread_local ULONGLONG t_sentHookSince = 0;
static thread_local uint32_t t_sentMsgCount = 0;

static BOOL CALLBACK WatchStaleUnwatched(HWND h, LPARAM param) {
  bool& hasByHook = *(bool*)param;
  const Watch watch = WatchOf(h);
  if (watch == Watch::ByHook) {
    hasByHook = true;
  } else if (watch == Watch::None && IsWatchCandidate(h)) {
    WatchWindow(h);
    if (WatchOf(h) == Watch::ByHook) hasByHook = true;
  }
  return TRUE;
}

static LRESULT CALLBACK SentMessageHook(int code, WPARAM wParam, LPARAM lParam) {
  ThreadHookScope scope;
  if (code != HC_ACTION) return CallNextHookEx(nullptr, code, wParam, lParam);
  const CWPSTRUCT* m = (const CWPSTRUCT*)lParam;

  // Prevent WH_CALLWNDPROC from staying permanently attached due to hidden helper windows
  // that are created with an app frame but never shown.
  if (t_sentHookSince && ((++t_sentMsgCount & 0x3F) == 0)) {
    if (GetTickCount64() - t_sentHookSince >= 3000) {
      static thread_local bool t_inCleanup = false;
      if (!t_inCleanup) {
        t_inCleanup = true;
        t_sentHookSince = 0;
        bool hasByHook = false;
        const DWORD tid = GetCurrentThreadId();
        EnumThreadWindows(tid, WatchStaleUnwatched, (LPARAM)&hasByHook);
        if (!hasByHook) HookThreadAsNeeded(tid);
        t_inCleanup = false;
      }
    }
  }

  if (m->message == WM_NCDESTROY) {
    if (g_byHookCount.load(std::memory_order_relaxed) > 0 && WatchOf(m->hwnd) == Watch::ByHook) {
      SetWatch(m->hwnd, Watch::None);
      HookThreadAsNeeded(GetCurrentThreadId());
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
  }
  if (!TellsOfShowOrHide(m->message)) return CallNextHookEx(nullptr, code, wParam, lParam);
  if (GetWindowLongW(m->hwnd, GWL_STYLE) & WS_CHILD) {
    return CallNextHookEx(nullptr, code, wParam, lParam);
  }
  Watch w = WatchOf(m->hwnd);
  if (w == Watch::None && IsShow(m->message, m->wParam, m->lParam) && HooksActive() &&
      IsWatchCandidate(m->hwnd)) {
    WatchWindow(m->hwnd);
    HookThreadAsNeeded(GetCurrentThreadId());
    w = WatchOf(m->hwnd);
  }
  if (w != Watch::BySubclass) OnWindowMessage(m->hwnd, m->message, m->wParam, m->lParam);
  return CallNextHookEx(nullptr, code, wParam, lParam);
}

static void OnFocusing(HWND h) {
  h = GetAncestor(h, GA_ROOT);
  if (!h || GetWindowThreadProcessId(h, nullptr) != GetCurrentThreadId()) return;
  const Watch w = WatchOf(h);
  if (w == Watch::ByHook) return;
  if (w == Watch::BySubclass) {
    if (IsSubclassInFront(h)) return;
  } else if (!IsWatchCandidate(h)) {
    return;
  }
  WatchWindow(h);
  HookThreadAsNeeded(GetCurrentThreadId());
}

static LRESULT CALLBACK CbtHook(int code, WPARAM wParam, LPARAM lParam) {
  ThreadHookScope scope;
  const HWND h = (HWND)wParam;
  if (code == HCBT_ACTIVATE && h == t_passedFocus && !IsWindowVisible(h)) return 1;
  if ((code == HCBT_ACTIVATE || code == HCBT_SETFOCUS) && h && HooksActive()) OnFocusing(h);
  if ((code == HCBT_MINMAX || code == HCBT_DESTROYWND) && HooksActive()) {
    const int cmd = LOWORD(lParam);
    if (code == HCBT_DESTROYWND) {
      if (!(GetWindowLongW(h, GWL_STYLE) & WS_CHILD)) {
        OnDestroying(h);
        if (IsWatchCandidate(h) && !IsLeaving(h) && WatchOf(h) != Watch::BySubclass) {
          HookThreadAsNeeded(GetCurrentThreadId(), h);
        }
      }
    } else if (!IsMinimizeCmd(cmd)) {
      if (t_postponed == h) t_postponedDropped = true;
      if (IsIconic(h)) AnimateOpen(h);
    } else if (PostponeMinimize(h, cmd) || (IsOnScreen(h) && OnMinimizing(h, cmd))) {
      return 1;
    }
  }
  return CallNextHookEx(nullptr, code, wParam, lParam);
}

// ---------------------------------------------------------------------------
// Function hooks
// ---------------------------------------------------------------------------

static std::atomic<HWND> g_dragged{nullptr};

static void NoteSizeMove(HWND h, UINT msg) {
  if (msg == WM_ENTERSIZEMOVE) {
    g_dragged.store(h, std::memory_order_relaxed);
  } else if (msg == WM_EXITSIZEMOVE) {
    HWND expected = h;
    g_dragged.compare_exchange_strong(expected, nullptr, std::memory_order_relaxed);
  }
}

using PostMessageW_t = decltype(&PostMessageW);
static PostMessageW_t PostMessageW_Original = PostMessageW;
static BOOL WINAPI PostMessageW_Hook(HWND h, UINT msg, WPARAM wParam, LPARAM lParam) {
  NoteSizeMove(h, msg);
  return PostMessageW_Original(h, msg, wParam, lParam);
}

using PostMessageA_t = decltype(&PostMessageA);
static PostMessageA_t PostMessageA_Original = PostMessageA;
static BOOL WINAPI PostMessageA_Hook(HWND h, UINT msg, WPARAM wParam, LPARAM lParam) {
  NoteSizeMove(h, msg);
  return PostMessageA_Original(h, msg, wParam, lParam);
}

static bool RequestCover(HWND animator, UINT request, HWND h, UINT flags) {
  const ULONGLONG end = GetTickCount64() + 100;
  HANDLE pause = nullptr;
  DWORD_PTR answer = kMovePreparing;
  while (answer == kMovePreparing) {
    const ULONGLONG now = GetTickCount64();
    if (now >= end || !SendMessageTimeoutW(animator, request, (WPARAM)h, 0,
                                           SMTO_ABORTIFHUNG | SMTO_ERRORONEXIT | flags, (UINT)(end - now),
                                           &answer)) {
      answer = kMoveUncovered;
    } else if (answer == kMovePreparing) {
      if (!pause) {
        pause = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                       TIMER_MODIFY_STATE | SYNCHRONIZE);
      }
      LARGE_INTEGER due;
      due.QuadPart = -5000;  // 0.5 ms
      if (pause && SetWaitableTimer(pause, &due, 0, nullptr, nullptr, FALSE)) {
        WaitForSingleObject(pause, 20);
      } else {
        Sleep(1);
      }
    }
  }
  if (pause) CloseHandle(pause);
  return answer == kMoveCovered;
}

static void AnnounceMove(HWND h, int x, int y, int cx, int cy, UINT flags) {
  if (!h || !g_movesEnabled.load(std::memory_order_relaxed)) return;
  if (flags & SWP_ASYNCWINDOWPOS) return;
  if ((flags & (SWP_NOMOVE | SWP_NOSIZE)) == (SWP_NOMOVE | SWP_NOSIZE)) return;
  if (h == g_dragged.load(std::memory_order_relaxed)) return;
  DWORD pid = 0;
  if (!GetWindowThreadProcessId(h, &pid) || pid == g_pid) return;
  if (!GetSettings().moves) return;
  if ((GetWindowLongW(h, GWL_STYLE) & WS_CHILD) || !IsWindowVisible(h) || IsIconic(h) ||
      IsZoomed(h)) {
    return;
  }
  RECT r;
  if (!GetWindowRect(h, &r)) return;
  const bool moves = !(flags & SWP_NOMOVE) && (x != r.left || y != r.top);
  const bool sizes = !(flags & SWP_NOSIZE) && (cx != r.right - r.left || cy != r.bottom - r.top);
  if (!moves && !sizes) return;
  if (GetPropW(h, AnimationProtocol::kCloakProperty) && GetCloakedFlags(h) == DWM_CLOAKED_APP) return;
  HWND animator = FindAnimator(pid);
  if (!animator) return;
  const long long t0 = QpcNow();
  const bool covered = RequestCover(animator, kMoveRequestMsg, h, 0);
  Wh_Log(L"move of another process's window: %s in %.2f ms", covered ? L"covered" : L"not covered",
         QpcToMs(QpcNow() - t0));
}

using SetWindowPos_t = decltype(&SetWindowPos);
static SetWindowPos_t SetWindowPos_Original = SetWindowPos;

BOOL WINAPI SetWindowPos_Hook(HWND h, HWND after, int x, int y, int cx, int cy,
                              UINT flags) {
  if (!(flags & SWP_HIDEWINDOW) && g_movesEnabled.load(std::memory_order_relaxed) && HooksActive()) {
    AnnounceMove(h, x, y, cx, cy, flags);
  }
  return SetWindowPos_Original(h, after, x, y, cx, cy, flags);
}

using MoveWindow_t = decltype(&MoveWindow);
static MoveWindow_t MoveWindow_Original = MoveWindow;

BOOL WINAPI MoveWindow_Hook(HWND h, int x, int y, int cx, int cy, BOOL repaint) {
  if (g_movesEnabled.load(std::memory_order_relaxed) && HooksActive()) {
    AnnounceMove(h, x, y, cx, cy, 0);
  }
  return MoveWindow_Original(h, x, y, cx, cy, repaint);
}

static void BeforeCreate(DWORD style, DWORD exStyle, HWND parent) {
  static thread_local bool hooked = false;
  if ((style & WS_CHILD) || parent == HWND_MESSAGE || !HooksActive()) return;
  if (HasAppFrame((LONG)style) && !(exStyle & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE))) {
    HookThread(GetCurrentThreadId(), true);
    t_sentHookSince = GetTickCount64();
    t_sentMsgCount = 0;
  } else if (!hooked) {
    HookThread(GetCurrentThreadId(), false);
  }
  hooked = true;
}

static void OnCreated(HWND h, DWORD style, DWORD exStyle) {
  if ((style & WS_CHILD) || (exStyle & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) ||
      !HasAppFrame((LONG)style) || !HooksActive()) {
    return;
  }
  if (!h || IsExcludedClass(h)) {
    HookThreadAsNeeded(GetCurrentThreadId());
    return;
  }
  if (g_movesEnabled.load(std::memory_order_relaxed) || g_isAppFrameHost) {
    EnsureAnimThread();
  }
}

using CreateWindowExW_t = decltype(&CreateWindowExW);
static CreateWindowExW_t CreateWindowExW_Original = CreateWindowExW;

HWND WINAPI CreateWindowExW_Hook(DWORD ex, LPCWSTR cls, LPCWSTR name, DWORD style, int x,
                                 int y, int w, int h, HWND parent, HMENU menu,
                                 HINSTANCE inst, LPVOID param) {
  BeforeCreate(style, ex, parent);
  HWND hwnd = CreateWindowExW_Original(ex, cls, name, style, x, y, w, h, parent, menu,
                                       inst, param);
  OnCreated(hwnd, style, ex);
  return hwnd;
}

using CreateWindowExA_t = decltype(&CreateWindowExA);
static CreateWindowExA_t CreateWindowExA_Original = CreateWindowExA;

HWND WINAPI CreateWindowExA_Hook(DWORD ex, LPCSTR cls, LPCSTR name, DWORD style, int x,
                                 int y, int w, int h, HWND parent, HMENU menu,
                                 HINSTANCE inst, LPVOID param) {
  BeforeCreate(style, ex, parent);
  HWND hwnd = CreateWindowExA_Original(ex, cls, name, style, x, y, w, h, parent, menu,
                                       inst, param);
  OnCreated(hwnd, style, ex);
  return hwnd;
}

using CreateWindowInBandEx_t = HWND(WINAPI*)(DWORD, LPCWSTR, LPCWSTR, DWORD, int, int, int, int, HWND, HMENU,
                                             HINSTANCE, LPVOID, DWORD, DWORD);
static CreateWindowInBandEx_t CreateWindowInBandEx_Original = nullptr;

HWND WINAPI CreateWindowInBandEx_Hook(DWORD ex, LPCWSTR cls, LPCWSTR name, DWORD style, int x, int y, int w, int h,
                                      HWND parent, HMENU menu, HINSTANCE inst, LPVOID param, DWORD band, DWORD type) {
  BeforeCreate(style, ex, parent);
  HWND hwnd = CreateWindowInBandEx_Original(ex, cls, name, style, x, y, w, h, parent, menu, inst, param, band, type);
  OnCreated(hwnd, style, ex);
  return hwnd;
}

static TransitionWindow_t TransitionWindow_Original = nullptr;
static thread_local HWND t_closingFrame = nullptr;
static thread_local DWORD t_closingSince = 0;
static SRWLOCK g_openingLock = SRWLOCK_INIT;
static std::vector<HWND> g_openingFrames;

static void RememberOpening(HWND frame) {
  AcquireSRWLockExclusive(&g_openingLock);
  std::erase_if(g_openingFrames, [&](HWND h) { return h == frame || !IsWindow(h); });
  g_openingFrames.push_back(frame);
  ReleaseSRWLockExclusive(&g_openingLock);
}

static bool TakeOpening(HWND frame) {
  AcquireSRWLockExclusive(&g_openingLock);
  const bool opening = std::erase(g_openingFrames, frame) != 0;
  ReleaseSRWLockExclusive(&g_openingLock);
  return opening;
}

static HWND FrameAnimator(HWND frame) {
  DWORD pid = 0;
  return GetWindowThreadProcessId(frame, &pid) ? FindAnimator(pid) : nullptr;
}

static HRESULT WINAPI TransitionWindow_Hook(HWND h, DWORD transition) {
  if (HooksActive() && IsStoreFrame(h)) {
    if (transition == kClosingTransition && GetSettings().close && FrameAnimator(h)) {
      t_closingFrame = h;
      t_closingSince = GetTickCount();
      return S_OK;
    }
    if (transition == kOpeningTransition && GetCloakedFlags(h) == DWM_CLOAKED_SHELL) RememberOpening(h);
  }
  return TransitionWindow_Original(h, transition);
}

static void AnnounceOpen(HWND frame) {
  if (!GetSettings().open) return;
  HWND animator = FrameAnimator(frame);
  if (!animator) return;
  const long long t0 = QpcNow();
  const bool covered = RequestCover(animator, kOpenRequestMsg, frame, SMTO_BLOCK);
  Wh_Log(L"Store app opening: %s in %.2f ms", covered ? L"covered" : L"not covered", QpcToMs(QpcNow() - t0));
}

static bool OnFrameCloak(HWND frame, bool cloak) {
  if (cloak) {
    return std::exchange(t_closingFrame, nullptr) == frame && GetTickCount() - t_closingSince < kClosingMs &&
           LeaveUncloaked(frame);
  }
  ForgetUncloaked(frame);
  if (TakeOpening(frame) && HooksActive()) AnnounceOpen(frame);
  return false;
}

using EndPaint_t = decltype(&EndPaint);
static EndPaint_t EndPaint_Original = EndPaint;

BOOL WINAPI EndPaint_Hook(HWND h, const PAINTSTRUCT* ps) {
  const BOOL result = EndPaint_Original(h, ps);
  if (g_openSlots.load(std::memory_order_relaxed) > 0) {
    HWND root = GetAncestor(h, GA_ROOT);
    Slot* a = FindSlot(root ? root : h);
    if (a && a->kind == kOpen && !a->paintDone.load(std::memory_order_relaxed)) {
      a->lastPaint.store(QpcNow(), std::memory_order_relaxed);
      if (!(HIWORD(GetQueueStatus(QS_PAINT)) & QS_PAINT)) {
        a->paintDone.store(true, std::memory_order_release);
        Wake();
      }
    }
  }
  return result;
}

HRESULT WINAPI DwmSetWindowAttribute_Hook(HWND h, DWORD attr, LPCVOID data, DWORD size) {
  if (attr == DWMWA_CLOAK && data && size >= sizeof(BOOL) && !t_bypass) {
    const bool cloak = *(const BOOL*)data != FALSE;
    if (TransitionWindow_Original && IsStoreFrame(h) && OnFrameCloak(h, cloak)) return S_OK;
    if (g_activeSlots.load(std::memory_order_acquire) > 0) {
      EnterCriticalSection(&g_cloakLock);
      Slot* a = FindSlot(h);
      if (a) {
        a->appCloak.store(cloak ? 1 : 0);
        if (!cloak) a->appUncloaked.store(true);
      }
      LeaveCriticalSection(&g_cloakLock);
      if (a) {
        Wake();
        return S_OK;
      }
    }
    if (cloak && HooksActive() && GetWindowThreadProcessId(h, nullptr) == GetCurrentThreadId()) {
      const Settings s = GetSettings();
      if (IsOnScreen(h) && s.close && s.hideAsClose && IsCandidate(h, s, 0)) {
        Slot* hiding = HoldForFade(h, kHide, s, {});
        FocusAnimatingNext(h);
        const HRESULT result = g_origDwmSetWindowAttribute(h, attr, data, size);
        if (hiding) {
          GiveBackWindow(h, {false, 1});
          UnrefSlot(hiding);
        }
        return result;
      }
    }
  }
  return g_origDwmSetWindowAttribute(h, attr, data, size);
}

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

static bool IsWindows11() {
  using RtlGetVersion_t = LONG(WINAPI*)(PRTL_OSVERSIONINFOW);
  auto fn = (RtlGetVersion_t)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
  RTL_OSVERSIONINFOW v = {sizeof(v)};
  if (!fn || fn(&v) != 0) return true;
  return v.dwBuildNumber >= 22000;
}

BOOL Wh_ModInit() {
  DWORD session = 0;
  if (ProcessIdToSessionId(GetCurrentProcessId(), &session) && session == 0) return FALSE;
  const wchar_t* cmdLine = GetCommandLineW();
  if (cmdLine && (wcsstr(cmdLine, L" --type=") || wcsstr(cmdLine, L" -contentproc"))) return FALSE;

  LARGE_INTEGER f;
  QueryPerformanceFrequency(&f);
  g_qpcFreq = f.QuadPart ? f.QuadPart : 1;
  if (!IsWindows11()) return FALSE;
  g_pid = GetCurrentProcessId();
  g_isAppFrameHost = IsProcess(L"ApplicationFrameHost.exe");
  GetModuleHandleExW(
      GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
      (LPCWSTR)&OverlayWndProc, (HMODULE*)&g_module);
  g_shutdownInProgress = (RtlDllShutdownInProgress_t)GetProcAddress(
      GetModuleHandleW(L"ntdll.dll"), "RtlDllShutdownInProgress");
  InitializeCriticalSectionAndSpinCount(&g_cloakLock, 4000);
  LoadSettings();

  WindhawkUtils::SetFunctionHook(SetWindowPos, SetWindowPos_Hook, &SetWindowPos_Original);
  WindhawkUtils::SetFunctionHook(MoveWindow, MoveWindow_Hook, &MoveWindow_Original);
  WindhawkUtils::SetFunctionHook(PostMessageW, PostMessageW_Hook, &PostMessageW_Original);
  WindhawkUtils::SetFunctionHook(PostMessageA, PostMessageA_Hook, &PostMessageA_Original);
  WindhawkUtils::SetFunctionHook(CreateWindowExW, CreateWindowExW_Hook,
                                 &CreateWindowExW_Original);
  WindhawkUtils::SetFunctionHook(CreateWindowExA, CreateWindowExA_Hook,
                                 &CreateWindowExA_Original);
  WindhawkUtils::SetFunctionHook(EndPaint, EndPaint_Hook, &EndPaint_Original);
  WindhawkUtils::SetFunctionHook(DwmSetWindowAttribute, DwmSetWindowAttribute_Hook,
                                 &g_origDwmSetWindowAttribute);
  if (g_isAppFrameHost) {
    if (auto create = (CreateWindowInBandEx_t)GetProcAddress(GetModuleHandleW(L"user32.dll"), "CreateWindowInBandEx")) {
      WindhawkUtils::SetFunctionHook(create, CreateWindowInBandEx_Hook, &CreateWindowInBandEx_Original);
    }
  } else if (IsProcess(L"explorer.exe") && (g_uncloakedTimers = CreateTimerQueue())) {
    if (TransitionWindow_t transition = FindTransitionWindow()) {
      WindhawkUtils::SetFunctionHook(transition, TransitionWindow_Hook, &TransitionWindow_Original);
    }
  }
  return TRUE;
}

static BOOL CALLBACK HookAppWindowThread(HWND w, LPARAM) {
  DWORD pid = 0;
  const DWORD thread = GetWindowThreadProcessId(w, &pid);
  if (pid != g_pid || !IsWatchCandidate(w)) return TRUE;
  if (!IsHungAppWindow(w)) WatchWindow(w);
  if (IsWindowVisible(w) && (g_movesEnabled.load(std::memory_order_relaxed) || g_isAppFrameHost)) {
    EnsureAnimThread();
  }
  HookThreadAsNeeded(thread);
  return TRUE;
}

void Wh_ModAfterInit() {
  if (g_anyEnabled.load(std::memory_order_relaxed)) EnumWindows(HookAppWindowThread, 0);
}

void Wh_ModSettingsChanged() {
  LoadSettings();
  Wh_ModAfterInit();
}

void Wh_ModBeforeUninit() {
  g_unloading.store(true, std::memory_order_release);
  Wake();
  UnhookThreads();
}

void Wh_ModUninit() {
  g_unloading.store(true, std::memory_order_release);
  AcquireSRWLockExclusive(&g_threadLock);
  HANDLE animThread = std::exchange(g_animThread, nullptr);
  g_animThreadRunning.store(false, std::memory_order_release);
  ReleaseSRWLockExclusive(&g_threadLock);
  Wake();
  CloakLeftovers();
  if (animThread) {
    WaitForSingleObject(animThread, INFINITE);
    CloseHandle(animThread);
  }
  for (Slot& a : g_slots) {
    if (a.state.load(std::memory_order_acquire) != kFree) LetGo(&a);
  }
  UnwatchWindows();
  while (g_inThreadHook.load(std::memory_order_acquire) > 0) Sleep(1);
  if (HANDLE wake = g_wakeEvent.exchange(nullptr, std::memory_order_acq_rel)) {
    CloseHandle(wake);
  }
  for (Slot& a : g_slots) {
    FinishLeaving(&a);
    if (a.state.load(std::memory_order_acquire) != kFree) continue;
    CloseHandleAndClear(a.gateEvent);
    CloseHandleAndClear(a.contentEvent);
  }
  DeleteCriticalSection(&g_cloakLock);
}
