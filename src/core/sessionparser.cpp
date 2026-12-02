#include "sessionparser.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QRegularExpression>

Q_LOGGING_CATEGORY(PROMPT_HISTORY, "kate.prompthistory")

namespace
{
QString str(const QJsonObject &obj, const QString &key)
{
    const QJsonValue v = obj.value(key);
    if (v.isString()) {
        return v.toString();
    }
    if (v.isBool()) {
        return v.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    }
    if (v.isDouble()) {
        return QString::number(v.toDouble());
    }
    return {};
}

bool flag(const QJsonObject &obj, const QString &key)
{
    const QJsonValue v = obj.value(key);
    return v.isBool() ? v.toBool() : v.toString().compare(QLatin1String("true"), Qt::CaseInsensitive) == 0;
}

QJsonObject child(const QJsonObject &obj, const QString &key)
{
    return obj.value(key).toObject();
}

std::optional<QString> tag(const QString &s, const QString &name)
{
    const QRegularExpression re(QStringLiteral("<%1>(.*?)</%1>").arg(name), QRegularExpression::DotMatchesEverythingOption);
    const auto m = re.match(s);
    if (!m.hasMatch()) {
        return std::nullopt;
    }
    return m.captured(1).trimmed();
}

std::optional<QString> promptText(const QString &raw)
{
    if (raw.isEmpty() || raw.startsWith(QLatin1String("[Request interrupted"))) {
        return std::nullopt;
    }
    if (raw.startsWith(QLatin1String("<command-"))) {
        const auto name = tag(raw, QStringLiteral("command-name"));
        if (!name || *name == QLatin1String("/clear") || *name == QLatin1String("/exit")) {
            return std::nullopt;
        }
        return (*name + QLatin1Char(' ') + tag(raw, QStringLiteral("command-args")).value_or(QString())).trimmed();
    }
    if (raw.startsWith(QLatin1String("<bash-input>"))) {
        const auto cmd = tag(raw, QStringLiteral("bash-input"));
        return cmd ? std::optional(QStringLiteral("! ") + *cmd) : std::nullopt;
    }
    static const QRegularExpression pasted(QStringLiteral("<pasted_content[^>]*>(.*?)</pasted_content[^>]*>"),
                                           QRegularExpression::DotMatchesEverythingOption);
    QString unwrapped;
    qsizetype last = 0;
    for (auto it = pasted.globalMatch(raw); it.hasNext();) {
        const auto m = it.next();
        unwrapped += raw.mid(last, m.capturedStart() - last) + m.captured(1).trimmed();
        last = m.capturedEnd();
    }
    if (last > 0) {
        unwrapped = (unwrapped + raw.mid(last)).trimmed();
        return unwrapped.isEmpty() ? std::nullopt : std::optional(unwrapped);
    }
    // Agent notifications, local command stdout, system reminders etc.
    if (raw.startsWith(QLatin1Char('<'))) {
        return std::nullopt;
    }
    return raw;
}

QString trimStartChars(const QString &s, const QString &chars)
{
    qsizetype i = 0;
    while (i < s.size() && chars.contains(s.at(i))) {
        ++i;
    }
    return s.mid(i);
}

QString trimEndChar(QString s, QChar c)
{
    while (s.endsWith(c)) {
        s.chop(1);
    }
    return s;
}

// Bold and links become plain text; inline `code` (odd segments) is left as is.
QString stripInlineMarkdown(const QString &line)
{
    static const QRegularExpression link(QStringLiteral(R"(\[([^\]]+)\]\([^)]*\))"));
    QStringList parts = line.split(QLatin1Char('`'));
    for (qsizetype i = 0; i < parts.size(); i += 2) {
        parts[i] = parts[i].replace(link, QStringLiteral("\\1")).remove(QStringLiteral("**")).remove(QStringLiteral("__"));
    }
    return parts.join(QLatin1Char('`'));
}

QString firstLine(const QString &text)
{
    for (const QString &l : text.split(QLatin1Char('\n'))) {
        const QString line = trimEndChar(trimStartChars(l.trimmed(), QStringLiteral("#*-> ")), QLatin1Char('*'));
        if (!line.isEmpty()) {
            return stripInlineMarkdown(line);
        }
    }
    return stripInlineMarkdown(text.trimmed());
}
}

SessionParser::SessionParser(const QString &sessionId)
    : m_sessionId(sessionId)
{
}

