#include "rules.hpp"
#include <algorithm>
#include <queue>
#include <unordered_map>

namespace {
HexCoord add(HexCoord a, HexCoord b) { return {a.q+b.q,a.r+b.r}; }
int slot(char t) { return t=='F'?0:t=='W'?1:2; }
std::uint64_t key(HexCoord c) { return (std::uint64_t(std::uint32_t(c.q))<<32)|std::uint32_t(c.r); }
int find(const std::vector<PlacedTile>& b,HexCoord c) {
  for(int i=0;i<int(b.size());++i) if(b[i].coord==c) return i;
  return -1;
}
}

int RegionMap::region_for(std::size_t i,char t) const { return tile_regions[i][slot(t)]; }
int RegionMap::max_size(char t) const {
  int n=0; for(const auto& r:regions) if(r.terrain==t) n=std::max(n,r.size); return n;
}
RegionMap analyze_regions(const std::vector<PlacedTile>& b) {
  RegionMap m; m.tile_regions.resize(b.size(),{{-1,-1,-1}});
  std::unordered_map<std::uint64_t,int> pos; pos.reserve(b.size());
  for(int i=0;i<int(b.size());++i) pos.emplace(key(b[i].coord),i);
  for(int start=0;start<int(b.size());++start) for(char t:{'F','W','V'}) {
    bool has=false; for(char e:b[start].tile.edges) has|=e==t;
    if(!has||m.region_for(start,t)>=0) continue;
    const int id=int(m.regions.size()); m.regions.push_back({t,0,0});
    std::queue<int> q; q.push(start); m.tile_regions[start][slot(t)]=id;
    while(!q.empty()) {
      int i=q.front(); q.pop(); ++m.regions[id].size;
      if (t=='W' && b[i].tile.is_river()) ++m.regions[id].rivers;
      for(int d=0;d<6;++d) {
        if(b[i].tile.edge(d)!=t) continue;
        auto it=pos.find(key(add(b[i].coord,hex_neighbors[d])));
        if(it==pos.end()) { ++m.regions[id].open_edges; continue; }
        int j=it->second;
        if(b[j].tile.edge((d+3)%6)!=t||m.region_for(j,t)>=0) continue;
        m.tile_regions[j][slot(t)]=id; q.push(j);
      }
    }
  }
  return m;
}
int region_growth_points(int n) { int p=0; while(n>0) {p+=5;n/=2;} return p; }
int milestone_tiles(int old_max,int new_max) {
  int tiles=0; for(int level=4,reward=2;level<=new_max;level*=2,++reward)
    if(level>old_max) tiles+=reward;
  return tiles;
}
int completion_tiles(int count) {
  int reward=2,length=2;
  while(count>length) {count-=length;++reward;++length;}
  return reward;
}
PlacementScore score_placement(const std::vector<PlacedTile>& b,HexCoord c,const Tile& t) {
  PlacementScore s;
  for(int d=0;d<6;++d) {
    int j=find(b,add(c,hex_neighbors[d])); if(j<0) continue;
    ++s.contacts;
    const Tile& other = b[j].tile;
    const bool match = t.edge(d) == other.edge((d+3)%6);
    s.lake_mouths[d] = match && t.edge(d) == 'W' && t.is_river() != other.is_river();
    s.edges[d]=match?1:-1; if(match) ++s.matches;
  }
  s.edge_points=s.matches*points_per_matching_edge;
  s.compact_points=s.contacts>=3&&s.matches==s.contacts?compact_bonus_points:0;
  return s;
}
QuestProgress quest_progress(const std::vector<PlacedTile>& b,const RegionMap& m,std::size_t i) {
  const Quest& q=*b[i].tile.quest;
  int id=m.region_for(i,q.terrain); if(id<0) return {};
  const RegionInfo& r=m.regions[id];
  bool done=q.kind==QuestKind::Exact?r.size==q.target:r.size>=q.target;
  return {r.size,std::max(0,q.target-r.size),r.open_edges,done,
          !done&&((q.kind==QuestKind::Exact&&r.size>q.target)||r.open_edges==0)};
}
TurnForecast evaluate_turn(const std::vector<PlacedTile>& before,HexCoord c,const Tile& t,
                           const std::array<int,3>& historic,int count) {
  TurnForecast f; f.placement=score_placement(before,c,t);
  std::vector<PlacedTile> b=before; b.push_back({c,t});
  RegionMap m=analyze_regions(b); std::size_t newest=b.size()-1;
  for(char terrain:{'F','W','V'}) {
    int id=m.region_for(newest,terrain); if(id<0) continue;
    f.growth_points+=region_growth_points(m.regions[id].size);
    f.milestone_tiles+=milestone_tiles(historic[slot(terrain)],m.max_size(terrain));
  }
  for(std::size_t i=0;i<b.size();++i) {
    if(!b[i].tile.quest) continue;
    const Quest& q=*b[i].tile.quest;
    QuestOutcome o; o.tile_index=i; o.status=q.status;
    QuestProgress p=quest_progress(b,m,i);
    o.remaining=p.remaining; o.open_edges=p.open_edges;
    if(q.status==QuestStatus::Active) {
      if(p.complete) {
        o.status=QuestStatus::Completed;
        o.new_completion=true;
        o.points=p.size*(q.kind==QuestKind::Exact?15:10);
        o.tiles=completion_tiles(++count);
        f.task_points+=o.points; f.task_tiles+=o.tiles; ++f.completed_quests;
      } else if(p.failed) o.status=QuestStatus::Failed;
    }
    f.quests.push_back(o);
  }
  std::vector<int> flag_owner(m.regions.size(),-1);
  for(QuestOutcome& o:f.quests) {
    std::size_t i=o.tile_index;
    const Quest& q=*b[i].tile.quest;
    if(q.flag) {
      int id=m.region_for(i,q.terrain);
      if(flag_owner[id]>=0) o.merged_flag=true;
      else {
        flag_owner[id]=int(i);
        if(m.regions[id].open_edges==0) {
          o.close_flag=true;
          int points=10*m.regions[id].size;
          o.points+=points;
          const int tiles=completion_tiles(++count);
          o.tiles+=tiles;
          f.task_points+=points; f.task_tiles+=tiles;
          ++f.completed_flags;
        }
      }
    }
  }
  return f;
}
