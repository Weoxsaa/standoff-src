
// ================================================================================
// Проверенные сурсы в боте @imguisource_bot
// Официальный канал: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Второй канал: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

// Pages of the menu, transcribed from the running Nuar app (every page, tab and scroll position was captured on the device). Labels are Nuar's own
// Russian texts. Settings that the espFULL renderer implements are bound in bind.cpp; the others are stored and saved but have no effect.
#include "builder.h"

namespace nuar {


void build_details(Model& m, Store& s);   // details.cpp

void build_model(Model& m, Store& s) {
    Pg p{m, s};
    auto sec = [&](const char* name, const char* icon, bool profile = false) -> Section& { m.sections.emplace_back(); Section& x = m.sections.back(); x.name = name; x.icon = icon; x.profile_bar = profile; return x; };
    auto tab = [&](Section& x, const char* name) -> Page& { x.tabs.emplace_back(); x.tabs.back().name = name; return x.tabs.back().page; };

    // ------------------------------------------------------------------ Aim
    Section& aim = sec("Aim", "aim", true);
    {
        Page& pg = tab(aim, "Аимбот");
        pg.col[0] = {
            p.card("Аимбот", {p.seg("aim.mode", {"Обычный", "Доводка", "Silent"}), p.sld("Плавность", "aim.smooth", 1.f, 20.f, 6.f, 1, ""), p.sld("Инерция", "aim.inertia", 0.f, 100.f, 0.f, 0, "%", "Выкл."),
                           p.sld("Рандомизация", "aim.random", 0.f, 100.f, 0.f, 0, "%", "Выкл."), p.tg("При стрельбе", "aim.on_fire", true), p.tg("Возвращать прицел", "aim.return")}, "aim.enabled"),
            p.card("Выбор цели", {p.cmb("Приоритет", "aim.priority", {"По прицелу", "По дистанции", "По здоровью"}), p.cmb("Хитбоксы", "aim.hitbox", {"Голова", "Грудь", "Тело", "Ближайший"}),
                                 p.cmb("Сначала", "aim.first", {"По урону", "По видимости"}, 0, "", true), p.sld("Мультипоинт", "aim.multipoint", 0.f, 100.f, 0.f, 0, "%", "Выкл."),
                                 p.tg("Центр хитбокса", "aim.hb_center", false, "", true)}),
        };
        pg.col[1] = {
            p.card("Область", {p.seg("aim.area", {"Круг", "Экран", "360°"}), p.sld("FOV", "aim.fov", 1.f, 30.f, 5.f, 1, "°", "", "", "", true), p.tgcol("Рисовать FOV", "aim.fov_draw", "aim.fov_color", 1.f, 1.f, 1.f), p.tg("Радужный FOV", "aim.fov_rainbow")}),
            p.card("Индикаторы", {p.tgdot("Точка наведения", "aim.aimpoint", "aim.aimpoint_color", "", 1.f, 1.f, 1.f), p.tg("Радужная точка", "aim.target_rainbow")}),
            p.slim("Backtrack", "aim.backtrack"), p.slim("Экстраполяция", "aim.extrapolation"), p.slim("Интерполяция", "aim.interpolation"),
        };
        Page& pc = tab(aim, "Условия");
        pc.col[0] = {
            p.card("Активация", {p.sld("Реакция", "aim.reaction", 0.f, 1000.f, 0.f, 0, " мс", "Сразу"), p.sld("Менять цель через", "aim.switch_delay", 0.f, 1000.f, 0.f, 0, " мс", "Сразу"),
                                p.tg("Только в зуме", "aim.only_scoped"), p.tg("Готов к выстрелу", "aim.ready"), p.cmb("Пауза", "aim.pause", {"Не выбрано", "При прыжке", "При движении"})}),
        };
        pc.col[1] = {
            p.card("Видимость", {p.tg("Сквозь стены", "aim.walls"), p.tg("Сквозь дым", "aim.smoke")}),
            p.card("Фильтры", {p.cmb("Пропускать", "aim.skip", {"Неуязвимых", "Никого"}), p.sld("Дальность", "aim.range", 0.f, 200.f, 200.f, 0, " м", "", "Без лимита"), p.sld("Минимальный урон", "aim.min_damage", 0.f, 200.f, 0.f, 0, "", "Выкл.")}),
        };
        Page& ps = tab(aim, "Стрельба");
        ps.col[0] = {
            p.card("Точность", {p.tgc("Контроль отдачи", "aim.recoil", "recoil"), p.tg("Контроль разброса", "aim.spread")}),
            p.card("Тайминг", {p.tg("Ждать наведения", "aim.wait_aim"), p.cmb("Выжидать", "aim.hold", {"Не выбрано", "Короткий", "Длинный"}), p.tg("Буфер выстрела", "aim.buffer")}),
        };
        ps.col[1] = {
            p.card("Триггербот", {p.seg("trigger.mode", {"По прицелу", "По аимботу", "Оба"}), p.sld("Реакция", "trigger.reaction", 0.f, 500.f, 0.f, 0, " мс", "Сразу"),
                                 p.sld("Шанс попадания", "trigger.chance", 0.f, 100.f, 0.f, 0, "%", "Выкл."), p.sld("Покой оружия", "trigger.weapon_at_rest_percent", 0.f, 100.f, 0.f, 0, "%", "Выкл."), p.tgc("Отдельные условия", "trigger.cond", "trigger_cond")}, "trigger.enabled"),
            p.card("Автоматика", {p.tg("Автоскоп", "auto.scope"), p.tgc("Автостоп", "auto.stop", "autostop"), p.tg("Автонож", "auto.knife")}),
        };
    }

    // ------------------------------------------------------------------ Visuals
    Section& vis = sec("Visuals", "eye");
    {
        Page& pl = tab(vis, "Игроки");
        pl.col[0] = {
            p.card("ESP", {p.tgcol("Союзники", "vis.allies", "vis.allies.color", 0.2f, 0.6f, 1.f), p.cmb("Показывать", "vis.show", {"Всех", "Только видимых", "Только слышимых (нет)"})}, "vis.esp", false),
            p.card("Фигуры", {p.tgc("Бокс", "vis.box", "box", "vis.box.type"), p.tgc("Скелет", "vis.skeleton", "skeleton"), p.tgc("Хитбоксы", "vis.hitboxes", "hitboxes", "vis.hb.type")}),
            p.card("Указатели", {p.tgc("Линии", "vis.lines", "lines", "vis.lines.origin"), p.tgc("Стрелки вне экрана", "vis.arrows", "arrows"), p.tg("Радар", "vis.radar")}),
            p.card("Оформление", {p.sld("Масштаб", "vis.scale", 0.65f, 1.8f, 1.f, 2, "x"), p.tg("Обводка фигур", "vis.outline", true), p.tg("Обводка текста", "vis.text_outline", true),
                                 p.tg("Затухание вдали", "vis.fade_dist"), p.tg("Затухание при смерти", "vis.fade_death"),
                                 p.sld("Исчезает за", "vis.fade_death.time", 0.1f, 1.0f, 0.3f, 2, " s", "", "", "vis.fade_death", true), p.tg("Свечение", "vis.glow")}),
        };
        pl.col[1] = {
            p.card("Информация", {p.tgc("Аватар", "vis.avatar", "avatar", "vis.avatar.pos"), p.tgc("Ник", "vis.name", "name"), p.tgc("Дистанция", "vis.distance", "distance"), p.tgc("Пинг", "vis.ping", "ping"),
                                 p.tgc("Деньги", "vis.money", "money"), p.tgc("Оружие", "vis.weapon", "weapon"), p.tgc("Снаряжение", "vis.loadout", "loadout")}),
            p.card("Здоровье и броня", {p.tgc("Здоровье", "vis.health", "health", "vis.health.pos"), p.tgc("Броня", "vis.armor", "armor", "vis.armor.pos"), p.tgc("Здоровье числом", "vis.health_text", "health_text"),
                                        p.tgc("Броня числом", "vis.armor_text", "armor_text")}),
            p.card("Состояния", {p.tgc("С бомбой", "vis.st_bomb", "st_bomb"), p.tgc("С бронёй", "vis.st_armor", "st_armor"), p.tgc("В зуме", "vis.st_scope", "st_scope"), p.tgc("Ослеплён", "vis.st_blind", "st_blind"),
                                 p.tgc("Перезаряжается", "vis.st_reload", "st_reload"), p.tgc("Неуязвим", "vis.st_spawn", "st_spawn")}),
            p.card("Следы", {p.tgc("Шаги", "vis.steps", "steps"), p.tgc("Трейл", "vis.trail", "trail")}),
        };
        Page& md = tab(vis, "Модели");
        md.col[0] = {
            p.card("Chams", {p.tgc("Противники", "mod.enemy", "chams_enemy", "mod.enemy.style"), p.tgc("Союзники", "mod.ally", "chams_ally", "mod.ally.style"), p.cmb("Показывать", "mod.show", {"Всех", "Только видимых", "Только слышимых"}),
                            p.tgc("История позиций", "mod.history", "chams_history", "mod.history.style")}),
        };
        md.col[1] = {
            p.card("Chams на себе", {p.tgc("Тело", "mod.own_body", "chams_body", "mod.own_body.style"), p.tgc("Руки", "mod.own_hands", "chams_hands", "mod.own_hands.style"), p.tgc("Перчатки", "mod.own_gloves", "chams_gloves", "mod.own_gloves.style"),
                                    p.tgc("Оружие", "mod.own_weapon", "chams_weapon", "mod.own_weapon.style")}),
            p.card("Замена моделей", {p.tgc("Игроки", "mod.swap_players", "swap_players"), p.tgc("Свой персонаж", "mod.swap_self", "swap_self")}),
        };
        Page& cm = tab(vis, "Камера");
        cm.col[0] = {
            p.card("Камера", {p.tg("FOV камеры", "cam.fov"), p.tgc("От третьего лица", "cam.third", "third"), p.tg("Растянутый экран", "cam.stretch")}),
            p.card("Прицел", {p.tgc("Свой прицел", "cam.crosshair", "crosshair"), p.tgc("Прострел", "cam.wallbang", "wallbang")}),
        };
        cm.col[1] = {
            p.card("Оружие", {p.sld("Вбок", "cam.wx", -1.f, 1.f, 0.f, 2, " m"), p.sld("Вверх", "cam.wy", -1.f, 1.f, 0.f, 2, " m"), p.sld("Вперёд", "cam.wz", -1.f, 1.f, 0.f, 2, " m"), p.tg("FOV оружия", "cam.wfov"),
                              p.sld("Значение FOV", "cam.wfov.val", 45.f, 100.f, 45.f, 0, "°", "", "", "cam.wfov", true)}),
            p.card("Отключить эффекты", {p.tg("Ослепление", "cam.no_flash"), p.tg("Дым", "cam.no_smoke"), p.tg("Тряска камеры", "cam.no_shake"), p.tg("Покачивание оружия", "cam.no_sway"), p.tg("Прицел снайперки", "cam.no_scope"), p.tg("Зум прицела", "cam.no_zoom")}),
        };
        Page& wd = tab(vis, "Мир");
        wd.col[0] = {
            p.card("Объекты", {p.tgc("Оружие на земле", "wld.dropped", "dropped"), p.tgc("Таймер бомбы", "wld.bomb", "bomb")}),
            p.card("Эффекты сцены", {p.tgc("Погода", "wld.weather", "weather"), p.tgc("Круги от прыжка", "wld.jump", "jump")}),
        };
        wd.col[1] = {
            p.card("Окружение", {p.tgc("Подсветка карты", "wld.map_glow", "map_glow"), p.tgc("Небо", "wld.sky", "sky"), p.tgc("Туман", "wld.fog", "fog")}),
            p.card("Свет и цвет", {p.tg("Полное освещение", "wld.fullbright"), p.sld("Ночной режим", "wld.night", 0.f, 100.f, 0.f, 0, "%"), p.tgc("Bloom", "wld.bloom", "bloom"), p.tgc("Цветокоррекция", "wld.color", "colorcorr"), p.tg("Оттенок мира", "wld.tint")}),
        };
        Page& cb = tab(vis, "Бой");
        cb.col[0] = {
            p.card("Гранаты", {p.cmb("Чьи гранаты", "cmb.nade_whose", {"Мои, Союзников, Противников", "Мои", "Все"}), p.tgcol("Траектория", "cmb.nade_path", "cmb.nade_path.color", 0.4f, 0.75f, 1.f, 1.f, true),
                              p.tgdot("Точка падения", "cmb.nade_land", "cmb.nade_land.color", "nade_land", 1.f, 1.f, 1.f, true), p.tg("Иконка", "cmb.nade_icon", true),
                              p.tgcol("Таймер", "cmb.nade_timer", "cmb.nade_timer.color", 1.f, 1.f, 1.f, 1.f, true), p.tg("Вне экрана", "cmb.nade_off"), p.tgc("Зоны", "cmb.nade_zones", "nade_zones", "cmb.nade_zones.style", true)}, "cmb.nades"),
            p.card("Эффекты попаданий", {p.tgc("Призрак", "cmb.ghost", "hit_ghost"), p.tgc("Частицы", "cmb.particles", "hit_particles")}),
        };
        cb.col[1] = {
            p.card("Попадания", {p.tgc("Урон", "cmb.damage", "hit_damage"), p.tgc("Хитмаркер", "cmb.marker", "hit_marker"),
                                p.cmb("Хитсаунд", "cmb.sound",
                                      {"Без звука", "hit", "xp", "applepay", "hitmarker", "hit2", "osu", "discord",
                                       "sonic", "ping", "coin", "cash", "oof", "oof2", "error", "headshot"}),
                                p.tgc("Трассеры пуль", "cmb.tracers", "hit_tracers"), p.tgc("Логи попаданий", "cmb.logs", "hit_logs")}),
        };
    }

    // ------------------------------------------------------------------ Misc
    Section& misc = sec("Misc", "sliders");
    {
        Page& pg = misc.page;
        pg.col[0] = {
            p.card("Движение", {p.tg("Автострейф", "msc.strafe"), p.tg("Автопрыжок", "msc.bhop"), p.tg("Прыжок с края", "msc.edge"), p.tg("Быстрая остановка", "msc.stop")}),
            p.card("Антиаим", {p.cmb("Наклон", "msc.aa_pitch", {"Не менять", "Вверх", "Вниз", "Прямо", "Случайный", "Заданный"}), p.chev("Поворот", "aa_yaw", "msc.aa_yaw.type")}, "msc.aa", false),
        };
        pg.col[1] = {
            p.card("Матч", {p.tg("Автопринятие", "msc.autoaccept")}),
            p.card("Подмена", {p.tgc("Пинг", "msc.fake_ping", "fake_ping", "msc.fake_ping.mode"), p.tgc("Ник", "msc.fake_name", "fake_name")}),
        };
    }

    // ------------------------------------------------------------------ Skins
    Section& skins = sec("Skins", "sword");
    skins.skins = true;   // drawn by Menu::draw_skins from the skin pack


    // ------------------------------------------------------------------ Settings (gear page)
    {
        // interface settings (keys "ui.*" are not part of the configs)
        Card iface = p.card("Интерфейс", {p.cmb("Язык", "ui.lang", {"English", "Русский"}, 1), p.btn("Масштаб", "ui.scale"), p.cmb("Открытие меню", "ui.open", {"Полоска, Водяной знак", "Полоска", "Водяной знак"})});
        iface.bottom_pad = 9.f;
        Card wm = p.card("Водяной знак", {p.info("Всегда виден с пробной лицензией", 99.f), p.mcmb("Содержимое", "ui.wm.content", {"Логотип", "Nuar", "nuar.cc", "Версия"}, 15, true, true),
                                           p.sld("Непрозрачность", "ui.wm.alpha", 20.f, 100.f, 95.f, 0, "%", "", "", "", true)}, "ui.wm.on", true);
        wm.bottom_pad = 30.f;
        Card look = p.card("Оформление", {p.cmb("Тема", "ui.theme", {"Тёмная", "Светлая"}), p.swpick("Цвет меню", "ui.accent", 0.2902f, 0.5608f, 1.f), p.palette("ui.accent"),
                                           p.cmb("Скругление", "ui.round", {"Малое", "Среднее", "Большое"}, 1), p.cmb("Скроллбар", "ui.scroll", {"Тонкий", "Средний", "Широкий"}),
                                           p.sld("Непрозрачность меню", "ui.opacity", 30.f, 100.f, 100.f, 0, "%")});
        look.bottom_pad = 30.f;
        Card about = p.card("Nuar", {p.info("Версия 1.1.0 · сборка 308", 87.f), p.info("nuar.cc · @NuarDLC", 87.f), p.btn("Сбросить настройки меню", "ui.reset")});
        about.bottom_pad = 6.f;
        m.settings.col[0] = {iface, wm};
        m.settings.col[1] = {look, about};
    }

    build_details(m, s);
}

}  // namespace nuar
