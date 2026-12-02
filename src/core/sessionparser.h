#pragma once

#include <QDateTime>
#include <QList>
#include <QString>

#include <optional>

struct Turn {
    QDateTime time;
    QString prompt;
    std::optional<QString> answer;
};

struct Session {
    QString id;
    std::optional<QString> title;
    QList<Turn> turns;
};

class QJsonObject;

// Reads a Claude Code transcript (JSONL). Incremental: feed() gets only newly appended
// lines and the instance keeps its state between calls.
class SessionParser
{
public:
    explicit SessionParser(const QString &sessionId);

    void feed(const QString &line);
    Session snapshot() const;

private:
    void onUser(const QJsonObject &obj);
    void onAssistant(const QJsonObject &obj);
    void onAttachment(const QJsonObject &obj);
    void addTurn(const QString &raw, const QString &timestamp);
    void warnOnce(const QString &what);

    QString m_sessionId;
    std::optional<QString> m_title;
    QList<Turn> m_turns;
    bool m_warned = false;
};
