#pragma once
#include <wx/wx.h>
#include <wx/spinctrl.h>
#include "models.h"

class MePanel : public wxPanel {
public:
    MePanel(wxWindow* parent, bool darkMode);
    void SetDarkMode(bool dark) { m_darkMode = dark; }

private:
    void BuildUI();
    void Load();
    void Save();
    void SavePersonalities();
    void LoadPersonalities();

    void OnSave(wxCommandEvent&);
    void OnSavePersonalities(wxCommandEvent&);

    bool        m_darkMode = false;

    // Profile form
    wxTextCtrl* m_name      = nullptr;
    wxTextCtrl* m_role      = nullptr;
    wxTextCtrl* m_company   = nullptr;
    wxTextCtrl* m_dept      = nullptr;
    wxTextCtrl* m_commStyle = nullptr;
    wxTextCtrl* m_notes     = nullptr;

    // Personality checkboxes (parallel to kPersonalityNames)
    std::vector<wxCheckBox*> m_personalityChecks;
    wxSpinCtrl*              m_tidbitCount = nullptr;

    wxDECLARE_EVENT_TABLE();
};
