/**
 * @file        input/device_assignment.cpp
 * @brief       Policies assigning input devices to guest user indices.
 *
 * @copyright   Copyright (c) 2026 Tom Clay <tomc@tctechstuff.com>
 *              All rights reserved.
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 */

#include <rex/cvar.h>
#include <rex/input/device_assignment.h>

#include <atomic>
#include <string>

REXCVAR_DEFINE_STRING(
    nfsmw_jugador2, "auto", "Input",
    "Asignacion de mando para Jugador 2 (pantalla dividida): "
    "auto (mando 2 -> J2), pad2 (mando 2 -> J2), o mando1 (teclado -> J1, primer mando -> J2)")
    .allowed({"auto", "pad2", "mando1"});

namespace rex::input {

namespace {

bool ShiftFirstPadToPlayer2() {
  static std::atomic<bool> initialized{false};
  static std::atomic<bool> shift{false};
  if (!initialized.exchange(true, std::memory_order_acq_rel)) {
    shift.store(REXCVAR_GET(nfsmw_jugador2) == "mando1", std::memory_order_relaxed);
    rex::cvar::RegisterChangeCallback("nfsmw_jugador2", [](std::string_view, std::string_view v) {
      shift.store(v == "mando1", std::memory_order_relaxed);
    });
  }
  return shift.load(std::memory_order_relaxed);
}

}  // namespace

void SlotAssignment::Rebuild(bool shift_pad_to_p2) const {
  last_shift_pad_to_p2_ = shift_pad_to_p2;
  for (auto& user : users_) {
    user.clear();
  }

  // Key off the ordinal rather than list position, so unplugging pad one does
  // not promote pad two to player one.
  // In "mando1" split-screen mode, synthetic devices (keyboard/mouse) stay on Player 1 (slot 0)
  // while physical gamepads shift by +1 so the first gamepad controls Player 2 (slot 1).
  for (const auto& device : last_devices_) {
    if (device.synthetic) {
      users_[0].push_back(device.id);
    } else {
      const uint32_t slot = shift_pad_to_p2 ? (device.ordinal + 1u) : device.ordinal;
      if (slot < kMaxGuestUsers) {
        users_[slot].push_back(device.id);
      }
    }
  }
}

void SlotAssignment::OnDevicesChanged(const std::vector<DeviceInfo>& devices) {
  last_devices_ = devices;
  Rebuild(ShiftFirstPadToPlayer2());
}

void SlotAssignment::DevicesForUser(uint32_t user_index, std::vector<DeviceId>& out) const {
  out.clear();
  if (user_index >= kMaxGuestUsers) {
    return;
  }
  const bool shift = ShiftFirstPadToPlayer2();
  if (shift != last_shift_pad_to_p2_) {
    Rebuild(shift);
  }
  out = users_[user_index];
}

void SharedAssignment::OnDevicesChanged(const std::vector<DeviceInfo>& devices) {
  user0_.clear();
  user0_.reserve(devices.size());
  for (const auto& device : devices) {
    user0_.push_back(device.id);
  }
}

void SharedAssignment::DevicesForUser(uint32_t user_index, std::vector<DeviceId>& out) const {
  out.clear();
  if (user_index != 0) {
    return;
  }
  out = user0_;
}

}  // namespace rex::input
