#include "river_mesh.hpp"
#include "game/river.hpp"

#include <algorithm>
#include <cmath>

namespace {
constexpr float pi = 3.14159265f;
constexpr float step = pi / 3;
constexpr float apothem = .8660254f;
constexpr float river_half_width = .135f;
constexpr float mouth_half_width = .245f;
constexpr float sand = .034f;
constexpr float shallows = .064f;
constexpr int grass = 0, water = 2, beach = bank_group;
using Index = unsigned short;
using Tint = std::array<float,3>;
constexpr Tint plain{1,1,1}, shallow{1.76f,1.21f,1.03f};
constexpr Tint damp{.79f,.82f,.78f}, dry{.96f,.97f,.90f};

struct Point {
  float x, z;
  Point operator+(Point p) const { return {x + p.x, z + p.z}; }
  Point operator*(float k) const { return {x * k, z * k}; }
};

Point radial(float angle) { return {std::cos(angle), std::sin(angle)}; }
Point tangent(float angle) { return {-std::sin(angle), std::cos(angle)}; }

Point rim(int corner) { return radial((corner+.5f)*step); }

// A cross-section from land to open water. At the waterline the sand and
// water share a position, but each material has its own brightness.
struct Bank {
  Index land, sand_edge, wet, deep;
};

struct Surface {
  TerrainMesh& mesh;
  float radius, top;

  Index vertex(Point p, Tint color = plain) {
    p = p * radius;
    const auto index = static_cast<Index>(mesh.vertices.size());
    mesh.vertices.push_back({{p.x, top, p.z}, {p.x, p.z}, {0, 1, 0},
                             {color[0],color[1],color[2]}});
    return index;
  }

  Bank bank(Point outer, Point line, Point inner) {
    return {vertex(outer,dry),vertex(line,damp),vertex(line,shallow),vertex(inner)};
  }

  Bank tip(Index at) { return {at,at,at,at}; }

  void triangle(int group, Index a, Index b, Index c, bool flip = false) {
    if (a == b || b == c || c == a) return;
    if (flip) std::swap(b,c);
    mesh.indices[group].insert(mesh.indices[group].end(), {a,b,c});
  }

  void strip(int group, Index a, Index b, Index next_a, Index next_b, bool flip) {
    triangle(group,a,b,next_a,flip);
    triangle(group,b,next_b,next_a,flip);
  }

