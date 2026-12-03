#include "worktreewatcher.h"

#include <KActionCollection>
#include <KPluginFactory>
#include <KTextEditor/MainWindow>
#include <KTextEditor/Plugin>
#include <KXMLGUIClient>
#include <KXMLGUIFactory>

#include <QAction>
#include <QLoggingCategory>
#include <QPointer>
#include <QWidget>

Q_LOGGING_CATEGORY(LOG, "kate.gitautorefresh", QtWarningMsg)

namespace
{
const QString ProjectPlugin = QStringLiteral("kateprojectplugin");
// Kate's project plugin registers it when the Git panel is first shown; it is what the panel's own
// Refresh button runs.
const QString RefreshAction = QStringLiteral("vcs_status_refresh");
}

// One per Kate window. Kate's project plugin is reached only through what it publishes: the
// projectBaseDir property with its projectMapChanged signal, and the refresh action. Should a
// Kate release rename them, the plugin does nothing instead of breaking.
class GitAutoRefreshWindow : public QObject
{
    Q_OBJECT

public:
    explicit GitAutoRefreshWindow(KTextEditor::MainWindow *mainWindow)
        : QObject(mainWindow)
        , m_mainWindow(mainWindow)
    {
        connect(&m_watcher, &WorktreeWatcher::changed, this, &GitAutoRefreshWindow::refresh);
        connect(mainWindow, &KTextEditor::MainWindow::pluginViewCreated, this, [this](const QString &name, QObject *view) {
            if (name == ProjectPlugin) {
                attach(view);
            }
        });
        connect(mainWindow, &KTextEditor::MainWindow::pluginViewDeleted, this, [this](const QString &name, QObject *) {
            if (name == ProjectPlugin) {
                m_projectView = nullptr;
                m_watcher.setRoot(QString());
            }
        });
        attach(mainWindow->pluginView(ProjectPlugin));
    }

private Q_SLOTS:
    void updateRoot()
    {
        m_watcher.setRoot(m_projectView ? m_projectView->property("projectBaseDir").toString() : QString());
        qCDebug(LOG) << "watching" << m_watcher.root() << m_watcher.watchedDirectories() << "directories";
    }

private:
    void attach(QObject *projectView)
    {
        if (!projectView || projectView == m_projectView) {
            return;
        }
        m_projectView = projectView;
        // String-based: the project plugin's header is not public.
        connect(projectView, SIGNAL(projectMapChanged()), this, SLOT(updateRoot()));
        updateRoot();
    }

    void refresh()
    {
        if (!gitPanelShown()) {
            qCDebug(LOG) << "change, Git panel hidden";
            return; // Kate refreshes the panel itself when it is shown again
        }
        for (KXMLGUIClient *client : m_mainWindow->guiFactory()->clients()) {
            if (QAction *action = client->actionCollection()->action(RefreshAction)) {
                qCDebug(LOG) << "change, refreshing the Git panel";
                action->trigger();
                return;
            }
        }
        qCDebug(LOG) << "change, no" << RefreshAction << "action";
    }

    bool gitPanelShown() const
    {
        const auto widgets = m_mainWindow->window()->findChildren<QWidget *>();
        bool found = false;
        for (const QWidget *w : widgets) {
            if (qstrcmp(w->metaObject()->className(), "GitWidget") == 0) {
                if (w->isVisible()) {
                    return true;
                }
                found = true;
            }
        }
        return !found; // cannot tell: let the refresh run
    }

    KTextEditor::MainWindow *m_mainWindow;
    QPointer<QObject> m_projectView;
    WorktreeWatcher m_watcher;
};

class GitAutoRefreshPlugin : public KTextEditor::Plugin
{
    Q_OBJECT

public:
    explicit GitAutoRefreshPlugin(QObject *parent, const QVariantList & = {})
        : KTextEditor::Plugin(parent)
    {
    }

    QObject *createView(KTextEditor::MainWindow *mainWindow) override
    {
        return new GitAutoRefreshWindow(mainWindow);
    }
};

K_PLUGIN_FACTORY_WITH_JSON(GitAutoRefreshPluginFactory, "gitautorefreshplugin.json", registerPlugin<GitAutoRefreshPlugin>();)

#include "gitautorefreshplugin.moc"
