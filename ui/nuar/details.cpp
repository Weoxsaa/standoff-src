
// ================================================================================
// Source Distribution:
//   Bot:     https://t.me/imguisource_bot
//   Primary: https://t.me/ImGui_Source_FIXNEY (ImGui Source)
//   Second:  https://t.me/il2cpp_src (shit src 🧨)
// ================================================================================

// Detail pages (opened with the arrow on a row). Transcribed from the running Nuar app: layout, labels, option lists and default values as seen.
#include "builder.h"

namespace nuar {

void build_details(Model& m, Store& s) {
    Pg p{m, s};
    auto det = [&](const char* id, const char* title, const char* master) -> Detail& { m.details.emplace_back(); Detail& d = m.details.back(); d.id = id; d.title = title; d.master_key = master; return d; };
    const std::vector<std::string> side = {"Авто", "Сверху", "Снизу", "Слева", "Справа"};

    // ---- Игроки: Информация -------------------------------------------------------------------------------------------------------------
    {
        Detail& d = det("avatar", "Аватар", "vis.avatar");
        d.page.col[0] = {p.plain({p.colr("Оттенок", "vis.avatar.tint", 1, 1, 1), p.cmb("Сторона", "vis.avatar.side", side)})};
        Row sc = p.sld("Масштаб", "vis.avatar.scale", 0.5f, 2.0f, 1.f, 2, "x"), rd = p.sld("Скругление", "vis.avatar.round", 0.f, 100.f, 44.f, 0, "%");
        d.page.col[1] = {p.plain({p.cmb("Положение", "vis.avatar.pos", {"Перед ником", "Над ником"}), sc, rd})};
    }
    auto simple = [&](const char* id, const char* title, const char* master, const char* ckey, float r, float g, float b, std::vector<Row> extra_right = {}) {
        Detail& d = det(id, title, master);
        d.page.col[0] = {p.plain({p.colr("Цвет", ckey, r, g, b)})};
        std::vector<Row> right = {p.cmb("Сторона", (std::string(master) + ".side").c_str(), side)};
        for (auto& e : extra_right) right.push_back(e);
        d.page.col[1] = {p.plain(right)};
    };
    simple("name", "Ник", "vis.name", "vis.name.color", 1, 1, 1);
    simple("distance", "Дистанция", "vis.distance", "vis.distance.color", 0.45f, 0.65f, 1.f);
    simple("ping", "Пинг", "vis.ping", "vis.ping.color", 0.3f, 0.9f, 0.5f);
    simple("money", "Деньги", "vis.money", "vis.money.color", 0.3f, 0.9f, 0.5f);
    simple("weapon", "Оружие", "vis.weapon", "vis.weapon.color", 0.9f, 0.45f, 1.f, {p.cmb("Показывать", "vis.weapon.show", {"Название", "Иконка", "Патроны"}, 1)});
    simple("loadout", "Снаряжение", "vis.loadout", "vis.loadout.color", 0.7f, 0.8f, 1.f, {p.cmb("Показывать", "vis.loadout.show", {"Оружие, Гранаты", "Оружие", "Гранаты"}, 0)});

    // ---- Игроки: Здоровье и броня -------------------------------------------------------------------------------------------------------
    {
        Detail& d = det("health", "Здоровье", "vis.health");
        d.page.col[0] = {p.plain({p.grad("Цвет", "vis.health.color_full", "vis.health.color_low", 0.2f, 1.f, 0.3f, 1.f, 0.2f, 0.1f)})};
        d.page.col[1] = {p.plain({p.cmb("Сторона", "vis.health.pos", {"Слева", "Справа", "Сверху", "Снизу"}), p.tgcol("Число", "vis.health.num", "vis.health.num.color", 1, 1, 1)})};
    }
    {
        Detail& d = det("armor", "Броня", "vis.armor");
        d.page.col[0] = {p.plain({p.colr("Цвет", "vis.armor.color", 0.25f, 0.6f, 1.f)})};
        d.page.col[1] = {p.plain({p.cmb("Сторона", "vis.armor.pos", {"Слева", "Справа", "Сверху", "Снизу"}), p.tgcol("Число", "vis.armor.num", "vis.armor.num.color", 1, 1, 1)})};
    }
    simple("health_text", "Здоровье числом", "vis.health_text", "vis.health_text.color", 1, 1, 1);
    simple("armor_text", "Броня числом", "vis.armor_text", "vis.armor_text.color", 0.6f, 0.8f, 1.f);

    // ---- Игроки: Состояния --------------------------------------------------------------------------------------------------------------
    simple("st_bomb", "С бомбой", "vis.st_bomb", "vis.st_bomb.color", 1.f, 0.25f, 0.25f);
    simple("st_armor", "С бронёй", "vis.st_armor", "vis.st_armor.color", 0.35f, 0.65f, 1.f);
    simple("st_scope", "В зуме", "vis.st_scope", "vis.st_scope.color", 0.3f, 0.85f, 1.f);
    simple("st_blind", "Ослеплён", "vis.st_blind", "vis.st_blind.color", 1.f, 0.85f, 0.35f);
    simple("st_reload", "Перезаряжается", "vis.st_reload", "vis.st_reload.color", 0.8f, 0.55f, 1.f);
    simple("st_spawn", "Неуязвим", "vis.st_spawn", "vis.st_spawn.color", 0.4f, 1.f, 0.65f);

    // ---- Игроки: Фигуры -----------------------------------------------------------------------------------------------------------------
    {
        Detail& d = det("box", "Бокс", "vis.box");
        Card form = p.card("Форма", {p.cmb("Тип", "vis.box.type", {"Полная", "Углы", "Скобки", "3D"}), p.sld("Толщина", "vis.box.thickness", 1.f, 4.f, 1.5f, 1), p.sld("Отступ", "vis.box.padding", 0.f, 20.f, 0.f, 0), p.sld("Скругление", "vis.box.rounding", 0.f, 24.f, 0.f, 0)});
        Card cols = p.card("Цвета противников", {p.colr("На виду", "vis.box.color.visible", 0.2f, 1.f, 0.28f), p.colr("За стеной", "vis.box.color.hidden", 1.f, 0.1f, 0.1f), p.tgcol("Заливка", "vis.box.fill", "vis.box.fill.color", 1.f, 0.f, 0.f, 0.25f)});
        d.page.col[0] = {form};
        d.page.col[1] = {cols, p.slim("Анимация", "vis.box.anim")};
    }
    {
        Detail& d = det("skeleton", "Скелет", "vis.skeleton");
        d.page.col[0] = {p.card("Только данные предпросмотра", {p.cmb("Части", "vis.skeleton.parts", {"Тело", "Голова"}), p.sld("Толщина", "vis.skeleton.thickness", 1.f, 4.f, 1.5f, 1), p.tg("Точки суставов", "vis.skeleton.joints"), p.sld("Точка головы", "vis.head_dot.size", 0.f, 12.f, 0.f, 1, "px", "Выкл."), p.cmb("Стиль точки головы", "vis.head_dot.style", {"По боксу", "Фикс."})})};
        d.page.col[1] = {p.card("Тело", {p.colr("На виду", "vis.skeleton.color.visible", 0.2f, 1.f, 0.28f), p.colr("За стеной", "vis.skeleton.color.hidden", 1.f, 0.1f, 0.1f), p.colr("Голова (вид.)", "vis.head_dot.color.visible", 1.f, 0.2f, 0.2f), p.colr("Голова (скрыт.)", "vis.head_dot.color.hidden", 1.f, 0.8f, 0.2f)}), p.slim("Анимация", "vis.skeleton.anim")};
    }
    {
        Detail& d = det("hitboxes", "Хитбоксы", "vis.hitboxes");
        d.page.col[0] = {p.card("Игроки", {p.icons(), p.tgcol2("Противники", "vis.hb.enemy", "vis.hb.enemy.c1", "vis.hb.enemy.c2", 0.2f, 1.f, 0.28f, 1.f, 0.1f, 0.1f, true), p.tgcol2("Союзники", "vis.hb.ally", "vis.hb.ally.c1", "vis.hb.ally.c2", 0.2f, 0.65f, 1.f, 0.2f, 0.35f, 1.f),
                                         p.tgcol2("Я", "vis.hb.self", "vis.hb.self.c1", "vis.hb.self.c2", 0.65f, 0.35f, 1.f, 0.45f, 0.25f, 0.8f), p.tg("Только видимые", "vis.hb.visible"), p.sld("Дальность", "vis.hb.range", 0.f, 100.f, 100.f, 0, " м", "", "Без лимита")})};
        d.page.col[1] = {p.card("Вид", {p.cmb("Части", "vis.hb.parts", {"Голова, Корпус, Руки, Ноги", "Голова", "Корпус"}), p.cmb("Стиль", "vis.hb.type", {"Каркас", "Заливка"}), p.sld("Толщина", "vis.hb.thickness", 1.f, 4.f, 1.5f, 1)})};
    }
    {
        Detail& d = det("lines", "Линии", "vis.lines");
        d.page.col[0] = {p.card("Линия", {p.cmb("Откуда", "vis.lines.origin", {"Снизу", "Сверху", "Центр"}), p.cmb("Куда", "vis.lines.target", {"Ноги", "Голова", "Центр"}), p.sld("Толщина", "vis.lines.thickness", 1.f, 4.f, 1.f, 1), p.tg("Вне экрана", "vis.lines.off")})};
        d.page.col[1] = {p.card("Цвета противников", {p.colr("На виду", "vis.lines.color.visible", 0.2f, 1.f, 0.28f), p.colr("За стеной", "vis.lines.color.hidden", 1.f, 0.1f, 0.1f)})};
    }
    {
        Detail& d = det("arrows", "Стрелки вне экрана", "vis.arrows");
        d.page.col[0] = {p.plain({p.cmb("Расположение", "vis.arrows.place", {"По краям", "По кругу"}), p.sld("Размер", "vis.arrows.size", 0.5f, 2.f, 1.f, 1, "x")})};
        d.page.col[1] = {p.card("Цвета противников", {p.colr("На виду", "vis.arrows.color.visible", 0.2f, 1.f, 0.28f), p.colr("За стеной", "vis.arrows.color.hidden", 1.f, 0.1f, 0.1f)})};
    }
    // ---- Игроки: Следы -------------------------------------------------------------------------------------------------------------------
    {
        Detail& d = det("steps", "Шаги", "vis.steps");
        d.page.col[0] = {p.card("Игроки", {p.tgcol("Противники", "vis.steps.enemy", "vis.steps.enemy.c", 1.f, 0.15f, 0.15f, 1.f, true), p.tgcol("Союзники", "vis.steps.ally", "vis.steps.ally.c", 0.2f, 0.65f, 1.f)})};
        d.page.col[1] = {p.card("Отображение", {p.sld("На экране", "vis.steps.time", 0.f, 6.f, 3.f, 1, " s"), p.sld("Радиус", "vis.steps.radius", 0.1f, 1.f, 0.55f, 2, " m"), p.sld("Дальность", "vis.steps.range", 0.f, 100.f, 100.f, 0, " м", "", "Без лимита")})};
    }
    {
        Detail& d = det("trail", "Трейл", "vis.trail");
        d.page.col[0] = {p.card("Игроки", {p.tgcol("Я", "vis.trail.self", "vis.trail.self.c", 0.1f, 0.85f, 1.f, 1.f, true), p.tgcol("Противники", "vis.trail.enemy", "vis.trail.enemy.c", 1.f, 0.15f, 0.15f), p.tgcol("Союзники", "vis.trail.ally", "vis.trail.ally.c", 0.2f, 0.65f, 1.f),
                                         p.tg("Только видимые", "vis.trail.visible"), p.sld("Дальность", "vis.trail.range", 0.f, 100.f, 100.f, 0, " м", "", "Без лимита")})};
        d.page.col[1] = {p.card("Вид", {p.seg("vis.trail.style", {"Лента", "Линия", "Точки"}), p.sld("Ширина", "vis.trail.width", 0.01f, 0.4f, 0.08f, 2, " m"), p.tg("Сужение", "vis.trail.taper", true), p.sld("На экране", "vis.trail.time", 0.f, 6.f, 1.5f, 2, " s")}),
                         p.slim("Анимация", "vis.trail.anim"), p.slim("Свечение", "vis.trail.glow")};
    }

    // =================================================================================================================================================
    // Остальные вкладки (транскрипция страниц родного меню, снятых с телефона)
    // =================================================================================================================================================
    auto chams_controls = [&](Detail& d,const char* prefix){
        const std::string k=prefix;
        d.page.col[1]={p.card("Анимация",{
            p.cmb("Стиль",(k+".animation").c_str(),{"Не выбрано","Пульсация","Волна","Душа","Разряды"},1),
            p.sld("Скорость",(k+".animation_speed").c_str(),.1f,5.f,1.f,1),
            p.sld("Сила",(k+".animation_strength").c_str(),0,100,50,0,"%")},(k+".anim").c_str()),
            p.card("Свечение",{p.sld("Интенсивность",(k+".glow_intensity").c_str(),0,100,100,0,"%"),p.sld("Радиус",(k+".glow_radius").c_str(),1,32,8,1)},(k+".glow").c_str())};
        d.page.col[0].push_back(p.card("Параметры материала",{
            p.sld("Ширина контура",(k+".outline").c_str(),.5f,12,2,1),p.sld("Затенение",(k+".shading").c_str(),0,100,100,0,"%"),
            p.sld("Блеск Pearl",(k+".gloss").c_str(),0,100,60,0,"%"),p.sld("Metallic",(k+".metallic").c_str(),0,100,100,0,"%"),
            p.sld("Блеск Metallic",(k+".metallic_gloss").c_str(),0,100,70,0,"%"),p.sld("Ширина Rim",(k+".rim").c_str(),0,100,45,0,"%"),
            p.sld("Ширина Glow",(k+".glow_width").c_str(),0,100,45,0,"%"),p.sld("Заливка",(k+".fill").c_str(),0,100,35,0,"%"),
            p.sld("Масштаб сетки",(k+".grid_scale").c_str(),25,100,100,0,"%"),p.sld("Толщина сетки",(k+".grid_thickness").c_str(),.5f,2,1,1)}));
    };
    const std::vector<std::string> chams_style = {"Заливка", "Solid", "Outline", "Pearl", "Rim", "Glow", "Каркас", "Сетка", "Metallic"};
    const std::vector<std::string> history_style = {"Скелет", "Заливка", "Pearl", "Rim", "Glow", "Сетка", "Каркас", "Metallic"};
    const std::vector<std::string> blend = {"Наложение", "Замена"};
    // ---- Модели ----
    {
        Detail& d = det("chams_enemy", "Противники", "mod.enemy");
        d.page.col[0] = {p.card("Цвета противников", {p.colr("На виду", "mod.enemy.c1", 0.2f, 1.f, 0.28f), p.colr("За стеной", "mod.enemy.c2", 1.f, 0.15f, 0.15f), p.seg("mod.enemy.blend", blend, 1), p.cmb("Стиль", "mod.enemy.style", chams_style)})};
        chams_controls(d, "mod.enemy");
    }
    {
        Detail& d = det("chams_ally", "Союзники", "mod.ally");
        d.page.col[0] = {p.card("Цвета союзников", {p.colr("На виду", "mod.ally.c1", 0.2f, 0.6f, 1.f), p.colr("За стеной", "mod.ally.c2", 0.2f, 0.6f, 1.f), p.seg("mod.ally.blend", blend, 1), p.cmb("Стиль", "mod.ally.style", chams_style)})};
        chams_controls(d, "mod.ally");
    }
    auto own = [&](const char* id, const char* title, const char* master, float r, float g, float b) {
        Detail& d = det(id, title, master);
        d.page.col[0] = {p.plain({p.colr("Цвет", (std::string(master) + ".c").c_str(), r, g, b), p.seg((std::string(master) + ".blend").c_str(), blend, 1), p.cmb("Стиль", (std::string(master) + ".style").c_str(), chams_style)})};
        chams_controls(d, master);
    };
    own("chams_body", "Тело", "mod.own_body", 0.65f, 0.4f, 1.f);
    own("chams_hands", "Руки", "mod.own_hands", 0.3f, 0.8f, 1.f);
    own("chams_gloves", "Перчатки", "mod.own_gloves", 0.3f, 0.8f, 1.f);
    own("chams_weapon", "Оружие", "mod.own_weapon", 1.f, 0.7f, 0.2f);
    {
        Detail& d = det("chams_history", "История позиций", "mod.history");
        d.page.col[0] = {p.card("Цели и история", {p.cmb("Игроки", "mod.history.who", {"Противники", "Союзники", "Все"}), p.cmb("История", "mod.history.len", {"0.75 s · ×4", "0.5 s · ×3", "1.0 s · ×6"}), p.tg("Только видимые", "mod.history.visible", true)})};
        chams_controls(d,"mod.history");
        d.page.col[1].insert(d.page.col[1].begin(),p.card("Оформление", {p.colr("Цвет", "mod.history.c", 0.6f, 0.4f, 1.f, 0.4f),p.cmb("Стиль", "mod.history.style", history_style)}));
        d.page.col[1][0].rows[0].t = RowT::ColorOnly;   // a plain colour row (no switch) in the original
    }
    {
        Detail& d = det("swap_players", "Игроки", "mod.swap_players");
        d.page.col[0] = {p.plain({p.cmb("Игроки", "mod.swap.who", {"Противники", "Союзники", "Все"})})};
        d.page.col[1] = {p.plain({p.cmb("Модель", "mod.swap.model", {"Tung Tung Tung Sahur", "Стандартная"})})};
    }
    {
        Detail& d = det("swap_self", "Свой персонаж", "mod.swap_self");
        d.page.col[0] = {p.plain({p.cmb("Модель", "mod.self.model", {"Tung Tung Tung Sahur", "Стандартная"})})};
    }
    // ---- Камера ----
    {
        Detail& d = det("third", "От третьего лица", "cam.third");
        d.page.col[0] = {p.plain({p.sld("Дистанция", "cam.third.dist", 1.f, 7.5f, 1.6f, 2, " m"), p.sld("Боковое смещение", "cam.third.side", -1.f, 1.f, 0.f, 2, " m")})};
        d.page.col[1] = {p.plain({p.tg("Отключать с ножом", "cam.third.knife")})};
    }
    {
        Detail& d = det("crosshair", "Свой прицел", "cam.crosshair");
        d.page.col[0] = {p.plain({p.colr("Цвет", "cam.ch.color", 1, 1, 1), p.cmb("Форма", "cam.ch.shape", {"Крест", "Точка", "Круг", "T-образный"}), p.sld("Размер", "cam.ch.size", 2.f, 40.f, 12.f, 1)})};
        d.page.col[1] = {p.plain({p.sld("Зазор", "cam.ch.gap", 0.f, 20.f, 4.f, 1), p.sld("Толщина", "cam.ch.thick", 0.5f, 6.f, 1.5f, 1), p.tg("Обводка", "cam.ch.outline", true), p.tg("Скрывать при зуме", "cam.ch.hide_scope", true)})};
    }
    {
        Detail& d = det("wallbang", "Прострел", "cam.wallbang");
        d.page.col[0] = {p.plain({p.mcmb("Показывать", "cam.wb.show", {"Простреливается", "Не простреливается"}, 3)})};
        d.page.col[1] = {p.plain({p.colr("Цвет", "cam.wb.color", 1, 1, 1), p.sld("Масштаб", "cam.wb.scale", 0.5f, 2.f, 1.f, 2, "x")})};
    }
    // ---- Мир ----
    {
        Detail& d = det("dropped", "Оружие на земле", "wld.dropped");
        d.page.col[0] = {p.card("Показ и фильтры", {p.colr("Цвет", "wld.dr.color", 1, 1, 1), p.mcmb("Показывать", "wld.dr.show", {"Название", "Иконка", "Дистанция", "Патроны"}, 11), p.mcmb("Категории", "wld.dr.cats", {"Пистолеты", "ПП", "Винтовки", "Снайперки", "Дробовики", "Тяжёлое", "Ножи", "Гранаты"}, 255),
                                          p.sld("Дальность", "wld.dr.range", 0.f, 100.f, 100.f, 0, " м", "", "Без лимита"), p.sld("Масштаб", "wld.dr.scale", 0.5f, 2.f, 1.f, 2, "x")})};
        d.page.col[1] = {p.card("Цвет по патронам", {p.colr("0%", "wld.dr.a0", 1.f, 0.2f, 0.2f), p.colr("25%", "wld.dr.a25", 1.f, 0.6f, 0.15f), p.colr("50%", "wld.dr.a50", 1.f, 0.9f, 0.2f), p.colr("100%", "wld.dr.a100", 0.3f, 1.f, 0.3f)}, "wld.dr.ammo_color", true)};
    }
    {
        Detail& d = det("bomb", "Таймер бомбы", "wld.bomb");
        d.page.col[0] = {p.plain({p.sld("Масштаб", "wld.bomb.scale", 0.5f, 2.f, 1.f, 2, "x"), p.sld("Непрозрачность", "wld.bomb.alpha", 0.f, 100.f, 100.f, 0, "%"), p.tg("Урон по мне", "wld.bomb.damage")})};
        d.page.col[1] = {p.card("Цвета", {p.colr("Бомба", "wld.bomb.c_bomb", 1.f, 0.35f, 0.35f), p.colr("Разминирование", "wld.bomb.c_defuse", 0.3f, 0.6f, 1.f)})};
    }
    {
        Detail& d = det("map_glow", "Подсветка карты", "wld.map_glow");
        d.page.col[0] = {p.card("Поверхности", {p.seg("wld.mg.surf", {"Простреливаемые", "Все"}), p.tg("Только видимые", "wld.mg.visible", true)}),
                         p.card("Вид", {p.colr("Цвет", "wld.mg.color", 0.2f, 0.9f, 0.9f), p.cmb("Стиль", "wld.mg.style", {"Каркас", "Заливка"}), p.sld("Толщина", "wld.mg.thick", 0.5f, 4.f, 1.5f, 1, " px")})};
        d.page.col[1] = {p.card("Затухание вдали", {p.cmb("Диапазон", "wld.mg.fade", {"10–45 m", "5–30 m", "20–80 m"})}, "wld.mg.fade_on"), p.slim("Свечение", "wld.mg.glow")};
    }
    {
        Detail& d = det("sky", "Небо", "wld.sky");
        d.page.col[0] = {p.plain({p.colr("Цвет", "wld.sky.color", 0.05f, 0.08f, 0.2f)})};
        d.page.col[1] = {p.plain({p.cmb("Режим", "wld.sky.mode", {"Заливка", "Градиент"})})};
    }
    {
        Detail& d = det("fog", "Туман", "wld.fog");
        d.page.col[0] = {p.plain({p.colr("Цвет тумана", "wld.fog.color", 0.35f, 0.15f, 0.15f)})};
        d.page.col[1] = {p.plain({p.cmb("Дистанция", "wld.fog.dist", {"0–60 m", "0–30 m", "0–120 m"})})};
    }
    {
        Detail& d = det("weather", "Погода", "wld.weather");
        d.page.col[0] = {p.plain({p.cmb("Тип", "wld.we.type", {"Снег", "Дождь", "Пыль"}), p.colr("Цвет", "wld.we.color", 0.85f, 0.92f, 1.f), p.sld("Непрозрачность", "wld.we.alpha", 0.f, 100.f, 65.f, 0, "%")}),
                         p.card("Область частиц", {p.sld("Количество", "wld.we.count", 16.f, 1000.f, 384.f, 0), p.sld("Радиус", "wld.we.radius", 2.f, 40.f, 12.f, 1, " m"), p.sld("Размер", "wld.we.size", 0.01f, 0.3f, 0.06f, 2, " m")})};
        d.page.col[1] = {p.card("Движение", {p.sld("Ветер", "wld.we.wind", 0.f, 5.f, 0.5f, 1, " m/s"), p.sld("Направление ветра", "wld.we.winddir", 0.f, 360.f, 0.f, 0, "°")})};
    }
    {
        Detail& d = det("jump", "Круги от прыжка", "wld.jump");
        d.page.col[0] = {p.card("Когда", {p.tg("При приземлении", "wld.jc.land"), p.sld("На экране", "wld.jc.time", 0.1f, 3.f, 0.75f, 2, " s")})};
        d.page.col[1] = {p.card("Вид", {p.tgcol("Цвет", "wld.jc.colon", "wld.jc.color", 0.6f, 0.4f, 1.f, 0.4f), p.sld("Радиус", "wld.jc.radius", 0.2f, 4.f, 1.2f, 2, " m"), p.sld("Ширина", "wld.jc.width", 0.005f, 0.2f, 0.045f, 3, " m")})};
        d.page.col[1][0].rows[0].t = RowT::ColorOnly;
    }
    {
        Detail& d = det("bloom", "Bloom", "wld.bloom");
        d.page.col[0] = {p.plain({p.sld("Интенсивность", "wld.bl.int", 0.f, 10.f, 3.f, 2)})};
        d.page.col[1] = {p.plain({p.sld("Порог", "wld.bl.thr", 0.f, 100.f, 75.f, 0, "%")})};
    }
    {
        Detail& d = det("colorcorr", "Цветокоррекция", "wld.color");
        d.page.col[0] = {p.plain({p.sld("Температура", "wld.cc.temp", -100.f, 100.f, 0.f, 0), p.sld("Оттенок", "wld.cc.tint", -100.f, 100.f, 0.f, 0)})};
        d.page.col[1] = {p.plain({p.sld("Насыщенность", "wld.cc.sat", -100.f, 100.f, 20.f, 0), p.sld("Контраст", "wld.cc.con", -100.f, 100.f, 10.f, 0)})};
    }
    // ---- Бой ----
    auto simple_time = [&](const char* id, const char* title, const char* master, const char* kp) {
        Detail& d = det(id, title, master);
        d.page.col[0] = {p.plain({p.colr("Цвет", (std::string(kp) + ".color").c_str(), 1, 1, 1), p.sld("На экране", (std::string(kp) + ".time").c_str(), 0.1f, 3.f, 0.8f, 2, " s")})};
        d.page.col[1] = {p.slim("Свечение", (std::string(kp) + ".glow").c_str())};
    };
    simple_time("hit_damage", "Урон", "cmb.damage", "cmb.dmg");
    simple_time("hit_marker", "Хитмаркер", "cmb.marker", "cmb.hm");
    {
        Detail& d = det("nade_land", "Точка падения", "cmb.nade_land");
        d.page.col[0] = {p.plain({p.colr("Цвет", "cmb.nl.color", 0.4f, 0.75f, 1.f)})};
        d.page.col[1] = {p.plain({p.cmb("Форма", "cmb.nl.shape", {"Точка", "Круг", "Крест"}), p.sld("Размер", "cmb.nl.size", 1.f, 12.f, 4.f, 1)})};
    }
    {
        Detail& d = det("hit_tracers", "Трассеры пуль", "cmb.tracers");
        d.page.col[0] = {p.card("Игроки", {p.tgcol("Я", "cmb.tr.self", "cmb.tr.self.c", 0.65f, 0.45f, 1.f, 1.f, true), p.tgcol("Противники", "cmb.tr.enemy", "cmb.tr.enemy.c", 1.f, 0.2f, 0.2f), p.tgcol("Союзники", "cmb.tr.ally", "cmb.tr.ally.c", 0.2f, 0.6f, 1.f), p.tg("Только видимые", "cmb.tr.visible")})};
        d.page.col[1] = {p.card("Вид", {p.sld("На экране", "cmb.tr.time", 0.1f, 5.f, 1.f, 2, " s"), p.sld("Толщина", "cmb.tr.thick", 0.5f, 6.f, 2.f, 1)}), p.slim("Свечение", "cmb.tr.glow")};
    }
    {
        Detail& d = det("hit_logs", "Логи попаданий", "cmb.logs");
        d.page.col[0] = {p.plain({p.colr("Цвет", "cmb.lg.color", 0.7f, 1.f, 0.2f), p.cmb("Вид", "cmb.lg.view", {"1.00x · 2", "0.8x · 3", "1.2x · 2"})})};
        d.page.col[1] = {p.plain({p.mcmb("Показывать", "cmb.lg.show", {"Ник", "Часть тела", "Урон"}, 7), p.sld("На экране", "cmb.lg.time", 0.5f, 10.f, 2.5f, 1, " s")})};
    }
    {
        Detail& d = det("nade_zones", "Зоны", "cmb.nade_zones");
        d.page.col[0] = {p.card("Показывать", {p.tg("Радиус взрыва", "cmb.nz.radius", true), p.tg("Прогноз дыма", "cmb.nz.smoke", true), p.tg("Прогноз огня", "cmb.nz.fire", true), p.tg("Дым на карте", "cmb.nz.map_smoke", true), p.tg("Огонь на карте", "cmb.nz.map_fire", true)})};
        d.page.col[1] = {p.card("Вид", {p.seg("cmb.nade_zones.style", {"Контур", "Заливка", "Мягкая"}), p.colr("Взрыв", "cmb.nz.c_boom", 1.f, 0.25f, 0.2f, 0.6f), p.colr("Дым", "cmb.nz.c_smoke", 0.65f, 0.7f, 0.8f, 0.6f), p.colr("Огонь", "cmb.nz.c_fire", 1.f, 0.4f, 0.1f, 0.7f)})};
    }
    {
        Detail& d = det("hit_ghost", "Призрак", "cmb.ghost");
        d.page.col[0] = {p.plain({p.colr("Цвет", "cmb.gh.color", 1, 1, 1), p.cmb("Событие", "cmb.gh.event", {"Попадание", "Убийство"}), p.cmb("Стиль", "cmb.gh.style", {"Скелет", "Силуэт"}),
                                  p.sld("Толщина", "cmb.gh.thick", 0.5f, 4.f, 1.5f, 1, " px", "", "", "", true), p.cmb("Исчезновение", "cmb.gh.fade", {"Затухание", "Резко"}), p.sld("На экране", "cmb.gh.time", 0.1f, 3.f, 1.f, 2, " s")})};
        d.page.col[1] = {p.slim("Свечение", "cmb.gh.glow")};
    }
    {
        Detail& d = det("hit_particles", "Частицы", "cmb.particles");
        d.page.col[0] = {p.plain({p.colr("Цвет", "cmb.pt.color", 1.f, 0.7f, 0.2f), p.cmb("Событие", "cmb.pt.event", {"Попадание", "Убийство"})})};
        d.page.col[1] = {p.plain({p.cmb("Стиль", "cmb.pt.style", {"Искры", "Дым", "Кровь"}), p.sld("Количество", "cmb.pt.count", 4.f, 200.f, 48.f, 0), p.sld("На экране", "cmb.pt.time", 0.1f, 3.f, 1.f, 2, " s")})};
    }
    // ---- Misc ----
    {
        Detail& d = det("fake_ping", "Пинг", "msc.fake_ping");
        d.page.col[0] = {p.plain({p.cmb("Режим", "msc.fake_ping.mode", {"Фиксированный", "Случайный"}), p.sld("Пинг", "msc.fake_ping.ms", 0.f, 500.f, 0.f, 0, " ms", "", "", "", true)})};
    }
    {
        Detail& d = det("fake_name", "Ник", "msc.fake_name");
        Card c; c.title = "Ник"; Row t; t.t = RowT::SubTitle; t.label = "@NuarDLC"; c.rows = {t, p.tgcol("Свой цвет", "msc.fake_name.coloron", "msc.fake_name.color", 0.8f, 0.2f, 1.f, 1.f, true)};
        d.page.col[0] = {c};
    }
    {
        Detail& d = det("aa_yaw", "Поворот", "msc.aa");
        d.page.col[0] = {p.card("Поворот", {p.cmb("Режим", "msc.aa_yaw.type", {"Спиной", "Вбок", "Вращение", "Не менять"}), p.cmb("Колебания", "msc.aa_yaw.jitter", {"В обе стороны", "В одну сторону"}), p.sld("Размах", "msc.aa_yaw.range", 0.f, 180.f, 60.f, 0, "°"), p.sld("Скорость", "msc.aa_yaw.speed", -1080.f, 1080.f, 180.f, 0, "°/с"), p.sld("Интервал", "msc.aa_yaw.interval", 20.f, 500.f, 100.f, 0, " мс")})};
        d.page.col[1] = {p.plain({p.cmb("Основа", "msc.aa_yaw.base", {"Камера", "Цель"}), p.sld("Смещение", "msc.aa_yaw.off", -180.f, 180.f, 0.f, 0, "°"), p.sld("Заданный наклон", "msc.aa_pitch.angle", -180.f, 180.f, 0.f, 0, "°")})};
    }
    // ---- Aim: Стрельба ----
    {
        Detail& d = det("recoil", "Контроль отдачи", "aim.recoil");
        d.page.col[0] = {p.plain({p.sld("По вертикали", "aim.recoil.vert", 0.f, 100.f, 100.f, 0, "%"),
                                  p.sld("По горизонтали", "aim.recoil.horiz", 0.f, 100.f, 100.f, 0, "%"),
                                  p.sld("Плавность", "aim.recoil.smooth", 0.f, 100.f, 0.f, 0, "%", "Выкл.")})};
        d.page.col[1] = {p.plain({p.sld("После выстрелов", "aim.recoil.start_after", 0.f, 10.f, 0.f, 0, "", "Сразу"),
                                  p.tg("Только с аимботом", "aim.recoil.aim_only")})};
    }
    {
        Detail& d = det("autostop", "Автостоп", "auto.stop");
        d.page.col[0] = {p.card("При захвате цели", {p.seg("auto.stop.mode", {"Шагом", "Стоп"}), p.sld("Реакция", "auto.stop.react", 0.f, 1000.f, 0.f, 0, " мс", "Сразу")}, "auto.stop.on_target", true)};
        d.page.col[1] = {p.card("При выстреле", {p.tg("На опережение", "auto.stop.lead"), p.tg("После прыжка", "auto.stop.jump"), p.tg("Стоять между выстрелами", "auto.stop.between"), p.tg("С приседом", "auto.stop.crouch")}, "auto.stop.on_shot", true)};
    }
    {
        Detail& d = det("trigger_cond", "Отдельные условия", "trigger.cond");
        d.page.col[0] = {p.card("Видимость", {p.tg("Сквозь стены", "trigger.walls"), p.tg("Сквозь дым", "trigger.smoke")})};
        d.page.col[1] = {p.card("Фильтры", {p.cmb("Хитбоксы", "trigger.hitbox", {"Голова", "Грудь", "Любой"}), p.sld("Минимальный урон", "trigger.min_damage", 0.f, 200.f, 0.f, 0, "", "Выкл."), p.tg("Только в зуме", "trigger.scoped"), p.cmb("Пауза", "trigger.pause", {"Не выбрано", "При прыжке"})})};
    }
}

}  // namespace nuar
