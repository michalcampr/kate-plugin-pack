#include "mrresolver.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using namespace std::chrono_literals;

namespace
{
const char *FakeCli =
    "#!/bin/sh\n"
    "ctl=%1\n"
    "printf '%s\\n' \"$@\" > \"$ctl/args.txt\"\n"
    "[ -f \"$ctl/sleep.txt\" ] && sleep \"$(cat \"$ctl/sleep.txt\")\"\n"
    "[ -f \"$ctl/readstdin.txt\" ] && cat > /dev/null\n"
    "[ -f \"$ctl/out.json\" ] && cat \"$ctl/out.json\"\n"
    "exit \"$(cat \"$ctl/exit.txt\" 2>/dev/null || echo 0)\"\n";

const char *OpenMr12 =
    "[{\"iid\":12,\"state\":\"opened\",\"title\":\"Twelve\",\"web_url\":\"https://gitlab.example.com/g/p/-/merge_requests/12\","
    "\"updated_at\":\"2026-12-01T00:00:00Z\",\"source_project_id\":1,\"target_project_id\":1}]";
const char *ForeignMr13 =
    "[{\"iid\":13,\"state\":\"opened\",\"title\":\"Fork\",\"web_url\":\"https://gitlab.example.com/g/p/-/merge_requests/13\","
    "\"updated_at\":\"2026-12-01T00:00:00Z\",\"source_project_id\":9,\"target_project_id\":1}]";
const char *ForeignPr5 =
    "[{\"number\":5,\"state\":\"OPEN\",\"title\":\"Fork\",\"url\":\"https://github.com/o/r/pull/5\","
    "\"updatedAt\":\"2026-12-01T00:00:00Z\",\"headRepositoryOwner\":{\"login\":\"someone\"}}]";
const char *MyForkPr6 =
    "[{\"number\":6,\"state\":\"OPEN\",\"title\":\"Mine\",\"url\":\"https://github.com/up/r/pull/6\","
    "\"updatedAt\":\"2026-12-01T00:00:00Z\",\"headRepositoryOwner\":{\"login\":\"me\"}}]";
const char *OpenPr4 =
    "[{\"number\":4,\"state\":\"OPEN\",\"title\":\"Four\",\"url\":\"https://github.com/o/r/pull/4\","
    "\"updatedAt\":\"2026-12-01T00:00:00Z\",\"headRepositoryOwner\":{\"login\":\"o\"}}]";
}

class MrResolverTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_tmp;
    QString m_repo;
    QString m_bin;
    QString m_ctl;
    ResolverOptions m_opt;

    void git(const QStringList &args, const QString &dir = {})
    {
        QProcess p;
        p.setProcessEnvironment(m_opt.env);
        p.setWorkingDirectory(dir.isEmpty() ? m_repo : dir);
        p.start(QStringLiteral("git"), args);
        QVERIFY2(p.waitForFinished(10000) && p.exitCode() == 0, qPrintable(args.join(u' ') + u'\n' + QString::fromUtf8(p.readAllStandardError())));
    }

    void write(const QString &path, const QByteArray &content)
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(content);
    }

    void installCli(const char *name)
    {
        const QString path = m_bin + u'/' + QLatin1String(name);
        write(path, QString::fromLatin1(FakeCli).arg(m_ctl).toUtf8());
        QFile::setPermissions(path, QFile::permissions(path) | QFile::ExeOwner);
    }

    void setOrigin(const QString &url)
    {
        addRemote(QStringLiteral("origin"), url);
    }

    void addRemote(const QString &name, const QString &url)
    {
        git({QStringLiteral("remote"), QStringLiteral("add"), name, url});
    }

    void setDefaultBranch(const QString &branch)
    {
        git({QStringLiteral("symbolic-ref"), QStringLiteral("refs/remotes/origin/HEAD"), QStringLiteral("refs/remotes/origin/") + branch});
    }

    void setUpstream(const QString &branch, const QString &remote, const QString &remoteBranch)
    {
        git({QStringLiteral("config"), QStringLiteral("branch.%1.remote").arg(branch), remote});
        git({QStringLiteral("config"), QStringLiteral("branch.%1.merge").arg(branch), QStringLiteral("refs/heads/") + remoteBranch});
    }

    QStringList cliArgs()
    {
        QFile f(m_ctl + QStringLiteral("/args.txt"));
        if (!f.open(QIODevice::ReadOnly)) {
            return {};
        }
        return QString::fromUtf8(f.readAll()).split(u'\n', Qt::SkipEmptyParts);
    }

    bool cliCalled()
    {
        return QFile::exists(m_ctl + QStringLiteral("/args.txt"));
    }

