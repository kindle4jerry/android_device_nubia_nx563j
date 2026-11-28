/*
 * Copyright (C) 2019-2025 The LineageOS Project
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#define LOG_TAG "vendor.lineage.touch-service.nx563j"

#include "KeyDisabler.h"
#include "KeySwapper.h"

#include <android-base/logging.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>

using aidl::vendor::lineage::touch::KeyDisabler;
using aidl::vendor::lineage::touch::KeySwapper;

int main() {
    ABinderProcess_setThreadPoolMaxThreadCount(0);

    std::shared_ptr<KeyDisabler> keyDisabler = ndk::SharedRefBase::make<KeyDisabler>();
    std::shared_ptr<KeySwapper> keySwapper = ndk::SharedRefBase::make<KeySwapper>();

    const std::string keyDisablerInstance =
            std::string(KeyDisabler::descriptor) + "/default";
    const std::string keySwapperInstance =
            std::string(KeySwapper::descriptor) + "/default";

    binder_status_t status = AServiceManager_addService(
            keyDisabler->asBinder().get(), keyDisablerInstance.c_str());
    CHECK_EQ(status, STATUS_OK) << "Failed to add " << keyDisablerInstance;

    status = AServiceManager_addService(keySwapper->asBinder().get(),
                                        keySwapperInstance.c_str());
    CHECK_EQ(status, STATUS_OK) << "Failed to add " << keySwapperInstance;

    LOG(INFO) << "Touch HAL service (AIDL) is ready.";

    ABinderProcess_joinThreadPool();
    return EXIT_FAILURE;  // should not reach
}
