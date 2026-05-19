#include "people_panel.h"
#include "database.h"
#include "markdown.h"
#include "html_template.h"
#include <wx/msgdlg.h>
#include <wx/textdlg.h>
#include <wx/choicdlg.h>
#include <wx/statline.h>
#include <sstream>

enum {
    ID_PEOPLE_LIST = wxID_HIGHEST + 100,
    ID_PEOPLE_NEW,
    ID_PEOPLE_SAVE,
    ID_PEOPLE_DELETE,
    ID_PEOPLE_ADD_EVENT,
    ID_PEOPLE_DEL_EVENT,
    ID_PEOPLE_ADD_SOCIAL,
    ID_PEOPLE_DEL_SOCIAL,
    ID_PEOPLE_ADD_ORG,
    ID_PEOPLE_REMOVE_ORG,
    ID_PEOPLE_FRIENDLINESS,
    ID_PEOPLE_WARMTH,
};

wxBEGIN_EVENT_TABLE(PeoplePanel, wxPanel)
    EVT_LISTBOX(ID_PEOPLE_LIST,        PeoplePanel::OnListSelect)
    EVT_BUTTON(ID_PEOPLE_NEW,          PeoplePanel::OnNew)
    EVT_BUTTON(ID_PEOPLE_SAVE,         PeoplePanel::OnSave)
    EVT_BUTTON(ID_PEOPLE_DELETE,       PeoplePanel::OnDelete)
    EVT_BUTTON(ID_PEOPLE_ADD_EVENT,    PeoplePanel::OnAddEvent)
    EVT_BUTTON(ID_PEOPLE_DEL_EVENT,    PeoplePanel::OnDeleteEvent)
    EVT_BUTTON(ID_PEOPLE_ADD_SOCIAL,   PeoplePanel::OnAddSocialEvent)
    EVT_BUTTON(ID_PEOPLE_DEL_SOCIAL,   PeoplePanel::OnDeleteSocialEvent)
    EVT_BUTTON(ID_PEOPLE_ADD_ORG,      PeoplePanel::OnAddOrgRel)
    EVT_BUTTON(ID_PEOPLE_REMOVE_ORG,   PeoplePanel::OnRemoveOrgRel)
    EVT_SLIDER(ID_PEOPLE_FRIENDLINESS, PeoplePanel::OnFriendlinessChange)
    EVT_SLIDER(ID_PEOPLE_WARMTH,       PeoplePanel::OnWarmthChange)
wxEND_EVENT_TABLE()

PeoplePanel::PeoplePanel(wxWindow* parent, bool darkMode)
    : wxPanel(parent), m_darkMode(darkMode) {
    BuildUI();
    RefreshList();
}

void PeoplePanel::SetDarkMode(bool dark) {
    m_darkMode = dark;
    RefreshTimeline();
}

static std::string starBar(int v, int max = 5) {
    std::string s;
    for (int i = 1; i <= max; i++) s += (i <= v) ? "\xe2\x98\x85" : "\xe2\x98\x86";
    return s;
}

