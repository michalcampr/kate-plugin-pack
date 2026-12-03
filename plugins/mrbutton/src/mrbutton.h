#pragma once

#include "mrpick.h"

#include <QToolButton>

#include <optional>

// "!123" (GitLab) or "#123" (GitHub); greyed out when merged or closed, hidden without an MR.
class MrButton : public QToolButton
{
    Q_OBJECT

public:
    explicit MrButton(QWidget *parent = nullptr);

    void setMergeRequest(const std::optional<MergeRequest> &mr);
    std::optional<MergeRequest> mergeRequest() const;

    // Kate shows and hides every status bar widget along with the status bar.
    void setVisible(bool visible) override;

private:
    void updateVisibility();

    std::optional<MergeRequest> m_mr;
    bool m_wanted = true;
};
