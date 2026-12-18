
// ================================================================================
// Official Telegram Bot: t.me/imguisource_bot
// Official Channels:
// 1. ImGui Source -> t.me/ImGui_Source_FIXNEY
// 2. shit src 🧨 -> t.me/il2cpp_src
// ================================================================================

#include "store.h"

#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <algorithm>
#include <sstream>

namespace nuar {

namespace {
bool wanted(const std::string& key, const char* skip, const char* only) {
    if (skip && key.rfind(skip, 0) == 0) return false;
    if (only && key.rfind(only, 0) != 0) return false;
    return true;
}
}  // namespace

Value& Store::def_range(const std::string& key, float f, float lo, float hi, bool integral, bool reject) {
    auto& v = def(key, f);
    bounds_[key] = {lo, hi, 1, integral, reject};
    return v;
}

bool Store::validate(const std::string& key, Value& v) const {
    for (float x : v.v) if (!std::isfinite(x)) return false;
    const auto b = bounds_.find(key);
    if (b == bounds_.end()) return true;
    const auto& range = b->second;
    for (int i = 0; i < range.components; ++i) {
        float& x = v.v[i];
        if (range.reject && (x < range.lo || x > range.hi || (range.integral && x != std::round(x)))) return false;
        x = std::clamp(x, range.lo, range.hi);
        if (range.integral) x = std::round(x);
    }
    return true;
}

void Store::rebase(const std::string& key, const Value& v) {
    auto it = m_.find(key);
    Value normalized = v;
    if (it == m_.end() || !validate(key, normalized)) return;
    it->second = normalized;
    for (auto& d : defaults_) if (d.first == key) d.second = normalized;
}

std::string Store::dump(const char* skip_prefix, const char* only_prefix) const {
    std::string out;
    char b[200];
    for (const auto& d : defaults_) {
        if (!wanted(d.first, skip_prefix, only_prefix)) continue;
        const Value& v = m_.at(d.first);
        std::snprintf(b, sizeof b, "=%.9g,%.9g,%.9g,%.9g\n", double(v.v[0]), double(v.v[1]), double(v.v[2]), double(v.v[3]));
        out += d.first;
        out += b;
    }
    return out;
}

int Store::load(const std::string& text, const char* skip_prefix, const char* only_prefix) {
    std::istringstream in(text);
    std::string line;
    int n = 0;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = line.substr(0, eq);
        if (!wanted(key, skip_prefix, only_prefix)) continue;
        auto it = m_.find(key);
        if (it == m_.end()) continue;
        std::istringstream values(line.substr(eq + 1));
        Value next = it->second;
        int count = 0;
        bool valid = true;
        for (std::string field; std::getline(values, field, ',');) {
            char* end = nullptr;
            const float value = std::strtof(field.c_str(), &end);
            if (end == field.c_str() || *end != '\0' || !std::isfinite(value) || count == 4) { valid = false; break; }
            next.v[count++] = value;
        }
        if (valid && count && line.back() != ',' && validate(key, next)) { it->second = next; ++n; }
    }
    return n;
}

}  // namespace nuar
