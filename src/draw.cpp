#include "draw.h"
#include <wx/dcbuffer.h>
#include <algorithm>

Draw::Draw(wxWindow* parent)
    : wxPanel(parent, wxID_ANY)
{
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    Bind(wxEVT_PAINT, &Draw::OnPaint, this);
}

void Draw::UpdateSamples(const std::vector<int8_t>& iq_data) {
    m_iq = iq_data;
    Refresh(false);
}

void Draw::UpdateSpectrum(const std::vector<float>& db_bins) {
    m_spectrum = db_bins;
    Refresh(false);
}

void Draw::OnPaint(wxPaintEvent&) {
    wxAutoBufferedPaintDC dc(this);
    wxSize sz = GetClientSize();
    int w = sz.GetWidth();
    int h = sz.GetHeight();

    if (w <= 0 || h <= 0) return;

    // Общий тёмный фон
    dc.SetBrush(wxBrush(wxColour(18, 18, 22)));
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.DrawRectangle(0, 0, w, h);

    // Делим окно: 40% сверху под осциллограмму, 60% снизу под АЧХ
    int wave_h = (int)(h * 0.4);
    int spec_h = h - wave_h;

    DrawWaveform(dc, 0, 0, w, wave_h);
    DrawSpectrum(dc, 0, wave_h, w, spec_h);

    // Разделительная линия между зонами
    dc.SetPen(wxPen(wxColour(70, 70, 85), 1));
    dc.DrawLine(0, wave_h, w, wave_h);
}

void Draw::DrawWaveform(wxDC& dc, int x0, int y0, int w, int h) {
    int mid_y = y0 + h / 2;

    // Сетка осциллографа
    dc.SetPen(wxPen(wxColour(40, 40, 50), 1, wxPENSTYLE_DOT));
    dc.DrawLine(x0, mid_y, x0 + w, mid_y);
    dc.DrawLine(x0 + w / 2, y0, x0 + w / 2, y0 + h);

    // Подпись зоны
    dc.SetTextForeground(wxColour(140, 140, 160));
    dc.DrawText("I/Q Волна (Время)", x0 + 8, y0 + 6);

    if (m_iq.size() < 4) return;

    size_t num_pairs = m_iq.size() / 2;
    size_t step = (num_pairs > (size_t)w) ? (num_pairs / w) : 1;
    double x_scale = (double)w / (num_pairs / step);
    double y_scale = (h * 0.42) / 128.0;

    // Канал I (голубой)
    dc.SetPen(wxPen(wxColour(0, 200, 255), 1));
    int prev_x = x0;
    int prev_y = mid_y - (int)(m_iq[0] * y_scale);
    for (size_t i = step, px = 1; i < num_pairs; i += step, ++px) {
        int x = x0 + (int)(px * x_scale);
        int y = mid_y - (int)(m_iq[i * 2] * y_scale);
        dc.DrawLine(prev_x, prev_y, x, y);
        prev_x = x;
        prev_y = y;
    }

    // Канал Q (оранжевый)
    dc.SetPen(wxPen(wxColour(255, 140, 0), 1));
    prev_x = x0;
    prev_y = mid_y - (int)(m_iq[1] * y_scale);
    for (size_t i = step, px = 1; i < num_pairs; i += step, ++px) {
        int x = x0 + (int)(px * x_scale);
        int y = mid_y - (int)(m_iq[i * 2 + 1] * y_scale);
        dc.DrawLine(prev_x, prev_y, x, y);
        prev_x = x;
        prev_y = y;
    }
}

void Draw::DrawSpectrum(wxDC& dc, int x0, int y0, int w, int h) {
    // Сетка АЧХ (горизонтальные линии уровней)
    dc.SetPen(wxPen(wxColour(40, 40, 50), 1, wxPENSTYLE_DOT));
    for (int i = 1; i < 4; ++i) {
        int gy = y0 + (h * i) / 4;
        dc.DrawLine(x0, gy, x0 + w, gy);
    }
    dc.DrawLine(x0 + w / 2, y0, x0 + w / 2, y0 + h);

    dc.SetTextForeground(wxColour(140, 140, 160));
    dc.DrawText("АЧХ / Спектр (дБ)", x0 + 8, y0 + 6);

    if (m_spectrum.size() < 2) return;

    // Ожидаем значения в диапазоне [-100.0 .. 0.0] дБ
    const float min_db = -100.0f;
    const float max_db = 0.0f;
    double x_scale = (double)w / (m_spectrum.size() - 1);

    dc.SetPen(wxPen(wxColour(80, 255, 120), 1));
    int prev_x = x0;
    float norm0 = std::clamp((m_spectrum[0] - min_db) / (max_db - min_db), 0.0f, 1.0f);
    int prev_y = y0 + h - (int)(norm0 * (h - 10)) - 5;

    for (size_t i = 1; i < m_spectrum.size(); ++i) {
        int x = x0 + (int)(i * x_scale);
        float norm = std::clamp((m_spectrum[i] - min_db) / (max_db - min_db), 0.0f, 1.0f);
        int y = y0 + h - (int)(norm * (h - 10)) - 5;
        dc.DrawLine(prev_x, prev_y, x, y);
        prev_x = x;
        prev_y = y;
    }
}
