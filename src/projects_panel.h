#pragma once
#include <wx/wx.h>
#include <wx/listbox.h>
#include <wx/listctrl.h>
#include <wx/choice.h>
#include <wx/splitter.h>
#include <wx/notebook.h>
#include <wx/webview.h>
#include "models.h"
#include <vector>

class ProjectsPanel : public wxPanel {
public:
    ProjectsPanel(wxWindow* parent, bool darkMode);
    void SetDarkMode(bool dark);

private:
    void BuildUI();
    void RefreshProjectList();
    void LoadProject(int id);
    void ClearForm();
    void SaveProject();
    void RefreshMembers();
    void RefreshTimeline();

    void OnProjectSelect(wxCommandEvent&);
    void OnNew(wxCommandEvent&);
    void OnSave(wxCommandEvent&);
    void OnDelete(wxCommandEvent&);
    void OnAddMember(wxCommandEvent&);
    void OnRemoveMember(wxCommandEvent&);
    void OnAddEvent(wxCommandEvent&);
    void OnDeleteEvent(wxCommandEvent&);

    bool m_darkMode = false;
    std::vector<Project> m_projects;
    int m_currentId = 0;

    // Left side
    wxListBox*  m_projectList = nullptr;

    // Details tab
    wxTextCtrl* m_name = nullptr;
    wxTextCtrl* m_description = nullptr;
    wxTextCtrl* m_startDate = nullptr;
    wxChoice*   m_status = nullptr;

    // Members tab
    wxListBox*  m_memberList = nullptr;
    std::vector<int> m_memberPersonIds;

    // Timeline tab
    wxWebView*  m_timeline = nullptr;
    std::vector<int> m_eventIds;
    wxListCtrl* m_eventListCtrl = nullptr;
    std::vector<ProjectEvent> m_events;

    wxDECLARE_EVENT_TABLE();
};
