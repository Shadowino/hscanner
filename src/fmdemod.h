#pragma once

#include <vector>
#include <cstdint>
#include <cstddef>

class FmDemod {
public:
    FmDemod();

    // Настройка коэффициентов под текущую частоту дискретизации HackRF (например, 1000000 или 20000000)
    void Configure(uint32_t sample_rate_hz, uint32_t target_audio_hz = 48000);
    void Reset();

    // Обработка сплошного потока I/Q -> добавление аудио в out_audio
    void Process(const int8_t* iq_data, size_t length_bytes, int8_t dc_i, int8_t dc_q, std::vector<float>& out_audio);

    uint32_t GetActualAudioRate() const { return m_actual_audio_hz; }

private:
    int m_decim1 = 4;
    int m_decim2 = 5;
    float m_fm_gain = 0.53f;
    float m_alpha_deemph = 0.285f;
    uint32_t m_actual_audio_hz = 50000;

    // Состояние первой ступени децимации
    int32_t m_sum_i = 0;
    int32_t m_sum_q = 0;
    int m_decim1_cnt = 0;

    // Предыдущий вектор I/Q для квадратурного дискриминатора
    float m_prev_i = 0.0f;
    float m_prev_q = 0.0f;

    // Состояние второй ступени децимации
    float m_sum_fm = 0.0f;
    int m_decim2_cnt = 0;

    // Фильтры
    float m_deemph_state = 0.0f;
    float m_audio_dc = 0.0f;
};
