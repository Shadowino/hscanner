#include "device.h"
#include <cstring>
#include <algorithm>

HackRfDevice::HackRfDevice() {
    if (hackrf_init() == HACKRF_SUCCESS) {
        m_initialized = true;
    }
}

HackRfDevice::~HackRfDevice() {
    Stop();
    if (m_initialized) {
        hackrf_exit();
    }
}

bool HackRfDevice::Start(uint64_t freq_hz, uint32_t sample_rate_hz, uint32_t lna_gain, uint32_t vga_gain, std::string& err_msg) {
    if (m_running) return true;
    if (!m_initialized) {
        err_msg = "Ошибка hackrf_init()";
        return false;
    }

    int res = hackrf_open(&m_dev);
    if (res != HACKRF_SUCCESS || !m_dev) {
        err_msg = std::string("Не удалось открыть HackRF: ") + hackrf_error_name((hackrf_error)res);
        m_dev = nullptr;
        return false;
    }

    hackrf_set_sample_rate(m_dev, sample_rate_hz);
    hackrf_set_baseband_filter_bandwidth(m_dev, hackrf_compute_baseband_filter_bw(sample_rate_hz));
    hackrf_set_freq(m_dev, freq_hz);
    hackrf_set_lna_gain(m_dev, lna_gain);
    hackrf_set_vga_gain(m_dev, vga_gain);
    hackrf_set_amp_enable(m_dev, 0); // Внешний УВЧ по умолчанию выключен

    res = hackrf_start_rx(m_dev, &HackRfDevice::RxCallback, this);
    if (res != HACKRF_SUCCESS) {
        err_msg = std::string("Ошибка старта RX: ") + hackrf_error_name((hackrf_error)res);
        hackrf_close(m_dev);
        m_dev = nullptr;
        return false;
    }

    m_running = true;
    return true;
}

void HackRfDevice::Stop() {
    if (!m_dev) return;

    if (m_running) {
        hackrf_stop_rx(m_dev);
        m_running = false;
    }
    hackrf_close(m_dev);
    m_dev = nullptr;
}

bool HackRfDevice::SetFreq(uint64_t freq_hz) {
    if (!m_dev || !m_running) return false;
    return hackrf_set_freq(m_dev, freq_hz) == HACKRF_SUCCESS;
}

bool HackRfDevice::SetGain(uint32_t lna_gain, uint32_t vga_gain) {
    if (!m_dev || !m_running) return false;
    bool ok1 = (hackrf_set_lna_gain(m_dev, lna_gain) == HACKRF_SUCCESS);
    bool ok2 = (hackrf_set_vga_gain(m_dev, vga_gain) == HACKRF_SUCCESS);
    return ok1 && ok2;
}

int HackRfDevice::RxCallback(hackrf_transfer* transfer) {
    auto* self = static_cast<HackRfDevice*>(transfer->rx_ctx);
    if (self && transfer->buffer && transfer->valid_length > 0) {
        self->HandleTransfer(reinterpret_cast<const int8_t*>(transfer->buffer), transfer->valid_length);
    }
    return 0;
}

void HackRfDevice::HandleTransfer(const int8_t* data, int length) {
    // Берём хвост пакета (до 16 КБ), чтобы не копировать лишние мегабайты
    const size_t keep = std::min<size_t>(length, 16384);
    const int8_t* start = data + (length - keep);

    std::lock_guard<std::mutex> lock(m_mutex);
    m_buffer.assign(start, start + keep);
}

bool HackRfDevice::GetLatestSamples(std::vector<int8_t>& out_samples, size_t max_bytes) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_buffer.empty()) return false;

    size_t count = std::min(m_buffer.size(), max_bytes);
    out_samples.assign(m_buffer.end() - count, m_buffer.end());
    return true;
}
