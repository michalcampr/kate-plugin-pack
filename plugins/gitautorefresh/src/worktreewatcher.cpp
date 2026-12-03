#include "worktreewatcher.h"

#include <QDir>
#include <QDirIterator>
#include <QProcess>
#include <QSet>
#include <QSocketNotifier>
#include <QtDebug>

#include <sys/inotify.h>
#include <unistd.h>

namespace
{
constexpr uint32_t Mask = IN_CLOSE_WRITE | IN_CREATE | IN_DELETE | IN_MOVED_FROM | IN_MOVED_TO | IN_DELETE_SELF;

// stdout of git in dir, or an empty optional when git fails (not a repository, git missing).
std::optional<QByteArray> runGit(const QString &dir, const QStringList &args)
{
    QProcess p;
    p.setWorkingDirectory(dir);
    p.start(QStringLiteral("git"), args);
    if (!p.waitForFinished(10000) || p.exitStatus() != QProcess::NormalExit || p.exitCode() != 0) {
        return std::nullopt;
    }
    return p.readAllStandardOutput();
}
}

WorktreeWatcher::WorktreeWatcher(QObject *parent)
    : QObject(parent)
{
    m_changed.setSingleShot(true);
    m_changed.setInterval(300);
    connect(&m_changed, &QTimer::timeout, this, &WorktreeWatcher::changed);

    // A new directory is watched right away; the rescan only catches what git lists differently.
    m_rescan.setSingleShot(true);
    m_rescan.setInterval(1000);
    connect(&m_rescan, &QTimer::timeout, this, &WorktreeWatcher::rescan);
}

WorktreeWatcher::~WorktreeWatcher()
{
    clearWatches();
}

QString WorktreeWatcher::root() const
{
    return m_root;
}

int WorktreeWatcher::watchedDirectories() const
{
    return m_dirs.size();
}

void WorktreeWatcher::setDelay(int ms)
{
    m_changed.setInterval(ms);
}

void WorktreeWatcher::setRoot(const QString &path)
{
    QString root;
    if (!path.isEmpty()) {
        if (auto top = runGit(path, {QStringLiteral("rev-parse"), QStringLiteral("--show-toplevel")})) {
            root = QString::fromUtf8(top->trimmed());
        }
    }
    if (root == m_root) {
        return;
    }
    clearWatches();
    m_root = root;
    if (!m_root.isEmpty()) {
        rescan();
    }
}

void WorktreeWatcher::clearWatches()
{
    m_changed.stop();
    m_rescan.stop();
    delete m_notifier;
    m_notifier = nullptr;
    if (m_fd >= 0) {
        close(m_fd); // drops every watch of this descriptor
        m_fd = -1;
    }
    m_dirs.clear();
}

void WorktreeWatcher::rescan()
{
    if (m_root.isEmpty()) {
        return;
    }
    const auto files = runGit(m_root,
                              {QStringLiteral("ls-files"), QStringLiteral("-z"), QStringLiteral("--cached"),
                               QStringLiteral("--others"), QStringLiteral("--exclude-standard")});
    if (!files) {
        return;
    }

    QSet<QString> wanted{m_root};
    for (const QByteArray &rel : files->split('\0')) {
        if (rel.isEmpty()) {
            continue;
        }
        QString dir = QFileInfo(m_root + QLatin1Char('/') + QString::fromUtf8(rel)).path();
        while (dir.size() > m_root.size() && !wanted.contains(dir)) {
            wanted.insert(dir);
            dir = QFileInfo(dir).path();
        }
    }

    if (m_fd < 0) {
        m_fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
        if (m_fd < 0) {
            qWarning("Git Auto Refresh: inotify is not available");
            return;
        }
        m_notifier = new QSocketNotifier(m_fd, QSocketNotifier::Read, this);
        connect(m_notifier, &QSocketNotifier::activated, this, &WorktreeWatcher::readEvents);
    }

    // Only adds: git ls-files does not list empty directories, yet a file may land in one.
    // A deleted directory drops out by itself through IN_IGNORED.
    const QSet<QString> watched(m_dirs.cbegin(), m_dirs.cend());
    for (const QString &dir : std::as_const(wanted)) {
        if (!watched.contains(dir)) {
            addWatch(dir);
        }
    }
}

bool WorktreeWatcher::addWatch(const QString &dir)
{
    const int wd = inotify_add_watch(m_fd, QFile::encodeName(dir).constData(), Mask | IN_ONLYDIR);
    if (wd < 0) {
        if (errno == ENOSPC && !m_limitReported) {
            m_limitReported = true;
            qWarning("Git Auto Refresh: out of inotify watches (fs.inotify.max_user_watches), part of %s is not watched",
                     qPrintable(m_root));
        }
        return false;
    }
    m_dirs.insert(wd, dir);
    return true;
}

void WorktreeWatcher::watchNewDirectory(const QString &dir)
{
    // git check-ignore exits 0 when the path is ignored.
    if (runGit(m_root, {QStringLiteral("check-ignore"), QStringLiteral("-q"), dir})) {
        return;
    }
    addWatch(dir);
    // Subdirectories created before the watch above existed would go unnoticed.
    QDirIterator it(dir, QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        addWatch(it.next());
    }
}

void WorktreeWatcher::readEvents()
{
    alignas(inotify_event) char buf[16 * 1024];
    bool any = false;
    for (;;) {
        const ssize_t len = read(m_fd, buf, sizeof buf);
        if (len <= 0) {
            break;
        }
        for (ssize_t i = 0; i < len;) {
            const auto *e = reinterpret_cast<const inotify_event *>(buf + i);
            i += sizeof(inotify_event) + e->len;
            if (e->mask & IN_IGNORED) {
                m_dirs.remove(e->wd);
                continue;
            }
            const QString dir = m_dirs.value(e->wd);
            if (dir.isEmpty()) {
                continue;
            }
            const QString name = e->len ? QFile::decodeName(e->name) : QString();
            if (name == QLatin1String(".git")) {
                continue;
            }
            any = true;
            if ((e->mask & IN_ISDIR) && (e->mask & (IN_CREATE | IN_MOVED_TO))) {
                watchNewDirectory(dir + QLatin1Char('/') + name);
                m_rescan.start();
            }
        }
    }
    if (any) {
        m_changed.start();
    }
}
