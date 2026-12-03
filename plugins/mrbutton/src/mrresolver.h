#pragma once

#include "mrpick.h"

#include <QLoggingCategory>
#include <QProcessEnvironment>
#include <QString>

#include <chrono>
#include <optional>

Q_DECLARE_LOGGING_CATEGORY(LOG)

struct RepoState {
    QString gitDir; // absolute, per worktree
    QString branch; // empty: detached HEAD or not a repository
};

struct ResolverOptions {
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    std::chrono::milliseconds cliTimeout{15000};
    std::chrono::milliseconds gitTimeout{5000};
};

struct Resolution {
    RepoState repo;
    std::optional<MergeRequest> mr;
};

// Blocking: runs git and gh/glab. Call it off the GUI thread.
Resolution resolve(const QString &dir, const ResolverOptions &opt = {});
