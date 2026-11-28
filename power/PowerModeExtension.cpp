/*
 * Copyright (C) 2026 The LineageOS Project
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#define LOG_TAG "libperfmgr-ext-nx563j"

#include <string>

#include <aidl/android/hardware/power/BnPower.h>
#include <android-base/file.h>
#include <android-base/logging.h>
#include <android-base/properties.h>

namespace aidl {
namespace google {
namespace hardware {
namespace power {
namespace impl {
namespace pixel {

using ::aidl::android::hardware::power::Mode;

namespace {

// The nubia synaptics driver exposes the double tap to wake switch as a sysfs
// node. Its path is provided by the device through ro.vendor.tap_to_wake_node.
constexpr const char kTapToWakeProp[] = "ro.vendor.tap_to_wake_node";

const std::string& GetTapToWakeNode() {
    static const std::string node = ::android::base::GetProperty(kTapToWakeProp, "");
    return node;
}

}  // namespace

bool isDeviceSpecificModeSupported(Mode type, bool* _aidl_return) {
    if (type == Mode::DOUBLE_TAP_TO_WAKE && !GetTapToWakeNode().empty()) {
        *_aidl_return = true;
        return true;
    }
    return false;
}

bool setDeviceSpecificMode(Mode type, bool enabled) {
    if (type != Mode::DOUBLE_TAP_TO_WAKE) {
        return false;
    }

    const std::string& node = GetTapToWakeNode();
    if (node.empty()) {
        return false;
    }

    if (!::android::base::WriteStringToFile(enabled ? "1" : "0", node, true)) {
        PLOG(ERROR) << "Failed to write double tap to wake node: " << node;
    } else {
        LOG(INFO) << "nx563j: double tap to wake " << (enabled ? "enabled" : "disabled");
    }
    return true;
}

}  // namespace pixel
}  // namespace impl
}  // namespace power
}  // namespace hardware
}  // namespace google
}  // namespace aidl
