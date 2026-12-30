#pragma once

#include <hackrf.h>
#include <vector>
#include <deque>
#include <mutex>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>
#include "fmdemod.h"
#include "audioout.h"

struct RadioStats {
    uint32_t usb_callbacks_per_sec = 0;
    double   throughput_mb_sec = 0.0;
    uint32_t bursts_per_sec = 0;
    size_t   queue_size = 0;
    float    dc_i = 0.0f;
    float    dc_q = 0.0f;
};

class HackRfDevice {
public:
    HackRfDevice();
    ~HackRfDevice();

    bool Start(uint64_t freq_hz, uint32_t sample_rate_hz, uint32_t lna_gain, uint32_t vga_gain, std::string& err_msg);
    void Stop();

    bool IsRunning() const { return m_running; }

    bool SetFreq(uint64_t freq_hz);
    bool SetGain(uint32_t lna_gain, uint32_t vga_gain);
    void SetTriggerThreshold(int threshold) { m_threshold = threshold; }

    // Забрать следующий пойманный всплеск из очереди (или последний срез, если эфир тихий)
    bool PopPacket(std::vector<int8_t>& out_samples, bool& is_triggered);

    // Получить актуальную статистику потока за последнюю секунду
    RadioStats GetStats();

    void GetAudioWave(std::vector<float>& out_audio);

private:
    hackrf_device* m_dev = nullptr;
    bool m_initialized = false;
    std::atomic<bool> m_running{false};
    std::atomic<int> m_threshold{32}; // Порог срабатывания по амплитуде (после вычитания DC)

    std::mutex m_mutex;
    std::deque<std::vector<int8_t>> m_packet_queue;
    std::vector<int8_t> m_fallback_slice;

    // Счётчики для расчёта статистики раз в секунду
    std::chrono::steady_clock::time_point m_last_stat_time;
    uint32_t m_cb_counter = 0;
    uint64_t m_bytes_counter = 0;
    uint32_t m_burst_counter = 0;
    RadioStats m_current_stats;

    FmDemod m_fm_demod;
    std::vector<float> m_audio_ring;
    static constexpr size_t AUDIO_WAVE_LEN = 1024;
    AudioOut m_audio_out;

    static int RxCallback(hackrf_transfer* transfer);
    void HandleTransfer(const int8_t* data, int length);
};
