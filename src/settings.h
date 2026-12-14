#pragma once

#include <QKeySequence>
#include <QObject>
#include <QString>

struct Preferences {
    QString action = QStringLiteral("type");        // "type" | "copy"
    bool typeExpand = true;                          // expand :shortcodes: while typing
    bool compact = true;                             // icon-only category tabs
    QString emojiTheme = QStringLiteral("blobmoji"); // folder inside <data>/emoji
    QString skinTone = QStringLiteral("null");       // "null" | "1F3FB".."1F3FF"
    QString appTheme = QStringLiteral("default");    // "default" | "light" | "dark"
    QString panelTheme = QStringLiteral("dark");     // tray icon variant: "dark" | "light"
    QKeySequence paletteHotkey{QStringLiteral("Meta+.")};
    QKeySequence searchHotkey{QStringLiteral("Ctrl+Meta+F")};

    bool operator==(const Preferences &) const = default;
};

// Stored in ~/.config/emoji-keyboard-dtk/settings.ini using the same
// [PREFERENCES]/[HOTKEYS] layout as the original emoji-keyboard.
class Settings : public QObject
{
    Q_OBJECT
public:
    static Settings *instance();
    static QString configDir();

    const Preferences &prefs() const { return m_prefs; }
    void apply(const Preferences &prefs);

Q_SIGNALS:
    void changed(const Preferences &old, const Preferences &current);

private:
    explicit Settings(QObject *parent = nullptr);
    void load();
    void save() const;

    Preferences m_prefs;
};
