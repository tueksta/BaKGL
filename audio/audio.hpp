#pragma once

#include "com/logger.hpp"
#include "com/strongType.hpp"

#include <SDL2/SDL.h>
#include "SDL_mixer_ext/SDL_mixer_ext.h"

#include <condition_variable>
#include <deque>
#include <queue>
#include <stack>
#include <thread>
#include <variant>
#include <memory>
#include <mutex>
#include <unordered_map>

namespace AudioA {

static constexpr auto MIN_SOUND = 1;
static constexpr auto MAX_SOUND = 134;
static constexpr auto MIN_SONG = 1001;
static constexpr auto MAX_SONG = 1063;
using SoundIndex = Bounded<StrongType<unsigned, struct SoundIndexTag>, MIN_SOUND, MAX_SOUND>;
using MusicIndex = Bounded<StrongType<unsigned, struct MusicIndexTag>, MIN_SONG, MAX_SONG>;

static constexpr auto PUZZLE_CHEST_THEME = MusicIndex{1003};
static constexpr auto BAD_BARD  = MusicIndex{1008};
static constexpr auto POOR_BARD = MusicIndex{1040};
static constexpr auto GOOD_BARD = MusicIndex{1039};
static constexpr auto BEST_BARD = MusicIndex{1007};

enum class MidiPlayer
{
    ADLMIDI = 0,
    OPNMIDI = 1,
    FluidSynth = 2
};

MidiPlayer StringToMidiPlayer(std::string_view);

class IAudioManager
{
public:
    virtual void ChangeMusicTrack(MusicIndex) = 0;
    virtual void PopTrack() = 0;
    virtual void PauseMusicTrack() = 0;
    virtual void PlayMusicTrack() = 0;
    virtual void StopMusicTrack() = 0;
    virtual void PlaySound(SoundIndex) = 0;
    virtual void SwitchMidiPlayer(MidiPlayer) = 0;
    // Player preferences; take effect immediately
    virtual void SetSoundEnabled(bool) = 0;
    virtual void SetMusicEnabled(bool) = 0;
    // The waterfalls' roar, looping: volume 0 (silent) to 1, pan -1 (left)
    // to 1 (right)
    virtual void SetWaterfall(float volume, float pan) = 0;

    virtual ~IAudioManager() {}
};

class NullAudioManager : public IAudioManager
{
public:
    void ChangeMusicTrack(MusicIndex) override {}
    void PopTrack() override {}
    void PauseMusicTrack() override {}
    void PlayMusicTrack() override {}
    void StopMusicTrack() override {}
    void PlaySound(SoundIndex) override {}
    void SwitchMidiPlayer(MidiPlayer) override {}
    void SetSoundEnabled(bool) override {}
    void SetMusicEnabled(bool) override {}
    void SetWaterfall(float, float) override {}
};

class AudioManagerProvider
{
public:
    static AudioManagerProvider& Get();
    IAudioManager& GetAudioManager();
    static void SetAudioManager(std::unique_ptr<IAudioManager>&&);
private:
    AudioManagerProvider();

    std::unique_ptr<IAudioManager> mAudioManager;
};

IAudioManager& GetAudioManager();

struct CommandPlaySound
{
    SoundIndex sound;
};

struct CommandChangeTrack
{
    MusicIndex music;
};

struct CommandPopTrack {};
struct CommandStopTrack {};

struct CommandSwitchPlayer
{
    MidiPlayer player;
};

struct CommandSoundFinished
{
    Mix_Music* music;
};

struct CommandShutdown {};

struct CommandSetWaterfall
{
    float volume;
    float pan;
};

struct CommandSetSoundEnabled
{
    bool enabled;
};

struct CommandSetMusicEnabled
{
    bool enabled;
};

using Command = std::variant<
    CommandPlaySound,
    CommandChangeTrack,
    CommandPopTrack,
    CommandStopTrack,
    CommandSwitchPlayer,
    CommandSoundFinished,
    CommandShutdown,
    CommandSetSoundEnabled,
    CommandSetMusicEnabled,
    CommandSetWaterfall>;

class AudioManager : public IAudioManager
{
    static constexpr auto sAudioRate{MIX_DEFAULT_FREQUENCY};
    static constexpr auto sAudioFormat{MIX_DEFAULT_FORMAT};
    static constexpr auto sAudioChannels{MIX_DEFAULT_CHANNELS};
    static constexpr auto sAudioBuffers{4096};
    static constexpr auto sAudioVolume{MIX_MAX_VOLUME};
    static constexpr auto sMusicTempo{0.9};
    static constexpr auto sFadeOutTime{1500};
    // Milliseconds over which sounds fade out when sound is turned off
    static constexpr auto sSoundOffFade{300};

    using Sound = std::variant<Mix_Music*, Mix_Chunk*>;
public:
    AudioManager();

    static AudioManager& Get();
    static void Set(AudioManager*);

    void ChangeMusicTrack(MusicIndex) override;
    void PopTrack() override;
    void PauseMusicTrack() override {}
    void PlayMusicTrack() override {}
    void StopMusicTrack() override;

    void PlaySound(SoundIndex) override;

    void SwitchMidiPlayer(MidiPlayer) override;

    void SetSoundEnabled(bool) override;
    void SetMusicEnabled(bool) override;
    void SetWaterfall(float volume, float pan) override;

    ~AudioManager();
private:
    void EnqueueCommand(Command cmd);

    void AudioLoop();

    void DoPlaySound(SoundIndex);
    void DoChangeTrack(MusicIndex);
    void DoPopTrack();
    void DoStopTrack();
    void DoSwitchPlayer(MidiPlayer);
    void DoSoundFinished(Mix_Music*);
    void DoShutdown();
    void DoSetSoundEnabled(bool);
    void DoSetMusicEnabled(bool);
    void DoSetWaterfall(float volume, float pan);
    // From <overrides>/sounds/waterfall.ogg|flac|wav|mp3 (its end blended
    // into its start so it loops smoothly), else generated
    Mix_Chunk* LoadWaterfall();

    void PlayTrack(Mix_Music* music);
    void PlaySoundImpl(SoundIndex);

    Mix_Music* LoadSound(unsigned index);
    Sound GetSound(SoundIndex);

    Mix_Music* GetMusic(MusicIndex);

    static void SoundFinishedHook(Mix_Music*, void*);

    void ClearSounds();

    Mix_Music* mCurrentMusicTrack{nullptr};
    std::stack<Mix_Music*> mMusicStack{};
    std::queue<SoundIndex> mPendingSounds{};
    bool mSoundPlaying{};
    Mix_Music* mCurrentSound{nullptr};

    // Only touched on the audio thread. While music is disabled the
    // track stack is still kept up to date, so the right track starts
    // again when music is enabled.
    bool mSoundEnabled{true};
    bool mMusicEnabled{true};

    std::unordered_map<SoundIndex, Sound> mSoundData{};

    // The waterfalls' roar loops on a channel of its own
    static constexpr int sWaterfallChannel = 0;
    Mix_Chunk* mWaterfall{nullptr};
    bool mWaterfallPlaying{false};
    std::unordered_map<MusicIndex, Mix_Music*> mMusicData{};

    std::deque<Command> mCommandQueue{};
    std::mutex mCommandMutex{};
    std::condition_variable mCommandCv{};

    const Logging::Logger& mLogger;
    std::thread mAudioThread;
    static AudioManager* sStaticAudioManager;

};

}
