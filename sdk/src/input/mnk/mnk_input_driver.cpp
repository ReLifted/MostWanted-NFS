/**
 * @file        input/mnk/mnk_input_driver.cpp
 * @brief       Keyboard/mouse input driver implementation.
 *
 * @copyright   Copyright (c) 2026 Tom Clay <tomc@tctechstuff.com>
 *              All rights reserved.
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 */
#include <rex/input/mnk/mnk_input_driver.h>

#include <rex/cvar.h>
#include <rex/input/input.h>
#include <rex/input/input_system.h>
#include <rex/logging.h>
#include <rex/ui/keybinds.h>
#include <rex/ui/virtual_key.h>
#include <rex/ui/window.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string_view>

REXCVAR_DEFINE_BOOL(mnk_mode, false, "Input", "Enable keyboard/mouse controller emulation");
REXCVAR_DEFINE_BOOL(mnk_mouse, false, "Input",
                    "Use the mouse for the right stick. Off means the right stick comes "
                    "from the keybind_rstick_* keys only");
REXCVAR_DEFINE_DOUBLE(mnk_sensitivity, 1.0, "Input", "Mouse sensitivity for right stick")
    .range(0.01, 10.0);

REXCVAR_DEFINE_BOOL(mnk_context_menu_keys, true, "Input",
                    "Use PC-standard menu keys (Esc = Back in menus / Pause in-game, "
                    "Enter = Select/Advance, Backspace = Delete, suppress triggers in menus)");

constexpr const char* kDefaultKeybindA = "Space,Return";
constexpr const char* kDefaultKeybindB = "Shift";
constexpr const char* kDefaultKeybindX = "Control,Backspace";
constexpr const char* kDefaultKeybindY = "C";
constexpr const char* kDefaultKeybindLT = "S,Down";
constexpr const char* kDefaultKeybindRT = "W,Up";
constexpr const char* kDefaultKeybindLB = "Q";
constexpr const char* kDefaultKeybindRB = "E";
constexpr const char* kDefaultKeybindLStickUp = "W,Up";
constexpr const char* kDefaultKeybindLStickDown = "S,Down";
constexpr const char* kDefaultKeybindLStickLeft = "A,Left";
constexpr const char* kDefaultKeybindLStickRight = "D,Right";
constexpr const char* kDefaultKeybindLStickPress = "T";
constexpr const char* kDefaultKeybindRStickUp = "Numpad8";
constexpr const char* kDefaultKeybindRStickDown = "Numpad2";
constexpr const char* kDefaultKeybindRStickLeft = "Numpad4";
constexpr const char* kDefaultKeybindRStickRight = "Numpad6";
constexpr const char* kDefaultKeybindRStickPress = "V";
constexpr const char* kDefaultKeybindDpadUp = "1";
constexpr const char* kDefaultKeybindDpadDown = "2";
constexpr const char* kDefaultKeybindDpadLeft = "3,Tab";
constexpr const char* kDefaultKeybindDpadRight = "4";
constexpr const char* kDefaultKeybindBack = "R";
constexpr const char* kDefaultKeybindStart = "Escape";

REXCVAR_DEFINE_STRING(keybind_a, kDefaultKeybindA, "Input/Keybinds/Controller",
                      "A button (Handbrake in race / Enter to Select & Advance in menus)");
REXCVAR_DEFINE_STRING(keybind_b, kDefaultKeybindB, "Input/Keybinds/Controller",
                      "B button (Nitrous N2O in race / Esc to Go Back in menus)");
REXCVAR_DEFINE_STRING(keybind_x, kDefaultKeybindX, "Input/Keybinds/Controller",
                      "X button (Speedbreaker in race / Backspace to Delete in menus)");
REXCVAR_DEFINE_STRING(keybind_y, kDefaultKeybindY, "Input/Keybinds/Controller",
                      "Y button (Look back)");
REXCVAR_DEFINE_STRING(keybind_left_trigger, kDefaultKeybindLT, "Input/Keybinds/Controller",
                      "Left trigger (Brake / Reverse)");
REXCVAR_DEFINE_STRING(keybind_right_trigger, kDefaultKeybindRT, "Input/Keybinds/Controller",
                      "Right trigger (Accelerate)");
REXCVAR_DEFINE_STRING(keybind_left_shoulder, kDefaultKeybindLB, "Input/Keybinds/Controller",
                      "Left shoulder (Previous tab / Shift down)");
