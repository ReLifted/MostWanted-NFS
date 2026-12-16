/**
 * @file        ui/window_sdl.cpp
 * @brief       SDL3 implementation of the Window abstraction
 *
 * @copyright   Copyright (c) 2026 Tom Clay <tomc@tctechstuff.com>
 *              All rights reserved.
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 *
 * @remarks     Derived from Xenia's window_win.cc (Ben Vanik, 2020).
 */

#include <rex/ui/window_sdl.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>

#define UTF_CPP_CPLUSPLUS 201703L  // -fno-char8_t
#include <utf8.h>

#include <rex/cvar.h>
#include <rex/graphics/video_mode_util.h>
#include <rex/logging.h>
#include <rex/platform.h>
#include <rex/ui/flags.h>
#include <rex/ui/sdl_virtual_key.h>

#if REX_PLATFORM_WIN32
#include <rex/ui/surface_win.h>
#elif REX_PLATFORM_ANDROID
#include <rex/ui/surface_android.h>
#elif REX_PLATFORM_MAC
#include <CoreFoundation/CoreFoundation.h>
#include <SDL3/SDL_metal.h>

#include <rex/ui/surface_mac.h>
#else
#include <X11/Xlib-xcb.h>
#include <rex/ui/surface_gnulinux.h>
#endif

REXCVAR_DEFINE_BOOL(window_borderless, false, "UI/Window", "Hide the window frame");

