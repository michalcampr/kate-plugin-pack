#pragma once

#include "remote.h"

#include <QByteArray>
#include <QString>
#include <QUrl>

#include <optional>

struct MergeRequest {
    enum class State { Open, Merged, Closed };
    int number = 0;
    State state = State::Open;
    QString title;
    QUrl url;
    Provider provider = Provider::GitLab;
};

// The open one updated last, else the merged or closed one updated last.
// filterForeign: skip MRs whose source project differs from the target project.
std::optional<MergeRequest> pickGitLab(const QByteArray &json, bool filterForeign);
// pushOwner (owner of the remote the branch is pushed to) empty: no filter; otherwise skip PRs
// from another owner's fork.
std::optional<MergeRequest> pickGitHub(const QByteArray &json, const QString &pushOwner);
