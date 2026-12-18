
// ================================================================================
// [TG] @imguisource_bot -> @ImGui_Source_FIXNEY (ImGui Source) -> @il2cpp_src (shit src 🧨)
// ================================================================================

#include "catalog_profiles.h"
#include <charconv>
#include <sstream>
#include <algorithm>

namespace nuar {
namespace {
std::vector<std::string> lines_of(const std::string& text) {
    std::istringstream in(text);
    std::vector<std::string> lines;
    for (std::string line; std::getline(in,line);) lines.push_back(std::move(line));
    return lines;
}
bool parse_index(std::string_view s,size_t& value) {
    if (s.empty()) return false;
    auto result=std::from_chars(s.data(),s.data()+s.size(),value);
    return result.ec==std::errc{} && result.ptr==s.data()+s.size() && value<CatalogProfiles::count;
}
}

bool CatalogProfiles::load_metadata(std::string_view text) {
    definitions_.clear(); weapon_of_.clear(); applied_.clear(); character_={}; metadata_ready_=false; preview_=LocalPreviewLoadout{};
    if (text.empty() || text.size()>2u*1024u*1024u) return false;
    std::istringstream in{std::string(text)};
    std::string line;
    auto next=[&] { if(!std::getline(in,line)) return false; if(!line.empty() && line.back()=='\r') line.pop_back(); return true; };
    if (!next() || line!="kind\tasset_name\tdefinition_id\tweapon_id\tteam\tarchive_member\tobject_path_id") return false;
    std::unordered_set<uint32_t> parsed;
    std::unordered_map<uint32_t,uint8_t> weapons;
    while(next()) {
        if(std::count(line.begin(),line.end(),'\t')!=6) return false;
        auto a=line.find('\t'); a=line.find('\t',a+1); const auto b=line.find('\t',a+1);
        uint32_t id=0;
        const auto result=std::from_chars(line.data()+a+1,line.data()+b,id);
        if(result.ec!=std::errc{} || result.ptr!=line.data()+b || !id || !parsed.insert(id).second) return false;
        // weapon_id column: empty for gloves and agents; otherwise it must be a whole number in 1..255 (WeaponId.Raw is one byte).
        const auto c=line.find('\t',b+1);
        if(c>b+1) {
            unsigned w=0;
            const auto wr=std::from_chars(line.data()+b+1,line.data()+c,w);
            if(wr.ec!=std::errc{} || wr.ptr!=line.data()+c || w==0 || w>255) return false;
            weapons[id]=uint8_t(w);
        }
    }
    if(in.bad() || parsed.empty()) return false;
    definitions_=std::move(parsed); weapon_of_=std::move(weapons); metadata_ready_=true; return true;
}
PreviewResult CatalogProfiles::validate_choice(const WeaponEntry& group,float index) const {
    if(local_slot_kind(group.name)==LocalSlotKind::Unsupported) return PreviewResult::IncompatibleSlot;
    if(index==-1.f) return PreviewResult::NoSelection;
    const auto* card=SkinData::selected(group,index);
    if(!card || card->name.empty()) return PreviewResult::InvalidChoice;
    if(!card->def_id) return PreviewResult::MissingDefinition;
    if(!metadata_ready_) return PreviewResult::InterfaceUnavailable;
    if(!definitions_.count(card->def_id)) return PreviewResult::UnverifiedDefinition;
    return PreviewResult::AppliedInPreview; // eligible for the local adapter, not a game operation
}
void CatalogProfiles::refresh(const std::vector<WeaponEntry>& groups,const Store& store) {
    LocalPreviewLoadout next;
    std::vector<AppliedSkin> applied;
    AppliedCharacter character{};
    std::unordered_set<uint8_t> taken;
    for(const auto& group:groups) {
        const float index=store.f("skin.sel."+group.name,-1.f);
        if(validate_choice(group,index)!=PreviewResult::AppliedInPreview) continue;
        if(apply_catalog_preview({local_slot_kind(group.name),group.name},group,index,definitions_,&next)!=PreviewResult::AppliedInPreview) continue;
        const auto kind=local_slot_kind(group.name);
        const auto* card=SkinData::selected(group,index);
        if(kind==LocalSlotKind::Gloves) { character.gloves=card->def_id; continue; }
        if(kind==LocalSlotKind::AgentT) { character.agent_t=card->def_id; continue; }
        if(kind==LocalSlotKind::AgentCT) { character.agent_ct=card->def_id; continue; }
        if(kind!=LocalSlotKind::Weapon && kind!=LocalSlotKind::Knife && kind!=LocalSlotKind::Throwable) continue;
        const auto w=weapon_of_.find(card->def_id);
        if(w==weapon_of_.end() || !taken.insert(w->second).second) continue;
        applied.push_back({w->second,card->def_id});
    }
    preview_=std::move(next);
    applied_=std::move(applied);
    character_=character;
    ++revision_;
}
PreviewResult CatalogProfiles::status(const WeaponEntry& group,const Store& store) const {
    const float index=store.f("skin.sel."+group.name,-1.f);
    auto result=validate_choice(group,index);
    if(result!=PreviewResult::AppliedInPreview) return result;
    const auto* card=SkinData::selected(group,index);
    const auto* applied=preview_.get(group.name);
    return applied && applied->name==card->name && applied->stattrak==card->st ? result : PreviewResult::Rejected;
}
PreviewResult CatalogProfiles::choose(const std::vector<WeaponEntry>& groups,const WeaponEntry& group,size_t index,Store& store) {
    // Resolve against the retained catalog itself, not caller-created group records.
    const auto it=std::find_if(groups.begin(),groups.end(),[&](const auto& g){return &g==&group;});
    if(it==groups.end() || index>=group.skins.size()) return PreviewResult::InvalidChoice;
    auto result=validate_choice(group,float(index));
    if(result==PreviewResult::IncompatibleSlot || result==PreviewResult::InvalidChoice || result==PreviewResult::NoSelection) return result;
    // Rejection must not change the selection, preview, or any other slot.
    if(result==PreviewResult::AppliedInPreview && !accepting_) return PreviewResult::Rejected;
    if(!select_catalog_card(group,store,index)) return PreviewResult::InvalidChoice;
    // Missing/unverified definitions remain browsable image choices, not applied items.
    refresh(groups,store);
    return status(group,store);
}
bool CatalogProfiles::switch_to(size_t next,const std::vector<WeaponEntry>& groups,Store& store) {
    if(next>=count) return false;
    if(next==active_) return true;
    saved_[active_]=lines_of(dump_catalog_selection(groups,store));
    active_=next;
    restore_catalog_selections(groups,store,saved_[active_]);
    refresh(groups,store);
    return true;
}
std::string CatalogProfiles::serialize(const std::vector<WeaponEntry>& groups,const Store& store) const {
    std::string out="@preview 1\n@preview_active "+std::to_string(active_)+"\n";
    for(size_t p=0;p<count;++p) {
        const auto records=p==active_?lines_of(dump_catalog_selection(groups,store)):saved_[p];
        for(const auto& line:records) if(line.rfind("@skin ",0)==0)
            out+="@preview_skin "+std::to_string(p)+" "+line.substr(6)+"\n";
    }
    return out;
}
bool CatalogProfiles::restore(const std::vector<std::string>& records,const std::vector<WeaponEntry>& groups,Store& store) {
    active_=0; saved_={};
    if(records.empty()) { refresh(groups,store); return true; }
    bool header=false, active_seen=false, valid=true;
    std::array<std::vector<std::string>,count> parsed;
    for(auto line:records) {
        if(!line.empty() && line.back()=='\r') line.pop_back();
        if(line=="@preview 1" && !header) header=true;
        else if(line.rfind("@preview_active ",0)==0 && !active_seen) {
            active_seen=true; valid=valid && parse_index(std::string_view(line).substr(16),active_);
        } else if(line.rfind("@preview_skin ",0)==0) {
            const auto split=line.find(' ',14);
            size_t p=0;
            if(split==std::string::npos || !parse_index(std::string_view(line).substr(14,split-14),p)) valid=false;
            else parsed[p].push_back("@skin "+line.substr(split+1));
        } else valid=false;
    }
    if(!header || !active_seen || !valid) {
        active_=0; restore_catalog_selections(groups,store,{}); refresh(groups,store); return false;
    }
    // Canonicalize every profile now, clearing only ambiguous/invalid selections.
    for(size_t p=0;p<count;++p) {
        Store scratch=store;
        const auto restored=restore_catalog_selections(groups,scratch,parsed[p]);
        if(restored!=parsed[p].size()) valid=false;
        saved_[p]=lines_of(dump_catalog_selection(groups,scratch));
    }
    restore_catalog_selections(groups,store,saved_[active_]);
    refresh(groups,store);
    return valid;
}
bool CatalogProfiles::restore_document(const std::string& document,const std::vector<WeaponEntry>& groups,Store& store) {
    std::vector<std::string> modern,identity,ordinal;
    bool catalog_marker=false, legacy_valid=true;
    for(auto line:lines_of(document)) {
        if(!line.empty() && line.back()=='\r') line.pop_back();
        if(line.rfind("@profile ",0)==0) break;
        if(line.rfind("@preview",0)==0) modern.push_back(line);
        else if(line.rfind("@catalog",0)==0) {
            if(catalog_marker || line!="@catalog 1") legacy_valid=false;
            catalog_marker=true;
        } else if(line.rfind("@skin ",0)==0) identity.push_back(line);
        else if(line.rfind("skin.sel.",0)==0) ordinal.push_back(line);
    }
    if(!modern.empty()) return restore(modern,groups,store);
    restore_catalog_selections(groups,store,{});
    if(catalog_marker || !identity.empty()) {
        if(legacy_valid && restore_catalog_selections(groups,store,identity)!=identity.size()) legacy_valid=false;
    } else {
        std::unordered_set<std::string> seen;
        for(const auto& line:ordinal) {
            const auto eq=line.find('=');
            if(eq==std::string::npos) { legacy_valid=false; continue; }
            const auto key=line.substr(0,eq);
            const auto group=std::find_if(groups.begin(),groups.end(),[&](const auto& g){return "skin.sel."+g.name==key && local_slot_kind(g.name)!=LocalSlotKind::Unsupported;});
            auto* v=store.find(key);
            if(group==groups.end() || !v) { legacy_valid=false; continue; }
            if(!seen.insert(key).second || store.load(line,nullptr,"skin.sel.")!=1 || (v->v[0]!=-1.f && !SkinData::selected(*group,v->v[0]))) {
                v->v[0]=-1.f; legacy_valid=false;
            }
        }
    }
    restore({},groups,store);
    return legacy_valid;
}
const char* catalog_preview_message(PreviewResult result) {
    switch(result) {
        case PreviewResult::AppliedInPreview: return "Выбрано";
        case PreviewResult::NoSelection: return "Нет выбора";
        case PreviewResult::InvalidChoice: return "Ошибка выбора";
        case PreviewResult::IncompatibleSlot: return "Несовместимая категория";
        case PreviewResult::MissingDefinition: return "Нет определения ID";
        case PreviewResult::UnverifiedDefinition: return "ID не подтверждён";
        case PreviewResult::InterfaceUnavailable: return "Таблица ID недоступна";
        case PreviewResult::Rejected: return "Предпросмотр отклонён";
    }
    return "Неизвестное состояние";
}
}
