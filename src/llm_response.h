#pragma once
#include <string>
#include <vector>

std::string JsonEscape(const std::string& text);
std::string ExtractJSONString(const std::string& json, const std::string& key);
std::string ExtractOllamaMarkdown(const std::string& ollamaResponse);
std::string BuildOllamaStructuredPrompt(const std::string& prompt);
