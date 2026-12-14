#include "touch_templates.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <mutex>
#include <string>
#include <utility>

#include <SDL3/SDL.h>

#include "touch.h"

namespace {
constexpr char kMagic[] = "3U-TOUCH-TEMPLATE-1\n";
constexpr size_t kMaxNameBytes = 96;
std::mutex g_lock;
std::array<std::string, kTouchTemplateCount> g_names;
bool g_scanned = false;

bool valid_name(const std::string& name) {
    if (name.empty() || name.size() > kMaxNameBytes) return false;
    bool visible = false;
    for (unsigned char c : name) {
        if (c == 0 || c == '\n' || c == '\r' || c < 0x20 || c == 0x7f) return false;
        if (c != ' ' && c != '\t') visible = true;
    }
    return visible;
}
std::string template_path(int slot) {
    char leaf[40];
    std::snprintf(leaf, sizeof leaf, "/templates/touch_%02d.tpl", slot);
    return touch_profile_directory() + leaf;
}
bool valid_slot(int slot) { return slot >= 1 && slot <= kTouchTemplateCount; }
bool commit_file(const std::string& temp, const std::string& target) {
    const std::string backup = target + ".previous";
    std::remove(backup.c_str());
    const bool had_target = std::ifstream(target, std::ios::binary).good();
    if (had_target && !SDL_RenamePath(target.c_str(), backup.c_str())) return false;
    if (!SDL_RenamePath(temp.c_str(), target.c_str())) {
        if (had_target) SDL_RenamePath(backup.c_str(), target.c_str());
        return false;
    }
    if (had_target) std::remove(backup.c_str());
    return true;
}
struct Header {
    std::string name;
    std::streampos zip_offset{};
};
bool read_header(std::ifstream& in, Header& out) {
    char magic[sizeof kMagic - 1];
    in.read(magic, sizeof magic);
    if (!in || std::memcmp(magic, kMagic, sizeof magic) != 0) return false;
    unsigned char len_bytes[2];
    in.read(reinterpret_cast<char*>(len_bytes), 2);
    if (!in) return false;
    const size_t len = size_t(len_bytes[0]) | (size_t(len_bytes[1]) << 8);
    if (!len || len > kMaxNameBytes) return false;
    out.name.resize(len);
    in.read(out.name.data(), static_cast<std::streamsize>(len));
    if (!in || !valid_name(out.name)) return false;
    out.zip_offset = in.tellg();
    char signature[4];
    in.read(signature, sizeof signature);
    if (!in || std::memcmp(signature, "PK\x03\x04", 4) != 0) return false;
    in.seekg(out.zip_offset);
    return static_cast<bool>(in);
}
bool disk_name(int slot, std::string& name) {
    std::ifstream in(template_path(slot), std::ios::binary);
    Header header;
    if (!in || !read_header(in, header)) return false;
    name = std::move(header.name);
    return true;
}
void scan_locked() {
    if (g_scanned) return;
    g_names.fill({});
    for (int slot = 1; slot <= kTouchTemplateCount; ++slot) disk_name(slot, g_names[slot - 1]);
    g_scanned = true;
}
bool stream_copy(std::istream& from, std::ostream& to) {
    char buffer[32768];
    while (from) {
        from.read(buffer, sizeof buffer);
        const std::streamsize got = from.gcount();
        if (got && !to.write(buffer, got)) return false;
    }
    return from.eof() && static_cast<bool>(to);
}
}  // namespace

void touch_templates_refresh() {
    std::lock_guard<std::mutex> lock(g_lock);
    g_scanned = false;
}
bool touch_template_info(int slot, std::string& name) {
    if (!valid_slot(slot)) return false;
    std::lock_guard<std::mutex> lock(g_lock);
    scan_locked();
    name = g_names[slot - 1];
    return !name.empty();
}

bool touch_template_save(int slot, const std::string& name) {
    if (!valid_slot(slot) || !valid_name(name)) return false;
    std::lock_guard<std::mutex> lock(g_lock);
    scan_locked();
    const std::string target = template_path(slot);
    const std::string temp = target + ".tmp";
    const std::string zip = target + ".export.zip";
    const std::string dir = touch_profile_directory() + "/templates";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    if (ec || !std::filesystem::is_directory(dir, ec) || ec) return false;
    std::remove(zip.c_str());
    std::remove(temp.c_str());
    const int active = touch_profile_active();
    if (active < 1 || active > 10 || !touch_profile_export(active, zip)) {
        std::remove(zip.c_str());
        return false;
    }
    std::ifstream source(zip, std::ios::binary);
    std::ofstream destination(temp, std::ios::binary | std::ios::trunc);
    const size_t len = name.size();
    const unsigned char len_bytes[2] = {static_cast<unsigned char>(len & 0xff), static_cast<unsigned char>((len >> 8) & 0xff)};
    bool ok = source && destination && destination.write(kMagic, sizeof kMagic - 1) &&
              destination.write(reinterpret_cast<const char*>(len_bytes), 2) &&
              destination.write(name.data(), static_cast<std::streamsize>(name.size())) && stream_copy(source, destination);
    destination.flush();
    ok = ok && static_cast<bool>(destination);
    destination.close();
    ok = ok && !destination.fail();
    source.close();
    std::remove(zip.c_str());
    if (!ok || !commit_file(temp, target)) {
        std::remove(temp.c_str());
        return false;
    }
    g_names[slot - 1] = name;
    g_scanned = true;
    return true;
}

bool touch_template_apply(int slot) {
    if (!valid_slot(slot)) return false;
    std::lock_guard<std::mutex> lock(g_lock);
    const std::string source_path = template_path(slot);
    const std::string zip = source_path + ".apply.zip";
    std::ifstream source(source_path, std::ios::binary);
    Header header;
    if (!source || !read_header(source, header)) return false;
    std::ofstream destination(zip, std::ios::binary | std::ios::trunc);
    if (!destination || !stream_copy(source, destination)) {
        destination.close();
        std::remove(zip.c_str());
        return false;
    }
    destination.close();
    if (destination.fail()) {
        std::remove(zip.c_str());
        return false;
    }
    const int active = touch_profile_active();
    const bool ok = active >= 1 && active <= 10 && touch_profile_import(active, zip) == IMPORT_OK;
    std::remove(zip.c_str());
    return ok;
}

bool touch_template_clear(int slot) {
    if (!valid_slot(slot)) return false;
    std::lock_guard<std::mutex> lock(g_lock);
    scan_locked();
    const std::string path = template_path(slot);
    std::error_code ec;
    const bool removed = std::filesystem::remove(path, ec);
    if (ec) return false;
    const bool remains = std::filesystem::exists(path, ec);
    if (ec || remains) return false;
    g_names[slot - 1].clear();
    g_scanned = true;
    return removed || !remains;
}
