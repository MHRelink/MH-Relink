// The Android native bridge can run an arm64 library on an x86 device. Some CPU instructions
// and Vulkan calls still require the host's native ABI.
#pragma once

#if defined(__ANDROID__) && defined(__aarch64__)
#include <cstring>
#include <sys/system_properties.h>
#endif

namespace mh4n {
inline bool AndroidArmTranslation() {
#if defined(__ANDROID__) && defined(__aarch64__)
    char abi[PROP_VALUE_MAX]{};
    __system_property_get("ro.product.cpu.abi", abi);
    return std::strcmp(abi, "x86_64") == 0 || std::strcmp(abi, "x86") == 0;
#else
    return false;
#endif
}
}  // namespace mh4n
