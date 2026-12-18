
// ================================================================================
// [TG] @imguisource_bot -> @ImGui_Source_FIXNEY (ImGui Source) -> @il2cpp_src (shit src 🧨)
// ================================================================================

#include "trigger_unity.h"
#include "trigger_build.gen.h"
#include "core/trigger_damage.h"
#include "core/trigger_chance.h"
#include "core/trigger_spread.h"
#include "penetration.h"
#include <cstring>
#include "anti_aim_runtime.h"
#include "third_person_native.h"
#include "smoke_service.h"
#include "world_source.h"
#include "movement.h"
#include "shot_probe.h"
#include "weapon_names.h"
#include "build_config.h"
#include <cmath>
#include <thread>
#include <map>
namespace game {
struct TriggerUnity::State {
 uintptr_t base,apr=0,pawn=0,world=0,command=0,input_system=0;
 uint64_t full_id=0,epoch=0,stamp=0,input_stamp=0;uint8_t team=0;
 bool native_ready=false,native_chance=false;float range=0;
 UnityApi& unity;std::weak_ptr<AimRuntime> aim;
 net::NetReader mem{platform::read_bytes};std::vector<TrackedPlayer> players;
 std::thread::id thread;
 uintptr_t selected_collider=0,selected_weapon=0,selected_parameters=0,selected_boe=0;uint64_t selected_id=0;
 uint32_t selected_tick=0;uint8_t selected_group=0;
 std::map<std::pair<uint64_t,uint8_t>,uintptr_t> hits;
 State(uintptr_t b,UnityApi& u,std::weak_ptr<AimRuntime> a):base(b),unity(u),aim(std::move(a)){
  native_chance=chance_bodies_present();
  uint8_t bytes[16];native_ready=platform::read_bytes(base+trigger_native::CanAttack,bytes,16)&&!std::memcmp(bytes,trigger_native::CanAttackBytes.data(),16);
 }
 bool chance_bodies_present()const{
  for(const auto rva:{build::kRax_ApplyShot,build::kAhl_FillRays,build::kShotGun_BulletsPerShot}){
   uint8_t cur[16];bool pinned=false;
   for(const auto& p:build::kPrologues)if(p.rva==rva){pinned=platform::read_bytes(base+rva,cur,16)&&!std::memcmp(cur,p.bytes,16);break;}
   if(!pinned)return false;
  }
  return true;
 }
 uintptr_t weapon_system()const{
  uintptr_t store=0,array=0;uint64_t count=0;std::string cls;
  if(!mem.read_ptr(pawn+32,store)||!mem.class_name(store,cls)||cls!="hoe"||!mem.read_ptr(store+16,array)||!mem.read_u64(array+24,count)||count>256)return 0;
  for(uint64_t i=0;i<count;++i){uintptr_t sys=0,p=0,w=0;
   if(mem.read_ptr(array+32+8*i,sys)&&mem.class_name(sys,cls)&&cls=="nau"&&mem.read_ptr(sys+24,p)&&p==pawn&&mem.read_ptr(sys+32,w)&&w==world)return sys;
  }return 0;
 }
 bool can_attack(uintptr_t container)const{
  if(!native_ready)return false;const auto sys=weapon_system();uintptr_t boe=0,controller=0,klass=0,function=0,mi=0;
  std::array<uint8_t,168> context{};
  if(!sys||!mem.read_ptr(sys+80,boe)||boe!=container||!mem.read_ptr(sys+64,controller)||!mem.read_ptr(controller,klass)
    ||!mem.read_u64(klass+408+4*16,function)||function!=base+trigger_native::CanAttack
    ||!mem.read_ptr(klass+408+4*16+8,mi)||!mem.read_bytes(boe+48,context.data(),context.size()))return false;
  // uod.usmt(ref WeaponContext), resolved in this build to fdn.usmt slot4.
  // Keep the copied context aligned; the readiness call cannot alter the live command/context.
  alignas(8) std::array<uint8_t,168> snapshot=context;
  return reinterpret_cast<bool (*)(void*,void*,const void*)>(function)(reinterpret_cast<void*>(controller),snapshot.data(),reinterpret_cast<void*>(mi));
 }
 bool local(uintptr_t simulation)const{
  uintptr_t p=0,w=0;uint64_t id=0;std::string cls;const auto now=now_ms();
  return thread==std::this_thread::get_id()&&apr&&pawn&&world&&epoch&&now>=stamp&&now-stamp<=250
   &&mem.read_ptr(apr+24,p)&&p==pawn&&mem.read_ptr(apr+32,w)&&w==world&&mem.read_u64(pawn+16,id)&&id==full_id
   &&mem.class_name(simulation,cls)&&cls=="pse"&&mem.read_ptr(simulation+24,p)&&p==pawn&&mem.read_ptr(simulation+32,w)&&w==world;
 }
 bool input()const{
  uintptr_t a=0,b=0;int32_t blocked=0;const auto now=now_ms();
  return input_system&&now>=input_stamp&&now-input_stamp<=150&&mem.read_ptr(input_system+16,a)
   &&mem.read_ptr(apr+build::kApr_InputProvider,b)&&a==b&&mem.read_i32(input_system+48,blocked)&&blocked>=0&&blocked<=15&&!(blocked&2);
 }
 bool weapon(trigger::Frame& f,uintptr_t& current){
  net::NetObject object;uint16_t health=0;uint8_t state=255,ammo=0,scope=0;
  if(!mem.net_object(pawn,object))return false;auto vitals=object.find("efo"),boe=object.find("ojc");
  if(!vitals||!boe||!mem.read_u16(vitals->obj+16,health)||health>10000
    ||!mem.read_ptr(boe->obj+128,current)||!mem.read_u8(current+16,f.weapon)||!f.weapon
    ||!mem.read_u8(current+82,ammo)||!mem.read_u8(boe->obj+136,state)||state>5
    ||!mem.read_u8(boe->obj+148,scope)||scope>3)return false;
  uintptr_t parameters=0,klass=0,mi=0;uint64_t function=0;
  std::string params_cls;
  if(!mem.read_ptr(current+96,parameters)||!mem.read_ptr(parameters,klass)||!mem.read_u64(klass+408+130*16,function)
    ||function!=base+build::kThirdGunDistance||!mem.read_ptr(klass+408+130*16+8,mi))return false;
  selected_parameters=parameters;selected_boe=boe->obj;
  range=reinterpret_cast<float (*)(void*,const void*)>(function)(reinterpret_cast<void*>(parameters),reinterpret_cast<void*>(mi));
  if(!std::isfinite(range)||range<=0||range>10000)return false;
  f.alive=health>0;f.ammo=ammo>0;f.weapon_ready=can_attack(boe->obj);f.scoped=scope==1;
  f.weapon_has_scope=mem.class_name(parameters,params_cls)&&params_cls=="GunWithScopeParameters";return true;
 }

