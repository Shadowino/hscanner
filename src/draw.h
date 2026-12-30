#pragma once

#include <wx/wx.h>
#include <wx/image.h>
#include <vector>
#include <cstdint>

struct HudInfo {
    double throughput_mb_sec = 0.0;
    uint32_t bursts_per_sec = 0;
    uint32_t ocu_packets_per_sec = 0;
    std::string last_protocol = "IDLE";
    float ocu_score = 0.0f;
    float wifi_score = 0.0f;
    bool is_ocusync = false;
};


class Draw : public wxPanel {
public:
    explicit Draw(wxWindow* parent);

    void UpdateSamples(const std::vector<int8_t>& iq_data);
    void UpdateSpectrum(const std::vector<float>& db_bins);
    void UpdateHud(const HudInfo& info);
    void UpdateAudio(const std::vector<float>& audio_samples);
    
private:
    std::vector<int8_t> m_iq;
    std::vector<float> m_spectrum;
    std::vector<float> m_audio; 

    HudInfo m_hud;
    wxImage m_waterfall_img;
    int m_wf_bins = 0;

    void OnPaint(wxPaintEvent& event);
    void DrawAudioWaveform(wxDC& dc, int x0, int y0, int w, int h);
    void DrawWaveform(wxDC& dc, int x0, int y0, int w, int h);
    void DrawSpectrum(wxDC& dc, int x0, int y0, int w, int h);
    void DrawWaterfall(wxDC& dc, int x0, int y0, int w, int h);

    void PushWaterfallLine(const std::vector<float>& db_bins);
    static void DbToRgb(float db, unsigned char& r, unsigned char& g, unsigned char& b);
};
