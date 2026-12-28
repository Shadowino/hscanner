#pragma once

#include <fftw3.h>
#include <vector>
#include <cstdint>
#include <cstddef>

class FftAnalyze {
public:
    explicit FftAnalyze(size_t fft_size = 1024);
    ~FftAnalyze();

    // Запрещаем копирование из-за сырых указателей FFTW
    FftAnalyze(const FftAnalyze&) = delete;
    FftAnalyze& operator=(const FftAnalyze&) = delete;

    // Принимает сырые I/Q байты и возвращает спектр в дБ (размером fft_size)
    void Compute(const std::vector<int8_t>& iq_data, std::vector<float>& out_db);

    size_t GetSize() const { return m_size; }

private:
    size_t m_size;
    fftwf_complex* m_in = nullptr;
    fftwf_complex* m_out = nullptr;
    fftwf_plan m_plan = nullptr;
    std::vector<float> m_window;
};
