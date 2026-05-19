#include "database.h"
#include "logger.h"
#include <sqlite3.h>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <sstream>

namespace fs = std::filesystem;

static sqlite3* asDb(void* p) { return static_cast<sqlite3*>(p); }

static std::string advisorDir() {
    const char* home = getenv("HOME");
    return std::string(home ? home : ".") + "/.advisor";
}

Database& Database::get() {
    static Database instance;
    return instance;
}

Database::Database() : m_db(nullptr) {
    std::string dir = advisorDir();
    fs::create_directories(dir);
    std::string path = dir + "/advisor.db";
    sqlite3* db = nullptr;
    if (sqlite3_open(path.c_str(), &db) != SQLITE_OK) {
        throw std::runtime_error("Cannot open database: " + path);
    }
    m_db = db;
    ensureSchema();
    Logger::get().log("Database opened: " + path);
}

Database::~Database() {
    if (m_db) sqlite3_close(asDb(m_db));
}

static bool execSQL(sqlite3* db, const char* sql) {
    char* err = nullptr;
    bool ok = sqlite3_exec(db, sql, nullptr, nullptr, &err) == SQLITE_OK;
    if (!ok && err) {
        Logger::get().log(std::string("DB error: ") + err);
        sqlite3_free(err);
    }
    return ok;
}