REXCVAR_DEFINE_STRING(keybind_right_shoulder, kDefaultKeybindRB, "Input/Keybinds/Controller",
                      "Right shoulder (Change camera / Next tab / Shift up)");
REXCVAR_DEFINE_STRING(keybind_lstick_up, kDefaultKeybindLStickUp, "Input/Keybinds/Controller",
                      "Left stick up (Menu up)");
REXCVAR_DEFINE_STRING(keybind_lstick_down, kDefaultKeybindLStickDown, "Input/Keybinds/Controller",
                      "Left stick down (Menu down)");
REXCVAR_DEFINE_STRING(keybind_lstick_left, kDefaultKeybindLStickLeft, "Input/Keybinds/Controller",
                      "Left stick left (Steer left / Menu left)");
REXCVAR_DEFINE_STRING(keybind_lstick_right, kDefaultKeybindLStickRight, "Input/Keybinds/Controller",
                      "Left stick right (Steer right / Menu right)");
REXCVAR_DEFINE_STRING(keybind_lstick_press, kDefaultKeybindLStickPress, "Input/Keybinds/Controller",
                      "Left stick press (Change EA Trax song)");
REXCVAR_DEFINE_STRING(keybind_rstick_up, kDefaultKeybindRStickUp, "Input/Keybinds/Controller",
                      "Right stick up");
REXCVAR_DEFINE_STRING(keybind_rstick_down, kDefaultKeybindRStickDown, "Input/Keybinds/Controller",
                      "Right stick down");
REXCVAR_DEFINE_STRING(keybind_rstick_left, kDefaultKeybindRStickLeft, "Input/Keybinds/Controller",
                      "Right stick left");
REXCVAR_DEFINE_STRING(keybind_rstick_right, kDefaultKeybindRStickRight, "Input/Keybinds/Controller",
                      "Right stick right");
REXCVAR_DEFINE_STRING(keybind_rstick_press, kDefaultKeybindRStickPress, "Input/Keybinds/Controller",
                      "Right stick press (Camera)");
REXCVAR_DEFINE_STRING(keybind_dpad_up, kDefaultKeybindDpadUp, "Input/Keybinds/Controller",
                      "D-pad up (Enter event / Safe House)");
REXCVAR_DEFINE_STRING(keybind_dpad_down, kDefaultKeybindDpadDown, "Input/Keybinds/Controller",
                      "D-pad down (Blacklist)");
REXCVAR_DEFINE_STRING(keybind_dpad_left, kDefaultKeybindDpadLeft, "Input/Keybinds/Controller",
                      "D-pad left (World map)");
REXCVAR_DEFINE_STRING(keybind_dpad_right, kDefaultKeybindDpadRight, "Input/Keybinds/Controller",
                      "D-pad right (SMS)");
REXCVAR_DEFINE_STRING(keybind_back, kDefaultKeybindBack, "Input/Keybinds/Controller",
                      "Back button (Reset car)");
REXCVAR_DEFINE_STRING(keybind_start, kDefaultKeybindStart, "Input/Keybinds/Controller",
                      "Start button (Pause in-game)");
REXCVAR_DEFINE_STRING(keybind_guide, "", "Input/Keybinds/Controller", "Guide button");

