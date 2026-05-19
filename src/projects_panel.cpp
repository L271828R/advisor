#include "projects_panel.h"
#include "database.h"
#include "markdown.h"
#include "html_template.h"
#include <wx/msgdlg.h>
#include <wx/textdlg.h>
#include <wx/statline.h>
#include <wx/choicdlg.h>
#include <sstream>

enum {
    ID_PROJ_LIST = wxID_HIGHEST + 200,
    ID_PROJ_NEW,
    ID_PROJ_SAVE,
    ID_PROJ_DELETE,
    ID_PROJ_ADD_MEMBER,
    ID_PROJ_REMOVE_MEMBER,
    ID_PROJ_ADD_EVENT,
    ID_PROJ_DELETE_EVENT,
};

wxBEGIN_EVENT_TABLE(ProjectsPanel, wxPanel)
    EVT_LISTBOX(ID_PROJ_LIST, ProjectsPanel::OnProjectSelect)
    EVT_BUTTON(ID_PROJ_NEW, ProjectsPanel::OnNew)
    EVT_BUTTON(ID_PROJ_SAVE, ProjectsPanel::OnSave)
    EVT_BUTTON(ID_PROJ_DELETE, ProjectsPanel::OnDelete)
    EVT_BUTTON(ID_PROJ_ADD_MEMBER, ProjectsPanel::OnAddMember)
    EVT_BUTTON(ID_PROJ_REMOVE_MEMBER, ProjectsPanel::OnRemoveMember)
    EVT_BUTTON(ID_PROJ_ADD_EVENT, ProjectsPanel::OnAddEvent)
    EVT_BUTTON(ID_PROJ_DELETE_EVENT, ProjectsPanel::OnDeleteEvent)
wxEND_EVENT_TABLE()

ProjectsPanel::ProjectsPanel(wxWindow* parent, bool darkMode)
    : wxPanel(parent), m_darkMode(darkMode) {
    BuildUI();
    RefreshProjectList();
}

void ProjectsPanel::SetDarkMode(bool dark) {
    m_darkMode = dark;
    RefreshTimeline();
}

