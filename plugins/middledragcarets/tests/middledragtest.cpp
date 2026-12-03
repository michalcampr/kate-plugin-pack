#include "middledrag.h"

#include <KTextEditor/Document>
#include <KTextEditor/Editor>
#include <KTextEditor/View>

#include <QMouseEvent>
#include <QTest>

#include <algorithm>
#include <memory>

namespace
{
using KTextEditor::Cursor;
using KTextEditor::Range;

// Records middle-button events that get past MiddleDragCarets to the editor.
class Recorder : public QObject
{
public:
    QList<QEvent::Type> middle;

    bool eventFilter(QObject *, QEvent *event) override
    {
        const auto type = event->type();
        if ((type == QEvent::MouseButtonPress || type == QEvent::MouseButtonRelease)
            && static_cast<QMouseEvent *>(event)->button() == Qt::MiddleButton) {
            middle << type;
        }
        return false;
    }
};

QList<Cursor> sorted(QList<Cursor> cursors)
{
    std::sort(cursors.begin(), cursors.end());
    return cursors;
}

QList<Range> sorted(QList<Range> ranges)
{
    std::sort(ranges.begin(), ranges.end(), [](const Range &a, const Range &b) {
        return a.start() < b.start();
    });
    return ranges;
}
}

class MiddleDragTest : public QObject
{
    Q_OBJECT

    std::unique_ptr<KTextEditor::Document> m_doc;
    KTextEditor::View *m_view = nullptr;
    QWidget *m_inner = nullptr;
    Recorder m_recorder;

    void open(const QString &text)
    {
        m_doc.reset(KTextEditor::Editor::instance()->createDocument(nullptr));
        m_doc->setText(text);
        m_view = m_doc->createView(nullptr);
        m_view->resize(600, 300);
        m_view->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_view));
        m_inner = m_view->focusProxy();
        QVERIFY(m_inner);
        // Installed first, so it runs after MiddleDragCarets and sees only what it lets through.
        m_recorder.middle.clear();
        m_inner->installEventFilter(&m_recorder);
        new MiddleDragCarets(m_view);
    }

    QPoint at(int line, int column) const
    {
        return m_inner->mapFrom(m_view, m_view->cursorToCoordinate(Cursor(line, column)) + QPoint(1, 3));
    }

    void drag(Qt::MouseButton button, QPoint from, QPoint to)
    {
        QTest::mousePress(m_inner, button, {}, from);
        QTest::mouseMove(m_inner, (from + to) / 2);
        QTest::mouseMove(m_inner, to);
        QTest::mouseRelease(m_inner, button, {}, to);
    }

private Q_SLOTS:
    void cleanup()
    {
        delete m_view;
        m_doc.reset();
    }

    void verticalDragPutsCaretOnEveryLine()
    {
        open(QStringLiteral("aaaaaaaaaa\nbbbbbbbbbb\ncccccccccc\ndddddddddd"));
        drag(Qt::MiddleButton, at(0, 2), at(3, 2));
        QCOMPARE(sorted(m_view->cursorPositions()), (QList<Cursor>{{0, 2}, {1, 2}, {2, 2}, {3, 2}}));
        QVERIFY(!m_view->selection());
        QVERIFY(m_recorder.middle.isEmpty());
    }

    void upwardDragWorksTheSame()
    {
        open(QStringLiteral("aaaaaaaaaa\nbbbbbbbbbb\ncccccccccc"));
        drag(Qt::MiddleButton, at(2, 4), at(0, 4));
        QCOMPARE(sorted(m_view->cursorPositions()), (QList<Cursor>{{0, 4}, {1, 4}, {2, 4}}));
    }

    void shortLineGetsCaretAtItsEnd()
    {
        open(QStringLiteral("aaaaaaaaaa\nbb\ncccccccccc"));
        drag(Qt::MiddleButton, at(0, 6), at(2, 6));
        QCOMPARE(sorted(m_view->cursorPositions()), (QList<Cursor>{{0, 6}, {1, 2}, {2, 6}}));
    }

    void sidewaysDragSelectsTheColumnOnEveryLine()
    {
        open(QStringLiteral("aaaaaaaaaa\nbbbbbbbbbb\ncccccccccc"));
        drag(Qt::MiddleButton, at(0, 2), at(2, 5));
        QCOMPARE(sorted(m_view->selectionRanges()), (QList<Range>{{0, 2, 0, 5}, {1, 2, 1, 5}, {2, 2, 2, 5}}));
        QCOMPARE(sorted(m_view->cursorPositions()), (QList<Cursor>{{0, 5}, {1, 5}, {2, 5}}));
    }

    // KTextEditor cannot mix selections with bare carets: a line that does not reach the column is left out.
    void shortLineInsideColumnSelectionIsLeftOut()
    {
        open(QStringLiteral("aaaaaaaaaa\nbb\ncccccccccc"));
        drag(Qt::MiddleButton, at(0, 4), at(2, 7));
        QCOMPARE(sorted(m_view->selectionRanges()), (QList<Range>{{0, 4, 0, 7}, {2, 4, 2, 7}}));
    }

    void typingGoesToEveryCaret()
    {
        open(QStringLiteral("aa\nbb\ncc"));
        drag(Qt::MiddleButton, at(0, 1), at(2, 1));
        QTest::keyClicks(m_inner, QStringLiteral("X"));
        QCOMPARE(m_doc->text(), QStringLiteral("aXa\nbXb\ncXc"));
    }

    void clickWithoutDragStillReachesTheEditor()
    {
        open(QStringLiteral("aaaaaaaaaa\nbbbbbbbbbb"));
        QTest::mouseClick(m_inner, Qt::MiddleButton, {}, at(1, 3));
        QCOMPARE(m_recorder.middle, (QList<QEvent::Type>{QEvent::MouseButtonPress, QEvent::MouseButtonRelease}));
        QCOMPARE(m_view->cursorPositions().size(), 1);
    }

    void leftDragIsUntouched()
    {
        open(QStringLiteral("aaaaaaaaaa\nbbbbbbbbbb\ncccccccccc\ndddddddddd"));
        drag(Qt::LeftButton, at(0, 2), at(3, 6));
        QCOMPARE(m_view->selectionRange(), Range(0, 2, 3, 6));
        QCOMPARE(m_view->cursorPositions().size(), 1);
    }
};

QTEST_MAIN(MiddleDragTest)
#include "middledragtest.moc"