 // Read PenetrationPower from WeaponDamage (+0x2C) of the currently selected weapon.
 bool read_penetration_power(float& out)const{
  uintptr_t damage=0;std::string cls;int32_t power=0;
  if(!selected_parameters||!mem.read_ptr(selected_parameters+build::kGun_Damage,damage)||!damage
    ||!mem.class_name(damage,cls)||cls!="WeaponDamage"
    ||!mem.read_i32(damage+build::kDmg_Penetration,power)||power<1)return false;
  out=float(power);return true;
 }

 // Expected damage of a hit (Nuar sub_25FB808 -> sub_25FBB7C). Every input is read from the live
 // WeaponDamage object; any missing/odd value leaves damage unknown, so a minimum-damage condition then refuses to fire.
 bool hit_damage(int bone,const TrackedPlayer& tracked,float distance,float& out,float falloff=1.0f)const{
  uintptr_t damage=0,curve=0,native=0;std::string cls;uint16_t h=0,c=0,s=0,l=0;int32_t power=0,pen=0;
  if(!selected_parameters||!std::isfinite(distance)||distance<0||!mem.read_ptr(selected_parameters+build::kGun_Damage,damage)||!damage
    ||!mem.class_name(damage,cls)||cls!="WeaponDamage"||!mem.read_u16(damage+build::kDmg_Head,h)||!mem.read_u16(damage+build::kDmg_ChestArms,c)
    ||!mem.read_u16(damage+build::kDmg_Stomach,s)||!mem.read_u16(damage+build::kDmg_Legs,l)||!mem.read_i32(damage+build::kDmg_Penetration,power)
    ||!mem.read_i32(damage+build::kDmg_ArmorPen,pen)||!tracked.has_hp)return false;
  float scale=1.0f;
  if(!mem.read_ptr(damage+build::kDmg_Curve,curve))return false;
  if(curve){
   if(!mem.class_name(curve,cls)||cls!="AnimationCurve"||!mem.read_ptr(curve+build::kCurve_Native,native)||!native)return false;
   scale=reinterpret_cast<float (*)(void*,float,const void*)>(base+build::kAnimationCurve_Evaluate)(reinterpret_cast<void*>(curve),distance/100.0f,nullptr);
  }
  trigger::WeaponDamageParams w;w.head=int16_t(h);w.chest_arms=int16_t(c);w.stomach=int16_t(s);w.legs=int16_t(l);w.penetration_power=power;w.armor_penetration=pen;
  int32_t value=0;if(!trigger::damage_for_hit(w,bone,tracked.armor,tracked.helmet,scale,value,falloff)||value<0)return false;
  out=float(value);return true;
 }

