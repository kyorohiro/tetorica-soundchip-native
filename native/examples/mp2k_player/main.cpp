// SPDX-License-Identifier: BSD-3-Clause
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <cstdlib>
#include <json/json.h>
#include <tetorica/mp2k_tracks.h>
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;
using JsonValue = Json::Value;
using Tracks = std::unique_ptr<mp2k_tracks, decltype(&mp2k_tracks_destroy)>;
using Sequence = std::unique_ptr<mp2k_sequence, decltype(&mp2k_sequence_destroy)>;

static void require(bool ok, const std::string &message) {
    if (!ok) throw std::runtime_error(message);
}
static unsigned number(const JsonValue &v, unsigned maximum = UINT32_MAX) {
    require(v.isUInt() && v.asUInt() <= maximum, "Invalid unsigned manifest value");
    return v.asUInt();
}
static fs::path member(const fs::path &dir, const JsonValue &v) {
    require(v.isString(), "Missing bundle path");
    fs::path path = fs::canonical(dir / v.asString());
    auto rel = path.lexically_relative(dir);
    require(!rel.empty() && *rel.begin() != ".." && fs::is_regular_file(path), "Expected file inside bundle");
    return path;
}
static JsonValue json(const fs::path &path) {
    std::ifstream f(path);
    JsonValue result;
    f >> result;
    require(number(result["version"]) == 1, "Unsupported manifest version");
    return result;
}
static Bytes read(const fs::path &path) {
    std::ifstream f(path, std::ios::binary);
    require(bool(f), "Cannot read " + path.string());
    return Bytes(std::istreambuf_iterator<char>(f), {});
}
template<size_t N> static std::array<uint8_t,N> table(const JsonValue &v, unsigned max) {
    require(v.isArray() && v.size()==N, "Invalid instrument table length");
    std::array<uint8_t,N> result{};
    for (unsigned i=0;i<N;i++) result[i]=number(v[i],max);
    return result;
}

class Player {
    static constexpr unsigned hostRate=48000;
    std::map<fs::path,Bytes> pcm;
    Tracks tracks{nullptr,mp2k_tracks_destroy};
    Sequence bgm{nullptr,mp2k_sequence_destroy},effect{nullptr,mp2k_sequence_destroy};
    bool triggered=false;
    unsigned frames=0;
    static constexpr uint64_t clockHz=16777216;
    static constexpr uint64_t clocksPerUpdate=280896;
    uint64_t remainder=0;
    int8_t heldA=0,heldB=0;

    void program(const fs::path &dir,unsigned group,const JsonValue &v) {
        auto *p=tracks.get();
        unsigned id=number(v["program"],127);
        auto type=v["type"].asString();
        int ok=0;
        if (type=="key-split" || type=="drum-kit") {
            auto map=table<128>(v["map"],255);
            if (type=="key-split") ok=mp2k_tracks_group_key_split(p,group,id,map.data());
            else {
                auto pitches=table<128>(v["pitches"],127),pan=table<128>(v["pan"],255);
                ok=mp2k_tracks_group_drum_kit_pcm_pan(p,group,id,map.data(),pitches.data(),pan.data());
            }
        } else {
            const auto &env=v["adsr"];
            unsigned a=number(env["attack"]),d=number(env["decay"]),s=number(env["sustain"]),r=number(env["release"]);
            if (type=="pcm") {
                auto path=member(dir,v["file"]);
                auto [it,inserted]=pcm.try_emplace(path);
                if (inserted) it->second=read(path);
                unsigned len=number(v["length"]);
                require(len && it->second.size()==uint64_t(len)+1,"Invalid PCM length");
                unsigned loop=v["loopStart"].isNull()?MP2K_PCM_ONESHOT:number(v["loopStart"]);
                auto *data=reinterpret_cast<const int8_t*>(it->second.data());
                auto mode=v["playbackRate"].asString();
                if (mode=="fixed") ok=mp2k_tracks_group_pcm_program(p,group,id,data,len,loop,a,d,s,r);
                if (mode=="pitched") ok=mp2k_tracks_group_pitched_pcm_program(p,group,id,data,len,loop,
                    number(v["rate1024"]),number(v["rootKey"],127),a,d,s,r);
            } else if (type=="square1") ok=mp2k_tracks_group_square1_program(p,group,id,number(v["duty"]),number(v["sweep"]),a,d,s,r);
            else if (type=="square2") ok=mp2k_tracks_group_psg_program(p,group,id,2,number(v["duty"]),a,d,s,r);
            else if (type=="noise") ok=mp2k_tracks_group_psg_program(p,group,id,4,number(v["width"]),a,d,s,r);
            else if (type=="wave") {
                auto points=table<32>(v["points"],15);
                uint8_t packed[16];
                for (unsigned i=0;i<16;i++) packed[i]=16*points[2*i]+points[2*i+1];
                ok=mp2k_tracks_group_wave_program(p,group,id,1+group*128+id,packed,a,d,s,r);
            }
        }
        require(ok,"Invalid "+type+" program "+std::to_string(id));
    }

