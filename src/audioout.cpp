#include "audioout.h"
#include <algorithm>
#include <cstring>

AudioOut::AudioOut() {
    m_accum.reserve(BUFFER_SAMPLES);
}

AudioOut::~AudioOut() {
    Stop();
}

bool AudioOut::Start(uint32_t sample_rate_hz) {
    Stop();

    WAVEFORMATEX wfx{};
    wfx.wFormatTag      = WAVE_FORMAT_PCM;
    wfx.nChannels       = 1; // Моно
    wfx.nSamplesPerSec  = sample_rate_hz;
    wfx.wBitsPerSample  = 16;
    wfx.nBlockAlign     = (wfx.nChannels * wfx.wBitsPerSample) / 8;
    wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;

    if (waveOutOpen(&m_hWaveOut, WAVE_MAPPER, &wfx, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
        m_hWaveOut = nullptr;
        return false;
    }

    for (int i = 0; i < NUM_BUFFERS; ++i) {
        m_buffers[i].assign(BUFFER_SAMPLES, 0);
        std::memset(&m_headers[i], 0, sizeof(WAVEHDR));
        m_headers[i].lpData = reinterpret_cast<LPSTR>(m_buffers[i].data());
        m_headers[i].dwBufferLength = (DWORD)(BUFFER_SAMPLES * sizeof(int16_t));
        waveOutPrepareHeader(m_hWaveOut, &m_headers[i], sizeof(WAVEHDR));
        // Помечаем заголовок как свободный (WHDR_DONE)
        m_headers[i].dwFlags |= WHDR_DONE;
    }

    m_next_buf = 0;
    m_accum.clear();
    m_running = true;
    return true;
}

void AudioOut::Stop() {
    if (!m_running && !m_hWaveOut) return;
    m_running = false;

    if (m_hWaveOut) {
        waveOutReset(m_hWaveOut);
        for (int i = 0; i < NUM_BUFFERS; ++i) {
            if (m_headers[i].dwFlags & WHDR_PREPARED) {
                waveOutUnprepareHeader(m_hWaveOut, &m_headers[i], sizeof(WAVEHDR));
            }
        }
        waveOutClose(m_hWaveOut);
        m_hWaveOut = nullptr;
    }
    m_accum.clear();
}

void AudioOut::PushSamples(const std::vector<float>& samples, float volume) {
    if (!m_running || !m_hWaveOut || samples.empty()) return;

    for (float s : samples) {
        float scaled = std::clamp(s * volume, -1.0f, 1.0f);
        m_accum.push_back(static_cast<int16_t>(scaled * 32767.0f));

        if (m_accum.size() >= BUFFER_SAMPLES) {
            FlushBlock();
        }
    }
}

void AudioOut::FlushBlock() {
    WAVEHDR& hdr = m_headers[m_next_buf];

    // Если все 16 буферов заняты (звуковая карта отстаёт), дропаем блок,
    // чтобы не задерживать приёмный поток HackRF
    if (!(hdr.dwFlags & WHDR_DONE)) {
        m_accum.clear();
        return;
    }

    std::memcpy(m_buffers[m_next_buf].data(), m_accum.data(), BUFFER_SAMPLES * sizeof(int16_t));
    hdr.dwFlags &= ~WHDR_DONE;
    waveOutWrite(m_hWaveOut, &hdr, sizeof(WAVEHDR));

    m_next_buf = (m_next_buf + 1) % NUM_BUFFERS;
    m_accum.clear();
}
