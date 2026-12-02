#pragma once

#include "sessionparser.h"

#include <QSet>
#include <QTreeWidget>

// Tree session -> prompt -> first line of the answer. update() changes the tree in place,
// so selection, expansion and scroll position survive a refresh.
class HistoryTree : public QTreeWidget
{
    Q_OBJECT

public:
    enum Kind { SessionRow = 1, TurnRow, AnswerRow };
    static constexpr int KindRole = Qt::UserRole;
    static constexpr int ValueRole = Qt::UserRole + 1;

    explicit HistoryTree(QWidget *parent = nullptr);

    // Sessions in store order: the most recently active first.
    void update(const QList<Session> &sessions);

    // Forgets everything shown, e.g. when the window switches to another project.
    void clearSessions();
    // Today's times show without a date; the plugin calls this on every poll, so they gain one after midnight.
    void setToday(const QDate &today);

    bool showAll() const;
    void setShowAll(bool showAll);

    // Full text of the selected prompt; on an answer row, of the prompt it answers.
    QString selectedPrompt() const;
    // Command resuming the session the selected row belongs to.
    QString selectedResumeCommand() const;

    static QString sessionLabel(const Session &session, const QDate &today = QDate::currentDate());
    static QString formatTime(const QDateTime &time, const QDate &today = QDate::currentDate());

private:
    void rerender(bool followLast, const QSet<QString> &expand = {});
    void render(const QList<Session> &sessions, const QSet<QString> &expand);
    void syncTurns(QTreeWidgetItem *sessionItem, const Session &session);
    void syncAnswer(QTreeWidgetItem *turnItem, const Turn &turn);
    void expandTurns(QTreeWidgetItem *sessionItem, int from);
    bool atBottom() const;

    QList<Session> m_sessions;
    QString m_shownId;
    bool m_showAll = false;
    bool m_loaded = false;
    bool m_firstRender = true;
    QDate m_today = QDate::currentDate();
};
