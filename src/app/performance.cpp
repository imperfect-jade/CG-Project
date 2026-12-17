#include "app/performance.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#endif

namespace {
double resident_mib() {
#ifdef _WIN32
  PROCESS_MEMORY_COUNTERS info{};
  if (GetProcessMemoryInfo(GetCurrentProcess(),&info,sizeof(info)))
    return info.WorkingSetSize/1048576.;
#else
  std::ifstream status("/proc/self/status");
  std::string line;
  long kb;
  while (std::getline(status,line))
    if (std::sscanf(line.c_str(),"VmRSS: %ld",&kb)==1) return kb/1024.;
#endif
  return -1;
}
std::string decimal(double value) {
  char s[40];
  std::snprintf(s,sizeof(s),"%.1f",value);
  return s;
}
}

void Performance::start(const std::filesystem::path& directory) {
  *this=Performance{};
  active=true;
  lines[0]="WARMING UP";
  std::error_code ec;
  std::filesystem::create_directories(directory,ec);
  const auto stamp=std::chrono::system_clock::now().time_since_epoch().count();
  if (!ec) file.open(directory/("frames-"+std::to_string(stamp)+".csv"),std::ios::binary);
  failed=!file.is_open();
  buffer="kind,scene,end_ms,frame,ms,fps,p95_ms,max_ms,over20,over50,rss_mib,pack,width,height,tiles,objects,distance,actions,update_ms,render_ms,capture_ms,swap_ms,log_ms,rebuilds,rebuild_ms,buffer_bytes,ui_calls,ui_tris,terrain_calls,terrain_tris,props_calls,props_tris,objects_calls,objects_tris,overlay_calls,overlay_tris,lod0_tiles,lod1_tiles,lod2_tiles,lod3_tiles,build\n";
}

void Performance::flush() {
  if (failed || buffer.empty()) return;
  if (file.tellp()+std::streamoff(buffer.size())>32*1024*1024 ||
      !(file << buffer).flush()) {
    failed=true;
    file.close();
  }
  buffer.clear();
}

void Performance::summary() {
  if (times.empty()) return;
  std::sort(times.begin(),times.end());
  auto over=[&](double limit){return times.end()-std::upper_bound(times.begin(),times.end(),limit);};
  buffer+="summary,"+scene+","+decimal(elapsed)+","+std::to_string(frames)+","+
      decimal(interval)+","+decimal(1000*times.size()/interval)+","+
      decimal(times[(95*times.size()-1)/100])+","+decimal(times.back())+","+
      std::to_string(over(20))+","+std::to_string(over(50))+std::string(31,',')+"\n";
  interval=0;
  times.clear();
}

void Performance::stop() {
  summary();
  flush();
  if (file.is_open()) {
    file.close();
    if (!file) failed=true;
  }
  active=false;
}

void Performance::record(const FrameStats& f,double ms) {
  if (!active || ms<=0) return;
  if (scene!=f.scene) {
    summary();
    scene=f.scene;
    window.clear();
    span=refresh=0;
    lines={"WARMING UP","",""};
  }
  elapsed+=ms;
  ++frames;
  if (elapsed>=memory_at) {
    rss=resident_mib();
    memory_at=elapsed+1000;
  }
  Sample sample{ms,0,0};
  for (int i=0;i<FrameStats::Overlay;++i) {
    sample.calls+=f.draws[i].calls;
    sample.triangles+=f.draws[i].triangles;
  }
  window.push_back(sample);
  span+=ms;
  while (span-window.front().ms>=1000 && window.size()>1) {
    span-=window.front().ms;
    window.pop_front();
  }
  refresh+=ms;
  const auto ram=rss<0?"--":decimal(rss);
  if (refresh>=500 && span>=1000) {
    refresh=0;
    double peak=0, calls=0, triangles=0, n=window.size();
    for (auto s:window) {
      peak=std::max(peak,s.ms);
      calls+=s.calls;
      triangles+=s.triangles;
    }
    lines={"FPS "+decimal(1000*n/span)+"  MS "+decimal(span/n)+"  MAX "+decimal(peak),
           "RAM "+ram+" MIB  TILES "+std::to_string(f.tiles),
           "DRAWS "+std::to_string(int(calls/n+.5))+"  TRIS "+decimal(triangles/n/1000)+"K"};
  }
  if (failed) return;
  times.push_back(ms);
  interval+=ms;
  // Preserve neighbouring fast frames too, so operation windows can be reconstructed.
  {
    char row[512];
    std::snprintf(row,sizeof(row),"frame,%s,%.3f,%u,%.3f,,,,,,%s,%s,%d,%d,%d,%d,%.2f,%s,%.3f,%.3f,%.3f,%.3f,%.3f,%u,%.3f,%u",
        scene.c_str(),elapsed,frames,ms,ram.c_str(),f.pack.c_str(),f.width,f.height,
        f.tiles,f.objects,f.distance,f.actions.c_str(),f.update_ms,f.render_ms,
        f.capture_ms,f.swap_ms,f.log_ms,f.rebuilds,f.rebuild_ms,f.uploads);
    buffer+=row;
    for (auto d:f.draws) buffer+=","+std::to_string(d.calls)+","+std::to_string(d.triangles);
    for (auto count:f.lod_tiles) buffer+=","+std::to_string(count);
    buffer+="," __DATE__ " " __TIME__ "\n";
  }
  if (interval>=1000) summary();
  if (buffer.size()>=16384 || (interval==0 && buffer.size()>=4096)) flush();
}
