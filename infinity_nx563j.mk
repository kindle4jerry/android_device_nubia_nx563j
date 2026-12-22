#
# Copyright (C) 2017 The LineageOS Open Source Project
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#      http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#

# Project Infinity X build flags
INFINITY_MAINTAINER := kindle4jerry
TARGET_HAS_UDFPS := false
WITH_GAPPS := true

# Inherit from those products. Most specific first.
$(call inherit-product, $(SRC_TARGET_DIR)/product/core_64_bit.mk)
$(call inherit-product, $(SRC_TARGET_DIR)/product/full_base_telephony.mk)

# Inherit from nx563j device
$(call inherit-product, device/nubia/nx563j/device.mk)

# Inherit some common Infinity stuff.
$(call inherit-product, vendor/infinity/config/common_full_phone.mk)

# eBPF: the 4.4 kernel carries Nanhumly's 5.10-level eBPF backport.  Android's
# bpf loader reads ro.bpf.kver_override instead of uname(2).  product.prop also
# carries it, but placing it in /system/build.prop guarantees that it is loaded
# before the product partition properties: netbpfload runs during late-init and
# must not see kernel 4.4 and skip loading all networking BPF programs.
PRODUCT_SYSTEM_PROPERTIES += ro.bpf.kver_override=5.10.239

# Project Infinity X device info
PRODUCT_PRODUCT_PROPERTIES += \
    ro.product.marketname=Nubia Z17 \
    ro.infinity.soc=Snapdragon 835 \
    ro.infinity.camera=12MP + 23MP \
    ro.infinity.battery=3200mAh \
    ro.infinity.display=1080 x 1920, 60 Hz

# Device identifier. This must come after all inclusions
PRODUCT_NAME := infinity_nx563j
PRODUCT_BRAND := Nubia
PRODUCT_DEVICE := nx563j
PRODUCT_MANUFACTURER := Nubia
PRODUCT_MODEL := Nubia Z17

PRODUCT_GMS_CLIENTID_BASE := android-zte

TARGET_VENDOR := nubia

PRODUCT_BUILD_PROP_OVERRIDES += \
    BuildDesc="NX563J-user 7.1.1 NMF26X eng.nubia.20181008.160254 release-keys" \
    BuildFingerprint=nubia/NX563J/NX563J:7.1.1/NMF26X/eng.nubia.20171019.101529:user/release-keys \
    DeviceName=NX563J \
    DeviceProduct=NX563J \
    SystemDevice=NX563J \
    SystemName=NX563J

# Power HAL: use the device specific mode extension for double tap to wake
$(call add_soong_config_namespace,power_libperfmgr)
$(call add_soong_config_var_value,power_libperfmgr,mode_extension_lib,//device/nubia/nx563j/power:libperfmgr-ext-nx563j)
