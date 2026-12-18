
// ================================================================================
// Powered by @imguisource_bot | Channels: @ImGui_Source_FIXNEY, @il2cpp_src
// ================================================================================

#include "ui/nuar/skin_data.h"
#include "ui/nuar/catalog_selection.h"
#include "ui/nuar/catalog_filter.h"
#include <algorithm>
#include <sstream>
#include <cassert>
#include <cstdio>
#include <fstream>
#include <filesystem>
#include <iterator>
#include <limits>
#include <unordered_set>
#include <unistd.h>
int main() {
    nuar::SkinData catalog;
    const char* path = "data/espfull_skins.pak";
    assert(catalog.load(path));
    assert(catalog.weapons().size() == 38);
    size_t cards=0, missing=0, decoded=0, categories=0;
    std::unordered_set<uint32_t> definitions;
    std::ifstream metadata("data/skin_definitions.tsv");
    assert(metadata);
    std::string line;
    std::getline(metadata, line);
    while (std::getline(metadata, line)) {
        std::istringstream fields(line);
        std::string kind, asset, id;
        if (std::getline(fields, kind, '\t') && std::getline(fields, asset, '\t') && std::getline(fields, id, '\t') && !id.empty()) definitions.insert(static_cast<uint32_t>(std::stoul(id)));
    }
    size_t matched=0, unmatched=0, standard=0;
    for (const auto& group : catalog.weapons()) {
        assert(!nuar::SkinData::selected(group, -1.f));
        assert(!nuar::SkinData::selected(group, 0.5f));
        assert(!nuar::SkinData::selected(group, 1e30f));
        assert(!nuar::SkinData::selected(group, std::numeric_limits<float>::quiet_NaN()));
        assert(!nuar::SkinData::selected(group, float(group.skins.size())));
        for (size_t j = 0; j < group.skins.size(); ++j) assert(nuar::SkinData::selected(group, float(j)) == &group.skins[j]);
        if (group.name == "Перчатки" || group.name == "Агент Т" || group.name == "Агент СТ") ++categories;
        for (const auto& skin : group.skins) {
            ++cards;
            if (!skin.def_id) { ++missing; if (skin.name == "Стандартный") ++standard; }
            else if (definitions.count(skin.def_id)) ++matched;
            else ++unmatched;
            int w=0,h=0;
            if (catalog.texture(skin.jpg_off, skin.jpg_len, &w, &h) && w>0 && h>0) ++decoded;
        }
    }
    assert(cards == 1389 && categories == 3);
    size_t normal = 0, st = 0, weapons = 0, gloves = 0, agents = 0;
    for (const auto& group : catalog.weapons()) {
        assert(nuar::group_matches(group, nuar::CatalogGroup::All));
        weapons += nuar::group_matches(group, nuar::CatalogGroup::Weapons);
        gloves += nuar::group_matches(group, nuar::CatalogGroup::Gloves);
        agents += nuar::group_matches(group, nuar::CatalogGroup::Agents);
        for (size_t i = 0; i < group.skins.size(); ++i) {
            const auto& card = group.skins[i];
            assert(nuar::card_matches(card, card.name, nuar::CatalogVariant::All));
            normal += nuar::card_matches(card, "", nuar::CatalogVariant::Normal);
            st += nuar::card_matches(card, "", nuar::CatalogVariant::StatTrak);
            assert(!nuar::card_matches(card, "__not_a_catalog_card__", nuar::CatalogVariant::All));
        }
    }
    assert(normal == 908 && st == 481 && weapons == 35 && gloves == 1 && agents == 2);
    nuar::SkinEntry example;
    example.name = "Ёлка ABC ЯЩИК";
    assert(nuar::card_matches(example, "ёлка abc ящик", nuar::CatalogVariant::Normal));
    assert(!nuar::card_matches(example, "abc", nuar::CatalogVariant::StatTrak));
    example.st = true;
    assert(nuar::card_matches(example, "AbC", nuar::CatalogVariant::StatTrak));
    assert(!nuar::card_matches(example, "abc", nuar::CatalogVariant::Normal));

    auto reordered = catalog.weapons();
    nuar::Store selections;
    for (const auto& g : reordered) selections.def_range("skin.sel." + g.name, -1.f, -1.f, float(g.skins.size()-1), true, true);
    for (auto& g : reordered) {
        const auto key = "skin.sel." + g.name;
        assert(!g.skins.empty());
        assert(nuar::catalog_choice_status(g, -1.f) == nuar::CatalogChoiceStatus::NoSelection);
        assert(nuar::catalog_choice_status(g, -2.f) == nuar::CatalogChoiceStatus::InvalidSelection);
        assert(nuar::catalog_choice_status(g, 0.5f) == nuar::CatalogChoiceStatus::InvalidSelection);
        assert(!nuar::select_catalog_card(g, selections, g.skins.size()));
        std::vector<size_t> filtered;
        const auto& target = g.skins.back();
        for (size_t i = 0; i < g.skins.size(); ++i)
            if (nuar::card_matches(g.skins[i], target.name, target.st ? nuar::CatalogVariant::StatTrak : nuar::CatalogVariant::Normal)) filtered.push_back(i);
        assert(!filtered.empty());
        assert(nuar::select_catalog_card(g, selections, filtered.back()));
        assert(nuar::SkinData::selected(g, selections.f(key)) == &g.skins[filtered.back()]);
        assert(nuar::catalog_choice_status(g, selections.f(key)) == (target.def_id ? nuar::CatalogChoiceStatus::LocalOnly : nuar::CatalogChoiceStatus::MissingDefinition));
        auto filtered_saved = nuar::dump_catalog_selection({g}, selections);
        auto permuted = g;
        std::reverse(permuted.skins.begin(), permuted.skins.end());
        assert(nuar::restore_catalog_selection({permuted}, selections, filtered_saved));
        auto* restored = nuar::SkinData::selected(permuted, selections.f(key));
        assert(restored && restored->name == target.name && restored->st == target.st);
        assert(nuar::select_catalog_card(g, selections, 0));
        const auto original = g.skins.front();
        const auto saved = nuar::dump_catalog_selection({g}, selections);
        std::reverse(g.skins.begin(), g.skins.end());
        assert(nuar::restore_catalog_selection({g}, selections, saved));
        const auto* selected = nuar::SkinData::selected(g, selections.f(key));
        assert(selected && selected->name == original.name && selected->st == original.st);
        auto missing = g;
        missing.skins.pop_back();
        assert(!nuar::restore_catalog_selection({missing}, selections, saved));
        assert(selections.f(key) == -1.f);
        auto ambiguous = g;
        ambiguous.skins.push_back(original);
        assert(!nuar::restore_catalog_selection({ambiguous}, selections, saved));
        assert(selections.f(key) == -1.f);
        const auto empty = nuar::dump_catalog_selection({g}, selections);
        selections.find(key)->v[0] = 0.f;
        assert(nuar::restore_catalog_selection({g}, selections, empty) && selections.f(key) == -1.f);
        selections.find(key)->v[0] = 0.f;
        assert(nuar::restore_catalog_selections({g}, selections, {}) == 0 && selections.f(key) == -1.f);
        assert(nuar::restore_catalog_selections({g}, selections, {saved}) == 1);
        assert(nuar::SkinData::selected(g, selections.f(key))->name == original.name);
        assert(nuar::restore_catalog_selections({g}, selections, {saved, saved}) == 0);
        assert(selections.f(key) == -1.f);
    }
    // Local slot compatibility and an in-memory adapter only; no game inventory API.
    using Kind = nuar::LocalSlotKind;
    using Result = nuar::PreviewResult;
    nuar::LocalPreviewLoadout preview;
    size_t slots=0, preview_applied=0, preview_missing=0, preview_unverified=0;
    for (const auto& g : catalog.weapons()) {
        const auto kind=nuar::local_slot_kind(g.name);
        assert(kind != Kind::Unsupported);
        ++slots;
        const nuar::LocalCatalogSlot slot{kind,g.name};
        assert(nuar::apply_catalog_preview(slot,g,-1.f,definitions,&preview)==Result::NoSelection);
        assert(nuar::apply_catalog_preview(slot,g,0.5f,definitions,&preview)==Result::InvalidChoice);
        assert(nuar::apply_catalog_preview({Kind::Unsupported,g.name},g,0.f,definitions,&preview)==Result::IncompatibleSlot);
        assert(nuar::apply_catalog_preview({kind,"other"},g,0.f,definitions,&preview)==Result::IncompatibleSlot);
        for(size_t i=0;i<g.skins.size();++i) {
            const auto& card=g.skins[i];
            const auto result=nuar::apply_catalog_preview(slot,g,float(i),definitions,&preview);
            if (!card.def_id) { assert(result==Result::MissingDefinition); ++preview_missing; }
            else if (!definitions.count(card.def_id)) { assert(result==Result::UnverifiedDefinition); ++preview_unverified; }
            else {
                assert(result==Result::AppliedInPreview); ++preview_applied;
                const auto* choice=preview.get(g.name);
                assert(choice && choice->name==card.name && choice->stattrak==card.st);
                assert(nuar::apply_catalog_preview(slot,g,float(i),definitions,nullptr)==Result::InterfaceUnavailable);
                preview.accept_changes(false);
                assert(nuar::apply_catalog_preview(slot,g,float(i),definitions,&preview)==Result::Rejected);
                assert(preview.get(g.name)->name==card.name);
                preview.accept_changes(true);
            }
        }
    }
    assert(slots==38 && preview_applied==1308 && preview_missing==78 && preview_unverified==3);
    assert(nuar::local_slot_kind("Knife")==Kind::Knife && nuar::local_slot_kind("Перчатки")==Kind::Gloves && nuar::local_slot_kind("Агент Т")==Kind::AgentT && nuar::local_slot_kind("Агент СТ")==Kind::AgentCT);
    assert(nuar::local_slot_kind("HE")==Kind::Throwable && nuar::local_slot_kind("AKR")==Kind::Weapon && nuar::local_slot_kind("unknown")==Kind::Unsupported);
    std::vector<std::pair<std::string,nuar::PreviewChoice>> saved_preview;
    for (const auto& g:catalog.weapons()) if (const auto* p=preview.get(g.name)) saved_preview.push_back({g.name,*p});
    assert(saved_preview.size()>1);
    preview.switch_profile("second");
    for(const auto& [name,choice]:saved_preview) assert(!preview.get(name));
    const auto group=std::find_if(catalog.weapons().begin(),catalog.weapons().end(),[&](const auto& g){return g.name==saved_preview.front().first;});
    assert(group!=catalog.weapons().end());
    auto second_card=std::find_if(group->skins.begin(),group->skins.end(),[&](const auto& card){return definitions.count(card.def_id)>0;});
    assert(second_card!=group->skins.end());
    assert(nuar::apply_catalog_preview({nuar::local_slot_kind(group->name),group->name},*group,float(second_card-group->skins.begin()),definitions,&preview)==Result::AppliedInPreview);
    preview.switch_profile("default");
    for(const auto& [name,choice]:saved_preview) assert(preview.get(name)&&preview.get(name)->name==choice.name&&preview.get(name)->stattrak==choice.stattrak);
    preview.switch_profile("second");
    assert(preview.get(saved_preview.front().first)->name==second_card->name && preview.get(saved_preview.front().first)->stattrak==second_card->st);
    // Multiple actual catalog selections survive a config roundtrip and group/card reorder.
    nuar::Store profile_a, profile_b;
    for(const auto& g:catalog.weapons()) {
        const auto key="skin.sel."+g.name;
        profile_a.def_range(key,-1.f,-1.f,float(g.skins.size()-1),true,true);
        profile_b.def_range(key,-1.f,-1.f,float(g.skins.size()-1),true,true);
        assert(nuar::select_catalog_card(g,profile_a,g.skins.size()-1));
        assert(nuar::select_catalog_card(g,profile_b,0));
    }
    auto roundtrip = [&](const nuar::Store& source,nuar::Store& destination) {
        std::istringstream doc(nuar::dump_catalog_selection(catalog.weapons(),source));
        std::vector<std::string> records;
        std::string record;
        while(std::getline(doc,record)) records.push_back(record);
        auto shuffled=catalog.weapons();
        std::reverse(shuffled.begin(),shuffled.end());
        for(auto& g:shuffled) std::reverse(g.skins.begin(),g.skins.end());
        assert(nuar::restore_catalog_selections(shuffled,destination,records)==38);
        for(const auto& g:catalog.weapons()) {
            const auto key="skin.sel."+g.name;
            auto* expected=nuar::SkinData::selected(g,source.f(key));
            auto found=std::find_if(shuffled.begin(),shuffled.end(),[&](const auto& item){return item.name==g.name;});
            assert(found!=shuffled.end());
            auto* got=nuar::SkinData::selected(*found,destination.f(key));
            assert(expected&&got&&expected->name==got->name&&expected->st==got->st);
        }
    };
    nuar::Store restored_profiles=profile_a;
    roundtrip(profile_a,restored_profiles); roundtrip(profile_b,restored_profiles); roundtrip(profile_a,restored_profiles);
    std::puts("local preview: 38 slots, 1308 accepted, 78 missing, 3 unverified, profile isolation and rejection checks passed");
    assert(decoded == cards);
    assert(matched == 1308 && unmatched == 3 && standard == 37 && missing == 78);
    assert(!catalog.texture(0xffffffffu, 16));
    const auto& first = catalog.weapons().front().skins.front();
    catalog.begin_frame(10000);
    const GLuint tex = catalog.texture(first.jpg_off, first.jpg_len);
    assert(tex);
    catalog.frame_end(10000);
    assert(catalog.texture(first.jpg_off, first.jpg_len) == tex);
    catalog.frame_end(14001);
    assert(catalog.texture(first.jpg_off, first.jpg_len) != tex);
    assert(catalog.load(path) && catalog.weapons().size() == 38);
    char tmp[] = "/tmp/nurar-pack-test-XXXXXX";
    int fd=mkstemp(tmp); assert(fd>=0); close(fd);
    std::ifstream in(path, std::ios::binary);
    std::vector<char> bytes((std::istreambuf_iterator<char>(in)), {});
    auto reject = [&](const std::vector<char>& bad) {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        out.write(bad.data(), bad.size()); out.close();
        assert(!catalog.load(tmp));
        assert(catalog.weapons().size() == 38);
    };
    auto short_pack=bytes; short_pack.pop_back(); reject(short_pack);
    auto trailing=bytes; trailing.push_back(0); reject(trailing);
    auto oversized=bytes; oversized[4]=char(255); oversized[5]=char(255); reject(oversized);
    auto bad_image=bytes;
    const size_t image_len_offset=8+1+static_cast<unsigned char>(bytes[8])+4;
    for(size_t i=0;i<4;++i) bad_image[image_len_offset+i]=char(255);
    reject(bad_image);
    // Minimal synthetic SKN1 package with two indistinguishable local cards.
    std::vector<char> duplicate = {'S','K','N','1',1,0,0,0,1,'G',0,0,0,0,2,0};
    const std::vector<char> card = {1,'X',0,0,0,0,0,0,0,0,0,0,0};
    duplicate.insert(duplicate.end(), card.begin(), card.end());
    duplicate.insert(duplicate.end(), card.begin(), card.end());
    reject(duplicate);
    // The same name is valid for distinct normal and StatTrak variants.
    duplicate[16 + card.size() + 2] = 1;
    { std::ofstream out(tmp, std::ios::binary | std::ios::trunc); out.write(duplicate.data(), duplicate.size()); }
    nuar::SkinData variants;
    assert(variants.load(tmp) && variants.weapons().front().skins.size() == 2);
    assert(!variants.weapons().front().skins[0].st && variants.weapons().front().skins[1].st);
    std::filesystem::remove(tmp);
    std::printf("catalog filters passed: %zu normal, %zu StatTrak, %zu groups\n", normal, st, weapons + gloves + agents);
    std::printf("catalog tests passed: %zu cards, %zu decoded, %zu missing IDs\n", cards, decoded, missing);
    std::printf("metadata only: %zu matched, %zu unmatched, %zu standard, %zu nonstandard without ID\n", matched, unmatched, standard, missing-standard);
}
