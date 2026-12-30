#include "overlay/AudioCue.h"
#include <algorithm>
#include <cmath>

namespace ftg::overlay {

namespace {
constexpr DWORD kSampleRate = 44100;
constexpr double kPi = 3.14159265358979323846;
} // namespace

AudioCue::~AudioCue() {
    Shutdown();
}

void AudioCue::Configure(bool enabled, double volume) {
    m_enabled = enabled;
    const double clamped = std::clamp(volume, 0.0, 1.0);
    if (m_faPcm.empty() || std::abs(clamped - m_volume) > 1e-4) {
        m_volume = clamped;
        RebuildBuffers();
    }
}

std::vector<int16_t> AudioCue::SynthesizeTone(double freqHz, double harmonicHz, int durationMs, double volume) {
    const size_t totalSamples = static_cast<size_t>((kSampleRate * durationMs) / 1000);
    std::vector<int16_t> pcm(totalSamples, 0);
    if (totalSamples < 4) return pcm;

    const double amp = 32767.0 * std::clamp(volume, 0.0, 1.0) * 0.40;
    const size_t fadeSamples = std::min<size_t>(totalSamples / 2, static_cast<size_t>((kSampleRate * 5) / 1000));

    for (size_t i = 0; i < totalSamples; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(kSampleRate);
        // Smooth 5 ms raised-cosine fade-in and 5 ms raised-cosine fade-out envelope (zero click)
        double env = 1.0;
        if (fadeSamples > 0 && i < fadeSamples) {
            const double p = static_cast<double>(i) / static_cast<double>(fadeSamples);
            env = 0.5 * (1.0 - std::cos(kPi * p));
        } else if (fadeSamples > 0 && i >= totalSamples - fadeSamples) {
            const size_t rem = (totalSamples - 1) - i;
            const double p = static_cast<double>(rem) / static_cast<double>(fadeSamples);
            env = 0.5 * (1.0 - std::cos(kPi * p));
        }
        const double wave = 0.85 * std::sin(2.0 * kPi * freqHz * t) +
                            0.15 * std::sin(2.0 * kPi * harmonicHz * t);
        const double sample = amp * env * wave;
        pcm[i] = static_cast<int16_t>(std::clamp(sample, -32767.0, 32767.0));
    }
    return pcm;
}

void AudioCue::RebuildBuffers() {
    // Soft warm lower chime (~440 Hz) for Persian, crisp gentle tick (~740 Hz) for English (30 ms)
    m_faPcm = SynthesizeTone(440.0, 660.0, 30, m_volume);
    m_enPcm = SynthesizeTone(740.0, 1110.0, 30, m_volume);
}

bool AudioCue::EnsureDeviceOpen() {
    if (m_waveOut) return true;
    WAVEFORMATEX wfx{};
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = 1;
    wfx.nSamplesPerSec = kSampleRate;
    wfx.wBitsPerSample = 16;
    wfx.nBlockAlign = 2;
    wfx.nAvgBytesPerSec = kSampleRate * 2;
    return waveOutOpen(&m_waveOut, WAVE_MAPPER, &wfx, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR;
}

void AudioCue::PlayForLanguage(bool isPersian) {
    if (!m_enabled || m_volume <= 0.001) return;
    if (m_faPcm.empty()) RebuildBuffers();
    if (!EnsureDeviceOpen()) return;

    waveOutReset(m_waveOut);
    if (m_hdr.dwFlags & WHDR_PREPARED) {
        waveOutUnprepareHeader(m_waveOut, &m_hdr, sizeof(m_hdr));
    }

    m_activeCopy = isPersian ? m_faPcm : m_enPcm;
    m_hdr = {};
    m_hdr.lpData = reinterpret_cast<LPSTR>(m_activeCopy.data());
    m_hdr.dwBufferLength = static_cast<DWORD>(m_activeCopy.size() * sizeof(int16_t));

    if (waveOutPrepareHeader(m_waveOut, &m_hdr, sizeof(m_hdr)) == MMSYSERR_NOERROR) {
        waveOutWrite(m_waveOut, &m_hdr, sizeof(m_hdr));
    }
}

void AudioCue::Shutdown() {
    if (m_waveOut) {
        waveOutReset(m_waveOut);
        if (m_hdr.dwFlags & WHDR_PREPARED) {
            waveOutUnprepareHeader(m_waveOut, &m_hdr, sizeof(m_hdr));
        }
        waveOutClose(m_waveOut);
        m_waveOut = nullptr;
    }
}

} // namespace ftg::overlay
