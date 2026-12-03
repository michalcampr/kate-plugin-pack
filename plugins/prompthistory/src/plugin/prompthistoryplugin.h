#pragma once

#include "transcriptstore.h"

#include <KTextEditor/Plugin>

#include <QFutureWatcher>
#include <QPointer>
#include <QTimer>

#include <memory>

class HistoryTree;
class QLabel;
class QToolButton;

namespace KTextEditor
{
class MainWindow;
}

class PromptHistoryPlugin : public KTextEditor::Plugin
{
    Q_OBJECT

public:
    explicit PromptHistoryPlugin(QObject *parent, const QVariantList & = {});
    QObject *createView(KTextEditor::MainWindow *mainWindow) override;
};

// One per Kate window: a tool view with the sessions of the window's project.
class PromptHistoryView : public QObject
{
    Q_OBJECT

public:
    PromptHistoryView(KTextEditor::Plugin *plugin, KTextEditor::MainWindow *mainWindow);
    ~PromptHistoryView() override;

private:
    using Result = std::optional<QList<Session>>;

    void poll();
    void onRefreshed();
    void updatePlaceholder();
    void showContextMenu(const QPoint &pos);
    QString projectBaseDir() const;

    KTextEditor::MainWindow *m_mainWindow;
    std::unique_ptr<QWidget> m_toolView;
    HistoryTree *m_tree;
    QLabel *m_placeholder;
    QToolButton *m_showAll;
    QTimer m_timer;
    std::shared_ptr<TranscriptStore> m_store;
    std::shared_ptr<TranscriptStore> m_pendingStore;
    QFutureWatcher<Result> m_watcher;
    // Not m_watcher.isRunning(): it turns false before finished() is delivered, and a new
    // setFuture() in that gap would drop the result the store has already consumed.
    bool m_refreshing = false;
};
