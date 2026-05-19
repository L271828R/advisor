#include "me_panel.h"
#include "database.h"
#include <wx/config.h>
#include <wx/statline.h>
#include <wx/spinctrl.h>
#include <sstream>

enum {
    ID_ME_SAVE             = wxID_HIGHEST + 300,
    ID_ME_SAVE_PERSONALITIES,
};

static const std::vector<std::string> kPersonalityNames = {
    "The ADHD Coach",
    "The Cultural Guide",
    "The Diplomat",
    "The Strategist",
};

wxBEGIN_EVENT_TABLE(MePanel, wxPanel)
    EVT_BUTTON(ID_ME_SAVE,              MePanel::OnSave)
    EVT_BUTTON(ID_ME_SAVE_PERSONALITIES, MePanel::OnSavePersonalities)
wxEND_EVENT_TABLE()

MePanel::MePanel(wxWindow* parent, bool darkMode)
    : wxPanel(parent), m_darkMode(darkMode) {
    BuildUI();
    Load();
    LoadPersonalities();
}

void MePanel::BuildUI() {
    auto* outer = new wxBoxSizer(wxVERTICAL);

    // ── Profile section ──────────────────────────────────────────────────────
    outer->Add(new wxStaticText(this, wxID_ANY,
        "Tell the AI who you are so it can give you personalised advice."),
        0, wxALL, 12);
    outer->Add(new wxStaticLine(this), 0, wxEXPAND | wxLEFT | wxRIGHT, 8);

    auto* grid = new wxFlexGridSizer(2, wxSize(8, 6));
    grid->AddGrowableCol(1, 1);

    auto addRow = [&](const wxString& label, wxWindow* ctrl) {
        grid->Add(new wxStaticText(this, wxID_ANY, label),
                  0, wxALIGN_CENTER_VERTICAL | wxALL, 4);
        grid->Add(ctrl, 1, wxEXPAND | wxALL, 4);
    };

    m_name      = new wxTextCtrl(this, wxID_ANY);
    m_role      = new wxTextCtrl(this, wxID_ANY);
    m_company   = new wxTextCtrl(this, wxID_ANY);
    m_dept      = new wxTextCtrl(this, wxID_ANY);
    m_commStyle = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition,
                                  wxSize(-1, 70), wxTE_MULTILINE);
    m_notes     = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition,
                                  wxSize(-1, 80), wxTE_MULTILINE);

    addRow("Your Name:",              m_name);
    addRow("Your Role / Title:",      m_role);
    addRow("Company:",                m_company);
    addRow("Department / Team:",      m_dept);
    addRow("Your Comm Style:",        m_commStyle);
    addRow("Background / Context:",   m_notes);

    outer->Add(grid, 0, wxEXPAND | wxALL, 12);
    outer->Add(new wxButton(this, ID_ME_SAVE, "Save Profile"),
               0, wxLEFT | wxBOTTOM, 14);

    // ── Advisor Personalities section ────────────────────────────────────────
    outer->Add(new wxStaticLine(this), 0, wxEXPAND | wxLEFT | wxRIGHT, 8);
    outer->Add(new wxStaticText(this, wxID_ANY, "Advisor Personalities"),
               0, wxALL, 12);
    outer->Add(new wxStaticText(this, wxID_ANY,
        "Choose which advisor voices appear as tidbits in responses:"),
        0, wxLEFT | wxBOTTOM, 12);

    for (const auto& name : kPersonalityNames) {
        auto* cb = new wxCheckBox(this, wxID_ANY, wxString::FromUTF8(name));
        cb->SetValue(true);
        m_personalityChecks.push_back(cb);
        outer->Add(cb, 0, wxLEFT | wxBOTTOM, 10);
    }

    auto* countRow = new wxBoxSizer(wxHORIZONTAL);
    countRow->Add(new wxStaticText(this, wxID_ANY, "Tidbits per response:"),
                  0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    m_tidbitCount = new wxSpinCtrl(this, wxID_ANY, "2", wxDefaultPosition,
                                    wxSize(60, -1), wxSP_ARROW_KEYS, 1, 4, 2);
    countRow->Add(m_tidbitCount, 0, wxALIGN_CENTER_VERTICAL);
    outer->Add(countRow, 0, wxLEFT | wxBOTTOM, 12);
    outer->Add(new wxButton(this, ID_ME_SAVE_PERSONALITIES, "Save Personalities"),
               0, wxLEFT | wxBOTTOM, 14);

    SetSizer(outer);
}

void MePanel::Load() {
    auto p = Database::get().getUserProfile();
    m_name->SetValue(wxString::FromUTF8(p.name));
    m_role->SetValue(wxString::FromUTF8(p.role));
    m_company->SetValue(wxString::FromUTF8(p.company));
    m_dept->SetValue(wxString::FromUTF8(p.department));
    m_commStyle->SetValue(wxString::FromUTF8(p.communicationStyle));
    m_notes->SetValue(wxString::FromUTF8(p.notes));
}

void MePanel::Save() {
    UserProfile p;
    p.name               = m_name->GetValue().ToUTF8().data();
    p.role               = m_role->GetValue().ToUTF8().data();
    p.company            = m_company->GetValue().ToUTF8().data();
    p.department         = m_dept->GetValue().ToUTF8().data();
    p.communicationStyle = m_commStyle->GetValue().ToUTF8().data();
    p.notes              = m_notes->GetValue().ToUTF8().data();
    Database::get().saveUserProfile(p);
    wxMessageBox("Profile saved.", "Advisor", wxICON_INFORMATION);
}

void MePanel::LoadPersonalities() {
    wxConfig cfg("Advisor");
    wxString saved = cfg.Read("personalities", "");
    if (!saved.empty()) {
        // Mark all false first, then enable those in saved list
        for (auto* cb : m_personalityChecks) cb->SetValue(false);
        std::string s = saved.ToUTF8().data();
        for (size_t i = 0; i < kPersonalityNames.size(); i++) {
            if (s.find(kPersonalityNames[i]) != std::string::npos)
                m_personalityChecks[i]->SetValue(true);
        }
    }
    m_tidbitCount->SetValue((int)cfg.ReadLong("tidbitCount", 2));
}

void MePanel::SavePersonalities() {
    std::string list;
    for (size_t i = 0; i < kPersonalityNames.size(); i++) {
        if (m_personalityChecks[i]->GetValue()) {
            if (!list.empty()) list += ",";
            list += kPersonalityNames[i];
        }
    }
    wxConfig cfg("Advisor");
    cfg.Write("personalities", wxString::FromUTF8(list));
    cfg.Write("tidbitCount", (long)m_tidbitCount->GetValue());
    wxMessageBox("Personality settings saved.", "Advisor", wxICON_INFORMATION);
}

void MePanel::OnSave(wxCommandEvent&) { Save(); }
void MePanel::OnSavePersonalities(wxCommandEvent&) { SavePersonalities(); }
