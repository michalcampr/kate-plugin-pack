#include "mrpick.h"

#include <QTest>

namespace
{
QByteArray gitlab(int iid, const char *state, const char *updated, int source = 200, int target = 200)
{
    return QStringLiteral("{\"iid\":%1,\"state\":\"%2\",\"title\":\"MR %1\",\"web_url\":\"https://gitlab.example.com/g/p/-/merge_requests/%1\","
                          "\"updated_at\":\"%3\",\"source_project_id\":%4,\"target_project_id\":%5}")
        .arg(iid)
        .arg(QLatin1String(state), QLatin1String(updated))
        .arg(source)
        .arg(target)
        .toUtf8();
}

QByteArray github(int number, const char *state, const char *updated, const char *owner = "michalcampr")
{
    return QStringLiteral("{\"number\":%1,\"state\":\"%2\",\"title\":\"PR %1\",\"url\":\"https://github.com/o/r/pull/%1\","
                          "\"updatedAt\":\"%3\",\"headRepositoryOwner\":{\"login\":\"%4\"}}")
        .arg(number)
        .arg(QLatin1String(state), QLatin1String(updated), QLatin1String(owner))
        .toUtf8();
}

QByteArray list(std::initializer_list<QByteArray> items)
{
    QByteArray out = "[";
    for (const QByteArray &item : items) {
        if (out.size() > 1) {
            out += ',';
        }
        out += item;
    }
    return out + ']';
}
}

class MrPickTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void gitlabOpenWinsOverNewerMerged()
    {
        const auto mr = pickGitLab(list({gitlab(5, "merged", "2026-12-03T10:00:00Z"), gitlab(7, "opened", "2026-12-01T00:00:00Z")}), false);
        QVERIFY(mr);
        QCOMPARE(mr->number, 7);
        QCOMPARE(mr->state, MergeRequest::State::Open);
        QCOMPARE(mr->title, QStringLiteral("MR 7"));
        QCOMPARE(mr->url, QUrl(QStringLiteral("https://gitlab.example.com/g/p/-/merge_requests/7")));
        QCOMPARE(mr->provider, Provider::GitLab);
    }

    void gitlabNewestFinished()
    {
        const auto mr = pickGitLab(list({gitlab(6, "closed", "2026-12-02T10:00:00.123Z"), gitlab(5, "merged", "2026-12-01T10:00:00Z")}), false);
        QVERIFY(mr);
        QCOMPARE(mr->number, 6);
        QCOMPARE(mr->state, MergeRequest::State::Closed);
    }

    void gitlabNewestOpenAmongSeveral()
    {
        const auto mr = pickGitLab(list({gitlab(8, "opened", "2026-12-02T00:00:00Z"), gitlab(7, "opened", "2026-12-01T00:00:00Z")}), false);
        QVERIFY(mr);
        QCOMPARE(mr->number, 8);
    }

    void githubNewestOpenAmongSeveral()
    {
        const auto mr = pickGitHub(list({github(9, "OPEN", "2026-12-02T00:00:00Z"), github(4, "OPEN", "2026-12-01T00:00:00Z")}), QString());
        QVERIFY(mr);
        QCOMPARE(mr->number, 9);
    }

    void gitlabLockedIsOpen()
    {
        const auto mr = pickGitLab(list({gitlab(5, "merged", "2026-12-03T10:00:00Z"), gitlab(8, "locked", "2026-12-01T00:00:00Z")}), false);
        QVERIFY(mr);
        QCOMPARE(mr->number, 8);
        QCOMPARE(mr->state, MergeRequest::State::Open);
    }

    void gitlabForeignFiltered()
    {
        const QByteArray json = list({gitlab(9, "opened", "2026-12-01T00:00:00Z", 9, 200)});
        QVERIFY(!pickGitLab(json, true));
        QVERIFY(pickGitLab(json, false));
    }

    void githubOpen()
    {
        const auto mr = pickGitHub(list({github(3, "MERGED", "2026-12-03T10:00:00Z"), github(4, "OPEN", "2026-12-01T00:00:00Z")}), QStringLiteral("michalcampr"));
        QVERIFY(mr);
        QCOMPARE(mr->number, 4);
        QCOMPARE(mr->state, MergeRequest::State::Open);
        QCOMPARE(mr->provider, Provider::GitHub);
        QCOMPARE(mr->url, QUrl(QStringLiteral("https://github.com/o/r/pull/4")));
    }

    void githubForeignOwnerFiltered()
    {
        const QByteArray json = list({github(4, "OPEN", "2026-12-01T00:00:00Z", "someone")});
        QVERIFY(!pickGitHub(json, QStringLiteral("michalcampr")));
        QVERIFY(pickGitHub(json, QString()));
    }

    void githubOwnerCaseInsensitive()
    {
        QVERIFY(pickGitHub(list({github(4, "OPEN", "2026-12-01T00:00:00Z", "MichalCampr")}), QStringLiteral("michalcampr")));
    }

    void githubWithoutOwnerCounts()
    {
        const QByteArray json = "[{\"number\":4,\"state\":\"OPEN\",\"title\":\"t\",\"url\":\"https://github.com/o/r/pull/4\","
                                "\"updatedAt\":\"2026-12-01T00:00:00Z\",\"headRepositoryOwner\":null}]";
        QVERIFY(pickGitHub(json, QStringLiteral("michalcampr")));
    }

    void emptyAndGarbage_data()
    {
        QTest::addColumn<QByteArray>("json");
        QTest::newRow("empty list") << QByteArray("[]");
        QTest::newRow("object") << QByteArray("{}");
        QTest::newRow("garbage") << QByteArray("not json");
        QTest::newRow("nothing") << QByteArray();
        QTest::newRow("no number") << QByteArray("[{\"state\":\"opened\",\"web_url\":\"https://x/1\"}]");
        QTest::newRow("no url") << QByteArray("[{\"iid\":1,\"number\":1,\"state\":\"opened\"}]");
    }

    void emptyAndGarbage()
    {
        QFETCH(QByteArray, json);
        QVERIFY(!pickGitLab(json, false));
        QVERIFY(!pickGitHub(json, QString()));
    }
};

QTEST_GUILESS_MAIN(MrPickTest)
#include "mrpicktest.moc"
