#include "recentstore.h"

#include "emojidata.h"
#include "settings.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>

static constexpr int MaxRecent = 50;

static QString recentPath()
{
    return Settings::configDir() + QStringLiteral("/recent.json");
}

RecentStore *RecentStore::instance()
{
    static RecentStore *s = new RecentStore;
    return s;
}

RecentStore::RecentStore(QObject *parent)
    : QObject(parent)
{
    QFile f(recentPath());
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QJsonArray arr = QJsonDocument::fromJson(f.readAll()).array();
    for (const QJsonValue &v : arr) {
        const int idx = EmojiData::instance().indexOfShortName(v.toString());
        if (idx >= 0 && !m_items.contains(idx) && m_items.size() < MaxRecent)
            m_items.append(idx);
    }
}

void RecentStore::push(int emojiIndex)
{
    if (emojiIndex < 0 || emojiIndex >= EmojiData::instance().count())
        return;
    m_items.removeAll(emojiIndex);
    m_items.prepend(emojiIndex);
    while (m_items.size() > MaxRecent)
        m_items.removeLast();
    save();
    Q_EMIT changed();
}

void RecentStore::save() const
{
    QJsonArray arr;
    for (int idx : m_items)
        arr.append(EmojiData::instance().at(idx).shortName);
    QSaveFile f(recentPath());
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(arr).toJson(QJsonDocument::Compact));
        f.commit();
    }
}
