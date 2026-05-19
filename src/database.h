#pragma once
#include "models.h"
#include <string>
#include <vector>
#include <optional>

class Database {
public:
    static Database& get();

    // User profile (single row — who is using the app)
    UserProfile getUserProfile();
    void saveUserProfile(const UserProfile& p);

    // People
    std::vector<Person> allPeople();
    std::optional<Person> getPerson(int id);
    int savePerson(const Person& p);   // insert (id==0) or update, returns id
    void deletePerson(int id);

    // Person events (category: "" = all, "professional", "social")
    std::vector<PersonEvent> personEvents(int personId, const std::string& category = "");
    void addPersonEvent(const PersonEvent& e);
    void deletePersonEvent(int id);

    // Org relationships
    std::vector<OrgRelationship> orgRelationships(int personId);
    void addOrgRelationship(const OrgRelationship& r);
    void removeOrgRelationship(int personId, int relatedPersonId);
    std::vector<Person> directReports(int managerId);

    // Projects
    std::vector<Project> allProjects();
    std::optional<Project> getProject(int id);
    int saveProject(const Project& p);
    void deleteProject(int id);

    // Project members
    std::vector<ProjectMember> projectMembers(int projectId);
    void addProjectMember(int projectId, int personId, const std::string& role = "");
    void removeProjectMember(int projectId, int personId);

    // Project events
    std::vector<ProjectEvent> projectEvents(int projectId);
    void addProjectEvent(const ProjectEvent& e);
    void deleteProjectEvent(int id);

    // Conversations
    std::vector<ConversationTurn> conversations(int projectId);
    void addConversationTurn(const ConversationTurn& t);
    void clearConversations(int projectId);

private:
    Database();
    ~Database();
    void ensureSchema();
    void* m_db;  // opaque sqlite3*
};
