// Exercise the production ABI check with and without Android system properties.
#include "mh4n/android_abi.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>

#if defined(__ANDROID__) && defined(__aarch64__)
static const char* host_abi;
int __system_property_get(const char* key, char* value) {
    assert(std::strcmp(key, "ro.product.cpu.abi") == 0);
    if (!host_abi) return 0;
    return std::snprintf(value, PROP_VALUE_MAX, "%s", host_abi);
}
#endif

int main() {
#if defined(__ANDROID__) && defined(__aarch64__)
    assert(!mh4n::AndroidArmTranslation());  // no property
    for (const char* abi : {"arm64-v8a", "armeabi-v7a", "riscv64", "x86_other", ""}) {
        host_abi = abi;
        assert(!mh4n::AndroidArmTranslation());
    }
    for (const char* abi : {"x86_64", "x86"}) {
        host_abi = abi;
        assert(mh4n::AndroidArmTranslation());
    }
#else
    assert(!mh4n::AndroidArmTranslation());
#endif
    std::puts("Android ARM translation detection passed");
}