void Database::ensureSchema() {
    sqlite3* db = asDb(m_db);
    execSQL(db, "PRAGMA journal_mode=WAL");
    execSQL(db, "PRAGMA foreign_keys=ON");
    execSQL(db, R"SQL(
        CREATE TABLE IF NOT EXISTS people (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          name TEXT NOT NULL,
          role TEXT NOT NULL DEFAULT '',
          nationality TEXT NOT NULL DEFAULT '',
          years_in_country REAL NOT NULL DEFAULT 0,
          age INTEGER NOT NULL DEFAULT 0,
          friendliness INTEGER NOT NULL DEFAULT 3,
          warmth INTEGER NOT NULL DEFAULT 3,
          communication_style TEXT NOT NULL DEFAULT '',
          notes TEXT NOT NULL DEFAULT '',
          manager_id INTEGER REFERENCES people(id) ON DELETE SET NULL,
          created_at TEXT NOT NULL DEFAULT (datetime('now'))
        )
    )SQL");
    // Migration: add manager_id to existing tables silently
    sqlite3_exec(db, "ALTER TABLE people ADD COLUMN manager_id INTEGER REFERENCES people(id) ON DELETE SET NULL", nullptr, nullptr, nullptr);

    execSQL(db, R"SQL(
        CREATE TABLE IF NOT EXISTS org_relationships (
          person_id INTEGER NOT NULL REFERENCES people(id) ON DELETE CASCADE,
          related_person_id INTEGER NOT NULL REFERENCES people(id) ON DELETE CASCADE,
          relationship_type TEXT NOT NULL DEFAULT 'dotted-line',
          notes TEXT NOT NULL DEFAULT '',
          PRIMARY KEY (person_id, related_person_id)
        )
    )SQL");
    execSQL(db, R"SQL(
        CREATE TABLE IF NOT EXISTS people_events (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          person_id INTEGER NOT NULL REFERENCES people(id) ON DELETE CASCADE,
          event_date TEXT NOT NULL,
          content TEXT NOT NULL,
          created_at TEXT NOT NULL DEFAULT (datetime('now'))
        )
    )SQL");
    execSQL(db, R"SQL(
        CREATE TABLE IF NOT EXISTS projects (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          name TEXT NOT NULL,
          description TEXT NOT NULL DEFAULT '',
          start_date TEXT NOT NULL DEFAULT '',
          status TEXT NOT NULL DEFAULT 'active',
          created_at TEXT NOT NULL DEFAULT (datetime('now'))
        )
    )SQL");
    execSQL(db, R"SQL(
        CREATE TABLE IF NOT EXISTS project_members (
          project_id INTEGER NOT NULL REFERENCES projects(id) ON DELETE CASCADE,
          person_id INTEGER NOT NULL REFERENCES people(id) ON DELETE CASCADE,
          member_role TEXT NOT NULL DEFAULT '',
          PRIMARY KEY (project_id, person_id)
        )
    )SQL");
    execSQL(db, R"SQL(
        CREATE TABLE IF NOT EXISTS project_events (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          project_id INTEGER NOT NULL REFERENCES projects(id) ON DELETE CASCADE,
          event_date TEXT NOT NULL,
          event_type TEXT NOT NULL DEFAULT 'note',
          content TEXT NOT NULL,
          created_at TEXT NOT NULL DEFAULT (datetime('now'))
        )
    )SQL");
    execSQL(db, R"SQL(
        CREATE TABLE IF NOT EXISTS project_event_people (
          event_id INTEGER NOT NULL REFERENCES project_events(id) ON DELETE CASCADE,
          person_id INTEGER NOT NULL REFERENCES people(id) ON DELETE CASCADE,
          PRIMARY KEY (event_id, person_id)
        )
    )SQL");
    execSQL(db, R"SQL(
        CREATE TABLE IF NOT EXISTS conversations (
          id INTEGER PRIMARY KEY AUTOINCREMENT,
          project_id INTEGER,
          role TEXT NOT NULL,
          content TEXT NOT NULL,
          created_at TEXT NOT NULL DEFAULT (datetime('now'))
        )
    )SQL");
    execSQL(db, R"SQL(
        CREATE TABLE IF NOT EXISTS user_profile (
          id INTEGER PRIMARY KEY CHECK (id=1),
          name TEXT NOT NULL DEFAULT '',
          role TEXT NOT NULL DEFAULT '',
          company TEXT NOT NULL DEFAULT '',
          department TEXT NOT NULL DEFAULT '',
          communication_style TEXT NOT NULL DEFAULT '',
          notes TEXT NOT NULL DEFAULT ''
        )
    )SQL");
    // Ensure seed row exists
    execSQL(db, "INSERT OR IGNORE INTO user_profile(id) VALUES(1)");
    // Migrations for added columns
    sqlite3_exec(db, "ALTER TABLE user_profile ADD COLUMN company TEXT NOT NULL DEFAULT ''",     nullptr, nullptr, nullptr);
    sqlite3_exec(db, "ALTER TABLE user_profile ADD COLUMN department TEXT NOT NULL DEFAULT ''",  nullptr, nullptr, nullptr);
    // Migration: add category column to people_events
    sqlite3_exec(db, "ALTER TABLE people_events ADD COLUMN category TEXT NOT NULL DEFAULT 'professional'", nullptr, nullptr, nullptr);
}

// ── People ────────────────────────────────────────────────────────────────────

static Person rowToPerson(sqlite3_stmt* stmt) {
    Person p;
    p.id                 = sqlite3_column_int(stmt, 0);
    p.name               = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
    p.role               = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
    p.nationality        = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
    p.yearsInCountry     = sqlite3_column_double(stmt, 4);
    p.age                = sqlite3_column_int(stmt, 5);
    p.friendliness       = sqlite3_column_int(stmt, 6);
    p.warmth             = sqlite3_column_int(stmt, 7);
    p.communicationStyle = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 8));
    p.notes              = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 9));
    p.managerId          = sqlite3_column_int(stmt, 10);  // 0 if NULL
    auto* mn             = sqlite3_column_text(stmt, 11);
    p.managerName        = mn ? reinterpret_cast<const char*>(mn) : "";
    auto* ca             = sqlite3_column_text(stmt, 12);
    p.createdAt          = ca ? reinterpret_cast<const char*>(ca) : "";
    return p;
}

