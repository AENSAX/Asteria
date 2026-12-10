#include "libraryschema.h"
#include "sqlhelpers.h"
#include <QStringList>

using namespace LibrarySql;

namespace {
void ensureBrowsingIndexes(QSqlDatabase &database)
{
    query(database, "CREATE INDEX IF NOT EXISTS idx_posts_visible_order "
                    "ON posts(trashed_at,sort_order DESC,id DESC,rating)");
    query(database, "CREATE INDEX IF NOT EXISTS idx_posts_imported ON posts(imported_at DESC,id DESC)");
    query(database, "CREATE INDEX IF NOT EXISTS idx_posts_visible_imported "
                    "ON posts(trashed_at,imported_at DESC,id DESC,rating)");
}
const QString ImportTasksTable = QStringLiteral(R"sql(CREATE TABLE import_tasks (
    id INTEGER PRIMARY KEY AUTOINCREMENT CHECK(id>0),started_at INTEGER NOT NULL
))sql");
const QString PostsTable = QStringLiteral(R"sql(CREATE TABLE posts (
        id INTEGER PRIMARY KEY,file_id INTEGER NOT NULL REFERENCES files(id) ON DELETE RESTRICT,
        original_name TEXT NOT NULL,imported_at INTEGER NOT NULL,
        import_task_id INTEGER NOT NULL REFERENCES import_tasks(id) ON DELETE RESTRICT,
        rating TEXT NOT NULL DEFAULT 'unrated' CHECK(rating IN ('unrated','explicit','questionable','sensitive','general')),
        trashed_at INTEGER,sort_order INTEGER NOT NULL DEFAULT 0
    ))sql");
void createPostIndexes(QSqlDatabase &database)
{
    query(database, "CREATE INDEX idx_posts_order ON posts(sort_order DESC,id DESC)");
    query(database, "CREATE INDEX idx_posts_file ON posts(file_id)");
    query(database, "CREATE INDEX idx_posts_visibility ON posts(trashed_at,rating,id)");
    query(database, "CREATE INDEX idx_posts_import_task ON posts(import_task_id,id)");
    query(database, R"sql(CREATE TRIGGER immutable_post_import_task BEFORE UPDATE OF import_task_id ON posts
        WHEN NEW.import_task_id IS NOT OLD.import_task_id
        BEGIN SELECT RAISE(ABORT,'Import task cannot be changed'); END)sql");
}
} // namespace


void LibrarySchema::initialize(QSqlDatabase &database)
{
    constexpr int ApplicationId = 0x41535452;
    const auto pragma = [&](const QString &name) {
        auto row = query(database, "PRAGMA " + name);
        row.next();
        return row.value(0).toInt();
    };
    const auto version = pragma("user_version"), application = pragma("application_id");
    if (version == FormatVersion && application == ApplicationId) {
        ensureBrowsingIndexes(database);
        return;
    }
    auto tables = query(database, "SELECT COUNT(*) FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%'");
    tables.next();
    const bool empty = tables.value(0).toInt() == 0;
    tables.finish();
    if (!empty || version != 0 || application != 0)
        fail(QStringLiteral("收藏库格式不受支持，请保留原库并使用匹配版本"));
    Transaction transaction(database);
    const QStringList statements{
        R"sql(CREATE TABLE files (
            id INTEGER PRIMARY KEY,
            sha256 BLOB NOT NULL UNIQUE CHECK(typeof(sha256)='blob' AND length(sha256)=32),
            relative_path TEXT NOT NULL UNIQUE,
            mime_type TEXT NOT NULL,extension TEXT NOT NULL,
            size_bytes INTEGER NOT NULL CHECK(size_bytes>=0),
            width INTEGER NOT NULL CHECK(width>0),height INTEGER NOT NULL CHECK(height>0)
        ))sql",
        ImportTasksTable,
        PostsTable,
        R"sql(CREATE TABLE tag_namespaces (
            id INTEGER PRIMARY KEY,name TEXT NOT NULL UNIQUE,
            CHECK((id=0 AND name='') OR (id>0 AND length(trim(name))>0 AND instr(name,':')=0))
        ))sql",
        "INSERT INTO tag_namespaces(id,name) VALUES(0,'')",
        R"sql(CREATE TABLE tags (
            id INTEGER PRIMARY KEY,namespace_id INTEGER NOT NULL DEFAULT 0 REFERENCES tag_namespaces(id) ON DELETE RESTRICT,
            name TEXT NOT NULL CHECK(length(trim(name))>0),UNIQUE(namespace_id,name)
        ))sql",
        "CREATE INDEX idx_tags_name_nocase ON tags(name COLLATE NOCASE)",
        R"sql(CREATE TABLE post_tags (
            post_id INTEGER NOT NULL REFERENCES posts(id) ON DELETE CASCADE,
            tag_id INTEGER NOT NULL REFERENCES tags(id) ON DELETE CASCADE,
            PRIMARY KEY(post_id,tag_id)
        ) WITHOUT ROWID)sql",
        "CREATE INDEX idx_post_tags_tag ON post_tags(tag_id,post_id)",
        R"sql(CREATE TABLE post_sources (
            post_id INTEGER NOT NULL REFERENCES posts(id) ON DELETE CASCADE,
            position INTEGER NOT NULL CHECK(position>=0),value TEXT NOT NULL CHECK(length(trim(value))>0),
            PRIMARY KEY(post_id,value),UNIQUE(post_id,position)
        ) WITHOUT ROWID)sql",
        "CREATE TABLE library_settings(key TEXT PRIMARY KEY,value TEXT NOT NULL) WITHOUT ROWID",
        R"sql(CREATE TABLE artists (
            id INTEGER PRIMARY KEY,name TEXT NOT NULL CHECK(length(trim(name))>0),
            style_tags_json TEXT NOT NULL DEFAULT '[]',homepages_json TEXT NOT NULL DEFAULT '[]',note TEXT NOT NULL DEFAULT ''
        ))sql",
        "CREATE INDEX idx_artists_name ON artists(name COLLATE NOCASE,id)",
        R"sql(CREATE TABLE artist_work_tags (
            artist_id INTEGER NOT NULL REFERENCES artists(id) ON DELETE CASCADE,
            tag_id INTEGER NOT NULL REFERENCES tags(id) ON DELETE CASCADE,
            position INTEGER NOT NULL CHECK(position>=0),PRIMARY KEY(artist_id,tag_id),UNIQUE(artist_id,position)
        ) WITHOUT ROWID)sql",
        "CREATE INDEX idx_artist_work_tags_tag ON artist_work_tags(tag_id,artist_id)"};
    for (const auto &sql : statements)
        query(database, sql);
    createPostIndexes(database);
    ensureBrowsingIndexes(database);
    query(database, "PRAGMA application_id=" + QString::number(ApplicationId));
    query(database, "PRAGMA user_version=" + QString::number(FormatVersion));
    transaction.commit();
}