namespace rex::ui {

namespace {

uint32_t ResolveWindowWidth(uint32_t requested_width) {
  if (REXCVAR_GET(window_width) > 0) {
    return uint32_t(REXCVAR_GET(window_width));
  }
  if (!rex::cvar::HasNonDefaultValue("window_width")) {
    if (rex::cvar::HasNonDefaultValue("video_mode_width") && REXCVAR_GET(video_mode_width) > 0) {
      return uint32_t(std::clamp(REXCVAR_GET(video_mode_width), 1, 8192));
    }
    int32_t preset_width = 0;
    int32_t preset_height = 0;
    if (rex::graphics::video_mode_util::TryGetResolutionPresetFromCVar(preset_width,
                                                                       preset_height)) {
      return uint32_t(std::clamp(preset_width, 1, 8192));
    }
  }
  return requested_width;
}

uint32_t ResolveWindowHeight(uint32_t requested_height) {
  if (REXCVAR_GET(window_height) > 0) {
    return uint32_t(REXCVAR_GET(window_height));
  }
  if (!rex::cvar::HasNonDefaultValue("window_height")) {
    if (rex::cvar::HasNonDefaultValue("video_mode_height") && REXCVAR_GET(video_mode_height) > 0) {
      return uint32_t(std::clamp(REXCVAR_GET(video_mode_height), 1, 8192));
    }
    int32_t preset_width = 0;
    int32_t preset_height = 0;
    if (rex::graphics::video_mode_util::TryGetResolutionPresetFromCVar(preset_width,
                                                                       preset_height)) {
      return uint32_t(std::clamp(preset_height, 1, 8192));
    }
  }
  return requested_height;
}

// SDL timer callback (runs on SDL's timer thread): defer the actual hide to
// the UI thread. The deferred function only touches the global SDL cursor and
// the window's nonvirtual cursor-visibility getter; the window owns the timer
// and removes it before destroying the SDL window.
Uint32 CursorAutoHideTimerCallback(void* userdata, SDL_TimerID timer_id, Uint32 interval) {
  (void)timer_id;
  (void)interval;
  auto* window = static_cast<WindowSDL*>(userdata);
  window->app_context().CallInUIThreadDeferred([window] {
    if (window->GetCursorVisibility() == Window::CursorVisibility::kAutoHidden) {
      SDL_HideCursor();
    }
  });
  return 0;  // One-shot.
}

MouseEvent::Button TranslateSDLMouseButton(Uint8 button) {
  switch (button) {
    case SDL_BUTTON_LEFT:
      return MouseEvent::Button::kLeft;
    case SDL_BUTTON_RIGHT:
      return MouseEvent::Button::kRight;
    case SDL_BUTTON_MIDDLE:
      return MouseEvent::Button::kMiddle;
    case SDL_BUTTON_X1:
      return MouseEvent::Button::kX1;
    case SDL_BUTTON_X2:
      return MouseEvent::Button::kX2;
    default:
      return MouseEvent::Button::kNone;
  }
}

SDL_DisplayID ResolveTargetDisplay(int32_t monitor_index) {
  if (monitor_index > 0) {
    int display_count = 0;
    SDL_DisplayID* displays = SDL_GetDisplays(&display_count);
    if (displays) {
      SDL_DisplayID chosen = 0;
      if (monitor_index <= display_count) {
        chosen = displays[monitor_index - 1];
      } else {
        REXLOG_WARN("monitor cvar is {} but only {} display(s) present; using primary",
                    monitor_index, display_count);
      }
      SDL_free(displays);
      if (chosen != 0) {
        return chosen;
      }
    }
  }
  return SDL_GetPrimaryDisplay();
}

void ComputeTargetWindowGeometry(SDL_DisplayID display, bool borderless, uint32_t requested_width,
                                 uint32_t requested_height, int border_h, int border_v,
                                 int& out_width, int& out_height, bool& out_fill_display,
                                 SDL_Rect& out_bounds) {
  out_fill_display = false;
  out_bounds = {0, 0, 0, 0};
  SDL_Rect usable = {0, 0, 0, 0};
  const bool have_bounds = display != 0 && SDL_GetDisplayBounds(display, &out_bounds);
  const bool have_usable = display != 0 && SDL_GetDisplayUsableBounds(display, &usable);
  if (!have_usable && have_bounds) {
    usable = out_bounds;
  }

  if (borderless) {
    if (requested_width == 0 || requested_height == 0) {
      if (have_bounds && out_bounds.w > 0 && out_bounds.h > 0) {
        out_width = out_bounds.w;
        out_height = out_bounds.h;
        out_fill_display = true;
        return;
      }
      out_width = 1280;
      out_height = 720;
      return;
    }
    out_width = int(requested_width);
    out_height = int(requested_height);
    if (have_bounds && out_bounds.w > 0 && out_bounds.h > 0) {
      out_width = std::clamp(out_width, 320, out_bounds.w);
      out_height = std::clamp(out_height, 240, out_bounds.h);
      if (out_width == out_bounds.w && out_height == out_bounds.h) {
        out_fill_display = true;
      }
    }
    return;
  }

  out_width = requested_width > 0 ? int(requested_width) : 1280;
  out_height = requested_height > 0 ? int(requested_height) : 720;
  if (have_usable && usable.w > 0 && usable.h > 0) {
    const int max_w = std::max(320, usable.w - border_h);
    const int max_h = std::max(240, usable.h - border_v);
    out_width = std::clamp(out_width, 320, max_w);
    out_height = std::clamp(out_height, 240, max_h);
  }
}

}  // namespace

std::unique_ptr<Window> Window::Create(WindowedAppContext& app_context,
                                       const std::string_view title, uint32_t desired_logical_width,
                                       uint32_t desired_logical_height) {
  desired_logical_width = ResolveWindowWidth(desired_logical_width);
  desired_logical_height = ResolveWindowHeight(desired_logical_height);
  return std::make_unique<WindowSDL>(app_context, title, desired_logical_width,
                                     desired_logical_height);
}

WindowSDL::WindowSDL(WindowedAppContext& app_context, const std::string_view title,
                     uint32_t desired_logical_width, uint32_t desired_logical_height)
    : Window(app_context, title, desired_logical_width, desired_logical_height) {}

WindowSDL::~WindowSDL() {
  EnterDestructor();
  DestroySDLWindow();
}

bool WindowSDL::OpenImpl() {
  const bool borderless = REXCVAR_GET(window_borderless);
  const SDL_DisplayID display = ResolveTargetDisplay(REXCVAR_GET(monitor));
  const bool explicit_size = REXCVAR_GET(window_width) > 0 && REXCVAR_GET(window_height) > 0;
  const uint32_t req_w = explicit_size ? uint32_t(REXCVAR_GET(window_width))
                                       : (borderless ? 0u : GetDesiredLogicalWidth());
  const uint32_t req_h = explicit_size ? uint32_t(REXCVAR_GET(window_height))
                                       : (borderless ? 0u : GetDesiredLogicalHeight());

  int initial_width = int(GetDesiredLogicalWidth());
  int initial_height = int(GetDesiredLogicalHeight());
  bool fill_display = false;
  SDL_Rect display_bounds = {0, 0, 0, 0};
#if REX_PLATFORM_MAC
  if (req_w > 0 && req_h > 0) {
    initial_width = int(req_w);
    initial_height = int(req_h);
  }
#else
  // Explicit pixel window sizes on Windows/Linux must not be inflated by OS DPI
  // scaling, and windowed sizes are clamped so the frame fits on the monitor.
  ComputeTargetWindowGeometry(display, borderless && !IsFullscreen(), req_w, req_h,
                              /*border_h=*/16, /*border_v=*/40, initial_width, initial_height,
                              fill_display, display_bounds);
#endif

  SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN;
  if (borderless && !IsFullscreen()) flags |= SDL_WINDOW_BORDERLESS;
  sdl_window_ = SDL_CreateWindow(GetTitle().c_str(), initial_width, initial_height, flags);
  if (!sdl_window_) {
    REXLOG_ERROR("SDL_CreateWindow failed: {}", SDL_GetError());
    return false;
  }
  sdl_window_id_ = SDL_GetWindowID(sdl_window_);
  sdl_app_context().RegisterWindow(sdl_window_id_, this);

  if (display != 0) {
    if (fill_display && !IsFullscreen()) {
      SDL_SetWindowPosition(sdl_window_, display_bounds.x, display_bounds.y);
    } else {
      SDL_SetWindowPosition(sdl_window_, SDL_WINDOWPOS_CENTERED_DISPLAY(display),
                            SDL_WINDOWPOS_CENTERED_DISPLAY(display));
    }
  }

  if (IsFullscreen()) {
    // Borderless desktop fullscreen (a NULL display mode is SDL3's default).
    SDL_SetWindowFullscreenMode(sdl_window_, nullptr);
    SDL_SetWindowFullscreen(sdl_window_, true);
  }
#if REX_PLATFORM_MAC
  CFPreferencesSetAppValue(CFSTR("ApplePressAndHoldEnabled"), kCFBooleanFalse,
                           kCFPreferencesCurrentApplication);
  CFPreferencesAppSynchronize(kCFPreferencesCurrentApplication);
#endif
  // SDL3 requires explicit opt in for text input events. Reapplied from the
  // desired state so a reopened window comes back with the state it had.
  ApplyTextInputActiveNow();
  ApplyCursorVisibilityNow();
  SDL_ShowWindow(sdl_window_);

  // Actualize state for the common Window code. Listener dispatch is handled
  // by Window::Open after OpenImpl returns; these only record initial state.
  int pixel_width = 0;
  int pixel_height = 0;
  SDL_GetWindowSizeInPixels(sdl_window_, &pixel_width, &pixel_height);
  WindowDestructionReceiver destruction_receiver(this);
  OnActualSizeUpdate(uint32_t(pixel_width), uint32_t(pixel_height), destruction_receiver);
  if (destruction_receiver.IsWindowDestroyed()) {
    return true;
  }
  if (SDL_GetWindowFlags(sdl_window_) & SDL_WINDOW_INPUT_FOCUS) {
    OnFocusUpdate(true, destruction_receiver);
  }
  return true;
}

void WindowSDL::RequestCloseImpl() {
  PerformClose();
}

void WindowSDL::PerformClose() {
  WindowDestructionReceiver destruction_receiver(this);
  OnBeforeClose(destruction_receiver);
  if (destruction_receiver.IsWindowDestroyed()) {
    return;
  }
  DestroySDLWindow();
  OnAfterClose();
}

void WindowSDL::DestroySDLWindow() {
  if (cursor_hide_timer_) {
    SDL_RemoveTimer(cursor_hide_timer_);
    cursor_hide_timer_ = 0;
  }
  if (sdl_window_) {
    sdl_app_context().UnregisterWindow(sdl_window_id_);
    SDL_DestroyWindow(sdl_window_);
    sdl_window_ = nullptr;
    sdl_window_id_ = 0;
  }
}

void* WindowSDL::GetNativeWindowHandle() const {
#if REX_PLATFORM_WIN32
  if (!sdl_window_) {
    return nullptr;
  }
  return SDL_GetPointerProperty(SDL_GetWindowProperties(sdl_window_),
                                SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
#else
  return nullptr;
#endif
}

bool WindowSDL::SetRelativeMouseMode(bool enable) {
  if (!sdl_window_) {
    return false;
  }
  if (!SDL_SetWindowRelativeMouseMode(sdl_window_, enable)) {
    REXLOG_WARN("SDL_SetWindowRelativeMouseMode({}) failed: {}", enable, SDL_GetError());
    return false;
  }
  return enable;
}

bool WindowSDL::WarpMouseToCenter(int32_t& x_out, int32_t& y_out) {
  if (!sdl_window_) {
    return false;
  }
  int width = 0;
  int height = 0;
  SDL_GetWindowSize(sdl_window_, &width, &height);
  if (width <= 0 || height <= 0) {
    return false;
  }
  float center_x = float(width) * 0.5f;
  float center_y = float(height) * 0.5f;
  SDL_WarpMouseInWindow(sdl_window_, center_x, center_y);
  // The warp reports nothing back and compositors may drop it, so confirm.
  float actual_x = 0.0f;
  float actual_y = 0.0f;
  SDL_GetMouseState(&actual_x, &actual_y);
  if (std::fabs(actual_x - center_x) > 1.0f || std::fabs(actual_y - center_y) > 1.0f) {
    return false;
  }
  float density = GetPixelDensity();
  x_out = int32_t(center_x * density);
  y_out = int32_t(center_y * density);
  return true;
}

float WindowSDL::GetPixelDensity() const {
  float density = sdl_window_ ? SDL_GetWindowPixelDensity(sdl_window_) : 1.0f;
  return density > 0.0f ? density : 1.0f;
}

uint32_t WindowSDL::GetLatestDpiImpl() const {
  float scale = sdl_window_ ? SDL_GetWindowDisplayScale(sdl_window_)
                            : SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
  if (scale <= 0.0f) {
    return GetMediumDpi();
  }
  return uint32_t(scale * float(GetMediumDpi()) + 0.5f);
}

void WindowSDL::ApplyNewFullscreen() {
  if (!sdl_window_) {
    return;
  }
  if (IsFullscreen()) {
    SDL_SetWindowFullscreenMode(sdl_window_, nullptr);
    SDL_SetWindowFullscreen(sdl_window_, true);
  } else {
    SDL_SetWindowFullscreen(sdl_window_, false);
    const bool borderless = REXCVAR_GET(window_borderless);
    SDL_SetWindowBordered(sdl_window_, !borderless);
  }
}

void WindowSDL::ApplyDisplaySettings(bool fullscreen, bool borderless, uint32_t width,
                                     uint32_t height, int32_t monitor_index) {
  if (!sdl_window_) {
    SetFullscreen(fullscreen);
    return;
  }
  const SDL_DisplayID display = ResolveTargetDisplay(monitor_index);
  if (fullscreen) {
    if (IsFullscreen()) {
      SetFullscreen(false);
    }
    SDL_RestoreWindow(sdl_window_);
    if (display != 0) {
      SDL_SetWindowPosition(sdl_window_, SDL_WINDOWPOS_CENTERED_DISPLAY(display),
                            SDL_WINDOWPOS_CENTERED_DISPLAY(display));
    }
    SetFullscreen(true);
    return;
  }

  if (IsFullscreen()) {
    SetFullscreen(false);
  }
  SDL_RestoreWindow(sdl_window_);
  SDL_SetWindowBordered(sdl_window_, !borderless);

  int top = 0, left = 0, bottom = 0, right = 0;
  int border_h = borderless ? 0 : 16;
  int border_v = borderless ? 0 : 40;
  if (!borderless && SDL_GetWindowBordersSize(sdl_window_, &top, &left, &bottom, &right)) {
    border_h = left + right;
    border_v = top + bottom;
  }

  int target_w = 1280;
  int target_h = 720;
  bool fill_display = false;
  SDL_Rect display_bounds = {0, 0, 0, 0};
  ComputeTargetWindowGeometry(display, borderless, width, height, border_h, border_v, target_w,
                              target_h, fill_display, display_bounds);
  SDL_SetWindowSize(sdl_window_, target_w, target_h);
  if (display != 0) {
    if (fill_display) {
      SDL_SetWindowPosition(sdl_window_, display_bounds.x, display_bounds.y);
    } else {
      SDL_SetWindowPosition(sdl_window_, SDL_WINDOWPOS_CENTERED_DISPLAY(display),
                            SDL_WINDOWPOS_CENTERED_DISPLAY(display));
    }
  }
  int pixel_w = 0, pixel_h = 0;
  SDL_GetWindowSizeInPixels(sdl_window_, &pixel_w, &pixel_h);
  if (pixel_w > 0 && pixel_h > 0) {
    WindowDestructionReceiver destruction_receiver(this);
    OnActualSizeUpdate(uint32_t(pixel_w), uint32_t(pixel_h), destruction_receiver);
  }
}

void WindowSDL::ApplyNewTitle() {
  if (!sdl_window_) {
    return;
  }
  SDL_SetWindowTitle(sdl_window_, GetTitle().c_str());
}

void WindowSDL::ApplyNewMouseCapture() {
  SDL_CaptureMouse(true);
}

void WindowSDL::ApplyNewMouseRelease() {
  SDL_CaptureMouse(false);
}

void WindowSDL::ApplyNewTextInputActive() {
  ApplyTextInputActiveNow();
}

void WindowSDL::ApplyTextInputActiveNow() {
  if (!sdl_window_) {
    return;
  }
  if (IsTextInputActive()) {
    SDL_StartTextInput(sdl_window_);
  } else {
    SDL_StopTextInput(sdl_window_);
  }
}

void WindowSDL::ApplyNewCursorVisibility(CursorVisibility old_cursor_visibility) {
  (void)old_cursor_visibility;
  ApplyCursorVisibilityNow();
}

void WindowSDL::ApplyCursorVisibilityNow() {
  switch (GetCursorVisibility()) {
    case CursorVisibility::kVisible:
      if (cursor_hide_timer_) {
        SDL_RemoveTimer(cursor_hide_timer_);
        cursor_hide_timer_ = 0;
      }
      SDL_ShowCursor();
      break;
    case CursorVisibility::kHidden:
      if (cursor_hide_timer_) {
        SDL_RemoveTimer(cursor_hide_timer_);
        cursor_hide_timer_ = 0;
      }
      SDL_HideCursor();
      break;
    case CursorVisibility::kAutoHidden:
      // Hide immediately (see the contract in window.h: switching to
      // kAutoHidden hides instantly, e.g. when entering fullscreen); the
      // mouse-motion handler reveals the cursor and re-arms the timer.
      SDL_HideCursor();
      break;
  }
}

void WindowSDL::RearmCursorAutoHideTimer() {
  if (cursor_hide_timer_) {
    SDL_RemoveTimer(cursor_hide_timer_);
  }
  cursor_hide_timer_ = SDL_AddTimer(GetCursorAutoHideDelayMs(), CursorAutoHideTimerCallback, this);
}

void WindowSDL::FocusImpl() {
  if (!sdl_window_) {
    return;
  }
  SDL_RaiseWindow(sdl_window_);
}

std::unique_ptr<Surface> WindowSDL::CreateSurfaceImpl(Surface::TypeFlags allowed_types) {
  if (!sdl_window_) {
    return nullptr;
  }
#if REX_PLATFORM_WIN32
  SDL_PropertiesID props = SDL_GetWindowProperties(sdl_window_);
  if (allowed_types & Surface::kTypeFlag_Win32Hwnd) {
    HWND hwnd = static_cast<HWND>(
        SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
    HINSTANCE hinstance = static_cast<HINSTANCE>(
        SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WIN32_INSTANCE_POINTER, nullptr));
    if (hwnd) {
      return std::make_unique<Win32HwndSurface>(hinstance, hwnd);
    }
  }
#elif REX_PLATFORM_ANDROID
  // SDLActivity's surface. It goes away when the app is sent to the background and comes back as a new window.
  if (allowed_types & Surface::kTypeFlag_AndroidNativeWindow) {
    auto* window = static_cast<ANativeWindow*>(SDL_GetPointerProperty(
        SDL_GetWindowProperties(sdl_window_), SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER, nullptr));
    android_native_window_ = window;
    if (window) {
      return std::make_unique<AndroidNativeWindowSurface>(window);
    }
  }
#elif REX_PLATFORM_MAC
  if (allowed_types & Surface::kTypeFlag_CAMetalLayer) {
    SDL_MetalView metal_view = SDL_Metal_CreateView(sdl_window_);
    if (metal_view) {
      void* layer = SDL_Metal_GetLayer(metal_view);
      if (layer) {
        return std::make_unique<CAMetalLayerSurface>(sdl_window_, metal_view, layer);
      }
      SDL_Metal_DestroyView(metal_view);
    }
  }
#else
  SDL_PropertiesID props = SDL_GetWindowProperties(sdl_window_);
  if (allowed_types & Surface::kTypeFlag_WaylandSurface) {
    auto* wl_display_ptr = static_cast<struct wl_display*>(
        SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr));
    auto* wl_surface_ptr = static_cast<struct wl_surface*>(
        SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr));
    if (wl_display_ptr && wl_surface_ptr) {
      return std::make_unique<WaylandSurface>(wl_display_ptr, wl_surface_ptr, sdl_window_);
    }
  }
  if (allowed_types & Surface::kTypeFlag_XcbWindow) {
    auto* display = static_cast<Display*>(
        SDL_GetPointerProperty(props, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr));
    auto x11_window = static_cast<xcb_window_t>(
        SDL_GetNumberProperty(props, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0));
    if (display && x11_window) {
      return std::make_unique<XcbWindowSurface>(XGetXCBConnection(display), x11_window);
    }
  }
#endif
  return nullptr;
}

