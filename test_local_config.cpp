
// ================================================================================
// Наш телеграм бот: t.me/imguisource_bot
// Наш канал ImGui Source: t.me/ImGui_Source_FIXNEY
// Второй канал shit src 🧨: t.me/il2cpp_src
// ================================================================================

#include "ui/nuar/store.h"
#include "ui/nuar/config_manager.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <unistd.h>

int main() {
    nuar::Store s;
    s.def_color("theme.color", .2f, .3f, .4f, 1.f);
    s.def_range("skin.sel.Перчатки", 2.f, -1.f, 10.f, true, true);
    s.def_range("ui.scale", 1.f, .5f, 1.6f);
    assert(s.load("theme.color=nan,0,0,0\nui.scale=inf\nui.scale=1oops\nui.scale=1,\n") == 0);
    assert(s.f("ui.scale") == 1.f);
    assert(s.load("theme.color=0.123456789\n") == 1);
    assert(s.find("theme.color")->v[3] == 1.f);
    assert(s.load("ui.scale=1e30\ntheme.color=9,-4,0.5,2\n") == 2);
    assert(s.f("ui.scale") == 1.6f && s.find("theme.color")->v[0] == 1.f && s.find("theme.color")->v[1] == 0.f);
    assert(s.load("skin.sel.Перчатки=1e30\nskin.sel.Перчатки=2.5\nskin.sel.Перчатки=-2\n") == 0);
    assert(s.f("skin.sel.Перчатки") == 2.f);
    assert(s.load("skin.sel.Перчатки=-1\n") == 1 && s.f("skin.sel.Перчатки") == -1.f);
    nuar::Store copy = s;
    copy.reset();
    assert(copy.load(s.dump()) == 3);
    assert(copy.find("theme.color")->v == s.find("theme.color")->v);
    char dir[] = "/tmp/nurar-config-test-XXXXXX";
    assert(mkdtemp(dir));
    nuar::ConfigManager cfg;
    cfg.set_dir(dir);
    assert(cfg.save("test", s.dump()));
    cfg.set_active("test"); cfg.set_autoload("test");
    assert(cfg.rename("test", "renamed"));
    cfg.set_dir(dir);
    assert(cfg.active() == "renamed" && cfg.autoload() == "renamed");
    std::string data, name;
    assert(cfg.load("renamed", data) && data == s.dump());
    auto code = cfg.share("renamed");
    assert(code.size() == 11 && cfg.import_code(code, name, data));
    assert(name == "renamed" && data == s.dump());
    assert(!cfg.save("../escape", data));
    const std::string large(2u * 1024u * 1024u + 1u, 'x');
    assert(!cfg.save("renamed", large));
    assert(cfg.load("renamed", data) && data == s.dump());
    std::filesystem::create_directory(std::string(dir) + "/directory.cfg");
    assert(!cfg.exists("directory") && !cfg.load("directory", data));
    std::filesystem::create_symlink(std::string(dir) + "/renamed.cfg", std::string(dir) + "/symlink.cfg");
    assert(!cfg.exists("symlink") && !cfg.load("symlink", data));
    assert(cfg.list().size() == 1);
    const std::string long_name(48, 'a');
    assert(cfg.save(long_name, "test"));
    const auto unique = cfg.unique_name(long_name);
    assert(cfg.valid_name(unique) && unique != long_name && !cfg.exists(unique));
    assert(cfg.unique_name("../invalid").empty());
    { std::ofstream f(std::string(dir) + "/share/AAAAAAAAAAA"); f << "# name=../bad\nbody"; }
    assert(!cfg.import_code("AAAAAAAAAAA", name, data));
    assert(cfg.remove("renamed"));
    assert(cfg.active().empty() && cfg.autoload().empty());
    std::filesystem::remove_all(dir);
    std::puts("local config persistence tests passed");
}
