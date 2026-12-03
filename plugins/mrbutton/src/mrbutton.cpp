#include "mrbutton.h"

#include <QDesktopServices>

namespace
{
// Qt renders a tooltip that looks like HTML as HTML, and MR titles often name tags.
QString plainText(const QString &text)
{
    return QStringLiteral("<qt>") + text.toHtmlEscaped() + QStringLiteral("</qt>");
}
}

MrButton::MrButton(QWidget *parent)
    : QToolButton(parent)
{
    QToolButton::setVisible(false);
    setAutoRaise(true);
    setToolButtonStyle(Qt::ToolButtonTextOnly);
    connect(this, &QToolButton::clicked, this, [this] {
        if (m_mr) {
            QDesktopServices::openUrl(m_mr->url);
        }
    });
}

void MrButton::setMergeRequest(const std::optional<MergeRequest> &mr)
{
    m_mr = mr;
    if (!mr) {
        setText({});
        setToolTip({});
        updateVisibility();
        return;
    }
    setText((mr->provider == Provider::GitHub ? u'#' : u'!') + QString::number(mr->number));

    // Grey, not disabled: a finished MR still opens on click.
    setPalette(QPalette());
    switch (mr->state) {
    case MergeRequest::State::Open:
        setToolTip(plainText(mr->title));
        break;
    case MergeRequest::State::Merged:
    case MergeRequest::State::Closed: {
        QPalette pal = palette();
        const QColor grey = pal.color(QPalette::Disabled, QPalette::ButtonText);
        // Fusion draws the text with ButtonText, Breeze and Oxygen with WindowText.
        for (auto group : {QPalette::Active, QPalette::Inactive}) {
            pal.setColor(group, QPalette::ButtonText, grey);
            pal.setColor(group, QPalette::WindowText, grey);
        }
        setPalette(pal);
        setToolTip(plainText(mr->title + (mr->state == MergeRequest::State::Merged ? QStringLiteral(" (merged)") : QStringLiteral(" (closed)"))));
        break;
    }
    }
    updateVisibility();
}

void MrButton::setVisible(bool visible)
{
    m_wanted = visible;
    updateVisibility();
}

void MrButton::updateVisibility()
{
    QToolButton::setVisible(m_wanted && m_mr.has_value());
}

std::optional<MergeRequest> MrButton::mergeRequest() const
{
    return m_mr;
}