 // BulletsPerShot of the held weapon: ShotGunParameters overrides the getter, every other gun class returns 1 (dump 0x9666BD8).
 bool bullets(uint32_t& n)const{
  std::string cls;
  if(!selected_parameters||!mem.class_name(selected_parameters,cls))return false;
  if(cls=="ShotGunParameters"){const int v=reinterpret_cast<int (*)(void*,const void*)>(base+build::kShotGun_BulletsPerShot)(reinterpret_cast<void*>(selected_parameters),nullptr);if(v<1||v>16)return false;n=uint32_t(v);return true;}
  if(cls=="GunParameters"||cls=="GunWithScopeParameters"){n=1;return true;}
  return false;
 }
 // collider InstanceID -> HumanBodyBones for one player (same HitBoxCollider table the crosshair trace uses).
 bool collider_bones(const TrackedPlayer& tracked,std::map<int32_t,int>& out)const{
  net::NetObject object;uintptr_t array=0;uint64_t count=0;
  if(!mem.net_object(tracked.pawn,object))return false;const auto display=object.find("uca");
  if(!display||!mem.read_ptr(display->obj+24,array)||!mem.read_u64(array+24,count)||count>64)return false;
  using Instance=int32_t (*)(void*,const void*);auto instance=reinterpret_cast<Instance>(base+build::kObject_GetInstanceID);
  for(uint64_t i=0;i<count;++i){uintptr_t ref=0,collider=0;int32_t bone=-1;
   if(mem.read_ptr(array+32+8*i,ref)&&mem.read_i32(ref+32,bone)&&mem.read_ptr(ref+40,collider)&&collider)out[instance(reinterpret_cast<void*>(collider),nullptr)]=bone;}
  return !out.empty();
 }
 // Nuar sub_25856B4/sub_258424C: copy the live WeaponContext, seed Random with the command tick, advance recoil with the game's own
 // rax.ofug, let ahl.hsht draw the pellet rays, repeat 64/bullets times and count the rays whose first hit is the target (allowed groups).
 // Every game call is on a private copy; if anything looks off the chance stays unknown and the trigger will not fire on it.
 // aim_from/aim_to: rotate the predicted spread rays from the crosshair direction to the Aim (Silent) direction,
 // so "by aim" measures the chance of the shot Silent will actually fire, not of the crosshair ray.
 bool hit_chance(const TrackedPlayer& tracked,uint8_t groups,uint32_t tick,float threshold,bool through_walls,float& out,
                 const esp::Vec3* aim_from=nullptr,const esp::Vec3* aim_to=nullptr)const{
  esp::Vec3 rk{};float rc=1.f;const bool rotate=aim_from&&aim_to;
  if(rotate){
   rk={aim_from->y*aim_to->z-aim_from->z*aim_to->y,aim_from->z*aim_to->x-aim_from->x*aim_to->z,aim_from->x*aim_to->y-aim_from->y*aim_to->x};
   rc=aim::dot(*aim_from,*aim_to);if(!std::isfinite(rc)||rc<=-.999f)return false;
  }
  auto turn=[&](esp::Vec3 v)->esp::Vec3{
   if(!rotate)return v;  // Rodrigues: rotation that takes aim_from onto aim_to
   const esp::Vec3 kv{rk.y*v.z-rk.z*v.y,rk.z*v.x-rk.x*v.z,rk.x*v.y-rk.y*v.x};const float f=aim::dot(rk,v)/(1.f+rc);
   return {v.x*rc+kv.x+rk.x*f,v.y*rc+kv.y+rk.y*f,v.z*rc+kv.z+rk.z*f};
  };
  uint32_t n=0;if(!native_chance||!tick||!selected_boe||!selected_parameters||!bullets(n))return false;
  const uint32_t total=trigger::chance_total_rays(n);if(!total)return false;
  float init_power=0.0f;
  const bool pen_ok=through_walls&&game::penetration_ready()&&read_penetration_power(init_power);
  alignas(8) std::array<uint8_t,build::kCtx_Size> base_ctx{};
  if(!mem.read_bytes(selected_boe+48,base_ctx.data(),base_ctx.size()))return false;
  const uint32_t seed=trigger::hit_random_state(tick);std::memcpy(base_ctx.data()+build::kCtx_HitRandom,&seed,4);
  reinterpret_cast<void (*)(void*,bool,const void*)>(base+build::kRax_ApplyShot)(base_ctx.data(),true,nullptr);
  for(uint32_t i=0;i<8;++i){float v;std::memcpy(&v,base_ctx.data()+build::kCtx_Recoil+4*i,4);if(!std::isfinite(v))return false;}
  uint32_t state=0;std::memcpy(&state,base_ctx.data()+build::kCtx_HitRandom,4);if(!state)return false;
  std::map<int32_t,int> bones;if(!collider_bones(tracked,bones))return false;
  struct Span{void* ptr;int32_t length;};struct RayData{float o[3],d[3];};
  using Fill=void (*)(void*,Span*,void*,const void*);auto fill=reinterpret_cast<Fill>(base+build::kAhl_FillRays);
  auto cast=reinterpret_cast<third_native::Ray>(base+build::kThirdRaycast);
  uint32_t hits=0;
  for(uint32_t batch=0;batch<64/n;++batch){
   alignas(8) std::array<uint8_t,build::kCtx_Size> ctx=base_ctx;std::memcpy(ctx.data()+build::kCtx_HitRandom,&state,4);
   RayData rays[16]{};Span span{rays,int32_t(n)};
   {game::shot_probe::PredictGuard g;fill(reinterpret_cast<void*>(selected_parameters),&span,ctx.data(),nullptr);}
   if(span.ptr!=rays||span.length!=int32_t(n))return false;
   uint32_t next=0;std::memcpy(&next,ctx.data()+build::kCtx_HitRandom,4);if(!next)return false;
   std::array<uint8_t,build::kCtx_Size> check=ctx,reference=base_ctx;  // the context must be untouched but for the random state
   std::memset(check.data()+build::kCtx_HitRandom,0,4);std::memset(reference.data()+build::kCtx_HitRandom,0,4);
   if(check!=reference)return false;
   state=next;
   for(uint32_t i=0;i<n;++i){
    const auto& r=rays[i];float len2=0;for(float v:{r.o[0],r.o[1],r.o[2],r.d[0],r.d[1],r.d[2]})if(!std::isfinite(v))return false;
    len2=r.d[0]*r.d[0]+r.d[1]*r.d[1]+r.d[2]*r.d[2];if(!(len2>=.998f&&len2<=1.002f))return false;  // |d| in [0.999,1.001] (sub_2581DC8)
    const esp::Vec3 rd=turn({r.d[0],r.d[1],r.d[2]});
    third_native::Hit hit{};
    if(!third_native::direct_ray(cast,{r.o[0],r.o[1],r.o[2]},rd,range,hit)||!hit.collider)continue;
    const auto found=bones.find(hit.collider);
    if(found!=bones.end()){
     if(hitbox::bone_group(found->second)&groups)++hits;
    }else if(pen_ok){
     pen::TraceResult pen_res{};
     auto classify=[&](int32_t col,int32_t){return bones.count(col)?pen::HitKind::Target:pen::HitKind::Wall;};
     if(game::trace_penetration_ray({r.o[0],r.o[1],r.o[2]},rd,range,init_power,classify,pen_res)
       &&pen_res.reached&&pen_res.falloff>0.0f){
      const auto pf=bones.find(pen_res.hit_collider);
      if(pf!=bones.end()&&(hitbox::bone_group(pf->second)&groups))++hits;
     }
    }
   }
  }
  const auto decision=trigger::chance_decision(hits,total,total,threshold);
  if(decision==trigger::Chance::Invalid)return false;
  float percent=float(double(hits)*100.0/double(total));
  if(decision==trigger::Chance::Pass&&percent<threshold)percent=threshold;
  if(decision==trigger::Chance::Fail&&percent>=threshold)percent=std::nextafter(threshold,0.0f);
  out=percent;return true;
 }
 bool evaluate(uintptr_t simulation,uintptr_t cmd,const trigger::Config& config,trigger::Frame& out){
  hits.clear();
  selected_collider=selected_weapon=selected_parameters=selected_boe=selected_id=0;
  if(cmd!=command||!local(simulation))return false;
  trigger::Frame f;f.now_ms=now_ms();f.epoch=epoch;f.local_id=full_id;f.input_active=input();
  if(!mem.read_bytes(cmd+16,&f.tick,4)||!weapon(f,selected_weapon))return false;
  if(selected_boe){
   float progress=0.f,mult=1.f,actual[2]={};
   if(mem.read_bytes(selected_boe+build::kBoe_RecoilProgress,&progress,4)&&std::isfinite(progress)
     &&mem.read_bytes(selected_boe+build::kBoe_RecoilActual,actual,8)&&std::isfinite(actual[0])&&std::isfinite(actual[1])){
    if(!mem.read_bytes(selected_boe+build::kBoe_AccuracyMult,&mult,4)||!std::isfinite(mult)||mult<0.f||mult>10.f)mult=1.f;
    const float rx=actual[0]*mult,ry=actual[1]*mult;
    f.recoil_sq=rx*rx+ry*ry;
    f.weapon_rest_percent=std::clamp((1.0f-std::clamp(progress,0.0f,1.0f))*100.0f,0.0f,100.0f);
    f.weapon_rest_known=true;
   }
  }
  float move[2]={};
  if(mem.read_bytes(cmd+build::kXws_Move,move,sizeof move)&&std::isfinite(move[0])&&std::isfinite(move[1])){
   f.moving_known=true;f.moving=(move[0]*move[0]+move[1]*move[1])>0.0001f;
  }
  net::NetObject local_object;uint8_t grounded=0,jumped=0;
  if(mem.net_object(pawn,local_object))if(const auto movement=local_object.find("dcx")){
   f.grounded_known=mem.read_u8(movement->obj+96,grounded)&&grounded<=1&&mem.read_u8(movement->obj+108,jumped)&&jumped<=1;
   f.grounded=grounded==1&&jumped==0;
  }
  uintptr_t camera=0,native=0;esp::Vec3 eye{};
  if(!mem.read_ptr(apr+72,camera)||!unity.transform_position(camera,eye)||!mem.read_ptr(camera+16,native))return false;
  struct Q{float x,y,z,w;}q{};
  reinterpret_cast<void (*)(void*,Q*,const void*)>(base+build::kTransform_get_rotation_Injected)(reinterpret_cast<void*>(native),&q,nullptr);
  for(float v:{q.x,q.y,q.z,q.w})if(!std::isfinite(v))return false;
  esp::Vec3 direction{2*(q.x*q.z+q.y*q.w),2*(q.y*q.z-q.x*q.w),1-2*(q.x*q.x+q.y*q.y)};
  const float length=std::sqrt(aim::dot(direction,direction));if(!std::isfinite(length)||length<.5f||length>1.5f)return false;
  direction={direction.x/length,direction.y/length,direction.z/length};
  // Exact Nuar sub_258375C: predict next-shot spread ray(s) from tick seed + rax.ofug + ahl.hsht.
  auto predict_spread_rays=[&](uint32_t tick,std::vector<std::pair<esp::Vec3,esp::Vec3>>& out_rays)->bool{
   out_rays.clear();
   uint32_t n=0;if(!native_chance||!tick||!selected_boe||!selected_parameters||!bullets(n)||n>16)return false;
   alignas(8) std::array<uint8_t,build::kCtx_Size> ctx{};
   if(!mem.read_bytes(selected_boe+48,ctx.data(),ctx.size()))return false;
   const uint32_t seed=trigger::hit_random_state(tick);std::memcpy(ctx.data()+build::kCtx_HitRandom,&seed,4);
   reinterpret_cast<void (*)(void*,bool,const void*)>(base+build::kRax_ApplyShot)(ctx.data(),true,nullptr);
   for(uint32_t i=0;i<8;++i){float v;std::memcpy(&v,ctx.data()+build::kCtx_Recoil+4*i,4);if(!std::isfinite(v))return false;}
   uint32_t state=0;std::memcpy(&state,ctx.data()+build::kCtx_HitRandom,4);if(!state)return false;
   struct Span{void* ptr;int32_t length;};struct RayData{float o[3],d[3];};
   RayData rays[16]{};Span span{rays,int32_t(n)};
   {game::shot_probe::PredictGuard g;reinterpret_cast<void (*)(void*,Span*,void*,const void*)>(base+build::kAhl_FillRays)(reinterpret_cast<void*>(selected_parameters),&span,ctx.data(),nullptr);}
   if(span.ptr!=rays||span.length!=int32_t(n))return false;
   for(uint32_t i=0;i<n;++i){
    const auto& r=rays[i];
    bool ok=true;for(float v:{r.o[0],r.o[1],r.o[2],r.d[0],r.d[1],r.d[2]})if(!std::isfinite(v)){ok=false;break;}
    if(!ok)return false;
    const float len2=r.d[0]*r.d[0]+r.d[1]*r.d[1]+r.d[2]*r.d[2];if(!(len2>=.998f&&len2<=1.002f))return false;
    out_rays.push_back({{r.o[0],r.o[1],r.o[2]},{r.d[0],r.d[1],r.d[2]}});
   }
   return !out_rays.empty();
  };
  struct {bool active=false,spread_solved=false;esp::Vec3 dir{};} aim_shot;
  auto build_target=[&](const TrackedPlayer& tracked,const net::NetObject& object,uint64_t id,int bone,uintptr_t collider,
                        esp::Vec3 origin,esp::Vec3 hit_point,float hit_dist,bool visible,float falloff)->trigger::Target {
   // aim_shot (set by the "by aim" branch below): chance is taken along the Aim direction, and is 100% when
   // Silent also solves No Spread (the shot is compensated onto the point).
   uint8_t protection=1;
   const auto immune=object.find("whi");
   trigger::Target t;t.full_id=id;t.pawn=tracked.pawn;t.group=hitbox::bone_group(bone);t.bone=bone;
   t.collider=collider;t.current=t.enemy=t.alive=true;t.visible=visible;
   t.protection_known=immune&&mem.read_u8(immune->obj+build::kUmw_Untouchable,protection)&&protection<=1;t.protected_now=protection!=0;
   const auto smoke=find_smoke_service(mem,pawn);t.smoke_known=smoke.kind!=SmokeService::Unavailable;
   if(smoke.kind==SmokeService::Clear)t.smoke_blocked=false;
   else if(smoke.kind==SmokeService::VolumeQuery)t.smoke_blocked=reinterpret_cast<bool (*)(void*,esp::Vec3,esp::Vec3,const void*)>(base+build::kSmoke_Linecast)(reinterpret_cast<void*>(smoke.object),origin,hit_point,nullptr);
   if(config.conditions.minimum_damage>0)t.damage_known=hit_damage(bone,tracked,hit_dist,t.damage,falloff);
   if(config.hit_chance>0){
    if(aim_shot.active&&aim_shot.spread_solved){t.chance_known=true;t.chance=100.f;}
    else if(aim_shot.active)t.chance_known=hit_chance(tracked,config.conditions.groups,f.tick,config.hit_chance,config.conditions.walls&&!visible,t.chance,&direction,&aim_shot.dir);
    else t.chance_known=hit_chance(tracked,config.conditions.groups,f.tick,config.hit_chance,config.conditions.walls&&!visible,t.chance);
   }
   hits[{t.full_id,t.group}]=collider;return t;
  };
  auto trace_from=[&](esp::Vec3 origin,esp::Vec3 dir)->trigger::Target {
   const float d=std::sqrt(aim::dot(dir,dir));if(!std::isfinite(d)||d<.001f)return {};
   dir={dir.x/d,dir.y/d,dir.z/d};
   third_native::Hit hit{};auto ray=reinterpret_cast<third_native::Ray>(base+build::kThirdRaycast);
   if(!third_native::direct_ray(ray,origin,dir,range,hit)||!hit.collider||!std::isfinite(hit.distance)||hit.distance<=0)return {};
   using Instance=int32_t (*)(void*,const void*);auto instance=reinterpret_cast<Instance>(base+build::kObject_GetInstanceID);
   struct EnemyHitbox{size_t player_idx;uint64_t full_id;int bone;uintptr_t collider;net::NetObject object;};
   std::map<int32_t,EnemyHitbox> enemy_map;
   const bool need_map=config.conditions.walls&&game::penetration_ready();
   for(size_t pi=0;pi<players.size();++pi){
    const auto& tracked=players[pi];
    if(tracked.pawn==pawn||!tracked.has_actor||!team||!tracked.team||tracked.team==team)continue;
    net::NetObject object;uint64_t id=0;uint16_t hp=0;
    if(!mem.net_object(tracked.pawn,object)||object.id.owner!=tracked.id||object.id.instance!=tracked.instance
      ||!mem.read_u64(tracked.pawn+16,id))continue;
    const auto display=object.find("uca"),vitals=object.find("efo");
    uintptr_t array=0;uint64_t count=0;
    if(!display||!vitals||!mem.read_u16(vitals->obj+16,hp)||!hp||hp>10000
      ||!mem.read_ptr(display->obj+24,array)||!mem.read_u64(array+24,count)||count>64)continue;
    for(uint64_t i=0;i<count;++i){uintptr_t ref=0,collider=0,n=0;int32_t bone=-1;
     if(!mem.read_ptr(array+32+8*i,ref)||!mem.read_i32(ref+32,bone)||!mem.read_ptr(ref+40,collider)
        ||!mem.read_ptr(collider+16,n))continue;
     const int32_t cid=instance(reinterpret_cast<void*>(collider),nullptr);
     if(cid==hit.collider){
      return build_target(tracked,object,id,bone,collider,origin,hit.point,hit.distance,true,1.0f);
     }
     if(need_map&&cid)enemy_map.emplace(cid,EnemyHitbox{pi,id,bone,collider,object});
    }
   }
   // Direct ray hit a wall. If trigger.walls is enabled and PenetrationConfiguration is ready, walk SurfaceCaster (mask 81936).
   if(need_map&&!enemy_map.empty()){
    float init_power=0.0f;
    if(read_penetration_power(init_power)){
     pen::TraceResult pen_res{};
     auto classify=[&](int32_t col,int32_t){
      return enemy_map.count(col)?pen::HitKind::Target:pen::HitKind::Wall;
     };
     if(game::trace_penetration_ray(origin,dir,range,init_power,classify,pen_res)&&pen_res.reached&&pen_res.falloff>0.0f){
      const auto it=enemy_map.find(pen_res.hit_collider);
      if(it!=enemy_map.end()){
       const auto& eh=it->second;
       return build_target(players[eh.player_idx],eh.object,eh.full_id,eh.bone,eh.collider,
                           origin,pen_res.hit_point,pen_res.hit_distance,pen_res.walls_crossed==0,pen_res.falloff);
      }
     }
    }
   }
   return {};
  };
  auto trace=[&](esp::Vec3 dir)->trigger::Target { return trace_from(eye,dir); };
  if(config.mode==0||config.mode==2){
   // Nuar sub_258196C:2533047: when aim.spread is enabled, check predicted next-shot spread rays instead of center ray.
   std::vector<std::pair<esp::Vec3,esp::Vec3>> spread_rays;
   if(config.no_spread&&predict_spread_rays(f.tick,spread_rays)){
    for(const auto& sr:spread_rays){
     auto t=trace_from(sr.first,sr.second);
     if(t.pawn&&(t.group&config.conditions.groups)){f.crosshair=t;break;}
     if(!f.crosshair.pawn&&t.pawn)f.crosshair=t;
    }
    // Predicted spread rays found nobody: the shot is compensated / centred anyway, so also accept the plain crosshair ray.
    if(!f.crosshair.pawn)f.crosshair=trace(direction);
   }else{
    f.crosshair=trace(direction);
   }
  }
  if(config.mode==1||config.mode==2)if(auto a=aim.lock()){
   const auto chosen=a->feedback();const auto now=now_ms();
   if(chosen&&chosen->state==aim::State::Ready&&chosen->target_pawn&&chosen->weapon_id==f.weapon&&now>=chosen->timestamp_ms&&now-chosen->timestamp_ms<=100){
    const auto point=chosen->target_point;
    esp::Vec3 to{point.x-eye.x,point.y-eye.y,point.z-eye.z};
    const float tl=std::sqrt(aim::dot(to,to));
    if(std::isfinite(tl)&&tl>.001f){
     aim_shot.active=true;aim_shot.dir={to.x/tl,to.y/tl,to.z/tl};
     aim_shot.spread_solved=chosen->config.mode==2&&chosen->config.no_spread;
     auto t=trace(to);
     aim_shot.active=false;
     if(t.pawn==chosen->target_pawn)f.aim=t;
    }
   }
  }
  if(config.wait_aim){
   if(auto a=aim.lock()){
    const auto chosen=a->feedback();const auto now=now_ms();
    f.aim_settled=chosen&&chosen->timestamp_ms&&now>=chosen->timestamp_ms&&now-chosen->timestamp_ms<=100&&chosen->aim_settled;
   } else f.aim_settled=false;
  } else {
   f.aim_settled=true;
  }
  out=f;return true;
 }

