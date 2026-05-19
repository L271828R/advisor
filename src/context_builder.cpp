#include "context_builder.h"
#include "database.h"
#include <sstream>
#include <iomanip>

static std::string starBar(int val, int max = 5) {
    std::string s;
    for (int i = 1; i <= max; i++)
        s += (i <= val) ? "★" : "☆";
    return s;
}

static const std::vector<std::string> kAllPersonalities = {
    "The ADHD Coach", "The Cultural Guide", "The Diplomat", "The Strategist"
};

static const std::string kPersonalityDescriptions = R"TXT(
- **The ADHD Coach** — practical preparation strategies, executive function tips, managing overwhelm
- **The Cultural Guide** — cultural communication norms, expectations from different backgrounds
- **The Diplomat** — interpersonal dynamics, navigating tension, relationship repair
- **The Strategist** — project or career strategy, prioritization, presenting ideas effectively
)TXT";

static std::string buildTidbitInstructions(const PromptConfig& pc) {
    const std::vector<std::string>& pool =
        pc.personalities.empty() ? kAllPersonalities : pc.personalities;
    if (pool.empty()) return "";

    int n = std::min(pc.tidbitCount, (int)pool.size());
    n = std::max(1, n);

    std::ostringstream out;
    out << "\nAfter your main response, include " << n
        << " :::tidbit[Name]::: block(s) from the most relevant advisor(s) in this list:\n"
        << kPersonalityDescriptions
        << "\nFormat each block exactly:\n\n";
    out << ":::tidbit[The ADHD Coach]\n"
           "Your advice here in markdown...\n"
           ":::\n\n"
           "Do not nest tidbits. Put a blank line before and after each block.\n";
    return out.str();
}

static const std::string kSystemPreamble = R"TXT(
You are an ADHD Workplace Navigator — an empathetic assistant helping someone with ADHD understand and navigate workplace relationships and project dynamics.

The user has ADHD. They benefit from:
- Clear, direct advice delivered with warmth
- Understanding others' communication and cultural styles before meetings
- Concrete preparation steps (what to say, what to avoid)
- Knowing what emotional reactions or misunderstandings to expect
- Project relationship context to avoid repeated mistakes

Respond in markdown. Keep your main response focused and practical.
)TXT";

static void appendUserProfile(std::ostringstream& ctx, Database& db) {
    auto me = db.getUserProfile();
    bool hasAny = !me.name.empty() || !me.role.empty() || !me.company.empty() || !me.notes.empty();
    if (!hasAny) return;
    ctx << "\n---\n\n## About You (the person asking)\n\n";
    if (!me.name.empty())       ctx << "- **Name:** " << me.name << "\n";
    if (!me.role.empty())       ctx << "- **Role:** " << me.role << "\n";
    if (!me.company.empty())    ctx << "- **Company:** " << me.company << "\n";
    if (!me.department.empty()) ctx << "- **Department / Team:** " << me.department << "\n";
    if (!me.communicationStyle.empty())
        ctx << "- **Your communication style:** " << me.communicationStyle << "\n";
    if (!me.notes.empty()) ctx << "\n**Background:**\n" << me.notes << "\n";
}