    void load(const fs::path &path,const JsonValue &manifest,unsigned slot,unsigned group,unsigned voices) {
        auto dir=path.parent_path();
        unsigned length=number(manifest["updateFrames"],704);
        require(length>0,"Empty mixer update");
        if (!tracks) {
            frames=length;
            tracks.reset(mp2k_tracks_create(0,frames,hostRate,voices));
        }
        require(length==frames && tracks && mp2k_tracks_player_set_group(tracks.get(),slot,group),"Incompatible player settings");
        require(manifest["programs"].isArray(),"Missing programs");
        for (const auto &v:manifest["programs"]) program(dir,group,v);
        auto raw=read(member(dir,manifest["score"]));
        require(raw.size()%12==0,"Truncated score");
        std::vector<mp2k_event> events;
        for (size_t i=0;i<raw.size();i+=12) {
            uint32_t tick=raw[i] | uint32_t(raw[i+1])<<8 | uint32_t(raw[i+2])<<16 | uint32_t(raw[i+3])<<24;
            events.push_back({tick,raw[i+4],raw[i+5],raw[i+6],raw[i+7],raw[i+8],{raw[i+9],raw[i+10],raw[i+11]}});
        }
        auto &seq=slot?effect:bgm;
        seq.reset(mp2k_sequence_create(tracks.get(),slot,number(manifest["initialTempo"],255),events.data(),events.size()));
        require(bool(seq),"Invalid native score");
        if (manifest.isMember("loop")) {
            const auto &loop=manifest["loop"];
            auto first=number(loop["firstRow"]);
            const auto &values=loop["fractions"];
            require(first<events.size() && values.isArray() && values.size()==events.size()-first &&
                loop["denominator"].isUInt64() && loop["remainder"].isUInt64(),"Invalid loop timing");
            std::vector<uint64_t> fractions;
            for (const auto &v:values) {
                require(v.isUInt64(),"Invalid loop fraction");
                fractions.push_back(v.asUInt64());
            }
            require(mp2k_sequence_set_loop(seq.get(),first,number(loop["whole"]),loop["remainder"].asUInt64(),
                loop["denominator"].asUInt64(),fractions.data(),fractions.size()),"Invalid score loop");
        }
    }
public:
    explicit Player(const fs::path &dir) {
        const bool paired=fs::exists(dir/"players.json");
        auto root=member(dir,paired?"players.json":"voice-group.json");
        auto manifest=json(root);
        unsigned voices=number(manifest.get("pcmVoices",12),12);
        require(voices>0,"Expected 1-12 PCM voices");
        if (paired) {
            const auto &players=manifest["players"];
            require(players.isArray() && players.size()==2,"Expected BGM and effect");
            for (const auto &v:players) {
                unsigned slot=number(v["slot"],1);
                require(v["role"].asString()==(slot?"effect":"bgm") && !(slot?effect:bgm) &&
                    number(v["group"],1)==slot,"Invalid player assignment");
                auto path=member(dir,v["manifest"]);
                load(path,json(path),slot,slot,voices);
            }
        } else load(root,manifest,0,0,voices);
        unsigned master=number(manifest.get("pcmMaster",15),15);
        require(mp2k_tracks_set_pcm_master(tracks.get(),master),"Invalid PCM master");
        unsigned depth=number(manifest.get("reverbDepth",0),127);
        require(mp2k_tracks_set_reverb(tracks.get(),depth),"Unsupported reverb configuration");
    }
    bool hasEffect() const {return bool(effect);}
    void trigger() {
        if (!effect) return;
        mp2k_sequence_restart(effect.get());
        triggered=true;
    }
    std::vector<float> update(std::ostream *fifo=nullptr, std::ostream *psg=nullptr) {
        const uint64_t carry=remainder;
        remainder+=uint64_t(hostRate)*clocksPerUpdate;
        const unsigned n=remainder/clockHz;
        remainder%=clockHz;
        // Count FIFO reads through this host sample, relative to the driver update.
        auto reads=[&](unsigned i) {
            return ((i+1)*clockHz-carry)*frames/(hostRate*clocksPerUpdate);
        };
        std::array<std::array<float,804>,4> stems;
        const unsigned oldRoute=mp2k_tracks_psg_route(tracks.get());
        unsigned lead=0;
        // Raw PSG traces intentionally start at the driver tick. For device output,
        // retain the previous PSG state until the first new FIFO sample is clocked.
        if (!psg) {
            while (lead<n && reads(lead)==0) ++lead;
            mp2k_tracks_psg_render_all(tracks.get(),lead,stems[0].data(),stems[1].data(),stems[2].data(),stems[3].data());
        }
        mp2k_sequence_step(bgm.get());
        if (triggered) mp2k_sequence_step(effect.get());
        uint8_t writes[MP2K_TRACKS_WRITE_BYTES];
        mp2k_tracks_tick_all(tracks.get(),writes);
        std::array<int8_t,704> a,b;
        require(mp2k_tracks_pcm_render(tracks.get(),frames,a.data(),b.data()),"PCM render failed");
        if (fifo) {
            fifo->write(reinterpret_cast<char*>(a.data()),frames);
            fifo->write(reinterpret_cast<char*>(b.data()),frames);
        }
        mp2k_tracks_psg_render_all(tracks.get(),n-lead,stems[0].data()+lead,stems[1].data()+lead,
            stems[2].data()+lead,stems[3].data()+lead);
        unsigned route=mp2k_tracks_psg_route(tracks.get());
        if (psg) {
            psg->put(static_cast<char>(route));
            for (const auto &stem : stems)
                psg->write(reinterpret_cast<const char*>(stem.data()), n*sizeof(float));
        }
        std::vector<float> out(2*n);
        for (unsigned i=0;i<n;i++) {
            const unsigned count=reads(i);
            float left=(count?b[count-1]:heldB)/128.f,right=(count?a[count-1]:heldA)/128.f;
            const unsigned routing=i<lead?oldRoute:route;
            for (unsigned ch=0;ch<4;ch++) {
                if (routing&(16u<<ch)) left+=stems[ch][i]*0.25f;
                if (routing&(1u<<ch)) right+=stems[ch][i]*0.25f;
            }
            out[2*i]=std::clamp(left,-1.f,1.f); out[2*i+1]=std::clamp(right,-1.f,1.f);
        }
        heldA=a[frames-1];heldB=b[frames-1];
        return out;
    }
};

