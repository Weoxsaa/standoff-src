
// ================================================================================
// Источник: @imguisource_bot | ImGui Source: @ImGui_Source_FIXNEY | shit src 🧨: @il2cpp_src
// ================================================================================

#include "aim_geometry.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace aim::geometry {
namespace {
bool finite(esp::Vec3 p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }
bool position(esp::Vec3 p) { return finite(p) && std::fabs(p.x)<=1000000 && std::fabs(p.y)<=1000000 && std::fabs(p.z)<=1000000; }
bool dimension(float x) { return std::isfinite(x) && x>0.000001f && x<=128; }
esp::Vec3 add(esp::Vec3 a,esp::Vec3 b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
esp::Vec3 sub(esp::Vec3 a,esp::Vec3 b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
esp::Vec3 mul(esp::Vec3 a,float f) { return {a.x*f,a.y*f,a.z*f}; }
float dot(esp::Vec3 a,esp::Vec3 b) { return (a.y*b.y+a.x*b.x)+a.z*b.z; }
bool normalize(esp::Vec3& a) {
    const float length=std::sqrt(dot(a,a));
    if (!std::isfinite(length) || length<=0.00001f) return false;
    a=mul(a,1.f/length); return finite(a);
}
bool axes(Quaternion q,std::array<esp::Vec3,3>& output) {
    if (!std::isfinite(q.x) || !std::isfinite(q.y) || !std::isfinite(q.z) || !std::isfinite(q.w)) return false;
    double norm=double(q.y)*q.y;
    norm=std::fma(double(q.x),double(q.x),norm);
    norm=std::fma(double(q.z),double(q.z),norm);
    norm=std::fma(double(q.w),double(q.w),norm);
    if (norm<0.25 || norm>4 || !std::isfinite(norm)) return false;
    const float inv=float(1.0/std::sqrt(norm));
    q.x*=inv; q.y*=inv; q.z*=inv; q.w*=inv;
    const float zw=q.z*q.w,yw=q.y*q.w,xw=q.x*q.w;
    const float xy=q.x*q.y,yz=q.y*q.z,xz=q.x*q.z;
    const float yx=zw+xy,zx=-(yw-xz),xy_=-(zw-xy),zy=xw+yz,xz_=yw+xz,yz_=-(xw-yz);
    output={{{(q.z*q.z+q.y*q.y)*-2.f+1.f,yx+yx,zx+zx},
             {xy_+xy_,(q.z*q.z+q.x*q.x)*-2.f+1.f,zy+zy},
             {xz_+xz_,yz_+yz_,(q.y*q.y+q.x*q.x)*-2.f+1.f}}};
    return finite(output[0]) && finite(output[1]) && finite(output[2]);
}
bool commit(const Points& next,size_t count,Points& output) {
    for (size_t i=0;i<count;++i) if (!position(next[i])) return false;
    output=next; return true;
}
}

bool valid(const Shape& s) {
    if (!position(s.center)) return false;
    for (const auto& axis:s.axes) if (!finite(axis) || std::fabs(dot(axis,axis)-1)>0.002f) return false;
    if (s.kind==Kind::Box) return dimension(s.extents.x) && dimension(s.extents.y) && dimension(s.extents.z);
    if (s.kind==Kind::Sphere) return dimension(s.radius);
    return s.kind==Kind::Capsule && dimension(s.radius) && std::isfinite(s.half_segment) && s.half_segment>=0 && s.half_segment<=64;
}

bool matches_bounds(const Shape& s,esp::Vec3 center,esp::Vec3 extents) {
    if (!valid(s) || !position(center) || !dimension(extents.x) || !dimension(extents.y) || !dimension(extents.z)) return false;
    esp::Vec3 expected;
    if (s.kind==Kind::Box) {
        expected={std::fabs(s.axes[0].x)*s.extents.x+std::fabs(s.axes[1].x)*s.extents.y+std::fabs(s.axes[2].x)*s.extents.z,
                  std::fabs(s.axes[0].y)*s.extents.x+std::fabs(s.axes[1].y)*s.extents.y+std::fabs(s.axes[2].y)*s.extents.z,
                  std::fabs(s.axes[0].z)*s.extents.x+std::fabs(s.axes[1].z)*s.extents.y+std::fabs(s.axes[2].z)*s.extents.z};
    } else if (s.kind==Kind::Sphere) expected={s.radius,s.radius,s.radius};
    else expected={s.radius+std::fabs(s.axes[1].x)*s.half_segment,s.radius+std::fabs(s.axes[1].y)*s.half_segment,s.radius+std::fabs(s.axes[1].z)*s.half_segment};
    if (!dimension(expected.x) || !dimension(expected.y) || !dimension(expected.z)) return false;
    const float a[]={s.center.x,s.center.y,s.center.z},b[]={center.x,center.y,center.z};
    const float e[]={expected.x,expected.y,expected.z},actual[]={extents.x,extents.y,extents.z};
    for(size_t i=0;i<3;++i) {
        if (std::fabs(a[i]-b[i])>std::max(e[i]*0.025f,0.015f)
            || std::fabs(e[i]-actual[i])>std::max(std::max(e[i],actual[i])*0.025f,0.015f)) return false;
    }
    return true;
}

bool make_box(esp::Vec3 center,Quaternion rotation,esp::Vec3 scale,esp::Vec3 size,Shape& output) {
    Shape next; next.kind=Kind::Box; next.center=center;
    if (!position(center) || !finite(scale) || !finite(size) || !axes(rotation,next.axes)) return false;
    next.extents={std::fabs(size.x*scale.x)*0.5f,std::fabs(size.y*scale.y)*0.5f,std::fabs(size.z*scale.z)*0.5f};
    if (!valid(next)) return false;
    output=next; return true;
}

bool make_sphere(esp::Vec3 center,esp::Vec3 scale,float radius,Shape& output) {
    if (!position(center) || !finite(scale) || !dimension(radius)) return false;
    Shape next; next.kind=Kind::Sphere; next.center=center;
    next.radius=radius*std::max({std::fabs(scale.x),std::fabs(scale.y),std::fabs(scale.z)});
    if (!valid(next)) return false;
    output=next; return true;
}

bool make_capsule(esp::Vec3 center,Quaternion rotation,esp::Vec3 scale,float radius,float height,int direction,Shape& output) {
    if (!position(center) || !finite(scale) || !dimension(radius) || !dimension(height) || direction<0 || direction>2) return false;
    Shape next; next.kind=Kind::Capsule; next.center=center;
    if (!axes(rotation,next.axes)) return false;
    // These scale operands are exactly those in 0x264D204, including for X/Z
    // direction. Engine containment is checked separately before using a point.
    next.radius=radius*std::max(std::fabs(scale.x),std::fabs(scale.z));
    const float scaled_height=height*std::fabs(scale.y);
    if (!dimension(next.radius) || !dimension(scaled_height)) return false;
    next.half_segment=std::fmax(scaled_height+next.radius*-2.f,0.f)*0.5f;
    if (direction==0) {
        std::swap(next.axes[0],next.axes[1]); next.axes[2]=mul(next.axes[2],-1);
    } else if (direction==2) {
        const auto old=next.axes[1]; next.axes[1]=next.axes[2]; next.axes[2]=mul(old,-1);
    }
    if (!valid(next)) return false;
    output=next; return true;
}

size_t static_points(const Shape& s,float coverage,Points& output) {
    if (!valid(s) || !std::isfinite(coverage) || std::fabs(coverage)>1000000) return 0;
    Points next{}; next[0]=s.center;
    if (coverage<=0) return commit(next,1,output) ? 1:0;
    const float c=std::clamp(coverage,0.05f,0.97f);
    size_t count=1;
    if (s.kind==Kind::Box) {
        const auto a=mul(s.axes[0],c*s.extents.x),b=mul(s.axes[1],c*s.extents.y),d=mul(s.axes[2],c*s.extents.z);
        for (auto v:{a,b,d}) { next[count++]=add(s.center,v); next[count++]=sub(s.center,v); }
        const auto minus_ab=sub(mul(b,-1),a),minus_a_plus_b=sub(b,a),plus_a_minus_b=sub(a,b),plus_ab=add(a,b);
        for (auto v:{minus_ab,minus_a_plus_b,plus_a_minus_b,plus_ab}) {
            next[count++]=add(s.center,sub(v,d)); next[count++]=add(s.center,add(v,d));
        }
    } else {
        const float h=s.kind==Kind::Capsule ? c*s.half_segment : 0;
        const float r=c*s.radius;
        if (h>0.001f) { next[count++]=add(s.center,mul(s.axes[1],h)); next[count++]=sub(s.center,mul(s.axes[1],h)); }
        for (float height:{0.f,-h,h}) {
            const auto offset=mul(s.axes[1],height);
            for (auto axis:{s.axes[0],s.axes[2]}) {
                next[count++]=add(s.center,add(offset,mul(axis,-r)));
                next[count++]=add(s.center,add(offset,mul(axis,r)));
            }
        }
    }
    return commit(next,count,output) ? count:0;
}

float ray_radius(const Shape& s,esp::Vec3 direction) {
    if (!valid(s) || !finite(direction)) return 0;
    if (s.kind==Kind::Sphere) return s.radius;
    if (s.kind==Kind::Capsule) {
        const float axial=std::min(std::fabs(dot(s.axes[1],direction)),1.f);
        const float radial_sq=1.f-axial*axial,radial=std::sqrt(std::fmax(radial_sq,0.f));
        if (radial>0.00001f) {
            const float distance=s.radius/radial;
            if (axial*distance<=s.half_segment) return distance;
        }
        const float disc=s.radius*s.radius-radial_sq*(s.half_segment*s.half_segment);
        return disc<0 ? 0 : std::sqrt(disc)+axial*s.half_segment;
    }
    float radius=std::numeric_limits<float>::max();
    const float extents[]={s.extents.x,s.extents.y,s.extents.z};
    for(size_t i=0;i<3;++i) {
        const float projection=std::fabs(dot(direction,s.axes[i]));
        if (projection>0.00001f) radius=std::min(radius,extents[i]/projection);
    }
    return radius;
}

size_t view_points(const Shape& s,esp::Vec3 eye,float coverage,Points& output) {
    if (!valid(s) || !position(eye) || !std::isfinite(coverage) || coverage<=0) return 0;
    auto direction=sub(s.center,eye);
    if (!normalize(direction)) return 0;
    esp::Vec3 up{-direction.x*direction.y,1.f-direction.y*direction.y,-direction.z*direction.y};
    if (!normalize(up)) return 0;
    esp::Vec3 side{up.y*direction.z-direction.y*up.z,up.z*direction.x-direction.z*up.x,up.x*direction.y-direction.x*up.y};
    if (!normalize(side)) return 0;
    const auto offset=mul(side,0.26795f);
    auto plus=add(up,offset),minus=sub(up,offset);
    if (!normalize(plus) || !normalize(minus)) return 0;
    const float c=std::clamp(coverage,0.1f,0.8f);
    Points next{}; size_t count=0;
    for(float weight:{1.f,0.875f,0.75f,0.625f,0.5f}) for(auto axis:{up,plus,minus}) {
        const float extent=ray_radius(s,axis);
        if (extent>0.0001f && std::isfinite(extent)) next[count++]=add(s.center,mul(axis,weight*(c*extent)));
    }
    return commit(next,count,output) ? count:0;
}

}  // namespace aim::geometry
