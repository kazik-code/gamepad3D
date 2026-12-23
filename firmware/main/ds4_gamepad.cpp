/**
 * @file ds4_gamepad.cpp
 * @brief Implementation of `ds4::Gamepad` and TinyUSB HID callbacks.
 */

#include "ds4_gamepad.hpp"

#include <cstring>

#include "ds4_descriptors.hpp"
#include "esp_log.h"
#include "tinyusb.h"
#include "tinyusb_default_config.h"
#include "class/hid/hid_device.h"

namespace {

constexpr const char *kTag = "ds4_gamepad";

/**
 * @brief Converts a signed stick axis (`-128..127`) to DS4 wire range (`0..255`).
 *
 * @param value Signed axis reading where `0` is center.
 * @return Unsigned wire value where `0x80` is center.
 */
constexpr uint8_t encode_axis(int8_t value) noexcept
{
    return static_cast<uint8_t>(static_cast<int>(value) + 128);
}

/**
 * @brief Encodes four D-pad button states into the 4-bit DS4 Hat Switch value.
 *
 * @details Uses SOCD neutral resolution: pressing opposing directions
 *          simultaneously (`up && down` or `left && right`) cancels both.
 *
 * @param up D-pad Up button state.
 * @param down D-pad Down button state.
 * @param left D-pad Left button state.
 * @param right D-pad Right button state.
 * @return Hat Switch value (`0` = N, `1` = NE, ..., `7` = NW, `8` = Neutral).
 */
constexpr uint8_t encode_dpad(bool up, bool down, bool left, bool right) noexcept
{
    const bool net_up = up && !down;
    const bool net_down = down && !up;
    const bool net_left = left && !right;
    const bool net_right = right && !left;

    if (net_up) {
        if (net_right) {
            return 1; // North-East
        }
        if (net_left) {
            return 7; // North-West
        }
        return 0; // North
    }
    if (net_down) {
        if (net_right) {
            return 3; // South-East
        }
        if (net_left) {
            return 5; // South-West
        }
        return 4; // South
    }
    if (net_right) {
        return 2; // East
    }
    if (net_left) {
        return 6; // West
    }
    return 8; // Neutral
}

/**
 * @brief Packs a logical `ds4::State` into a 63-byte DS4 Input Report payload.
 *
 * @param state Logical input snapshot.
 * @param counter 6-bit rolling packet counter (`0..63`).
 * @return Zero-initialized and populated wire-format `InputReport`.
 */
ds4::detail::InputReport pack_report(const ds4::State &state, uint8_t counter) noexcept
{
    ds4::detail::InputReport rpt{};
    const ds4::Buttons &b = state.buttons;

    // Analog sticks
    rpt.lx = encode_axis(state.lx);
    rpt.ly = encode_axis(state.ly);
    rpt.rx = encode_axis(state.rx);
    rpt.ry = encode_axis(state.ry);

    // Hat switch (bits 0..3) and face buttons (bits 4..7)
    const uint8_t hat = encode_dpad(b.up, b.down, b.left, b.right) & 0x0Fu;
    rpt.hat_and_btn = static_cast<uint8_t>(
        hat |
        (b.square   ? (1u << 4) : 0u) |
        (b.cross    ? (1u << 5) : 0u) |
        (b.circle   ? (1u << 6) : 0u) |
        (b.triangle ? (1u << 7) : 0u)
    );

    // Shoulder, digital trigger, system, and stick click buttons
    rpt.buttons_mid = static_cast<uint8_t>(
        (b.l1      ? (1u << 0) : 0u) |
        (b.r1      ? (1u << 1) : 0u) |
        (b.l2      ? (1u << 2) : 0u) |
        (b.r2      ? (1u << 3) : 0u) |
        (b.share   ? (1u << 4) : 0u) |
        (b.options ? (1u << 5) : 0u) |
        (b.l3      ? (1u << 6) : 0u) |
        (b.r3      ? (1u << 7) : 0u)
    );

    // Bit 0: Home (DS4 PS button), bit 1: Touchpad click (always 0), bits 2..7: 6-bit counter
    rpt.ps_tp_cnt = static_cast<uint8_t>(
        (b.home ? 1u : 0u) |
        ((counter & 0x3Fu) << 2)
    );

    // Analog triggers
    rpt.l2_trigger = state.l2_trigger;
    rpt.r2_trigger = state.r2_trigger;

    // Power / battery status byte (vendor[20] = offset 30 in full 64-byte report)
    const uint8_t clamped_battery =
        state.battery_level > ds4::kMaxBatteryLevel ? ds4::kMaxBatteryLevel : state.battery_level;
    rpt.vendor[20] = static_cast<uint8_t>(
        (state.usb_plugged ? 0x10u : 0x00u) | (clamped_battery & 0x0Fu)
    );

    return rpt;
}

} // namespace

