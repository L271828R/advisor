#include "chat_panel.h"
#include "database.h"
#include "context_builder.h"
#include "markdown.h"
#include "html_template.h"
#include "logger.h"
#include <wx/config.h>
#include <wx/statline.h>
#include <sstream>
#include <thread>
#include <cstdio>

enum {
    ID_CHAT_PROJECT       = wxID_HIGHEST + 300,
    ID_CHAT_BACKEND,
    ID_CHAT_APIKEY,
    ID_CHAT_OLLAMA_MODEL,
    ID_CHAT_OLLAMA_REFRESH,
    ID_CHAT_ASK,
    ID_CHAT_CLEAR,
};

wxBEGIN_EVENT_TABLE(ChatPanel, wxPanel)
    EVT_CHOICE(ID_CHAT_PROJECT,        ChatPanel::OnProjectChange)
    EVT_CHOICE(ID_CHAT_BACKEND,        ChatPanel::OnBackendChange)
    EVT_TEXT(ID_CHAT_APIKEY,           ChatPanel::OnApiKeyChange)
    EVT_TEXT(ID_CHAT_OLLAMA_MODEL,     ChatPanel::OnOllamaModelChange)
    EVT_BUTTON(ID_CHAT_OLLAMA_REFRESH, ChatPanel::OnOllamaRefresh)
    EVT_BUTTON(ID_CHAT_ASK,            ChatPanel::OnAsk)
    EVT_BUTTON(ID_CHAT_CLEAR,          ChatPanel::OnClear)
wxEND_EVENT_TABLE()

ChatPanel::ChatPanel(wxWindow* parent, bool darkMode)
    : wxPanel(parent), m_darkMode(darkMode) {
    wxConfig cfg("Advisor");
    std::string backendLabel = cfg.Read("backend", "claude -p").ToUTF8().data();
    m_llmCfg.backend    = BackendFromLabel(backendLabel);
    m_llmCfg.apiKey     = cfg.Read("api_key", "").ToUTF8().data();
    m_llmCfg.ollamaModel = cfg.Read("ollama_model", "llama3").ToUTF8().data();
    BuildUI();
    RefreshProjectList();
}

void ChatPanel::SetDarkMode(bool dark) {
    m_darkMode = dark;
    RenderConversation();
}

