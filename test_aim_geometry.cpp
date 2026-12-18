
// ================================================================================
// Get latest sources from @imguisource_bot
// Join ImGui Source: t.me/ImGui_Source_FIXNEY
// Join shit src 🧨: t.me/il2cpp_src
// ================================================================================

#include "core/aim_geometry.h"
#include <cassert>
#include <cmath>
#include <cstdio>

int main() {
    using namespace aim::geometry;
    Shape shape;
    assert(make_box({0,0,10},{},{1,1,1},{2,4,6},shape));
    assert(shape.kind==Kind::Box && shape.extents.x==1 && shape.extents.y==2 && shape.extents.z==3);
    assert(matches_bounds(shape,{0,0,10},{1,2,3}));
    assert(!matches_bounds(shape,{0.1f,0,10},{1,2,3}));
    Points points;
    assert(static_points(shape,0,points)==1 && points[0].z==10);
    assert(static_points(shape,1,points)==15);
    assert(std::fabs(points[1].x-0.97f)<0.00001f && std::fabs(points[14].z-12.91f)<0.00001f);
    assert(view_points(shape,{0,0,0},1,points)==15);
    assert(view_points(shape,{0,0,0},0,points)==0);
    assert(view_points(shape,{0,5,10},0.5f,points)==0); // original vertical-view degeneracy
    assert(std::fabs(ray_radius(shape,{1,0,0})-1)<0.00001f);
    Shape rotated;
    const float h=std::sqrt(0.5f);
    assert(make_box({0,0,10},{0,0,h,h},{1,1,1},{2,4,6},rotated));
    assert(matches_bounds(rotated,{0,0,10},{2,1,3}));
    assert(static_points(rotated,0.5f,points)==15 && std::fabs(points[1].y-0.5f)<0.00001f);
    assert(make_sphere({0,0,10},{-2,1,0.5f},0.5f,shape));
    assert(shape.radius==1 && static_points(shape,0.5f,points)==13);
    for(size_t i=0;i<13;++i) {
        const auto p=points[i]; assert(p.x*p.x+p.y*p.y+(p.z-10)*(p.z-10)<=1.00001f);
    }
    for(int direction:{0,1,2}) {
        assert(make_capsule({0,0,10},{},{1,1,1},0.5f,3,direction,shape));
        assert(shape.half_segment==1 && static_points(shape,1,points)==15);
        for(const auto& p:points) {
            const float dx=p.x,dy=p.y,dz=p.z-10;
            const float along=dx*shape.axes[1].x+dy*shape.axes[1].y+dz*shape.axes[1].z;
            const float clamped=std::fmin(1.f,std::fmax(-1.f,along));
            const float x=dx-shape.axes[1].x*clamped,y=dy-shape.axes[1].y*clamped,z=dz-shape.axes[1].z*clamped;
            assert(x*x+y*y+z*z<=0.25001f);
        }
    }
    assert(make_capsule({0,0,10},{},{1,1,1},0.5f,0.1f,1,shape));
    assert(shape.half_segment==0 && static_points(shape,0.5f,points)==13);
    Shape before=shape;
    assert(!make_box({0,0,10},{0,0,0,0},{1,1,1},{1,1,1},shape));
    assert(shape.kind==before.kind && shape.radius==before.radius);
    assert(!make_capsule({0,0,10},{},{1,1,1},0.5f,3,3,shape));
    assert(!make_sphere({0,0,10},{1,1,1},NAN,shape));
    points[0]={123,456,789};
    assert(static_points(shape,NAN,points)==0 && points[0].x==123);
    assert(view_points(shape,{0,0,NAN},0.5f,points)==0 && points[0].x==123);
    shape.axes[0].x=INFINITY;
    assert(!valid(shape) && static_points(shape,0.5f,points)==0 && points[0].x==123);
    std::puts("aim geometry tests passed (shape scale/orientation, point patterns, coverage limits, degeneracy and transactional guards)");
}
