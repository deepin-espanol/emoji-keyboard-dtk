#include "settings.h"

#include <QDir>
#include <QSettings>
#include <QStandardPaths>

// The original app wrote "Super"; Qt calls that modifier "Meta".
static QKeySequence fromIni(const QString &s, const QKeySequence &fallback)
{
    QString text = s;
    text.replace(QStringLiteral("Super"), QStringLiteral("Meta"));
    const QKeySequence seq = QKeySequence::fromString(text, QKeySequence::PortableText);
    return seq.isEmpty() && !s.isEmpty() ? fallback : seq;
}

static QString toIni(const QKeySequence &seq)
{
    return seq.toString(QKeySequence::PortableText).replace(QStringLiteral("Meta"), QStringLiteral("Super"));
}

Settings *Settings::instance()
{
    static Settings *s = new Settings;
    return s;
}

QString Settings::configDir()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                        + QStringLiteral("/emoji-keyboard-dtk");
    QDir().mkpath(dir);
    return dir;
}

Settings::Settings(QObject *parent)
    : QObject(parent)
{
    load();
}

void Settings::load()
{
    QSettings ini(configDir() + QStringLiteral("/settings.ini"), QSettings::IniFormat);
    const Preferences d;
    Preferences &p = m_prefs;

    ini.beginGroup(QStringLiteral("PREFERENCES"));
    p.action = ini.value("action", d.action).toString();
    p.typeExpand = ini.value("type_expand", d.typeExpand).toBool();
    p.compact = ini.value("compact", d.compact).toBool();
    p.emojiTheme = ini.value("emoji_theme", d.emojiTheme).toString();
    p.skinTone = ini.value("skin_tone", d.skinTone).toString();
    p.appTheme = ini.value("app_theme", d.appTheme).toString();
    p.panelTheme = ini.value("panel_theme", d.panelTheme).toString();
    ini.endGroup();

    ini.beginGroup(QStringLiteral("HOTKEYS"));
    p.paletteHotkey = fromIni(ini.value("palette", toIni(d.paletteHotkey)).toString(), d.paletteHotkey);
    p.searchHotkey = fromIni(ini.value("search", toIni(d.searchHotkey)).toString(), d.searchHotkey);
    ini.endGroup();

    if (p.action != QLatin1String("copy"))
        p.action = QStringLiteral("type");
}

void Settings::save() const
{
    QSettings ini(configDir() + QStringLiteral("/settings.ini"), QSettings::IniFormat);
    const Preferences &p = m_prefs;

    ini.beginGroup(QStringLiteral("PREFERENCES"));
    ini.setValue("action", p.action);
    ini.setValue("type_expand", p.typeExpand);
    ini.setValue("compact", p.compact);
    ini.setValue("emoji_theme", p.emojiTheme);
    ini.setValue("skin_tone", p.skinTone);
    ini.setValue("app_theme", p.appTheme);
    ini.setValue("panel_theme", p.panelTheme);
    ini.endGroup();

    ini.beginGroup(QStringLiteral("HOTKEYS"));
    ini.setValue("palette", toIni(p.paletteHotkey));
    ini.setValue("search", toIni(p.searchHotkey));
    ini.endGroup();
}

void Settings::apply(const Preferences &prefs)
{
    if (prefs == m_prefs)
        return;
    const Preferences old = m_prefs;
    m_prefs = prefs;
    save();
    Q_EMIT changed(old, m_prefs);
}
