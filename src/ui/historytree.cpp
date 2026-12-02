#include "historytree.h"

#include <QHeaderView>
#include <QScrollBar>

#include <algorithm>

namespace
{
QString oneLine(const QString &s)
{
    return s.section(QLatin1Char('\n'), 0, 0).left(200);
}

QString tooltip(const QString &text)
{
    return QStringLiteral("<qt>") + text.left(2000).toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>")) + QStringLiteral("</qt>");
}

QString turnLabel(const Turn &turn, const QDate &today)
{
    const QString time = HistoryTree::formatTime(turn.time, today);
    return time.isEmpty() ? oneLine(turn.prompt) : time + QStringLiteral("  ") + oneLine(turn.prompt);
}

bool isCommand(const QString &prompt)
{
    return prompt.startsWith(QLatin1Char('/')) || prompt.startsWith(QLatin1String("! "));
}

QTreeWidgetItem *sessionOf(QTreeWidgetItem *item)
{
    while (item && item->parent()) {
        item = item->parent();
    }
    return item;
}
}

HistoryTree::HistoryTree(QWidget *parent)
    : QTreeWidget(parent)
{
    setHeaderHidden(true);
    setColumnCount(1);
    setUniformRowHeights(true);
    setTextElideMode(Qt::ElideRight);
    // An expanded session shows all prompts with answers.
    connect(this, &QTreeWidget::itemExpanded, this, [this](QTreeWidgetItem *item) {
        if (item->data(0, KindRole).toInt() == SessionRow) {
            expandTurns(item, 0);
        }
    });
}

void HistoryTree::update(const QList<Session> &sessions)
{
    // The first non-empty result is the initial load, not new sessions.
    QSet<QString> fresh;
    if (m_loaded) {
        QSet<QString> known;
        for (const Session &s : std::as_const(m_sessions)) {
            known.insert(s.id);
        }
        for (const Session &s : sessions) {
            if (!known.contains(s.id)) {
                fresh.insert(s.id);
            }
        }
    }
    m_loaded = m_loaded || !sessions.isEmpty();
    m_sessions = sessions;
    rerender(false, fresh);
}

void HistoryTree::clearSessions()
{
    m_sessions.clear();
    m_shownId.clear();
    m_loaded = false;
    m_firstRender = true;
    clear();
}

void HistoryTree::setToday(const QDate &today)
{
    if (today == m_today) {
        return;
    }
    m_today = today;
    rerender(false);
}

bool HistoryTree::showAll() const
{
    return m_showAll;
}

void HistoryTree::setShowAll(bool showAll)
{
    if (showAll == m_showAll) {
        return;
    }
    m_showAll = showAll;
    rerender(true);
}

QString HistoryTree::selectedPrompt() const
{
    QTreeWidgetItem *item = currentItem();
    if (!item) {
        return {};
    }
    if (item->data(0, KindRole).toInt() == AnswerRow) {
        item = item->parent();
    }
    return item->data(0, KindRole).toInt() == TurnRow ? item->data(0, ValueRole).toString() : QString();
}

QString HistoryTree::selectedResumeCommand() const
{
    QTreeWidgetItem *session = sessionOf(currentItem());
    return session ? QStringLiteral("claude --resume ") + session->data(0, ValueRole).toString() : QString();
}

QString HistoryTree::sessionLabel(const Session &session, const QDate &today)
{
    QString label = oneLine(session.title.value_or(session.turns.isEmpty() ? QString() : session.turns.first().prompt));
    if (session.turns.isEmpty()) {
        return label;
    }
    const QString last = formatTime(session.turns.last().time, today);
    label += QStringLiteral("  ") + (last.isEmpty() ? QString() : last + QStringLiteral(" · ")) + QString::number(session.turns.size());
    // Phase of the task: the last slash command, e.g. /review-fix.
    const auto phase = std::find_if(session.turns.crbegin(), session.turns.crend(), [](const Turn &t) {
        return t.prompt.startsWith(QLatin1Char('/'));
    });
    if (phase != session.turns.crend()) {
        label += QStringLiteral(" · ") + phase->prompt.section(QLatin1Char(' '), 0, 0).section(QLatin1Char('\n'), 0, 0);
    }
    return label;
}

QString HistoryTree::formatTime(const QDateTime &time, const QDate &today)
{
    if (!time.isValid()) {
        return {};
    }
    const QDateTime local = time.toLocalTime();
    return local.date() == today ? local.toString(QStringLiteral("HH:mm")) : QLocale().toString(local, QLocale::ShortFormat);
}

void HistoryTree::rerender(bool followLast, const QSet<QString> &expand)
{
    if (m_showAll) {
        m_shownId.clear();
        render(m_sessions, expand);
        return;
    }
    // Follow the conversation like a terminal does: only when the view was already at the bottom,
    // so reading an older prompt is not interrupted by the next refresh.
    const bool follow = followLast || atBottom();
    const QList<Session> shown = m_sessions.mid(0, 1);
    const QString shownId = shown.isEmpty() ? QString() : shown.first().id;
    const bool switched = shownId != m_shownId;
    m_shownId = shownId;
    render(shown, {});
    if (topLevelItemCount() > 0) {
        topLevelItem(0)->setExpanded(true);
    }
    if (follow || switched) {
        // Lay the rows out now, otherwise the scroll bar still has the old range.
        executeDelayedItemsLayout();
        scrollToBottom();
    }
}

