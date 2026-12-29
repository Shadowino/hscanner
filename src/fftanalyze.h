#pragma once

#include <fftw3.h>
#include <vector>
#include <string>
#include <cstdint>
#include <cstddef>

struct PacketSignature {
    std::string label = "Unknown";
    float ocu_score = 0.0f;   // Корреляция на сдвиге 66.67 мкс (OcuSync / LTE)
    float wifi_score = 0.0f;  // Корреляция на сдвиге 3.2 мкс (Wi-Fi)
    float peak_snr_db = 0.0f; // Превышение пика над шумовой полкой
};

class FftAnalyze {
public:
    explicit FftAnalyze(size_t fft_size = 1024);
    ~FftAnalyze();

    FftAnalyze(const FftAnalyze&) = delete;
    FftAnalyze& operator=(const FftAnalyze&) = delete;

    void Compute(const std::vector<int8_t>& iq_data, std::vector<float>& out_db);

    // Классификация пойманного I/Q пакета по структуре OFDM
    PacketSignature AnalyzeSignature(const std::vector<int8_t>& iq_data, uint32_t sample_rate_hz = 20000000);

    size_t GetSize() const { return m_size; }

private:
    size_t m_size;
    fftwf_complex* m_in = nullptr;
    fftwf_complex* m_out = nullptr;
    fftwf_plan m_plan = nullptr;
    std::vector<float> m_window;

    static float CalcDelayCorrelation(const std::vector<int8_t>& iq_data, size_t delay_samples);
};
