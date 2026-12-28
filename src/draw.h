#pragma once

#include <wx/wx.h>
#include <vector>
#include <cstdint>

class Draw : public wxPanel {
public:
    explicit Draw(wxWindow* parent);

    // Передача свежих сырых I/Q сэмплов (чередующиеся байты I, Q)
    void UpdateSamples(const std::vector<int8_t>& iq_data);

    // Передача готового спектра в дБ (задел на следующий шаг с FFTW)
    void UpdateSpectrum(const std::vector<float>& db_bins);

private:
    std::vector<int8_t> m_iq;
    std::vector<float> m_spectrum;

    void OnPaint(wxPaintEvent& event);
    void DrawWaveform(wxDC& dc, int x, int y, int w, int h);
    void DrawSpectrum(wxDC& dc, int x, int y, int w, int h);
};
