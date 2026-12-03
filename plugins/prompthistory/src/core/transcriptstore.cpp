#include "transcriptstore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

#include <set>

TranscriptStore::TranscriptStore(const QString &dir, int maxSessions)
    : m_dir(dir)
    , m_maxSessions(maxSessions)
{
}

TranscriptStore TranscriptStore::forProject(const QString &basePath)
{
    return TranscriptStore(projectDir(basePath));
}

QString TranscriptStore::projectDir(const QString &basePath)
{
    QString configDir = qEnvironmentVariable("CLAUDE_CONFIG_DIR");
    if (configDir.isEmpty()) {
        configDir = QDir::homePath() + QStringLiteral("/.claude");
    }
    static const QRegularExpression nonAlnum(QStringLiteral("[^A-Za-z0-9]"));
    QString slug = basePath;
    slug.replace(nonAlnum, QStringLiteral("-"));
    return configDir + QStringLiteral("/projects/") + slug;
}

QString TranscriptStore::dir() const
{
    return m_dir;
}

std::optional<QList<Session>> TranscriptStore::refresh()
{
    const QFileInfoList files =
        QDir(m_dir).entryInfoList({QStringLiteral("*.jsonl")}, QDir::Files, QDir::Time);
    QList<Session> result;
    std::set<QString> visited;
    bool changed = false;
    for (const QFileInfo &f : files) {
        if (result.size() >= m_maxSessions) {
            break;
        }
        const QString name = f.fileName();
        const QString id = f.completeBaseName();
        visited.insert(name);
        const qint64 len = f.size();
        const qint64 mod = f.lastModified().toMSecsSinceEpoch();
        auto it = m_tracked.try_emplace(name, Tracked{SessionParser(id)}).first;
        if (len < it->second.offset) {
            // The file was rewritten; start over.
            it->second = Tracked{SessionParser(id)};
        }
        Tracked &t = it->second;
        if (mod != t.mtime || len != t.seenLength) {
            t.mtime = mod;
            t.seenLength = len;
            if (readNew(f.filePath(), t)) {
                changed = true;
            }
        }
        Session s = t.parser.snapshot();
        if (!s.turns.isEmpty()) {
            result.append(std::move(s));
        }
    }
    std::erase_if(m_tracked, [&](const auto &entry) {
        return !visited.contains(entry.first);
    });
    QStringList ids;
    for (const Session &s : result) {
        ids << s.id;
    }
    if (!changed && ids == m_lastIds) {
        return std::nullopt;
    }
    m_lastIds = ids;
    return result;
}

bool TranscriptStore::readNew(const QString &path, Tracked &t)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size() <= t.offset || !f.seek(t.offset)) {
        return false;
    }
    const QByteArray buf = f.readAll();
    // Leave an unfinished last line for the next round.
    const qsizetype end = buf.lastIndexOf('\n');
    if (end < 0) {
        return false;
    }
    for (const QByteArray &line : buf.left(end).split('\n')) {
        t.parser.feed(QString::fromUtf8(line));
    }
    t.offset += end + 1;
    return true;
}
