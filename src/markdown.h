#pragma once
#include <string>

std::string EscapeHTML(const std::string& text);
std::string ProcessInline(const std::string& text);
std::string RenderMarkdown(const std::string& md);
