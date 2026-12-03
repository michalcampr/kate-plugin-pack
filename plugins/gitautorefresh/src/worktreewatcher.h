#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QTimer>

class QSocketNotifier;

// Watches the working tree of a git repository and emits changed() shortly after a file is
// written, created, deleted or renamed. Only directories git cares about are watched: those
// holding tracked or untracked-but-not-ignored files, so vendor/ or node_modules/ cost nothing.
// .git itself is left out; Kate's Git panel already follows the index.
class WorktreeWatcher : public QObject
{
    Q_OBJECT

public:
    explicit WorktreeWatcher(QObject *parent = nullptr);
    ~WorktreeWatcher() override;

    // An empty path or a directory outside any git repository stops watching.
    void setRoot(const QString &path);
    QString root() const;
    int watchedDirectories() const;

    // Changes closer together than this are reported once.
    void setDelay(int ms);

Q_SIGNALS:
    void changed();

private:
    void rescan();
    void readEvents();
    void clearWatches();
    bool addWatch(const QString &dir);
    void watchNewDirectory(const QString &dir);

    QString m_root;
    int m_fd = -1;
    QSocketNotifier *m_notifier = nullptr;
    QHash<int, QString> m_dirs;
    QTimer m_changed;
    QTimer m_rescan;
    bool m_limitReported = false;
};
