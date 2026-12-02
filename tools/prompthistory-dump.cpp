// Runs the parser over real transcripts: one project as text, or every project as a summary.
#include "transcriptstore.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QTextStream>

namespace
{
int dumpProject(const QString &path, QTextStream &out)
{
    TranscriptStore store = TranscriptStore::forProject(QDir(path).absolutePath());
    QElapsedTimer timer;
    timer.start();
    const auto sessions = store.refresh();
    out << store.dir() << "\n" << (sessions ? sessions->size() : 0) << " sessions, read in " << timer.elapsed() << " ms\n\n";
    for (const Session &s : sessions.value_or(QList<Session>())) {
        out << s.id << "  " << s.title.value_or(QStringLiteral("-")) << "\n";
        for (const Turn &t : s.turns) {
            out << "  " << t.time.toLocalTime().toString(QStringLiteral("dd.MM. HH:mm")) << "  " << t.prompt.section(QLatin1Char('\n'), 0, 0).left(100)
                << "\n      -> " << t.answer.value_or(QStringLiteral("(no answer)")).left(100) << "\n";
        }
    }
    return 0;
}

int summary(QTextStream &out)
{
    const QString root = TranscriptStore::projectDir(QStringLiteral("/")).section(QLatin1Char('/'), 0, -2);
    int files = 0, withPrompts = 0, turns = 0, answered = 0, suspicious = 0;
    QDirIterator it(root, {QStringLiteral("*.jsonl")}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        if (path.contains(QLatin1String("/subagents/"))) {
            continue;
        }
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) {
            continue;
        }
        ++files;
        SessionParser parser(QFileInfo(path).completeBaseName());
        while (!f.atEnd()) {
            parser.feed(QString::fromUtf8(f.readLine()).trimmed());
        }
        const Session s = parser.snapshot();
        withPrompts += s.turns.isEmpty() ? 0 : 1;
        for (const Turn &t : s.turns) {
            ++turns;
            answered += t.answer ? 1 : 0;
            if (t.prompt.startsWith(QLatin1Char('<')) || !t.time.isValid()) {
                ++suspicious;
                out << "suspicious turn in " << path << ": " << t.prompt.left(80) << "\n";
            }
        }
    }
    out << root << "\n"
        << files << " transcripts, " << withPrompts << " with prompts, " << turns << " prompts, " << answered << " answered, " << suspicious
        << " suspicious\n";
    return 0;
}
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTextStream out(stdout);
    const QStringList args = app.arguments().mid(1);
    if (args.size() != 1) {
        QTextStream(stderr) << "usage: prompthistory-dump <project path> | --all\n";
        return 2;
    }
    return args.first() == QLatin1String("--all") ? summary(out) : dumpProject(args.first(), out);
}