namespace rex::input::mnk {

namespace {

// A single device, so its handle is a constant.
constexpr rex::input::DeviceId kMnkDevice = static_cast<rex::input::DeviceId>(0x4D4E4B00);

// Bind values are a comma-separated list of alternatives, each optionally
// carrying modifier prefixes: "Q,I" or "Shift+W". Modifier matching is exact,
// so "Up" stays silent while Shift is held and "Shift+Up" stays silent without
// it. That is what lets the D-pad share the arrow keys. A consequence is
// that binding a bare modifier name ("Shift") can never fire, since holding it
// makes the live mask non-zero while the bind wants zero.
constexpr uint8_t kModShift = 1u << 0;
constexpr uint8_t kModCtrl = 1u << 1;
constexpr uint8_t kModAlt = 1u << 2;

uint8_t LiveModifiers(const bool (&key_down)[256]) {
  uint8_t mods = 0;
  if (key_down[static_cast<uint16_t>(rex::ui::VirtualKey::kShift)])
    mods |= kModShift;
  if (key_down[static_cast<uint16_t>(rex::ui::VirtualKey::kControl)])
    mods |= kModCtrl;
  if (key_down[static_cast<uint16_t>(rex::ui::VirtualKey::kMenu)])
    mods |= kModAlt;
  return mods;
}

// Strips leading modifier prefixes off 'token', advancing it to the bare key
// name and returning the mask they require.
uint8_t TakeModifiers(std::string_view& token) {
  uint8_t mods = 0;
  for (;;) {
    size_t plus = token.find('+');
    if (plus == std::string_view::npos || plus == 0) {
      break;
    }
    std::string_view head = token.substr(0, plus);
    uint8_t bit = 0;
    if (head == "Shift") {
      bit = kModShift;
    } else if (head == "Ctrl" || head == "Control") {
      bit = kModCtrl;
    } else if (head == "Alt") {
      bit = kModAlt;
    } else {
      break;
    }
    mods |= bit;
    token.remove_prefix(plus + 1);
  }
  return mods;
}

std::string_view TrimSpaces(std::string_view s) {
  while (!s.empty() && s.front() == ' ') {
    s.remove_prefix(1);
  }
  while (!s.empty() && s.back() == ' ') {
    s.remove_suffix(1);
  }
  return s;
}

bool TokenPressed(const bool (&key_down)[256], std::string_view token, uint8_t live_mods) {
  uint8_t want = TakeModifiers(token);
  rex::ui::VirtualKey vk = rex::ui::ParseVirtualKey(token);
  if (vk == rex::ui::VirtualKey::kNone) {
    return false;
  }
  uint16_t idx = static_cast<uint16_t>(vk);
  if (idx >= 256 || !key_down[idx]) {
    return false;
  }
  // Explicit modifier chords (e.g. "Shift+Up") require those modifiers held;
  // bare keys (including bare Shift/Control/Alt for Nitrous/Speedbreaker) can
  // combine freely while driving (e.g. holding W + Shift simultaneously).
  if (want != 0) {
    return (live_mods & want) == want;
  }
  return true;
}

std::atomic<bool> mouse_look_active{true};
std::atomic<uint8_t> input_context{static_cast<uint8_t>(InputContext::kMenu)};

struct PadKeystrokeBit {
  uint32_t mask;
  uint16_t vk_pad;
};

constexpr PadKeystrokeBit kPadKeystrokeBits[] = {
    {X_INPUT_GAMEPAD_A, 0x5800},
    {X_INPUT_GAMEPAD_B, 0x5801},
    {X_INPUT_GAMEPAD_X, 0x5802},
    {X_INPUT_GAMEPAD_Y, 0x5803},
    {X_INPUT_GAMEPAD_RIGHT_SHOULDER, 0x5804},
    {X_INPUT_GAMEPAD_LEFT_SHOULDER, 0x5805},
    {1u << 16, 0x5806},  // LT
    {1u << 17, 0x5807},  // RT
    {X_INPUT_GAMEPAD_DPAD_UP, 0x5810},
    {X_INPUT_GAMEPAD_DPAD_DOWN, 0x5811},
    {X_INPUT_GAMEPAD_DPAD_LEFT, 0x5812},
    {X_INPUT_GAMEPAD_DPAD_RIGHT, 0x5813},
    {X_INPUT_GAMEPAD_START, 0x5814},
    {X_INPUT_GAMEPAD_BACK, 0x5815},
    {1u << 18, 0x5820},  // LTHUMB_UP
    {1u << 19, 0x5821},  // LTHUMB_DOWN
    {1u << 20, 0x5822},  // LTHUMB_RIGHT
    {1u << 21, 0x5823},  // LTHUMB_LEFT
};

}  // namespace

void SetMouseLookActive(bool active) {
  mouse_look_active.store(active, std::memory_order_relaxed);
}

bool IsMouseLookActive() {
  return mouse_look_active.load(std::memory_order_relaxed);
}

void SetInputContext(InputContext ctx) {
  input_context.store(static_cast<uint8_t>(ctx), std::memory_order_relaxed);
}

InputContext GetInputContext() {
  return static_cast<InputContext>(input_context.load(std::memory_order_relaxed));
}

using rex::ui::VirtualKey;

MnkInputDriver::MnkInputDriver(rex::ui::Window* window, size_t window_z_order)
    : InputDriver(window, window_z_order) {}

MnkInputDriver::~MnkInputDriver() {
  // Detach handled by OnClosing; if window outlives the driver, clean up here.
  DetachFromWindow();
}

X_STATUS MnkInputDriver::Setup() {
  return X_STATUS_SUCCESS;
}

void MnkInputDriver::OnWindowAvailable(rex::ui::Window* window) {
  if (window) {
    {
      std::lock_guard lock(state_mutex_);
      attached_window_ = window;
    }
    window->AddInputListener(this, window_z_order());
    window->AddListener(this);
  }
}

void MnkInputDriver::OnClosing(rex::ui::UIEvent&) {
  DetachFromWindow();
}

void MnkInputDriver::DetachFromWindow() {
  rex::ui::Window* window = attached_window_;
  if (!window) {
    return;
  }
  window->app_context().CallInUIThreadSynchronous([this, window] {
    // Detach first so nothing new is queued, then run out what already was.
    {
      std::lock_guard lock(state_mutex_);
      attached_window_ = nullptr;
    }
    if (mouse_capture_update_queued_.load(std::memory_order_relaxed)) {
      window->app_context().ExecutePendingFunctionsFromUIThread();
    }
    ReleaseMouseCaptureFromUIThread(window);
    window->RemoveInputListener(this);
    window->RemoveListener(this);
  });
}

bool MnkInputDriver::IsEnabled() const {
  return REXCVAR_GET(mnk_mode);
}

static bool IsBindPressed(const bool (&key_down)[256], const std::string& cvar_val) {
  const uint8_t live_mods = LiveModifiers(key_down);
  std::string_view rest(cvar_val);
  while (!rest.empty()) {
    size_t comma = rest.find(',');
    std::string_view token = rest.substr(0, comma);
    if (comma == std::string_view::npos) {
      rest = std::string_view();
    } else {
      rest.remove_prefix(comma + 1);
    }
    token = TrimSpaces(token);
    if (!token.empty() && TokenPressed(key_down, token, live_mods)) {
      return true;
    }
  }
  return false;
}

void MnkInputDriver::EnumerateDevices(std::vector<DeviceInfo>& out) {
  // Disabled means no device at all, so it never occupies a guest user slot.
  if (!IsEnabled()) {
    return;
  }
  DeviceInfo info;
  info.id = kMnkDevice;
  info.name = "Keyboard and Mouse";
  info.synthetic = true;
  info.prompt_device = PromptDevice::kKeyboard;
  out.push_back(info);
}

X_RESULT MnkInputDriver::GetDeviceCapabilities(DeviceId id, uint32_t flags,
                                               X_INPUT_CAPABILITIES* out_caps) {
  if (!IsEnabled() || id != kMnkDevice) {
    return X_ERROR_DEVICE_NOT_CONNECTED;
  }
  if (out_caps) {
    std::memset(out_caps, 0, sizeof(*out_caps));
    out_caps->type = 0x01;
    out_caps->sub_type = 0x01;
    out_caps->flags = 0;
    out_caps->gamepad.buttons = 0xFFFF;
    out_caps->gamepad.left_trigger = 0xFF;
    out_caps->gamepad.right_trigger = 0xFF;
    out_caps->gamepad.thumb_lx = static_cast<int16_t>(0x7FFF);
    out_caps->gamepad.thumb_ly = static_cast<int16_t>(0x7FFF);
    out_caps->gamepad.thumb_rx = static_cast<int16_t>(0x7FFF);
    out_caps->gamepad.thumb_ry = static_cast<int16_t>(0x7FFF);
    out_caps->vibration.left_motor_speed = 0xFFFF;
    out_caps->vibration.right_motor_speed = 0xFFFF;
  }
  return X_ERROR_SUCCESS;
}

X_RESULT MnkInputDriver::GetDeviceState(DeviceId id, X_INPUT_STATE* out_state) {
  if (!IsEnabled() || id != kMnkDevice) {
    return X_ERROR_DEVICE_NOT_CONNECTED;
  }

  // Mouse look is opt in. Without this gate, keyboard input alone would hide
  // and lock the cursor, breaking the ImGui overlays.
  QueueMouseCaptureUpdate(IsEnabled() && REXCVAR_GET(mnk_mouse) && IsMouseLookActive() &&
                          has_focus_ && is_active());

  if (!is_active() || !has_focus_) {
    if (out_state) {
      std::memset(out_state, 0, sizeof(*out_state));
      out_state->packet_number = packet_number_;
    }
    return X_ERROR_SUCCESS;
  }

  std::lock_guard lock(state_mutex_);

  const bool menu_mode =
      REXCVAR_GET(mnk_context_menu_keys) && GetInputContext() == InputContext::kMenu;

  const std::string bind_a = REXCVAR_GET(keybind_a);
  const std::string bind_b = REXCVAR_GET(keybind_b);
  const std::string bind_x = REXCVAR_GET(keybind_x);
  const std::string bind_start = REXCVAR_GET(keybind_start);
  const std::string bind_lt = REXCVAR_GET(keybind_left_trigger);
  const std::string bind_rt = REXCVAR_GET(keybind_right_trigger);

  uint16_t buttons = 0;
  // In menu mode (when using defaults), PC-standard navigation keys stay cleanly
  // separated from driving keys: Enter = Select/Advance (A), Esc = Go Back (B),
  // Backspace = Delete (X), and LT/RT are suppressed so W/S only navigate menus.
  // In driving mode, Esc = Pause (Start), Space = Handbrake (A), Shift = Nitro (B),
  // Ctrl = Speedbreaker (X), while Enter/Backspace still work in the Pause overlay.
  if (menu_mode && bind_a == kDefaultKeybindA) {
    if (IsBindPressed(key_down_, "Return,NumpadEnter"))
      buttons |= X_INPUT_GAMEPAD_A;
  } else if (IsBindPressed(key_down_, bind_a)) {
    buttons |= X_INPUT_GAMEPAD_A;
  }

  if (menu_mode && bind_b == kDefaultKeybindB) {
    if (IsBindPressed(key_down_, "Escape"))
      buttons |= X_INPUT_GAMEPAD_B;
  } else if (IsBindPressed(key_down_, bind_b)) {
    buttons |= X_INPUT_GAMEPAD_B;
  }

  if (menu_mode && bind_x == kDefaultKeybindX) {
    if (IsBindPressed(key_down_, "Backspace"))
      buttons |= X_INPUT_GAMEPAD_X;
  } else if (IsBindPressed(key_down_, bind_x)) {
    buttons |= X_INPUT_GAMEPAD_X;
  }

  if (IsBindPressed(key_down_, REXCVAR_GET(keybind_y)))
    buttons |= X_INPUT_GAMEPAD_Y;
  if (IsBindPressed(key_down_, REXCVAR_GET(keybind_left_shoulder)))
    buttons |= X_INPUT_GAMEPAD_LEFT_SHOULDER;
  if (IsBindPressed(key_down_, REXCVAR_GET(keybind_right_shoulder)))
    buttons |= X_INPUT_GAMEPAD_RIGHT_SHOULDER;
  if (IsBindPressed(key_down_, REXCVAR_GET(keybind_lstick_press)))
    buttons |= X_INPUT_GAMEPAD_LEFT_THUMB;
  if (IsBindPressed(key_down_, REXCVAR_GET(keybind_rstick_press)))
    buttons |= X_INPUT_GAMEPAD_RIGHT_THUMB;
  if (IsBindPressed(key_down_, REXCVAR_GET(keybind_back)))
    buttons |= X_INPUT_GAMEPAD_BACK;

  if (menu_mode && bind_start == kDefaultKeybindStart) {
    // Esc is routed to B (Go Back) in frontend menus; Start stays reserved for
    // in-game Pause unless the user assigns a custom keybind_start.
  } else if (IsBindPressed(key_down_, bind_start)) {
    buttons |= X_INPUT_GAMEPAD_START;
  }

  if (IsBindPressed(key_down_, REXCVAR_GET(keybind_guide)))
    buttons |= X_INPUT_GAMEPAD_GUIDE;
  if (IsBindPressed(key_down_, REXCVAR_GET(keybind_dpad_up)))
    buttons |= X_INPUT_GAMEPAD_DPAD_UP;
  if (IsBindPressed(key_down_, REXCVAR_GET(keybind_dpad_down)))
    buttons |= X_INPUT_GAMEPAD_DPAD_DOWN;
  if (IsBindPressed(key_down_, REXCVAR_GET(keybind_dpad_left)))
    buttons |= X_INPUT_GAMEPAD_DPAD_LEFT;
  if (IsBindPressed(key_down_, REXCVAR_GET(keybind_dpad_right)))
    buttons |= X_INPUT_GAMEPAD_DPAD_RIGHT;

  uint8_t lt = 0;
  uint8_t rt = 0;
  if (!(menu_mode && bind_lt == kDefaultKeybindLT)) {
    lt = IsBindPressed(key_down_, bind_lt) ? 0xFF : 0;
  }
  if (!(menu_mode && bind_rt == kDefaultKeybindRT)) {
    rt = IsBindPressed(key_down_, bind_rt) ? 0xFF : 0;
  }

  int32_t lx = 0;
  int32_t ly = 0;
  if (IsBindPressed(key_down_, REXCVAR_GET(keybind_lstick_left)))
    lx -= INT16_MAX;
  if (IsBindPressed(key_down_, REXCVAR_GET(keybind_lstick_right)))
    lx += INT16_MAX;
  if (IsBindPressed(key_down_, REXCVAR_GET(keybind_lstick_up)))
    ly += INT16_MAX;
  if (IsBindPressed(key_down_, REXCVAR_GET(keybind_lstick_down)))
    ly -= INT16_MAX;

  uint32_t pad_mask = buttons;
  if (lt > 0) pad_mask |= (1u << 16);
  if (rt > 0) pad_mask |= (1u << 17);
  if (ly > 0) pad_mask |= (1u << 18);
  if (ly < 0) pad_mask |= (1u << 19);
  if (lx > 0) pad_mask |= (1u << 20);
  if (lx < 0) pad_mask |= (1u << 21);
  const uint32_t changed = pad_mask ^ prev_pad_mask_;
  if (changed != 0) {
    for (const auto& entry : kPadKeystrokeBits) {
      if ((changed & entry.mask) != 0 && keystroke_queue_.size() < 64) {
        EnqueueKeystroke(entry.vk_pad, (pad_mask & entry.mask) != 0);
      }
    }
    prev_pad_mask_ = pad_mask;
  }

  int32_t rx = 0;
  int32_t ry = 0;
  if (IsBindPressed(key_down_, REXCVAR_GET(keybind_rstick_left)))
    rx -= INT16_MAX;
  if (IsBindPressed(key_down_, REXCVAR_GET(keybind_rstick_right)))
    rx += INT16_MAX;
  if (IsBindPressed(key_down_, REXCVAR_GET(keybind_rstick_up)))
    ry += INT16_MAX;
  if (IsBindPressed(key_down_, REXCVAR_GET(keybind_rstick_down)))
    ry -= INT16_MAX;

  if (REXCVAR_GET(mnk_mouse) && IsMouseLookActive()) {
    double sensitivity = REXCVAR_GET(mnk_sensitivity);
    constexpr double kBaseScale = 200.0;
    rx += static_cast<int32_t>(double(mouse_dx_) * sensitivity * kBaseScale);
    ry += static_cast<int32_t>(double(-mouse_dy_) * sensitivity * kBaseScale);
  }
  // Drained unconditionally: deltas keep accumulating in OnMouseMove while the
  // mouse is off, and toggling it on would otherwise dump the whole backlog
  // into one frame as a camera snap.
  mouse_dx_ = 0.0f;
  mouse_dy_ = 0.0f;

  auto clamp16 = [](int32_t v) -> int16_t {
    return static_cast<int16_t>(std::clamp(v, (int32_t)INT16_MIN, (int32_t)INT16_MAX));
  };

  packet_number_++;

  if (out_state) {
    out_state->packet_number = packet_number_;
    out_state->gamepad.buttons = buttons;
    out_state->gamepad.left_trigger = lt;
    out_state->gamepad.right_trigger = rt;
    out_state->gamepad.thumb_lx = clamp16(lx);
    out_state->gamepad.thumb_ly = clamp16(ly);
    out_state->gamepad.thumb_rx = clamp16(rx);
    out_state->gamepad.thumb_ry = clamp16(ry);
  }
  return X_ERROR_SUCCESS;
}

X_RESULT MnkInputDriver::SetDeviceVibration(DeviceId id, X_INPUT_VIBRATION* vibration) {
  if (!IsEnabled() || id != kMnkDevice) {
    return X_ERROR_DEVICE_NOT_CONNECTED;
  }
  return X_ERROR_SUCCESS;
}

X_RESULT MnkInputDriver::GetDeviceKeystroke(DeviceId id, uint32_t flags,
                                            X_INPUT_KEYSTROKE* out_keystroke) {
  if (!IsEnabled() || id != kMnkDevice) {
    return X_ERROR_DEVICE_NOT_CONNECTED;
  }
  std::lock_guard lock(state_mutex_);
  if (keystroke_queue_.empty()) {
    return X_ERROR_EMPTY;
  }
  if (out_keystroke) {
    *out_keystroke = keystroke_queue_.front();
  }
  keystroke_queue_.pop();
  return X_ERROR_SUCCESS;
}

void MnkInputDriver::EnqueueKeystroke(uint16_t vk_pad, bool down) {
  X_INPUT_KEYSTROKE ks = {};
  ks.virtual_key = vk_pad;
  ks.unicode = 0;
  ks.flags = down ? X_INPUT_KEYSTROKE_KEYDOWN : X_INPUT_KEYSTROKE_KEYUP;
  // InputSystem stamps the guest user this device is assigned to.
  ks.user_index = 0;
  ks.hid_code = 0;
  keystroke_queue_.push(ks);
}

void MnkInputDriver::QueueMouseCaptureUpdate(bool should_capture) {
  mouse_capture_requested_.store(should_capture, std::memory_order_relaxed);
  const int8_t desired = should_capture ? 1 : 0;
  if (mouse_capture_last_queued_.load(std::memory_order_relaxed) == desired) {
    return;
  }
  bool already_queued = false;
  if (!mouse_capture_update_queued_.compare_exchange_strong(already_queued, true)) {
    return;
  }
  rex::ui::WindowedAppContext* app_ctx = nullptr;
  {
    std::lock_guard lock(state_mutex_);
    if (attached_window_) {
      app_ctx = &attached_window_->app_context();
    }
  }
  if (!app_ctx) {
    mouse_capture_update_queued_.store(false, std::memory_order_relaxed);
    return;
  }
  mouse_capture_last_queued_.store(desired, std::memory_order_relaxed);
  // Call outside state_mutex_: CallInUIThreadDeferred calls SDL_PushEvent,
  // which acquires SDL's internal event lock and must not invert lock order
  // with UI-thread callbacks such as OnLostFocus.
  app_ctx->CallInUIThreadDeferred([this] {
    mouse_capture_update_queued_.store(false, std::memory_order_relaxed);
    ApplyMouseCaptureFromUIThread();
  });
}

void MnkInputDriver::ApplyMouseCaptureFromUIThread() {
  rex::ui::Window* window = attached_window_;
  if (!window) {
    return;
  }
  bool should_capture = mouse_capture_requested_.load(std::memory_order_relaxed);
  if (should_capture == mouse_captured_) {
    return;
  }
  if (!should_capture) {
    ReleaseMouseCaptureFromUIThread(window);
    return;
  }
  mouse_captured_ = true;
  precapture_cursor_visibility_ = window->GetCursorVisibility();
  window->SetCursorVisibility(rex::ui::Window::CursorVisibility::kHidden);
  window->CaptureMouse();
  relative_mouse_mode_ = window->SetRelativeMouseMode(true);
  if (!relative_mouse_mode_) {
    REXLOG_WARN("Pointer lock unavailable, mouse look falls back to recentering the cursor");
  }
  // Reset deltas to avoid a spike on capture start
  std::lock_guard lock(state_mutex_);
  mouse_dx_ = 0.0f;
  mouse_dy_ = 0.0f;
}

void MnkInputDriver::ReleaseMouseCaptureFromUIThread(rex::ui::Window* window) {
  if (!mouse_captured_) {
    return;
  }
  mouse_captured_ = false;
  window->SetCursorVisibility(precapture_cursor_visibility_);
  window->SetRelativeMouseMode(false);
  relative_mouse_mode_ = false;
  window->ReleaseMouse();
}

void MnkInputDriver::RecenterCursorFromUIThread(int32_t x, int32_t y) {
  rex::ui::Window* window = attached_window_;
  if (!window) {
    return;
  }
  int32_t width = int32_t(window->GetActualPhysicalWidth());
  int32_t height = int32_t(window->GetActualPhysicalHeight());
  if (width <= 0 || height <= 0) {
    return;
  }
  // Only once the pointer has drifted well off the middle, to keep warps rare.
  if (std::abs(x - width / 2) < width / 4 && std::abs(y - height / 2) < height / 4) {
    return;
  }
  int32_t center_x = 0;
  int32_t center_y = 0;
  if (window->WarpMouseToCenter(center_x, center_y)) {
    prev_mouse_x_ = center_x;
    prev_mouse_y_ = center_y;
  }
}

void MnkInputDriver::SetKeyState(uint16_t vk, bool down) {
  if (vk < 256) {
    key_down_[vk] = down;
  }
}

void MnkInputDriver::OnKeyDown(rex::ui::KeyEvent& e) {
  if (!IsEnabled() || !has_focus_)
    return;
  uint16_t vk = static_cast<uint16_t>(e.virtual_key());
  {
    std::lock_guard lock(state_mutex_);
    SetKeyState(vk, true);
  }
  // Ignore overlay/debug hotkeys (F1..F12, PrintScreen) so opening overlays
  // does not flip gamepad prompts to keyboard.
  if (vk < 0x70 || vk > 0x7B) {
    NotifyPromptDeviceActivity(PromptDevice::kKeyboard);
  }
}

void MnkInputDriver::OnKeyUp(rex::ui::KeyEvent& e) {
  if (!IsEnabled())
    return;
  std::lock_guard lock(state_mutex_);
  uint16_t vk = static_cast<uint16_t>(e.virtual_key());
  SetKeyState(vk, false);
}

void MnkInputDriver::OnMouseDown(rex::ui::MouseEvent& e) {
  if (!IsEnabled() || !has_focus_)
    return;
  {
    std::lock_guard lock(state_mutex_);
    switch (e.button()) {
      case rex::ui::MouseEvent::Button::kLeft:
        SetKeyState(static_cast<uint16_t>(VirtualKey::kLButton), true);
        break;
      case rex::ui::MouseEvent::Button::kRight:
        SetKeyState(static_cast<uint16_t>(VirtualKey::kRButton), true);
        break;
      case rex::ui::MouseEvent::Button::kMiddle:
        SetKeyState(static_cast<uint16_t>(VirtualKey::kMButton), true);
        break;
      default:
        break;
    }
  }
  NotifyPromptDeviceActivity(PromptDevice::kKeyboard);
}

void MnkInputDriver::OnMouseUp(rex::ui::MouseEvent& e) {
  if (!IsEnabled())
    return;
  std::lock_guard lock(state_mutex_);
  switch (e.button()) {
    case rex::ui::MouseEvent::Button::kLeft:
      SetKeyState(static_cast<uint16_t>(VirtualKey::kLButton), false);
      break;
    case rex::ui::MouseEvent::Button::kRight:
      SetKeyState(static_cast<uint16_t>(VirtualKey::kRButton), false);
      break;
    case rex::ui::MouseEvent::Button::kMiddle:
      SetKeyState(static_cast<uint16_t>(VirtualKey::kMButton), false);
      break;
    default:
      break;
  }
}

void MnkInputDriver::OnMouseMove(rex::ui::MouseEvent& e) {
  if (!IsEnabled() || !has_focus_)
    return;
  int32_t x = e.x();
  int32_t y = e.y();
  {
    std::lock_guard lock(state_mutex_);
    if (relative_mouse_mode_) {
      // The pointer is locked, so the absolute position no longer moves.
      mouse_dx_ += e.dx();
      mouse_dy_ += e.dy();
    } else {
      mouse_dx_ += float(x - prev_mouse_x_);
      mouse_dy_ += float(y - prev_mouse_y_);
    }
  }
  prev_mouse_x_ = x;
  prev_mouse_y_ = y;
  // Without a pointer lock the cursor still has to be kept off the edges.
  if (mouse_captured_ && !relative_mouse_mode_) {
    RecenterCursorFromUIThread(x, y);
  }
}

void MnkInputDriver::OnLostFocus(rex::ui::UISetupEvent&) {
  has_focus_ = false;
  // Withdraw the request too, or an update queued before the focus loss grabs
  // the cursor straight back.
  mouse_capture_requested_.store(false, std::memory_order_relaxed);
  mouse_capture_last_queued_.store(0, std::memory_order_relaxed);
  {
    std::lock_guard lock(state_mutex_);
    std::memset(key_down_, 0, sizeof(key_down_));
    prev_pad_mask_ = 0;
    while (!keystroke_queue_.empty()) {
      keystroke_queue_.pop();
    }
    mouse_dx_ = 0.0f;
    mouse_dy_ = 0.0f;
  }
  if (attached_window_) {
    ReleaseMouseCaptureFromUIThread(attached_window_);
  }
}

void MnkInputDriver::OnGotFocus(rex::ui::UISetupEvent&) {
  has_focus_ = true;
}

}  // namespace rex::input::mnk