  void join(Bank a, Bank b, bool flip) {
    strip(beach,a.land,a.sand_edge,b.land,b.sand_edge,flip);
    strip(water,a.wet,a.deep,b.wet,b.deep,flip);
  }
};

float flare(float t) {
  const float k = std::max(0.f, 1 - 3*t);
  return (mouth_half_width - river_half_width) * k*k * (3 - 2*k);
}

// Both branches of a mixed lake share one bank section through the
// centre. Bend their tangents towards each other to round the coves.
void inlet(Surface& surface, Point axis, Point into_water, Point normal, Bank centre,
           Index corner, int land_group, Index land_hub, Index water_hub, bool flip) {
  Bank last = centre;
  const float sign = flip ? 1.f : -1.f;
  const Point across{-normal.z*sign, normal.x*sign};

  constexpr int count = 12;
  for (int i=1; i<=count; ++i) {
    const float t = float(i)/count;
    Bank next = surface.tip(corner);
    if (i<count) {
      const float fade = centre.land==centre.deep ? 0.f : .50f*(1-t)*(1-t)*(1-t);
      const Point direction = normal*fade + into_water*(1-fade);
      const float taper = centre.land==centre.deep ? std::sin(pi*t) : std::cos(pi*t*.5f);
      const float drift = std::sin(pi*t)*(.036f*std::sin(2*pi*t+.45f*sign) - .014f);
      const Point line = axis*(t*(1-fade)) + across*(t*fade) + direction*drift;
      const float beach_width = taper*(.052f+.012f*std::cos(4*pi*t)+.009f*std::sin(5*pi*t)*sign);
      const float depth = (.084f+.020f*t*std::sin(3*pi*t))*taper;
      next = surface.bank(line+direction*(-beach_width),line,line+direction*depth);
    }
    surface.triangle(land_group,land_hub,last.land,next.land,flip);
    surface.join(last,next,flip);
    surface.triangle(water,water_hub,next.deep,last.deep,flip);
    last = next;
  }
}

// On an exposed edge leave the centre open. A land neighbour closes the
// whole edge, with a wet strand and a shelf of shallow water on the lake side.
void lake_rim(Surface& surface, Point out, Point along, Index hub, Index left,
              Index right, bool closed, int edge) {
  constexpr int count = 14;
  Bank last = surface.tip(left);
  for (int i=1; i<=count; ++i) {
    const float t = float(i)/count;
    Bank next = surface.tip(right);
    if (i<count) {
      const Point p = out*apothem + along*(t-.5f);
      const float wave = .5f + .5f*std::sin(3*pi*t+edge*1.7f);
      const float taper = std::sin(pi*t);
      const float depth = (.095f+.046f*wave)*taper;
      if (closed) {
        // Keep the curved strand inside the lake. Its outer fan meets the
        // neighbouring land along a single corner-to-corner edge.
        next = surface.bank(p+out*(-.018f*taper),p+out*(-(.052f+.043f*wave)*taper),
                            p+out*(-depth-.058f*taper));
      } else if (i<5 || i>count-5) {
        // Broken spits of gravel frame the open water. They disappear
        // completely when a second lake fills this edge.
        const float u = float(std::min(i,count-i))/5;
        const float lip = (.034f+.040f*wave)*std::sin(pi*u);
        next = surface.bank(p,p+out*(-lip),p+out*(-depth-.40f*lip));
      } else {
        const Index rim = surface.vertex(p,shallow);
        next = {rim,rim,rim,surface.vertex(p+out*(-depth))};
      }
    }
    if (closed) surface.triangle(beach,left,last.land,next.land);
    surface.join(last,next,false);
    surface.triangle(water,hub,next.deep,last.deep);
    last = next;
  }
}

// Both the river and lake use the same section at the opening. The two
// banks gradually recede, meeting the lake's full width at its corners.
void lake_mouth(Surface& surface, Point out, Point along, Index hub, Index left, Index right) {
  constexpr int count = 8;
  Index first_deep = 0;
  for (int side : {-1,1}) {
    const auto point = [&](float offset, float inset) {
      return out*(apothem-inset)+along*(side*offset);
    };
    const bool flip = side<0;
    Bank last = surface.bank(point(mouth_half_width+sand,0),point(mouth_half_width,0),
                             point(mouth_half_width-shallows,0));
    if (side<0) first_deep = last.deep;
    else surface.triangle(water,hub,last.deep,first_deep);
    const Index outer = last.land;
    for (int i=1; i<=count; ++i) {
      const float t = float(i)/count;
      Bank next = surface.tip(side<0 ? left : right);
      if (i<count) {
        const float offset = mouth_half_width+(.5f-mouth_half_width)*t*t;
        const float depth = t*(1-t)*(.57f-.46f*t);
        const float bank = offset+sand*(1-t*t);
        next = surface.bank(point(bank,.69f*depth),point(offset,depth),
                            point(offset-shallows*(1-t)*(1-t),1.23f*depth));
      }
      surface.triangle(grass,outer,last.land,next.land,flip);
      surface.join(last,next,flip);
      surface.triangle(water,hub,next.deep,last.deep,flip);
      last = next;
    }
  }
}
}

void append_lake_surface(TerrainMesh& mesh, const Tile& tile, const PlacementScore& contacts,
                         float radius, float top) {
  Surface surface{mesh,radius,top};
  Point normal{};
  int transitions = 0, waters = 0;
  for (int i=0; i<6; ++i) {
    if (tile.edge(i)=='W') { ++waters; normal = normal + radial((i+1)*step); }
    if ((tile.edge(i)=='W') != (tile.edge((i+5)%6)=='W')) ++transitions;
  }
  Bank centre;
  if (transitions==2 && waters>=2 && waters<=4) {
    normal = normal * (1.f / std::hypot(normal.x,normal.z));
    centre = surface.bank(normal*(-.064f),{0,0},normal*.084f);
  } else {
    // Pure water or separate coves have no single bank through the centre.
    normal = {};
    centre = surface.tip(surface.vertex({0,0}));
  }
  std::array<Index,6> corners{}, hubs{};
  for (int i=0; i<6; ++i) {
    corners[i] = surface.vertex(rim(i));
    hubs[i] = surface.vertex(radial((i+1)*step)*.405f);
  }
  for (int i=0; i<6; ++i) {
    const int prev = (i+5)%6;
    const int group = terrain_group(tile.edge(i));
    const int neighbour = terrain_group(tile.edge(prev));
    const Index left = corners[i], right = corners[(i+1)%6];
    const Point out = radial((i+1)*step), along = tangent((i+1)*step);
    if (group==water && contacts.lake_mouths[i])
      lake_mouth(surface,out,along,hubs[i],left,right);
    else if (group==water && contacts.edges[i]<=0)
      lake_rim(surface,out,along,hubs[i],left,right,contacts.edges[i]<0,i);
    else
      surface.triangle(group,hubs[i],right,left);

    if ((group==water) != (neighbour==water)) {
      const bool flip = neighbour==water;
      inlet(surface,rim(i),tangent((i+.5f)*step)*(flip ? -1.f : 1.f),normal,centre,left,
            flip ? group : neighbour,hubs[flip ? i : prev],hubs[flip ? prev : i],flip);
    } else {
      const Index middle = group==water ? centre.deep : centre.land;
      surface.triangle(group,hubs[i],left,middle);
      surface.triangle(neighbour,hubs[prev],middle,left);
    }
  }
}

