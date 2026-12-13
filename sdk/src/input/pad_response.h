#pragma once
#include <algorithm>
#include <cmath>
#include <rex/cvar.h>

REXCVAR_DECLARE(int32_t, pad_stick_deadzone);
REXCVAR_DECLARE(int32_t, pad_trigger_deadzone);
REXCVAR_DECLARE(int32_t, pad_stick_gain);
REXCVAR_DECLARE(int32_t, pad_trigger_gain);

namespace rex::input {
// Operate on a copy of the physical pad, before merging keyboard and wheel input.
template <typename Pad>
void ApplyPadResponse(Pad& pad) {
  const int dz = REXCVAR_GET(pad_stick_deadzone), gain = REXCVAR_GET(pad_stick_gain);
  if (dz || gain != 100) {
    auto stick = [&](auto& x, auto& y) {
      const float len = std::hypot(float(x), float(y));
      const float dead = dz * 327.67f;
      const float scale = len <= dead ? 0.f : (len - dead) * gain / ((100 - dz) * len);
      auto axis = [&](float a) { return int16_t(std::clamp(std::round(a * scale), -32768.f, 32767.f)); };
      x = axis(float(x));
      y = axis(float(y));
    };
    stick(pad.thumb_lx, pad.thumb_ly);
    stick(pad.thumb_rx, pad.thumb_ry);
  }
  const int td = REXCVAR_GET(pad_trigger_deadzone), tg = REXCVAR_GET(pad_trigger_gain);
  auto trigger = [&](int v) { return uint8_t(std::clamp((v * 100 - td * 255) * tg / ((100 - td) * 100), 0, 255)); };
  pad.left_trigger = trigger(pad.left_trigger);
  pad.right_trigger = trigger(pad.right_trigger);
}
}  // namespace rex::input