void ChatPanel::BuildUI() {
    auto* sizer = new wxBoxSizer(wxVERTICAL);

    // ── Row 1: project + clear ────────────────────────────────────────────────
    auto* row1 = new wxBoxSizer(wxHORIZONTAL);
    row1->Add(new wxStaticText(this, wxID_ANY, "Project:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
    m_projectChoice = new wxChoice(this, ID_CHAT_PROJECT);
    row1->Add(m_projectChoice, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);
    row1->Add(new wxButton(this, ID_CHAT_CLEAR, "Clear"), 0, wxALIGN_CENTER_VERTICAL);
    sizer->Add(row1, 0, wxEXPAND | wxALL, 8);

    // ── Row 2: backend + conditional fields ──────────────────────────────────
    auto* row2 = new wxBoxSizer(wxHORIZONTAL);
    row2->Add(new wxStaticText(this, wxID_ANY, "LLM:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);

    wxArrayString backends;
    backends.Add("claude -p"); backends.Add("Codex CLI"); backends.Add("Gemini CLI");
    backends.Add("Ollama (local)"); backends.Add("Anthropic API"); backends.Add("Clipboard");
    m_backendChoice = new wxChoice(this, ID_CHAT_BACKEND, wxDefaultPosition, wxDefaultSize, backends);
    m_backendChoice->SetStringSelection(wxString::FromUTF8(BackendLabel(m_llmCfg.backend)));
    row2->Add(m_backendChoice, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);

    // API key sub-sizer (hidden unless API backend)
    m_apiKeySizer = new wxBoxSizer(wxHORIZONTAL);
    m_apiKeySizer->Add(new wxStaticText(this, wxID_ANY, "API Key:"),
                       0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
    m_apiKey = new wxTextCtrl(this, ID_CHAT_APIKEY, wxString::FromUTF8(m_llmCfg.apiKey),
                               wxDefaultPosition, wxSize(200, -1), wxTE_PASSWORD);
    m_apiKeySizer->Add(m_apiKey, 0, wxALIGN_CENTER_VERTICAL);
    row2->Add(m_apiKeySizer, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);

    // Ollama model sub-sizer (hidden unless Ollama backend)
    m_ollamaSizer = new wxBoxSizer(wxHORIZONTAL);
    m_ollamaSizer->Add(new wxStaticText(this, wxID_ANY, "Model:"),
                       0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
    m_ollamaBox = new wxComboBox(this, ID_CHAT_OLLAMA_MODEL,
                                  wxString::FromUTF8(m_llmCfg.ollamaModel),
                                  wxDefaultPosition, wxSize(160, -1));
    m_ollamaBox->Append(wxString::FromUTF8(m_llmCfg.ollamaModel));
    m_ollamaSizer->Add(m_ollamaBox, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
    m_ollamaSizer->Add(new wxButton(this, ID_CHAT_OLLAMA_REFRESH, "↻", wxDefaultPosition, wxSize(28, -1)),
                       0, wxALIGN_CENTER_VERTICAL);
    row2->Add(m_ollamaSizer, 0, wxALIGN_CENTER_VERTICAL);

    sizer->Add(row2, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
    sizer->Add(new wxStaticLine(this), 0, wxEXPAND | wxLEFT | wxRIGHT, 8);

    // ── WebView ───────────────────────────────────────────────────────────────
    m_webView = wxWebView::New(this, wxID_ANY, "about:blank");
    sizer->Add(m_webView, 1, wxEXPAND);

    // ── Status + input ────────────────────────────────────────────────────────
    m_statusLabel = new wxStaticText(this, wxID_ANY, "");
    sizer->Add(m_statusLabel, 0, wxLEFT | wxTOP, 8);

    sizer->Add(new wxStaticLine(this), 0, wxEXPAND | wxLEFT | wxRIGHT, 8);
    auto* inputRow = new wxBoxSizer(wxHORIZONTAL);
    m_input = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxSize(-1, 80),
                             wxTE_MULTILINE | wxTE_PROCESS_ENTER);
    m_askBtn = new wxButton(this, ID_CHAT_ASK, "Ask");
    m_askBtn->SetDefault();
    inputRow->Add(m_input, 1, wxEXPAND | wxALL, 8);
    inputRow->Add(m_askBtn, 0, wxALL | wxALIGN_BOTTOM, 8);
    sizer->Add(inputRow, 0, wxEXPAND);

    SetSizer(sizer);

    m_input->Bind(wxEVT_KEY_DOWN, [this](wxKeyEvent& evt) {
        if (evt.GetKeyCode() == WXK_RETURN && !evt.ShiftDown() && !evt.ControlDown()) {
            wxCommandEvent cmd;
            OnAsk(cmd);
        } else {
            evt.Skip();
        }
    });

    UpdateBackendFields();
}

void ChatPanel::UpdateBackendFields() {
    bool isApi    = (m_llmCfg.backend == LLMBackend::API);
    bool isOllama = (m_llmCfg.backend == LLMBackend::Ollama);
    m_apiKeySizer->ShowItems(isApi);
    m_ollamaSizer->ShowItems(isOllama);
    if (GetSizer()) GetSizer()->Layout();
}

void ChatPanel::RefreshProjectList() {
    m_projects = Database::get().allProjects();
    m_projectChoice->Clear();
    m_projectChoice->Append("General (no project)");
    for (auto& p : m_projects)
        m_projectChoice->Append(wxString::FromUTF8(p.name));
    if (m_currentProjectId > 0) {
        for (size_t i = 0; i < m_projects.size(); i++) {
            if (m_projects[i].id == m_currentProjectId) {
                m_projectChoice->SetSelection((int)i + 1);
                goto done;
            }
        }
    }
    m_projectChoice->SetSelection(0);
    m_currentProjectId = 0;
done:
    RenderConversation();
}

void ChatPanel::RenderConversation() {
    auto turns = Database::get().conversations(m_currentProjectId);
    std::ostringstream html;

    if (turns.empty()) {
        std::string projectName = "General";
        if (m_currentProjectId > 0) {
            auto proj = Database::get().getProject(m_currentProjectId);
            if (proj) projectName = proj->name;
        }
        html << "<div style='color:var(--text-muted);font-style:italic;padding:32px 0;text-align:center'>"
             << "Ask anything about <strong>" << EscapeHTML(projectName) << "</strong>. "
             << "The context from your people profiles and project timeline will be included automatically."
             << "</div>";
    } else {
        for (auto& t : turns) {
            if (t.role == "user") {
                html << "<div class='user-turn'>"
                     << "<div class='turn-label'>You</div>"
                     << "<p>" << EscapeHTML(t.content) << "</p>"
                     << "</div>\n";
            } else {
                html << "<div class='assistant-turn'>"
                     << RenderMarkdown(t.content)
                     << "</div>\n"
                     << "<hr class='turn-divider'>\n";
            }
        }
    }

    m_webView->SetPage(wxString::FromUTF8(BuildHTML(html.str(), m_darkMode)), "");
}

static PromptConfig loadPromptConfig() {
    wxConfig cfg("Advisor");
    PromptConfig pc;
    pc.tidbitCount = (int)cfg.ReadLong("tidbitCount", 2);
    wxString saved = cfg.Read("personalities", "");
    if (!saved.empty()) {
        std::string s = saved.ToUTF8().data();
        std::istringstream ss(s);
        std::string item;
        while (std::getline(ss, item, ','))
            if (!item.empty()) pc.personalities.push_back(item);
    }
    return pc;
}

void ChatPanel::OnAsk(wxCommandEvent&) {
    if (m_busy.load()) return;
    std::string question = m_input->GetValue().ToUTF8().data();
    if (question.empty()) return;

    m_input->Clear();
    m_busy.store(true);
    m_askBtn->Disable();
    m_statusLabel->SetLabel("Thinking...");

    ConversationTurn userTurn;
    userTurn.projectId = m_currentProjectId;
    userTurn.role      = "user";
    userTurn.content   = question;
    Database::get().addConversationTurn(userTurn);
    RenderConversation();

    PromptConfig pc = loadPromptConfig();
    std::string prompt;
    if (m_currentProjectId > 0)
        prompt = BuildProjectPrompt(m_currentProjectId, question, pc);
    else
        prompt = BuildGeneralPrompt(question, pc);

    LLMConfig cfg = m_llmCfg;
    int projectId = m_currentProjectId;

    std::thread([this, prompt, cfg, projectId]() {
        LLMResult result = InvokeLLM(prompt, cfg);

        wxTheApp->CallAfter([this, result, projectId]() {
            m_busy.store(false);
            m_askBtn->Enable();
            m_statusLabel->SetLabel("");

            ConversationTurn assistantTurn;
            assistantTurn.projectId = projectId;
            assistantTurn.role      = "assistant";
            assistantTurn.content   = result.ok ? result.text
                                                : "**Error:** " + result.error;
            Database::get().addConversationTurn(assistantTurn);
            RenderConversation();
            m_webView->RunScript("window.scrollTo(0, document.body.scrollHeight);");
        });
    }).detach();
}

void ChatPanel::OnClear(wxCommandEvent&) {
    if (wxMessageBox("Clear this conversation?", "Confirm",
                     wxYES_NO | wxICON_QUESTION) != wxYES) return;
    Database::get().clearConversations(m_currentProjectId);
    RenderConversation();
}

void ChatPanel::OnProjectChange(wxCommandEvent&) {
    int sel = m_projectChoice->GetSelection();
    m_currentProjectId = (sel > 0 && sel - 1 < (int)m_projects.size())
                         ? m_projects[sel - 1].id : 0;
    RenderConversation();
}

void ChatPanel::OnBackendChange(wxCommandEvent&) {
    std::string label = m_backendChoice->GetStringSelection().ToUTF8().data();
    m_llmCfg.backend = BackendFromLabel(label);
    wxConfig cfg("Advisor");
    cfg.Write("backend", wxString::FromUTF8(label));
    UpdateBackendFields();
}

void ChatPanel::OnApiKeyChange(wxCommandEvent&) {
    if (!m_apiKey) return;
    m_llmCfg.apiKey = m_apiKey->GetValue().ToUTF8().data();
    wxConfig cfg("Advisor");
    cfg.Write("api_key", m_apiKey->GetValue());
}

void ChatPanel::OnOllamaModelChange(wxCommandEvent&) {
    if (!m_ollamaBox) return;
    m_llmCfg.ollamaModel = m_ollamaBox->GetValue().ToUTF8().data();
    wxConfig cfg("Advisor");
    cfg.Write("ollama_model", m_ollamaBox->GetValue());
}

void ChatPanel::OnOllamaRefresh(wxCommandEvent&) {
    FILE* pipe = popen("curl -s http://localhost:11434/api/tags 2>/dev/null", "r");
    if (!pipe) return;
    std::string json;
    char buf[4096];
    while (fgets(buf, sizeof(buf), pipe)) json += buf;
    pclose(pipe);

    std::string current = m_ollamaBox->GetValue().ToUTF8().data();
    m_ollamaBox->Clear();
    size_t pos = 0;
    // Parse "name":"model-name" entries from the JSON
    while ((pos = json.find("\"name\"", pos)) != std::string::npos) {
        pos += 6;
        while (pos < json.size() && (json[pos] == ':' || json[pos] == ' ')) pos++;
        if (pos >= json.size() || json[pos] != '"') continue;
        pos++;
        size_t end = json.find('"', pos);
        if (end == std::string::npos) break;
        std::string name = json.substr(pos, end - pos);
        if (!name.empty()) m_ollamaBox->Append(wxString::FromUTF8(name));
        pos = end + 1;
    }
    if (m_ollamaBox->GetCount() == 0)
        m_ollamaBox->Append("llama3");
    m_ollamaBox->SetValue(current.empty() ? "llama3" : wxString::FromUTF8(current));
}