 bool evaluate_knife(uintptr_t simulation,uintptr_t cmd,const auto_knife::Config&,auto_knife::Frame& out){
  if(cmd!=command||!local(simulation))return false;
  auto_knife::Frame kf;kf.now_ms=now_ms();kf.epoch=epoch;kf.local_id=full_id;kf.input_active=input();
  if(!mem.read_bytes(cmd+16,&kf.tick,4))return false;
  net::NetObject local_obj;uint16_t local_hp=0;uintptr_t boe_ptr=0,cur_wp=0,params=0;
  if(!mem.net_object(pawn,local_obj))return false;
  auto lv=local_obj.find("efo"),lb=local_obj.find("ojc");
  if(!lv||!lb||!mem.read_u16(lv->obj+16,local_hp)||local_hp>10000)return false;
  kf.alive=local_hp>0;boe_ptr=lb->obj;
  if(!mem.read_ptr(boe_ptr+build::kBoe_CurrentWeapon,cur_wp)||!mem.read_u8(cur_wp+build::kLhp_WeaponId,kf.weapon)||!kf.weapon)return false;
  kf.is_knife=is_knife_weapon(kf.weapon);
  if(!kf.is_knife){out=kf;return true;}
  std::string pcls;float knife_range=0.0f;esp::Vec3 box_sz{0.15f,0.15f,0.15f};
  if(!mem.read_ptr(cur_wp+96,params)||!mem.class_name(params,pcls)||pcls!="KnifeParameters"
     ||!mem.read_f32(params+build::kKnifeParams_DistanceField,knife_range)||!std::isfinite(knife_range)||knife_range<0.5f||knife_range>5.0f)return false;
  esp::Vec3 rb{};
  if(mem.read_bytes(params+build::kKnifeParams_BoxCastField,&rb,sizeof rb)&&std::isfinite(rb.x)&&std::isfinite(rb.y)&&rb.x>0.01f&&rb.y>0.01f){
   box_sz={std::min(rb.x*0.35f,0.35f),std::min(rb.y*0.35f,0.35f),rb.z};
  }
  kf.weapon_ready=can_attack(boe_ptr);
  if(!kf.alive||!kf.input_active||!kf.weapon_ready){out=kf;return true;}
  uintptr_t camera=0,native=0;esp::Vec3 eye{};
  if(!mem.read_ptr(apr+72,camera)||!unity.transform_position(camera,eye)||!mem.read_ptr(camera+16,native))return false;
  struct Q{float x,y,z,w;}q{};
  reinterpret_cast<void (*)(void*,Q*,const void*)>(base+build::kTransform_get_rotation_Injected)(reinterpret_cast<void*>(native),&q,nullptr);
  for(float v:{q.x,q.y,q.z,q.w})if(!std::isfinite(v))return false;
  esp::Vec3 right{1-2*(q.y*q.y+q.z*q.z),2*(q.x*q.y+q.z*q.w),2*(q.x*q.z-q.y*q.w)};
  esp::Vec3 up{2*(q.x*q.y-q.z*q.w),1-2*(q.x*q.x+q.z*q.z),2*(q.y*q.z+q.x*q.w)};
  esp::Vec3 forward{2*(q.x*q.z+q.y*q.w),2*(q.y*q.z-q.x*q.w),1-2*(q.x*q.x+q.y*q.y)};
  const float fl=std::sqrt(aim::dot(forward,forward));if(!std::isfinite(fl)||fl<.5f||fl>1.5f)return false;
  forward={forward.x/fl,forward.y/fl,forward.z/fl};
  using Instance=int32_t (*)(void*,const void*);auto instance=reinterpret_cast<Instance>(base+build::kObject_GetInstanceID);
  struct EnemyCol{size_t player_idx;uint64_t full_id;uintptr_t collider;net::NetObject object;};
  std::map<int32_t,EnemyCol> enemy_cols;
  for(size_t pi=0;pi<players.size();++pi){
   const auto& tr=players[pi];
   if(tr.pawn==pawn||!tr.has_actor||!team||!tr.team||tr.team==team)continue;
   net::NetObject obj;uint64_t id=0;uint16_t hp=0;
   if(!mem.net_object(tr.pawn,obj)||obj.id.owner!=tr.id||obj.id.instance!=tr.instance||!mem.read_u64(tr.pawn+16,id))continue;
   auto vitals=obj.find("efo"),display=obj.find("uca");
   uintptr_t arr=0;uint64_t cnt=0;
   if(!vitals||!display||!mem.read_u16(vitals->obj+16,hp)||!hp||hp>10000
      ||!mem.read_ptr(display->obj+24,arr)||!mem.read_u64(arr+24,cnt)||cnt>64)continue;
   for(uint64_t i=0;i<cnt;++i){uintptr_t ref=0,col=0,nn=0;
    if(!mem.read_ptr(arr+32+8*i,ref)||!mem.read_ptr(ref+40,col)||!mem.read_ptr(col+16,nn))continue;
    if(const int32_t cid=instance(reinterpret_cast<void*>(col),nullptr))enemy_cols.emplace(cid,EnemyCol{pi,id,col,obj});
   }
  }
  if(enemy_cols.empty()){out=kf;return true;}
  auto ray=reinterpret_cast<third_native::Ray>(base+build::kThirdRaycast);
  // Nuar sub_26CBA88: probe center forward ray first, then slight box-cast bounds around aim center (mask 81920), verify walls (16400).
  const esp::Vec3 origins[5]={
   eye,
   {eye.x+right.x*box_sz.x,eye.y+right.y*box_sz.x,eye.z+right.z*box_sz.x},
   {eye.x-right.x*box_sz.x,eye.y-right.y*box_sz.x,eye.z-right.z*box_sz.x},
   {eye.x+up.x*box_sz.y,eye.y+up.y*box_sz.y,eye.z+up.z*box_sz.y},
   {eye.x-up.x*box_sz.y,eye.y-up.y*box_sz.y,eye.z-up.z*box_sz.y},
  };
  for(size_t oi=0;oi<5;++oi){
   const float reach=(oi==0)?knife_range:(knife_range*0.95f);
   third_native::Hit ahit{};
   if(!ray(origins[oi],forward,&ahit,reach,build::kLayersNuarActors,0,nullptr)||!ahit.collider||!std::isfinite(ahit.distance)||ahit.distance<=0)continue;
   const auto found=enemy_cols.find(ahit.collider);
   if(found==enemy_cols.end())continue;
   third_native::Hit whit{};
   const bool wall_hit=ray(origins[oi],forward,&whit,std::min(reach,ahit.distance),build::kLayersNuarWalls,0,nullptr);
   uint8_t prot=1;
   const auto immune=found->second.object.find("whi");
   kf.target.full_id=found->second.full_id;
   kf.target.pawn=players[found->second.player_idx].pawn;
   kf.target.collider=found->second.collider;
   kf.target.current=kf.target.enemy=kf.target.alive=true;
   kf.target.protection_known=immune&&mem.read_u8(immune->obj+build::kUmw_Untouchable,prot)&&prot<=1;
   kf.target.protected_now=prot!=0;
   kf.target.wall_blocked=wall_hit;
   break;
  }
  out=kf;return true;
 }

