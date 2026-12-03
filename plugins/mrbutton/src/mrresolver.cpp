#include "mrresolver.h"

#include <QHash>
#include <QProcess>
#include <QStandardPaths>

#include "remote.h"

Q_LOGGING_CATEGORY(LOG, "kate.mrbutton", QtWarningMsg)

namespace
{
std::optional<QByteArray> run(const QString &program, const QStringList &args, const QString &dir, const QProcessEnvironment &env, std::chrono::milliseconds timeout)
{
    // QProcess would look the program up in this process's PATH, not in env's.
    const QString executable = QStandardPaths::findExecutable(program, env.value(QStringLiteral("PATH")).split(u':', Qt::SkipEmptyParts));
    if (executable.isEmpty()) {
        qCDebug(LOG) << program << "not found";
        return std::nullopt;
    }
    QProcess process;
    process.setProcessEnvironment(env);
    process.setWorkingDirectory(dir);
    // A CLI asking a question would otherwise wait for an answer until the timeout.
    process.setStandardInputFile(QProcess::nullDevice());
    process.start(executable, args);
    if (!process.waitForStarted()) {
        qCDebug(LOG) << program << args << "did not start in" << dir << process.errorString();
        return std::nullopt;
    }
    if (!process.waitForFinished(int(timeout.count()))) {
        qCDebug(LOG) << program << args << "did not finish in" << timeout.count() << "ms";
        process.kill();
        process.waitForFinished();
        return std::nullopt;
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        qCDebug(LOG) << program << args << "exit" << process.exitCode() << process.readAllStandardError().trimmed();
        return std::nullopt;
    }
    return process.readAllStandardOutput();
}

QString git(const QStringList &args, const QString &dir, const ResolverOptions &opt)
{
    return QString::fromUtf8(run(QStringLiteral("git"), args, dir, opt.env, opt.gitTimeout).value_or(QByteArray())).trimmed();
}

RepoState repoState(const QString &dir, const ResolverOptions &opt)
{
    RepoState state;
    state.gitDir = git({QStringLiteral("rev-parse"), QStringLiteral("--absolute-git-dir")}, dir, opt);
    if (!state.gitDir.isEmpty()) {
        // Not --short: it turns a branch named like a tag into "heads/<name>".
        const QString ref = git({QStringLiteral("symbolic-ref"), QStringLiteral("-q"), QStringLiteral("HEAD")}, dir, opt);
        if (ref.startsWith(QLatin1String("refs/heads/"))) {
            state.branch = ref.mid(11);
        }
    }
    return state;
}

// Section and variable names come lowercased, subsections (branch and remote names) as written.
QHash<QString, QString> gitConfig(const QString &dir, const ResolverOptions &opt)
{
    QHash<QString, QString> config;
    const QByteArray out = run(QStringLiteral("git"), {QStringLiteral("config"), QStringLiteral("-z"), QStringLiteral("--list")}, dir, opt.env, opt.gitTimeout)
                               .value_or(QByteArray());
    for (const QByteArray &entry : out.split('\0')) {
        const int newline = entry.indexOf('\n');
        if (newline > 0) {
            config.insert(QString::fromUtf8(entry.left(newline)), QString::fromUtf8(entry.mid(newline + 1)));
        }
    }
    return config;
}

std::optional<Remote> remoteNamed(const QString &name, const QString &dir, const ResolverOptions &opt)
{
    return parseRemoteUrl(git({QStringLiteral("remote"), QStringLiteral("get-url"), name}, dir, opt));
}

std::optional<MergeRequest> mergeRequest(const QString &dir, const RepoState &state, const ResolverOptions &opt)
{
    if (state.branch.isEmpty()) {
        return std::nullopt;
    }
    const QString originName = QStringLiteral("origin");
    const auto origin = remoteNamed(originName, dir, opt);
    if (!origin) {
        return std::nullopt;
    }

    QString defaultBranch = git({QStringLiteral("symbolic-ref"), QStringLiteral("--short"), QStringLiteral("-q"), QStringLiteral("refs/remotes/origin/HEAD")}, dir, opt);
    if (defaultBranch.startsWith(QLatin1String("origin/"))) {
        defaultBranch = defaultBranch.mid(7);
    }
    // A clone made by init + remote add has no origin/HEAD.
    const QStringList defaults = defaultBranch.isEmpty() ? QStringList{QStringLiteral("main"), QStringLiteral("master")} : QStringList{defaultBranch};

    const QHash<QString, QString> config = gitConfig(dir, opt);
    const QString key = QStringLiteral("branch.") + state.branch + u'.';
    const QString upstreamRemote = config.value(key + QStringLiteral("remote"));
    QString upstream = config.value(key + QStringLiteral("merge"));
    upstream = upstream.startsWith(QLatin1String("refs/heads/")) ? upstream.mid(11) : QString();
    // A branch created from origin/main tracks main: its MR is not main's.
    const bool useUpstream = !upstream.isEmpty() && !upstreamRemote.isEmpty() && upstreamRemote != QLatin1String(".") && !defaults.contains(upstream);
    const QString branch = useUpstream ? upstream : state.branch;
    if (defaults.contains(branch)) {
        return std::nullopt;
    }

    QString pushName = config.value(key + QStringLiteral("pushremote"));
    if (pushName.isEmpty()) {
        pushName = config.value(QStringLiteral("remote.pushdefault"));
    }
    if (pushName.isEmpty() && upstreamRemote != QLatin1String(".")) {
        pushName = upstreamRemote;
    }
    const auto pushRemote = pushName.isEmpty() || pushName == originName ? origin : remoteNamed(pushName, dir, opt).value_or(*origin);
    const bool pushesToOrigin = pushRemote->host == origin->host && pushRemote->path == origin->path;

    if (providerFor(origin->host) == Provider::GitHub) {
        const auto json = run(QStringLiteral("gh"),
                              {QStringLiteral("pr"), QStringLiteral("list"), QStringLiteral("--state"), QStringLiteral("all"), QStringLiteral("--head"), branch,
                               QStringLiteral("--json"), QStringLiteral("number,state,title,url,updatedAt,headRepositoryOwner")},
                              dir, opt.env, opt.cliTimeout);
        return json ? pickGitHub(*json, ownerOf(*pushRemote)) : std::nullopt;
    }

    // glab's base project is origin unless there is an upstream remote; an MR from another project
    // is then someone else's fork, unless the branch is pushed to a fork remote of our own.
    const bool hasUpstream = config.contains(QStringLiteral("remote.upstream.url"));
    const auto json = run(QStringLiteral("glab"),
                          {QStringLiteral("mr"), QStringLiteral("list"), QStringLiteral("--all"), QStringLiteral("--source-branch"), branch, QStringLiteral("-F"),
                           QStringLiteral("json")},
                          dir, opt.env, opt.cliTimeout);
    return json ? pickGitLab(*json, pushesToOrigin && !hasUpstream) : std::nullopt;
}
}

Resolution resolve(const QString &dir, const ResolverOptions &opt)
{
    Resolution r;
    r.repo = repoState(dir, opt);
    r.mr = mergeRequest(dir, r.repo, opt);
    return r;
}
