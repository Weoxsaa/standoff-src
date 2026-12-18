
// ================================================================================
// Protected source: @imguisource_bot
// Official channels: t.me/ImGui_Source_FIXNEY & t.me/il2cpp_src
// ================================================================================

#include "chams_unity.h"
#include "chams_build.gen.h"
#include "core/chams_glow.h"
#include "core/chams_skeleton.h"
#include "anti_aim_runtime.h"
#include "world_source.h"
#include "build_config.h"
#include "platform/log.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#include <stdexcept>
#include <thread>
namespace game {
namespace {
struct V4 {float x,y,z,w;};
struct M4 {float v[16];};
struct Target {alignas(8) unsigned char bytes[40]{};};
static_assert(sizeof(Target)==40);
using P=void*;
using Obj=P (*)(P,const void*);
using Void=void (*)(P,const void*);
using Handle=uintptr_t (*)(P,const void*);
using Free=void (*)(uintptr_t*,const void*);
using Alive=bool (*)(P,const void*);
struct Root {
 uintptr_t value=0,handle=0;Free free=nullptr;Void destroy=nullptr;Alive alive=nullptr;
 std::thread::id thread;
 ~Root(){if(value&&destroy&&thread==std::this_thread::get_id()&&(!alive||alive(reinterpret_cast<P>(value),nullptr)))destroy(reinterpret_cast<P>(value),nullptr);if(handle&&free)free(&handle,nullptr);}
};
using Owner=std::shared_ptr<Root>;
struct AudioScope {const void* owner=nullptr;uintptr_t pawn=0,world=0;uint64_t full_id=0,epoch=0,local=0;uintptr_t event=0;uint8_t kind=0;bool parameter=false,ambiguous=false;};
thread_local AudioScope audio_scope;
}
struct ChamsUnity::State {
 uintptr_t base;UnityApi& unity;std::string path;net::NetReader mem{platform::read_bytes};
 std::thread::id thread;std::mutex mutex;
 uintptr_t apr=0,pawn=0,world=0;uint64_t full_id=0,epoch=0,stamp=0;
 std::vector<TrackedPlayer> players;uint8_t team=0;
 bool valid=false,failed=false;
 Owner request,bundle,material_type,command,command_type,mesh_type,renderer_type,vector_type,color_type,int_type;
 std::array<Owner,5> material_requests,assets;
 struct CamBind {uintptr_t yio=0,camera=0;uint64_t stamp=0;};
 std::array<CamBind,8> cam_binds{};
 uintptr_t arms_yio=0,arms_camera=0;
 bool first_person=true,arms_cam_logged=false,bundle_logged=false,assets_ready=false,replace_logged=false,draw_main_logged=false,draw_arms_logged=false;
 int main_width=0,main_height=0;
 std::vector<uintptr_t> seen_cameras;
 struct Glow {ChamsItem item;ChamsMesh mesh;chams::MaterialPlan plan;Owner owner;float radius=0,intensity=0;};
 std::vector<Glow> glows;int width=0,height=0;M4 camera_view{},camera_projection{};chams::Projection skeleton_projection;
 std::map<std::string,Owner> materials;
 std::map<std::string,int> property_ids;
 std::vector<Owner> submitted;
 struct Replacement {ChamsItem item;Owner renderer,source,array;std::vector<Owner> materials;std::vector<uintptr_t> expected;};
 std::vector<Replacement> replacements;
 struct Heard {uint64_t id=0,epoch=0;std::array<uint64_t,2> stamp{};};
 std::map<uintptr_t,Heard> heard;bool sound_ready=false;
 State(uintptr_t b,UnityApi& a,std::string p):base(b),unity(a),path(std::move(p)){
  for(const auto& anchor:chams_native::anchors){uint8_t bytes[16];if(!platform::read_bytes(base+anchor.rva,bytes,16)||std::memcmp(bytes,anchor.bytes.data(),16)){failed=true;break;}}
 }
 template<class F>F at(uint64_t rva)const{return reinterpret_cast<F>(base+rva);}
 Owner hold(uintptr_t object,bool native=false){
  if(!object)return {};
  auto root=std::make_shared<Root>();root->value=object;root->free=at<Free>(build::kAntiHandleFree);
  root->thread=std::this_thread::get_id();root->alive=at<Alive>(chams_native::Alive);
  root->handle=at<Handle>(build::kAntiHandleAlloc)(reinterpret_cast<P>(object),nullptr);
  if(!root->handle)return {};
  if(native)root->destroy=at<Void>(chams_native::Destroy);return root;
 }
 bool alive(uintptr_t obj)const{uintptr_t klass=0,native=0;return obj&&mem.read_ptr(obj,klass)&&mem.read_ptr(obj+16,native)&&at<Alive>(chams_native::Alive)(reinterpret_cast<P>(obj),nullptr);}
 Owner text(const std::string& str){
  if(str.size()>512)return {};
  auto object=reinterpret_cast<uintptr_t>(at<P (*)(int,const void*)>(chams_native::StringNew)(int(str.size()),nullptr));
  auto owner=hold(object);if(!owner)return {};
  std::vector<uint16_t> chars;for(unsigned char c:str){if(c>127)return {};chars.push_back(c);}
  // FastAllocateString owns a fresh IL2CPP UTF16 buffer; never modify a shared string.
  auto write=make_unity_anti_aim_api(base).write;
  if(!write(object+20,chars.data(),chars.size()*2))return {};return owner;
 }
 Owner type(const char* name){auto s=text(name);if(!s)return {};return hold(reinterpret_cast<uintptr_t>(at<Obj>(chams_native::TypeGet)(reinterpret_cast<P>(s->value),nullptr)));}
 Owner create(const Owner& type,uint64_t ctor){if(!type)return {};auto owner=hold(reinterpret_cast<uintptr_t>(at<Obj>(chams_native::ObjectAllocate)(reinterpret_cast<P>(type->value),nullptr)));if(!owner)return {};
  at<Void>(ctor)(reinterpret_cast<P>(owner->value),nullptr);
  if(ctor==chams_native::CommandNew){owner->destroy=at<Void>(chams_native::Release);owner->alive=nullptr;}
  else owner->destroy=at<Void>(chams_native::Destroy);return owner;}
 bool done(const Owner& r){return r&&at<Alive>(chams_native::IsDone)(reinterpret_cast<P>(r->value),nullptr);}
 bool ready(){
  if(failed)return false;
  if(assets_ready){
   bool all_alive=true;
   for(const auto& a:assets)if(!a||!alive(a->value)){all_alive=false;break;}
   if(all_alive)return true;
   // Scene transition / Resources.UnloadUnusedAssets destroyed one or more bundle materials; reload cleanly.
   LOGI("chams: bundle material unloaded across scene change, reloading");
   assets={};material_requests={};bundle.reset();request.reset();materials.clear();
   assets_ready=false;bundle_logged=false;
  }
  if(!material_type)material_type=type("UnityEngine.Material, UnityEngine.CoreModule");
  if(!material_type){failed=true;LOGW("chams: Material type unavailable");return false;}
  if(!request&&!bundle){auto s=text(path);if(!s)return false;request=hold(reinterpret_cast<uintptr_t>(at<Obj>(chams_native::LoadBundle)(reinterpret_cast<P>(s->value),nullptr)));if(!request){failed=true;LOGW("chams: original bundle request failed");}return false;}
  if(!bundle){
   if(!done(request))return false;
   bundle=hold(reinterpret_cast<uintptr_t>(at<Obj>(chams_native::GetBundle)(reinterpret_cast<P>(request->value),nullptr)));
   request.reset();
   if(!bundle||!alive(bundle->value)){
    // Hot-reload fallback: an earlier copy in the same process may still hold AssetBundle "r0" loaded.
    auto btype=type("UnityEngine.AssetBundle, UnityEngine.AssetBundleModule");
    if(btype){
     auto arr=hold(reinterpret_cast<uintptr_t>(at<Obj>(chams_native::FindObjects)(reinterpret_cast<P>(btype->value),nullptr)));
     uint64_t count=0;
     if(arr&&mem.read_u64(arr->value+24,count)&&count<=512){
      for(uint64_t i=0;i<count;++i){
       uintptr_t b=0;if(!mem.read_ptr(arr->value+32+8*i,b)||!alive(b))continue;
       auto nobj=hold(reinterpret_cast<uintptr_t>(at<Obj>(chams_native::ObjectName)(reinterpret_cast<P>(b),nullptr)));
       int32_t len=0;uint16_t ch[2]{};
       if(nobj&&mem.read_bytes(nobj->value+16,&len,4)&&len==2&&mem.read_bytes(nobj->value+20,ch,4)&&ch[0]=='r'&&ch[1]=='0'){
        bundle=hold(b);LOGI("chams: reused already-loaded AssetBundle r0");break;
       }
      }
     }
    }
   }
   if(!bundle||!alive(bundle->value)){failed=true;LOGW("chams: original bundle could not be loaded");return false;}
  }
  const char* names[]={"assets/generated/m0.mat","assets/generated/m3.mat","assets/generated/m7.mat","assets/generated/m11.mat","assets/generated/m8.mat"};
  for(size_t i=0;i<assets.size();++i){
   if(assets[i])continue;
   if(!material_requests[i]){auto s=text(names[i]);if(!s)return false;material_requests[i]=hold(reinterpret_cast<uintptr_t>(at<P (*)(P,P,P,const void*)>(chams_native::LoadMaterial)(reinterpret_cast<P>(bundle->value),reinterpret_cast<P>(s->value),reinterpret_cast<P>(material_type->value),nullptr)));if(!material_requests[i]){failed=true;return false;}return false;}
   if(!done(material_requests[i]))return false;
   assets[i]=hold(reinterpret_cast<uintptr_t>(at<Obj>(chams_native::GetMaterial)(reinterpret_cast<P>(material_requests[i]->value),nullptr)));material_requests[i].reset();if(!assets[i]||!alive(assets[i]->value)){failed=true;LOGW("chams: original material missing (%s)",names[i]);return false;}
  }
  if(!bundle_logged){
   bundle_logged=true;
   if(bundle&&alive(bundle->value)){at<void (*)(P,bool,const void*)>(chams_native::UnloadBundle)(reinterpret_cast<P>(bundle->value),false,nullptr);bundle.reset();}
   LOGI("chams: original bundle ready (m0/m3/m7/m11/m8 loaded, bundle header unloaded)");
  }
  assets_ready=true;
  return true;
 }
 int property(const char* name){auto found=property_ids.find(name);if(found!=property_ids.end())return found->second;auto s=text(name);if(!s)return 0;int id=at<int (*)(P,const void*)>(chams_native::PropertyId)(reinterpret_cast<P>(s->value),nullptr);if(id)property_ids.emplace(name,id);return id;}
 void cancel(){if(command)at<Void>(chams_native::Clear)(reinterpret_cast<P>(command->value),nullptr);submitted.clear();glows.clear();}
 bool begin(uintptr_t camera){
  if(!alive(camera))return false;
  if(!command_type)command_type=type("UnityEngine.Rendering.CommandBuffer, UnityEngine.CoreModule");
  if(!command)command=create(command_type,chams_native::CommandNew);
  if(!command)return false;
  width=at<int (*)(P,const void*)>(chams_native::PixelWidth)(reinterpret_cast<P>(camera),nullptr);
  height=at<int (*)(P,const void*)>(chams_native::PixelHeight)(reinterpret_cast<P>(camera),nullptr);
  if(width<1||height<1||width>8192||height>8192)return false;
  if(camera==unity.main_camera_managed()){main_width=width;main_height=height;}
  cancel();if(materials.size()>=128)materials.clear();uintptr_t native=0;M4 view{},projection{},gpu{};
  if(!mem.read_ptr(camera+16,native))return false;
  using Matrix=void (*)(P,M4*,const void*);
  at<Matrix>(chams_native::CameraView)(reinterpret_cast<P>(native),&view,nullptr);
  at<Matrix>(chams_native::CameraProjection)(reinterpret_cast<P>(native),&projection,nullptr);
  at<void (*)(M4*,bool,M4*,const void*)>(chams_native::GpuProjection)(&projection,false,&gpu,nullptr);
  for(float v:view.v)if(!std::isfinite(v))return false;for(float v:gpu.v)if(!std::isfinite(v))return false;
  camera_view=view;camera_projection=gpu;
  // Column-major GPU projection * view, paired with the same matrices sent to DrawMesh.
  M4 vp{},inverse{};
  for(int col=0;col<4;++col)for(int row=0;row<4;++row){float v=0;for(int k=0;k<4;++k)v=std::fma(gpu.v[k*4+row],view.v[col*4+k],v);vp.v[col*4+row]=v;}
  at<void (*)(M4*,M4*,const void*)>(chams_native::Inverse)(&vp,&inverse,nullptr);
  for(float v:inverse.v)if(!std::isfinite(v))return false;
  std::copy(std::begin(vp.v),std::end(vp.v),skeleton_projection.clip.begin());
  std::copy(std::begin(inverse.v),std::end(inverse.v),skeleton_projection.inverse.begin());
  skeleton_projection.width=float(width);skeleton_projection.height=float(height);
  using Set=void (*)(P,M4,const void*);
  at<Set>(chams_native::SetView)(reinterpret_cast<P>(command->value),view,nullptr);
  at<Set>(chams_native::SetProjection)(reinterpret_cast<P>(command->value),gpu,nullptr);return true;
 }
 Owner material(const chams::MaterialPlan& plan,bool wire,uintptr_t source=0){
  std::string key(1,wire?'w':'s');for(const auto& p:plan){key+=p.name;key.push_back('\0');key.append(reinterpret_cast<const char*>(p.value.data()),16);key.push_back(char(p.kind));}
  if(source){if(!alive(source))return {};key.append(reinterpret_cast<const char*>(&source),sizeof source);const auto id=at<int (*)(P,const void*)>(chams_native::Instance)(reinterpret_cast<P>(source),nullptr);key.append(reinterpret_cast<const char*>(&id),sizeof id);}
  Owner root;
  if(auto found=materials.find(key);found!=materials.end()){
   if(found->second&&alive(found->second->value)){if(!source)return found->second;root=found->second;}
   else materials.erase(found);
  }
  if(!root){
   if(materials.size()>=1024)materials.clear();
   if(!assets[wire?1:0]||!alive(assets[wire?1:0]->value))return {};
   root=hold(reinterpret_cast<uintptr_t>(at<Obj>(chams_native::Clone)(reinterpret_cast<P>(assets[wire?1:0]->value),nullptr)),true);
  }
  if(!root||!alive(root->value))return {};
  if(source)at<void (*)(P,P,const void*)>(chams_native::CopyProperties)(reinterpret_cast<P>(root->value),reinterpret_cast<P>(source),nullptr);
  for(const auto& p:plan){
   if(p.kind==chams::PropertyKind::Queue){at<void (*)(P,int,const void*)>(chams_native::SetQueue)(reinterpret_cast<P>(root->value),int(p.value[0]),nullptr);continue;}
   int id=property(p.name);if(!id)return {};
   if(p.kind==chams::PropertyKind::Scalar)at<void (*)(P,int,float,const void*)>(chams_native::SetFloat)(reinterpret_cast<P>(root->value),id,p.value[0],nullptr);
   else {V4 v{p.value[0],p.value[1],p.value[2],p.value[3]};at<void (*)(P,int,V4,const void*)>(chams_native::SetVector)(reinterpret_cast<P>(root->value),id,v,nullptr);}
  }
  materials.emplace(std::move(key),root);return root;
 }
 bool renderer(const ChamsItem& item,const chams::MaterialPlan& plan,bool wire){
  if(!command||!alive(item.renderer)||!at<Alive>(chams_native::Enabled)(reinterpret_cast<P>(item.renderer),nullptr))return false;
  auto array=hold(reinterpret_cast<uintptr_t>(at<Obj>(chams_native::Materials)(reinterpret_cast<P>(item.renderer),nullptr)));uint64_t count=0;
  if(!array||!mem.read_u64(array->value+24,count)||!count||count>32)return false;
  bool outline=false;
  for(const auto& p:plan)if(!std::strcmp(p.name,"_RBSurfaceStyle")&&std::fabs(p.value[0]-4.f)<.1f){outline=true;break;}
  const P cmd=reinterpret_cast<P>(command->value);
  if(wire){
   auto mat=material(plan,true);if(!mat)return false;
   for(const auto& p:plan)if(std::strcmp(p.name,"_Color")==0){int id=property("_RBColor");V4 v{p.value[0],p.value[1],p.value[2],p.value[3]};at<void (*)(P,int,V4,const void*)>(chams_native::GlobalVector)(cmd,id,v,nullptr);}
   for(uint64_t i=0;i<count;++i)at<void (*)(P,P,P,int,int,const void*)>(chams_native::DrawRenderer)(cmd,reinterpret_cast<P>(item.renderer),reinterpret_cast<P>(mat->value),int(i),0,nullptr);
   submitted.push_back(std::move(mat));return true;
  }
  chams::MaterialPlan effective=plan;
  if(outline&&assets[4]){
   // Exact Nuar sub_25ABD0C: write stencil=128 on interior via m8 (SolidMask) pass 2,
   // then draw extruded outline pass 1 with StencilComp=6 (NotEqual).
   for(uint64_t i=0;i<count;++i)at<void (*)(P,P,P,int,int,const void*)>(chams_native::DrawRenderer)(cmd,reinterpret_cast<P>(item.renderer),reinterpret_cast<P>(assets[4]->value),int(i),2,nullptr);
   for(auto& p:effective){
    if(!std::strcmp(p.name,"_RBStencilRef"))p.value[0]=128.f;
    else if(!std::strcmp(p.name,"_RBStencilReadMask"))p.value[0]=128.f;
    else if(!std::strcmp(p.name,"_RBStencilComp"))p.value[0]=6.f;
   }
  }
  const int shader_pass=outline?1:0;
  for(uint64_t i=0;i<count;++i){
   uintptr_t source=0;
   mem.read_ptr(array->value+32+8*i,source);
   if(source&&!alive(source))source=0;
   auto mat=material(effective,false,source);
   if(!mat&&source)mat=material(effective,false,0);
   if(!mat)return false;
   at<void (*)(P,P,P,int,int,const void*)>(chams_native::DrawRenderer)(cmd,reinterpret_cast<P>(item.renderer),reinterpret_cast<P>(mat->value),int(i),shader_pass,nullptr);
   submitted.push_back(std::move(mat));
  }
  const bool is_arms_item=item.group>=3&&item.group<=5;
  if(is_arms_item?!draw_arms_logged:!draw_main_logged){
   if(is_arms_item)draw_arms_logged=true; else draw_main_logged=true;
   LOGI("chams: first DrawRenderer ok (%s) group=%u pass=%d submeshes=%llu",is_arms_item?"ArmsCamera":"MainCamera",unsigned(item.group),shader_pass,(unsigned long long)count);
  }
  return true;
 }
 bool capture(const ChamsItem& item,ChamsMesh& output){
  std::string name;if(!mem.class_name(item.renderer,name)||name!="SkinnedMeshRenderer")return false;
  if(!mesh_type)mesh_type=type("UnityEngine.Mesh, UnityEngine.CoreModule");auto mesh=create(mesh_type,chams_native::MeshNew);if(!mesh||!alive(mesh->value))return false;
  at<void (*)(P,P,const void*)>(chams_native::Bake)(reinterpret_cast<P>(item.renderer),reinterpret_cast<P>(mesh->value),nullptr);
  auto transform=hold(reinterpret_cast<uintptr_t>(at<Obj>(chams_native::Transform)(reinterpret_cast<P>(item.renderer),nullptr)));uintptr_t native=0;
  if(!transform||!mem.read_ptr(transform->value+16,native))return false;M4 matrix{};
  at<void (*)(P,M4*,const void*)>(chams_native::Matrix)(reinterpret_cast<P>(native),&matrix,nullptr);
  ChamsMesh result;result.mesh=mesh->value;std::copy(std::begin(matrix.v),std::end(matrix.v),result.matrix.begin());result.owner=mesh;
  net::NetObject object;uintptr_t bindings=0,animator=0;
  if(mem.net_object(item.pawn,object)){const auto display=object.find("uca");
   if(display&&mem.read_ptr(display->obj+48,bindings)&&mem.read_ptr(bindings+48,animator)&&alive(animator)){
    auto pose=std::make_shared<ChamsPose>();
    for(int bone=0;bone<19;++bone){auto transform=hold(reinterpret_cast<uintptr_t>(at<P (*)(P,int,const void*)>(chams_native::Bone)(reinterpret_cast<P>(animator),bone,nullptr)));
     if(transform&&unity.transform_position(transform->value,pose->bones[bone]))pose->mask|=1u<<bone;
    }
    if(pose->mask)result.pose=std::move(pose);
   }
  }
  output=std::move(result);return true;
 }
 Owner value_array(Owner& element,const char* name,const void* bytes,size_t count,size_t stride){
  if(count>4096||!stride||count>SIZE_MAX/stride)return {};
  if(!element)element=type(name);if(!element)return {};
  auto array=hold(reinterpret_cast<uintptr_t>(at<P (*)(P,int,const void*)>(chams_native::ArrayCreate)(reinterpret_cast<P>(element->value),int(count),nullptr)));
  uint64_t length=0;if(!array||!mem.read_u64(array->value+24,length)||length!=count)return {};
  // Fresh arrays of blittable value types have no managed references/write barriers.
  if(count&&!make_unity_anti_aim_api(base).write(array->value+32,bytes,count*stride))return {};return array;
 }
 bool draw_skeleton(const ChamsMesh& snapshot,const chams::MaterialPlan& plan,bool mask=false){
  if(!command||!snapshot.pose||!assets[3])return false;
  auto& pose=*snapshot.pose;std::array<float,4> color{1,1,1,1};float stroke=2,depth=4;
  for(const auto& p:plan){if(!std::strcmp(p.name,"_Color"))color=p.value;else if(!std::strcmp(p.name,"_RBOutlineWidth"))stroke=p.value[0];else if(!std::strcmp(p.name,"_ZTest"))depth=p.value[0];}
  chams::SkeletonGeometry geometry;
  if(!chams::skeleton_geometry(skeleton_projection,pose.bones,pose.mask,color,stroke,1,geometry))return true;
  if(!pose.owner){auto mesh=create(mesh_type,chams_native::MeshNew);if(!mesh||!alive(mesh->value))return false;pose.mesh=mesh->value;pose.owner=std::move(mesh);}
  if(!alive(pose.mesh))return false;
  auto vertices=value_array(vector_type,"UnityEngine.Vector3, UnityEngine.CoreModule",geometry.positions.data(),geometry.positions.size(),sizeof(esp::Vec3));
  auto colors=value_array(color_type,"UnityEngine.Color, UnityEngine.CoreModule",geometry.colors.data(),geometry.colors.size(),16);
  std::vector<int> all(geometry.indices.begin(),geometry.indices.end()),front(geometry.foreground.begin(),geometry.foreground.end());
  auto indices=value_array(int_type,"System.Int32, mscorlib",all.data(),all.size(),4);
  auto foreground=value_array(int_type,"System.Int32, mscorlib",front.data(),front.size(),4);
  if(!vertices||!colors||!indices||!foreground)return false;
  const P mesh=reinterpret_cast<P>(pose.mesh),cmd=reinterpret_cast<P>(command->value);
  at<Void>(chams_native::MeshClear)(mesh,nullptr);
  at<void (*)(P,P,const void*)>(chams_native::Vertices)(mesh,reinterpret_cast<P>(vertices->value),nullptr);
  at<void (*)(P,P,const void*)>(chams_native::Colors)(mesh,reinterpret_cast<P>(colors->value),nullptr);
  at<void (*)(P,int,const void*)>(chams_native::SetSubMeshes)(mesh,2,nullptr);
  using Tri=void (*)(P,P,int,bool,const void*);
  at<Tri>(chams_native::Triangles)(mesh,reinterpret_cast<P>(indices->value),0,false,nullptr);
  at<Tri>(chams_native::Triangles)(mesh,reinterpret_cast<P>(foreground->value),1,false,nullptr);
  at<Void>(chams_native::Bounds)(mesh,nullptr);at<void (*)(P,bool,const void*)>(chams_native::Upload)(mesh,false,nullptr);
  auto mat=hold(reinterpret_cast<uintptr_t>(at<Obj>(chams_native::Clone)(reinterpret_cast<P>(assets[3]->value),nullptr)),true);if(!mat||!alive(mat->value))return false;
  at<void (*)(P,int,float,const void*)>(chams_native::SetFloat)(reinterpret_cast<P>(mat->value),property("_RBSmokeEnabled"),0,nullptr);
  const bool through=depth==8&&!mask;const int temporary=property("_EspFullSkeleton");
  if(through){
   at<void (*)(P,int,int,int,int,int,int,int,const void*)>(chams_native::Temporary)(cmd,temporary,width,height,0,1,0,1,nullptr);
   at<void (*)(P,Target,int,int,int,const void*)>(chams_native::TargetSingle)(cmd,target(temporary),0,-1,-1,nullptr);
   at<void (*)(P,bool,bool,V4,const void*)>(chams_native::ClearTarget)(cmd,false,true,{0,0,0,0},nullptr);
  }
  M4 identity{};identity.v[0]=identity.v[5]=identity.v[10]=identity.v[15]=1;
  at<void (*)(P,P,M4,P,int,int,const void*)>(chams_native::DrawMesh)(cmd,mesh,identity,reinterpret_cast<P>(mat->value),0,0,nullptr);
  if(through){
   at<void (*)(P,int,Target,const void*)>(chams_native::GlobalTexture)(cmd,property("_RBSkeletonSource"),target(temporary),nullptr);
   at<void (*)(P,int,V4,const void*)>(chams_native::GlobalVector)(cmd,property("_RBSkeletonBlur"),{1,1,1.f/width,1.f/height},nullptr);
   for(int i=0;i<8;++i){const auto name="_RBSkeletonKernel"+std::to_string(i);at<void (*)(P,int,V4,const void*)>(chams_native::GlobalVector)(cmd,property(name.c_str()),{0,0,0,0},nullptr);}
   at<void (*)(P,Target,Target,P,int,const void*)>(chams_native::Blit)(cmd,target(temporary),target(2,true),reinterpret_cast<P>(mat->value),3,nullptr);
   at<void (*)(P,int,const void*)>(chams_native::ReleaseTemporary)(cmd,temporary,nullptr);
   at<void (*)(P,Target,Target,const void*)>(chams_native::Target)(cmd,target(2,true),target(2,true),nullptr);
   at<void (*)(P,M4,const void*)>(chams_native::SetView)(cmd,camera_view,nullptr);at<void (*)(P,M4,const void*)>(chams_native::SetProjection)(cmd,camera_projection,nullptr);
  }
  submitted.push_back(std::move(mat));submitted.push_back(std::static_pointer_cast<Root>(pose.owner));return true;
 }
 bool draw_mesh(const ChamsMesh& snapshot,const chams::MaterialPlan& plan,bool wire){
  if(snapshot.skeleton)return draw_skeleton(snapshot,plan);
  bool outline=false;
  for(const auto& p:plan)if(!std::strcmp(p.name,"_RBSurfaceStyle")&&std::fabs(p.value[0]-4.f)<.1f){outline=true;break;}
  auto mat=material(plan,wire);if(!command||!mat||!snapshot.owner||!alive(snapshot.mesh))return false;
  int count=at<int (*)(P,const void*)>(chams_native::SubMeshes)(reinterpret_cast<P>(snapshot.mesh),nullptr);if(count<=0||count>32)return false;
  if(wire)for(const auto& p:plan)if(!std::strcmp(p.name,"_Color"))at<void (*)(P,int,V4,const void*)>(chams_native::GlobalVector)(reinterpret_cast<P>(command->value),property("_RBColor"),{p.value[0],p.value[1],p.value[2],p.value[3]},nullptr);
  M4 matrix{};std::copy(snapshot.matrix.begin(),snapshot.matrix.end(),std::begin(matrix.v));
  const int shader_pass=(!wire&&outline)?1:0;
  for(int i=0;i<count;++i)at<void (*)(P,P,M4,P,int,int,const void*)>(chams_native::DrawMesh)(reinterpret_cast<P>(command->value),reinterpret_cast<P>(snapshot.mesh),matrix,reinterpret_cast<P>(mat->value),i,shader_pass,nullptr);
  submitted.push_back(std::move(mat));return true;
 }
 void restore_materials(){
  if(thread!=std::this_thread::get_id())return;
  std::vector<Replacement> pending;
  for(auto it=replacements.rbegin();it!=replacements.rend();++it){
   auto& change=*it;
   // Restoring our exact material pointers is independent of pawn lifetime. A
   // respawn must not leave the old renderer referring to a destroyed clone.
   if(!alive(change.item.renderer)
      ||uint32_t(at<int (*)(P,const void*)>(chams_native::Instance)(reinterpret_cast<P>(change.item.renderer),nullptr))!=uint32_t(change.item.renderer_id))continue;
   auto array=hold(reinterpret_cast<uintptr_t>(at<Obj>(chams_native::Materials)(reinterpret_cast<P>(change.item.renderer),nullptr)));uint64_t count=0;
   if(!array||!mem.read_u64(array->value+24,count)||count>32){pending.push_back(std::move(change));continue;}
   // Preserve unrelated game changes while removing every still-owned slot,
   // including a reordered/resized material array.
   std::map<uintptr_t,uintptr_t> originals;
   for(size_t i=0;i<change.expected.size();++i){uint64_t value=0;if(mem.read_u64(change.source->value+32+8*i,value))originals.emplace(change.expected[i],value);}
   Owner restored;
   for(uint64_t j=0;j<count;++j){uint64_t value=0;if(!mem.read_u64(array->value+32+8*j,value))continue;
    const auto source=originals.find(value);if(source==originals.end())continue;
    if(!restored)restored=hold(make_unity_anti_aim_api(base).clone(array->value));if(!restored)break;
    at<void (*)(P,P,int,const void*)>(chams_native::ArraySet)(reinterpret_cast<P>(restored->value),reinterpret_cast<P>(source->second),int(j),nullptr);
   }
   if(restored)at<void (*)(P,P,const void*)>(chams_native::SetMaterials)(reinterpret_cast<P>(change.item.renderer),reinterpret_cast<P>(restored->value),nullptr);
   auto check=hold(reinterpret_cast<uintptr_t>(at<Obj>(chams_native::Materials)(reinterpret_cast<P>(change.item.renderer),nullptr)));uint64_t checked=0;bool clean=check&&mem.read_u64(check->value+24,checked)&&checked<=32;
   if(clean)for(uint64_t j=0;j<checked;++j){uint64_t value=0;if(!mem.read_u64(check->value+32+8*j,value)||originals.count(value)){clean=false;break;}}
   // Keep Unity roots while any owned clone may still be assigned; retry later.
   if(!clean)pending.push_back(std::move(change));
  }
  replacements=std::move(pending);
 }
 bool replace_materials(const ChamsFrame& f,const ChamsConfig& config){
  restore_materials();
  if(!replacements.empty())return false;
  for(const auto& item:f.items){
   if(item.group>=6)continue;const auto& g=config.groups[item.group];
   if(!g.enabled||!g.replacement||g.style==4||g.style==6||!current(f,item))continue;
   if(item.group<2&&((config.show==1&&!item.visible)||(config.show==2&&(!item.heard_known||!item.heard_at_ms||f.now_ms<item.heard_at_ms||f.now_ms-item.heard_at_ms>=2000))))continue;
   chams::MaterialPlan plan;if(!chams::material_plan(g.style,g.appearance,g.visible,true,4,false,-1,plan))continue;
   Replacement change;change.item=item;change.renderer=hold(item.renderer);if(!change.renderer)continue;
   change.source=hold(reinterpret_cast<uintptr_t>(at<Obj>(chams_native::Materials)(reinterpret_cast<P>(item.renderer),nullptr)));uint64_t count=0;
   if(!change.source||!mem.read_u64(change.source->value+24,count)||!count||count>32)continue;
   auto clone=make_unity_anti_aim_api(base).clone;
   change.array=hold(clone(change.source->value));if(!change.array)continue;
   bool slot_ok=true;
   for(uint64_t i=0;i<count;++i){uintptr_t source=0;if(!mem.read_ptr(change.source->value+32+8*i,source)){slot_ok=false;break;}
    auto mat=material(plan,g.style==6,source);if(!mat){slot_ok=false;break;}
    at<void (*)(P,P,int,const void*)>(chams_native::ArraySet)(reinterpret_cast<P>(change.array->value),reinterpret_cast<P>(mat->value),int(i),nullptr);
    change.expected.push_back(mat->value);change.materials.push_back(std::move(mat));
   }
   if(!slot_ok||change.materials.empty())continue;
   replacements.push_back(std::move(change));const auto& saved=replacements.back();
   if(!current(f,item)){replacements.pop_back();continue;}
   at<void (*)(P,P,const void*)>(chams_native::SetMaterials)(reinterpret_cast<P>(item.renderer),reinterpret_cast<P>(saved.array->value),nullptr);
  }
  if(!replacements.empty()&&!replace_logged){replace_logged=true;LOGI("chams: replace_materials applied to %zu renderers on cam=0x%llx",replacements.size(),(unsigned long long)f.camera);}
  return true;
 }
 bool queue_glow(const ChamsItem& item,const ChamsMesh& mesh,const chams::MaterialPlan& plan,float radius,float intensity){
  if(!std::isfinite(radius)||!std::isfinite(intensity)||radius<1||radius>32||intensity<0||intensity>1||glows.size()>=384)return false;
  Owner owner;if(item.renderer){owner=hold(item.renderer);if(!owner)return false;}
  glows.push_back({item,mesh,plan,std::move(owner),radius,intensity});return true;
 }
 Target target(int value,bool builtin=false){Target out;at<void (*)(Target*,int,const void*)>(builtin?chams_native::TargetBuiltin:chams_native::TargetName)(&out,value,nullptr);return out;}
 bool flush_glow(){
  if(glows.empty())return true;if(!command||!assets[2]||!width||!height)return false;
  auto glow=hold(reinterpret_cast<uintptr_t>(at<Obj>(chams_native::Clone)(reinterpret_cast<P>(assets[2]->value),nullptr)),true);
  if(!glow||!alive(glow->value))return false;
  at<void (*)(P,int,float,const void*)>(chams_native::SetFloat)(reinterpret_cast<P>(glow->value),property("_RBSmokeEnabled"),0,nullptr);
  const int mask=property("_EspFullGlowMask"),horizontal=property("_EspFullGlowH"),vertical=property("_EspFullGlowV");
  if(!mask||!horizontal||!vertical)return false;
  const P cmd=reinterpret_cast<P>(command->value);const auto camera=target(2,true);
  using Tex=void (*)(P,int,Target,const void*);using Vec=void (*)(P,int,V4,const void*);
  using Blit=void (*)(P,Target,Target,P,int,const void*);
  auto texture=[&](const char* name,Target t){at<Tex>(chams_native::GlobalTexture)(cmd,property(name),t,nullptr);};
  auto vector=[&](const char* name,V4 v){at<Vec>(chams_native::GlobalVector)(cmd,property(name),v,nullptr);};
  using Temp=void (*)(P,int,int,int,int,int,int,int,const void*);
  for(int id:{mask,horizontal,vertical})at<Temp>(chams_native::Temporary)(cmd,id,width,height,0,1,0,1,nullptr);
  std::map<std::pair<float,float>,std::vector<const Glow*>> groups;
  for(const auto& g:glows)groups[{g.radius,g.intensity}].push_back(&g);
  for(const auto& [settings,requests]:groups){
   at<void (*)(P,Target,Target,const void*)>(chams_native::Target)(cmd,target(mask),camera,nullptr);
   at<void (*)(P,bool,bool,V4,const void*)>(chams_native::ClearTarget)(cmd,false,true,{0,0,0,0},nullptr);
   for(const auto* request:requests){
    auto plan=request->plan;plan.push_back({chams::PropertyKind::Scalar,"_RBMaskOutput",{1,0,0,0}});
    if(request->mesh.skeleton){
     float depth=4;for(const auto& p:plan)if(!std::strcmp(p.name,"_ZTest"))depth=p.value[0];
     if(depth==8)at<void (*)(P,Target,int,int,int,const void*)>(chams_native::TargetSingle)(cmd,target(mask),0,-1,-1,nullptr);
     else at<void (*)(P,Target,Target,const void*)>(chams_native::Target)(cmd,target(mask),camera,nullptr);
     if(!draw_skeleton(request->mesh,plan,true))return false;
     at<void (*)(P,Target,Target,const void*)>(chams_native::Target)(cmd,target(mask),camera,nullptr);
    }
    else if(request->mesh.mesh){if(!draw_mesh(request->mesh,plan,false))return false;}
    else if(!renderer(request->item,plan,false))return false;
   }
   const auto kernel=chams::glow_kernel(settings.first);
   vector("_RBGlowParams",{kernel.center,settings.second,1.f/width,1.f/height});
   // This post-render adapter does not compose optional smoke-black/white textures.
   vector("_p4v8n2",{0,0,1,1});
   for(size_t i=0;i<kernel.pairs.size();++i){const auto& k=kernel.pairs[i];std::string name="_RBGlowKernel"+std::to_string(i);vector(name.c_str(),{k[0],k[1],k[2],k[3]});}
   texture("_RBGlowSource",target(mask));
   at<Blit>(chams_native::Blit)(cmd,target(mask),target(horizontal),reinterpret_cast<P>(glow->value),2,nullptr);
   texture("_RBGlowSource",target(horizontal));
   at<Blit>(chams_native::Blit)(cmd,target(horizontal),target(vertical),reinterpret_cast<P>(glow->value),3,nullptr);
   texture("_RBGlowSource",target(vertical));texture("_RBGlowMask",target(mask));
   at<Blit>(chams_native::Blit)(cmd,target(vertical),camera,reinterpret_cast<P>(glow->value),4,nullptr);
  }
  for(int id:{mask,horizontal,vertical})at<void (*)(P,int,const void*)>(chams_native::ReleaseTemporary)(cmd,id,nullptr);
  at<void (*)(P,Target,Target,const void*)>(chams_native::Target)(cmd,camera,camera,nullptr);
  at<void (*)(P,M4,const void*)>(chams_native::SetView)(cmd,camera_view,nullptr);
  at<void (*)(P,M4,const void*)>(chams_native::SetProjection)(cmd,camera_projection,nullptr);
  submitted.push_back(std::move(glow));return true;
 }
 uintptr_t resolve_arms_camera_locked(){
  const uintptr_t main_cam=unity.main_camera_managed();
  const uint64_t now=now_ms();
  if(arms_yio){
   for(const auto& b:cam_binds){
    if(b.yio==arms_yio&&b.camera&&b.camera!=main_cam&&now>=b.stamp&&now-b.stamp<=2000&&alive(b.camera))return b.camera;
   }
  }
  if(arms_camera&&arms_camera!=main_cam&&alive(arms_camera))return arms_camera;
  return 0;
 }
 bool current(const ChamsFrame& f,const ChamsItem& item){
  std::lock_guard lock(mutex);uintptr_t p=0,w=0;uint64_t id=0;net::NetObject object;
  const uintptr_t main_cam=unity.main_camera_managed();
  const uintptr_t arms_cam=resolve_arms_camera_locked();
  const bool cam_ok=f.camera&&(f.camera==main_cam||f.camera==arms_cam);
  if(thread!=std::this_thread::get_id()||!cam_ok||!valid||f.epoch!=epoch||now_ms()<stamp||now_ms()-stamp>250
    ||!mem.read_ptr(apr+24,p)||p!=pawn||!mem.read_ptr(apr+32,w)||w!=world||!mem.read_u64(pawn+16,id)||id!=full_id
    ||!mem.net_object(item.pawn,object)||!mem.read_u64(item.pawn+16,id)||id!=item.full_id||!alive(item.renderer))return false;
  return uint32_t(at<int (*)(P,const void*)>(chams_native::Instance)(reinterpret_cast<P>(item.renderer),nullptr))==uint32_t(item.renderer_id);
 }
};
ChamsUnity::ChamsUnity(uintptr_t base,UnityApi& api,std::string path):state_(std::make_shared<State>(base,api,std::move(path))){}
ChamsUnity::~ChamsUnity()=default;
ChamsApi ChamsUnity::api(){auto s=state_;ChamsApi a;
 a.replacements=[s](const auto& frame,const auto& config){return s->replace_materials(frame,config);};
 a.restore_replacements=[s]{s->restore_materials();};
 a.ready=[s]{return s->ready();};a.begin=[s](uintptr_t c){return s->begin(c);};a.cancel=[s]{s->cancel();};
 a.current=[s](const auto& f,const auto& i){return s->current(f,i);};
 a.renderer=[s](const auto& i,const auto& p,bool w){return s->renderer(i,p,w);};
 a.capture=[s](const auto& i,auto& out){return s->capture(i,out);};a.mesh=[s](const auto& m,const auto& p,bool w){return s->draw_mesh(m,p,w);};
 a.glow=[s](const auto& item,const auto& plan,float radius,float intensity){return s->queue_glow(item,{},plan,radius,intensity);};
 a.glow_mesh=[s](const auto& mesh,const auto& plan,float radius,float intensity){return s->queue_glow({},mesh,plan,radius,intensity);};
 a.execute=[s]{if(!s->command||!s->flush_glow())return false;s->at<Void>(chams_native::Execute)(reinterpret_cast<P>(s->command->value),nullptr);s->submitted.clear();s->glows.clear();return true;};return a;
}
void ChamsUnity::on_local(uintptr_t apr,const PlayerReader& reader){auto s=state_;std::lock_guard lock(s->mutex);uintptr_t pawn=0,world=0;uint64_t id=0;
 const bool valid=s->mem.read_ptr(apr+24,pawn)&&s->mem.read_ptr(apr+32,world)&&world==reader.world()&&s->mem.read_u64(pawn+16,id)&&id;
 if(apr!=s->apr||pawn!=s->pawn||world!=s->world||id!=s->full_id||!valid){
  ++s->epoch;if(!s->epoch)++s->epoch;s->heard.clear();
  if(world!=s->world||!valid){
   s->arms_camera=0;s->main_width=0;s->main_height=0;s->seen_cameras.clear();
   s->materials.clear();s->replacements.clear();s->submitted.clear();s->glows.clear();
   s->arms_cam_logged=false;s->draw_main_logged=false;s->draw_arms_logged=false;
  }
 }
 s->apr=apr;s->pawn=pawn;s->world=world;s->full_id=id;s->valid=valid;s->stamp=now_ms();s->thread=std::this_thread::get_id();s->players=reader.players();s->team=reader.local_team();
 for(auto it=s->heard.begin();it!=s->heard.end();)if(std::none_of(s->players.begin(),s->players.end(),[&](const auto& p){return p.pawn==it->first&&p.id==uint8_t(it->second.id>>32)&&p.instance==uint16_t(it->second.id>>48);}))it=s->heard.erase(it);else ++it;
}
void ChamsUnity::observe_camera(uintptr_t yio,uintptr_t camera){
 if(!yio||!camera)return;
 auto s=state_;std::lock_guard lock(s->mutex);
 const uint64_t now=now_ms();
 size_t slot=0;uint64_t oldest=UINT64_MAX;
 for(size_t i=0;i<s->cam_binds.size();++i){
  if(s->cam_binds[i].yio==yio){slot=i;break;}
  if(s->cam_binds[i].stamp<oldest){oldest=s->cam_binds[i].stamp;slot=i;}
 }
 s->cam_binds[slot]={yio,camera,now};
 if(yio==s->arms_yio&&camera!=s->unity.main_camera_managed()){
  s->arms_camera=camera;
  if(!s->arms_cam_logged){s->arms_cam_logged=true;LOGI("chams: arms camera bound via spr/yio=0x%llx cam=0x%llx",(unsigned long long)yio,(unsigned long long)camera);}
 }
}
void ChamsUnity::observe_animation(uintptr_t lqg){
 if(!lqg)return;
 auto s=state_;
 uintptr_t anim=0;
 if(!s->mem.read_ptr(lqg+build::kLqg_AnimationData,anim))return;
 uint64_t yio=0;uint8_t fp=0;
 if(!s->mem.read_u64(anim+144,yio)||!s->mem.read_u8(anim+164,fp))return;
 std::lock_guard lock(s->mutex);
 s->arms_yio=static_cast<uintptr_t>(yio);
 s->first_person=(fp&1)!=0;
}
bool ChamsUnity::handles_camera(uintptr_t camera){
 if(!camera)return false;
 auto s=state_;std::lock_guard lock(s->mutex);
 if(s->failed||!s->valid||s->thread!=std::this_thread::get_id()||now_ms()<s->stamp||now_ms()-s->stamp>250)return false;
 const uintptr_t main_cam=s->unity.main_camera_managed();
 if(!main_cam)return false;
 if(s->seen_cameras.size()<8&&std::find(s->seen_cameras.begin(),s->seen_cameras.end(),camera)==s->seen_cameras.end()){
  s->seen_cameras.push_back(camera);
  std::string cname="?";
  if(s->alive(camera)){
   auto nobj=s->hold(reinterpret_cast<uintptr_t>(s->at<Obj>(chams_native::ObjectName)(reinterpret_cast<P>(camera),nullptr)));
   int32_t len=0;
   if(nobj&&s->mem.read_bytes(nobj->value+16,&len,4)&&len>0&&len<=64){
    std::vector<uint16_t> buf(static_cast<size_t>(len));
    if(s->mem.read_bytes(nobj->value+20,buf.data(),size_t(len)*2)){cname.clear();for(uint16_t c:buf)cname.push_back(c<128?char(c):'?');}
   }
  }
  const int cw=s->alive(camera)?s->at<int (*)(P,const void*)>(chams_native::PixelWidth)(reinterpret_cast<P>(camera),nullptr):0;
  const int ch=s->alive(camera)?s->at<int (*)(P,const void*)>(chams_native::PixelHeight)(reinterpret_cast<P>(camera),nullptr):0;
  LOGI("chams: camera seen=0x%llx name='%s' %dx%d main=%d",(unsigned long long)camera,cname.c_str(),cw,ch,camera==main_cam?1:0);
  if(camera!=main_cam&&cname=="ArmsCamera"){s->arms_camera=camera;s->arms_cam_logged=true;}
 }
 if(camera==main_cam)return true;
 const uintptr_t known=s->resolve_arms_camera_locked();
 if(known)return camera==known;
 // Fallback when ntp.ordq does not fire for ArmsCamera: match the full-screen 3D perspective camera (proj[15] == 0).
 if(!s->alive(camera))return false;
 const int w=s->at<int (*)(P,const void*)>(chams_native::PixelWidth)(reinterpret_cast<P>(camera),nullptr);
 const int h=s->at<int (*)(P,const void*)>(chams_native::PixelHeight)(reinterpret_cast<P>(camera),nullptr);
 const int mw=s->main_width?s->main_width:s->at<int (*)(P,const void*)>(chams_native::PixelWidth)(reinterpret_cast<P>(main_cam),nullptr);
 const int mh=s->main_height?s->main_height:s->at<int (*)(P,const void*)>(chams_native::PixelHeight)(reinterpret_cast<P>(main_cam),nullptr);
 if(w<1||h<1||w!=mw||h!=mh)return false;
 uintptr_t native=0;M4 proj{};
 if(!s->mem.read_ptr(camera+16,native))return false;
 s->at<void (*)(P,M4*,const void*)>(chams_native::CameraProjection)(reinterpret_cast<P>(native),&proj,nullptr);
 if(!std::isfinite(proj.v[15])||std::fabs(proj.v[15])>=0.5f)return false;
 s->arms_camera=camera;
 if(!s->arms_cam_logged){s->arms_cam_logged=true;LOGI("chams: arms camera detected (perspective %dx%d) cam=0x%llx main=0x%llx",w,h,(unsigned long long)camera,(unsigned long long)main_cam);}
 return true;
}
bool ChamsUnity::frame(uintptr_t camera,ChamsFrame& output){auto s=state_;std::lock_guard lock(s->mutex);
 const uintptr_t main_cam=s->unity.main_camera_managed();
 const uintptr_t arms_cam=s->resolve_arms_camera_locked();
 const bool is_main=camera&&camera==main_cam;
 const bool is_arms=camera&&camera!=main_cam&&camera==arms_cam;
 if(s->failed||!s->valid||s->thread!=std::this_thread::get_id()||(!is_main&&!is_arms)||now_ms()<s->stamp||now_ms()-s->stamp>250)return false;
 ChamsFrame frame;frame.camera=camera;frame.epoch=s->epoch;frame.now_ms=now_ms();
 uintptr_t eye_transform=0;esp::Vec3 eye{};if(!s->mem.read_ptr(s->apr+72,eye_transform)||!s->unity.transform_position(eye_transform,eye))return false;
 for(const auto& p:s->players){net::NetObject object;uint64_t id=0;uint16_t health=0;uintptr_t bindings=0;
  if(!s->mem.net_object(p.pawn,object)||!s->mem.read_u64(p.pawn+16,id)||object.id.owner!=p.id||object.id.instance!=p.instance)continue;
  const auto display=object.find("uca"),vitals=object.find("efo");std::string name;
  if(!display||!vitals||!s->mem.read_u16(vitals->obj+16,health)||!health||health>10000||!s->mem.read_ptr(display->obj+48,bindings)||!s->mem.class_name(bindings,name)||name!="CharacterBindings")continue;
  const bool local=p.pawn==s->pawn&&id==s->full_id;
  if(is_arms&&!local)continue;
  if(!local&&(!p.has_actor||!p.team||!s->team))continue;
  bool visible=local;esp::Vec3 point{};if(!local&&s->unity.transform_position(p.head_tf,point)){BlockedFn blocked=[&](const auto& a,const auto& b){return s->unity.linecast_blocked(a,b);};visible=point_visible(eye,point,blocked);}
  for(int part=0;part<3;++part){
   // Main camera renders enemies, allies, and local body (part 0); Arms camera renders local hands (part 1) & gloves (part 2).
   if(local){if(is_main&&part!=0)continue;if(is_arms&&part==0)continue;}
   uintptr_t renderer=0;
   if(!s->mem.read_ptr(bindings+56+8*part,renderer)||!s->alive(renderer)||!s->at<Alive>(chams_native::Enabled)(reinterpret_cast<P>(renderer),nullptr))continue;
   uint32_t rid=uint32_t(s->at<int (*)(P,const void*)>(chams_native::Instance)(reinterpret_cast<P>(renderer),nullptr));if(!rid)continue;
   uint64_t heard_at=0;
   if(const auto found=s->heard.find(p.pawn);found!=s->heard.end()&&found->second.id==id&&found->second.epoch==s->epoch)heard_at=std::max(found->second.stamp[0],found->second.stamp[1]);
   frame.items.push_back({renderer,p.pawn,id,rid,uint8_t(local?2+part:(p.team==s->team?1:0)),visible,s->sound_ready,heard_at,part==0});
  }
  if(local&&is_arms){
   // CharacterBindings.Tool is a GameObject rendered by the Arms/Viewmodel camera. Include every live renderer in its hierarchy.
   uintptr_t tool=0;
   if(s->mem.read_ptr(bindings+40,tool)&&s->alive(tool)){
    if(!s->renderer_type)s->renderer_type=s->type("UnityEngine.Renderer, UnityEngine.CoreModule");
    if(s->renderer_type){
     auto array=s->hold(reinterpret_cast<uintptr_t>(s->at<P (*)(P,P,bool,bool,bool,bool,P,const void*)>(chams_native::Components)(reinterpret_cast<P>(tool),reinterpret_cast<P>(s->renderer_type->value),true,true,false,false,nullptr,nullptr)));
     uint64_t count=0;
     if(array&&s->mem.read_u64(array->value+24,count)&&count<=64)for(uint64_t j=0;j<count;++j){uintptr_t renderer=0;
      if(!s->mem.read_ptr(array->value+32+8*j,renderer)||!s->alive(renderer)||!s->at<Alive>(chams_native::Enabled)(reinterpret_cast<P>(renderer),nullptr))continue;
      const uint32_t rid=uint32_t(s->at<int (*)(P,const void*)>(chams_native::Instance)(reinterpret_cast<P>(renderer),nullptr));if(!rid)continue;
      if(std::any_of(frame.items.begin(),frame.items.end(),[&](const auto& item){return item.renderer==renderer;}))continue;
      frame.items.push_back({renderer,p.pawn,id,rid,5,true,false,false,false});
     }
    }
   }
  }
 }
 output=std::move(frame);return true;
}
void ChamsUnity::sound_hooks_ready(bool value){const auto s=state_;std::lock_guard lock(s->mutex);s->sound_ready=value;if(!value)s->heard.clear();}
void ChamsUnity::sound_scope(uintptr_t system,uint8_t kind,bool parameter,const std::function<void()>& original){
 const auto s=state_;AudioScope next;const auto saved=audio_scope;
 {
  std::lock_guard lock(s->mutex);uintptr_t pawn=0,world=0;uint64_t id=0;const auto now=now_ms();
  if(!s->failed&&s->sound_ready&&s->valid&&s->thread==std::this_thread::get_id()&&kind>=1&&kind<=2&&now>=s->stamp&&now-s->stamp<=250
    &&s->mem.read_ptr(system+24,pawn)&&pawn!=s->pawn&&s->mem.read_ptr(system+32,world)&&world==s->world&&s->mem.read_u64(pawn+16,id)&&id
    &&std::any_of(s->players.begin(),s->players.end(),[&](const auto& p){return p.pawn==pawn&&p.id==uint8_t(id>>32)&&p.instance==uint16_t(id>>48);})){
   next={s.get(),pawn,world,id,s->epoch,s->full_id,0,kind,parameter,false};
  }
 }
 audio_scope=next;struct Restore {AudioScope saved;~Restore(){audio_scope=saved;}} restore{saved};
 original();const auto event=audio_scope;
 if(event.owner!=s.get()||!event.event||event.ambiguous)return;
 std::lock_guard lock(s->mutex);uint64_t id=0;
 if(!s->sound_ready||!s->valid||s->epoch!=event.epoch||s->world!=event.world||s->full_id!=event.local||!s->mem.read_u64(event.pawn+16,id)||id!=event.full_id)return;
 if(s->heard.size()>=128&&!s->heard.count(event.pawn))return;
 auto& record=s->heard[event.pawn];if(record.id!=id||record.epoch!=s->epoch)record={id,s->epoch,{}};
 record.stamp[event.kind-1]=now_ms();
}
void ChamsUnity::sound_started(uintptr_t handle,int result){
 if(audio_scope.owner!=state_.get()||audio_scope.parameter||result!=0||!handle)return;
 if(audio_scope.event&&audio_scope.event!=handle)audio_scope.ambiguous=true;else audio_scope.event=handle;
}
void ChamsUnity::sound_parameter(uintptr_t handle,uintptr_t name,float value,int result){
 if(audio_scope.owner!=state_.get()||!audio_scope.parameter||result!=0||!handle||value!=1)return;
 uint64_t length=0;char key[5]{};
 if(!state_->mem.read_u64(name+24,length)||length<5||length>1024||!state_->mem.read_bytes(name+32,key,5)||std::memcmp(key,"shot",5))return;
 if(audio_scope.event&&audio_scope.event!=handle)audio_scope.ambiguous=true;else audio_scope.event=handle;
}
}