static const char* kPeopleSelect =
    "SELECT p.id,p.name,p.role,p.nationality,p.years_in_country,p.age,"
    "p.friendliness,p.warmth,p.communication_style,p.notes,"
    "COALESCE(p.manager_id,0), COALESCE(m.name,''), p.created_at "
    "FROM people p LEFT JOIN people m ON m.id=p.manager_id ";

std::vector<Person> Database::allPeople() {
    sqlite3* db = asDb(m_db);
    std::vector<Person> result;
    sqlite3_stmt* stmt = nullptr;
    std::string sql = std::string(kPeopleSelect) + "ORDER BY p.name COLLATE NOCASE";
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) return result;
    while (sqlite3_step(stmt) == SQLITE_ROW)
        result.push_back(rowToPerson(stmt));
    sqlite3_finalize(stmt);
    return result;
}

std::optional<Person> Database::getPerson(int id) {
    sqlite3* db = asDb(m_db);
    sqlite3_stmt* stmt = nullptr;
    std::string sql = std::string(kPeopleSelect) + "WHERE p.id=?";
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) return std::nullopt;
    sqlite3_bind_int(stmt, 1, id);
    std::optional<Person> result;
    if (sqlite3_step(stmt) == SQLITE_ROW)
        result = rowToPerson(stmt);
    sqlite3_finalize(stmt);
    return result;
}

static void bindManagerId(sqlite3_stmt* stmt, int idx, int managerId) {
    if (managerId > 0) sqlite3_bind_int(stmt, idx, managerId);
    else               sqlite3_bind_null(stmt, idx);
}

int Database::savePerson(const Person& p) {
    sqlite3* db = asDb(m_db);
    sqlite3_stmt* stmt = nullptr;
    if (p.id == 0) {
        const char* sql = "INSERT INTO people(name,role,nationality,years_in_country,age,friendliness,warmth,communication_style,notes,manager_id) VALUES(?,?,?,?,?,?,?,?,?,?)";
        sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
        sqlite3_bind_text(stmt, 1, p.name.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, p.role.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, p.nationality.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_double(stmt, 4, p.yearsInCountry);
        sqlite3_bind_int(stmt, 5, p.age);
        sqlite3_bind_int(stmt, 6, p.friendliness);
        sqlite3_bind_int(stmt, 7, p.warmth);
        sqlite3_bind_text(stmt, 8, p.communicationStyle.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 9, p.notes.c_str(), -1, SQLITE_TRANSIENT);
        bindManagerId(stmt, 10, p.managerId);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return (int)sqlite3_last_insert_rowid(db);
    } else {
        const char* sql = "UPDATE people SET name=?,role=?,nationality=?,years_in_country=?,age=?,friendliness=?,warmth=?,communication_style=?,notes=?,manager_id=? WHERE id=?";
        sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
        sqlite3_bind_text(stmt, 1, p.name.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, p.role.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, p.nationality.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_double(stmt, 4, p.yearsInCountry);
        sqlite3_bind_int(stmt, 5, p.age);
        sqlite3_bind_int(stmt, 6, p.friendliness);
        sqlite3_bind_int(stmt, 7, p.warmth);
        sqlite3_bind_text(stmt, 8, p.communicationStyle.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 9, p.notes.c_str(), -1, SQLITE_TRANSIENT);
        bindManagerId(stmt, 10, p.managerId);
        sqlite3_bind_int(stmt, 11, p.id);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return p.id;
    }
}

void Database::deletePerson(int id) {
    sqlite3* db = asDb(m_db);
    sqlite3_stmt* stmt = nullptr;
    sqlite3_prepare_v2(db, "DELETE FROM people WHERE id=?", -1, &stmt, nullptr);
    sqlite3_bind_int(stmt, 1, id);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

// ── Person Events ─────────────────────────────────────────────────────────────

std::vector<PersonEvent> Database::personEvents(int personId, const std::string& category) {
    sqlite3* db = asDb(m_db);
    std::vector<PersonEvent> result;
    sqlite3_stmt* stmt = nullptr;
    std::string sql = "SELECT id,person_id,event_date,content,category,created_at FROM people_events WHERE person_id=?";
    if (!category.empty()) sql += " AND category=?";
    sql += " ORDER BY event_date DESC, created_at DESC";
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) return result;
    sqlite3_bind_int(stmt, 1, personId);
    if (!category.empty())
        sqlite3_bind_text(stmt, 2, category.c_str(), -1, SQLITE_TRANSIENT);
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        PersonEvent e;
        e.id        = sqlite3_column_int(stmt, 0);
        e.personId  = sqlite3_column_int(stmt, 1);
        e.eventDate = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        e.content   = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        auto* cat   = sqlite3_column_text(stmt, 4);
        e.category  = cat ? reinterpret_cast<const char*>(cat) : "professional";
        auto* ca    = sqlite3_column_text(stmt, 5);
        e.createdAt = ca ? reinterpret_cast<const char*>(ca) : "";
        result.push_back(e);
    }
    sqlite3_finalize(stmt);
    return result;
}

void Database::addPersonEvent(const PersonEvent& e) {
    sqlite3* db = asDb(m_db);
    sqlite3_stmt* stmt = nullptr;
    sqlite3_prepare_v2(db, "INSERT INTO people_events(person_id,event_date,content,category) VALUES(?,?,?,?)", -1, &stmt, nullptr);
    sqlite3_bind_int(stmt, 1, e.personId);
    sqlite3_bind_text(stmt, 2, e.eventDate.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, e.content.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, e.category.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

// ── User Profile ──────────────────────────────────────────────────────────────

UserProfile Database::getUserProfile() {
    sqlite3* db = asDb(m_db);
    UserProfile p;
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db,
        "SELECT name,role,company,department,communication_style,notes FROM user_profile WHERE id=1",
        -1, &stmt, nullptr) != SQLITE_OK)
        return p;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        auto text = [&](int col) -> std::string {
            auto* t = sqlite3_column_text(stmt, col);
            return t ? reinterpret_cast<const char*>(t) : "";
        };
        p.name               = text(0);
        p.role               = text(1);
        p.company            = text(2);
        p.department         = text(3);
        p.communicationStyle = text(4);
        p.notes              = text(5);
    }
    sqlite3_finalize(stmt);
    return p;
}

