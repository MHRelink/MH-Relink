#include <atomic>
#include <cstdlib>
#include "gpu/native/native_gpu.h"
namespace mh4n::gpu::native {
namespace { std::atomic<bool> g_mipmaps{true}; }
void SetMipmaps(bool on) {
    g_mipmaps.store(on, std::memory_order_relaxed);
}

bool Mipmaps() {
    // MH4N_MIPMAPS=0|1 (an A/B with one build): over the app's setting
    static const int forced = [] {
        const char* v = std::getenv("MH4N_MIPMAPS");
        return v == nullptr || *v == '\0' ? -1 : (*v == '0' ? 0 : 1);
    }();
    return forced >= 0 ? forced == 1 : g_mipmaps.load(std::memory_order_relaxed);
}

}
