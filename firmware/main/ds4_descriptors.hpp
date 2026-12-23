/**
 * @file ds4_descriptors.hpp
 * @brief Internal USB and HID descriptors for DualShock 4 v2 emulation.
 *
 * @details
 * This header is strictly internal to `ds4_gamepad.cpp`. Do not include it
 * from application code or hardware input modules.
 *
 * @warning Uses Sony DualShock 4 v2 USB VID/PID (`0x054C:0x09CC`) strictly for
 *          prototype and private testing purposes.
 */

#pragma once

#include <cstdint>

#include "tinyusb.h"
#include "class/hid/hid_device.h"

namespace ds4::detail {

/// @brief DualShock 4 v2 USB Vendor ID (Sony Interactive Entertainment — prototype only).
inline constexpr uint16_t kVendorId = 0x054C;
/// @brief DualShock 4 v2 USB Product ID (CUH-ZCT2x — prototype only).
inline constexpr uint16_t kProductId = 0x09CC;

/// @brief HID Report ID for the 63-byte gamepad input payload.
inline constexpr uint8_t kInputReportId = 0x01;
/// @brief HID Feature Report ID for IMU calibration data (37 bytes).
inline constexpr uint8_t kFeatureCalibReportId = 0x02;
/// @brief HID Output Report ID for rumble and lightbar control (31 bytes).
inline constexpr uint8_t kOutputReportId = 0x05;
/// @brief HID Feature Report ID for device MAC and BT pairing info (15 bytes).
inline constexpr uint8_t kFeatureMacReportId = 0x12;
/// @brief HID Feature Report ID for firmware version/date (48 bytes).
inline constexpr uint8_t kFeatureVersionReportId = 0xA3;

/// @brief Interrupt OUT endpoint address for host-to-device reports.
inline constexpr uint8_t kHidEpOutAddr = 0x01;
/// @brief Interrupt IN endpoint address for device-to-host reports.
inline constexpr uint8_t kHidEpInAddr = 0x81;
/// @brief Maximum packet size in bytes for Full-Speed HID endpoints.
inline constexpr uint16_t kHidEpSize = 64;
/// @brief Host polling interval in milliseconds.
inline constexpr uint8_t kHidPollIntervalMs = 4;

/// @brief Total length in bytes of the Full-Speed configuration descriptor.
inline constexpr uint8_t kConfigDescTotalLen = TUD_CONFIG_DESC_LEN + TUD_HID_INOUT_DESC_LEN;

/**
 * @brief USB Device Descriptor emulating a DualShock 4 v2 controller.
 */
inline constexpr tusb_desc_device_t kDeviceDescriptor = {
    .bLength            = sizeof(tusb_desc_device_t),
    .bDescriptorType    = TUSB_DESC_DEVICE,
    .bcdUSB             = 0x0200,
    .bDeviceClass       = 0x00,
    .bDeviceSubClass    = 0x00,
    .bDeviceProtocol    = 0x00,
    .bMaxPacketSize0    = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor           = kVendorId,
    .idProduct          = kProductId,
    .bcdDevice          = 0x0100,
    .iManufacturer      = 0x01,
    .iProduct           = 0x02,
    .iSerialNumber      = 0x03,
    .bNumConfigurations = 0x01,
};

/// @brief USB Language ID descriptor (en-US, 0x0409).
inline constexpr char kLangId[] = { 0x09, 0x04 };

/**
 * @brief USB String Descriptors table passed to TinyUSB.
 *
 * @note Non-`const` pointer array is required because
 *       `tinyusb_desc_config_t::string` has type `const char **`.
 */
inline const char *kStringDescriptors[] = {
    kLangId,
    "Sony Interactive Entertainment", // 1: Manufacturer
    "Wireless Controller",            // 2: Product
    "000000000001",                   // 3: Serial
};

/// @brief Number of entries in `kStringDescriptors`.
inline constexpr int kStringDescriptorCount =
    static_cast<int>(sizeof(kStringDescriptors) / sizeof(kStringDescriptors[0]));

/**
 * @brief DualShock 4 USB HID Report Descriptor.
 *
 * @details
 * - Input Report `0x01`: 63-byte payload (+ 1-byte Report ID = 64 B)
 *   - `[0]` LX, `[1]` LY, `[2]` RX, `[3]` RY (`0x00..0xFF`, center `0x80`)
 *   - `[4]` low 4b: Hat (`0..7`, `8` = neutral), high 4b: Square/Cross/Circle/Triangle
 *   - `[5]` L1/R1/L2/R2/Share/Options/L3/R3
 *   - `[6]` bit0: PS/Home, bit1: Touchpad click (always 0), bits2..7: 6-bit counter
 *   - `[7]` L2 analog, `[8]` R2 analog
 *   - `[9..62]` vendor data (54 B: timestamp, battery, IMU, touchpad)
 * - Output Report `0x05`: 31-byte payload (rumble / lightbar)
 * - Feature Reports: `0x02` (37 B calibration), `0x12` (15 B MAC), `0xA3` (48 B version)
 */
inline constexpr uint8_t kHidReportDescriptor[] = {
    0x05, 0x01,       // Usage Page (Generic Desktop Ctrls)
    0x09, 0x05,       // Usage (Game Pad)
    0xA1, 0x01,       // Collection (Application)

    // --- Input Report 0x01 (63 bytes payload) ---
    0x85, 0x01,       //   Report ID (1)
    0x09, 0x30,       //   Usage (X)
    0x09, 0x31,       //   Usage (Y)
    0x09, 0x32,       //   Usage (Z)
    0x09, 0x35,       //   Usage (Rz)
    0x15, 0x00,       //   Logical Minimum (0)
    0x26, 0xFF, 0x00, //   Logical Maximum (255)
    0x75, 0x08,       //   Report Size (8)
    0x95, 0x04,       //   Report Count (4)
    0x81, 0x02,       //   Input (Data,Var,Abs)

    // Hat Switch (4 bits, 0..7, 8 = Null State / Neutral)
    0x09, 0x39,       //   Usage (Hat switch)
    0x15, 0x00,       //   Logical Minimum (0)
    0x25, 0x07,       //   Logical Maximum (7)
    0x35, 0x00,       //   Physical Minimum (0)
    0x46, 0x3B, 0x01, //   Physical Maximum (315)
    0x65, 0x14,       //   Unit (System: English Rotation, Length: Centimeter)
    0x75, 0x04,       //   Report Size (4)
    0x95, 0x01,       //   Report Count (1)
    0x81, 0x42,       //   Input (Data,Var,Abs,Null State)

    // 14 Buttons
    0x65, 0x00,       //   Unit (None)
    0x05, 0x09,       //   Usage Page (Button)
    0x19, 0x01,       //   Usage Minimum (0x01)
    0x29, 0x0E,       //   Usage Maximum (0x0E)
    0x15, 0x00,       //   Logical Minimum (0)
    0x25, 0x01,       //   Logical Maximum (1)
    0x75, 0x01,       //   Report Size (1)
    0x95, 0x0E,       //   Report Count (14)
    0x81, 0x02,       //   Input (Data,Var,Abs)

    // 6-bit Counter (Vendor Defined)
    0x06, 0x00, 0xFF, //   Usage Page (Vendor Defined 0xFF00)
    0x09, 0x20,       //   Usage (0x20)
    0x75, 0x06,       //   Report Size (6)
    0x95, 0x01,       //   Report Count (1)
    0x81, 0x02,       //   Input (Data,Var,Abs)

    // L2 / R2 Analog Triggers (Rx, Ry)
    0x05, 0x01,       //   Usage Page (Generic Desktop Ctrls)
    0x09, 0x33,       //   Usage (Rx)
    0x09, 0x34,       //   Usage (Ry)
    0x15, 0x00,       //   Logical Minimum (0)
    0x26, 0xFF, 0x00, //   Logical Maximum (255)
    0x75, 0x08,       //   Report Size (8)
    0x95, 0x02,       //   Report Count (2)
    0x81, 0x02,       //   Input (Data,Var,Abs)

    // 54 bytes vendor input data (timestamp, battery, IMU, touchpad)
    0x06, 0x00, 0xFF, //   Usage Page (Vendor Defined 0xFF00)
    0x09, 0x21,       //   Usage (0x21)
    0x95, 0x36,       //   Report Count (54)
    0x81, 0x02,       //   Input (Data,Var,Abs)

    // --- Output Report 0x05 (31 bytes payload: rumble, LED) ---
    0x85, 0x05,       //   Report ID (5)
    0x09, 0x26,       //   Usage (0x26)
    0x95, 0x1F,       //   Report Count (31)
    0x91, 0x02,       //   Output (Data,Var,Abs)

    // --- Feature Report 0x02 (37 bytes payload: IMU calibration) ---
    0x85, 0x02,       //   Report ID (2)
    0x09, 0x24,       //   Usage (0x24)
    0x95, 0x25,       //   Report Count (37)
    0xB1, 0x02,       //   Feature (Data,Var,Abs)

    // --- Feature Report 0x12 (15 bytes payload: MAC & BT pairing) ---
    0x85, 0x12,       //   Report ID (0x12)
    0x09, 0x25,       //   Usage (0x25)
    0x95, 0x0F,       //   Report Count (15)
    0xB1, 0x02,       //   Feature (Data,Var,Abs)

    // --- Feature Report 0xA3 (48 bytes payload: firmware version/date) ---
    0x85, 0xA3,       //   Report ID (0xA3)
    0x09, 0x27,       //   Usage (0x27)
    0x95, 0x30,       //   Report Count (48)
    0xB1, 0x02,       //   Feature (Data,Var,Abs)

    0xC0              // End Collection
};

/**
 * @brief USB Full-Speed Configuration Descriptor (single HID IN+OUT interface).
 */
inline constexpr uint8_t kConfigDescriptor[] = {
    TUD_CONFIG_DESCRIPTOR(1, 1, 0, kConfigDescTotalLen, 0, 500),
    TUD_HID_INOUT_DESCRIPTOR(0, 0, HID_ITF_PROTOCOL_NONE,
                             sizeof(kHidReportDescriptor),
                             kHidEpOutAddr, kHidEpInAddr,
                             kHidEpSize, kHidPollIntervalMs),
};

/**
 * @brief Packed DualShock 4 Input Report payload (63 bytes, excluding Report ID `0x01`).
 */
struct __attribute__((packed)) InputReport {
    uint8_t lx;          ///< Left stick X (`0x80` = center).
    uint8_t ly;          ///< Left stick Y (`0x80` = center).
    uint8_t rx;          ///< Right stick X (`0x80` = center).
    uint8_t ry;          ///< Right stick Y (`0x80` = center).
    uint8_t hat_and_btn; ///< Low 4b: Hat (`8` = neutral), high 4b: Sq/Cross/Circle/Triangle.
    uint8_t buttons_mid; ///< L1/R1/L2/R2/Share/Options/L3/R3.
    uint8_t ps_tp_cnt;   ///< Bit0: PS/Home, bit1: Touchpad click (0), bits2..7: 6-bit counter.
    uint8_t l2_trigger;  ///< Left analog trigger (`0x00..0xFF`).
    uint8_t r2_trigger;  ///< Right analog trigger (`0x00..0xFF`).
    uint8_t vendor[54];  ///< Timestamp, battery (`vendor[20]`), IMU, and touchpad bytes (0).
};

static_assert(sizeof(InputReport) == 63, "DS4 input report payload must be 63 bytes");

/**
 * @brief Feature Report `0x12` payload: device MAC address and host pairing info (15 B).
 */
inline constexpr uint8_t kFeatureReport12[15] = {
    0x01, 0x02, 0x03, 0x04, 0x05, 0xA0, // DS4 BT MAC (LE, non-zero)
    0x08, 0x25, 0x00,                   // Hardcoded DS4 capability bytes
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // Host MAC placeholder
};

/**
 * @brief Feature Report `0x02` payload: IMU calibration data (37 B).
 *
 * @details Uses unity/neutral scaling so host drivers do not divide by zero.
 */
inline constexpr uint8_t kFeatureReport02[37] = {
    // Gyro pitch/yaw/roll bias (int16 LE)
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    // Gyro pitch/yaw/roll + / - (int16 LE = +8192 / -8192)
    0x00, 0x20, 0x00, 0xE0,
    0x00, 0x20, 0x00, 0xE0,
    0x00, 0x20, 0x00, 0xE0,
    // Gyro speed + / - (int16 LE = 1024 / 1024)
    0x00, 0x04, 0x00, 0x04,
    // Accel X/Y/Z + / - (int16 LE = +8192 / -8192)
    0x00, 0x20, 0x00, 0xE0,
    0x00, 0x20, 0x00, 0xE0,
    0x00, 0x20, 0x00, 0xE0,
    0x00, 0x00, 0x00,
};

/// @brief Size in bytes of zero-filled Feature Report `0xA3` (build date / firmware version).
inline constexpr uint16_t kFeatureReportA3Size = 48;

} // namespace ds4::detail
