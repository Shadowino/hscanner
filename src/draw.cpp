#include "draw.h"
#include <wx/dcbuffer.h>
#include <algorithm>
#include <cstring>

Draw::Draw(wxWindow *parent)
    : wxPanel(parent, wxID_ANY)
{
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    Bind(wxEVT_PAINT, &Draw::OnPaint, this);
}

void Draw::UpdateSamples(const std::vector<int8_t> &iq_data)
{
    m_iq = iq_data;
}

void Draw::UpdateSpectrum(const std::vector<float> &db_bins)
{
    m_spectrum = db_bins;
    PushWaterfallLine(db_bins);
    Refresh(false);
}

void Draw::DbToRgb(float db, unsigned char &r, unsigned char &g, unsigned char &b)
{
    const float min_db = -95.0f;
    const float max_db = -15.0f;
    float t = std::clamp((db - min_db) / (max_db - min_db), 0.0f, 1.0f);

    if (t < 0.25f)
    {
        float k = t / 0.25f;
        r = 0;
        g = (unsigned char)(k * 120);
        b = (unsigned char)(40 + k * 215);
    }
    else if (t < 0.5f)
    {
        float k = (t - 0.25f) / 0.25f;
        r = 0;
        g = (unsigned char)(120 + k * 135);
        b = (unsigned char)(255 * (1.0f - k));
    }
    else if (t < 0.75f)
    {
        float k = (t - 0.5f) / 0.25f;
        r = (unsigned char)(k * 255);
        g = 255;
        b = 0;
    }
    else
    {
        float k = (t - 0.75f) / 0.25f;
        r = 255;
        g = (unsigned char)(255 * (1.0f - k));
        b = (unsigned char)(k * 80);
    }
}

void Draw::PushWaterfallLine(const std::vector<float> &db_bins)
{
    if (db_bins.empty())
        return;

    const int wf_height = 256;
    int bins = (int)db_bins.size();

    if (!m_waterfall_img.IsOk() || m_wf_bins != bins)
    {
        m_wf_bins = bins;
        m_waterfall_img.Create(m_wf_bins, wf_height, true);
    }

    unsigned char *data = m_waterfall_img.GetData();
    size_t row_bytes = (size_t)m_wf_bins * 3;

    std::memmove(data + row_bytes, data, row_bytes * (wf_height - 1));

    for (int x = 0; x < m_wf_bins; ++x)
    {
        unsigned char r, g, b;
        DbToRgb(db_bins[x], r, g, b);
        data[x * 3 + 0] = r;
        data[x * 3 + 1] = g;
        data[x * 3 + 2] = b;
    }
}


void Draw::UpdateAudio(const std::vector<float>& audio_samples) {
    m_audio = audio_samples;
}

void Draw::DrawAudioWaveform(wxDC& dc, int x0, int y0, int w, int h) {
    // Оставляем сверху 52px под HUD-плашку, чтобы график не залезал под текст статистики
    int plot_y0 = y0 + 52;
    int plot_h  = h - 54;
    if (plot_h < 20 || w < 20) return;

    int mid_y = plot_y0 + plot_h / 2;

    // Ось нуля
    dc.SetPen(wxPen(wxColour(40, 40, 50), 1, wxPENSTYLE_DOT));
    dc.DrawLine(x0, mid_y, x0 + w, mid_y);

    dc.SetTextForeground(wxColour(140, 140, 160));
    dc.DrawText("FM Звук", x0 + 8, y0 + 4);

    if (m_audio.size() < 2) return;

    double x_scale = (double)w / (m_audio.size() - 1);
    double y_scale = plot_h * 0.45;

    dc.SetPen(wxPen(wxColour(80, 230, 140), 1));
    int prev_x = x0;
    int prev_y = mid_y - (int)(m_audio[0] * y_scale);

    for (size_t i = 1; i < m_audio.size(); ++i) {
        int x = x0 + (int)(i * x_scale);
        int y = mid_y - (int)(m_audio[i] * y_scale);
        dc.DrawLine(prev_x, prev_y, x, y);
        prev_x = x;
        prev_y = y;
    }
}