void SessionParser::feed(const QString &line)
{
    // Cheap pre-filter: most lines are tool results and attachments.
    if (!line.contains(QLatin1String("\"type\":\"user\"")) && !line.contains(QLatin1String("\"type\":\"assistant\""))
        && !line.contains(QLatin1String("\"custom-title\"")) && !line.contains(QLatin1String("\"queued_command\""))) {
        return;
    }
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(line.toUtf8(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        warnOnce(QStringLiteral("unreadable line skipped: %1").arg(error.errorString()));
        return;
    }
    const QJsonObject obj = doc.object();
    if (flag(obj, QStringLiteral("isSidechain"))) {
        return;
    }
    const QString type = str(obj, QStringLiteral("type"));
    if (type == QLatin1String("custom-title")) {
        const QString title = str(obj, QStringLiteral("customTitle"));
        if (!title.isNull()) {
            m_title = title;
        }
    } else if (type == QLatin1String("user")) {
        onUser(obj);
    } else if (type == QLatin1String("assistant")) {
        onAssistant(obj);
    } else if (type == QLatin1String("attachment")) {
        onAttachment(obj);
    }
}

Session SessionParser::snapshot() const
{
    return Session{m_sessionId, m_title, m_turns};
}

void SessionParser::onUser(const QJsonObject &obj)
{
    if (flag(obj, QStringLiteral("isMeta")) || flag(obj, QStringLiteral("isCompactSummary"))) {
        return;
    }
    // Automated sessions run through the SDK (e.g. security review), not user prompts.
    if (str(obj, QStringLiteral("promptSource")) == QLatin1String("sdk") || str(obj, QStringLiteral("entrypoint")).startsWith(QLatin1String("sdk"))) {
        return;
    }
    const QJsonValue content = child(obj, QStringLiteral("message")).value(QStringLiteral("content"));
    QString raw;
    if (content.isString()) {
        raw = content.toString();
    } else if (content.isArray()) {
        QStringList texts;
        for (const QJsonValue &v : content.toArray()) {
            const QJsonObject block = v.toObject();
            const QString type = str(block, QStringLiteral("type"));
            if (type == QLatin1String("tool_result")) {
                return;
            }
            if (type == QLatin1String("text") && block.value(QStringLiteral("text")).isString()) {
                texts << block.value(QStringLiteral("text")).toString();
            }
        }
        raw = texts.join(QLatin1Char(' '));
    } else {
        return;
    }
    addTurn(raw, str(obj, QStringLiteral("timestamp")));
}

// A prompt typed while Claude was working, delivered mid-turn as an attachment.
void SessionParser::onAttachment(const QJsonObject &obj)
{
    const QJsonObject att = child(obj, QStringLiteral("attachment"));
    if (str(att, QStringLiteral("type")) != QLatin1String("queued_command")) {
        return;
    }
    if (str(child(att, QStringLiteral("origin")), QStringLiteral("kind")) != QLatin1String("human")) {
        return;
    }
    const QJsonValue prompt = att.value(QStringLiteral("prompt"));
    if (!prompt.isString()) {
        return;
    }
    addTurn(prompt.toString(), str(obj, QStringLiteral("timestamp")));
}

void SessionParser::addTurn(const QString &raw, const QString &timestamp)
{
    const auto prompt = promptText(raw.trimmed());
    if (!prompt) {
        return;
    }
    QDateTime time;
    if (!timestamp.isEmpty()) {
        time = QDateTime::fromString(timestamp, Qt::ISODateWithMs);
        if (!time.isValid()) {
            warnOnce(QStringLiteral("unparseable timestamp '%1'").arg(timestamp));
        }
    }
    m_turns.append(Turn{time, *prompt, std::nullopt});
}

void SessionParser::onAssistant(const QJsonObject &obj)
{
    if (m_turns.isEmpty()) {
        return;
    }
    const QJsonObject message = child(obj, QStringLiteral("message"));
    // Skip "No response requested." etc. after resuming an interrupted session; keep API errors.
    if (str(message, QStringLiteral("model")) == QLatin1String("<synthetic>") && !flag(obj, QStringLiteral("isApiErrorMessage"))) {
        return;
    }
    const QJsonArray content = message.value(QStringLiteral("content")).toArray();
    for (qsizetype i = content.size() - 1; i >= 0; --i) {
        const QJsonObject block = content.at(i).toObject();
        const QString text = block.value(QStringLiteral("text")).toString();
        if (str(block, QStringLiteral("type")) == QLatin1String("text") && !text.trimmed().isEmpty()) {
            m_turns.last().answer = firstLine(text);
            return;
        }
    }
}

// One warning per session; after a format change every line would flood the log.
void SessionParser::warnOnce(const QString &what)
{
    if (m_warned) {
        return;
    }
    m_warned = true;
    qCWarning(PROMPT_HISTORY) << "session" << m_sessionId << what;
}
