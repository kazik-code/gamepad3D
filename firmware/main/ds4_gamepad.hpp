/**
 * @file ds4_gamepad.hpp
 * @brief Public C++ API for the DualShock 4 USB HID gamepad interface.
 *
 * @details
 * Exposes strongly typed input state (`ds4::Buttons`, `ds4::State`) and the
 * `ds4::Gamepad` driver wrapper without leaking TinyUSB headers or raw USB
 * report descriptors into application code.
 *
 * Hardware notes:
 * - No touchpad is present on this hardware; touchpad fields are omitted from
 *   the public API while the underlying wire protocol keeps those bits zeroed.
 * - `Buttons::home` maps to the DS4 PS/Home button bit (bit 0). Deep-sleep
 *   wakeup handling is intentionally outside the scope of this USB layer.
 */

#pragma once

#include <cstdint>

#include "esp_err.h"

namespace ds4 {

/**
 * @brief Maximum battery level accepted by the DualShock 4 USB status byte.
 *
 * @details Valid levels are `0..11`. Values above this constant are clamped
 * internally when packing the HID input report.
 */
inline constexpr uint8_t kMaxBatteryLevel = 11;

/**
 * @brief Digital button states for the custom gamepad.
 *
 * @details
 * Contains all 17 physical digital buttons exposed to the application. D-pad
 * directions are represented directly as booleans and encoded into the 4-bit
 * DS4 Hat Switch inside `Gamepad::send()` using SOCD neutral resolution
 * (opposing directions cancel each other out).
 */
struct Buttons {
    // D-pad (4)
    bool up = false;    ///< D-pad Up direction.
    bool down = false;  ///< D-pad Down direction.
    bool left = false;  ///< D-pad Left direction.
    bool right = false; ///< D-pad Right direction.

    // Face buttons (4)
    bool square = false;   ///< Square (left face button).
    bool cross = false;    ///< Cross (bottom face button).
    bool circle = false;   ///< Circle (right face button).
    bool triangle = false; ///< Triangle (top face button).

    // Shoulders and digital trigger bits (4)
    bool l1 = false; ///< Left bumper (L1).
    bool r1 = false; ///< Right bumper (R1).
    bool l2 = false; ///< Left trigger digital press bit (L2).
    bool r2 = false; ///< Right trigger digital press bit (R2).

    // System and stick clicks (5)
    bool share = false;   ///< Share button.
    bool options = false; ///< Options button.
    bool l3 = false;      ///< Left analog stick click (L3).
    bool r3 = false;      ///< Right analog stick click (R3).
    bool home = false;    ///< Home button (maps to DS4 PS/Home bit 0; deep-sleep wake is handled outside USB).
};

/**
 * @brief Complete logical input snapshot sent as a DS4 USB HID input report.
 *
 * @details
 * Default initialization (`ds4::State state{};`) produces a neutral controller
 * state: centered sticks (`0`), released triggers (`0`), no buttons pressed,
 * full battery (`kMaxBatteryLevel`), and USB power reported as plugged in.
 */
struct State {
    // Analog sticks: signed -128..127 (0 = center).
    // Mapped to wire format 0x00..0xFF (0x80 = center) inside Gamepad::send().
    int8_t lx = 0; ///< Left stick X axis (-128 = left, 0 = center, 127 = right).
    int8_t ly = 0; ///< Left stick Y axis (-128 = up, 0 = center, 127 = down).
    int8_t rx = 0; ///< Right stick X axis (-128 = left, 0 = center, 127 = right).
    int8_t ry = 0; ///< Right stick Y axis (-128 = up, 0 = center, 127 = down).

    // Analog triggers: unsigned 0..255 (0 = released, 255 = fully pressed).
    uint8_t l2_trigger = 0; ///< Left analog trigger (L2) value.
    uint8_t r2_trigger = 0; ///< Right analog trigger (R2) value.

    Buttons buttons{}; ///< Digital button states (D-pad, face, shoulder, system).

    uint8_t battery_level = kMaxBatteryLevel; ///< Reported battery level (0..11, clamped internally).
    bool usb_plugged = true;                  ///< Reported USB cable/charging status.

    /**
     * @brief Sets the analog L2 trigger value and updates its digital bit.
     *
     * @param value Analog trigger reading in range `0..255`.
     * @param digital_threshold Minimum value that asserts `buttons.l2`.
     */
    constexpr void set_l2(uint8_t value, uint8_t digital_threshold = 1) noexcept
    {
        l2_trigger = value;
        buttons.l2 = (value >= digital_threshold);
    }

    /**
     * @brief Sets the analog R2 trigger value and updates its digital bit.
     *
     * @param value Analog trigger reading in range `0..255`.
     * @param digital_threshold Minimum value that asserts `buttons.r2`.
     */
    constexpr void set_r2(uint8_t value, uint8_t digital_threshold = 1) noexcept
    {
        r2_trigger = value;
        buttons.r2 = (value >= digital_threshold);
    }

    /**
     * @brief Resets all axes, triggers, buttons, and telemetry to neutral defaults.
     */
    constexpr void reset() noexcept
    {
        *this = State{};
    }
};

/**
 * @brief Thin wrapper around the TinyUSB DualShock 4 HID device interface.
 *
 * @details
 * Owns no background FreeRTOS tasks or mutexes. The caller drives report
 * timing explicitly by calling `send()` from its own loop or task.
 *
 * @note Only one instance should be initialized, matching the single USB OTG
 *       device peripheral managed by TinyUSB.
 */
class Gamepad {
public:
    Gamepad() = default;

    Gamepad(const Gamepad &) = delete;
    Gamepad &operator=(const Gamepad &) = delete;
    Gamepad(Gamepad &&) = delete;
    Gamepad &operator=(Gamepad &&) = delete;

    /**
     * @brief Installs the TinyUSB driver with DualShock 4 USB/HID descriptors.
     *
     * @return `ESP_OK` on success, `ESP_ERR_INVALID_STATE` if already initialized,
     *         or the underlying ESP-IDF error code returned by TinyUSB.
     */
    esp_err_t init() noexcept;

    /**
     * @brief Checks whether the USB host has mounted the gamepad device.
     *
     * @return `true` if initialized and currently mounted by the host.
     */
    bool is_mounted() const noexcept;

    /**
     * @brief Checks whether the HID IN endpoint is ready for the next report.
     *
     * @return `true` if initialized, mounted, and ready to accept an input report.
     */
    bool is_ready() const noexcept;

    /**
     * @brief Encodes and transmits a DualShock 4 input report (`0x01`).
     *
     * @details
     * Converts signed stick values to unsigned DS4 wire format, encodes the
     * D-pad booleans into the 4-bit Hat Switch (with SOCD neutral resolution),
     * packs digital buttons and battery telemetry, and increments the 6-bit
     * rolling packet counter when submission succeeds.
     *
     * @param state Logical gamepad state to send.
     * @return `true` if the report was queued successfully, `false` if the
     *         driver is not ready or TinyUSB rejected the transfer.
     */
    bool send(const State &state) noexcept;

private:
    bool initialized_ = false;
    uint8_t report_counter_ = 0;
};

} // namespace ds4
