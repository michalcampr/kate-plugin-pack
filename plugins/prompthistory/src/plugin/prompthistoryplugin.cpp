#include "prompthistoryplugin.h"

#include "historytree.h"

#include <KPluginFactory>
#include <KTextEditor/MainWindow>

#include <QApplication>
#include <QClipboard>
#include <QIcon>
#include <QLabel>
#include <QLoggingCategory>
#include <QMenu>
#include <QToolButton>
#include <QVBoxLayout>
#include <QtConcurrent>

K_PLUGIN_FACTORY_WITH_JSON(PromptHistoryPluginFactory, "prompthistoryplugin.json", registerPlugin<PromptHistoryPlugin>();)

namespace
{
constexpr int PollIntervalMs = 3000;
}

PromptHistoryPlugin::PromptHistoryPlugin(QObject *parent, const QVariantList &)
    : KTextEditor::Plugin(parent)
{
}

QObject *PromptHistoryPlugin::createView(KTextEditor::MainWindow *mainWindow)
{
    return new PromptHistoryView(this, mainWindow);
}

PromptHistoryView::PromptHistoryView(KTextEditor::Plugin *plugin, KTextEditor::MainWindow *mainWindow)
    : QObject(mainWindow)
    , m_mainWindow(mainWindow)
{
    m_toolView.reset(mainWindow->createToolView(plugin,
                                                QStringLiteral("prompthistory"),
                                                KTextEditor::MainWindow::Left,
                                                QIcon::fromTheme(QStringLiteral("view-history")),
                                                QStringLiteral("Prompt History")));

    auto *container = new QWidget(m_toolView.get());
    auto *layout = new QVBoxLayout(container);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_showAll = new QToolButton(container);
    m_showAll->setText(QStringLiteral("All Sessions"));
    m_showAll->setToolTip(QStringLiteral("Show every session of the project, not only the most recently active one"));
    m_showAll->setCheckable(true);
    m_showAll->setAutoRaise(true);
    layout->addWidget(m_showAll);

    m_placeholder = new QLabel(container);
    m_placeholder->setAlignment(Qt::AlignCenter);
    m_placeholder->setWordWrap(true);
    m_placeholder->setEnabled(false);
    layout->addWidget(m_placeholder);

    m_tree = new HistoryTree(container);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    layout->addWidget(m_tree, 1);

    connect(m_showAll, &QToolButton::toggled, this, [this](bool on) {
        m_tree->setShowAll(on);
        updatePlaceholder();
    });
    connect(m_tree, &QWidget::customContextMenuRequested, this, &PromptHistoryView::showContextMenu);
    connect(&m_watcher, &QFutureWatcher<Result>::finished, this, &PromptHistoryView::onRefreshed);
    connect(&m_timer, &QTimer::timeout, this, &PromptHistoryView::poll);

    updatePlaceholder();
    m_timer.start(PollIntervalMs);
    QTimer::singleShot(0, this, &PromptHistoryView::poll);
}

PromptHistoryView::~PromptHistoryView()
{
    m_timer.stop();
    // The worker holds its own reference to the store; only its result is still delivered here.
    m_watcher.disconnect(this);
    m_watcher.waitForFinished();
}

QString PromptHistoryView::projectBaseDir() const
{
    QObject *projects = m_mainWindow->pluginView(QStringLiteral("kateprojectplugin"));
    QString dir = projects ? projects->property("projectBaseDir").toString() : QString();
    while (dir.size() > 1 && dir.endsWith(QLatin1Char('/'))) {
        dir.chop(1);
    }
    return dir;
}

void PromptHistoryView::poll()
{
    if (m_refreshing) {
        return;
    }
    m_tree->setToday(QDate::currentDate());
    const QString base = projectBaseDir();
    if (base.isEmpty()) {
        if (m_store) {
            m_store.reset();
            m_tree->clearSessions();
        }
        updatePlaceholder();
        return;
    }
    if (!m_store || m_store->dir() != TranscriptStore::projectDir(base)) {
        m_store = std::make_shared<TranscriptStore>(TranscriptStore::forProject(base));
        m_tree->clearSessions();
    }
    m_pendingStore = m_store;
    auto store = m_store;
    m_refreshing = true;
    m_watcher.setFuture(QtConcurrent::run([store]() -> Result {
        return store->refresh();
    }));
}

void PromptHistoryView::onRefreshed()
{
    m_refreshing = false;
    const Result result = m_watcher.result();
    // A result for a project the window has already left.
    if (m_pendingStore != m_store) {
        return;
    }
    if (result) {
        m_tree->update(*result);
    }
    updatePlaceholder();
}

void PromptHistoryView::updatePlaceholder()
{
    const bool empty = m_tree->topLevelItemCount() == 0;
    m_placeholder->setText(m_store ? QStringLiteral("No Claude Code sessions for this project")
                                   : QStringLiteral("Open a project to see its Claude Code sessions"));
    m_placeholder->setVisible(empty);
    m_tree->setVisible(!empty);
}

void PromptHistoryView::showContextMenu(const QPoint &pos)
{
    m_tree->setCurrentItem(m_tree->itemAt(pos));
    const QString prompt = m_tree->selectedPrompt();
    const QString resume = m_tree->selectedResumeCommand();
    QMenu menu(m_tree);
    menu.addAction(QIcon::fromTheme(QStringLiteral("edit-copy")), QStringLiteral("Copy Prompt"), this, [prompt] {
            QApplication::clipboard()->setText(prompt);
        })->setEnabled(!prompt.isEmpty());
    menu.addAction(QIcon::fromTheme(QStringLiteral("edit-copy")), QStringLiteral("Copy Resume Command"), this, [resume] {
            QApplication::clipboard()->setText(resume);
        })->setEnabled(!resume.isEmpty());
    menu.exec(m_tree->viewport()->mapToGlobal(pos));
}

#include "prompthistoryplugin.moc"