int main(int argc,char **argv) {
    try {
        require(argc>=2,"Usage: mp2k-player FOLDER [--fifo|--psg|--stereo UPDATES [TRIGGER_UPDATE ...]]");
        Player player(fs::canonical(argv[1]));
        if (argc>2) {
            const bool psg=std::string(argv[2])=="--psg";
            const bool stereo=std::string(argv[2])=="--stereo";
            require(argc>=4 && (stereo || psg || std::string(argv[2])=="--fifo"),"Expected --fifo, --psg or --stereo and update count");
#ifdef _WIN32
            _setmode(_fileno(stdout),_O_BINARY);
#endif
            auto count=std::stoul(argv[3]);
            std::set<unsigned long> triggers;
            for (int i=4;i<argc;i++) triggers.insert(std::stoul(argv[i]));
            for (unsigned long i=0;i<count;i++) {
                if (triggers.count(i)) player.trigger();
                auto out=player.update(!stereo && !psg?&std::cout:nullptr,psg?&std::cout:nullptr);
                if (stereo) std::cout.write(reinterpret_cast<const char*>(out.data()),out.size()*sizeof(float));
            }
            return std::cout?0:1;
        }
        SDL_SetMainReady();
        require(SDL_Init(SDL_INIT_AUDIO|SDL_INIT_VIDEO)==0,SDL_GetError());
        std::atexit(SDL_Quit);
        auto title=player.hasEffect()?"MP2K | Enter: play effect | Esc: quit":"MP2K | BGM | Esc: quit";
        auto *window=SDL_CreateWindow(title,SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,520,90,0);
        require(window,SDL_GetError());
        SDL_AudioSpec want{},got{};
        want.freq=48000; want.format=AUDIO_F32SYS; want.channels=2; want.samples=512;
        auto device=SDL_OpenAudioDevice(nullptr,0,&want,&got,0);
        require(device!=0,SDL_GetError());
        SDL_PauseAudioDevice(device,0);
        for (;;) {
            SDL_Event event;
            while (SDL_PollEvent(&event)) {
                if (event.type==SDL_QUIT) return 0;
                if (event.type!=SDL_KEYDOWN || event.key.repeat) continue;
                auto key=event.key.keysym.sym;
                if (key==SDLK_ESCAPE) return 0;
                if (key==SDLK_RETURN || key==SDLK_KP_ENTER) player.trigger();
            }
            if (SDL_GetQueuedAudioSize(device)<2*804*2*sizeof(float)) {
                auto out=player.update();
                require(SDL_QueueAudio(device,out.data(),out.size()*sizeof(float))==0,"Audio queue failed");
            } else SDL_Delay(2);
        }
    } catch (const std::exception &e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
