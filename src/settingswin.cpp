#include "settingswin.h"
#include <wx/wx.h>

SettingsWin::SettingsWin(wxWindow* parent) : wxFrame(parent, wxID_ANY, "Settings scanner", wxDefaultPosition, wxSize(400, 600))
{
    wxPanel* mPanel = new wxPanel(this);
    wxBoxSizer* BaseSizer = new wxBoxSizer(wxVERTICAL);
    // wxChoice* demuxMode = new wxChoice(BaseSizer, wxID_ANY, wxDefaultPosition, wxDefaultSize,
    //     {"NONE", "FM"});
        

}

SettingsWin::~SettingsWin() {}