// Sessions by start time, newest on top: new ones appear on top and nothing jumps.
void HistoryTree::render(const QList<Session> &sessions, const QSet<QString> &expand)
{
    QList<Session> wanted = sessions;
    std::stable_sort(wanted.begin(), wanted.end(), [](const Session &a, const Session &b) {
        const qint64 ta = a.turns.isEmpty() ? 0 : a.turns.first().time.toMSecsSinceEpoch();
        const qint64 tb = b.turns.isEmpty() ? 0 : b.turns.first().time.toMSecsSinceEpoch();
        return ta > tb;
    });
    QSet<QString> wantedIds;
    for (const Session &s : std::as_const(wanted)) {
        wantedIds.insert(s.id);
    }
    QHash<QString, QTreeWidgetItem *> existing;
    for (int i = topLevelItemCount() - 1; i >= 0; --i) {
        QTreeWidgetItem *item = topLevelItem(i);
        const QString id = item->data(0, ValueRole).toString();
        if (wantedIds.contains(id)) {
            existing.insert(id, item);
        } else {
            delete takeTopLevelItem(i);
        }
    }
    for (int index = 0; index < wanted.size(); ++index) {
        const Session &session = wanted.at(index);
        QTreeWidgetItem *item = existing.value(session.id);
        if (!item) {
            item = new QTreeWidgetItem();
            item->setData(0, KindRole, SessionRow);
            item->setData(0, ValueRole, session.id);
            QFont bold = font();
            bold.setBold(true);
            item->setFont(0, bold);
            insertTopLevelItem(index, item);
            item->setText(0, sessionLabel(session, m_today));
            syncTurns(item, session);
            if (expand.contains(session.id)) {
                item->setExpanded(true);
            }
        } else {
            item->setText(0, sessionLabel(session, m_today));
            syncTurns(item, session);
        }
    }
    if (m_firstRender && topLevelItemCount() > 0) {
        m_firstRender = false;
        topLevelItem(0)->setExpanded(true);
    }
}

void HistoryTree::syncTurns(QTreeWidgetItem *sessionItem, const Session &session)
{
    while (sessionItem->childCount() > session.turns.size()) {
        delete sessionItem->takeChild(sessionItem->childCount() - 1);
    }
    const int known = sessionItem->childCount();
    for (int i = 0; i < session.turns.size(); ++i) {
        const Turn &turn = session.turns.at(i);
        QTreeWidgetItem *item;
        if (i < known) {
            item = sessionItem->child(i);
        } else {
            item = new QTreeWidgetItem();
            item->setData(0, KindRole, TurnRow);
            sessionItem->addChild(item);
        }
        const QString label = turnLabel(turn, m_today);
        if (item->data(0, ValueRole).toString() != turn.prompt || item->text(0) != label) {
            item->setData(0, ValueRole, turn.prompt);
            item->setText(0, label);
            item->setToolTip(0, tooltip(turn.prompt));
            item->setForeground(0, isCommand(turn.prompt) ? palette().brush(QPalette::Link) : QBrush());
        }
        syncAnswer(item, turn);
    }
    if (sessionItem->isExpanded()) {
        expandTurns(sessionItem, known);
    }
}

void HistoryTree::syncAnswer(QTreeWidgetItem *turnItem, const Turn &turn)
{
    if (!turn.answer) {
        delete turnItem->takeChild(0);
        return;
    }
    const QString text = oneLine(*turn.answer);
    if (turnItem->childCount() == 0) {
        auto *item = new QTreeWidgetItem();
        item->setData(0, KindRole, AnswerRow);
        QFont italic = font();
        italic.setItalic(true);
        item->setFont(0, italic);
        item->setForeground(0, palette().brush(QPalette::PlaceholderText));
        item->setText(0, text);
        item->setToolTip(0, tooltip(*turn.answer));
        turnItem->addChild(item);
        // An answer arrived for a shown prompt (a leaf so far, so not collapsible): show it.
        if (turnItem->parent() && turnItem->parent()->isExpanded()) {
            turnItem->setExpanded(true);
        }
    } else if (turnItem->child(0)->text(0) != text) {
        turnItem->child(0)->setText(0, text);
        turnItem->child(0)->setToolTip(0, tooltip(*turn.answer));
    }
}

void HistoryTree::expandTurns(QTreeWidgetItem *sessionItem, int from)
{
    for (int i = from; i < sessionItem->childCount(); ++i) {
        sessionItem->child(i)->setExpanded(true);
    }
}

bool HistoryTree::atBottom() const
{
    const QScrollBar *bar = verticalScrollBar();
    return bar->value() >= bar->maximum();
}
