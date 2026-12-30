#pragma once

#include <wx/wx.h>
#include <wx/spinctrl.h>
#include <functional>
#include <cstdint>


enum class DEMUX_MODE
{
    NONE,
    FMDECODE,
    AMDECODE
};

struct ScannerSettings
{
    uint32_t freq = 2410;
    uint32_t sample_rate_hz = 6 * 1000000;
    DEMUX_MODE demux_mode = DEMUX_MODE::NONE;
};

class SettingsWin : public wxFrame
{
private:

public:
    SettingsWin(wxWindow* parent);
    ~SettingsWin();
};
