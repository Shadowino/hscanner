#include "device.h"
#include <algorithm>
#include <cmath>

HackRfDevice::HackRfDevice()
{
    if (hackrf_init() == HACKRF_SUCCESS)
    {
        m_initialized = true;
    }
}

HackRfDevice::~HackRfDevice()
{
    Stop();
    if (m_initialized)
    {
        hackrf_exit();
    }
}

bool HackRfDevice::Start(uint64_t freq_hz, uint32_t sample_rate_hz, uint32_t lna_gain, uint32_t vga_gain, std::string &err_msg)
{
    if (m_running)
        return true;
    if (!m_initialized)
    {
        err_msg = "Ошибка hackrf_init()";
        return false;
    }

    int res = hackrf_open(&m_dev);
    if (res != HACKRF_SUCCESS || !m_dev)
    {
        err_msg = std::string("Не удалось открыть HackRF: ") + hackrf_error_name((hackrf_error)res);
        m_dev = nullptr;
        return false;
    }

    hackrf_set_sample_rate(m_dev, sample_rate_hz);
    hackrf_set_baseband_filter_bandwidth(m_dev, hackrf_compute_baseband_filter_bw(sample_rate_hz));
    hackrf_set_freq(m_dev, freq_hz);
    hackrf_set_lna_gain(m_dev, lna_gain);
    hackrf_set_vga_gain(m_dev, vga_gain);
    hackrf_set_amp_enable(m_dev, 0);

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_packet_queue.clear();
        m_fallback_slice.clear();
        m_last_stat_time = std::chrono::steady_clock::now();
        m_cb_counter = 0;
        m_bytes_counter = 0;
        m_burst_counter = 0;
        m_current_stats = RadioStats{};
    }

    m_fm_demod.Configure(sample_rate_hz, 48000);
    m_audio_ring.assign(AUDIO_WAVE_LEN, 0.0f);
    m_audio_out.Start(m_fm_demod.GetActualAudioRate());

    res = hackrf_start_rx(m_dev, &HackRfDevice::RxCallback, this);
    if (res != HACKRF_SUCCESS)
    {
        err_msg = std::string("Ошибка старта RX: ") + hackrf_error_name((hackrf_error)res);
        hackrf_close(m_dev);
        m_dev = nullptr;
        return false;
    }

    m_running = true;
    return true;
}

void HackRfDevice::Stop()
{
    if (!m_dev)
        return;

    if (m_running)
    {
        hackrf_stop_rx(m_dev);
        m_running = false;
    }
    hackrf_close(m_dev);
    m_dev = nullptr;
    m_audio_out.Stop();
}

bool HackRfDevice::SetFreq(uint64_t freq_hz)
{
    if (!m_dev || !m_running)
        return false;
    return hackrf_set_freq(m_dev, freq_hz) == HACKRF_SUCCESS;
}

bool HackRfDevice::SetGain(uint32_t lna_gain, uint32_t vga_gain)
{
    if (!m_dev || !m_running)
        return false;
    bool ok1 = (hackrf_set_lna_gain(m_dev, lna_gain) == HACKRF_SUCCESS);
    bool ok2 = (hackrf_set_vga_gain(m_dev, vga_gain) == HACKRF_SUCCESS);
    return ok1 && ok2;
}

int HackRfDevice::RxCallback(hackrf_transfer *transfer)
{
    auto *self = static_cast<HackRfDevice *>(transfer->rx_ctx);
    if (self && transfer->buffer && transfer->valid_length > 0)
    {
        self->HandleTransfer(reinterpret_cast<const int8_t *>(transfer->buffer), transfer->valid_length);
    }
    return 0;
}