void Draw::OnPaint(wxPaintEvent &)
{
    wxAutoBufferedPaintDC dc(this);
    wxSize sz = GetClientSize();
    int w = sz.GetWidth();
    int h = sz.GetHeight();

    if (w <= 0 || h <= 0)
        return;

    dc.SetBrush(wxBrush(wxColour(18, 18, 22)));
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.DrawRectangle(0, 0, w, h);

    int wave_h = (int)(h * 0.25);
    int spec_h = (int)(h * 0.35);
    int wf_h = h - wave_h - spec_h;
    int half_w = w / 2;

    DrawWaveform(dc, 0, 0, half_w, wave_h);
    DrawAudioWaveform(dc, half_w, 0, w - half_w, wave_h);
    DrawSpectrum(dc, 0, wave_h, w, spec_h);
    DrawWaterfall(dc, 0, wave_h + spec_h, w, wf_h);
    // Вертикальный разделитель между I/Q волной и FM звуком
    dc.SetPen(wxPen(wxColour(70, 70, 85), 1));
    dc.DrawLine(half_w, 0, half_w, wave_h);
    
    // Моноширинный шрифт для HUD, чтобы цифры не дёргались
    wxFont monoFont(9, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
    dc.SetFont(monoFont);

    wxString line1 = wxString::Format("USB: %5.1f МБ/с | Всплесков: %4u/с",
                                      m_hud.throughput_mb_sec, m_hud.bursts_per_sec);
    wxString line2 = wxString::Format("Ocu: %.2f | WiFi: %.2f | %s",
                                      m_hud.ocu_score, m_hud.wifi_score, m_hud.last_protocol.c_str());

    int box_w = 340;
    int box_h = 44;
    int box_x = w - box_w - 10;
    int box_y = 6;

    // Тёмная подложка с рамкой (зелёная подсветка, если пойман OcuSync)
    dc.SetBrush(wxBrush(wxColour(15, 18, 24)));
    dc.SetPen(wxPen(m_hud.is_ocusync ? wxColour(60, 255, 110) : wxColour(70, 75, 90), 1));
    dc.DrawRectangle(box_x, box_y, box_w, box_h);

    dc.SetTextForeground(wxColour(200, 210, 220));
    dc.DrawText(line1, box_x + 8, box_y + 5);

    dc.SetTextForeground(m_hud.is_ocusync ? wxColour(80, 255, 130) : wxColour(170, 175, 190));
    dc.DrawText(line2, box_x + 8, box_y + 23);

    dc.SetPen(wxPen(wxColour(70, 70, 85), 1));
    dc.DrawLine(0, wave_h, w, wave_h);
    dc.DrawLine(0, wave_h + spec_h, w, wave_h + spec_h);
}

void Draw::DrawWaveform(wxDC &dc, int x0, int y0, int w, int h)
{
    int mid_y = y0 + h / 2;

    dc.SetPen(wxPen(wxColour(40, 40, 50), 1, wxPENSTYLE_DOT));
    dc.DrawLine(x0, mid_y, x0 + w, mid_y);
    dc.DrawLine(x0 + w / 2, y0, x0 + w / 2, y0 + h);

    dc.SetTextForeground(wxColour(140, 140, 160));
    dc.DrawText("I/Q Волна", x0 + 8, y0 + 4);

    if (m_iq.size() < 4)
        return;

    size_t num_pairs = m_iq.size() / 2;
    size_t step = (num_pairs > (size_t)w) ? (num_pairs / w) : 1;
    double x_scale = (double)w / (num_pairs / step);
    double y_scale = (h * 0.42) / 128.0;

    dc.SetPen(wxPen(wxColour(0, 200, 255), 1));
    int prev_x = x0;
    int prev_y = mid_y - (int)(m_iq[0] * y_scale);
    for (size_t i = step, px = 1; i < num_pairs; i += step, ++px)
    {
        int x = x0 + (int)(px * x_scale);
        int y = mid_y - (int)(m_iq[i * 2] * y_scale);
        dc.DrawLine(prev_x, prev_y, x, y);
        prev_x = x;
        prev_y = y;
    }

    dc.SetPen(wxPen(wxColour(255, 140, 0), 1));
    prev_x = x0;
    prev_y = mid_y - (int)(m_iq[1] * y_scale);
    for (size_t i = step, px = 1; i < num_pairs; i += step, ++px)
    {
        int x = x0 + (int)(px * x_scale);
        int y = mid_y - (int)(m_iq[i * 2 + 1] * y_scale);
        dc.DrawLine(prev_x, prev_y, x, y);
        prev_x = x;
        prev_y = y;
    }
}

void Draw::UpdateHud(const HudInfo &info)
{
    m_hud = info;
}

void Draw::DrawSpectrum(wxDC &dc, int x0, int y0, int w, int h)
{
    dc.SetPen(wxPen(wxColour(40, 40, 50), 1, wxPENSTYLE_DOT));
    for (int i = 1; i < 4; ++i)
    {
        int gy = y0 + (h * i) / 4;
        dc.DrawLine(x0, gy, x0 + w, gy);
    }
    dc.DrawLine(x0 + w / 2, y0, x0 + w / 2, y0 + h);

    dc.SetTextForeground(wxColour(140, 140, 160));
    dc.DrawText("АЧХ / Спектр (дБ)", x0 + 8, y0 + 4);

    if (m_spectrum.size() < 2)
        return;

    const float min_db = -95.0f;
    const float max_db = -15.0f;
    double x_scale = (double)w / (m_spectrum.size() - 1);

    dc.SetPen(wxPen(wxColour(80, 255, 120), 1));
    int prev_x = x0;
    float norm0 = std::clamp((m_spectrum[0] - min_db) / (max_db - min_db), 0.0f, 1.0f);
    int prev_y = y0 + h - (int)(norm0 * (h - 8)) - 4;

    for (size_t i = 1; i < m_spectrum.size(); ++i)
    {
        int x = x0 + (int)(i * x_scale);
        float norm = std::clamp((m_spectrum[i] - min_db) / (max_db - min_db), 0.0f, 1.0f);
        int y = y0 + h - (int)(norm * (h - 8)) - 4;
        dc.DrawLine(prev_x, prev_y, x, y);
        prev_x = x;
        prev_y = y;
    }
}

void Draw::DrawWaterfall(wxDC &dc, int x0, int y0, int w, int h)
{
    if (m_waterfall_img.IsOk() && w > 0 && h > 0)
    {
        wxImage scaled = m_waterfall_img.Scale(w, h, wxIMAGE_QUALITY_NEAREST);
        wxBitmap bmp(scaled);
        dc.DrawBitmap(bmp, x0, y0, false);
    }

    dc.SetTextForeground(wxColour(220, 220, 230));
    dc.DrawText("Waterfall", x0 + 8, y0 + 4);
}