void WindowSDL::RequestPaintImpl() {
  // Coalesce: at most one queued paint event at a time. Callable from non-UI
  // threads; SDL_PushEvent is thread-safe.
  if (paint_pending_.exchange(true, std::memory_order_acq_rel)) {
    return;
  }
  SDL_Event event{};
  event.type = sdl_app_context().paint_event_type();
  event.user.windowID = sdl_window_id_;
  SDL_PushEvent(&event);
}

void WindowSDL::HandlePaintEvent() {
  paint_pending_.store(false, std::memory_order_release);
  if (sdl_window_ && (SDL_GetWindowFlags(sdl_window_) & SDL_WINDOW_MINIMIZED)) {
    return;
  }
  OnPaint();
}

#if REX_PLATFORM_ANDROID
void WindowSDL::CheckAndroidNativeWindow() {
  if (!sdl_window_) {
    return;
  }
  void* current = SDL_GetPointerProperty(SDL_GetWindowProperties(sdl_window_),
                                         SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER, nullptr);
  if (current == android_native_window_) {
    return;
  }
  REXLOG_INFO("Android native window changed ({} -> {}), recreating the surface", android_native_window_,
              current);
  android_native_window_ = current;
  // Drops the surface of the dead window and, if there is a new one, attaches a surface made from it.
  OnSurfaceChanged(current != nullptr);
  if (current) {
    OnPaint(true);
  }
}
#endif

