# Advisor — ADHD Workplace Navigator

A native macOS desktop app (wxWidgets + C++) that helps people with ADHD understand their coworkers, navigate workplace relationships, and prepare for difficult interactions — powered by your choice of LLM backend.

---

## What it does

ADHD makes workplace relationships genuinely harder. Reading the room, remembering past interactions, understanding what drives someone's communication style, managing overwhelm before a tough meeting — all of it takes extra effort. Advisor gives you a private, structured space to build up that context over time and ask an AI to help you use it.

You store rich profiles of your coworkers, log what happens with them (professionally and socially), track project timelines, and then ask questions like *"I have a review with Aman tomorrow — how should I approach it?"* The AI gets all of your accumulated context automatically, then answers in plain language with collapsible advice panels from different coaching perspectives.

---

## Features

### Me tab
- Your own profile: name, role, company, department, communication style, background
- Included automatically in every AI prompt so advice is personalised to you
- Personality picker: choose which advisor voices appear (ADHD Coach, Cultural Guide, Diplomat, Strategist) and how many per response

### People tab
- Coworker profiles: name, role, nationality, years in country, age
- Friendliness and warmth ratings (1–5 stars)
- Communication style and free-form notes
- **Org hierarchy**: "Reports To" chain, plus dotted-line / skip-level / cross-functional / peer / mentor / mentee relationships
- **Work History** tab: dated professional interaction log (meetings, conflicts, wins)
- **Social** tab: friendship/social interaction log (coffee, drinks, shared stories) — contributes relationship weight to AI context
- **Org Links** tab: manage lateral org relationships

### Projects tab
- Create projects with description, start date, status
- Add team members (with project-specific roles)
- Project timeline: log successes ✅, issues ⚠️, milestones 🏁, and notes 📝
- Link timeline events to specific people

### Chat tab
- Ask questions scoped to a project or as a general workplace question
- Full context injected automatically: your profile, each team member's profile + org chain + history, project timeline
- Conversation history persisted per project
- **LLM backend choice**: claude -p, Codex CLI, Gemini CLI, Ollama (local), Anthropic API, Clipboard
  - API key field appears only when Anthropic API is selected
  - Ollama model picker with live refresh from your local instance
- Advisor personality tidbits appear as collapsible 💬 panels after each response

### Advisor Personalities (tidbits)
After each AI response, collapsible commentary blocks appear from selected advisors:
- **The ADHD Coach** — preparation strategies, executive function tips, managing overwhelm
- **The Cultural Guide** — cultural communication norms, cross-cultural expectations
- **The Diplomat** — navigating tension, relationship repair, interpersonal dynamics
- **The Strategist** — career and project strategy, prioritisation, presenting ideas

Configure which appear and how many per response in the Me tab.

---

## Tech stack

| Layer | Technology |
|---|---|
| UI | wxWidgets 3.3 (macOS arm64, WKWebView for rendered content) |
| Storage | SQLite 3 (Homebrew) |
| Markdown | Custom renderer with mermaid.js + highlight.js (embedded at build time) |
| LLM | Pluggable: claude CLI, Codex CLI, Gemini CLI, Ollama HTTP, Anthropic API, Clipboard |
| Build | CMake 3.16+, C++17 |

All data stays local — `~/.advisor/advisor.db`.

---

## Building

### Prerequisites (macOS)

```bash
brew install wxwidgets sqlite cmake
```

### Build

```bash
git clone <this-repo>
cd advisor
./build.sh
```

The first build downloads mermaid.js and highlight.js once and embeds them into the binary. Subsequent builds skip the download.

### Run

```bash
./build/advisor
```

---

## LLM backends

| Backend | What you need |
|---|---|
| `claude -p` | [Claude Code CLI](https://claude.ai/code) installed and authenticated |
| `Codex CLI` | OpenAI Codex CLI installed |
| `Gemini CLI` | Google Gemini CLI installed and authenticated |
| `Ollama (local)` | [Ollama](https://ollama.ai) running locally (`ollama serve`) |
| `Anthropic API` | Anthropic API key (enter in the Chat tab) |
| `Clipboard` | Copies prompt to clipboard — paste into any LLM manually |

---

## Data model

```
user_profile        — your own profile (single row)
people              — coworker profiles with org hierarchy
people_events       — work + social interaction history per person
org_relationships   — lateral relationships (dotted-line, peer, mentor…)
projects            — projects with status and description
project_members     — who's on each project (with project-specific role)
project_events      — timeline entries (success/issue/milestone/note)
conversations       — per-project chat history
```

---

## License

MIT
