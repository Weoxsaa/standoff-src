
// ================================================================================
// @project     ImGui Source
// @bot         t.me/imguisource_bot
// @channel_1   t.me/ImGui_Source_FIXNEY (ImGui Source)
// @channel_2   t.me/il2cpp_src (shit src 🧨)
// ================================================================================

// Value store behind the Nuar-style menu: every control reads/writes a named setting (bool, number, option index or RGBA colour).
// The ESP renderer reads the settings it implements through nuar::apply_to_config() (see bind.cpp); the rest is stored (and saved) but has no effect.
#pragma once
#include <array>
#include <string>
#include <unordered_map>
#include <vector>

namespace nuar {

struct Value { std::array<float, 4> v{0, 0, 0, 0}; };

class Store {
public:
    // First definition wins and records the default (used by reset).
    Value& def(const std::string& key, float f = 0.f) { auto it = m_.find(key); if (it == m_.end()) { it = m_.emplace(key, Value{{f, 0, 0, 0}}).first; defaults_.emplace_back(key, it->second); } return it->second; }
    Value& def_color(const std::string& key, float r, float g, float b, float a = 1.f) { auto it = m_.find(key); if (it == m_.end()) { it = m_.emplace(key, Value{{r, g, b, a}}).first; defaults_.emplace_back(key, it->second); bounds_[key] = {0.f, 1.f, 4, false, false}; } return it->second; }
    Value& def_range(const std::string& key, float f, float lo, float hi, bool integral = false, bool reject = false);
    Value* find(const std::string& key) { auto it = m_.find(key); return it == m_.end() ? nullptr : &it->second; }
    const Value* find(const std::string& key) const { auto it = m_.find(key); return it == m_.end() ? nullptr : &it->second; }
    bool b(const std::string& key) const { auto it = m_.find(key); return it != m_.end() && it->second.v[0] != 0.f; }
    float f(const std::string& key, float fallback = 0.f) const { auto it = m_.find(key); return it == m_.end() ? fallback : it->second.v[0]; }
    // Replace the stored value and the remembered default (used to start from the renderer's own defaults).
    void rebase(const std::string& key, const Value& v);
    void reset() { for (auto& d : defaults_) m_[d.first] = d.second; }
    // Reset only the keys that start with `prefix` / skip the keys that start with `skip` (interface settings are not part of configs).
    void reset_prefix(const std::string& prefix) { for (auto& d : defaults_) if (d.first.rfind(prefix, 0) == 0) m_[d.first] = d.second; }
    void reset_except(const std::string& skip) { for (auto& d : defaults_) if (d.first.rfind(skip, 0) != 0) m_[d.first] = d.second; }
    std::string dump(const char* skip_prefix = nullptr, const char* only_prefix = nullptr) const;   // key=v0[,v1,v2,v3] lines
    int load(const std::string& text, const char* skip_prefix = nullptr, const char* only_prefix = nullptr);   // returns number of keys applied
    const std::vector<std::pair<std::string, Value>>& defaults() const { return defaults_; }
private:
    struct Bounds { float lo, hi; int components; bool integral, reject; };
    bool validate(const std::string& key, Value& v) const;
    std::unordered_map<std::string, Bounds> bounds_;
    std::unordered_map<std::string, Value> m_;
    std::vector<std::pair<std::string, Value>> defaults_;
};

}  // namespace nuar
