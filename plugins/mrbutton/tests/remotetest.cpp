#include "remote.h"

#include <QTest>

class RemoteTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void parsesForms_data()
    {
        QTest::addColumn<QString>("url");
        QTest::addColumn<QString>("host");
        QTest::addColumn<QString>("path");
        QTest::newRow("scp") << "git@gitlab.example.com:group/project.git" << "gitlab.example.com" << "group/project";
        QTest::newRow("ssh port") << "ssh://git@gitlab.example.com:2222/group/project.git" << "gitlab.example.com" << "group/project";
        QTest::newRow("git+ssh") << "git+ssh://git@gitlab.example.com/group/project.git" << "gitlab.example.com" << "group/project";
        QTest::newRow("upper case host") << "git@GitHub.com:o/r.git" << "github.com" << "o/r";
        QTest::newRow("https") << "https://github.com/michalcampr/kate-plugin-pack.git" << "github.com" << "michalcampr/kate-plugin-pack";
        QTest::newRow("https user subgroup") << "https://user@gitlab.com/group/sub/proj" << "gitlab.com" << "group/sub/proj";
        QTest::newRow("ssh alias") << "git@github.com-work:org/repo.git" << "github.com-work" << "org/repo";
    }

    void parsesForms()
    {
        QFETCH(QString, url);
        QFETCH(QString, host);
        QFETCH(QString, path);
        const auto remote = parseRemoteUrl(url);
        QVERIFY(remote);
        QCOMPARE(remote->host, host);
        QCOMPARE(remote->path, path);
    }

    void localPathsHaveNoHost_data()
    {
        QTest::addColumn<QString>("url");
        QTest::newRow("absolute") << "/srv/repo.git";
        QTest::newRow("file") << "file:///srv/repo.git";
        QTest::newRow("relative") << "../repo";
        QTest::newRow("colon after slash") << "./dir/a:b";
        QTest::newRow("empty") << "";
    }

    void localPathsHaveNoHost()
    {
        QFETCH(QString, url);
        QVERIFY(!parseRemoteUrl(url));
    }

    void provider()
    {
        QCOMPARE(providerFor(QStringLiteral("github.com")), Provider::GitHub);
        QCOMPARE(providerFor(QStringLiteral("github.com-work")), Provider::GitHub);
        QCOMPARE(providerFor(QStringLiteral("ssh.github.com")), Provider::GitHub);
        QCOMPARE(providerFor(QStringLiteral("gitlab.example.com")), Provider::GitLab);
        QCOMPARE(providerFor(QStringLiteral("gitlab.com")), Provider::GitLab);
    }

    void owner()
    {
        QCOMPARE(ownerOf(Remote{QStringLiteral("github.com"), QStringLiteral("org/repo")}), QStringLiteral("org"));
    }
};

QTEST_GUILESS_MAIN(RemoteTest)
#include "remotetest.moc"
