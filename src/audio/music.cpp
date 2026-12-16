#define DR_MP3_IMPLEMENTATION
#include "music.hpp"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <cmath>
#include <cstdint>

bool Music::open_audio(int rate, int channels) {
  if (!(SDL_WasInit(SDL_INIT_AUDIO) & SDL_INIT_AUDIO) && SDL_InitSubSystem(SDL_INIT_AUDIO)!=0)
    return false;
  SDL_AudioSpec spec{};
  spec.freq=rate;
  spec.channels=static_cast<Uint8>(channels);
  spec.format=AUDIO_S16SYS;
  spec.samples=1024;
  spec.callback=fill;
  spec.userdata=this;
  device_=SDL_OpenAudioDevice(nullptr,0,&spec,nullptr,0);
  if (!device_) return false;

  // A pair of short, band-limited noise bursts: paper sliding and settling.
  std::uint32_t seed=721;
  float low=0, high=0;
  paper_.clear();
  for (int frame=0;frame<rate/5;++frame) {
    seed=1664525u*seed+1013904223u;
    const float noise=(seed>>8)/8388608.f-1;
    low+=std::min(1.f,3500.f/rate)*(noise-low);
    high+=std::min(1.f,22000.f/rate)*(noise-high);
    const float t=static_cast<float>(frame)/rate;
    const float a=(t-.045f)/.030f, b=(t-.123f)/.029f;
    const float envelope=std::min(1.f,t*110)*(std::exp(-a*a)+.52f*std::exp(-b*b));
    const auto sample=static_cast<Sint16>(6000*(high-low)*envelope);
    paper_.insert(paper_.end(),channels,sample);
  }
  paper_position_=paper_.size();
  return true;
}

void Music::rustle() {
  if (!enabled_) return;
  if (!device_) {
    if (!open_audio(44100,2)) return;
    SDL_PauseAudioDevice(device_,0);
  }
  SDL_LockAudioDevice(device_);
  paper_position_=0;
  SDL_UnlockAudioDevice(device_);
}

void Music::init(const std::filesystem::path& assets) {
  preference_ = assets.parent_path()/"music_enabled.txt";
  std::ifstream settings(preference_);
  settings >> enabled_ >> repeat_one_ >> std::quoted(start_file_);
  std::error_code ec;
  for (const auto& entry : std::filesystem::directory_iterator(assets/"music",ec)) {
    std::string ext = entry.path().extension().u8string();
    std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){ return std::tolower(c); });
    if (ext==".mp3" && entry.is_regular_file()) tracks_.push_back(entry.path());
  }
  std::sort(tracks_.begin(),tracks_.end(),[](const auto& a,const auto& b){
    return a.filename().u8string() < b.filename().u8string();
  });
  for (size_t i=0; i<tracks_.size(); ++i)
    if (tracks_[i].filename().u8string()==start_file_) next_=i;
  if (enabled_) play_next();
}

void SDLCALL Music::fill(void* user, Uint8* buffer, int bytes) {
  auto& music = *static_cast<Music*>(user);
  std::memset(buffer,0,bytes);
  auto* samples=reinterpret_cast<Sint16*>(buffer);
  if (music.current_>=0) {
    const int frames=bytes/(music.decoder_.channels*sizeof(Sint16));
    if (!drmp3_read_pcm_frames_s16(&music.decoder_,frames,samples)) music.ended_=true;
  }
  const auto count=std::min(bytes/sizeof(Sint16),music.paper_.size()-music.paper_position_);
  for (size_t i=0;i<count;++i) {
    const int value=samples[i]+music.paper_[music.paper_position_++];
    samples[i]=static_cast<Sint16>(std::clamp(value,-32768,32767));
  }
}

void Music::play_next() {
  if (tracks_.empty()) { status_ = "NO MP3 FILES"; return; }
  for (size_t attempt=0; attempt<tracks_.size(); ++attempt) {
    const auto index = next_;
    next_ = (next_+1)%tracks_.size();
    const auto& path = tracks_[index];
#ifdef _WIN32
    const bool valid = drmp3_init_file_w(&decoder_,path.c_str(),nullptr);
#else
    const bool valid = drmp3_init_file(&decoder_,path.c_str(),nullptr);
#endif
    if (!valid) { SDL_Log("Unreadable MP3: %s",path.u8string().c_str()); continue; }
    if (!open_audio(decoder_.sampleRate,decoder_.channels)) {
      drmp3_uninit(&decoder_);
      SDL_Log("Music: %s",SDL_GetError());
      status_ = "AUDIO UNAVAILABLE";
      return;
    }
    current_ = static_cast<int>(index);
    status_ = "TRACK " + std::to_string(index+1) + " OF " + std::to_string(tracks_.size());
    SDL_PauseAudioDevice(device_,0);
    return;
  }
  status_ = "NO PLAYABLE MP3";
}

void Music::close() {
  if (device_) {
    SDL_CloseAudioDevice(device_);
    device_ = 0;
    if (current_>=0) drmp3_uninit(&decoder_);
  }
  current_ = -1;
  ended_ = false;
}

void Music::save() const {
  if (!(std::ofstream(preference_) << enabled_ << ' ' << repeat_one_ << ' ' << std::quoted(start_file_) << '\n'))
    SDL_Log("Could not save music settings");
}

void Music::select_track(int index) {
  close();
  next_ = index;
  start_file_ = tracks_.at(index).filename().u8string();
  enabled_ = true;
  save();
  play_next();
}

void Music::toggle_repeat() {
  repeat_one_ = !repeat_one_;
  save();
}

void Music::toggle() {
  enabled_ = !enabled_;
  save();
  if (device_) SDL_PauseAudioDevice(device_,enabled_ ? 0 : 1);
  else if (enabled_) play_next();
}

void Music::update() {
  if (enabled_ && ended_) {
    if (repeat_one_) next_ = current_;
    close();
    play_next();
  }
}
