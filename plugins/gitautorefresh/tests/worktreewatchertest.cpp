#include "worktreewatcher.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace
{
void git(const QString &dir, const QStringList &args)
{
    QProcess p;
    p.setWorkingDirectory(dir);
    p.start(QStringLiteral("git"), args);
    QVERIFY(p.waitForFinished());
    QCOMPARE(p.exitCode(), 0);
}

void write(const QString &path, const QByteArray &content)
{
    QDir().mkpath(QFileInfo(path).path());
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(content);
}
}

class WorktreeWatcherTest : public QObject
{
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> m_repo;
    QString path(const QString &rel) const
    {
        return m_repo->filePath(rel);
    }

private Q_SLOTS:
    void init()
    {
        m_repo = std::make_unique<QTemporaryDir>();
        QVERIFY(m_repo->isValid());
        git(m_repo->path(), {QStringLiteral("init"), QStringLiteral("-q")});
        write(path(QStringLiteral(".gitignore")), "vendor/\n");
        write(path(QStringLiteral("src/a.txt")), "a\n");
        write(path(QStringLiteral("vendor/lib/x.txt")), "x\n");
    }

    void editingTrackedFileIsReported()
    {
        WorktreeWatcher w;
        w.setDelay(50);
        w.setRoot(m_repo->path());
        QSignalSpy spy(&w, &WorktreeWatcher::changed);

        write(path(QStringLiteral("src/a.txt")), "changed\n");

        QVERIFY(spy.wait(2000));
    }

    void ignoredDirectoryIsNotWatched()
    {
        WorktreeWatcher w;
        w.setDelay(50);
        w.setRoot(m_repo->path());
        QSignalSpy spy(&w, &WorktreeWatcher::changed);

        write(path(QStringLiteral("vendor/lib/x.txt")), "changed\n");

        QVERIFY(!spy.wait(300));
        QCOMPARE(w.watchedDirectories(), 2); // root and src
    }

    void fileInNewDirectoryIsReported()
    {
        WorktreeWatcher w;
        w.setDelay(50);
        w.setRoot(m_repo->path());
        QSignalSpy spy(&w, &WorktreeWatcher::changed);

        QDir().mkpath(path(QStringLiteral("new/deep")));
        QVERIFY(spy.wait(2000));
        spy.clear();
        QTRY_COMPARE_WITH_TIMEOUT(w.watchedDirectories(), 4, 2000);

        write(path(QStringLiteral("new/deep/b.txt")), "b\n");
        QVERIFY(spy.wait(2000));
    }

    void emptyNewDirectoryStaysWatchedAfterRescan()
    {
        WorktreeWatcher w;
        w.setDelay(50);
        w.setRoot(m_repo->path());
        QSignalSpy spy(&w, &WorktreeWatcher::changed);

        QDir().mkpath(path(QStringLiteral("empty")));
        QVERIFY(spy.wait(2000));
        QTest::qWait(1500); // past the rescan, which git ls-files would not list "empty" in
        spy.clear();

        write(path(QStringLiteral("empty/c.txt")), "c\n");
        QVERIFY(spy.wait(2000));
    }

    void burstOfChangesIsReportedOnce()
    {
        WorktreeWatcher w;
        w.setDelay(200);
        w.setRoot(m_repo->path());
        QSignalSpy spy(&w, &WorktreeWatcher::changed);

        for (int i = 0; i < 10; ++i) {
            write(path(QStringLiteral("src/a.txt")), QByteArray::number(i));
        }

        QVERIFY(spy.wait(2000));
        QVERIFY(!spy.wait(400));
        QCOMPARE(spy.count(), 1);
    }

    void directoryOutsideRepositoryWatchesNothing()
    {
        QTemporaryDir plain;
        WorktreeWatcher w;
        w.setRoot(plain.path());
        QCOMPARE(w.watchedDirectories(), 0);
    }

    void emptyRootStopsWatching()
    {
        WorktreeWatcher w;
        w.setDelay(50);
        w.setRoot(m_repo->path());
        QSignalSpy spy(&w, &WorktreeWatcher::changed);

        w.setRoot(QString());
        write(path(QStringLiteral("src/a.txt")), "changed\n");

        QVERIFY(!spy.wait(300));
        QCOMPARE(w.watchedDirectories(), 0);
    }
};

QTEST_GUILESS_MAIN(WorktreeWatcherTest)

#include "worktreewatchertest.moc"
