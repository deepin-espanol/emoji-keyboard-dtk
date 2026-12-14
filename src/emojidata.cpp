#include "emojidata.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>

namespace SkinTone {
const QStringList &keys()
{
    static const QStringList k{QStringLiteral("null"), QStringLiteral("1F3FB"), QStringLiteral("1F3FC"),
                               QStringLiteral("1F3FD"), QStringLiteral("1F3FE"), QStringLiteral("1F3FF")};
    return k;
}

int indexOf(const QString &key)
{
    const int i = keys().indexOf(key);
    return i < 0 ? 0 : i;
}
} // namespace SkinTone

const EmojiVariant &Emoji::variant(int tone) const
{
    if (tone < 0 || tone >= SkinTone::Count || tones[tone].text.isEmpty())
        return tones[0];
    return tones[tone];
}

static QJsonDocument readJson(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        qFatal("Cannot open %s", qPrintable(path));
    return QJsonDocument::fromJson(f.readAll());
}

static QString codePointsToString(const QJsonArray &points)
{
    QString s;
    for (const QJsonValue &v : points) {
        const char32_t cp = static_cast<char32_t>(v.toInt());
        s += QString::fromUcs4(&cp, 1);
    }
    return s;
}

EmojiData &EmojiData::instance()
{
    static EmojiData data;
    return data;
}

EmojiData::EmojiData()
{
    const QJsonArray cats = readJson(QStringLiteral(":/data/categories.json")).array();
    for (const QJsonValue &v : cats) {
        const QJsonObject o = v.toObject();
        m_categories.append({o.value("name").toString(), o.value("icon").toString()});
    }

    const QJsonObject all = readJson(QStringLiteral(":/data/emoji.json")).object();
    for (const Category &cat : std::as_const(m_categories)) {
        QList<int> &list = m_byCategory[cat.name];
        const QJsonArray arr = all.value(cat.name).toArray();
        for (const QJsonValue &v : arr) {
            const QJsonObject o = v.toObject();
            Emoji e;
            e.shortName = o.value("shortName").toString();
            e.shortText = o.value("shortText").toString();
            e.name = o.value("name").toString().toLower();
            if (e.name.isEmpty()) {
                // Many entries have no name: derive one from the short code.
                e.name = e.shortName.mid(1, e.shortName.size() - 2);
                e.name.replace(QLatin1Char('_'), QLatin1Char(' ')).replace(QLatin1Char('-'), QLatin1Char(' '));
            }
            const QJsonObject tones = o.value("skinTones").toObject();
            for (int t = 0; t < SkinTone::Count; ++t) {
                const QJsonObject tone = tones.value(SkinTone::keys().at(t)).toObject();
                e.tones[t].text = codePointsToString(tone.value("codePoints").toArray());
                e.tones[t].image = tone.value("imagePath").toString();
            }
            if (e.tones[0].text.isEmpty()) {
                e.tones[0].text = codePointsToString(o.value("codePoints").toArray());
                e.tones[0].image = o.value("imagePath").toString();
            }
            m_byShortName.insert(e.shortName, m_emoji.size());
            list.append(m_emoji.size());
            m_emoji.append(e);
        }
    }
}

const QList<int> &EmojiData::emojiIn(const QString &category) const
{
    static const QList<int> empty;
    auto it = m_byCategory.constFind(category);
    return it == m_byCategory.constEnd() ? empty : *it;
}

int EmojiData::indexOfShortName(const QString &shortName) const
{
    return m_byShortName.value(shortName, -1);
}

QList<int> EmojiData::search(const QString &query) const
{
    const QString raw = query.trimmed();
    if (raw.isEmpty())
        return {};
    const QString q = raw.toLower();
    QString bare = q;
    if (bare.startsWith(QLatin1Char(':')))
        bare.remove(0, 1);
    if (bare.endsWith(QLatin1Char(':')))
        bare.chop(1);

    // rank: 0 exact short code / emoticon, 1 short code prefix, 2 name prefix, 3 anything else
    QList<QPair<int, int>> hits;
    for (int i = 0; i < m_emoji.size(); ++i) {
        const Emoji &e = m_emoji.at(i);
        const QString code = e.shortName.mid(1, e.shortName.size() - 2);
        int rank = -1;
        if (code == bare || (!e.shortText.isEmpty() && e.shortText == raw))
            rank = 0;
        else if (!bare.isEmpty() && code.startsWith(bare))
            rank = 1;
        else if (e.name.startsWith(q))
            rank = 2;
        else if (e.name.contains(q) || e.shortName.contains(q)
                 || (!e.shortText.isEmpty() && e.shortText.contains(raw)))
            rank = 3;
        if (rank >= 0)
            hits.append({rank, i});
    }
    std::stable_sort(hits.begin(), hits.end(),
                     [](const auto &a, const auto &b) { return a.first < b.first; });
    QList<int> result;
    result.reserve(hits.size());
    for (const auto &h : std::as_const(hits))
        result.append(h.second);
    return result;
}
