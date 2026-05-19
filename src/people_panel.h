#pragma once
#include <wx/wx.h>
#include <wx/listbox.h>
#include <wx/slider.h>
#include <wx/spinctrl.h>
#include <wx/webview.h>
#include <wx/splitter.h>
#include <wx/choice.h>
#include <wx/notebook.h>
#include "models.h"
#include <vector>

class PeoplePanel : public wxPanel {
public:
    PeoplePanel(wxWindow* parent, bool darkMode);
    void SetDarkMode(bool dark);

private:
    void BuildUI();
    void RefreshList();
    void RefreshManagerChoices();
    void LoadPerson(int id);
    void ClearForm();
    void SavePerson();
    void RefreshTimeline();
    void RefreshSocialTimeline();
    void RefreshOrgRelationships();
    void AddEventWithCategory(const std::string& category);

    void OnListSelect(wxCommandEvent&);
    void OnNew(wxCommandEvent&);
    void OnSave(wxCommandEvent&);
    void OnDelete(wxCommandEvent&);
    void OnAddEvent(wxCommandEvent&);
    void OnDeleteEvent(wxCommandEvent&);
    void OnAddSocialEvent(wxCommandEvent&);
    void OnDeleteSocialEvent(wxCommandEvent&);
    void OnAddOrgRel(wxCommandEvent&);
    void OnRemoveOrgRel(wxCommandEvent&);
    void OnFriendlinessChange(wxCommandEvent&);
    void OnWarmthChange(wxCommandEvent&);

    bool m_darkMode = false;
    std::vector<Person> m_people;
    int m_currentId = 0;

    // Left side
    wxListBox* m_list = nullptr;

    // Form (top-right pane)
    wxTextCtrl*       m_name        = nullptr;
    wxTextCtrl*       m_role        = nullptr;
    wxTextCtrl*       m_nationality = nullptr;
    wxSpinCtrlDouble* m_years       = nullptr;
    wxSpinCtrl*       m_age         = nullptr;
    wxSlider*         m_friendliness      = nullptr;
    wxStaticText*     m_friendlinessLabel = nullptr;
    wxSlider*         m_warmth      = nullptr;
    wxStaticText*     m_warmthLabel = nullptr;
    wxTextCtrl*       m_commStyle   = nullptr;
    wxTextCtrl*       m_notes       = nullptr;
    wxChoice*         m_managerChoice = nullptr;
    std::vector<int>  m_managerIds;

    // Bottom-right pane (notebook tabs)
    wxWebView*  m_timeline        = nullptr;
    wxListBox*  m_eventList       = nullptr;
    std::vector<int> m_eventIds;

    wxWebView*  m_socialTimeline  = nullptr;
    wxListBox*  m_socialEventList = nullptr;
    std::vector<int> m_socialEventIds;

    wxListBox*  m_orgRelList = nullptr;
    std::vector<OrgRelationship> m_orgRels;

    wxDECLARE_EVENT_TABLE();
};