private Q_SLOTS:
    void init()
    {
        QVERIFY(m_tmp.isValid());
        const QString base = m_tmp.path() + u'/' + QString::fromLatin1(QTest::currentTestFunction()) + u'-' + QString::fromLatin1(QTest::currentDataTag());
        m_repo = base + QStringLiteral("/repo");
        m_bin = base + QStringLiteral("/bin");
        m_ctl = base + QStringLiteral("/ctl");
        const QString tools = base + QStringLiteral("/tools");
        const QString home = base + QStringLiteral("/home");
        QVERIFY(QDir().mkpath(m_repo) && QDir().mkpath(m_bin) && QDir().mkpath(m_ctl) && QDir().mkpath(tools) && QDir().mkpath(home));
        // Only these on PATH: the developer's real gh/glab must never answer a test.
        for (const char *tool : {"git", "cat", "sleep"}) {
            const QString found = QStandardPaths::findExecutable(QLatin1String(tool));
            QVERIFY2(!found.isEmpty(), tool);
            QVERIFY(QFile::link(found, tools + u'/' + QLatin1String(tool)));
        }

        m_opt = ResolverOptions{};
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("PATH"), m_bin + u':' + tools);
        env.insert(QStringLiteral("HOME"), home);
        env.insert(QStringLiteral("XDG_CONFIG_HOME"), home + QStringLiteral("/.config"));
        env.insert(QStringLiteral("GIT_CONFIG_GLOBAL"), QStringLiteral("/dev/null"));
        env.insert(QStringLiteral("GIT_CONFIG_NOSYSTEM"), QStringLiteral("1"));
        for (const char *k : {"GIT_AUTHOR_NAME", "GIT_COMMITTER_NAME"}) {
            env.insert(QLatin1String(k), QStringLiteral("Test"));
        }
        for (const char *k : {"GIT_AUTHOR_EMAIL", "GIT_COMMITTER_EMAIL"}) {
            env.insert(QLatin1String(k), QStringLiteral("test@example.com"));
        }
        m_opt.env = env;

        git({QStringLiteral("init"), QStringLiteral("-q"), QStringLiteral("-b"), QStringLiteral("feature/x")});
        git({QStringLiteral("commit"), QStringLiteral("-q"), QStringLiteral("--allow-empty"), QStringLiteral("-m"), QStringLiteral("init")});
        installCli("glab");
        installCli("gh");
    }

    void gitlabOpen()
    {
        setOrigin(QStringLiteral("git@gitlab.example.com:g/p.git"));
        write(m_ctl + QStringLiteral("/out.json"), OpenMr12);
        const auto mr = resolve(m_repo, m_opt).mr;
        QVERIFY(mr);
        QCOMPARE(mr->number, 12);
        QCOMPARE(mr->provider, Provider::GitLab);
        QCOMPARE(cliArgs(),
                 QStringList({QStringLiteral("mr"), QStringLiteral("list"), QStringLiteral("--all"), QStringLiteral("--source-branch"),
                              QStringLiteral("feature/x"), QStringLiteral("-F"), QStringLiteral("json")}));
    }

    void githubUsesGh()
    {
        setOrigin(QStringLiteral("https://github.com/o/r.git"));
        QFile::remove(m_bin + QStringLiteral("/glab"));
        write(m_ctl + QStringLiteral("/out.json"), OpenPr4);
        const auto mr = resolve(m_repo, m_opt).mr;
        QVERIFY(mr);
        QCOMPARE(mr->number, 4);
        QCOMPARE(mr->provider, Provider::GitHub);
        QCOMPARE(cliArgs(),
                 QStringList({QStringLiteral("pr"), QStringLiteral("list"), QStringLiteral("--state"), QStringLiteral("all"), QStringLiteral("--head"),
                              QStringLiteral("feature/x"), QStringLiteral("--json"),
                              QStringLiteral("number,state,title,url,updatedAt,headRepositoryOwner")}));
    }

    void githubForeignOwnerFiltered()
    {
        setOrigin(QStringLiteral("https://github.com/o/r.git"));
        write(m_ctl + QStringLiteral("/out.json"), ForeignPr5);
        QVERIFY(!resolve(m_repo, m_opt).mr);
        QVERIFY(cliCalled());
    }

    void resolutionCarriesRepoState()
    {
        setOrigin(QStringLiteral("git@gitlab.example.com:g/p.git"));
        write(m_ctl + QStringLiteral("/out.json"), OpenMr12);
        const Resolution r = resolve(m_repo, m_opt);
        QVERIFY(r.mr);
        QCOMPARE(r.repo.branch, QStringLiteral("feature/x"));
        QVERIFY2(r.repo.gitDir.endsWith(QStringLiteral("/repo/.git")), qPrintable(r.repo.gitDir));
    }

    void branchWithSlashes()
    {
        setOrigin(QStringLiteral("git@gitlab.example.com:g/p.git"));
        git({QStringLiteral("checkout"), QStringLiteral("-q"), QStringLiteral("-b"), QStringLiteral("feature/1234-oprava-přihlášení")});
        write(m_ctl + QStringLiteral("/out.json"), OpenMr12);
        QVERIFY(resolve(m_repo, m_opt).mr);
        QCOMPARE(cliArgs().value(4), QStringLiteral("feature/1234-oprava-přihlášení"));
    }

    void upstreamBranchName()
    {
        setOrigin(QStringLiteral("git@gitlab.example.com:g/p.git"));
        git({QStringLiteral("checkout"), QStringLiteral("-q"), QStringLiteral("-b"), QStringLiteral("x")});
        git({QStringLiteral("config"), QStringLiteral("branch.x.remote"), QStringLiteral("origin")});
        git({QStringLiteral("config"), QStringLiteral("branch.x.merge"), QStringLiteral("refs/heads/feature/remote-name")});
        write(m_ctl + QStringLiteral("/out.json"), OpenMr12);
        QVERIFY(resolve(m_repo, m_opt).mr);
        QCOMPARE(cliArgs().value(4), QStringLiteral("feature/remote-name"));
    }

    void upstreamOnDefaultBranchIgnored()
    {
        setOrigin(QStringLiteral("git@gitlab.example.com:g/p.git"));
        setDefaultBranch(QStringLiteral("main"));
        setUpstream(QStringLiteral("feature/x"), QStringLiteral("origin"), QStringLiteral("main"));
        write(m_ctl + QStringLiteral("/out.json"), OpenMr12);
        QVERIFY(resolve(m_repo, m_opt).mr);
        QCOMPARE(cliArgs().value(4), QStringLiteral("feature/x"));
    }

    void localUpstreamIgnored()
    {
        setOrigin(QStringLiteral("git@gitlab.example.com:g/p.git"));
        setUpstream(QStringLiteral("feature/x"), QStringLiteral("."), QStringLiteral("develop"));
        write(m_ctl + QStringLiteral("/out.json"), OpenMr12);
        QVERIFY(resolve(m_repo, m_opt).mr);
        QCOMPARE(cliArgs().value(4), QStringLiteral("feature/x"));
    }

    void mainHiddenWithoutOriginHead_data()
    {
        QTest::addColumn<QString>("branch");
        QTest::newRow("main") << QStringLiteral("main");
        QTest::newRow("master") << QStringLiteral("master");
    }

    void mainHiddenWithoutOriginHead()
    {
        QFETCH(QString, branch);
        setOrigin(QStringLiteral("git@gitlab.example.com:g/p.git"));
        git({QStringLiteral("checkout"), QStringLiteral("-q"), QStringLiteral("-b"), branch});
        write(m_ctl + QStringLiteral("/out.json"), OpenMr12);
        QVERIFY(!resolve(m_repo, m_opt).mr);
        QVERIFY(!cliCalled());
    }

    void branchNamedLikeTag()
    {
        setOrigin(QStringLiteral("git@gitlab.example.com:g/p.git"));
        git({QStringLiteral("tag"), QStringLiteral("release-1.2")});
        git({QStringLiteral("checkout"), QStringLiteral("-q"), QStringLiteral("-b"), QStringLiteral("release-1.2")});
        write(m_ctl + QStringLiteral("/out.json"), OpenMr12);
        const Resolution r = resolve(m_repo, m_opt);
        QCOMPARE(r.repo.branch, QStringLiteral("release-1.2"));
        QCOMPARE(cliArgs().value(4), QStringLiteral("release-1.2"));
    }

    void githubPushToForkRemote()
    {
        setOrigin(QStringLiteral("https://github.com/up/r.git"));
        addRemote(QStringLiteral("fork"), QStringLiteral("git@github.com:me/r.git"));
        setUpstream(QStringLiteral("feature/x"), QStringLiteral("fork"), QStringLiteral("feature/x"));
        write(m_ctl + QStringLiteral("/out.json"), MyForkPr6);
        const auto mr = resolve(m_repo, m_opt).mr;
        QVERIFY(mr);
        QCOMPARE(mr->number, 6);
    }

    void gitlabPushToForkRemote()
    {
        setOrigin(QStringLiteral("git@gitlab.example.com:up/p.git"));
        addRemote(QStringLiteral("fork"), QStringLiteral("git@gitlab.example.com:me/p.git"));
        git({QStringLiteral("config"), QStringLiteral("branch.feature/x.pushRemote"), QStringLiteral("fork")});
        write(m_ctl + QStringLiteral("/out.json"), ForeignMr13);
        const auto mr = resolve(m_repo, m_opt).mr;
        QVERIFY(mr);
        QCOMPARE(mr->number, 13);
    }

    void defaultBranchHides()
    {
        setOrigin(QStringLiteral("git@gitlab.example.com:g/p.git"));
        git({QStringLiteral("symbolic-ref"), QStringLiteral("refs/remotes/origin/HEAD"), QStringLiteral("refs/remotes/origin/feature/x")});
        write(m_ctl + QStringLiteral("/out.json"), OpenMr12);
        QVERIFY(!resolve(m_repo, m_opt).mr);
        QVERIFY(!cliCalled());
    }

    void noOriginHides()
    {
        QVERIFY(!resolve(m_repo, m_opt).mr);
        QVERIFY(!cliCalled());
    }

    void localOriginHides()
    {
        setOrigin(QStringLiteral("/srv/repo.git"));
        QVERIFY(!resolve(m_repo, m_opt).mr);
        QVERIFY(!cliCalled());
    }

    void notARepoHides()
    {
        const QString plain = m_tmp.path() + QStringLiteral("/plain");
        QVERIFY(QDir().mkpath(plain));
        QVERIFY(!resolve(plain, m_opt).mr);
        QVERIFY(!cliCalled());
        QVERIFY(resolve(plain, m_opt).repo.branch.isEmpty());
    }

    void detachedHides()
    {
        setOrigin(QStringLiteral("git@gitlab.example.com:g/p.git"));
        setDefaultBranch(QStringLiteral("main"));
        git({QStringLiteral("checkout"), QStringLiteral("-q"), QStringLiteral("--detach")});
        QVERIFY(!resolve(m_repo, m_opt).mr);
        QVERIFY(!cliCalled());
    }

    void missingCliHides()
    {
        setOrigin(QStringLiteral("git@gitlab.example.com:g/p.git"));
        QFile::remove(m_bin + QStringLiteral("/glab"));
        QVERIFY(!resolve(m_repo, m_opt).mr);
        QVERIFY(!cliCalled()); // gh is there; a GitLab origin must not fall back to it
    }

    void nonZeroExitHides()
    {
        setOrigin(QStringLiteral("git@gitlab.example.com:g/p.git"));
        write(m_ctl + QStringLiteral("/out.json"), OpenMr12);
        write(m_ctl + QStringLiteral("/exit.txt"), "1");
        QVERIFY(!resolve(m_repo, m_opt).mr);
        QVERIFY(cliCalled());
    }

    void garbageHides()
    {
        setOrigin(QStringLiteral("git@gitlab.example.com:g/p.git"));
        write(m_ctl + QStringLiteral("/out.json"), "<html>");
        QVERIFY(!resolve(m_repo, m_opt).mr);
        QVERIFY(cliCalled());
    }

    void timeoutHides()
    {
        setOrigin(QStringLiteral("git@gitlab.example.com:g/p.git"));
        write(m_ctl + QStringLiteral("/out.json"), OpenMr12);
        write(m_ctl + QStringLiteral("/sleep.txt"), "5");
        m_opt.cliTimeout = 300ms;
        QElapsedTimer timer;
        timer.start();
        QVERIFY(!resolve(m_repo, m_opt).mr);
        QVERIFY(cliCalled());
        QVERIFY2(timer.elapsed() < 2000, qPrintable(QString::number(timer.elapsed())));
    }

    void cliStdinClosed()
    {
        setOrigin(QStringLiteral("git@gitlab.example.com:g/p.git"));
        write(m_ctl + QStringLiteral("/out.json"), OpenMr12);
        write(m_ctl + QStringLiteral("/readstdin.txt"), "");
        m_opt.cliTimeout = 3000ms;
        QElapsedTimer timer;
        timer.start();
        QVERIFY(resolve(m_repo, m_opt).mr);
        QVERIFY2(timer.elapsed() < 2000, qPrintable(QString::number(timer.elapsed())));
    }

    void foreignFilterOnlyWithoutUpstream()
    {
        setOrigin(QStringLiteral("git@gitlab.example.com:g/p.git"));
        write(m_ctl + QStringLiteral("/out.json"), ForeignMr13);
        QVERIFY(!resolve(m_repo, m_opt).mr);
        git({QStringLiteral("remote"), QStringLiteral("add"), QStringLiteral("upstream"), QStringLiteral("git@gitlab.example.com:up/p.git")});
        const auto mr = resolve(m_repo, m_opt).mr;
        QVERIFY(mr);
        QCOMPARE(mr->number, 13);
    }

    void repoStateWorktree()
    {
        git({QStringLiteral("worktree"), QStringLiteral("add"), QStringLiteral("-q"), QStringLiteral("../wt"), QStringLiteral("-b"), QStringLiteral("other")});
        const RepoState state = resolve(m_repo + QStringLiteral("/../wt"), m_opt).repo;
        QVERIFY2(state.gitDir.endsWith(QStringLiteral("/.git/worktrees/wt")), qPrintable(state.gitDir));
        QCOMPARE(state.branch, QStringLiteral("other"));
    }
};

QTEST_GUILESS_MAIN(MrResolverTest)
#include "mrresolvertest.moc"
