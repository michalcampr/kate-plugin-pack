#include "sessionparser.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QTest>

namespace
{
QString q(const QString &s)
{
    const QByteArray json = QJsonDocument(QJsonArray{s}).toJson(QJsonDocument::Compact);
    return QString::fromUtf8(json.mid(1, json.size() - 2));
}

QString user(const QString &content, const QString &extra = {})
{
    return QStringLiteral(R"({"type":"user",%1"timestamp":"2026-10-13T11:00:00Z","message":{"role":"user","content":%2}})")
        .arg(extra, content);
}

QString assistantText(const QString &text, const QString &extra = {})
{
    return QStringLiteral(R"({"type":"assistant",%1"message":{"content":[{"type":"text","text":%2}]}})").arg(extra, q(text));
}

Session parse(const QStringList &lines)
{
    SessionParser parser(QStringLiteral("s1"));
    for (const QString &line : lines) {
        parser.feed(line);
    }
    return parser.snapshot();
}

QStringList prompts(const Session &s)
{
    QStringList out;
    for (const Turn &t : s.turns) {
        out << t.prompt;
    }
    return out;
}
}

class SessionParserTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void promptGetsLastTextOfFollowingAssistantMessages()
    {
        const Session s = parse({
            user(q(QStringLiteral("fix this"))),
            assistantText(QStringLiteral("Let me look.")),
            QStringLiteral(R"({"type":"assistant","message":{"content":[{"type":"tool_use","name":"Bash"}]}})"),
            user(QStringLiteral(R"([{"type":"tool_result","content":"ok"}])")),
            assistantText(QStringLiteral("Fixed, tests are green.\n\nDetails below.")),
        });
        QCOMPARE(s.turns.size(), 1);
        QCOMPARE(s.turns[0].prompt, QStringLiteral("fix this"));
        QCOMPARE(s.turns[0].answer, std::optional(QStringLiteral("Fixed, tests are green.")));
    }

    void slashCommandIsShownAsNameAndArgs()
    {
        const Session s = parse({user(q(QStringLiteral(
            "<command-message>inc</command-message>\n<command-name>/inc</command-name>\n<command-args>plan:TODO.md:12</command-args>")))});
        QCOMPARE(prompts(s), QStringList{QStringLiteral("/inc plan:TODO.md:12")});
    }

    void bashInputIsShownWithExclamationMark()
    {
        const Session s = parse({user(q(QStringLiteral("<bash-input>git status</bash-input>")))});
        QCOMPARE(prompts(s), QStringList{QStringLiteral("! git status")});
    }

    void noiseIsSkipped()
    {
        const Session s = parse({
            user(q(QStringLiteral("<local-command-caveat>caveat</local-command-caveat>")), QStringLiteral(R"("isMeta":true,)")),
            user(q(QStringLiteral("<command-name>/clear</command-name><command-message>clear</command-message><command-args></command-args>"))),
            user(q(QStringLiteral("<command-name>/exit</command-name><command-message>exit</command-message><command-args></command-args>"))),
            user(q(QStringLiteral("<task-notification><summary>done</summary></task-notification>"))),
            user(q(QStringLiteral("<local-command-stdout>out</local-command-stdout>"))),
            user(QStringLiteral(R"([{"type":"text","text":"[Request interrupted by user]"}])")),
            user(q(QStringLiteral("sidechain")), QStringLiteral(R"("isSidechain":true,)")),
            user(q(QStringLiteral("summary")), QStringLiteral(R"("isCompactSummary":true,)")),
        });
        QVERIFY(s.turns.isEmpty());
    }

    void sidechainAssistantTextDoesNotOverwriteTheAnswer()
    {
        const Session s = parse({
            user(q(QStringLiteral("ask"))),
            assistantText(QStringLiteral("Main answer")),
            assistantText(QStringLiteral("Subagent answer"), QStringLiteral(R"("isSidechain":true,)")),
        });
        QCOMPARE(s.turns.size(), 1);
        QCOMPARE(s.turns[0].answer, std::optional(QStringLiteral("Main answer")));
    }

    void lastCustomTitleWinsAndAnswerMarkdownPrefixIsStripped()
    {
        const Session s = parse({
            QStringLiteral(R"({"type":"custom-title","customTitle":"first"})"),
            user(q(QStringLiteral("a"))),
            assistantText(QStringLiteral("## Result\nnothing")),
            QStringLiteral(R"({"type":"custom-title","customTitle":"second"})"),
        });
        QCOMPARE(s.title, std::optional(QStringLiteral("second")));
        QCOMPARE(s.turns.size(), 1);
        QCOMPARE(s.turns[0].answer, std::optional(QStringLiteral("Result")));
    }

    void promptQueuedWhileClaudeWorksIsATurnQueuedTaskNotificationIsNot()
    {
        const Session s = parse({
            user(q(QStringLiteral("do A"))),
            assistantText(QStringLiteral("Doing A")),
            QStringLiteral(
                R"({"type":"attachment","timestamp":"2026-10-13T11:05:00Z","attachment":{"type":"queued_command","prompt":"then review-verify","origin":{"kind":"human"},"humanTurn":true}})"),
            QStringLiteral(
                R"({"type":"attachment","attachment":{"type":"queued_command","prompt":"<task-notification>x</task-notification>","origin":{"kind":"task-notification"}}})"),
            assistantText(QStringLiteral("Review-verify done")),
        });
        QCOMPARE(prompts(s), (QStringList{QStringLiteral("do A"), QStringLiteral("then review-verify")}));
        QCOMPARE(s.turns[0].answer, std::optional(QStringLiteral("Doing A")));
        QCOMPARE(s.turns[1].answer, std::optional(QStringLiteral("Review-verify done")));
        QCOMPARE(s.turns[1].time, QDateTime::fromString(QStringLiteral("2026-10-13T11:05:00Z"), Qt::ISODate));
    }

    void pastedContentPromptIsShownUnwrapped()
    {
        const Session s = parse({
            user(q(QStringLiteral("<pasted_content id=\"1938\">\n/plan-lite ticket 123\nspec\n</pasted_content id=\"1938\">"))),
            user(q(QStringLiteral("Analysis:\n<pasted_content id=\"830e\">\ntext\n</pasted_content id=\"830e\">"))),
        });
        QCOMPARE(prompts(s), (QStringList{QStringLiteral("/plan-lite ticket 123\nspec"), QStringLiteral("Analysis:\ntext")}));
    }

    void sdkSourcedPromptsAreSkipped()
    {
        const Session s = parse({user(q(QStringLiteral("Review this change for security vulnerabilities.")),
                                      QStringLiteral(R"("promptSource":"sdk","entrypoint":"sdk-py",)"))});
        QVERIFY(s.turns.isEmpty());
    }

    void syntheticAssistantMessageDoesNotOverwriteTheAnswerApiErrorDoes()
    {
        const Session s = parse({
            user(q(QStringLiteral("a"))),
            assistantText(QStringLiteral("Real answer")),
            QStringLiteral(R"({"type":"assistant","message":{"model":"<synthetic>","content":[{"type":"text","text":"No response requested."}]}})"),
        });
        QCOMPARE(s.turns[0].answer, std::optional(QStringLiteral("Real answer")));

        const Session e = parse({
            user(q(QStringLiteral("a"))),
            QStringLiteral(
                R"({"type":"assistant","isApiErrorMessage":true,"message":{"model":"<synthetic>","content":[{"type":"text","text":"Login expired"}]}})"),
        });
        QCOMPARE(e.turns[0].answer, std::optional(QStringLiteral("Login expired")));
    }

    void inlineMarkdownInAnswerPreviewIsStrippedCodeAndArithmeticStay_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("expected");
        QTest::newRow("bold") << QStringLiteral("**Verdict: MERGE.** Fixes for __MINOR__") << QStringLiteral("Verdict: MERGE. Fixes for MINOR");
        QTest::newRow("link and code") << QStringLiteral("See [the docs](https://x.y/z) for `gh auth`") << QStringLiteral("See the docs for `gh auth`");
        QTest::newRow("arithmetic") << QStringLiteral("2 * 3 = 6") << QStringLiteral("2 * 3 = 6");
    }

    void inlineMarkdownInAnswerPreviewIsStrippedCodeAndArithmeticStay()
    {
        QFETCH(QString, text);
        QFETCH(QString, expected);
        const Session s = parse({user(q(QStringLiteral("a"))), assistantText(text)});
        QCOMPARE(s.turns[0].answer, std::optional(expected));
    }

    void textBlocksOfArrayContentAreJoinedBrokenLinesAreIgnored()
    {
        const Session s = parse({
            QStringLiteral("{nevalidni json"),
            user(QStringLiteral(R"([{"type":"text","text":"image:"},{"type":"image"},{"type":"text","text":"what is it"}])")),
        });
        QCOMPARE(prompts(s), QStringList{QStringLiteral("image: what is it")});
        QCOMPARE(s.turns[0].answer, std::nullopt);
    }

    void nullMessageIsSkippedWithoutStoppingTheFile()
    {
        const Session s = parse({
            QStringLiteral(R"({"type":"user","message":null})"),
            user(q(QStringLiteral("after"))),
        });
        QCOMPARE(prompts(s), QStringList{QStringLiteral("after")});
    }
};

QTEST_GUILESS_MAIN(SessionParserTest)
#include "sessionparsertest.moc"
