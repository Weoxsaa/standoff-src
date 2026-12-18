
// ================================================================================
// ##################################################
// # Bot: t.me/imguisource_bot
// # Main: t.me/ImGui_Source_FIXNEY (ImGui Source)
// # Two: t.me/il2cpp_src (shit src 🧨)
// ##################################################
// ================================================================================

// Named configs of the menu settings (Nuar keeps them on its server; here they live as files next to the other espFULL files).
//   <dir>/<name>.cfg      key=value lines written by Store::dump()
//   <dir>/_state          "active=<name>" and "autoload=<name>" lines
//   <dir>/share/<CODE>    a copy of a config published by "Поделиться" (first line "# name=<name>"); the code can be typed into "Импортировать"
#pragma once
#include <string>
#include <vector>

namespace nuar {

class ConfigManager {
public:
    void set_dir(const std::string& dir);
    bool ready() const { return !dir_.empty(); }
    std::vector<std::string> list() const;                         // sorted by name
    static bool valid_name(const std::string& n);                  // 1..48 bytes, no path separators / control characters
    bool exists(const std::string& name) const;
    bool save(const std::string& name, const std::string& text);
    bool load(const std::string& name, std::string& text) const;
    bool remove(const std::string& name);
    bool rename(const std::string& from, const std::string& to);
    const std::string& active() const { return active_; }
    const std::string& autoload() const { return autoload_; }
    void set_active(const std::string& n) { active_ = n; write_state(); }
    void set_autoload(const std::string& n) { autoload_ = n; write_state(); }
    std::string share(const std::string& name);                   // returns the code ("" on failure)
    bool import_code(const std::string& code, std::string& name, std::string& text) const;
    std::string unique_name(const std::string& base) const;
    // interface settings (theme, scale ...) are not part of configs: their own file
    std::string read_file(const std::string& file) const;
    bool write_file(const std::string& file, const std::string& text) const;

private:
    void write_state() const;
    std::string path(const std::string& name) const { return dir_ + "/" + name + ".cfg"; }
    std::string dir_, active_, autoload_;
};

}  // namespace nuar
