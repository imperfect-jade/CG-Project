#define DR_MP3_IMPLEMENTATION
#include "music.hpp"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <iomanip>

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
  const int stride = music.decoder_.channels * sizeof(drmp3_int16);
  const int frames = bytes / stride;
  const auto read = drmp3_read_pcm_frames_s16(&music.decoder_,frames,reinterpret_cast<drmp3_int16*>(buffer));
  const auto used = read * stride;
  std::memset(buffer + used,0,bytes-used);
  if (read == 0) music.ended_ = true;
}

void Music::play_next() {
  if (tracks_.empty()) { status_ = "NO MP3 FILES"; return; }
  if (!(SDL_WasInit(SDL_INIT_AUDIO) & SDL_INIT_AUDIO) && SDL_InitSubSystem(SDL_INIT_AUDIO)!=0) {
    SDL_Log("Music: %s",SDL_GetError());
    status_ = "AUDIO UNAVAILABLE";
    return;
  }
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
    SDL_AudioSpec spec{};
    spec.freq = decoder_.sampleRate;
    spec.channels = static_cast<Uint8>(decoder_.channels);
    spec.format = AUDIO_S16SYS;
    spec.samples = 1024;
    spec.callback = fill;
    spec.userdata = this;
    device_ = SDL_OpenAudioDevice(nullptr,0,&spec,nullptr,0);
    if (!device_) {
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
    drmp3_uninit(&decoder_);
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
