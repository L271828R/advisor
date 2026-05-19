#pragma once
#include <string>

// Wraps pre-rendered HTML body in a full page with dark mode, embedded JS/CSS.
std::string BuildHTML(const std::string& body, bool darkMode, int fontSizePct = 100);