void append_river_surface(TerrainMesh& mesh, const Tile& tile, const PlacementScore& contacts,
                          float radius, float top) {
  Surface surface{mesh,radius,top};
  const RiverBend bend = river_bend(tile);
  const float angle = (bend.start+1)*step;
  const Point start = radial(angle)*apothem;
  const float turn_radius = bend.span==1 ? .5f : 1.5f;
  const Point pivot = start+tangent(angle)*turn_radius;
  constexpr int segments = 12;
  Bank previous[2]{};
  Index previous_rim[2]{};
  int previous_corner[2]{-1,-1};
  for (int i=0; i<=segments; ++i) {
    const float t = float(i)/segments;
    const Point across = tangent(angle-(3-bend.span)*step*t);
    Point centre = bend.span==3 ? start*(1-2*t) : pivot+across*(-turn_radius);
    const int edge = i==0 ? bend.start : bend.end();
    const bool blocked = (i==0 || i==segments) && contacts.edges[edge]<0;
    if (blocked) centre = centre + radial((edge+1)*step)*(-.026f);
    float width = river_half_width;
    if (contacts.lake_mouths[bend.start]) width += flare(t);
    if (contacts.lake_mouths[bend.end()]) width += flare(1-t);
    // Pin the first and last tangent to their neighbours. Offset the banks
    // independently in the interior to form little coves and gravel bars.
    const float taper = i<=1 || i>=segments-1 ? 0.f : std::sin(pi*t);
    Bank row[2];
    Index boundary[2];
    for (int j=0; j<2; ++j) {
      const float side = j==0 ? -1.f : 1.f;
      const float sweep = taper*std::sin(3*pi*t+side*1.2f);
      const float offset = width+.029f*sweep;
      const float beach_width = sand+taper*(.009f+.016f*std::cos(4*pi*t+side));
      const auto point = [&](float distance) { return centre+across*(side*distance); };
      row[j] = surface.bank(point(offset+beach_width),point(offset),point(offset-shallows+.014f*sweep));
      // Fan the curved banks to the nearest hex corner. Interpolating
      // along a straight neighbour's edge here would create T-junctions.
      const int span = j==0 ? 5-bend.span : bend.span-1;
      const int corner = int(t*span+.5f);
      if (previous_corner[j]==corner)
        boundary[j] = previous_rim[j];
      else
        boundary[j] = surface.vertex(rim(j==0 ? bend.start-corner : bend.start+1+corner));
      previous_corner[j] = corner;
      if (i==0) continue;
      const bool flip = j==0;
      surface.strip(grass,previous_rim[j],previous[j].land,boundary[j],row[j].land,flip);
      surface.join(previous[j],row[j],flip);
    }
    if (blocked) {
      // A river ending against land has no matching water vertices across
      // the edge. Close the opening with a short, flush strip of sand.
      const Index cap[] = {row[0].land,row[0].sand_edge,row[0].deep,
                           row[1].deep,row[1].sand_edge,row[1].land,boundary[1]};
      for (int k=1; k<7; ++k)
        surface.triangle(beach,boundary[0],cap[k-1],cap[k],i==segments);
    }
    if (i>0)
      surface.strip(water,previous[0].deep,previous[1].deep,row[0].deep,row[1].deep,true);
    for (int j=0; j<2; ++j) {
      previous[j]=row[j];
      previous_rim[j]=boundary[j];
    }
  }
}
