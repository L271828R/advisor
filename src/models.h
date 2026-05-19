#pragma once
#include <string>
#include <vector>

struct Person {
    int id = 0;
    std::string name;
    std::string role;
    std::string nationality;
    double yearsInCountry = 0.0;
    int age = 0;
    int friendliness = 3;   // 1-5
    int warmth = 3;         // 1-5
    std::string communicationStyle;
    std::string notes;
    int managerId = 0;      // 0 = no manager; self-referential FK
    std::string managerName; // denormalized for display
    std::string createdAt;
};

struct OrgRelationship {
    int personId = 0;
    int relatedPersonId = 0;
    std::string relatedPersonName;
    std::string relationshipType; // dotted-line, skip-level, cross-functional, peer, mentor, etc.
    std::string notes;
};

struct UserProfile {
    std::string name;
    std::string role;
    std::string company;
    std::string department;
    std::string communicationStyle;
    std::string notes;
};

struct PersonEvent {
    int id = 0;
    int personId = 0;
    std::string eventDate;
    std::string content;
    std::string category = "professional"; // "professional" or "social"
    std::string createdAt;
};

struct Project {
    int id = 0;
    std::string name;
    std::string description;
    std::string startDate;
    std::string status = "active";
    std::string createdAt;
};

struct ProjectMember {
    int projectId = 0;
    int personId = 0;
    std::string memberRole;
    std::string personName;
};

struct ProjectEvent {
    int id = 0;
    int projectId = 0;
    std::string eventDate;
    std::string eventType = "note";  // success, issue, milestone, note
    std::string content;
    std::string createdAt;
    std::vector<int> linkedPersonIds;
    std::vector<std::string> linkedPersonNames;
};

struct ConversationTurn {
    int id = 0;
    int projectId = 0;  // 0 = general (no project)
    std::string role;   // "user" or "assistant"
    std::string content;
    std::string createdAt;
};