 bool current(uintptr_t simulation,uintptr_t cmd,const trigger::Config& config,const trigger::Frame& f,const trigger::Target& target){
  if(!local(simulation)||!input()||cmd!=command||f.epoch!=epoch||f.local_id!=full_id)return false;
  const auto weapon_before=selected_weapon;const auto found=hits.find({target.full_id,target.group});
  if(found==hits.end())return false;const auto collider_before=found->second;
  trigger::Frame check;
  if(!evaluate(simulation,cmd,config,check)||!check.alive||!check.weapon_ready||!check.ammo||!check.input_active
    ||check.tick!=f.tick||check.weapon!=f.weapon||selected_weapon!=weapon_before||(config.conditions.scoped&&!check.scoped)
    ||(config.conditions.pause_airborne&&(!check.grounded_known||!check.grounded))
    ||(config.conditions.pause_moving&&(!check.moving_known||check.moving))
    ||(config.weapon_at_rest_percent>0&&(!check.weapon_rest_known||!trigger::weapon_at_rest_ok(check.recoil_sq,check.weapon_rest_percent,config.weapon_at_rest_percent))))return false;
  const auto& t=(check.crosshair.pawn==target.pawn&&check.crosshair.group==target.group)?check.crosshair:check.aim;
  if(t.collider!=collider_before)return false;
  return t.current&&t.full_id==target.full_id&&t.pawn==target.pawn&&t.group==target.group&&t.protection_known&&!t.protected_now
   &&t.smoke_known==target.smoke_known&&t.smoke_blocked==target.smoke_blocked;
 }
};
TriggerUnity::TriggerUnity(uintptr_t base,UnityApi& api,std::weak_ptr<AimRuntime> aim):state_(std::make_shared<State>(base,api,std::move(aim))){}
TriggerApi TriggerUnity::api(){auto s=state_;TriggerApi a;a.read=platform::read_bytes;a.write=make_unity_anti_aim_api(s->base).write;
 a.evaluate=[s](auto sim,auto command,const auto& c,auto& f){return s->evaluate(sim,command,c,f);};a.current=[s](auto sim,auto cmd,const auto& c,const auto& f,const auto& t){return s->current(sim,cmd,c,f,t);};
 a.evaluate_knife=[s](auto sim,auto cmd,const auto& kc,auto& kf){return s->evaluate_knife(sim,cmd,kc,kf);};
 a.report_combat=movement_report_trigger;return a;}
void TriggerUnity::on_local(uintptr_t apr,const PlayerReader& reader){auto s=state_;uintptr_t p=0,w=0;uint64_t id=0;
 if(!s->mem.read_ptr(apr+24,p)||!s->mem.read_ptr(apr+32,w)||w!=reader.world()||!s->mem.read_u64(p+16,id)){s->apr=0;return;}
 if(s->apr!=apr||s->pawn!=p||s->world!=w||s->full_id!=id){++s->epoch;if(!s->epoch)++s->epoch;s->command=s->input_system=0;}
 s->apr=apr;s->pawn=p;s->world=w;s->full_id=id;s->team=reader.local_team();s->players=reader.players();s->stamp=now_ms();s->thread=std::this_thread::get_id();}
void TriggerUnity::observe(uintptr_t input,uintptr_t cmd){state_->input_system=input;state_->command=cmd;state_->input_stamp=now_ms();}
bool TriggerUnity::prepare(TriggerRuntime& runtime,uintptr_t simulation){return state_->command&&runtime.prepare(simulation,state_->command);}
}
