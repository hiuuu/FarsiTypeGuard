#pragma once

#include <windows.h>
#include <mmsystem.h>
#include <cstdint>
#include <vector>

namespace ftg::overlay {

/// Synthesizes ultra-short (30ms), pleasant sine-envelope micro-tones in memory via Win32 waveOut.
class AudioCue {
public:
    AudioCue() = default;
    ~AudioCue();

    AudioCue(const AudioCue&) = delete;
    AudioCue& operator=(const AudioCue&) = delete;

    void Configure(bool enabled, double volume);
    void PlayForLanguage(bool isPersian);
    void Shutdown();

private:
    void RebuildBuffers();
    static std::vector<int16_t> SynthesizeTone(double freqHz, double harmonicHz, int durationMs, double volume);
    bool EnsureDeviceOpen();

    bool m_enabled = true;
    double m_volume = 0.25;
    HWAVEOUT m_waveOut = nullptr;
    WAVEHDR m_hdr{};
    std::vector<int16_t> m_faPcm;
    std::vector<int16_t> m_enPcm;
    std::vector<int16_t> m_activeCopy;
};

} // namespace ftg::overlay
