#include "historytree.h"

#include <QScrollBar>
#include <QTest>

namespace
{
const QDate today(2026, 12, 2);

Turn turn(const QString &prompt, const char *answer, int minute)
{
    return Turn{QDateTime(today, QTime(14, minute)), prompt, answer ? std::optional(QString::fromUtf8(answer)) : std::nullopt};
}

Session session(const QString &id, QList<Turn> turns, const char *title = "t")
{
    return Session{id, title ? std::optional(QString::fromUtf8(title)) : std::nullopt, std::move(turns)};
}

QStringList childTexts(const QTreeWidgetItem *item)
{
    QStringList out;
    for (int i = 0; i < item->childCount(); ++i) {
        out << item->child(i)->text(0);
    }
    return out;
}
}

class HistoryTreeTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void refreshKeepsSelectionAndManuallyCollapsedTurnsExpandsNewTurns()
    {
        HistoryTree tree;
        tree.update({session(QStringLiteral("s"), {turn(QStringLiteral("p1"), "a1", 1), turn(QStringLiteral("p2"), "a2", 2)})});
        QTreeWidgetItem *s = tree.topLevelItem(0);
        QVERIFY(s->isExpanded());
        QVERIFY(s->child(0)->isExpanded());

        s->child(0)->setExpanded(false);
        tree.setCurrentItem(s->child(1));

        tree.update({session(QStringLiteral("s"),
                             {turn(QStringLiteral("p1"), "a1", 1), turn(QStringLiteral("p2"), "a2", 2), turn(QStringLiteral("p3"), "a3", 3)})});

        QCOMPARE(tree.topLevelItem(0), s);
        QCOMPARE(tree.selectedPrompt(), QStringLiteral("p2"));
        QVERIFY(!s->child(0)->isExpanded());
        QVERIFY(s->child(2)->isExpanded());
        QCOMPARE(childTexts(s->child(2)), QStringList{QStringLiteral("a3")});
    }

    void answerArrivingForShownPromptIsShown()
    {
        HistoryTree tree;
        tree.update({session(QStringLiteral("s"), {turn(QStringLiteral("p1"), nullptr, 1)})});
        tree.update({session(QStringLiteral("s"), {turn(QStringLiteral("p1"), "done", 1)})});
        QTreeWidgetItem *t = tree.topLevelItem(0)->child(0);
        QCOMPARE(childTexts(t), QStringList{QStringLiteral("done")});
        QVERIFY(t->isExpanded());
        tree.update({session(QStringLiteral("s"), {turn(QStringLiteral("p1"), "changed", 1)})});
        QCOMPARE(childTexts(t), QStringList{QStringLiteral("changed")});
    }

    void reexpandedSessionShowsAllItsTurnsWithAnswers()
    {
        HistoryTree tree;
        tree.update({session(QStringLiteral("s"), {turn(QStringLiteral("p1"), "a1", 1), turn(QStringLiteral("p2"), "a2", 2)})});
        QTreeWidgetItem *s = tree.topLevelItem(0);
        s->setExpanded(false);
        s->child(0)->setExpanded(false);
        s->setExpanded(true);
        QVERIFY(s->child(0)->isExpanded());
        QVERIFY(s->child(1)->isExpanded());
    }

    void defaultShowsOnlyMostRecentlyActiveSession()
    {
        HistoryTree tree;
        // Store order: most recently active first, even though "old" started earlier.
        tree.update({session(QStringLiteral("old"), {turn(QStringLiteral("o"), nullptr, 1)}),
                     session(QStringLiteral("new"), {turn(QStringLiteral("n"), nullptr, 5)})});
        QCOMPARE(tree.topLevelItemCount(), 1);
        QCOMPARE(tree.topLevelItem(0)->data(0, HistoryTree::ValueRole).toString(), QStringLiteral("old"));
        QVERIFY(tree.topLevelItem(0)->isExpanded());
    }

    void allSessionsAreOrderedByStartNewestFirstAndDroppedOnesDisappear()
    {
        HistoryTree tree;
        tree.setShowAll(true);
        tree.update({session(QStringLiteral("a"), {turn(QStringLiteral("a"), nullptr, 1)}),
                     session(QStringLiteral("b"), {turn(QStringLiteral("b"), nullptr, 5)})});
        QCOMPARE(tree.topLevelItemCount(), 2);
        QCOMPARE(tree.topLevelItem(0)->data(0, HistoryTree::ValueRole).toString(), QStringLiteral("b"));
        QVERIFY(tree.topLevelItem(0)->isExpanded());
        QVERIFY(!tree.topLevelItem(1)->isExpanded());

        tree.update({session(QStringLiteral("a"), {turn(QStringLiteral("a"), nullptr, 1)}),
                     session(QStringLiteral("c"), {turn(QStringLiteral("c"), nullptr, 9)})});
        QCOMPARE(tree.topLevelItemCount(), 2);
        QCOMPARE(tree.topLevelItem(0)->data(0, HistoryTree::ValueRole).toString(), QStringLiteral("c"));
        QVERIFY(tree.topLevelItem(0)->isExpanded());
        QCOMPARE(tree.topLevelItem(1)->data(0, HistoryTree::ValueRole).toString(), QStringLiteral("a"));
        QVERIFY(!tree.topLevelItem(1)->isExpanded());

        tree.setShowAll(false);
        QCOMPARE(tree.topLevelItemCount(), 1);
        QCOMPARE(tree.topLevelItem(0)->data(0, HistoryTree::ValueRole).toString(), QStringLiteral("a"));
    }

    void sessionRowHasTitleLastTimeCountAndLastSlashCommand()
    {
        const Session s = session(QStringLiteral("s"),
                                  {turn(QStringLiteral("/plan-lite fix it"), nullptr, 2), turn(QStringLiteral("/inc"), nullptr, 11),
                                   turn(QStringLiteral("why?"), nullptr, 20)},
                                  "Fix login");
        QCOMPARE(HistoryTree::sessionLabel(s, today), QStringLiteral("Fix login  14:20 · 3 · /inc"));
    }

    void sessionWithoutTitleOrSlashCommandsShowsFirstPromptLine()
    {
        const Session s = session(QStringLiteral("s"), {turn(QStringLiteral("first line\nsecond"), nullptr, 5)}, nullptr);
        QCOMPARE(HistoryTree::sessionLabel(s, today), QStringLiteral("first line  14:05 · 1"));
    }

    void timeIsShortTodayAndWithDateOtherwise()
    {
        QCOMPARE(HistoryTree::formatTime(QDateTime(today, QTime(9, 5)), today), QStringLiteral("09:05"));
        const QDateTime yesterday(today.addDays(-1), QTime(9, 5));
        QCOMPARE(HistoryTree::formatTime(yesterday, today), QLocale().toString(yesterday, QLocale::ShortFormat));
        QCOMPARE(HistoryTree::formatTime(QDateTime(), today), QString());
    }

    void promptRowShowsTimeAndFirstLineTooltipKeepsLinesAndEscapes()
    {
        HistoryTree tree;
        tree.setToday(today);
        tree.update({session(QStringLiteral("s"), {turn(QStringLiteral("look at <b>\nsecond"), nullptr, 7)})});
        QTreeWidgetItem *t = tree.topLevelItem(0)->child(0);
        QCOMPARE(t->text(0), QStringLiteral("14:07  look at <b>"));
        QCOMPARE(t->toolTip(0), QStringLiteral("<qt>look at &lt;b&gt;<br>second</qt>"));
    }

    void timesGainDateWhenTheDayChanges()
    {
        HistoryTree tree;
        tree.setToday(today);
        const Session s = session(QStringLiteral("s"), {turn(QStringLiteral("p"), nullptr, 7)});
        tree.update({s});
        const QDate tomorrow = today.addDays(1);
        tree.setToday(tomorrow);
        const QString time = HistoryTree::formatTime(QDateTime(today, QTime(14, 7)), tomorrow);
        QCOMPARE(tree.topLevelItem(0)->child(0)->text(0), time + QStringLiteral("  p"));
        QCOMPARE(tree.topLevelItem(0)->text(0), HistoryTree::sessionLabel(s, tomorrow));
    }

    void clearedTreeTakesNextSessionsAsInitialLoad()
    {
        HistoryTree tree;
        tree.setShowAll(true);
        tree.update({session(QStringLiteral("a"), {turn(QStringLiteral("a"), nullptr, 1)})});
        tree.clearSessions();
        QCOMPARE(tree.topLevelItemCount(), 0);
        tree.update({session(QStringLiteral("b"), {turn(QStringLiteral("b"), nullptr, 2)}),
                     session(QStringLiteral("c"), {turn(QStringLiteral("c"), nullptr, 3)})});
        QCOMPARE(tree.topLevelItemCount(), 2);
        QVERIFY(tree.topLevelItem(0)->isExpanded());
        QVERIFY(!tree.topLevelItem(1)->isExpanded());
    }

    void shorterSessionDropsRemovedTurnsAndAnswers()
    {
        HistoryTree tree;
        tree.update({session(QStringLiteral("s"), {turn(QStringLiteral("p1"), "a1", 1), turn(QStringLiteral("p2"), "a2", 2)})});
        tree.update({session(QStringLiteral("s"), {turn(QStringLiteral("p1"), nullptr, 1)})});
        QTreeWidgetItem *s = tree.topLevelItem(0);
        QCOMPARE(s->childCount(), 1);
        QCOMPARE(s->child(0)->childCount(), 0);
    }

    void commandRowsAreHighlightedUntilReplacedByPlainPrompt()
    {
        HistoryTree tree;
        tree.update({session(QStringLiteral("s"),
                             {turn(QStringLiteral("/inc"), nullptr, 1), turn(QStringLiteral("! ls"), nullptr, 2), turn(QStringLiteral("plain"), nullptr, 3)})});
        QTreeWidgetItem *s = tree.topLevelItem(0);
        const QBrush link = tree.palette().brush(QPalette::Link);
        QCOMPARE(s->child(0)->foreground(0), link);
        QCOMPARE(s->child(1)->foreground(0), link);
        QCOMPARE(s->child(2)->foreground(0), QBrush());

        tree.update({session(QStringLiteral("s"), {turn(QStringLiteral("plain"), nullptr, 1)})});
        QCOMPARE(s->child(0)->foreground(0), QBrush());
    }

    void copyingGivesWholePromptAndResumeCommand()
    {
        HistoryTree tree;
        tree.update({session(QStringLiteral("abc"), {turn(QStringLiteral("line1\nline2"), "answer", 1)})});
        QTreeWidgetItem *s = tree.topLevelItem(0);
        QCOMPARE(tree.selectedPrompt(), QString());
        QCOMPARE(tree.selectedResumeCommand(), QString());

        tree.setCurrentItem(s);
        QCOMPARE(tree.selectedPrompt(), QString());
        QCOMPARE(tree.selectedResumeCommand(), QStringLiteral("claude --resume abc"));

        tree.setCurrentItem(s->child(0));
        QCOMPARE(tree.selectedPrompt(), QStringLiteral("line1\nline2"));

        tree.setCurrentItem(s->child(0)->child(0));
        QCOMPARE(tree.selectedPrompt(), QStringLiteral("line1\nline2"));
        QCOMPARE(tree.selectedResumeCommand(), QStringLiteral("claude --resume abc"));
    }

    void newPromptScrollsIntoViewOnlyWhenViewWasAtBottom()
    {
        HistoryTree tree;
        tree.resize(300, 120);
        tree.show();
        QList<Turn> turns;
        for (int i = 0; i < 20; ++i) {
            turns << turn(QStringLiteral("p%1").arg(i), "a", i);
        }
        tree.update({session(QStringLiteral("s"), turns)});
        QScrollBar *bar = tree.verticalScrollBar();
        QVERIFY(bar->maximum() > 0);
        QCOMPARE(bar->value(), bar->maximum());

        turns << turn(QStringLiteral("p20"), "a", 20);
        tree.update({session(QStringLiteral("s"), turns)});
        QCOMPARE(bar->value(), bar->maximum());

        bar->setValue(0);
        turns << turn(QStringLiteral("p21"), "a", 21);
        tree.update({session(QStringLiteral("s"), turns)});
        QCOMPARE(bar->value(), 0);
    }
};

QTEST_MAIN(HistoryTreeTest)
#include "historytreetest.moc"