void HackRfDevice::HandleTransfer(const int8_t *data, int length)
{
    // 1. Быстрая оценка DC-offset по первым 1024 парам сэмплов
    int64_t sum_i = 0, sum_q = 0;
    int dc_samples = std::min(length / 2, 1024);
    for (int i = 0; i < dc_samples; ++i)
    {
        sum_i += data[i * 2];
        sum_q += data[i * 2 + 1];
    }
    int8_t dc_i = (dc_samples > 0) ? (int8_t)(sum_i / dc_samples) : 0;
    int8_t dc_q = (dc_samples > 0) ? (int8_t)(sum_q / dc_samples) : 0;

    std::vector<float> new_audio;
    new_audio.reserve(length / 800 + 2);
    m_fm_demod.Process(data, (size_t)length, dc_i, dc_q, new_audio);
    m_audio_out.PushSamples(new_audio, 0.7f);

    // 2. Поиск пачек (bursts) по всему принятому USB-блоку (обычно 262144 байта)
    const int thresh = m_threshold.load();
    const size_t packet_bytes = 32768; // 8192 I/Q пары (~410 мкс при 20 МГц)
    uint32_t found_in_block = 0;

    std::vector<std::vector<int8_t>> local_packets;

    for (int i = 0; i + (int)packet_bytes <= length; i += 256)
    {
        int val_i = std::abs((int)data[i] - dc_i);
        int val_q = std::abs((int)data[i + 1] - dc_q);

        if (val_i >= thresh || val_q >= thresh)
        {
            int start = std::max(0, i - 128); // Небольшой пре-триггер до фронта сигнала
            if (start + (int)packet_bytes <= length)
            {
                std::vector<int8_t> pkt(packet_bytes);
                // Копируем пакет сразу с вычитанием DC-offset
                for (size_t k = 0; k < packet_bytes; k += 2)
                {
                    int ci = (int)data[start + k] - dc_i;
                    int cq = (int)data[start + k + 1] - dc_q;
                    pkt[k] = (int8_t)std::clamp(ci, -128, 127);
                    pkt[k + 1] = (int8_t)std::clamp(cq, -128, 127);
                }
                local_packets.push_back(std::move(pkt));
                found_in_block++;
                i += (int)packet_bytes; // Перепрыгиваем захваченный пакет
            }
        }
    }

    // 3. Обновляем очередь и статистику под мьютексом
    std::lock_guard<std::mutex> lock(m_mutex);

    if (!new_audio.empty())
    {
        if (new_audio.size() >= AUDIO_WAVE_LEN)
        {
            m_audio_ring.assign(new_audio.end() - AUDIO_WAVE_LEN, new_audio.end());
        }
        else
        {
            m_audio_ring.erase(m_audio_ring.begin(), m_audio_ring.begin() + new_audio.size());
            m_audio_ring.insert(m_audio_ring.end(), new_audio.begin(), new_audio.end());
        }
    }

    m_cb_counter++;
    m_bytes_counter += (uint64_t)length;
    m_burst_counter += found_in_block;

    for (auto &pkt : local_packets)
    {
        if (m_packet_queue.size() >= 32)
        {
            m_packet_queue.pop_front(); // Вытесняем самый старый, если GUI не успевает
        }
        m_packet_queue.push_back(std::move(pkt));
    }

    // Сохраняем хвост без DC на случай, если эфир тихий и очередь пуста
    if (m_packet_queue.empty() && length >= 4096)
    {
        m_fallback_slice.resize(4096);
        const int8_t *tail = data + (length - 4096);
        for (size_t k = 0; k < 4096; k += 2)
        {
            m_fallback_slice[k] = (int8_t)std::clamp((int)tail[k] - dc_i, -128, 127);
            m_fallback_slice[k + 1] = (int8_t)std::clamp((int)tail[k + 1] - dc_q, -128, 127);
        }
    }

    // Пересчёт счётчиков раз в секунду
    auto now = std::chrono::steady_clock::now();
    double elapsed = std::chrono::duration<double>(now - m_last_stat_time).count();
    if (elapsed >= 1.0)
    {
        m_current_stats.usb_callbacks_per_sec = (uint32_t)(m_cb_counter / elapsed);
        m_current_stats.throughput_mb_sec = (m_bytes_counter / (1024.0 * 1024.0)) / elapsed;
        m_current_stats.bursts_per_sec = (uint32_t)(m_burst_counter / elapsed);
        m_current_stats.dc_i = (float)dc_i;
        m_current_stats.dc_q = (float)dc_q;

        m_cb_counter = 0;
        m_bytes_counter = 0;
        m_burst_counter = 0;
        m_last_stat_time = now;
    }
    m_current_stats.queue_size = m_packet_queue.size();
}

void HackRfDevice::GetAudioWave(std::vector<float>& out_audio) {
    std::lock_guard<std::mutex> lock(m_mutex);
    out_audio = m_audio_ring;
}

bool HackRfDevice::PopPacket(std::vector<int8_t> &out_samples, bool &is_triggered)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_packet_queue.empty())
    {
        out_samples = std::move(m_packet_queue.front());
        m_packet_queue.pop_front();
        is_triggered = true;
        return true;
    }
    if (!m_fallback_slice.empty())
    {
        out_samples = m_fallback_slice;
        is_triggered = false;
        return true;
    }
    return false;
}

RadioStats HackRfDevice::GetStats()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_current_stats;
}
