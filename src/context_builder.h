#pragma once
#include <string>
#include <vector>

struct PromptConfig {
    // Which advisor personalities to include as tidbits (empty = all four defaults)
    std::vector<std::string> personalities;
    int tidbitCount = 2;  // how many tidbit blocks per response
};

// Build the full LLM prompt for a project-scoped question.
std::string BuildProjectPrompt(int projectId, const std::string& question,
                               const PromptConfig& pc = {});

// General (no project) prompt — just ADHD coaching context.
std::string BuildGeneralPrompt(const std::string& question,
                               const PromptConfig& pc = {});
