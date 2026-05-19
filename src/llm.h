#pragma once
#include <string>

enum class LLMBackend { ClaudeP, CodexCLI, GeminiCLI, Ollama, API, Clipboard };

struct LLMConfig {
    LLMBackend  backend     = LLMBackend::ClaudeP;
    std::string apiKey;
    std::string ollamaModel = "llama3";
    std::string ollamaUrl   = "http://localhost:11434";
};

struct LLMResult {
    bool        ok    = false;
    std::string text;
    std::string error;
};

inline LLMBackend BackendFromLabel(const std::string& label) {
    if (label == "claude -p")      return LLMBackend::ClaudeP;
    if (label == "Codex CLI")      return LLMBackend::CodexCLI;
    if (label == "Gemini CLI")     return LLMBackend::GeminiCLI;
    if (label == "Ollama (local)") return LLMBackend::Ollama;
    if (label == "Anthropic API")  return LLMBackend::API;
    if (label == "Clipboard")      return LLMBackend::Clipboard;
    return LLMBackend::ClaudeP;
}

inline std::string BackendLabel(LLMBackend b) {
    switch (b) {
        case LLMBackend::ClaudeP:   return "claude -p";
        case LLMBackend::CodexCLI:  return "Codex CLI";
        case LLMBackend::GeminiCLI: return "Gemini CLI";
        case LLMBackend::Ollama:    return "Ollama (local)";
        case LLMBackend::API:       return "Anthropic API";
        case LLMBackend::Clipboard: return "Clipboard";
    }
    return "Clipboard";
}

// Call from a background thread (all backends except Clipboard).
LLMResult InvokeLLM(const std::string& prompt, const LLMConfig& cfg);
