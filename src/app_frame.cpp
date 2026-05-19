#include "app_frame.h"
#include "database.h"
#include "logger.h"
#include <wx/config.h>
#include <wx/menu.h>

enum {
    ID_DARK_MODE = wxID_HIGHEST + 500,
};

wxBEGIN_EVENT_TABLE(AppFrame, wxFrame)
    EVT_MENU(ID_DARK_MODE, AppFrame::OnDarkMode)
    EVT_MENU(wxID_ABOUT, AppFrame::OnAbout)
    EVT_NOTEBOOK_PAGE_CHANGED(wxID_ANY, AppFrame::OnNotebookChange)
wxEND_EVENT_TABLE()

AppFrame::AppFrame()
    : wxFrame(nullptr, wxID_ANY, "Advisor — ADHD Workplace Navigator",
              wxDefaultPosition, wxSize(1100, 760)) {

    // Load persisted dark mode pref
    wxConfig cfg("Advisor");
    m_darkMode = cfg.ReadBool("darkMode", false);

    // Menu
    auto* menuView = new wxMenu;
    auto* darkItem = menuView->AppendCheckItem(ID_DARK_MODE, "Dark Mode\tCtrl+D");
    darkItem->Check(m_darkMode);
    auto* menuHelp = new wxMenu;
    menuHelp->Append(wxID_ABOUT, "&About Advisor");
    auto* menuBar = new wxMenuBar;
    menuBar->Append(menuView, "&View");
    menuBar->Append(menuHelp, "&Help");
    SetMenuBar(menuBar);

    // Initialise DB (opens / creates ~/.advisor/advisor.db)
    try { Database::get(); }
    catch (const std::exception& e) {
        wxMessageBox(wxString::FromUTF8(e.what()), "Database Error", wxICON_ERROR);
    }

    // Notebook
    m_notebook = new wxNotebook(this, wxID_ANY);

    m_me       = new MePanel(m_notebook, m_darkMode);
    m_people   = new PeoplePanel(m_notebook, m_darkMode);
    m_projects = new ProjectsPanel(m_notebook, m_darkMode);
    m_chat     = new ChatPanel(m_notebook, m_darkMode);

    m_notebook->AddPage(m_me,       "Me");
    m_notebook->AddPage(m_people,   "People");
    m_notebook->AddPage(m_projects, "Projects");
    m_notebook->AddPage(m_chat,     "Chat");

    auto* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(m_notebook, 1, wxEXPAND);
    SetSizer(sizer);

    Centre();
    Logger::get().log("AppFrame created");
}

void AppFrame::OnDarkMode(wxCommandEvent& evt) {
    m_darkMode = evt.IsChecked();
    wxConfig cfg("Advisor");
    cfg.Write("darkMode", m_darkMode);
    m_me->SetDarkMode(m_darkMode);
    m_people->SetDarkMode(m_darkMode);
    m_projects->SetDarkMode(m_darkMode);
    m_chat->SetDarkMode(m_darkMode);
}

void AppFrame::OnAbout(wxCommandEvent&) {
    wxMessageBox(
        "Advisor — ADHD Workplace Navigator\n\n"
        "Helps you understand team members and navigate projects "
        "with ADHD-friendly context and advisor commentary.\n\n"
        "Store your coworker profiles in People, build projects "
        "with timelines in Projects, then ask questions in Chat.",
        "About Advisor", wxICON_INFORMATION);
}

void AppFrame::OnNotebookChange(wxBookCtrlEvent& evt) {
    // When switching to Chat (now page 3), refresh its project list
    int page = evt.GetSelection();
    if (page == 3 && m_chat)
        m_chat->RefreshProjectList();
    evt.Skip();
}
