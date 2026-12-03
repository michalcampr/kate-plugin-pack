#include "remote.h"

#include <QUrl>

namespace
{
QString cleanPath(QString path)
{
    while (path.startsWith(u'/')) {
        path.remove(0, 1);
    }
    if (path.endsWith(QLatin1String(".git"))) {
        path.chop(4);
    }
    while (path.endsWith(u'/')) {
        path.chop(1);
    }
    return path;
}
}

std::optional<Remote> parseRemoteUrl(const QString &url)
{
    if (!url.contains(QLatin1String("://"))) {
        // scp-like [user@]host:path; a ':' after the first '/' is a local path, not a host
        const int colon = url.indexOf(u':');
        const int slash = url.indexOf(u'/');
        if (colon <= 0 || (slash >= 0 && slash < colon)) {
            return std::nullopt;
        }
        QString host = url.left(colon);
        host = host.mid(host.lastIndexOf(u'@') + 1).toLower();
        const QString path = cleanPath(url.mid(colon + 1));
        if (host.isEmpty() || path.isEmpty()) {
            return std::nullopt;
        }
        return Remote{host, path};
    }
    const QUrl parsed(url);
    static const QStringList schemes{QStringLiteral("ssh"),
                                     QStringLiteral("git+ssh"),
                                     QStringLiteral("ssh+git"),
                                     QStringLiteral("https"),
                                     QStringLiteral("http"),
                                     QStringLiteral("git")};
    if (!parsed.isValid() || !schemes.contains(parsed.scheme()) || parsed.host().isEmpty()) {
        return std::nullopt;
    }
    const QString path = cleanPath(parsed.path());
    if (path.isEmpty()) {
        return std::nullopt;
    }
    return Remote{parsed.host(), path};
}

Provider providerFor(const QString &host)
{
    // github.com-work and the like are SSH aliases from ~/.ssh/config; ssh.github.com is SSH over 443.
    const QString h = host.toLower();
    return h.startsWith(QLatin1String("github.com")) || h == QLatin1String("ssh.github.com") ? Provider::GitHub : Provider::GitLab;
}

QString ownerOf(const Remote &remote)
{
    return remote.path.section(u'/', 0, 0);
}