namespace ds4 {

esp_err_t Gamepad::init() noexcept
{
    if (initialized_) {
        return ESP_ERR_INVALID_STATE;
    }

    ESP_LOGI(kTag, "Initializing TinyUSB DS4 HID gamepad");

    tinyusb_config_t tusb_cfg = TINYUSB_DEFAULT_CONFIG();
    tusb_cfg.descriptor.device = &detail::kDeviceDescriptor;
    tusb_cfg.descriptor.string = detail::kStringDescriptors;
    tusb_cfg.descriptor.string_count = detail::kStringDescriptorCount;
    tusb_cfg.descriptor.full_speed_config = detail::kConfigDescriptor;

    const esp_err_t err = tinyusb_driver_install(&tusb_cfg);
    if (err != ESP_OK) {
        return err;
    }

    initialized_ = true;
    ESP_LOGI(kTag, "TinyUSB DS4 initialized");
    return ESP_OK;
}

bool Gamepad::is_mounted() const noexcept
{
    return initialized_ && tud_mounted();
}

bool Gamepad::is_ready() const noexcept
{
    return initialized_ && tud_mounted() && tud_hid_ready();
}

bool Gamepad::send(const State &state) noexcept
{
    if (!is_ready()) {
        return false;
    }

    const detail::InputReport report = pack_report(state, report_counter_);
    const bool ok = tud_hid_report(detail::kInputReportId, &report, sizeof(report));
    if (ok) {
        report_counter_ = static_cast<uint8_t>((report_counter_ + 1u) & 0x3Fu);
    }
    return ok;
}

} // namespace ds4

/**
 * @brief TinyUSB callback returning the HID report descriptor.
 *
 * @param instance HID interface instance index (unused; single interface).
 * @return Pointer to the DualShock 4 HID report descriptor.
 */
extern "C" uint8_t const *tud_hid_descriptor_report_cb(uint8_t instance)
{
    (void)instance;
    return ds4::detail::kHidReportDescriptor;
}

/**
 * @brief TinyUSB callback handling host GET_REPORT control requests.
 *
 * @param instance HID interface instance index (unused).
 * @param report_id Requested report identifier (`0x02`, `0x12`, or `0xA3`).
 * @param report_type Requested HID report type (only `HID_REPORT_TYPE_FEATURE` is served).
 * @param buffer Destination buffer provided by TinyUSB.
 * @param reqlen Maximum number of bytes requested by the host.
 * @return Number of bytes written to `buffer`, or `0` if unsupported.
 */
extern "C" uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id,
                                          hid_report_type_t report_type,
                                          uint8_t *buffer, uint16_t reqlen)
{
    (void)instance;
    if (report_type != HID_REPORT_TYPE_FEATURE) {
        return 0;
    }

    // Feature Report 0x12: Device MAC address & host pairing info (15 B)
    if (report_id == ds4::detail::kFeatureMacReportId) {
        const uint16_t n = reqlen < sizeof(ds4::detail::kFeatureReport12)
                               ? reqlen
                               : sizeof(ds4::detail::kFeatureReport12);
        std::memcpy(buffer, ds4::detail::kFeatureReport12, n);
        return n;
    }

    // Feature Report 0x02: IMU calibration data (37 B)
    if (report_id == ds4::detail::kFeatureCalibReportId) {
        const uint16_t n = reqlen < sizeof(ds4::detail::kFeatureReport02)
                               ? reqlen
                               : sizeof(ds4::detail::kFeatureReport02);
        std::memcpy(buffer, ds4::detail::kFeatureReport02, n);
        return n;
    }

    // Feature Report 0xA3: Build date / firmware version (48 B)
    if (report_id == ds4::detail::kFeatureVersionReportId) {
        const uint16_t n = reqlen < ds4::detail::kFeatureReportA3Size
                               ? reqlen
                               : ds4::detail::kFeatureReportA3Size;
        std::memset(buffer, 0, n);
        return n;
    }

    return 0;
}

/**
 * @brief TinyUSB callback handling host SET_REPORT / OUT endpoint reports.
 *
 * @details Stub reserved for future parsing of Output Report `0x05`
 *          (rumble motor intensities and lightbar RGB).
 *
 * @param instance HID interface instance index (unused).
 * @param report_id Incoming report identifier.
 * @param report_type Incoming HID report type.
 * @param buffer Pointer to received payload bytes.
 * @param bufsize Payload length in bytes.
 */
extern "C" void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id,
                                      hid_report_type_t report_type,
                                      uint8_t const *buffer, uint16_t bufsize)
{
    (void)instance;
    (void)report_id;
    (void)report_type;
    (void)buffer;
    (void)bufsize;
}
