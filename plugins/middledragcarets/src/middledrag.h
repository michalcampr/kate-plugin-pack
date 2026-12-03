#pragma once

#include <QObject>
#include <QPoint>
#include <QPointer>

namespace KTextEditor
{
class View;
}

// Dragging with the middle mouse button puts a caret on every line between the press and the
// mouse; dragging sideways selects that column on every line. A middle click without a drag
// still reaches the editor, so pasting the selection clipboard keeps working.
class MiddleDragCarets : public QObject
{
    Q_OBJECT

public:
    explicit MiddleDragCarets(KTextEditor::View *view);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void dragTo(QPoint pos);

    KTextEditor::View *m_view;
    QPointer<QWidget> m_inner;
    QPoint m_pressPos;
    QPoint m_pressGlobalPos;
    Qt::KeyboardModifiers m_pressModifiers;
    bool m_pressed = false;
    bool m_dragging = false;
    bool m_replaying = false;
};
