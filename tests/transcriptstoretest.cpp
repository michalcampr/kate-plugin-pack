#include "transcriptstore.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

namespace
{
QStringList ids(const QList<Session> &sessions)
{
    QStringList out;
    for (const Session &s : sessions) {
        out << s.id;
    }
    return out;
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

class TranscriptStoreTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_tmp;

    QString path(const QString &name) const
    {
        return m_tmp.filePath(name + QStringLiteral(".jsonl"));
    }

    void append(const QString &name, const QByteArray &data) const
    {
        QFile f(path(name));
        QVERIFY(f.open(QIODevice::Append));
        f.write(data);
    }

    void session(const QString &name, qint64 mtimeSecs, const char *prompt) const
    {
        QFile f(path(name));
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        // moc cannot parse a raw string with unbalanced braces: the class would be skipped
        f.write(prompt ? QByteArray("{\"type\":\"user\",\"message\":{\"content\":\"") + prompt + "\"}}\n"
                       : QByteArray(R"({"type":"custom-title","customTitle":"t"})" "\n"));
        f.close();
        QVERIFY(f.open(QIODevice::Append));
        QVERIFY(f.setFileTime(QDateTime::fromSecsSinceEpoch(mtimeSecs), QFileDevice::FileModificationTime));
    }

private Q_SLOTS:
    void init()
    {
        for (const QString &f : QDir(m_tmp.path()).entryList(QDir::Files)) {
            QFile::remove(m_tmp.filePath(f));
        }
    }

    void limitCountsOnlySessionsWithPrompts()
    {
        session(QStringLiteral("new-empty"), 3000, nullptr);
        session(QStringLiteral("mid"), 2000, "b");
        session(QStringLiteral("old"), 1000, "a");
        const auto result = TranscriptStore(m_tmp.path(), 2).refresh();
        QVERIFY(result);
        QCOMPARE(ids(*result), (QStringList{QStringLiteral("mid"), QStringLiteral("old")}));
    }

    void unchangedFilesReturnNulloptAppendedLineIsRead()
    {
        session(QStringLiteral("s"), 1000, "a");
        TranscriptStore store(m_tmp.path());
        QVERIFY(store.refresh());
        QVERIFY(!store.refresh());
        append(QStringLiteral("s"), R"({"type":"user","message":{"content":"b"}})" "\n");
        const auto result = store.refresh();
        QVERIFY(result);
        QCOMPARE(result->size(), 1);
        QCOMPARE(prompts(result->first()), (QStringList{QStringLiteral("a"), QStringLiteral("b")}));
    }

    void deletedTranscriptDisappears()
    {
        session(QStringLiteral("a"), 2000, "a");
        session(QStringLiteral("b"), 1000, "b");
        TranscriptStore store(m_tmp.path());
        QVERIFY(store.refresh());
        QVERIFY(QFile::remove(path(QStringLiteral("a"))));
        const auto result = store.refresh();
        QVERIFY(result);
        QCOMPARE(ids(*result), QStringList{QStringLiteral("b")});
    }

    void lineWithNonObjectMessageNeitherStopsReadingNorDuplicatesTurns()
    {
        session(QStringLiteral("s"), 1000, "a");
        append(QStringLiteral("s"), R"({"type":"user","message":null})" "\n" R"({"type":"attachment","attachment":"queued_command"})" "\n");
        TranscriptStore store(m_tmp.path());
        auto result = store.refresh();
        QVERIFY(result);
        QCOMPARE(prompts(result->first()), QStringList{QStringLiteral("a")});
        append(QStringLiteral("s"), R"({"type":"user","message":{"content":"b"}})" "\n");
        result = store.refresh();
        QVERIFY(result);
        QCOMPARE(prompts(result->first()), (QStringList{QStringLiteral("a"), QStringLiteral("b")}));
    }

    // Czech diacritics on purpose: the split must not break multi-byte UTF-8 characters.
    void unfinishedLastLineWaitsForItsNewline()
    {
        session(QStringLiteral("s"), 1000, "a");
        append(QStringLiteral("s"), QStringLiteral("{\"type\":\"user\",\"message\":{\"content\":\"příliš").toUtf8());
        TranscriptStore store(m_tmp.path());
        auto result = store.refresh();
        QVERIFY(result);
        QCOMPARE(prompts(result->first()), QStringList{QStringLiteral("a")});
        append(QStringLiteral("s"), QStringLiteral(" žluťoučký\"}}\n").toUtf8());
        result = store.refresh();
        QVERIFY(result);
        QCOMPARE(prompts(result->first()), (QStringList{QStringLiteral("a"), QStringLiteral("příliš žluťoučký")}));
    }

    void rewrittenShorterFileIsReadFromStart()
    {
        session(QStringLiteral("s"), 1000, "first");
        append(QStringLiteral("s"), R"({"type":"user","message":{"content":"second"}})" "\n");
        TranscriptStore store(m_tmp.path());
        QVERIFY(store.refresh());
        session(QStringLiteral("s"), 2000, "x");
        const auto result = store.refresh();
        QVERIFY(result);
        QCOMPARE(prompts(result->first()), QStringList{QStringLiteral("x")});
    }

    void projectDirUsesSlugAndClaudeConfigDir()
    {
        qputenv("CLAUDE_CONFIG_DIR", "/cfg");
        QCOMPARE(TranscriptStore::projectDir(QStringLiteral("/home/u/Work/my_app.wt-1")),
                 QStringLiteral("/cfg/projects/-home-u-Work-my-app-wt-1"));
        qunsetenv("CLAUDE_CONFIG_DIR");
        QCOMPARE(TranscriptStore::projectDir(QStringLiteral("/srv/x")), QDir::homePath() + QStringLiteral("/.claude/projects/-srv-x"));
    }
};

QTEST_GUILESS_MAIN(TranscriptStoreTest)
#include "transcriptstoretest.moc"