void WindowSDL::HandleWindowEvent(SDL_Event& event) {
  WindowDestructionReceiver destruction_receiver(this);
  switch (event.type) {
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
      OnActualSizeUpdate(uint32_t(event.window.data1), uint32_t(event.window.data2),
                         destruction_receiver);
      break;
    case SDL_EVENT_WINDOW_RESIZED: {
      // Track the user-driven size as the desired size for the normal state
      // only (mirrors the Win32 WM_SIZE handling).
      SDL_WindowFlags flags = SDL_GetWindowFlags(sdl_window_);
      if (!(flags & (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MINIMIZED))) {
#if REX_PLATFORM_MAC
        // Cocoa reports the client size in logical points. Converting it from
        // the backing DPI a second time would halve the desired size on Retina
        // displays.
        OnDesiredLogicalSizeUpdate(uint32_t(event.window.data1), uint32_t(event.window.data2));
#else
        OnDesiredLogicalSizeUpdate(SizeToLogical(uint32_t(event.window.data1)),
                                   SizeToLogical(uint32_t(event.window.data2)));
#endif
      }
      break;
    }
    case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED: {
      UISetupEvent e(this);
      OnDpiChanged(e, destruction_receiver);
      break;
    }
    case SDL_EVENT_WINDOW_DISPLAY_CHANGED: {
      MonitorUpdateEvent e(this, true);
      OnMonitorUpdate(e);
      break;
    }
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
      OnFocusUpdate(true, destruction_receiver);
      break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
      OnFocusUpdate(false, destruction_receiver);
      break;
    case SDL_EVENT_WINDOW_EXPOSED:
      // The platform cannot retain the previous image; force the paint.
      if (!(SDL_GetWindowFlags(sdl_window_) & SDL_WINDOW_MINIMIZED)) {
        OnPaint(true);
      }
      break;
    case SDL_EVENT_WINDOW_SHOWN:
      if (!(SDL_GetWindowFlags(sdl_window_) & SDL_WINDOW_MINIMIZED)) {
        OnPaint(true);
      }
      break;
    case SDL_EVENT_WINDOW_MINIMIZED:
      // Disconnect the presenter cleanly while the surface has zero area
      // instead of letting continuous UI repaints fail against a minimized
      // swapchain.
      ReconnectPresenterSurfaceAfterRestore();
      if (!destruction_receiver.IsWindowDestroyed()) {
        OnMinimized(destruction_receiver);
      }
      break;
    case SDL_EVENT_WINDOW_RESTORED:
    case SDL_EVENT_WINDOW_MAXIMIZED: {
      // Restoring a minimized window that was maximized (or fullscreen) can arrive as MAXIMIZED instead.
      if (event.type == SDL_EVENT_WINDOW_RESTORED) {
        OnRestored(destruction_receiver);
      }
      if (destruction_receiver.IsWindowDestroyed()) {
        break;
      }
      // Back from minimized: take the real size again (a change reconnects the presenter on its own) and, if it
      // is the same, reconnect it anyway; then paint at once.
      int pixel_width = 0, pixel_height = 0;
      SDL_GetWindowSizeInPixels(sdl_window_, &pixel_width, &pixel_height);
      if (!OnActualSizeUpdate(uint32_t(pixel_width), uint32_t(pixel_height), destruction_receiver)) {
        ReconnectPresenterSurfaceAfterRestore();
      }
      if (!destruction_receiver.IsWindowDestroyed()) {
        OnPaint(true);
        // On Windows, DWM/Vulkan may still report zero-area surface
        // capabilities during the initial restore transition; schedule a
        // deferred forced paint after the current event batch completes so
        // the swapchain always recovers.
        SDLWindowedAppContext* ctx = &sdl_app_context();
        const SDL_WindowID id = sdl_window_id_;
        ctx->CallInUIThreadDeferred([ctx, id] {
          if (WindowSDL* w = ctx->GetWindow(id)) {
            if (w->sdl_window_ && !(SDL_GetWindowFlags(w->sdl_window_) & SDL_WINDOW_MINIMIZED)) {
              w->OnPaint(true);
            }
          }
        });
      }
      break;
    }
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
      // SDL destroys nothing on its own; this is the veto point.
      if (SendCloseRequestToListeners(destruction_receiver)) {
        if (!destruction_receiver.IsWindowDestroyed()) {
          PerformClose();
        }
      }
      break;
    default:
      break;
  }
}

