#pragma once
#include <wx/wx.h>
#include <wx/notebook.h>
#include "me_panel.h"
#include "people_panel.h"
#include "projects_panel.h"
#include "chat_panel.h"

class AppFrame : public wxFrame {
public:
    AppFrame();

private:
    void OnDarkMode(wxCommandEvent&);
    void OnAbout(wxCommandEvent&);
    void OnNotebookChange(wxBookCtrlEvent&);

    bool m_darkMode = false;
    wxNotebook*    m_notebook = nullptr;
    MePanel*       m_me       = nullptr;
    PeoplePanel*   m_people   = nullptr;
    ProjectsPanel* m_projects = nullptr;
    ChatPanel*     m_chat     = nullptr;

    wxDECLARE_EVENT_TABLE();
};
