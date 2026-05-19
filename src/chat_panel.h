#pragma once
#include <wx/wx.h>
#include <wx/choice.h>
#include <wx/combobox.h>
#include <wx/webview.h>
#include "llm.h"
#include "models.h"
#include <vector>
#include <atomic>

class ChatPanel : public wxPanel {
public:
    ChatPanel(wxWindow* parent, bool darkMode);
    void SetDarkMode(bool dark);
    void RefreshProjectList();

private:
    void BuildUI();
    void RenderConversation();
    void UpdateBackendFields();
    void OnAsk(wxCommandEvent&);
    void OnClear(wxCommandEvent&);
    void OnProjectChange(wxCommandEvent&);
    void OnBackendChange(wxCommandEvent&);
    void OnApiKeyChange(wxCommandEvent&);
    void OnOllamaModelChange(wxCommandEvent&);
    void OnOllamaRefresh(wxCommandEvent&);

    bool m_darkMode = false;
    std::vector<Project> m_projects;
    int m_currentProjectId = 0;

    LLMConfig m_llmCfg;
    std::atomic<bool> m_busy{false};

    wxChoice*   m_projectChoice  = nullptr;
    wxChoice*   m_backendChoice  = nullptr;
    // API key row (shown only for API backend)
    wxSizer*    m_apiKeySizer    = nullptr;
    wxTextCtrl* m_apiKey         = nullptr;
    // Ollama row (shown only for Ollama backend)
    wxSizer*    m_ollamaSizer    = nullptr;
    wxComboBox* m_ollamaBox      = nullptr;

    wxWebView*    m_webView     = nullptr;
    wxTextCtrl*   m_input       = nullptr;
    wxButton*     m_askBtn      = nullptr;
    wxStaticText* m_statusLabel = nullptr;

    wxDECLARE_EVENT_TABLE();
};
