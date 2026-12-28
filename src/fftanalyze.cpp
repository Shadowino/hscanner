#include "fftanalyze.h"
#include <cmath>
#include <algorithm>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

FftAnalyze::FftAnalyze(size_t fft_size) : m_size(fft_size) {
    m_in = fftwf_alloc_complex(m_size);
    m_out = fftwf_alloc_complex(m_size);
    m_plan = fftwf_plan_dft_1d((int)m_size, m_in, m_out, FFTW_FORWARD, FFTW_ESTIMATE);

    // Предрасчёт окна Ханна
    m_window.resize(m_size);
    for (size_t i = 0; i < m_size; ++i) {
        m_window[i] = 0.5f * (1.0f - std::cos(2.0f * (float)M_PI * i / (m_size - 1)));
    }
}

FftAnalyze::~FftAnalyze() {
    if (m_plan) fftwf_destroy_plan(m_plan);
    if (m_in) fftwf_free(m_in);
    if (m_out) fftwf_free(m_out);
}

void FftAnalyze::Compute(const std::vector<int8_t>& iq_data, std::vector<float>& out_db) {
    out_db.assign(m_size, -100.0f);

    size_t available_pairs = iq_data.size() / 2;
    size_t count = std::min(available_pairs, m_size);

    // Заполняем входной массив FFTW, нормализуя int8 [-128..127] к [-1.0..1.0] + окно
    for (size_t i = 0; i < count; ++i) {
        float I = (iq_data[i * 2] / 128.0f) * m_window[i];
        float Q = (iq_data[i * 2 + 1] / 128.0f) * m_window[i];
        m_in[i][0] = I;
        m_in[i][1] = Q;
    }
    // Добиваем нулями (zero-padding), если сэмплов пришло меньше размера БПФ
    for (size_t i = count; i < m_size; ++i) {
        m_in[i][0] = 0.0f;
        m_in[i][1] = 0.0f;
    }

    fftwf_execute(m_plan);

    // Считаем магнитуду в дБ и сразу делаем FFT shift (центр спектра в середину массива)
    const size_t half = m_size / 2;
    const float norm_factor = (float)m_size * 0.5f; // Компенсация размера БПФ и окна Ханна

    for (size_t i = 0; i < m_size; ++i) {
        // Индекс со сдвигом: [half .. m_size-1] идут в начало, [0 .. half-1] во вторую половину
        size_t shifted_idx = (i + half) % m_size;

        float re = m_out[shifted_idx][0] / norm_factor;
        float im = m_out[shifted_idx][1] / norm_factor;
        float mag = std::sqrt(re * re + im * im) + 1e-12f; // защита от log10(0)

        out_db[i] = 20.0f * std::log10(mag);
    }
}
