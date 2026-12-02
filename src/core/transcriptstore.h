#pragma once

#include "sessionparser.h"

#include <QString>
#include <QStringList>

#include <map>
#include <optional>

// Transcripts of one project in <claude config dir>/projects/<slug>/. refresh() reads
// only what was appended since the last call.
class TranscriptStore
{
public:
    explicit TranscriptStore(const QString &dir, int maxSessions = 30);

    // Store for sessions started in basePath; respects CLAUDE_CONFIG_DIR.
    static TranscriptStore forProject(const QString &basePath);
    static QString projectDir(const QString &basePath);

    // Up to maxSessions most recently active sessions that have at least one prompt,
    // or nullopt when nothing changed since the last call.
    std::optional<QList<Session>> refresh();

    QString dir() const;

private:
    struct Tracked {
        SessionParser parser;
        qint64 offset = 0;
        qint64 seenLength = 0;
        qint64 mtime = 0;
    };

    bool readNew(const QString &path, Tracked &t);

    QString m_dir;
    int m_maxSessions;
    std::map<QString, Tracked> m_tracked;
    QStringList m_lastIds;
};
