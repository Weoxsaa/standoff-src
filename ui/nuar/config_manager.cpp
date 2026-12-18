
// ================================================================================
// Original upload at: @imguisource_bot
// Channels: @ImGui_Source_FIXNEY (ImGui Source), @il2cpp_src (shit src 🧨)
// ================================================================================

#include "config_manager.h"

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <random>
#include <sstream>

namespace nuar {

namespace {
constexpr size_t kMaxConfigBytes = 2u * 1024u * 1024u;
bool is_regular_file(const std::string& path) {
    struct stat st{};
    return ::lstat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}
bool ensure_directory(const std::string& path) {
    if (::mkdir(path.c_str(), 0700) == 0) return true;
    struct stat st{};
    return ::lstat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}
bool read_config_file(const std::string& path, std::string& out) {
    if (!is_regular_file(path)) return false;
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) return false;
    const auto size = f.tellg();
    if (size < 0 || size > static_cast<std::streamoff>(kMaxConfigBytes)) return false;
    std::string tmp(static_cast<size_t>(size), '\0');
    f.seekg(0);
    if (!f || (!tmp.empty() && !f.read(tmp.data(), static_cast<std::streamsize>(tmp.size())))) return false;
    if (f.peek() != std::char_traits<char>::eof() || f.bad()) return false;
    out = std::move(tmp);
    return true;
}
}

void ConfigManager::set_dir(const std::string& dir) {
    active_.clear();
    autoload_.clear();
    dir_ = dir;
    if (dir_.empty()) return;
    if (!ensure_directory(dir_) || !ensure_directory(dir_ + "/share")) { dir_.clear(); return; }
    std::istringstream in(read_file(dir_ + "/_state"));
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("active=", 0) == 0) active_ = line.substr(7);
        else if (line.rfind("autoload=", 0) == 0) autoload_ = line.substr(9);
    }
    if (!active_.empty() && !exists(active_)) active_.clear();
    if (!autoload_.empty() && !exists(autoload_)) autoload_.clear();
}

std::string ConfigManager::read_file(const std::string& file) const {
    std::string text;
    read_config_file(file, text);
    return text;
}

bool ConfigManager::write_file(const std::string& file, const std::string& text) const {
    if (text.size() > kMaxConfigBytes) return false;
    std::string tmp = file + ".tmp.XXXXXX";
    const int fd = ::mkstemp(tmp.data());
    if (fd < 0) return false;
    size_t written = 0;
    bool ok = true;
    while (written < text.size()) {
        const auto n = ::write(fd, text.data() + written, text.size() - written);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) { ok = false; break; }
        written += static_cast<size_t>(n);
    }
    if (ok && ::fsync(fd) != 0) ok = false;
    if (::close(fd) != 0) ok = false;
    if (ok && std::rename(tmp.c_str(), file.c_str()) == 0) return true;
    std::remove(tmp.c_str());
    return false;
}

void ConfigManager::write_state() const {
    if (dir_.empty()) return;
    write_file(dir_ + "/_state", "active=" + active_ + "\nautoload=" + autoload_ + "\n");
}

bool ConfigManager::valid_name(const std::string& n) {
    if (n.empty() || n.size() > 48) return false;
    for (unsigned char c : n) if (c < 32 || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') return false;
    return n.front() != '.' && n.front() != ' ' && n.back() != ' ' && n[0] != '_';
}

std::vector<std::string> ConfigManager::list() const {
    std::vector<std::string> r;
    if (dir_.empty()) return r;
    if (DIR* d = ::opendir(dir_.c_str())) {
        while (dirent* e = ::readdir(d)) {
            const std::string n = e->d_name;
            if (n.size() > 4 && n.compare(n.size() - 4, 4, ".cfg") == 0) {
                const auto name = n.substr(0, n.size() - 4);
                if (exists(name)) r.push_back(name);
            }
        }
        ::closedir(d);
    }
    std::sort(r.begin(), r.end());
    return r;
}

bool ConfigManager::exists(const std::string& name) const { return !dir_.empty() && valid_name(name) && is_regular_file(path(name)); }

bool ConfigManager::save(const std::string& name, const std::string& text) { return !dir_.empty() && valid_name(name) && write_file(path(name), text); }

bool ConfigManager::load(const std::string& name, std::string& text) const {
    if (!exists(name)) return false;
    return read_config_file(path(name), text);
}

bool ConfigManager::remove(const std::string& name) {
    if (!exists(name)) return false;
    const bool ok = ::unlink(path(name).c_str()) == 0;
    if (!ok) return false;
    if (active_ == name) active_.clear();
    if (autoload_ == name) autoload_.clear();
    write_state();
    return ok;
}

bool ConfigManager::rename(const std::string& from, const std::string& to) {
    if (!exists(from) || !valid_name(to) || (from != to && exists(to))) return false;
    if (from == to) return true;
    if (std::rename(path(from).c_str(), path(to).c_str()) != 0) return false;
    if (active_ == from) active_ = to;
    if (autoload_ == from) autoload_ = to;
    write_state();
    return true;
}

std::string ConfigManager::unique_name(const std::string& base) const {
    if (!valid_name(base)) return {};
    if (!exists(base)) return base;
    for (int i = 2; i < 1000; ++i) {
        const std::string suffix = " " + std::to_string(i);
        size_t len = std::min(base.size(), size_t(48) - suffix.size());
        while (len && len < base.size() && (static_cast<unsigned char>(base[len]) & 0xc0) == 0x80) --len;
        const std::string n = base.substr(0, len) + suffix;
        if (valid_name(n) && !exists(n)) return n;
    }
    return {};
}

std::string ConfigManager::share(const std::string& name) {
    std::string text;
    if (!load(name, text)) return {};
    static const char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    std::mt19937 rng(uint32_t(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::string code;
    for (int i = 0; i < 11; ++i) code += alphabet[rng() % (sizeof alphabet - 1)];
    return write_file(dir_ + "/share/" + code, "# name=" + name + "\n" + text) ? code : std::string{};
}

bool ConfigManager::import_code(const std::string& code, std::string& name, std::string& text) const {
    if (dir_.empty()) return false;
    std::string c;
    for (unsigned char ch : code) if (std::isalnum(ch)) c += char(std::toupper(ch));
    if (c.size() != 11) return false;
    const std::string raw = read_file(dir_ + "/share/" + c);
    if (raw.rfind("# name=", 0) != 0) return false;
    const size_t nl = raw.find('\n');
    if (nl == std::string::npos) return false;
    const std::string candidate = raw.substr(7, nl - 7);
    if (!valid_name(candidate)) return false;
    name = candidate;
    text = raw.substr(nl + 1);
    return true;
}

}  // namespace nuar
