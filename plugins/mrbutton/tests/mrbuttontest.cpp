#include "mrbutton.h"

#include <QApplication>
#include <QDesktopServices>
#include <QTest>
#include <QTextDocument>

class UrlRecorder : public QObject
{
    Q_OBJECT

public:
    QList<QUrl> urls;

public Q_SLOTS:
    void open(const QUrl &url)
    {
        urls.append(url);
    }
};

namespace
{
MergeRequest mr(MergeRequest::State state, Provider provider = Provider::GitLab)
{
    return MergeRequest{123, state, QStringLiteral("Fix login"), QUrl(QStringLiteral("https://gitlab.example.com/g/p/-/merge_requests/123")), provider};
}

QString shownToolTip(const QWidget &w)
{
    if (!Qt::mightBeRichText(w.toolTip())) {
        return w.toolTip();
    }
    QTextDocument doc;
    doc.setHtml(w.toolTip());
    return doc.toPlainText();
}

QColor textColor(const QWidget &w)
{
    return w.palette().color(QPalette::Active, QPalette::ButtonText);
}
}

class MrButtonTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void openGitLab()
    {
        QWidget parent;
        MrButton button(&parent);
        QVERIFY(button.isHidden());
        button.setMergeRequest(mr(MergeRequest::State::Open));
        QVERIFY(!button.isHidden());
        QCOMPARE(button.text(), QStringLiteral("!123"));
        QCOMPARE(shownToolTip(button), QStringLiteral("Fix login"));
        QCOMPARE(textColor(button), parent.palette().color(QPalette::Active, QPalette::ButtonText));
    }

    void openGitHub()
    {
        MrButton button;
        button.setMergeRequest(mr(MergeRequest::State::Open, Provider::GitHub));
        QCOMPARE(button.text(), QStringLiteral("#123"));
    }

    void mergedIsGrey()
    {
        QWidget parent;
        MrButton button(&parent);
        const QColor grey = parent.palette().color(QPalette::Disabled, QPalette::ButtonText);
        QVERIFY(grey != parent.palette().color(QPalette::Active, QPalette::ButtonText));

        button.setMergeRequest(mr(MergeRequest::State::Merged));
        QCOMPARE(textColor(button), grey);
        QCOMPARE(button.palette().color(QPalette::Active, QPalette::WindowText), grey);
        QCOMPARE(button.palette().color(QPalette::Inactive, QPalette::WindowText), grey);
        QVERIFY(button.isEnabled());
        QCOMPARE(shownToolTip(button), QStringLiteral("Fix login (merged)"));

        button.setMergeRequest(mr(MergeRequest::State::Closed));
        QCOMPARE(shownToolTip(button), QStringLiteral("Fix login (closed)"));

        button.setMergeRequest(mr(MergeRequest::State::Open));
        QCOMPARE(textColor(button), parent.palette().color(QPalette::Active, QPalette::ButtonText));
    }

    void titleIsPlainText()
    {
        MrButton button;
        MergeRequest m = mr(MergeRequest::State::Merged);
        m.title = QStringLiteral("Use <div> instead of <table> & <b>");
        button.setMergeRequest(m);
        QCOMPARE(shownToolTip(button), QStringLiteral("Use <div> instead of <table> & <b> (merged)"));
    }

    void nulloptHides()
    {
        MrButton button;
        button.setMergeRequest(mr(MergeRequest::State::Open));
        button.setMergeRequest(std::nullopt);
        QVERIFY(button.isHidden());
        QVERIFY(!button.mergeRequest());
    }

    void shownByContainerOnlyWithMr()
    {
        MrButton button;
        button.setVisible(true);
        QVERIFY(button.isHidden());
        button.setMergeRequest(mr(MergeRequest::State::Open));
        QVERIFY(!button.isHidden());
    }

    void hiddenByContainerStaysHidden()
    {
        MrButton button;
        button.setVisible(false);
        button.setMergeRequest(mr(MergeRequest::State::Open));
        QVERIFY(button.isHidden());
        button.setVisible(true);
        QVERIFY(!button.isHidden());
        button.setMergeRequest(std::nullopt);
        button.setVisible(false);
        button.setVisible(true);
        QVERIFY(button.isHidden());
    }

    void clickOpensUrl()
    {
        UrlRecorder recorder;
        QDesktopServices::setUrlHandler(QStringLiteral("https"), &recorder, "open");
        QWidget parent;
        MrButton button(&parent);
        button.setMergeRequest(mr(MergeRequest::State::Merged));
        parent.show();
        QTest::mouseClick(&button, Qt::LeftButton);
        QDesktopServices::unsetUrlHandler(QStringLiteral("https"));
        QCOMPARE(recorder.urls, QList<QUrl>({QUrl(QStringLiteral("https://gitlab.example.com/g/p/-/merge_requests/123"))}));
    }
};

QTEST_MAIN(MrButtonTest)
#include "mrbuttontest.moc"
