#pragma once

#include <windows.h>
#include <mmsystem.h>
#include <vector>
#include <cstdint>

class AudioOut {
public:
    AudioOut();
    ~AudioOut();

    bool Start(uint32_t sample_rate_hz = 50000);
    void Stop();

    // Отправка пачки нормализованных сэмплов [-1.0 .. +1.0] в звуковую карту
    void PushSamples(const std::vector<float>& samples, float volume = 0.6f);

private:
    static constexpr int NUM_BUFFERS = 16;       // Пул буферов (защита от щелчков)
    static constexpr size_t BUFFER_SAMPLES = 2048; // ~41 мс на один буфер при 50 кГц

    HWAVEOUT m_hWaveOut = nullptr;
    bool m_running = false;

    WAVEHDR m_headers[NUM_BUFFERS]{};
    std::vector<int16_t> m_buffers[NUM_BUFFERS];
    int m_next_buf = 0;

    std::vector<int16_t> m_accum; // Накопитель до размера BUFFER_SAMPLES

    void FlushBlock();
};
