
// ================================================================================
// --------------------------------------------------
// * Telegram Bot: @imguisource_bot
// * ImGui Source: t.me/ImGui_Source_FIXNEY
// * shit src 🧨: t.me/il2cpp_src
// --------------------------------------------------
// ================================================================================

#include "ui/nuar/catalog_profiles.h"
#include "ui/nuar/catalog_filter.h"
#include "ui/nuar/config_manager.h"
#include <algorithm>
#include <cassert>
#include <map>
#include <set>
#include <cstdio>
#include <filesystem>
#include <sstream>
#include <unistd.h>
using namespace nuar;
using R=PreviewResult;

static Store make_store(const std::vector<WeaponEntry>& groups) {
    Store s;
    for(const auto& g:groups) if(!g.skins.empty()) s.def_range("skin.sel."+g.name,-1.f,-1.f,float(g.skins.size()-1),true,true);
    s.def_range("ui.scale",1.f,.5f,1.6f);
    s.def_range("vis.scale",1.f,.5f,2.f);
    s.def_color("vis.example.color",.2f,.3f,.4f,1.f);
    return s;
}
static const SkinEntry* selected(const Store& s,const WeaponEntry& g) {return SkinData::selected(g,s.f("skin.sel."+g.name,-1.f));}
int main() {
    SkinData data;
    assert(data.load("data/espfull_skins.pak"));
    const auto& groups=data.weapons();
    ConfigManager fs;
    auto metadata=fs.read_file("data/skin_definitions.tsv");
    CatalogProfiles p;
    assert(p.load_metadata(metadata));
    Store s=make_store(groups);
    size_t applied=0,missing=0,unverified=0;
    // Exercise the exact selection/status methods called by the menu.
    for(const auto& g:groups) {
        assert(p.status(g,s)==R::NoSelection);
        for(size_t i=0;i<g.skins.size();++i) {
            const auto r=p.choose(groups,g,i,s);
            assert(selected(s,g)==&g.skins[i] && p.status(g,s)==r);
            if(r==R::AppliedInPreview) {
                ++applied; assert(p.preview(g.name)&&p.preview(g.name)->name==g.skins[i].name&&p.preview(g.name)->stattrak==g.skins[i].st);
            } else {
                assert(!p.preview(g.name));
                if(r==R::MissingDefinition) ++missing;
                else {assert(r==R::UnverifiedDefinition);++unverified;}
            }
        }
    }
    assert(applied==1308 && missing==78 && unverified==3);
    assert(p.applied_character().gloves != 0 && p.applied_character().agent_t != 0 && p.applied_character().agent_ct != 0);
    {   // applied(): derived from the same metadata, checked here against an independent parse of the table
        std::map<uint32_t,unsigned> weapon_of;
        std::istringstream in(metadata); std::string line; std::getline(in,line);
        while(std::getline(in,line)) {
            std::vector<std::string> f; std::istringstream ls(line); for(std::string c;std::getline(ls,c,'\t');) f.push_back(c);
            if(f.size()>=4 && !f[3].empty()) weapon_of[uint32_t(std::stoul(f[2]))]=unsigned(std::stoul(f[3]));
        }
        std::set<unsigned> seen;
        for(const auto& a:p.applied()) {
            assert(a.weapon>=1 && weapon_of.count(a.definition) && weapon_of[a.definition]==a.weapon && seen.insert(a.weapon).second);
        }
        size_t expected=0; std::set<unsigned> exp_w;
        for(const auto& g:groups) {
            const auto kind=local_slot_kind(g.name); if(kind!=LocalSlotKind::Weapon && kind!=LocalSlotKind::Knife && kind!=LocalSlotKind::Throwable) continue;
            const auto* c=selected(s,g); if(!c||!c->def_id||!weapon_of.count(c->def_id)||p.status(g,s)!=R::AppliedInPreview) continue;
            if(exp_w.insert(weapon_of[c->def_id]).second) ++expected;
        }
        assert(expected>10 && p.applied().size()==expected);
        const auto rev=p.revision(); p.refresh(groups,s); assert(p.revision()==rev+1);
        // no selection -> nothing is applied
        Store empty=make_store(groups); CatalogProfiles none; assert(none.load_metadata(metadata)); none.refresh(groups,empty); assert(none.applied().empty());
        assert(none.applied_character().gloves == 0 && none.applied_character().agent_t == 0 && none.applied_character().agent_ct == 0);
    }
    const auto first_snapshot=dump_catalog_selection(groups,s);
    assert(p.switch_to(1,groups,s));
    for(const auto& g:groups) assert(!selected(s,g)&&!p.preview(g.name));
    for(const auto& g:groups) {
        std::vector<size_t> filtered;
        auto& target=g.skins.front();
        for(size_t i=0;i<g.skins.size();++i) if(card_matches(g.skins[i],target.name,target.st?CatalogVariant::StatTrak:CatalogVariant::Normal)) filtered.push_back(i);
        assert(!filtered.empty()); p.choose(groups,g,filtered.front(),s); assert(selected(s,g)==&target);
    }
    const auto second_snapshot=dump_catalog_selection(groups,s);
    assert(first_snapshot!=second_snapshot);
    auto before=s.dump(); auto profile_before=p.serialize(groups,s);
    p.accept_preview_changes(false);
    bool tested=false;
    for(const auto& g:groups) for(size_t i=0;i<g.skins.size()&&!tested;++i) {
        if(!g.skins[i].def_id || selected(s,g)==&g.skins[i]) continue;
        // Find a known definition without modifying the tested controller.
        CatalogProfiles probe; assert(probe.load_metadata(metadata)); Store tmp=make_store(groups);
        if(probe.choose(groups,g,i,tmp)!=R::AppliedInPreview) continue;
        assert(p.choose(groups,g,i,s)==R::Rejected); tested=true;
    }
    assert(tested && s.dump()==before && p.serialize(groups,s)==profile_before);
    p.accept_preview_changes(true);
    assert(!p.switch_to(3,groups,s)); assert(p.active()==1);
    assert(p.switch_to(0,groups,s)); assert(dump_catalog_selection(groups,s)==first_snapshot);
    assert(p.switch_to(2,groups,s)); for(const auto& g:groups) assert(!selected(s,g));
    assert(p.switch_to(1,groups,s)); assert(dump_catalog_selection(groups,s)==second_snapshot);
    // A full named configuration, saved atomically by the existing manager.
    assert(s.load("vis.scale=1.75\nvis.example.color=0.4,0.5,0.6,0.7\nui.scale=1.4\n")==3);
    std::string doc="# local integration\n"+s.dump("ui.")+"@catalog 1\n"+dump_catalog_selection(groups,s)+p.serialize(groups,s)+"@profile other\nskin.sel.G22=3\n";
    char dir[]="/tmp/nurar-profiles-XXXXXX";
    assert(mkdtemp(dir)); fs.set_dir(dir); assert(fs.save("profiles",doc));
    fs.set_dir(dir); std::string loaded; assert(fs.load("profiles",loaded)&&loaded==doc);
    auto reordered=groups; std::reverse(reordered.begin(),reordered.end()); for(auto& g:reordered) std::reverse(g.skins.begin(),g.skins.end());
    Store reopen=make_store(reordered); reopen.load("ui.scale=0.8\n");
    assert(reopen.load(loaded,"ui.","vis.")==2);
    CatalogProfiles q; assert(q.load_metadata(metadata)); assert(q.restore_document(loaded,reordered,reopen));
    assert(q.active()==1 && reopen.f("ui.scale")==0.8f && reopen.f("vis.scale")==1.75f);
    assert(reopen.find("vis.example.color")->v==s.find("vis.example.color")->v);
    auto compare=[&](const std::string& expected) {
        Store identity=make_store(groups); std::istringstream in(expected);std::vector<std::string> records;for(std::string line;std::getline(in,line);)records.push_back(line);
        assert(restore_catalog_selections(groups,identity,records)==groups.size());
        for(const auto& g:groups) {
            const auto it=std::find_if(reordered.begin(),reordered.end(),[&](const auto& x){return x.name==g.name;});assert(it!=reordered.end());
            auto* a=selected(identity,g);auto* b=selected(reopen,*it);
            assert(bool(a)==bool(b));if(a)assert(a->name==b->name&&a->st==b->st);
        }
    };
    compare(second_snapshot); assert(q.switch_to(0,reordered,reopen));compare(first_snapshot);
    assert(q.switch_to(2,reordered,reopen));for(const auto& g:reordered)assert(!selected(reopen,g));
    // Legacy numeric and identity documents migrate into profile zero; duplicates fail closed.
    assert(q.restore_document("skin.sel.G22=2\n",reordered,reopen)); assert(q.active()==0 && reopen.f("skin.sel.G22")==2);
    assert(!q.restore_document("skin.sel.G22=2\nskin.sel.G22=3\n",reordered,reopen)); assert(reopen.f("skin.sel.G22")==-1);
    assert(q.restore_document("@catalog 1\n"+first_snapshot,reordered,reopen));compare(first_snapshot);
    auto invalid=p.serialize(groups,s);invalid+="@preview_active 0\n";
    assert(!q.restore_document(invalid,reordered,reopen)); for(const auto& g:reordered)assert(!selected(reopen,g));
    assert(!q.restore_document("@catalog 9\nskin.sel.G22=4\n",reordered,reopen));assert(reopen.f("skin.sel.G22")==-1);
    auto valid_document=p.serialize(groups,s); std::istringstream stream(valid_document); std::string duplicate;
    for(std::string line;std::getline(stream,line);)if(line.rfind("@preview_skin 1 ",0)==0){duplicate=line;break;}
    assert(!duplicate.empty()); assert(!q.restore_document(valid_document+duplicate+"\n",reordered,reopen));
    assert(q.active()==1 && reopen.f("skin.sel."+groups.front().name)==-1.f);
    // A corrupt metadata file never reuses an earlier ID table.
    assert(!q.load_metadata("broken"));assert(!q.metadata_ready());
    for(const auto& g:reordered)if(!g.skins.empty()) {const auto r=q.choose(reordered,g,0,reopen);assert(r==R::MissingDefinition||r==R::InterfaceUnavailable);assert(!q.preview(g.name));}
    assert(q.load_metadata(metadata));q.refresh(reordered,reopen);
    std::filesystem::remove_all(dir);
    std::puts("catalog profiles: 3 independent profiles, 1389 choices, metadata/atomic config/migration/reorder/rejection passed");
}
