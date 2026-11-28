/*
 * Copyright (C) 2019-2025 The LineageOS Project
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "KeyDisabler.h"

#include <android-base/file.h>
#include <android-base/logging.h>
#include <android-base/strings.h>

namespace aidl {
namespace vendor {
namespace lineage {
namespace touch {

namespace {
constexpr const char kControlPath[] = "/sys/class/touch/tpnode/synaptics/0dbutton";
}  // namespace

KeyDisabler::KeyDisabler() {
    mHasKeyDisabler = !access(kControlPath, F_OK);
}

ndk::ScopedAStatus KeyDisabler::getEnabled(bool* _aidl_return) {
    std::string controlBuf;

    *_aidl_return = false;
    if (!mHasKeyDisabler) return ndk::ScopedAStatus::ok();

    if (!android::base::ReadFileToString(kControlPath, &controlBuf)) {
        LOG(ERROR) << "Failed to read " << kControlPath;
        return ndk::ScopedAStatus::ok();
    }

    *_aidl_return = std::stoi(android::base::Trim(controlBuf)) == 0;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus KeyDisabler::setEnabled(bool enabled) {
    if (!mHasKeyDisabler) return ndk::ScopedAStatus::ok();

    std::string buf = enabled ? "0" : "1";
    if (!android::base::WriteStringToFile(buf, kControlPath)) {
        LOG(ERROR) << "Failed to write " << kControlPath;
    }

    return ndk::ScopedAStatus::ok();
}

}  // namespace touch
}  // namespace lineage
}  // namespace vendor
}  // namespace aidl
