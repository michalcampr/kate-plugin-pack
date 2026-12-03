#include "mrbutton.h"
#include "mrresolver.h"

#include <KAcceleratorManager>
#include <KPluginFactory>
#include <KTextEditor/Document>
#include <KTextEditor/MainWindow>
#include <KTextEditor/Plugin>
#include <KTextEditor/View>

#include <QAction>
#include <QDir>
#include <QBoxLayout>
#include <QElapsedTimer>
#include <QEvent>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QFutureWatcher>
#include <QHash>
#include <QPointer>
#include <QTimer>
#include <QToolButton>
#include <QtConcurrent>

#include <utility>


namespace
{
const QString ProjectPlugin = QStringLiteral("kateprojectplugin");
const QString BranchAction = QStringLiteral("checkout_branch");
constexpr int ActivationThrottleMs = 60 * 1000;
}

// Kate internals are reached only by name, so a Kate release that renames them misplaces or drops
// the button instead of crashing Kate.
class MrButtonWindow : public QObject
{
    Q_OBJECT

public:
    explicit MrButtonWindow(KTextEditor::MainWindow *mainWindow)
        : QObject(mainWindow)
        , m_mainWindow(mainWindow)
        , m_button(new MrButton)
    {
        KAcceleratorManager::setNoAccel(m_button);
        // A parentless button would open as a window of its own once an MR is found.
        if (!QMetaObject::invokeMethod(mainWindow->parent(), "insertWidgetInStatusbar", Qt::DirectConnection, Q_ARG(QWidget *, m_button.data()))
            || !m_button->parentWidget()) {
            qCWarning(LOG) << "Kate has no insertWidgetInStatusbar slot; the merge request button is not shown";
            return;
        }
        m_button->parentWidget()->installEventFilter(this);
        placeNextToBranch();

        m_debounce.setSingleShot(true);
        m_debounce.setInterval(1000);
        connect(&m_debounce, &QTimer::timeout, this, &MrButtonWindow::refresh);
        connect(mainWindow, &KTextEditor::MainWindow::viewChanged, &m_debounce, qOverload<>(&QTimer::start));
        connect(&m_watcher, &QFutureWatcher<Resolution>::finished, this, &MrButtonWindow::onResolved);
        connect(&m_head, &QFileSystemWatcher::fileChanged, this, [this](const QString &path) {
            // git replaces HEAD through a rename, which drops the watch
            if (!m_head.files().contains(path) && QFileInfo::exists(path)) {
                m_head.addPath(path);
            }
            m_debounce.start();
            nudgeBranchButton(path);
        });
        mainWindow->window()->installEventFilter(this);
        refresh();
    }

    ~MrButtonWindow() override
    {
        // No wait for a running request: the task holds no pointer to this object, Kate does not
        // unload plugin libraries at runtime, and QCoreApplication waits for the pool at exit.
        disconnect(&m_watcher, nullptr, this, nullptr);
        delete m_button.data();
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::WindowActivate && watched == m_mainWindow->window()) {
            const auto it = m_lastRequest.constFind(m_key);
            if (it == m_lastRequest.cend() || it->elapsed() >= ActivationThrottleMs) {
                refresh();
            }
        } else if (event->type() == QEvent::ChildAdded && m_button && watched == m_button->parentWidget()) {
            // The branch button appears only when a git project first becomes active.
            QTimer::singleShot(0, this, &MrButtonWindow::placeNextToBranch);
        }
        return false;
    }

private:
    QString directory() const
    {
        if (KTextEditor::View *view = m_mainWindow->activeView()) {
            const QString file = view->document()->url().toLocalFile();
            if (!file.isEmpty()) {
                return QFileInfo(file).absolutePath();
            }
        }
        QObject *projectView = m_mainWindow->pluginView(ProjectPlugin);
        return projectView ? projectView->property("projectBaseDir").toString() : QString();
    }

    void refresh()
    {
        // One request at a time: with a hanging CLI, every trigger would block another pool thread.
        if (m_watcher.isRunning()) {
            m_pending = true;
            return;
        }
        const QString dir = directory();
        if (dir.isEmpty()) {
            m_watcher.setFuture(QFuture<Resolution>());
            m_button->setMergeRequest(std::nullopt);
            return;
        }
        m_lastRequest[m_key].start();
        m_watcher.setFuture(QtConcurrent::run([dir] {
            return resolve(dir);
        }));
    }

    void onResolved()
    {
        // A trigger arrived meanwhile, so the result may belong to another document or branch.
        if (std::exchange(m_pending, false)) {
            QTimer::singleShot(0, this, &MrButtonWindow::refresh);
            return;
        }
        if (m_watcher.future().isCanceled() || m_watcher.future().resultCount() == 0) {
            return;
        }
        const auto [state, mr] = m_watcher.result();
        qCDebug(LOG) << "branch" << state.branch << "in" << state.gitDir << "->" << (mr ? mr->number : 0);
        m_button->setMergeRequest(mr);

        const QString key = state.gitDir + u'\n' + state.branch;
        if (key != m_key) {
            m_key = key;
            m_lastRequest[m_key].start();
        }
        const QString head = state.gitDir.isEmpty() ? QString() : state.gitDir + QStringLiteral("/HEAD");
        if (!m_head.files().isEmpty() && m_head.files() != QStringList{head}) {
            m_head.removePaths(m_head.files());
        }
        if (!head.isEmpty() && !m_head.files().contains(head)) {
            m_head.addPath(head);
        }
    }

    // Kate's branch button watches only <checkout>/.git/HEAD, so it misses a checkout in a linked
    // worktree or submodule; a view change makes it look again.
    void nudgeBranchButton(const QString &head)
    {
        if (QFileInfo(head).dir().dirName() != QLatin1String(".git")) {
            Q_EMIT m_mainWindow->viewChanged(m_mainWindow->activeView());
        }
    }

    void placeNextToBranch()
    {
        QWidget *container = m_button ? m_button->parentWidget() : nullptr;
        if (!container) {
            return;
        }
        const auto buttons = container->findChildren<QToolButton *>();
        for (QToolButton *branch : buttons) {
            if (!branch->defaultAction() || branch->defaultAction()->objectName() != BranchAction) {
                continue;
            }
            const auto layouts = container->findChildren<QBoxLayout *>();
            for (QBoxLayout *layout : layouts) {
                const int index = layout->indexOf(branch);
                if (index < 0 || layout->indexOf(m_button) < 0) {
                    continue;
                }
                if (layout->indexOf(m_button) != index + 1) {
                    layout->removeWidget(m_button);
                    layout->insertWidget(layout->indexOf(branch) + 1, m_button);
                }
                return;
            }
        }
    }

    KTextEditor::MainWindow *m_mainWindow;
    QPointer<MrButton> m_button;
    QTimer m_debounce;
    QFutureWatcher<Resolution> m_watcher;
    QFileSystemWatcher m_head;
    QString m_key;
    bool m_pending = false;
    QHash<QString, QElapsedTimer> m_lastRequest;
};

class MrButtonPlugin : public KTextEditor::Plugin
{
    Q_OBJECT

public:
    explicit MrButtonPlugin(QObject *parent, const QVariantList & = {})
        : KTextEditor::Plugin(parent)
    {
    }

    QObject *createView(KTextEditor::MainWindow *mainWindow) override
    {
        return new MrButtonWindow(mainWindow);
    }
};

K_PLUGIN_FACTORY_WITH_JSON(MrButtonPluginFactory, "mrbuttonplugin.json", registerPlugin<MrButtonPlugin>();)

#include "mrbuttonplugin.moc"