void WindowSDL::HandleDropEvent(SDL_Event& event) {
  WindowDestructionReceiver destruction_receiver(this);
  FileDropEvent e(this, std::filesystem::path(event.drop.data));
  OnFileDrop(e, destruction_receiver);
}

void WindowSDL::HandleKeyEvent(SDL_Event& event) {
  VirtualKey virtual_key = TranslateSDLScancode(event.key.scancode);
  if (virtual_key == VirtualKey::kNone) {
    return;
  }
  SDL_Keymod mod = event.key.mod;
  KeyEvent e(this, virtual_key, /*repeat_count=*/1,
             /*prev_state=*/event.key.repeat,
             /*modifier_shift_pressed=*/(mod & SDL_KMOD_SHIFT) != 0,
             /*modifier_ctrl_pressed=*/(mod & SDL_KMOD_CTRL) != 0,
             /*modifier_alt_pressed=*/(mod & SDL_KMOD_ALT) != 0,
             /*modifier_super_pressed=*/(mod & SDL_KMOD_GUI) != 0);
  WindowDestructionReceiver destruction_receiver(this);
  if (event.type == SDL_EVENT_KEY_DOWN) {
    OnKeyDown(e, destruction_receiver);
  } else {
    OnKeyUp(e, destruction_receiver);
  }
}

