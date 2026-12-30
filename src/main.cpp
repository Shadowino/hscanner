#include <wx/wx.h>
#include <wx/dcbuffer.h>
#include <wx/numdlg.h>
#include <vector>
#include <cmath>
#include <cstdint>
#include "draw.h"
#include "device.h"
#include "fftanalyze.h"
#include "settingswin.h"

enum
{
    ID_MENU_START = wxID_HIGHEST + 1,
    ID_MENU_STOP,
    ID_MENU_SET_FREQ,
    ID_MENU_SET_GAIN,
    ID_TIMER_UPDATE
};

class MainFrame : public wxFrame
{
public:
    MainFrame() : wxFrame(nullptr, wxID_ANY, "HackRF Scanner", wxDefaultPosition, wxSize(900, 600))
    {
        CreateMenus();
        CreateStatusBar(2);
        SetStatusText("Статус: Остановлен", 0);
        UpdateFreqStatus();

        m_canvas = new Draw(this);
        m_timer.SetOwner(this, ID_TIMER_UPDATE);

        Bind(wxEVT_MENU, &MainFrame::OnStart, this, ID_MENU_START);
        Bind(wxEVT_MENU, &MainFrame::OnStop, this, ID_MENU_STOP);
        Bind(wxEVT_MENU, &MainFrame::OnSetFreq, this, ID_MENU_SET_FREQ);
        Bind(wxEVT_MENU, &MainFrame::OnSetGain, this, ID_MENU_SET_GAIN);
        Bind(wxEVT_MENU, &MainFrame::OnExit, this, wxID_EXIT);
        Bind(wxEVT_TIMER, &MainFrame::OnTimer, this, ID_TIMER_UPDATE);

        m_settings_win = new SettingsWin(this);
        m_settings_win->Show();
    }

private:
    Draw *m_canvas = nullptr;
    wxTimer m_timer;
    bool m_running = false;
    uint64_t m_freq_hz = 2412000000ULL; // 2412 МГц по умолчанию
    uint32_t m_lna_gain = 16;
    uint32_t m_vga_gain = 20;
    double m_phase = 0.0;
    HackRfDevice m_radio;
    FftAnalyze m_fft{1024};
    std::vector<float> m_spectrum;
    HudInfo m_hud_state;
    int m_hold_frames = 0;
    std::vector<float> m_audio_wave;
    SettingsWin *m_settings_win = nullptr;
    

    void CreateMenus()
    {
        wxMenuBar *menuBar = new wxMenuBar();

        wxMenu *fileMenu = new wxMenu();
        fileMenu->Append(ID_MENU_START, "&Старт приёма\tF5");
        fileMenu->Append(ID_MENU_STOP, "&Стоп приёма\tF6");
        fileMenu->AppendSeparator();
        fileMenu->Append(wxID_EXIT, "&Выход\tAlt+F4");

        wxMenu *radioMenu = new wxMenu();
        radioMenu->Append(ID_MENU_SET_FREQ, "&Частота (МГц)...\tCtrl+F");
        radioMenu->Append(ID_MENU_SET_GAIN, "&Усиление LNA/VGA...\tCtrl+G");

        menuBar->Append(fileMenu, "&Файл");
        menuBar->Append(radioMenu, "&Приёмник");
        SetMenuBar(menuBar);
    }

    void UpdateFreqStatus()
    {
        SetStatusText(wxString::Format("Частота: %.3f МГц | LNA: %u дБ | VGA: %u дБ",
                                       m_freq_hz / 1e6, m_lna_gain, m_vga_gain),
                      1);
    }

    void OnStart(wxCommandEvent &)
    {
        if (m_running)
            return;
        m_running = true;
        m_timer.Start(4); // ~30 FPS
        SetStatusText("Статус: Приём активен", 0);
        std::string err;
        // Полоса дискретизации 20 МГц (20000000) для начала — легко переваривается по USB
        if (!m_radio.Start(m_freq_hz, 6 * 1000000, m_lna_gain, m_vga_gain, err))
        {
            wxMessageBox(err, "Ошибка HackRF", wxOK | wxICON_ERROR, this);
            return;
        }
    }

    void OnStop(wxCommandEvent &)
    {
        if (!m_running)
            return;
        m_running = false;
        m_timer.Stop();
        SetStatusText("Статус: Остановлен", 0);
        m_radio.Stop();
    }

    void OnSetFreq(wxCommandEvent &)
    {
        wxTextEntryDialog dlg(this, "Введите центральную частоту в МГц (1 - 6000):",
                              "Настройка частоты", wxString::Format("%.3f", m_freq_hz / 1e6));
        if (dlg.ShowModal() == wxID_OK)
        {
            double mhz = 0.0;
            if (dlg.GetValue().ToDouble(&mhz) && mhz >= 1.0 && mhz <= 6000.0)
            {
                m_freq_hz = (uint64_t)(mhz * 1e6);
                UpdateFreqStatus();
                m_radio.SetFreq(m_freq_hz);
            }
        }
    }

    void OnSetGain(wxCommandEvent &)
    {
        long lna = wxGetNumberFromUser("Усиление LNA (0 - 40 дБ, шаг 8):", "LNA:", "Усиление", m_lna_gain, 0, 40, this);
        if (lna >= 0)
            m_lna_gain = (uint32_t)((lna / 8) * 8);

        long vga = wxGetNumberFromUser("Усиление VGA (0 - 62 дБ, шаг 2):", "VGA:", "Усиление", m_vga_gain, 0, 62, this);
        if (vga >= 0)
            m_vga_gain = (uint32_t)((vga / 2) * 2);

        UpdateFreqStatus();
        m_radio.SetGain(m_lna_gain, m_vga_gain);
    }

    void OnTimer(wxTimerEvent&) {
        std::vector<int8_t> iq_samples;
        bool triggered = false;

        if (m_radio.PopPacket(iq_samples, triggered)) {
            m_fft.Compute(iq_samples, m_spectrum);
            m_canvas->UpdateSamples(iq_samples);

            if (triggered) {
                PacketSignature sig = m_fft.AnalyzeSignature(iq_samples, 20000000);
                bool found_ocu = (sig.label.find("OcuSync") != std::string::npos);

                // Обновляем HUD сразу, если поймали OcuSync или истекло время удержания
                if (found_ocu || m_hold_frames <= 0) {
                    m_hud_state.ocu_score = sig.ocu_score;
                    m_hud_state.wifi_score = sig.wifi_score;
                    m_hud_state.last_protocol = sig.label;
                    m_hud_state.is_ocusync = found_ocu;
                    if (found_ocu) m_hold_frames = 20; // Держим зелёный статус ~0.6 сек
                }
            }
        }

        if (m_hold_frames > 0) m_hold_frames--;

        RadioStats st = m_radio.GetStats();
        m_hud_state.throughput_mb_sec = st.throughput_mb_sec;
        m_hud_state.bursts_per_sec = st.bursts_per_sec;

        m_radio.GetAudioWave(m_audio_wave);
        m_canvas->UpdateAudio(m_audio_wave);
        m_canvas->UpdateHud(m_hud_state);
        m_canvas->UpdateSpectrum(m_spectrum);
    }

    void OnExit(wxCommandEvent &)
    {
        Close(true);
    }
};

class ScannerApp : public wxApp
{
public:
    bool OnInit() override
    {
        MainFrame *frame = new MainFrame();
        frame->Show(true);
        return true;
    }
};

wxIMPLEMENT_APP(ScannerApp);