void PeoplePanel::BuildUI() {
    auto* outerSizer = new wxBoxSizer(wxHORIZONTAL);

    // ── Left: people list ──────────────────────────────────────────────────────
    auto* leftPanel = new wxPanel(this);
    leftPanel->SetMinSize(wxSize(200, -1));
    auto* leftSizer = new wxBoxSizer(wxVERTICAL);
    leftSizer->Add(new wxStaticText(leftPanel, wxID_ANY, "People"), 0, wxALL, 8);
    m_list = new wxListBox(leftPanel, ID_PEOPLE_LIST, wxDefaultPosition, wxDefaultSize,
                           0, nullptr, wxLB_SINGLE);
    leftSizer->Add(m_list, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
    leftSizer->Add(new wxButton(leftPanel, ID_PEOPLE_NEW, "New Person"),
                   0, wxEXPAND | wxALL, 6);
    leftPanel->SetSizer(leftSizer);

    outerSizer->Add(leftPanel, 0, wxEXPAND);
    outerSizer->Add(new wxStaticLine(this, wxID_ANY, wxDefaultPosition,
                                     wxDefaultSize, wxLI_VERTICAL),
                    0, wxEXPAND | wxTOP | wxBOTTOM, 4);

    // ── Right: splitter (top=form, bottom=timeline+org) ────────────────────────
    auto* splitter = new wxSplitterWindow(this, wxID_ANY, wxDefaultPosition,
                                          wxDefaultSize,
                                          wxSP_THIN_SASH | wxSP_LIVE_UPDATE);
    splitter->SetMinimumPaneSize(120);

    // ── Top pane: profile form (scrollable so all fields are reachable) ──────────
    auto* formPane = new wxScrolledWindow(splitter, wxID_ANY, wxDefaultPosition,
                                          wxDefaultSize, wxVSCROLL);
    auto* formOuter = new wxBoxSizer(wxVERTICAL);

    auto* grid = new wxFlexGridSizer(2, wxSize(6, 4));
    grid->AddGrowableCol(1, 1);

    auto addRow = [&](const wxString& label, wxWindow* ctrl) {
        grid->Add(new wxStaticText(formPane, wxID_ANY, label),
                  0, wxALIGN_CENTER_VERTICAL | wxALL, 3);
        grid->Add(ctrl, 1, wxEXPAND | wxALL, 3);
    };

    m_name        = new wxTextCtrl(formPane, wxID_ANY);
    m_role        = new wxTextCtrl(formPane, wxID_ANY);
    m_nationality = new wxTextCtrl(formPane, wxID_ANY);
    m_years       = new wxSpinCtrlDouble(formPane, wxID_ANY, "", wxDefaultPosition,
                                          wxDefaultSize, wxSP_ARROW_KEYS, 0, 60, 0, 0.5);
    m_age         = new wxSpinCtrl(formPane, wxID_ANY, "", wxDefaultPosition,
                                    wxDefaultSize, wxSP_ARROW_KEYS, 0, 120, 0);

    addRow("Name:",             m_name);
    addRow("Role / Title:",     m_role);
    addRow("Nationality:",      m_nationality);
    addRow("Yrs in Country:",   m_years);
    addRow("Age:",              m_age);

    // Manager (Reports To) row
    m_managerChoice = new wxChoice(formPane, wxID_ANY);
    m_managerChoice->Append("(none)");
    m_managerIds.push_back(0);
    addRow("Reports To:",       m_managerChoice);

    // Friendliness slider
    auto* friendRow = new wxBoxSizer(wxHORIZONTAL);
    m_friendliness      = new wxSlider(formPane, ID_PEOPLE_FRIENDLINESS, 3, 1, 5,
                                        wxDefaultPosition, wxSize(120, -1));
    m_friendlinessLabel = new wxStaticText(formPane, wxID_ANY,
                                           wxString::FromUTF8(starBar(3)));
    friendRow->Add(m_friendliness, 1, wxEXPAND);
    friendRow->Add(m_friendlinessLabel, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 6);
    grid->Add(new wxStaticText(formPane, wxID_ANY, "Friendliness:"),
              0, wxALIGN_CENTER_VERTICAL | wxALL, 3);
    grid->Add(friendRow, 1, wxEXPAND | wxALL, 3);

    // Warmth slider
    auto* warmRow = new wxBoxSizer(wxHORIZONTAL);
    m_warmth      = new wxSlider(formPane, ID_PEOPLE_WARMTH, 3, 1, 5,
                                  wxDefaultPosition, wxSize(120, -1));
    m_warmthLabel = new wxStaticText(formPane, wxID_ANY,
                                      wxString::FromUTF8(starBar(3)));
    warmRow->Add(m_warmth, 1, wxEXPAND);
    warmRow->Add(m_warmthLabel, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 6);
    grid->Add(new wxStaticText(formPane, wxID_ANY, "Warmth:"),
              0, wxALIGN_CENTER_VERTICAL | wxALL, 3);
    grid->Add(warmRow, 1, wxEXPAND | wxALL, 3);

    m_commStyle = new wxTextCtrl(formPane, wxID_ANY, "", wxDefaultPosition,
                                  wxSize(-1, 52), wxTE_MULTILINE);
    addRow("Comm Style:", m_commStyle);

    m_notes = new wxTextCtrl(formPane, wxID_ANY, "", wxDefaultPosition,
                              wxSize(-1, 52), wxTE_MULTILINE);
    addRow("Notes:", m_notes);

    auto* btnRow = new wxBoxSizer(wxHORIZONTAL);
    btnRow->Add(new wxButton(formPane, ID_PEOPLE_SAVE, "Save"), 0, wxRIGHT, 8);
    btnRow->Add(new wxButton(formPane, ID_PEOPLE_DELETE, "Delete"), 0);

    formOuter->Add(grid, 0, wxEXPAND | wxALL, 8);
    formOuter->Add(btnRow, 0, wxLEFT | wxBOTTOM, 10);
    formPane->SetSizer(formOuter);
    formPane->SetScrollRate(0, 10);
    formPane->FitInside();

    // ── Bottom pane: notebook with Work History / Social / Org Links tabs ────────
    auto* bottomPane = new wxPanel(splitter);
    auto* bottomSizer = new wxBoxSizer(wxVERTICAL);
    auto* bottomBook = new wxNotebook(bottomPane, wxID_ANY);

    // ── Tab 1: Work History ──
    auto* tlPanel = new wxPanel(bottomBook);
    auto* tlSizer = new wxBoxSizer(wxVERTICAL);
    auto* tlHeader = new wxBoxSizer(wxHORIZONTAL);
    tlHeader->Add(new wxButton(tlPanel, ID_PEOPLE_ADD_EVENT, "+ Add"), 0, wxRIGHT, 4);
    tlHeader->Add(new wxButton(tlPanel, ID_PEOPLE_DEL_EVENT, "Del"),   0);
    m_eventList = new wxListBox(tlPanel, wxID_ANY, wxDefaultPosition,
                                 wxSize(-1, 70), 0, nullptr, wxLB_SINGLE);
    m_timeline  = wxWebView::New(tlPanel, wxID_ANY, "about:blank");
    tlSizer->Add(tlHeader, 0, wxEXPAND | wxALL, 6);
    tlSizer->Add(m_eventList, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
    tlSizer->Add(m_timeline, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
    tlPanel->SetSizer(tlSizer);
    bottomBook->AddPage(tlPanel, "Work History");

    // ── Tab 2: Social ──
    auto* socialPanel = new wxPanel(bottomBook);
    auto* socialSizer = new wxBoxSizer(wxVERTICAL);
    auto* socialHeader = new wxBoxSizer(wxHORIZONTAL);
    socialHeader->Add(new wxButton(socialPanel, ID_PEOPLE_ADD_SOCIAL, "+ Add"), 0, wxRIGHT, 4);
    socialHeader->Add(new wxButton(socialPanel, ID_PEOPLE_DEL_SOCIAL, "Del"),   0);
    m_socialEventList = new wxListBox(socialPanel, wxID_ANY, wxDefaultPosition,
                                       wxSize(-1, 70), 0, nullptr, wxLB_SINGLE);
    m_socialTimeline  = wxWebView::New(socialPanel, wxID_ANY, "about:blank");
    socialSizer->Add(socialHeader, 0, wxEXPAND | wxALL, 6);
    socialSizer->Add(m_socialEventList, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
    socialSizer->Add(m_socialTimeline, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
    socialPanel->SetSizer(socialSizer);
    bottomBook->AddPage(socialPanel, "Social");

    // ── Tab 3: Org Links ──
    auto* orgPanel = new wxPanel(bottomBook);
    auto* orgSizer = new wxBoxSizer(wxVERTICAL);
    auto* orgHeader = new wxBoxSizer(wxHORIZONTAL);
    orgHeader->Add(new wxButton(orgPanel, ID_PEOPLE_ADD_ORG, "+ Add"),    0, wxRIGHT, 4);
    orgHeader->Add(new wxButton(orgPanel, ID_PEOPLE_REMOVE_ORG, "Del"),   0);
    m_orgRelList = new wxListBox(orgPanel, wxID_ANY, wxDefaultPosition,
                                  wxDefaultSize, 0, nullptr, wxLB_SINGLE);
    orgSizer->Add(orgHeader, 0, wxEXPAND | wxALL, 6);
    orgSizer->Add(new wxStaticText(orgPanel, wxID_ANY,
                                    "Types: dotted-line, skip-level, cross-functional, peer, mentor, mentee"),
                  0, wxLEFT | wxBOTTOM, 6);
    orgSizer->Add(m_orgRelList, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
    orgPanel->SetSizer(orgSizer);
    bottomBook->AddPage(orgPanel, "Org Links");

    bottomSizer->Add(bottomBook, 1, wxEXPAND);
    bottomPane->SetSizer(bottomSizer);

    splitter->SplitHorizontally(formPane, bottomPane, 420);
    outerSizer->Add(splitter, 1, wxEXPAND);
    SetSizer(outerSizer);
}

void PeoplePanel::RefreshManagerChoices() {
    int savedId = m_currentId > 0 && m_managerChoice->GetCount() > 0
                  ? 0 : 0;
    // Find current selection
    int curSel = m_managerChoice->GetSelection();
    int currentManagerId = (curSel > 0 && curSel < (int)m_managerIds.size())
                           ? m_managerIds[curSel] : 0;

    m_managerChoice->Clear();
    m_managerIds.clear();
    m_managerChoice->Append("(none)");
    m_managerIds.push_back(0);

    for (auto& p : m_people) {
        if (p.id == m_currentId) continue;  // can't report to self
        m_managerChoice->Append(wxString::FromUTF8(p.name));
        m_managerIds.push_back(p.id);
    }
    // Restore selection
    m_managerChoice->SetSelection(0);
    for (size_t i = 0; i < m_managerIds.size(); i++) {
        if (m_managerIds[i] == currentManagerId) {
            m_managerChoice->SetSelection((int)i);
            break;
        }
    }
    (void)savedId;
}

void PeoplePanel::RefreshList() {
    m_people = Database::get().allPeople();
    m_list->Clear();
    for (auto& p : m_people)
        m_list->Append(wxString::FromUTF8(p.name));
    if (m_currentId > 0) {
        for (size_t i = 0; i < m_people.size(); i++) {
            if (m_people[i].id == m_currentId) {
                m_list->SetSelection((int)i);
                break;
            }
        }
    }
    RefreshManagerChoices();
}

void PeoplePanel::LoadPerson(int id) {
    m_currentId = id;
    auto opt = Database::get().getPerson(id);
    if (!opt) return;
    const auto& p = *opt;

    m_name->SetValue(wxString::FromUTF8(p.name));
    m_role->SetValue(wxString::FromUTF8(p.role));
    m_nationality->SetValue(wxString::FromUTF8(p.nationality));
    m_years->SetValue(p.yearsInCountry);
    m_age->SetValue(p.age);
    m_friendliness->SetValue(p.friendliness);
    m_warmth->SetValue(p.warmth);
    m_friendlinessLabel->SetLabel(wxString::FromUTF8(starBar(p.friendliness)));
    m_warmthLabel->SetLabel(wxString::FromUTF8(starBar(p.warmth)));
    m_commStyle->SetValue(wxString::FromUTF8(p.communicationStyle));
    m_notes->SetValue(wxString::FromUTF8(p.notes));

    // Manager choice — refresh choices excluding self first
    RefreshManagerChoices();
    m_managerChoice->SetSelection(0);
    for (size_t i = 0; i < m_managerIds.size(); i++) {
        if (m_managerIds[i] == p.managerId) {
            m_managerChoice->SetSelection((int)i);
            break;
        }
    }

    // Work events
    auto events = Database::get().personEvents(id, "professional");
    m_eventIds.clear();
    m_eventList->Clear();
    for (auto& ev : events) {
        m_eventIds.push_back(ev.id);
        std::string label = "[" + ev.eventDate + "] " + ev.content.substr(0, 55)
                          + (ev.content.size() > 55 ? "…" : "");
        m_eventList->Append(wxString::FromUTF8(label));
    }

    // Social events
    auto socialEvs = Database::get().personEvents(id, "social");
    m_socialEventIds.clear();
    m_socialEventList->Clear();
    for (auto& ev : socialEvs) {
        m_socialEventIds.push_back(ev.id);
        std::string label = "[" + ev.eventDate + "] " + ev.content.substr(0, 55)
                          + (ev.content.size() > 55 ? "…" : "");
        m_socialEventList->Append(wxString::FromUTF8(label));
    }

    RefreshTimeline();
    RefreshSocialTimeline();
    RefreshOrgRelationships();
}

void PeoplePanel::ClearForm() {
    m_currentId = 0;
    m_name->Clear(); m_role->Clear(); m_nationality->Clear();
    m_years->SetValue(0); m_age->SetValue(0);
    m_friendliness->SetValue(3); m_warmth->SetValue(3);
    m_friendlinessLabel->SetLabel(wxString::FromUTF8(starBar(3)));
    m_warmthLabel->SetLabel(wxString::FromUTF8(starBar(3)));
    m_commStyle->Clear(); m_notes->Clear();
    m_eventIds.clear(); m_eventList->Clear();
    m_socialEventIds.clear(); m_socialEventList->Clear();
    m_orgRels.clear(); m_orgRelList->Clear();
    m_timeline->SetPage("<html><body></body></html>", "");
    m_socialTimeline->SetPage("<html><body></body></html>", "");
    RefreshManagerChoices();
}

void PeoplePanel::SavePerson() {
    std::string name = m_name->GetValue().ToUTF8().data();
    if (name.empty()) { wxMessageBox("Name is required.", "Advisor", wxICON_WARNING); return; }

    int sel = m_managerChoice->GetSelection();
    int managerId = (sel >= 0 && sel < (int)m_managerIds.size()) ? m_managerIds[sel] : 0;

    Person p;
    p.id                 = m_currentId;
    p.name               = name;
    p.role               = m_role->GetValue().ToUTF8().data();
    p.nationality        = m_nationality->GetValue().ToUTF8().data();
    p.yearsInCountry     = m_years->GetValue();
    p.age                = m_age->GetValue();
    p.friendliness       = m_friendliness->GetValue();
    p.warmth             = m_warmth->GetValue();
    p.communicationStyle = m_commStyle->GetValue().ToUTF8().data();
    p.notes              = m_notes->GetValue().ToUTF8().data();
    p.managerId          = managerId;
    m_currentId = Database::get().savePerson(p);
    RefreshList();
}

void PeoplePanel::RefreshTimeline() {
    if (m_currentId == 0) { m_timeline->SetPage("<html><body></body></html>", ""); return; }
    auto events = Database::get().personEvents(m_currentId);
    auto person = Database::get().getPerson(m_currentId);
    std::ostringstream md;
    std::string name = person ? person->name : "Person";

    md << "## Timeline: " << name << "\n\n";
    if (person && person->managerId > 0)
        md << "_Reports to: **" << person->managerName << "**_\n\n";

    // Direct reports
    auto reports = Database::get().directReports(m_currentId);
    if (!reports.empty()) {
        md << "_Direct reports: ";
        for (size_t i = 0; i < reports.size(); i++) {
            if (i > 0) md << ", ";
            md << "**" << reports[i].name << "**";
        }
        md << "_\n\n";
    }

    if (events.empty()) {
        md << "_No entries yet. Click \"+ Add\" to record interactions._\n";
    } else {
        for (auto& ev : events) {
            md << "**" << ev.eventDate << "**\n\n" << ev.content << "\n\n---\n\n";
        }
    }
    m_timeline->SetPage(wxString::FromUTF8(BuildHTML(RenderMarkdown(md.str()), m_darkMode)), "");
}

void PeoplePanel::RefreshSocialTimeline() {
    if (m_currentId == 0) { m_socialTimeline->SetPage("<html><body></body></html>", ""); return; }
    auto events = Database::get().personEvents(m_currentId, "social");
    auto person = Database::get().getPerson(m_currentId);
    std::string name = person ? person->name : "Person";
    std::ostringstream md;
    md << "## Social History: " << name << "\n\n";
    if (events.empty()) {
        md << "_No social interactions recorded yet. Click \"+ Add\" to log drinks, chats, or shared stories._\n";
    } else {
        for (auto& ev : events) {
            md << "**" << ev.eventDate << "**\n\n" << ev.content << "\n\n---\n\n";
        }
    }
    m_socialTimeline->SetPage(wxString::FromUTF8(BuildHTML(RenderMarkdown(md.str()), m_darkMode)), "");
}

void PeoplePanel::RefreshOrgRelationships() {
    m_orgRels.clear();
    m_orgRelList->Clear();
    if (m_currentId == 0) return;
    m_orgRels = Database::get().orgRelationships(m_currentId);
    for (auto& r : m_orgRels) {
        std::string label = r.relationshipType + ": " + r.relatedPersonName;
        m_orgRelList->Append(wxString::FromUTF8(label));
    }
}

// ── Event handlers ────────────────────────────────────────────────────────────

void PeoplePanel::OnListSelect(wxCommandEvent&) {
    int sel = m_list->GetSelection();
    if (sel < 0 || sel >= (int)m_people.size()) return;
    LoadPerson(m_people[sel].id);
}

void PeoplePanel::OnNew(wxCommandEvent&) {
    m_list->SetSelection(wxNOT_FOUND);
    ClearForm();
    m_name->SetFocus();
}

void PeoplePanel::OnSave(wxCommandEvent&) { SavePerson(); }

void PeoplePanel::OnDelete(wxCommandEvent&) {
    if (m_currentId == 0) return;
    auto person = Database::get().getPerson(m_currentId);
    std::string name = person ? person->name : "this person";
    if (wxMessageBox("Delete " + name + "? This cannot be undone.",
                     "Confirm Delete", wxYES_NO | wxICON_WARNING) != wxYES) return;
    Database::get().deletePerson(m_currentId);
    ClearForm();
    RefreshList();
}

void PeoplePanel::AddEventWithCategory(const std::string& category) {
    if (m_currentId == 0) {
        wxMessageBox("Save a person first.", "Advisor", wxICON_INFORMATION);
        return;
    }
    wxString caption = category == "social" ? "Add Social Interaction" : "Add Work History Entry";
    wxTextEntryDialog dateDlg(this, "Date (YYYY-MM-DD):", caption,
                              wxDateTime::Now().FormatISODate().ToUTF8().data());
    if (dateDlg.ShowModal() != wxID_OK) return;
    std::string date = dateDlg.GetValue().ToUTF8().data();

    wxString prompt = category == "social"
        ? "Describe the interaction (drinks, coffee, shared story, etc.):"
        : "Describe what happened (markdown supported):";
    wxTextEntryDialog contentDlg(this, prompt, caption, "", wxOK | wxCANCEL | wxTE_MULTILINE);
    contentDlg.SetSize(500, 280);
    if (contentDlg.ShowModal() != wxID_OK) return;
    std::string content = contentDlg.GetValue().ToUTF8().data();
    if (content.empty()) return;

    PersonEvent ev;
    ev.personId  = m_currentId;
    ev.eventDate = date;
    ev.content   = content;
    ev.category  = category;
    Database::get().addPersonEvent(ev);
    LoadPerson(m_currentId);
}

void PeoplePanel::OnAddEvent(wxCommandEvent&)        { AddEventWithCategory("professional"); }
void PeoplePanel::OnAddSocialEvent(wxCommandEvent&)  { AddEventWithCategory("social"); }

void PeoplePanel::OnDeleteEvent(wxCommandEvent&) {
    int sel = m_eventList->GetSelection();
    if (sel < 0 || sel >= (int)m_eventIds.size()) return;
    if (wxMessageBox("Delete this work history entry?", "Confirm",
                     wxYES_NO | wxICON_WARNING) != wxYES) return;
    Database::get().deletePersonEvent(m_eventIds[sel]);
    LoadPerson(m_currentId);
}

void PeoplePanel::OnDeleteSocialEvent(wxCommandEvent&) {
    int sel = m_socialEventList->GetSelection();
    if (sel < 0 || sel >= (int)m_socialEventIds.size()) return;
    if (wxMessageBox("Delete this social entry?", "Confirm",
                     wxYES_NO | wxICON_WARNING) != wxYES) return;
    Database::get().deletePersonEvent(m_socialEventIds[sel]);
    LoadPerson(m_currentId);
}

void PeoplePanel::OnAddOrgRel(wxCommandEvent&) {
    if (m_currentId == 0) {
        wxMessageBox("Save a person first.", "Advisor", wxICON_INFORMATION);
        return;
    }
    // Build list of other people
    wxArrayString names;
    std::vector<int> ids;
    for (auto& p : m_people) {
        if (p.id == m_currentId) continue;
        bool already = false;
        for (auto& r : m_orgRels) if (r.relatedPersonId == p.id) { already = true; break; }
        if (!already) { names.Add(wxString::FromUTF8(p.name)); ids.push_back(p.id); }
    }
    if (names.IsEmpty()) {
        wxMessageBox("No other people available to link.", "Advisor", wxICON_INFORMATION);
        return;
    }
    wxSingleChoiceDialog personDlg(this, "Select person:", "Add Org Relationship", names);
    if (personDlg.ShowModal() != wxID_OK) return;
    int relatedId = ids[personDlg.GetSelection()];

    wxArrayString types;
    types.Add("dotted-line"); types.Add("skip-level"); types.Add("cross-functional");
    types.Add("peer"); types.Add("mentor"); types.Add("mentee");
    wxSingleChoiceDialog typeDlg(this, "Relationship type:", "Add Org Relationship", types);
    if (typeDlg.ShowModal() != wxID_OK) return;
    std::string relType = types[typeDlg.GetSelection()].ToUTF8().data();

    OrgRelationship r;
    r.personId = m_currentId; r.relatedPersonId = relatedId; r.relationshipType = relType;
    Database::get().addOrgRelationship(r);
    RefreshOrgRelationships();
}

void PeoplePanel::OnRemoveOrgRel(wxCommandEvent&) {
    int sel = m_orgRelList->GetSelection();
    if (sel < 0 || sel >= (int)m_orgRels.size()) return;
    if (wxMessageBox("Remove this org relationship?", "Confirm",
                     wxYES_NO | wxICON_WARNING) != wxYES) return;
    Database::get().removeOrgRelationship(m_currentId, m_orgRels[sel].relatedPersonId);
    RefreshOrgRelationships();
}

void PeoplePanel::OnFriendlinessChange(wxCommandEvent&) {
    m_friendlinessLabel->SetLabel(wxString::FromUTF8(starBar(m_friendliness->GetValue())));
}
void PeoplePanel::OnWarmthChange(wxCommandEvent&) {
    m_warmthLabel->SetLabel(wxString::FromUTF8(starBar(m_warmth->GetValue())));
}
