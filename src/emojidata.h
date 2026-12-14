#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

#include <array>

// Skin tone modifiers. Index 0 means "no modifier" (stored as "null" in settings,
// same as the original emoji-keyboard).
namespace SkinTone {
constexpr int Count = 6;
const QStringList &keys();              // {"null", "1F3FB", ... "1F3FF"}
int indexOf(const QString &key);        // unknown -> 0
}

struct EmojiVariant {
    QString text;   // the actual characters to output
    QString image;  // SVG file name inside an emoji theme folder
};

struct Emoji {
    QString name;       // human readable name (lower case)
    QString shortName;  // ":smile:"
    QString shortText;  // ":)" (may be empty)
    std::array<EmojiVariant, SkinTone::Count> tones;

    const EmojiVariant &variant(int tone) const;
};

struct Category {
    QString name;  // internal / untranslated name ("Recent", "People", ...)
    QString icon;  // file name in :/categories
};

class EmojiData
{
public:
    static EmojiData &instance();

    const QList<Category> &categories() const { return m_categories; }
    const QList<int> &emojiIn(const QString &category) const;

    int count() const { return m_emoji.size(); }
    const Emoji &at(int index) const { return m_emoji.at(index); }
    int indexOfShortName(const QString &shortName) const;

    // Matches name, short code or emoticon, best matches first.
    QList<int> search(const QString &query) const;

private:
    EmojiData();

    QList<Emoji> m_emoji;
    QList<Category> m_categories;
    QHash<QString, QList<int>> m_byCategory;
    QHash<QString, int> m_byShortName;
};
