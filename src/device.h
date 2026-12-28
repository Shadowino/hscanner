#pragma once

#include <hackrf.h>
#include <vector>
#include <mutex>
#include <cstdint>
#include <string>

class HackRfDevice {
public:
    HackRfDevice();
    ~HackRfDevice();

    // Открытие и запуск приёма
    bool Start(uint64_t freq_hz, uint32_t sample_rate_hz, uint32_t lna_gain, uint32_t vga_gain, std::string& err_msg);
    void Stop();

    bool IsRunning() const { return m_running; }

    // Изменение параметров на лету
    bool SetFreq(uint64_t freq_hz);
    bool SetGain(uint32_t lna_gain, uint32_t vga_gain);

    // Забрать последний срез I/Q данных (в байтах: I0, Q0, I1, Q1...)
    bool GetLatestSamples(std::vector<int8_t>& out_samples, size_t max_bytes = 4096);

private:
    hackrf_device* m_dev = nullptr;
    bool m_initialized = false;
    bool m_running = false;

    std::mutex m_mutex;
    std::vector<int8_t> m_buffer;

    static int RxCallback(hackrf_transfer* transfer);
    void HandleTransfer(const int8_t* data, int length);
};