void WindowSDL::HandleTextInputEvent(SDL_Event& event) {
  // Replicate the Win32 WM_CHAR behavior: one OnKeyChar per codepoint with
  // the character code in the virtual key slot.
  const char* text = event.text.text;
  if (!text || !*text) {
    return;
  }
  WindowDestructionReceiver destruction_receiver(this);
  const char* it = text;
  const char* end = text + std::strlen(text);
  while (it < end) {
    uint32_t codepoint = utf8::unchecked::next(it);
    KeyEvent e(this, VirtualKey(codepoint), 1, false, false, false, false, false);
    OnKeyChar(e, destruction_receiver);
    if (destruction_receiver.IsWindowDestroyed()) {
      return;
    }
  }
}

void WindowSDL::HandleMouseEvent(SDL_Event& event) {
  // SDL3 reports float window coordinates; listeners expect physical pixels.
  float density = GetPixelDensity();
  WindowDestructionReceiver destruction_receiver(this);
  switch (event.type) {
    case SDL_EVENT_MOUSE_MOTION: {
      if (GetCursorVisibility() == CursorVisibility::kAutoHidden) {
        SDL_ShowCursor();
        RearmCursorAutoHideTimer();
      }
      MouseEvent e(this, MouseEvent::Button::kNone, int32_t(event.motion.x * density),
                   int32_t(event.motion.y * density), 0, 0, event.motion.xrel * density,
                   event.motion.yrel * density);
      OnMouseMove(e, destruction_receiver);
      break;
    }
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP: {
      MouseEvent e(this, TranslateSDLMouseButton(event.button.button),
                   int32_t(event.button.x * density), int32_t(event.button.y * density));
      if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        OnMouseDown(e, destruction_receiver);
      } else {
        OnMouseUp(e, destruction_receiver);
      }
      break;
    }
    case SDL_EVENT_MOUSE_WHEEL: {
      MouseEvent e(this, MouseEvent::Button::kNone, int32_t(event.wheel.mouse_x * density),
                   int32_t(event.wheel.mouse_y * density),
                   int32_t(event.wheel.x * float(MouseEvent::kScrollPerDetent)),
                   int32_t(event.wheel.y * float(MouseEvent::kScrollPerDetent)));
      OnMouseWheel(e, destruction_receiver);
      break;
    }
    default:
      break;
  }
}

}  // namespace rex::ui
