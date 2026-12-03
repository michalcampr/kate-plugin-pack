#include "mrpick.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <functional>

namespace
{
struct Candidate {
    MergeRequest mr;
    QDateTime updated;
};

using Reader = std::function<std::optional<Candidate>(const QJsonObject &)>;

std::optional<MergeRequest> pick(const QByteArray &json, const Reader &read)
{
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isArray()) {
        return std::nullopt;
    }
    std::optional<Candidate> open;
    std::optional<Candidate> finished;
    for (const QJsonValue &value : doc.array()) {
        const auto candidate = read(value.toObject());
        if (!candidate) {
            continue;
        }
        auto &best = candidate->mr.state == MergeRequest::State::Open ? open : finished;
        if (!best || candidate->updated > best->updated) {
            best = candidate;
        }
    }
    if (open) {
        return open->mr;
    }
    if (finished) {
        return finished->mr;
    }
    return std::nullopt;
}

std::optional<Candidate> candidate(int number, const QString &url, MergeRequest::State state, const QString &title, const QString &updated, Provider provider)
{
    if (number <= 0 || url.isEmpty()) {
        return std::nullopt;
    }
    return Candidate{MergeRequest{number, state, title, QUrl(url), provider}, QDateTime::fromString(updated, Qt::ISODateWithMs)};
}
}

std::optional<MergeRequest> pickGitLab(const QByteArray &json, bool filterForeign)
{
    return pick(json, [filterForeign](const QJsonObject &o) -> std::optional<Candidate> {
        if (filterForeign && o.value(QLatin1String("source_project_id")) != o.value(QLatin1String("target_project_id"))) {
            return std::nullopt;
        }
        const QString state = o.value(QLatin1String("state")).toString();
        const auto s = state == QLatin1String("merged") ? MergeRequest::State::Merged
            : state == QLatin1String("closed")          ? MergeRequest::State::Closed
                                                        : MergeRequest::State::Open; // opened, locked
        return candidate(o.value(QLatin1String("iid")).toInt(),
                         o.value(QLatin1String("web_url")).toString(),
                         s,
                         o.value(QLatin1String("title")).toString(),
                         o.value(QLatin1String("updated_at")).toString(),
                         Provider::GitLab);
    });
}

std::optional<MergeRequest> pickGitHub(const QByteArray &json, const QString &pushOwner)
{
    return pick(json, [pushOwner](const QJsonObject &o) -> std::optional<Candidate> {
        const QString owner = o.value(QLatin1String("headRepositoryOwner")).toObject().value(QLatin1String("login")).toString();
        if (!pushOwner.isEmpty() && !owner.isEmpty() && owner.compare(pushOwner, Qt::CaseInsensitive) != 0) {
            return std::nullopt;
        }
        const QString state = o.value(QLatin1String("state")).toString();
        const auto s = state == QLatin1String("MERGED") ? MergeRequest::State::Merged
            : state == QLatin1String("CLOSED")          ? MergeRequest::State::Closed
                                                        : MergeRequest::State::Open;
        return candidate(o.value(QLatin1String("number")).toInt(),
                         o.value(QLatin1String("url")).toString(),
                         s,
                         o.value(QLatin1String("title")).toString(),
                         o.value(QLatin1String("updatedAt")).toString(),
                         Provider::GitHub);
    });
}
