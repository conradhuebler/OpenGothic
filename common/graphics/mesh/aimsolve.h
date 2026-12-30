#pragma once

#include <Tempest/Point>

#include <algorithm>
#include <cmath>

// Which mixture of the nine combined aiming poses points the arrow in a wanted direction
namespace AimSolve {

// `point(u,v)` is the direction of the arrow for the weights u (between the columns of the poses) and v (between the
// rows), both in [-1,1]. Starting from (u,v), a few steps of Newton towards `dir`; what is out of reach ends at the edge.
// Nothing is assumed about the order of the poses or the angles they span.
template<class Fn>
void solve(Fn&& point, const Tempest::Vec3& dir, float& u, float& v, int steps=4) {
  using Tempest::Vec3;
  if(!(dir.length()>0.f))
    return;
  const Vec3 d  = Vec3::normalize(dir);
  // two axes across the wanted direction, in which the miss is measured
  const Vec3 ex = Vec3::normalize(Vec3::crossProduct(std::abs(d.y)<0.99f ? Vec3(0,1,0) : Vec3(1,0,0), d));
  const Vec3 ey = Vec3::crossProduct(d,ex);
  auto miss = [&](float a, float b, float& x, float& y) {
    const Vec3 p = Vec3::normalize(point(a,b));
    // the angle to the wanted direction, not its sine: it keeps growing beyond a right angle
    const float px = Vec3::dotProduct(p,ex), py = Vec3::dotProduct(p,ey);
    const float s  = std::sqrt(px*px+py*py);
    const float k  = s>1e-6f ? std::atan2(s,Vec3::dotProduct(p,d))/s : 1.f;
    x = px*k;
    y = py*k;
    };

  const float h = 0.05f;
  for(int i=0; i<steps; ++i) {
    float x=0,y=0, xu=0,yu=0, xv=0,yv=0;
    miss(u,v,x,y);
    if(x*x+y*y<1e-6f)
      return;
    const float du = u+h<=1.f ? h : -h, dv = v+h<=1.f ? h : -h;
    miss(u+du,v,xu,yu);
    miss(u,v+dv,xv,yv);
    const float a = (xu-x)/du, b = (xv-x)/dv;
    const float c = (yu-y)/du, e = (yv-y)/dv;
    // damped least squares: stays sane where the poses run into one another
    const float m11 = a*a+c*c+1e-3f, m12 = a*b+c*e, m22 = b*b+e*e+1e-3f;
    const float r1  = a*x+c*y,       r2  = b*x+e*y;
    const float det = m11*m22-m12*m12;
    if(!(std::abs(det)>1e-12f))
      return;
    u = std::clamp(u - std::clamp(( m22*r1-m12*r2)/det, -0.5f, 0.5f), -1.f, 1.f);
    v = std::clamp(v - std::clamp((-m12*r1+m11*r2)/det, -0.5f, 0.5f), -1.f, 1.f);
    }
  }
}
