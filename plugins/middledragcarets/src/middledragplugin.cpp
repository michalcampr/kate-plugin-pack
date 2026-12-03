#include "middledrag.h"

#include <KPluginFactory>
#include <KTextEditor/MainWindow>
#include <KTextEditor/Plugin>
#include <KTextEditor/View>

// One per Kate window. Disabling the plugin deletes it, and with it every filter: they must not
// outlive the plugin library.
class MiddleDragWindow : public QObject
{
    Q_OBJECT

public:
    explicit MiddleDragWindow(KTextEditor::MainWindow *mainWindow)
        : QObject(mainWindow)
    {
        for (KTextEditor::View *view : mainWindow->views()) {
            attach(view);
        }
        connect(mainWindow, &KTextEditor::MainWindow::viewCreated, this, &MiddleDragWindow::attach);
    }

    ~MiddleDragWindow() override
    {
        qDeleteAll(m_filters.keys());
    }

private:
    void attach(KTextEditor::View *view)
    {
        // viewCreated() and the initial views() can both report the same view.
        if (!view || m_views.contains(view)) {
            return;
        }
        auto *filter = new MiddleDragCarets(view);
        m_views.insert(view);
        m_filters.insert(filter, view);
        connect(filter, &QObject::destroyed, this, [this, filter] {
            m_views.remove(m_filters.take(filter));
        });
    }

    QSet<KTextEditor::View *> m_views;
    QHash<MiddleDragCarets *, KTextEditor::View *> m_filters;
};

class MiddleDragPlugin : public KTextEditor::Plugin
{
    Q_OBJECT

public:
    explicit MiddleDragPlugin(QObject *parent, const QVariantList & = {})
        : KTextEditor::Plugin(parent)
    {
    }

    QObject *createView(KTextEditor::MainWindow *mainWindow) override
    {
        return new MiddleDragWindow(mainWindow);
    }
};

K_PLUGIN_FACTORY_WITH_JSON(MiddleDragPluginFactory, "middledragplugin.json", registerPlugin<MiddleDragPlugin>();)

#include "middledragplugin.moc"
