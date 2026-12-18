
// ================================================================================
// Источник: @imguisource_bot | ImGui Source: @ImGui_Source_FIXNEY | shit src 🧨: @il2cpp_src
// ================================================================================

#include "player_reader.h"

#include <algorithm>

namespace game {

bool PlayerReader::refresh_structure(uintptr_t world, uintptr_t local_pawn, std::string* why) {
    auto fail = [&](const char* w) { if (why) *why = w; return false; };
    std::vector<uintptr_t> objs;
    std::string r;
    if (!nr_.all_objects(world, objs, &r)) return fail("registry unreadable");
    uint8_t local = 0;
    if (local_pawn) { net::NetId id; if (nr_.net_id(local_pawn, id)) local = id.owner; }
    std::vector<TrackedPlayer> fresh;
    for (uintptr_t o : objs) {
        net::NetObject no;
        if (!nr_.net_object(o, no) || no.id.type != 1 || no.id.owner == 0) continue;   // type 1 = player pawn (measured), owner 0 = pool object
        const auto* nlo = no.find("efo");
        const auto* boe = no.find("ojc");
        const auto* gkg = no.find("mdu");
        if (!nlo || !boe || !gkg) continue;
        TrackedPlayer t;
        t.id = no.id.owner; t.instance = no.id.instance; t.pawn = o; t.nlo = nlo->obj; t.boe = boe->obj;
        if (const auto* umw = no.find("whi")) t.umw = umw->obj;
        if (const auto* ziy = no.find("uca")) {
            uintptr_t bindings = 0, anim = 0;
            std::string bcls, acls;
            if (nr_.read_ptr(ziy->obj + 0x30, bindings) && nr_.class_name(bindings, bcls) && bcls == "CharacterBindings"
                && nr_.read_ptr(bindings + 0x30, anim) && nr_.class_name(anim, acls) && acls == "Animator") {
                t.animator = anim;
            }
        }
        uintptr_t f = 0, h = 0;
        if (!nr_.read_ptr(gkg->obj + 0x28, f) || !nr_.read_ptr(gkg->obj + 0x30, h)) continue;
        t.feet_tf = f; t.head_tf = h;
        t.is_local = local != 0 && t.id == local;
        // a respawned player briefly has two pawns: keep the newest instance
        auto same = std::find_if(fresh.begin(), fresh.end(), [&](const TrackedPlayer& x) { return x.id == t.id; });
        if (same == fresh.end()) fresh.push_back(std::move(t));
        else if (int16_t(t.instance - same->instance) > 0) *same = std::move(t);
    }
    players_ = std::move(fresh);
    world_ = world;
    local_id_ = local;
    refresh_values();
    return true;
}

void PlayerReader::refresh_values() {
    // actors of the newest snapshot: name / team / money in `lcn`, ping in `xpo`
    std::vector<uintptr_t> kvus;
    struct Actor { uint8_t id; uint8_t team; std::string name; uint16_t money; bool has_ping; uint32_t ping; };
    std::vector<Actor> actors;
    if (nr_.latest_actors(world_, kvus)) {
        for (uintptr_t k : kvus) {
            Actor a{};
            if (!nr_.read_u8(k + nr_.layout().kvu_id, a.id)) continue;
            if (const uintptr_t l = nr_.actor_prop(k, "lcn")) {
                uintptr_t sp = 0;
                nr_.read_u8(l + 0x10, a.team);
                nr_.read_u16(l + 0x28, a.money);
                if (nr_.read_ptr(l + 0x18, sp)) nr_.read_string(sp, a.name);
            } else continue;
            if (const uintptr_t x = nr_.actor_prop(k, "xpo")) {
                uint32_t p = 0;
                if (nr_.read_i32(x + 0x10, reinterpret_cast<int32_t&>(p)) && p <= kMaxPing) { a.has_ping = true; a.ping = p; }
            }
            actors.push_back(std::move(a));
        }
    }
    for (auto& t : players_) {
        t.has_hp = false;
        uint16_t w[0x10] = {};
        if (nr_.read_bytes(t.nlo + 0x10, w, sizeof w)) {   // nlo: ckof@0x10 (hp), ixnq@0x16 (armor), pknb@0x1C (helmet)
            t.hp = w[0]; t.armor = w[3];
            uint8_t hm = 0; nr_.read_u8(t.nlo + 0x1C, hm);
            t.helmet = hm != 0;
            t.has_hp = t.hp <= 10000;   // Nuar's own sanity limit for health (code: hub, v450+16 <= 0x2710)
        }
        t.spawn_protect = false;
        if (t.umw) {
            uint8_t prot = 0;
            if (nr_.read_u8(t.umw + 0x10, prot) && prot <= 1) t.spawn_protect = (prot == 1);
        }
        t.has_weapon = false;
        uintptr_t lhp = 0;
        if (nr_.read_ptr(t.boe + 0x80, lhp)) {   // boe+0x80 = current weapon (lhp)  [measured earlier for the skin changer, code: sub_2697928]
            uint8_t id = 0, clip = 0; uint16_t reserve = 0;
            if (nr_.read_u8(lhp + 0x10, id) && nr_.read_u8(lhp + 0x52, clip) && nr_.read_u16(lhp + 0x54, reserve)) {
                t.has_weapon = true; t.weapon_id = id; t.clip = clip; t.reserve = reserve;
            }
        }
        {   // state of the weapon container: reloading / scoped
            uint8_t ws = 0, as = 0;
            t.reloading = nr_.read_u8(t.boe + kBoeWeaponState, ws) && ws == kStateReload;
            t.scoped = nr_.read_u8(t.boe + kBoeAimState, as) && as == kStateInScope;
        }
        t.items.clear(); t.has_bomb = false;
        {   // inventory: boe.six -> zit<lhp>
            uintptr_t six = 0, zit = 0, arr = 0; int32_t n = 0; uint64_t alen = 0;
            if (nr_.read_ptr(t.boe + kBoeInventory, six) && nr_.read_ptr(six + 0x10, zit) && nr_.read_ptr(zit + 0x10, arr) && nr_.read_i32(zit + 0x18, n) &&
                n > 0 && n <= 16 && nr_.read_bytes(arr + 0x18, &alen, 8) && uint64_t(n) <= alen) {
                for (int32_t i = 0; i < n; ++i) {
                    uint64_t p = 0; uint8_t id = 0;
                    if (!nr_.read_bytes(arr + 0x20 + 8 * i, &p, 8) || p < 0x10000 || !nr_.read_u8(uintptr_t(p) + 0x10, id)) continue;
                    t.items.push_back(id);
                    if (id == kWeaponIdBomb) t.has_bomb = true;
                }
            }
        }
        t.has_actor = false; t.has_ping = false;
        for (const auto& a : actors) {
            if (a.id != t.id) continue;
            t.has_actor = true; t.team = a.team; t.name = a.name; t.money = a.money; t.has_ping = a.has_ping; t.ping = a.ping;
            break;
        }
        if (t.is_local && t.has_actor) local_team_ = t.team;
    }
}

}  // namespace game
