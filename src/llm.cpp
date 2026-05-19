#include "llm.h"
#include "llm_error.h"
#include "llm_response.h"
#include "logger.h"
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sys/wait.h>
#include <wx/clipbrd.h>
#include <wx/dataobj.h>

namespace fs = std::filesystem;

static std::string temp_prompt_path() {
    auto ns = std::chrono::high_resolution_clock::now().time_since_epoch().count();
    return (fs::temp_directory_path() / ("advisor_prompt_" + std::to_string(ns) + ".txt")).string();
}

static std::string shell_quote(const std::string& s) {
    std::string out = "'";
    for (char c : s) {
        if (c == '\'') out += "'\\''";
        else           out += c;
    }
    return out + "'";
}

static LLMResult run_shell(const std::string& cmd) {
    Logger::get().log("run_shell: " + cmd);
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) return {false, "", "popen failed"};
    std::string out;
    char buf[4096];
    while (fgets(buf, sizeof(buf), pipe)) out += buf;
    int status = pclose(pipe);
    int exitCode = WIFEXITED(status) ? WEXITSTATUS(status) : status;
    Logger::get().log("run_shell exit=" + std::to_string(exitCode)
                      + "  output_len=" + std::to_string(out.size()));
    if (status != 0) {
        std::string summary = WIFSIGNALED(status)
            ? "command failed (signal " + std::to_string(WTERMSIG(status)) + ")"
            : "command failed (exit " + std::to_string(exitCode) + ")";
        return {false, out, FormatLLMError(summary, out)};
    }
    return {true, out, ""};
}

LLMResult InvokeLLM(const std::string& prompt, const LLMConfig& cfg) {
    Logger::get().log("InvokeLLM backend=" + BackendLabel(cfg.backend)
                      + "  prompt_len=" + std::to_string(prompt.size()));

    if (cfg.backend == LLMBackend::Clipboard) {
        if (wxTheClipboard->Open()) {
            wxTheClipboard->SetData(new wxTextDataObject(wxString::FromUTF8(prompt)));
            wxTheClipboard->Close();
        }
        return {true, "clipboard", ""};
    }

    std::string tmpFile = temp_prompt_path();
    {
        std::ofstream f(tmpFile);
        f << prompt;
        if (!f.good()) return {false, "", "could not write temp file"};
    }

    LLMResult result;

    if (cfg.backend == LLMBackend::ClaudeP) {
        std::string inner = "claude -p < " + shell_quote(tmpFile);
        result = run_shell("bash -l -c " + shell_quote(inner) + " 2>&1");
        if (!result.ok && result.text.find("not found") != std::string::npos)
            result.error = "claude CLI not found — check PATH or switch backends";
    }
    else if (cfg.backend == LLMBackend::CodexCLI) {
        std::string inner = "codex --ask-for-approval never exec --full-stdout --model o4-mini --system-prompt '' < " + shell_quote(tmpFile);
        result = run_shell("bash -l -c " + shell_quote(inner) + " 2>&1");
        if (!result.ok && result.text.find("not found") != std::string::npos)
            result.error = "codex CLI not found — check PATH or switch backends";
    }
    else if (cfg.backend == LLMBackend::GeminiCLI) {
        std::string inner = "gemini -p < " + shell_quote(tmpFile);
        result = run_shell("bash -l -c " + shell_quote(inner) + " 2>&1");
        if (!result.ok && result.text.find("not found") != std::string::npos)
            result.error = "gemini CLI not found — check PATH";
    }
    else if (cfg.backend == LLMBackend::Ollama) {
        std::string jsonFile = tmpFile + ".json";
        {
            std::ofstream jf(jsonFile);
            jf << "{\"model\":\"" << JsonEscape(cfg.ollamaModel) << "\","
               << "\"stream\":false,"
               << "\"prompt\":\"" << JsonEscape(prompt) << "\"}";
        }
        std::string cmd = "curl -s -X POST \"" + cfg.ollamaUrl + "/api/generate\""
                          " -H 'Content-Type: application/json'"
                          " --data-binary @\"" + jsonFile + "\" 2>&1";
        auto raw = run_shell(cmd);
        fs::remove(jsonFile);
        if (!raw.ok) { fs::remove(tmpFile); return raw; }
        std::string text = ExtractJSONString(raw.text, "response");
        if (text.empty()) { fs::remove(tmpFile); return {false, "", "Ollama returned empty response"}; }
        result = {true, text, ""};
    }
    else if (cfg.backend == LLMBackend::API) {
        std::string jsonFile = tmpFile + ".json";
        {
            std::ofstream jf(jsonFile);
            jf << "{\"model\":\"claude-sonnet-4-6\",\"max_tokens\":8096,"
               << "\"messages\":[{\"role\":\"user\",\"content\":\""
               << JsonEscape(prompt) << "\"}]}";
        }
        std::string cmd =
            "curl -s -X POST https://api.anthropic.com/v1/messages"
            " -H 'x-api-key: " + cfg.apiKey + "'"
            " -H 'anthropic-version: 2023-06-01'"
            " -H 'Content-Type: application/json'"
            " --data-binary @\"" + jsonFile + "\" 2>&1";
        auto raw = run_shell(cmd);
        fs::remove(jsonFile);
        if (!raw.ok) { fs::remove(tmpFile); return raw; }
        std::string text = ExtractJSONString(raw.text, "text");
        if (text.empty()) { fs::remove(tmpFile); return {false, "", "API returned unexpected JSON"}; }
        result = {true, text, ""};
    }

    fs::remove(tmpFile);
    if (result.ok)
        Logger::get().log("InvokeLLM OK  response_len=" + std::to_string(result.text.size()));
    else
        Logger::get().log("InvokeLLM FAILED: " + result.error);
    return result;
}
