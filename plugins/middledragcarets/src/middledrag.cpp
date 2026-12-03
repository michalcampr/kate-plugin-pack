#include "middledrag.h"

#include <KTextEditor/View>

#include <QApplication>
#include <QMouseEvent>

using KTextEditor::Cursor;
using KTextEditor::Range;

MiddleDragCarets::MiddleDragCarets(KTextEditor::View *view)
    : QObject(view)
    , m_view(view)
    // Mouse events go to the editor's inner widget, which the view sets as its focus proxy.
    , m_inner(view->focusProxy())
{
    if (m_inner) {
        m_inner->installEventFilter(this);
    }
}

bool MiddleDragCarets::eventFilter(QObject *watched, QEvent *event)
{
    if (watched != m_inner || m_replaying) {
        return false;
    }
    switch (event->type()) {
    case QEvent::MouseButtonPress: {
        auto *e = static_cast<QMouseEvent *>(event);
        if (e->button() != Qt::MiddleButton || e->buttons() != Qt::MiddleButton) {
            return false;
        }
        m_pressed = true;
        m_dragging = false;
        m_pressPos = e->position().toPoint();
        m_pressGlobalPos = e->globalPosition().toPoint();
        m_pressModifiers = e->modifiers();
        return true;
    }
    case QEvent::MouseMove: {
        auto *e = static_cast<QMouseEvent *>(event);
        if (!m_pressed) {
            return false;
        }
        const QPoint pos = e->position().toPoint();
        m_dragging = m_dragging || (pos - m_pressPos).manhattanLength() >= QApplication::startDragDistance();
        if (m_dragging) {
            dragTo(pos);
        }
        return true;
    }
    case QEvent::MouseButtonRelease: {
        auto *e = static_cast<QMouseEvent *>(event);
        if (!m_pressed || e->button() != Qt::MiddleButton) {
            return false;
        }
        m_pressed = false;
        if (m_dragging) {
            return true;
        }
        // A plain click: hand the held-back press to the editor, the release follows as usual.
        QMouseEvent press(QEvent::MouseButtonPress, m_pressPos, m_pressGlobalPos, Qt::MiddleButton, Qt::MiddleButton, m_pressModifiers);
        m_replaying = true;
        QApplication::sendEvent(m_inner, &press);
        m_replaying = false;
        return false;
    }
    default:
        return false;
    }
}

void MiddleDragCarets::dragTo(QPoint pos)
{
    const QPoint from = m_inner->mapTo(m_view, m_pressPos);
    const QPoint to = m_inner->mapTo(m_view, pos);
    const Cursor first = m_view->coordinatesToCursor(from);
    const Cursor last = m_view->coordinatesToCursor(to);
    if (!first.isValid() || !last.isValid()) {
        return;
    }
    // The line under the mouse goes first: it gets the primary caret.
    QList<Cursor> carets;
    QList<Range> ranges;
    const int step = last.line() >= first.line() ? -1 : 1;
    for (int line = last.line();; line += step) {
        const QPoint lineTop = m_view->cursorToCoordinate(Cursor(line, 0));
        if (lineTop.y() >= 0) {
            const int y = lineTop.y() + 1;
            // Per line, so tabs and short lines put the caret where the mouse column is, or at the line end.
            const Cursor start = m_view->coordinatesToCursor(QPoint(from.x(), y));
            const Cursor end = m_view->coordinatesToCursor(QPoint(to.x(), y));
            if (start.isValid() && end.isValid()) {
                carets << end;
                ranges << Range(start, end);
            }
        }
        if (line == first.line()) {
            break;
        }
    }
    const bool column = std::any_of(ranges.cbegin(), ranges.cend(), [](const Range &r) {
        return !r.isEmpty();
    });
    if (column) {
        m_view->setSelections(ranges);
    } else {
        m_view->removeSelection();
        m_view->setCursorPositions(carets);
    }
}
