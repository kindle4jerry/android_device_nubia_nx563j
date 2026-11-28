/*
 * Copyright (C) 2021-2025 The LineageOS Project
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "KeySwapper.h"

#include <android-base/file.h>
#include <android-base/logging.h>
#include <android-base/strings.h>

namespace aidl {
namespace vendor {
namespace lineage {
namespace touch {

namespace {
constexpr const char kControlPath[] = "/sys/class/touch/tpnode/synaptics/reversed_keys";
}  // namespace

KeySwapper::KeySwapper() {
    mHasKeySwapper = !access(kControlPath, F_OK);
}

ndk::ScopedAStatus KeySwapper::getEnabled(bool* _aidl_return) {
    std::string buf;

    *_aidl_return = false;
    if (!mHasKeySwapper) return ndk::ScopedAStatus::ok();

    if (!android::base::ReadFileToString(kControlPath, &buf)) {
        LOG(ERROR) << "Failed to read " << kControlPath;
        return ndk::ScopedAStatus::ok();
    }

    *_aidl_return = std::stoi(android::base::Trim(buf)) == 1;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus KeySwapper::setEnabled(bool enabled) {
    if (!mHasKeySwapper) return ndk::ScopedAStatus::ok();

    if (!android::base::WriteStringToFile(enabled ? "1" : "0", kControlPath)) {
        LOG(ERROR) << "Failed to write " << kControlPath;
    }

    return ndk::ScopedAStatus::ok();
}

}  // namespace touch
}  // namespace lineage
}  // namespace vendor
}  // namespace aidl