std::string BuildProjectPrompt(int projectId, const std::string& question, const PromptConfig& pc) {
    auto& db = Database::get();
    std::ostringstream ctx;

    ctx << kSystemPreamble;
    appendUserProfile(ctx, db);

    // Project info
    auto proj = db.getProject(projectId);
    if (proj) {
        ctx << "\n---\n\n## Project: " << proj->name << "\n";
        ctx << "- Status: " << proj->status << "\n";
        if (!proj->startDate.empty())
            ctx << "- Started: " << proj->startDate << "\n";
        if (!proj->description.empty())
            ctx << "\n**Description:**\n" << proj->description << "\n";
    }

    // Team members with profiles
    auto members = db.projectMembers(projectId);
    if (!members.empty()) {
        ctx << "\n---\n\n## Team Members\n\n";
        for (auto& m : members) {
            auto person = db.getPerson(m.personId);
            if (!person) continue;

            ctx << "### " << person->name;
            if (!m.memberRole.empty())
                ctx << " (" << m.memberRole << ")";
            else if (!person->role.empty())
                ctx << " — " << person->role;
            ctx << "\n";

            if (!person->nationality.empty()) {
                ctx << "- Nationality: " << person->nationality;
                if (person->yearsInCountry > 0)
                    ctx << " (" << person->yearsInCountry << " years in this country)";
                ctx << "\n";
            }
            if (person->age > 0)
                ctx << "- Age: " << person->age << "\n";
            if (person->friendliness > 0)
                ctx << "- Friendliness: " << starBar(person->friendliness) << " (" << person->friendliness << "/5)\n";
            if (person->warmth > 0)
                ctx << "- Warmth/Openness: " << starBar(person->warmth) << " (" << person->warmth << "/5)\n";
            if (!person->communicationStyle.empty())
                ctx << "- Communication style: " << person->communicationStyle << "\n";
            if (!person->notes.empty())
                ctx << "- General notes: " << person->notes << "\n";

            // Org hierarchy
            if (person->managerId > 0)
                ctx << "- Reports to: **" << person->managerName << "**\n";
            auto reports = db.directReports(person->id);
            if (!reports.empty()) {
                ctx << "- Direct reports: ";
                for (size_t k = 0; k < reports.size(); k++) {
                    if (k > 0) ctx << ", ";
                    ctx << reports[k].name;
                }
                ctx << "\n";
            }
            auto orgRels = db.orgRelationships(person->id);
            for (auto& r : orgRels)
                ctx << "- " << r.relationshipType << " relationship with: " << r.relatedPersonName << "\n";

            // Professional history
            auto events = db.personEvents(m.personId, "professional");
            if (!events.empty()) {
                ctx << "\n**Work history with " << person->name << ":**\n";
                for (auto& ev : events)
                    ctx << "- [" << ev.eventDate << "] " << ev.content << "\n";
            }

            // Social / friendship history
            auto social = db.personEvents(m.personId, "social");
            if (!social.empty()) {
                ctx << "\n**Social / friendship history with " << person->name << ":**\n";
                for (auto& ev : social)
                    ctx << "- [" << ev.eventDate << "] " << ev.content << "\n";
            }
            ctx << "\n";
        }
    }

    // Project timeline
    auto events = db.projectEvents(projectId);
    if (!events.empty()) {
        ctx << "---\n\n## Project Timeline\n\n";
        for (auto& ev : events) {
            std::string typeLabel;
            if      (ev.eventType == "success")   typeLabel = "✅ Success";
            else if (ev.eventType == "issue")     typeLabel = "⚠️ Issue";
            else if (ev.eventType == "milestone") typeLabel = "🏁 Milestone";
            else                                  typeLabel = "📝 Note";

            ctx << "**" << ev.eventDate << "** — " << typeLabel << "\n";
            ctx << ev.content << "\n";
            if (!ev.linkedPersonNames.empty()) {
                ctx << "_Involved: ";
                for (size_t k = 0; k < ev.linkedPersonNames.size(); k++) {
                    if (k > 0) ctx << ", ";
                    ctx << ev.linkedPersonNames[k];
                }
                ctx << "_\n";
            }
            ctx << "\n";
        }
    }

    ctx << "\n---\n\n";
    ctx << buildTidbitInstructions(pc);
    ctx << "\n---\n\n";
    ctx << "**User Question:** " << question << "\n";

    return ctx.str();
}

std::string BuildGeneralPrompt(const std::string& question, const PromptConfig& pc) {
    auto& db = Database::get();
    std::ostringstream ctx;
    ctx << kSystemPreamble;
    appendUserProfile(ctx, db);
    ctx << "\n---\n\n";
    ctx << "This is a general workplace navigation question (not tied to a specific project).\n";
    ctx << buildTidbitInstructions(pc);
    ctx << "\n---\n\n";
    ctx << "**User Question:** " << question << "\n";
    return ctx.str();
}