void Database::saveUserProfile(const UserProfile& p) {
    sqlite3* db = asDb(m_db);
    sqlite3_stmt* stmt = nullptr;
    sqlite3_prepare_v2(db,
        "INSERT OR REPLACE INTO user_profile(id,name,role,company,department,communication_style,notes) VALUES(1,?,?,?,?,?,?)",
        -1, &stmt, nullptr);
    sqlite3_bind_text(stmt, 1, p.name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, p.role.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, p.company.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, p.department.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, p.communicationStyle.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 6, p.notes.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

void Database::deletePersonEvent(int id) {
    sqlite3* db = asDb(m_db);
    sqlite3_stmt* stmt = nullptr;
    sqlite3_prepare_v2(db, "DELETE FROM people_events WHERE id=?", -1, &stmt, nullptr);
    sqlite3_bind_int(stmt, 1, id);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

// ── Projects ──────────────────────────────────────────────────────────────────

static Project rowToProject(sqlite3_stmt* stmt) {
    Project p;
    p.id          = sqlite3_column_int(stmt, 0);
    p.name        = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
    p.description = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
    p.startDate   = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
    p.status      = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
    auto* ca      = sqlite3_column_text(stmt, 5);
    p.createdAt   = ca ? reinterpret_cast<const char*>(ca) : "";
    return p;
}

std::vector<Project> Database::allProjects() {
    sqlite3* db = asDb(m_db);
    std::vector<Project> result;
    sqlite3_stmt* stmt = nullptr;
    const char* sql = "SELECT id,name,description,start_date,status,created_at FROM projects ORDER BY name COLLATE NOCASE";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return result;
    while (sqlite3_step(stmt) == SQLITE_ROW)
        result.push_back(rowToProject(stmt));
    sqlite3_finalize(stmt);
    return result;
}

std::optional<Project> Database::getProject(int id) {
    sqlite3* db = asDb(m_db);
    sqlite3_stmt* stmt = nullptr;
    const char* sql = "SELECT id,name,description,start_date,status,created_at FROM projects WHERE id=?";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return std::nullopt;
    sqlite3_bind_int(stmt, 1, id);
    std::optional<Project> result;
    if (sqlite3_step(stmt) == SQLITE_ROW)
        result = rowToProject(stmt);
    sqlite3_finalize(stmt);
    return result;
}

int Database::saveProject(const Project& p) {
    sqlite3* db = asDb(m_db);
    sqlite3_stmt* stmt = nullptr;
    if (p.id == 0) {
        sqlite3_prepare_v2(db, "INSERT INTO projects(name,description,start_date,status) VALUES(?,?,?,?)", -1, &stmt, nullptr);
        sqlite3_bind_text(stmt, 1, p.name.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, p.description.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, p.startDate.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 4, p.status.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return (int)sqlite3_last_insert_rowid(db);
    } else {
        sqlite3_prepare_v2(db, "UPDATE projects SET name=?,description=?,start_date=?,status=? WHERE id=?", -1, &stmt, nullptr);
        sqlite3_bind_text(stmt, 1, p.name.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, p.description.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, p.startDate.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 4, p.status.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 5, p.id);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return p.id;
    }
}

void Database::deleteProject(int id) {
    sqlite3* db = asDb(m_db);
    sqlite3_stmt* stmt = nullptr;
    sqlite3_prepare_v2(db, "DELETE FROM projects WHERE id=?", -1, &stmt, nullptr);
    sqlite3_bind_int(stmt, 1, id);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

// ── Project Members ───────────────────────────────────────────────────────────

std::vector<ProjectMember> Database::projectMembers(int projectId) {
    sqlite3* db = asDb(m_db);
    std::vector<ProjectMember> result;
    sqlite3_stmt* stmt = nullptr;
    const char* sql =
        "SELECT pm.project_id, pm.person_id, pm.member_role, p.name "
        "FROM project_members pm "
        "JOIN people p ON p.id=pm.person_id "
        "WHERE pm.project_id=? ORDER BY p.name COLLATE NOCASE";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return result;
    sqlite3_bind_int(stmt, 1, projectId);
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        ProjectMember m;
        m.projectId  = sqlite3_column_int(stmt, 0);
        m.personId   = sqlite3_column_int(stmt, 1);
        m.memberRole = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        m.personName = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        result.push_back(m);
    }
    sqlite3_finalize(stmt);
    return result;
}

void Database::addProjectMember(int projectId, int personId, const std::string& role) {
    sqlite3* db = asDb(m_db);
    sqlite3_stmt* stmt = nullptr;
    sqlite3_prepare_v2(db, "INSERT OR IGNORE INTO project_members(project_id,person_id,member_role) VALUES(?,?,?)", -1, &stmt, nullptr);
    sqlite3_bind_int(stmt, 1, projectId);
    sqlite3_bind_int(stmt, 2, personId);
    sqlite3_bind_text(stmt, 3, role.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

void Database::removeProjectMember(int projectId, int personId) {
    sqlite3* db = asDb(m_db);
    sqlite3_stmt* stmt = nullptr;
    sqlite3_prepare_v2(db, "DELETE FROM project_members WHERE project_id=? AND person_id=?", -1, &stmt, nullptr);
    sqlite3_bind_int(stmt, 1, projectId);
    sqlite3_bind_int(stmt, 2, personId);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

// ── Project Events ────────────────────────────────────────────────────────────

std::vector<ProjectEvent> Database::projectEvents(int projectId) {
    sqlite3* db = asDb(m_db);
    std::vector<ProjectEvent> result;
    sqlite3_stmt* stmt = nullptr;
    const char* sql = "SELECT id,project_id,event_date,event_type,content,created_at FROM project_events WHERE project_id=? ORDER BY event_date DESC, created_at DESC";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return result;
    sqlite3_bind_int(stmt, 1, projectId);
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        ProjectEvent e;
        e.id        = sqlite3_column_int(stmt, 0);
        e.projectId = sqlite3_column_int(stmt, 1);
        e.eventDate = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        e.eventType = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        e.content   = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
        auto* ca    = sqlite3_column_text(stmt, 5);
        e.createdAt = ca ? reinterpret_cast<const char*>(ca) : "";
        result.push_back(e);
    }
    sqlite3_finalize(stmt);

    // Load linked people for each event
    for (auto& ev : result) {
        sqlite3_stmt* ps = nullptr;
        const char* psql =
            "SELECT pep.person_id, p.name FROM project_event_people pep "
            "JOIN people p ON p.id=pep.person_id WHERE pep.event_id=?";
        if (sqlite3_prepare_v2(db, psql, -1, &ps, nullptr) == SQLITE_OK) {
            sqlite3_bind_int(ps, 1, ev.id);
            while (sqlite3_step(ps) == SQLITE_ROW) {
                ev.linkedPersonIds.push_back(sqlite3_column_int(ps, 0));
                ev.linkedPersonNames.push_back(reinterpret_cast<const char*>(sqlite3_column_text(ps, 1)));
            }
            sqlite3_finalize(ps);
        }
    }
    return result;
}

void Database::addProjectEvent(const ProjectEvent& e) {
    sqlite3* db = asDb(m_db);
    sqlite3_stmt* stmt = nullptr;
    sqlite3_prepare_v2(db, "INSERT INTO project_events(project_id,event_date,event_type,content) VALUES(?,?,?,?)", -1, &stmt, nullptr);
    sqlite3_bind_int(stmt, 1, e.projectId);
    sqlite3_bind_text(stmt, 2, e.eventDate.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, e.eventType.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, e.content.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_step(stmt);
    int newId = (int)sqlite3_last_insert_rowid(db);
    sqlite3_finalize(stmt);

    for (int personId : e.linkedPersonIds) {
        sqlite3_stmt* ps = nullptr;
        sqlite3_prepare_v2(db, "INSERT OR IGNORE INTO project_event_people(event_id,person_id) VALUES(?,?)", -1, &ps, nullptr);
        sqlite3_bind_int(ps, 1, newId);
        sqlite3_bind_int(ps, 2, personId);
        sqlite3_step(ps);
        sqlite3_finalize(ps);
    }
}

void Database::deleteProjectEvent(int id) {
    sqlite3* db = asDb(m_db);
    sqlite3_stmt* stmt = nullptr;
    sqlite3_prepare_v2(db, "DELETE FROM project_events WHERE id=?", -1, &stmt, nullptr);
    sqlite3_bind_int(stmt, 1, id);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

// ── Conversations ─────────────────────────────────────────────────────────────

std::vector<ConversationTurn> Database::conversations(int projectId) {
    sqlite3* db = asDb(m_db);
    std::vector<ConversationTurn> result;
    sqlite3_stmt* stmt = nullptr;
    const char* sql = "SELECT id,project_id,role,content,created_at FROM conversations WHERE project_id=? ORDER BY id ASC";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return result;
    sqlite3_bind_int(stmt, 1, projectId);
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        ConversationTurn t;
        t.id        = sqlite3_column_int(stmt, 0);
        t.projectId = sqlite3_column_int(stmt, 1);
        t.role      = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        t.content   = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        auto* ca    = sqlite3_column_text(stmt, 4);
        t.createdAt = ca ? reinterpret_cast<const char*>(ca) : "";
        result.push_back(t);
    }
    sqlite3_finalize(stmt);
    return result;
}

void Database::addConversationTurn(const ConversationTurn& t) {
    sqlite3* db = asDb(m_db);
    sqlite3_stmt* stmt = nullptr;
    sqlite3_prepare_v2(db, "INSERT INTO conversations(project_id,role,content) VALUES(?,?,?)", -1, &stmt, nullptr);
    if (t.projectId > 0)
        sqlite3_bind_int(stmt, 1, t.projectId);
    else
        sqlite3_bind_null(stmt, 1);
    sqlite3_bind_text(stmt, 2, t.role.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, t.content.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

void Database::clearConversations(int projectId) {
    sqlite3* db = asDb(m_db);
    sqlite3_stmt* stmt = nullptr;
    if (projectId > 0) {
        sqlite3_prepare_v2(db, "DELETE FROM conversations WHERE project_id=?", -1, &stmt, nullptr);
        sqlite3_bind_int(stmt, 1, projectId);
    } else {
        sqlite3_prepare_v2(db, "DELETE FROM conversations WHERE project_id IS NULL", -1, &stmt, nullptr);
    }
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

// ── Org Relationships ─────────────────────────────────────────────────────────

std::vector<OrgRelationship> Database::orgRelationships(int personId) {
    sqlite3* db = asDb(m_db);
    std::vector<OrgRelationship> result;
    sqlite3_stmt* stmt = nullptr;
    const char* sql =
        "SELECT r.person_id, r.related_person_id, p.name, r.relationship_type, r.notes "
        "FROM org_relationships r "
        "JOIN people p ON p.id=r.related_person_id "
        "WHERE r.person_id=? ORDER BY p.name COLLATE NOCASE";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return result;
    sqlite3_bind_int(stmt, 1, personId);
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        OrgRelationship r;
        r.personId          = sqlite3_column_int(stmt, 0);
        r.relatedPersonId   = sqlite3_column_int(stmt, 1);
        r.relatedPersonName = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        r.relationshipType  = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        auto* n             = sqlite3_column_text(stmt, 4);
        r.notes             = n ? reinterpret_cast<const char*>(n) : "";
        result.push_back(r);
    }
    sqlite3_finalize(stmt);
    return result;
}

void Database::addOrgRelationship(const OrgRelationship& r) {
    sqlite3* db = asDb(m_db);
    sqlite3_stmt* stmt = nullptr;
    sqlite3_prepare_v2(db,
        "INSERT OR REPLACE INTO org_relationships(person_id,related_person_id,relationship_type,notes) VALUES(?,?,?,?)",
        -1, &stmt, nullptr);
    sqlite3_bind_int(stmt, 1, r.personId);
    sqlite3_bind_int(stmt, 2, r.relatedPersonId);
    sqlite3_bind_text(stmt, 3, r.relationshipType.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, r.notes.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

void Database::removeOrgRelationship(int personId, int relatedPersonId) {
    sqlite3* db = asDb(m_db);
    sqlite3_stmt* stmt = nullptr;
    sqlite3_prepare_v2(db,
        "DELETE FROM org_relationships WHERE person_id=? AND related_person_id=?",
        -1, &stmt, nullptr);
    sqlite3_bind_int(stmt, 1, personId);
    sqlite3_bind_int(stmt, 2, relatedPersonId);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

std::vector<Person> Database::directReports(int managerId) {
    sqlite3* db = asDb(m_db);
    std::vector<Person> result;
    sqlite3_stmt* stmt = nullptr;
    std::string sql = std::string(kPeopleSelect) + "WHERE p.manager_id=? ORDER BY p.name COLLATE NOCASE";
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) return result;
    sqlite3_bind_int(stmt, 1, managerId);
    while (sqlite3_step(stmt) == SQLITE_ROW)
        result.push_back(rowToPerson(stmt));
    sqlite3_finalize(stmt);
    return result;
}
