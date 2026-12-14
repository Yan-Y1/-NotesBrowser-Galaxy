#pragma once
#include <QtCore>

struct Topic {
    QString key, name, shortName;
    bool focus = false;
    QStringList kw;
};
const QList<Topic> &topics();
int topicIndex(const QString &key);
QString stripFront(const QString &md);
QString detectRoot(const QString &appDir);

struct AiEntry {
    QString cat;
    qint64 mtime = 0;
};

struct Note {
    QString title, rel, text, raw, summary;
    QStringList tags;
    qint64 modified = 0, size = 0;
    int localTopic = 0, topic = 0, headingCount = 0, score = 0;
    bool star = false;

    bool markdown() const { return rel.endsWith(".md", Qt::CaseInsensitive); }
    QString date() const { return QDateTime::fromMSecsSinceEpoch(modified).toString("yyyy-MM-dd"); }
};

// The worker builds a new snapshot. GUI components keep the previous one during refresh.
struct Library {
    QString root;
    QVector<Note> notes;
    QVector<int> counts;
    QHash<QString, int> byPath;
    QHash<QString, QVector<int>> byStem;
    QSet<QString> images;
    QHash<QString, QStringList> imagesByName;
    int stars = 0, skipped = 0, reused = 0;
    QString error;

    static Library scan(const QString &root, const QHash<QString, AiEntry> &cache, const Library &previous);
    void categorize(const QHash<QString, AiEntry> &cache, const QHash<QString, QString> &assigned = {});
    int index(const QString &rel) const { return byPath.value(rel.toCaseFolded(), -1); }
    int resolveNote(int from, const QString &path) const;
    QString resolveImage(int from, const QString &path) const;
    int topicCount() const { return counts.size() - counts.count(0); }
};

// Shared by the map, sidebar and result list. All paths are relative to this vault.
struct ReadingState {
    QSet<QString> favorites;
    QHash<QString, QString> assigned;
    QStringList recent;
    QHash<QString, double> positions;
    void restore(const QString &root);
    void save() const;
    void opened(const QString &rel);

private:
    QString group;
};

enum class SortOrder { Smart, Updated, Title };
struct Query {
    QString scope = "all"; // all, stars, saved, recent, or a topic key
    QString text;
    SortOrder order = SortOrder::Smart;
};
struct Result {
    int id = -1;
    int rank = 0;
    QString excerpt;
};
QStringList queryTerms(const QString &text);
QVector<Result> searchNotes(const Library &lib, const ReadingState &state, const Query &query);
