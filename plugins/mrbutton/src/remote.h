#pragma once

#include <QString>

#include <optional>

enum class Provider { GitHub, GitLab };

struct Remote {
    QString host;
    QString path; // without the leading '/' and the ".git" suffix
};

std::optional<Remote> parseRemoteUrl(const QString &url);
Provider providerFor(const QString &host);
QString ownerOf(const Remote &remote);
