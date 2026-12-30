#include "fmdemod.h"
#include <cmath>
#include <algorithm>

FmDemod::FmDemod() {
    Configure(1000000, 48000);
}

void FmDemod::Configure(uint32_t sample_rate_hz, uint32_t target_audio_hz) {
    if (sample_rate_hz < 100000) sample_rate_hz = 100000;
    if (target_audio_hz < 8000) target_audio_hz = 8000;

    // 1. Первая ступень: приводим к ~250 кГц (ширина канала WFM)
    m_decim1 = std::max(1, (int)std::lround((double)sample_rate_hz / 250000.0));
    double mid_rate = (double)sample_rate_hz / m_decim1;

    // 2. Вторая ступень: приводим к целевой частоте звука (~48-50 кГц)
    m_decim2 = std::max(1, (int)std::lround(mid_rate / (double)target_audio_hz));
    m_actual_audio_hz = (uint32_t)std::lround(mid_rate / m_decim2);

    // 3. Нормировка девиации +-75 кГц в диапазон [-1.0 .. +1.0]
    // Максимальный сдвиг фазы за такт mid_rate равен 2 * PI * 75000 / mid_rate
    const double max_dev_rad = 2.0 * 3.14159265358979323846 * 75000.0 / mid_rate;
    m_fm_gain = (max_dev_rad > 0.01) ? (float)(1.0 / max_dev_rad) : 1.0f;

    // 4. Коэффициент De-emphasis (50 мкс для Европы/России)
    double dt = 1.0 / (double)m_actual_audio_hz;
    const double tau = 50e-6;
    m_alpha_deemph = (float)(dt / (tau + dt));

    Reset();
}

void FmDemod::Reset() {
    m_sum_i = 0;
    m_sum_q = 0;
    m_decim1_cnt = 0;
    m_prev_i = 0.0f;
    m_prev_q = 0.0f;
    m_sum_fm = 0.0f;
    m_decim2_cnt = 0;
    m_deemph_state = 0.0f;
    m_audio_dc = 0.0f;
}

void FmDemod::Process(const int8_t* iq_data, size_t length_bytes, int8_t dc_i, int8_t dc_q, std::vector<float>& out_audio) {
    size_t num_pairs = length_bytes / 2;
    for (size_t n = 0; n < num_pairs; ++n) {
        m_sum_i += (int32_t)iq_data[n * 2] - (int32_t)dc_i;
        m_sum_q += (int32_t)iq_data[n * 2 + 1] - (int32_t)dc_q;
        m_decim1_cnt++;

        if (m_decim1_cnt >= m_decim1) {
            float curr_i = (float)m_sum_i;
            float curr_q = (float)m_sum_q;
            m_sum_i = 0;
            m_sum_q = 0;
            m_decim1_cnt = 0;

            float dot   = curr_i * m_prev_i + curr_q * m_prev_q;
            float cross = curr_q * m_prev_i - curr_i * m_prev_q;
            m_prev_i = curr_i;
            m_prev_q = curr_q;

            float fm_raw = (dot != 0.0f || cross != 0.0f) ? std::atan2(cross, dot) : 0.0f;

            m_sum_fm += fm_raw;
            m_decim2_cnt++;

            if (m_decim2_cnt >= m_decim2) {
                float audio_raw = (m_sum_fm / (float)m_decim2) * m_fm_gain;
                m_sum_fm = 0.0f;
                m_decim2_cnt = 0;

                // Подавление постоянной составляющей (адаптировано под ~48-50 кГц)
                m_audio_dc = m_audio_dc * 0.998f + audio_raw * 0.002f;
                float centered = audio_raw - m_audio_dc;

                // De-emphasis фильтр 50 мкс
                m_deemph_state += m_alpha_deemph * (centered - m_deemph_state);

                float normalized = std::clamp(m_deemph_state, -1.0f, 1.0f);
                out_audio.push_back(normalized);
            }
        }
    }
}