void ProjectsPanel::BuildUI() {
    auto* outerSizer = new wxBoxSizer(wxHORIZONTAL);

    // ── Left: project list ────────────────────────────────────────────────────
    auto* leftPanel = new wxPanel(this);
    auto* leftSizer = new wxBoxSizer(wxVERTICAL);
    leftSizer->Add(new wxStaticText(leftPanel, wxID_ANY, "Projects"), 0, wxALL, 8);
    m_projectList = new wxListBox(leftPanel, ID_PROJ_LIST, wxDefaultPosition, wxDefaultSize, 0, nullptr, wxLB_SINGLE);
    leftSizer->Add(m_projectList, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
    leftSizer->Add(new wxButton(leftPanel, ID_PROJ_NEW, "New Project"), 0, wxEXPAND | wxALL, 6);
    leftPanel->SetSizer(leftSizer);
    outerSizer->Add(leftPanel, 0, wxEXPAND);
    outerSizer->Add(new wxStaticLine(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLI_VERTICAL), 0, wxEXPAND | wxTOP | wxBOTTOM, 4);

    // ── Right: notebook ───────────────────────────────────────────────────────
    auto* rightPanel = new wxPanel(this);
    auto* rightSizer = new wxBoxSizer(wxVERTICAL);

    auto* nb = new wxNotebook(rightPanel, wxID_ANY);

    // Details tab
    auto* detailsPage = new wxScrolledWindow(nb);
    detailsPage->SetScrollRate(0, 12);
    auto* detailsSizer = new wxFlexGridSizer(2, wxSize(8, 6));
    detailsSizer->AddGrowableCol(1, 1);

    auto addRow = [&](const wxString& label, wxWindow* ctrl, wxSizer* sizer, wxWindow* parent) {
        sizer->Add(new wxStaticText(parent, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL | wxALL, 4);
        sizer->Add(ctrl, 1, wxEXPAND | wxALL, 4);
    };

    m_name = new wxTextCtrl(detailsPage, wxID_ANY);
    addRow("Name:", m_name, detailsSizer, detailsPage);

    m_description = new wxTextCtrl(detailsPage, wxID_ANY, "", wxDefaultPosition, wxSize(-1, 80), wxTE_MULTILINE);
    addRow("Description:", m_description, detailsSizer, detailsPage);

    m_startDate = new wxTextCtrl(detailsPage, wxID_ANY);
    addRow("Start Date:", m_startDate, detailsSizer, detailsPage);

    wxArrayString statuses;
    statuses.Add("active"); statuses.Add("completed"); statuses.Add("on-hold"); statuses.Add("planning");
    m_status = new wxChoice(detailsPage, wxID_ANY, wxDefaultPosition, wxDefaultSize, statuses);
    m_status->SetSelection(0);
    addRow("Status:", m_status, detailsSizer, detailsPage);

    detailsPage->SetSizer(detailsSizer);

    auto* detailsBtnRow = new wxBoxSizer(wxHORIZONTAL);
    detailsBtnRow->Add(new wxButton(rightPanel, ID_PROJ_SAVE, "Save Project"), 0, wxRIGHT, 8);
    detailsBtnRow->Add(new wxButton(rightPanel, ID_PROJ_DELETE, "Delete Project"), 0);

    // Members tab
    auto* membersPage = new wxPanel(nb);
    auto* membersSizer = new wxBoxSizer(wxVERTICAL);
    m_memberList = new wxListBox(membersPage, wxID_ANY, wxDefaultPosition, wxDefaultSize, 0, nullptr, wxLB_SINGLE);
    auto* memberBtnRow = new wxBoxSizer(wxHORIZONTAL);
    memberBtnRow->Add(new wxButton(membersPage, ID_PROJ_ADD_MEMBER, "+ Add Member"), 0, wxRIGHT, 6);
    memberBtnRow->Add(new wxButton(membersPage, ID_PROJ_REMOVE_MEMBER, "Remove"), 0);
    membersSizer->Add(new wxStaticText(membersPage, wxID_ANY, "Team members on this project:"), 0, wxALL, 8);
    membersSizer->Add(m_memberList, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
    membersSizer->Add(memberBtnRow, 0, wxLEFT | wxBOTTOM, 8);
    membersPage->SetSizer(membersSizer);

    // Timeline tab
    auto* timelinePage = new wxPanel(nb);
    auto* timelineSizer = new wxBoxSizer(wxVERTICAL);
    auto* tlBtnRow = new wxBoxSizer(wxHORIZONTAL);
    tlBtnRow->Add(new wxButton(timelinePage, ID_PROJ_ADD_EVENT, "+ Add Event"), 0, wxRIGHT, 6);
    tlBtnRow->Add(new wxButton(timelinePage, ID_PROJ_DELETE_EVENT, "Delete Selected"), 0);

    m_eventListCtrl = new wxListCtrl(timelinePage, wxID_ANY, wxDefaultPosition, wxSize(-1, 120),
                                     wxLC_REPORT | wxLC_SINGLE_SEL);
    m_eventListCtrl->InsertColumn(0, "Date", wxLIST_FORMAT_LEFT, 100);
    m_eventListCtrl->InsertColumn(1, "Type", wxLIST_FORMAT_LEFT, 80);
    m_eventListCtrl->InsertColumn(2, "Summary", wxLIST_FORMAT_LEFT, 300);

    m_timeline = wxWebView::New(timelinePage, wxID_ANY, "about:blank");
    timelineSizer->Add(tlBtnRow, 0, wxALL, 8);
    timelineSizer->Add(m_eventListCtrl, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
    timelineSizer->Add(m_timeline, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
    timelinePage->SetSizer(timelineSizer);

    nb->AddPage(detailsPage, "Details");
    nb->AddPage(membersPage, "Members");
    nb->AddPage(timelinePage, "Timeline");

    rightSizer->Add(nb, 1, wxEXPAND | wxALL, 4);
    rightSizer->Add(detailsBtnRow, 0, wxLEFT | wxBOTTOM, 8);
    rightPanel->SetSizer(rightSizer);

    outerSizer->Add(rightPanel, 1, wxEXPAND);
    SetSizer(outerSizer);
}

void ProjectsPanel::RefreshProjectList() {
    m_projects = Database::get().allProjects();
    m_projectList->Clear();
    for (auto& p : m_projects)
        m_projectList->Append(wxString::FromUTF8(p.name));
    if (m_currentId > 0) {
        for (size_t i = 0; i < m_projects.size(); i++) {
            if (m_projects[i].id == m_currentId) {
                m_projectList->SetSelection((int)i);
                break;
            }
        }
    }
}

void ProjectsPanel::LoadProject(int id) {
    m_currentId = id;
    auto opt = Database::get().getProject(id);
    if (!opt) return;
    const auto& p = *opt;
    m_name->SetValue(wxString::FromUTF8(p.name));
    m_description->SetValue(wxString::FromUTF8(p.description));
    m_startDate->SetValue(wxString::FromUTF8(p.startDate));
    // Set status choice
    wxArrayString statuses; statuses.Add("active"); statuses.Add("completed"); statuses.Add("on-hold"); statuses.Add("planning");
    for (size_t i = 0; i < statuses.size(); i++) {
        if (statuses[i] == wxString::FromUTF8(p.status)) { m_status->SetSelection((int)i); break; }
    }
    RefreshMembers();
    RefreshTimeline();
}

void ProjectsPanel::ClearForm() {
    m_currentId = 0;
    m_name->Clear(); m_description->Clear(); m_startDate->Clear();
    m_status->SetSelection(0);
    m_memberList->Clear(); m_memberPersonIds.clear();
    m_eventListCtrl->DeleteAllItems(); m_events.clear(); m_eventIds.clear();
    m_timeline->SetPage("<html><body></body></html>", "");
}

void ProjectsPanel::SaveProject() {
    std::string name = m_name->GetValue().ToUTF8().data();
    if (name.empty()) { wxMessageBox("Project name is required.", "Advisor", wxICON_WARNING); return; }
    Project p;
    p.id          = m_currentId;
    p.name        = name;
    p.description = m_description->GetValue().ToUTF8().data();
    p.startDate   = m_startDate->GetValue().ToUTF8().data();
    p.status      = m_status->GetString(m_status->GetSelection()).ToUTF8().data();
    int newId = Database::get().saveProject(p);
    m_currentId = newId;
    RefreshProjectList();
}

void ProjectsPanel::RefreshMembers() {
    m_memberList->Clear();
    m_memberPersonIds.clear();
    if (m_currentId == 0) return;
    auto members = Database::get().projectMembers(m_currentId);
    for (auto& m : members) {
        m_memberPersonIds.push_back(m.personId);
        std::string label = m.personName;
        if (!m.memberRole.empty()) label += " (" + m.memberRole + ")";
        m_memberList->Append(wxString::FromUTF8(label));
    }
}

void ProjectsPanel::RefreshTimeline() {
    if (m_currentId == 0) {
        m_timeline->SetPage("<html><body></body></html>", "");
        m_eventListCtrl->DeleteAllItems();
        return;
    }
    m_events = Database::get().projectEvents(m_currentId);
    m_eventIds.clear();
    m_eventListCtrl->DeleteAllItems();

    for (size_t i = 0; i < m_events.size(); i++) {
        const auto& ev = m_events[i];
        m_eventIds.push_back(ev.id);
        m_eventListCtrl->InsertItem((long)i, wxString::FromUTF8(ev.eventDate));
        m_eventListCtrl->SetItem((long)i, 1, wxString::FromUTF8(ev.eventType));
        std::string summary = ev.content.substr(0, 80) + (ev.content.size() > 80 ? "..." : "");
        m_eventListCtrl->SetItem((long)i, 2, wxString::FromUTF8(summary));
    }

    // Build HTML timeline
    std::ostringstream md;
    auto proj = Database::get().getProject(m_currentId);
    if (proj) md << "## Timeline: " << proj->name << "\n\n";

    if (m_events.empty()) {
        md << "_No events yet. Click \"+ Add Event\" to start building the timeline._\n";
    } else {
        for (auto& ev : m_events) {
            std::string typeEmoji;
            if      (ev.eventType == "success")   typeEmoji = "✅";
            else if (ev.eventType == "issue")     typeEmoji = "⚠️";
            else if (ev.eventType == "milestone") typeEmoji = "🏁";
            else                                  typeEmoji = "📝";

            md << "### " << typeEmoji << " " << ev.eventDate << " — " << ev.eventType << "\n\n";
            md << ev.content << "\n\n";
            if (!ev.linkedPersonNames.empty()) {
                md << "_Involved: ";
                for (size_t k = 0; k < ev.linkedPersonNames.size(); k++) {
                    if (k > 0) md << ", ";
                    md << ev.linkedPersonNames[k];
                }
                md << "_\n\n";
            }
            md << "---\n\n";
        }
    }
    m_timeline->SetPage(wxString::FromUTF8(BuildHTML(RenderMarkdown(md.str()), m_darkMode)), "");
}

void ProjectsPanel::OnProjectSelect(wxCommandEvent&) {
    int sel = m_projectList->GetSelection();
    if (sel < 0 || sel >= (int)m_projects.size()) return;
    LoadProject(m_projects[sel].id);
}

void ProjectsPanel::OnNew(wxCommandEvent&) {
    m_projectList->SetSelection(wxNOT_FOUND);
    ClearForm();
    m_name->SetFocus();
}

void ProjectsPanel::OnSave(wxCommandEvent&) { SaveProject(); }

void ProjectsPanel::OnDelete(wxCommandEvent&) {
    if (m_currentId == 0) return;
    auto proj = Database::get().getProject(m_currentId);
    std::string name = proj ? proj->name : "this project";
    int r = wxMessageBox("Delete \"" + name + "\" and all its data?",
                         "Confirm Delete", wxYES_NO | wxICON_WARNING);
    if (r != wxYES) return;
    Database::get().deleteProject(m_currentId);
    ClearForm();
    RefreshProjectList();
}

void ProjectsPanel::OnAddMember(wxCommandEvent&) {
    if (m_currentId == 0) {
        wxMessageBox("Save the project first before adding members.", "Advisor", wxICON_INFORMATION);
        return;
    }
    // Build list of people not already members
    auto allPeople = Database::get().allPeople();
    std::vector<int> available;
    wxArrayString choices;
    for (auto& p : allPeople) {
        bool already = false;
        for (int pid : m_memberPersonIds) if (pid == p.id) { already = true; break; }
        if (!already) { available.push_back(p.id); choices.Add(wxString::FromUTF8(p.name)); }
    }
    if (choices.IsEmpty()) {
        wxMessageBox("All people are already on this project, or no people exist. Add people in the People tab first.", "Advisor", wxICON_INFORMATION);
        return;
    }
    wxSingleChoiceDialog dlg(this, "Select person to add:", "Add Member", choices);
    if (dlg.ShowModal() != wxID_OK) return;
    int idx = dlg.GetSelection();

    wxTextEntryDialog roleDlg(this, "Role on this project (optional):", "Add Member");
    std::string role;
    if (roleDlg.ShowModal() == wxID_OK)
        role = roleDlg.GetValue().ToUTF8().data();

    Database::get().addProjectMember(m_currentId, available[idx], role);
    RefreshMembers();
}

void ProjectsPanel::OnRemoveMember(wxCommandEvent&) {
    int sel = m_memberList->GetSelection();
    if (sel < 0 || sel >= (int)m_memberPersonIds.size()) return;
    int r = wxMessageBox("Remove this member from the project?", "Confirm", wxYES_NO | wxICON_WARNING);
    if (r != wxYES) return;
    Database::get().removeProjectMember(m_currentId, m_memberPersonIds[sel]);
    RefreshMembers();
}

void ProjectsPanel::OnAddEvent(wxCommandEvent&) {
    if (m_currentId == 0) {
        wxMessageBox("Save the project first.", "Advisor", wxICON_INFORMATION);
        return;
    }

    wxTextEntryDialog dateDlg(this, "Event date (YYYY-MM-DD):", "Add Timeline Event",
                              wxDateTime::Now().FormatISODate().ToUTF8().data());
    if (dateDlg.ShowModal() != wxID_OK) return;
    std::string date = dateDlg.GetValue().ToUTF8().data();

    wxArrayString types; types.Add("note"); types.Add("issue"); types.Add("success"); types.Add("milestone");
    wxSingleChoiceDialog typeDlg(this, "Event type:", "Add Timeline Event", types);
    if (typeDlg.ShowModal() != wxID_OK) return;
    std::string type = types[typeDlg.GetSelection()].ToUTF8().data();

    wxTextEntryDialog contentDlg(this, "Describe the event (markdown supported):", "Add Timeline Event",
                                 "", wxOK | wxCANCEL | wxTE_MULTILINE);
    contentDlg.SetSize(500, 300);
    if (contentDlg.ShowModal() != wxID_OK) return;
    std::string content = contentDlg.GetValue().ToUTF8().data();
    if (content.empty()) return;

    // Optionally link people
    auto members = Database::get().projectMembers(m_currentId);
    std::vector<int> linkedIds;
    if (!members.empty()) {
        wxArrayString memberNames;
        for (auto& m : members) memberNames.Add(wxString::FromUTF8(m.personName));
        wxMultiChoiceDialog linkDlg(this, "Link people involved (optional):", "Add Timeline Event", memberNames);
        if (linkDlg.ShowModal() == wxID_OK) {
            auto sel = linkDlg.GetSelections();
            for (int idx : sel) linkedIds.push_back(members[idx].personId);
        }
    }

    ProjectEvent ev;
    ev.projectId      = m_currentId;
    ev.eventDate      = date;
    ev.eventType      = type;
    ev.content        = content;
    ev.linkedPersonIds = linkedIds;
    Database::get().addProjectEvent(ev);
    RefreshTimeline();
}

void ProjectsPanel::OnDeleteEvent(wxCommandEvent&) {
    long sel = m_eventListCtrl->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
    if (sel < 0 || sel >= (long)m_eventIds.size()) return;
    int r = wxMessageBox("Delete this timeline event?", "Confirm", wxYES_NO | wxICON_WARNING);
    if (r != wxYES) return;
    Database::get().deleteProjectEvent(m_eventIds[sel]);
    RefreshTimeline();
}
