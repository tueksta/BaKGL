#include "audio/audio.hpp"

#include "bak/soundStore.hpp"

#include "com/path.hpp"
#include "com/visit.hpp"

#include "audio/loop.hpp"

#include "SDL_mixer.h"

#include <cmath>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <utility>

namespace AudioA {

MidiPlayer StringToMidiPlayer(std::string_view player)
{
    if (player == "ADLMIDI")
    {
        return MidiPlayer::ADLMIDI;
    }
    else if (player == "OPNMIDI")
    {
        return MidiPlayer::OPNMIDI;
    }
    else if (player == "FluidSynth")
    {
        return MidiPlayer::FluidSynth;
    }
    else
    {
        Logging::LogError(__FUNCTION__) << "Not a valid midi player (" << player << ") valid options are: ADLMIDI, OPNMIDI, FluidSynth, defaulting to ADLMIDI\n";
        return MidiPlayer::ADLMIDI;
    }
}

AudioManagerProvider::AudioManagerProvider()
:
    mAudioManager{std::make_unique<NullAudioManager>()}
{
}

AudioManagerProvider& AudioManagerProvider::Get()
{
    static AudioManagerProvider provider{};
    return provider;
}

IAudioManager& AudioManagerProvider::GetAudioManager()
{
    assert(mAudioManager);
    return *mAudioManager;
}

void AudioManagerProvider::SetAudioManager(std::unique_ptr<IAudioManager>&& manager)
{
    Get().mAudioManager = std::move(manager);
}

IAudioManager& GetAudioManager()
{
    return AudioManagerProvider::Get().GetAudioManager();
}

AudioManager::AudioManager()
:
    mLogger{Logging::LogState::GetLogger("AudioManager")}
{
    if (SDL_Init(SDL_INIT_AUDIO) < 0)
    {
        mLogger.Error() << "Couldn't initialize SDL: "
            << SDL_GetError() << std::endl;
    }

    if (Mix_OpenAudio(sAudioRate, sAudioFormat, sAudioChannels, sAudioBuffers) < 0)
    {
        mLogger.Error() << "Couldn't initialize SDL: "
            << SDL_GetError() << std::endl;
    }

    Mix_VolumeMusic(sAudioVolume);
    Mix_SetMidiPlayer(MIDI_OPNMIDI);
    // (kept for the waterfalls' roar)
    Mix_ReserveChannels(sWaterfallChannel + 1);

    mAudioThread = std::thread{[this]{ AudioLoop(); }};
}

AudioManager& AudioManager::Get()
{
    if (!sStaticAudioManager)
    {
        Logging::LogFatal(__FUNCTION__) << "Audio manager singleton not set" << std::endl;
        throw std::runtime_error("Audio manager singleton not set");
    }
    return *sStaticAudioManager;
}

void AudioManager::Set(AudioManager* audioManager)
{
    sStaticAudioManager = audioManager;
}

void AudioManager::EnqueueCommand(Command cmd)
{
    {
        std::lock_guard<std::mutex> lock(mCommandMutex);
        mCommandQueue.emplace_back(std::move(cmd));
    }
    mCommandCv.notify_one();
}

void AudioManager::AudioLoop()
{
    while (true)
    {
        Command cmd;
        {
            std::unique_lock<std::mutex> lock(mCommandMutex);
            mCommandCv.wait(lock, [this]{ return !mCommandQueue.empty(); });
            cmd = std::move(mCommandQueue.front());
            mCommandQueue.pop_front();
        }

        if (std::holds_alternative<CommandShutdown>(cmd))
        {
            DoShutdown();
            return;
        }

        std::visit(overloaded{
            [this](CommandPlaySound c){ DoPlaySound(c.sound); },
            [this](CommandChangeTrack c){ DoChangeTrack(c.music); },
            [this](CommandPopTrack){ DoPopTrack(); },
            [this](CommandStopTrack){ DoStopTrack(); },
            [this](CommandSwitchPlayer c){ DoSwitchPlayer(c.player); },
            [this](CommandSoundFinished c){ DoSoundFinished(c.music); },
            [this](CommandSetSoundEnabled c){ DoSetSoundEnabled(c.enabled); },
            [this](CommandSetMusicEnabled c){ DoSetMusicEnabled(c.enabled); },
            [this](CommandSetWaterfall c){ DoSetWaterfall(c.volume, c.pan); },
            [](CommandShutdown){}},
            cmd);
    }
}

void AudioManager::DoShutdown()
{
    ClearSounds();
    if (mWaterfall)
    {
        Mix_HaltChannel(sWaterfallChannel);
        Mix_FreeChunk(mWaterfall);
        mWaterfall = nullptr;
    }
    Mix_CloseAudio();
}

void AudioManager::ChangeMusicTrack(MusicIndex musicI)
{
    mLogger.Debug() << "Changing track to: " << musicI << "\n";
    EnqueueCommand(CommandChangeTrack{musicI});
}

void AudioManager::PlayTrack(Mix_Music* music)
{
    if (music == mCurrentMusicTrack)
    {
        return;
    }

    const auto startTime = Mix_GetMusicLoopStartTime(music);

    if (mCurrentMusicTrack && Mix_PlayingMusicStream(mCurrentMusicTrack))
    {
        Mix_CrossFadeMusicStream(mCurrentMusicTrack, music, -1, sFadeOutTime, 0);
    }
    else
    {
        Mix_FadeInMusicStream(music, -1, sFadeOutTime);
    }

    mCurrentMusicTrack = music;
}

void AudioManager::DoChangeTrack(MusicIndex musicI)
{
    if (!mMusicStack.empty())
    {
        mMusicStack.pop();
    }

    auto* music = GetMusic(musicI);
    mMusicStack.push(music);
    mLogger.Debug() << "Changing track to: " << musicI
        << " stack size: " << mMusicStack.size() << "\n";

    if (mMusicEnabled)
    {
        PlayTrack(music);
    }
}

void AudioManager::PopTrack()
{
    EnqueueCommand(CommandPopTrack{});
}

void AudioManager::DoPopTrack()
{
    if (mMusicStack.empty())
    {
        mLogger.Debug() << "Popping music track, stack already empty\n";
        return;
    }

    if (mMusicStack.size() == 1)
    {
        mLogger.Debug() << "Popping music track, stack now empty\n";
        auto* music = mMusicStack.top();
        mMusicStack.pop();
        mCurrentMusicTrack = nullptr;
        if (mMusicEnabled)
        {
            Mix_FadeOutMusicStream(music, sFadeOutTime);
        }
    }
    else
    {
        mLogger.Debug() << "Popping music track, stack size: " << mMusicStack.size() << "\n";
        mMusicStack.pop();
        if (mMusicEnabled)
        {
            PlayTrack(mMusicStack.top());
        }
    }
}

void AudioManager::PlaySound(SoundIndex sound)
{
    mLogger.Debug() << "Queueing sound: " << sound << "\n";
    EnqueueCommand(CommandPlaySound{sound});
}

void AudioManager::DoPlaySound(SoundIndex sound)
{
    if (!mSoundEnabled)
    {
        return;
    }

    if (mSoundPlaying)
    {
        mPendingSounds.emplace(sound);
    }
    else
    {
        PlaySoundImpl(sound);
    }
}

void AudioManager::PlaySoundImpl(SoundIndex sound)
{
    mLogger.Debug()  << "Playing sound: " << sound << "\n";

    std::visit(overloaded{
        [this](Mix_Music* music){
            mCurrentSound = music;
            mSoundPlaying = true;
            Mix_HookMusicStreamFinished(music, &AudioManager::SoundFinishedHook, this);
            Mix_PlayMusicStream(music, 1);
        },
        [](Mix_Chunk* chunk){
            
        }},
        GetSound(sound));
}

void AudioManager::SoundFinishedHook(Mix_Music* music, void* self)
{
    auto* audioManager = static_cast<AudioManager*>(self);
    audioManager->EnqueueCommand(CommandSoundFinished{music});
}

void AudioManager::DoSoundFinished(Mix_Music* music)
{
    if (music != mCurrentSound)
        return;

    mSoundPlaying = false;
    mCurrentSound = nullptr;

    auto it = std::find_if(
        mSoundData.begin(),
        mSoundData.end(),
        [music](const auto& sound)
        {
            return std::holds_alternative<Mix_Music*>(sound.second) 
                && std::get<Mix_Music*>(sound.second) == music;
        });

    if (it != mSoundData.end())
    {
        Mix_FreeMusic(music);
        mSoundData.erase(it);
    }

    if (!mPendingSounds.empty())
    {
        auto sound = mPendingSounds.front();
        mPendingSounds.pop();
        PlaySoundImpl(sound);
    }
}

void AudioManager::DoStopTrack()
{
    if (mCurrentMusicTrack)
    {
        Mix_FadeOutMusicStream(mCurrentMusicTrack, 2000);
        mCurrentMusicTrack = nullptr;
    }
}

void AudioManager::DoSwitchPlayer(MidiPlayer midiPlayer)
{
    ClearSounds();

    switch (midiPlayer)
    {
    case MidiPlayer::ADLMIDI:
        Mix_SetMidiPlayer(MIDI_ADLMIDI);
        break;
    case MidiPlayer::OPNMIDI:
        Mix_SetMidiPlayer(MIDI_OPNMIDI);
        break;
    case MidiPlayer::FluidSynth:
        Mix_SetMidiPlayer(MIDI_Fluidsynth);
        break;
    default:
        std::unreachable();
    }
}

void AudioManager::ClearSounds()
{
    mCurrentMusicTrack = nullptr;
    mPendingSounds = {};

    for (auto& [_, music] : mMusicData)
    {
        Mix_HaltMusicStream(music);
        Mix_FreeMusic(music);
    }
    mMusicData.clear();

    for (auto& [_, sound] : mSoundData)
    {
        std::visit(overloaded{
            [](Mix_Music* music){
                Mix_HaltMusicStream(music);
                Mix_FreeMusic(music);
            },
            [](Mix_Chunk* chunk){
                Mix_FreeChunk(chunk);
            }},
            sound);
    }
    mSoundData.clear();

    while (!mMusicStack.empty()) mMusicStack.pop();

    mSoundPlaying = false;
    mCurrentSound = nullptr;

    {
        std::lock_guard<std::mutex> lock(mCommandMutex);
        std::erase_if(mCommandQueue, [](const Command& c){
            return std::holds_alternative<CommandSoundFinished>(c);
        });
    }
}

void AudioManager::StopMusicTrack()
{
    EnqueueCommand(CommandStopTrack{});
}

// A replacement from the override folder (sounds/<number>.ogg, .flac,
// .wav or .mp3) if there is one, else the game's own sound or music
Mix_Music* AudioManager::LoadSound(unsigned index)
{
    const auto& overrides = Paths::Get().GetModDirectoryPath();
    if (!overrides.empty())
    {
        for (const auto* extension : {".ogg", ".flac", ".wav", ".mp3"})
        {
            const auto path = overrides / "sounds" / (std::to_string(index) + extension);
            if (!std::filesystem::exists(path))
                continue;
            if (auto* replacement = Mix_LoadMUS(path.string().c_str()))
            {
                mLogger.Debug() << "Sound " << index << " replaced by " << path << std::endl;
                return replacement;
            }
            mLogger.Error() << "Cannot load " << path << ": " << Mix_GetError() << std::endl;
        }
    }

    auto& data = BAK::SoundStore::Get().GetSoundData(index);
    ASSERT(data.GetSounds().size() > 0);
    auto* fb = data.GetSounds()[0].GetSamples();
    auto* rwops = SDL_RWFromMem(fb->GetCurrent(), fb->GetSize());
    if (!rwops)
    {
        mLogger.Error() << SDL_GetError() << std::endl;
    }
    Mix_Music* musicData = Mix_LoadMUS_RW(rwops, 0);
    if (!musicData)
    {
        mLogger.Error() << Mix_GetError() << std::endl;
    }

    Mix_SetMusicTempo(musicData, sMusicTempo);
    return musicData;
}

Mix_Music* AudioManager::GetMusic(MusicIndex music)
{
    if (!mMusicData.contains(music))
    {
        mMusicData[music] = LoadSound(music.mValue);
    }

    return mMusicData[music];
}

AudioManager::Sound AudioManager::GetSound(SoundIndex sound)
{
    if (!mSoundData.contains(sound))
    {
        mSoundData[sound] = LoadSound(sound.mValue);
    }

    return mSoundData[sound];
}

void AudioManager::SetSoundEnabled(bool enabled)
{
    EnqueueCommand(CommandSetSoundEnabled{enabled});
}

void AudioManager::SetMusicEnabled(bool enabled)
{
    EnqueueCommand(CommandSetMusicEnabled{enabled});
}

void AudioManager::DoSetSoundEnabled(bool enabled)
{
    mLogger.Debug() << "Sound " << (enabled ? "enabled" : "disabled") << "\n";
    mSoundEnabled = enabled;
    if (!enabled)
    {
        // Fade out what is playing rather than cut it off
        if (mWaterfallPlaying)
        {
            Mix_FadeOutChannel(sWaterfallChannel, sSoundOffFade);
            mWaterfallPlaying = false;
        }
        // Drop queued sounds and fade out the one playing
        mPendingSounds = {};
        if (mCurrentSound)
        {
            Mix_FadeOutMusicStream(mCurrentSound, sSoundOffFade);
        }
        // Don't rely on the finished hook firing after the fade, otherwise
        // later sounds could stay queued behind this one forever
        mSoundPlaying = false;
        mCurrentSound = nullptr;
    }
}

void AudioManager::DoSetMusicEnabled(bool enabled)
{
    if (enabled == mMusicEnabled)
    {
        return;
    }

    mLogger.Debug() << "Music " << (enabled ? "enabled" : "disabled") << "\n";
    mMusicEnabled = enabled;
    if (enabled)
    {
        // Resume whatever should be playing right now
        if (!mMusicStack.empty())
        {
            PlayTrack(mMusicStack.top());
        }
    }
    else if (mCurrentMusicTrack)
    {
        Mix_FadeOutMusicStream(mCurrentMusicTrack, sFadeOutTime);
        mCurrentMusicTrack = nullptr;
    }
}

void AudioManager::SwitchMidiPlayer(MidiPlayer midiPlayer)
{
    EnqueueCommand(CommandSwitchPlayer{midiPlayer});
}

void AudioManager::SetWaterfall(float volume, float pan)
{
    EnqueueCommand(CommandSetWaterfall{volume, pan});
}

void AudioManager::DoSetWaterfall(float volume, float pan)
{
    if (volume <= 0.0f || !mSoundEnabled)
    {
        if (mWaterfallPlaying)
        {
            Mix_HaltChannel(sWaterfallChannel);
            mWaterfallPlaying = false;
        }
        return;
    }
    if (!mWaterfall) mWaterfall = LoadWaterfall();
    if (!mWaterfall) return;
    Mix_Volume(sWaterfallChannel, static_cast<int>(std::lround(std::min(volume, 1.0f) * MIX_MAX_VOLUME)));
    const auto [left, right] = PanGains(pan);
    Mix_SetPanning(sWaterfallChannel, left, right);
    if (!mWaterfallPlaying)
    {
        if (Mix_PlayChannel(sWaterfallChannel, mWaterfall, -1) < 0)
        {
            mLogger.Error() << "Cannot play the waterfall: " << Mix_GetError() << std::endl;
            return;
        }
        mWaterfallPlaying = true;
    }
}

Mix_Chunk* AudioManager::LoadWaterfall()
{
    const auto& overrides = Paths::Get().GetModDirectoryPath();
    if (!overrides.empty())
    {
        for (const auto* extension : {".ogg", ".flac", ".wav", ".mp3"})
        {
            const auto path = overrides / "sounds" / (std::string{"waterfall"} + extension);
            if (!std::filesystem::exists(path))
                continue;
            auto* chunk = Mix_LoadWAV(path.string().c_str());
            if (!chunk)
            {
                mLogger.Error() << "Cannot load " << path << ": " << Mix_GetError() << std::endl;
                continue;
            }
            // Blend its last half second into its start (in the device's
            // sample format, which the chunk is converted to)
            int rate{};
            Uint16 format{};
            int channels{};
            Mix_QuerySpec(&rate, &format, &channels);
            const auto Blend = [&]<typename Sample>(Sample){
                std::vector<Sample> samples(chunk->alen / sizeof(Sample));
                std::memcpy(samples.data(), chunk->abuf, samples.size() * sizeof(Sample));
                CrossfadeLoop(samples, static_cast<unsigned>(channels), static_cast<std::size_t>(rate / 2));
                std::memcpy(chunk->abuf, samples.data(), samples.size() * sizeof(Sample));
                chunk->alen = static_cast<Uint32>(samples.size() * sizeof(Sample));
            };
            if (format == AUDIO_S16SYS) Blend(std::int16_t{});
            else if (format == AUDIO_F32SYS) Blend(float{});
            mLogger.Info() << "Waterfall sound from " << path << std::endl;
            return chunk;
        }
    }

    // Generated: 8 s of roar, as a 16 bit stereo WAV file in memory (the
    // mixer converts it to the device's format)
    constexpr unsigned rate = 44100;
    const auto samples = WaterfallRoar(rate, 8.0f);
    const auto dataBytes = static_cast<std::uint32_t>(samples.size() * sizeof(std::int16_t));
    std::vector<std::uint8_t> wav{};
    const auto Put = [&](std::uint32_t value, unsigned bytes){
        for (unsigned i = 0; i < bytes; i++) wav.push_back(static_cast<std::uint8_t>(value >> (8 * i))); };
    const auto Tag = [&](const char* tag){ wav.insert(wav.end(), tag, tag + 4); };
    Tag("RIFF"); Put(36 + dataBytes, 4); Tag("WAVE");
    Tag("fmt "); Put(16, 4); Put(1, 2); Put(2, 2); Put(rate, 4); Put(rate * 4, 4); Put(4, 2); Put(16, 2);
    Tag("data"); Put(dataBytes, 4);
    const auto* bytes = reinterpret_cast<const std::uint8_t*>(samples.data());
    wav.insert(wav.end(), bytes, bytes + dataBytes);
    auto* chunk = Mix_LoadWAV_RW(SDL_RWFromConstMem(wav.data(), static_cast<int>(wav.size())), 1);
    if (!chunk)
        mLogger.Error() << "Cannot make the waterfall sound: " << Mix_GetError() << std::endl;
    return chunk;
}

AudioManager::~AudioManager()
{
    EnqueueCommand(CommandShutdown{});
    mAudioThread.join();
    SDL_Quit();
}

AudioManager* AudioManager::sStaticAudioManager{nullptr};

}
