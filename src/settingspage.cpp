#include "settingspage.h"

#include "emojidata.h"
#include "emojiview.h"
#include "settings.h"

#include <DFrame>
#include <DLabel>
#include <DPushButton>
#include <DSuggestButton>

#include <QHBoxLayout>
#include <QScrollArea>
#include <QVBoxLayout>

DWIDGET_USE_NAMESPACE

static void selectData(QComboBox *box, const QVariant &value)
{
    const int i = box->findData(value);
    box->setCurrentIndex(i < 0 ? 0 : i);
}

// A rounded DTK frame holding "label .......... control" rows.
class SettingsGroup : public DFrame
{
public:
    SettingsGroup()
        : m_layout(new QVBoxLayout(this))
    {
        m_layout->setContentsMargins(12, 6, 12, 6);
        m_layout->setSpacing(6);
    }

    void addRow(const QString &text, QWidget *field)
    {
        auto *label = new DLabel(text);
        label->setWordWrap(true);
        auto *row = new QHBoxLayout;
        row->setSpacing(12);
        row->addWidget(label, 1);
        row->addWidget(field, 0, Qt::AlignRight | Qt::AlignVCenter);
        m_layout->addLayout(row);
    }

private:
    QVBoxLayout *m_layout;
};

SettingsPage::SettingsPage(QWidget *parent)
    : QWidget(parent)
    , m_action(new QComboBox)
    , m_typeExpand(new DSwitchButton)
    , m_compact(new DSwitchButton)
    , m_emojiTheme(new QComboBox)
    , m_skinTone(new QComboBox)
    , m_appTheme(new QComboBox)
    , m_panelTheme(new QComboBox)
    , m_paletteHotkey(new DKeySequenceEdit)
    , m_searchHotkey(new DKeySequenceEdit)
{
    m_action->addItem(tr("Type into the active window"), QStringLiteral("type"));
    m_action->addItem(tr("Copy to clipboard"), QStringLiteral("copy"));

    for (const QString &t : EmojiImages::availableThemes())
        m_emojiTheme->addItem(EmojiImages::themeDisplayName(t), t);

    const QStringList toneNames{tr("Default"), tr("Light"), tr("Medium-light"), tr("Medium"),
                                tr("Medium-dark"), tr("Dark")};
    for (int i = 0; i < SkinTone::Count; ++i)
        m_skinTone->addItem(toneNames.at(i), SkinTone::keys().at(i));
    m_skinTone->setIconSize({20, 20});

    m_appTheme->addItem(tr("Follow system"), QStringLiteral("default"));
    m_appTheme->addItem(tr("Light"), QStringLiteral("light"));
    m_appTheme->addItem(tr("Dark"), QStringLiteral("dark"));

    m_panelTheme->addItem(tr("Dark"), QStringLiteral("dark"));
    m_panelTheme->addItem(tr("Light"), QStringLiteral("light"));

    for (auto *w : {static_cast<QWidget *>(m_action), static_cast<QWidget *>(m_emojiTheme),
                    static_cast<QWidget *>(m_skinTone), static_cast<QWidget *>(m_appTheme),
                    static_cast<QWidget *>(m_panelTheme), static_cast<QWidget *>(m_paletteHotkey),
                    static_cast<QWidget *>(m_searchHotkey)})
        w->setFixedWidth(210);

    auto *content = new QWidget;
    auto *vbox = new QVBoxLayout(content);
    vbox->setContentsMargins(12, 8, 12, 8);
    vbox->setSpacing(10);

    SettingsGroup *form = nullptr;
    auto addGroup = [vbox, &form] {
        form = new SettingsGroup;
        vbox->addWidget(form);
    };
    auto addTitle = [vbox](const QString &text) {
        auto *l = new DLabel(text);
        QFont f = l->font();
        f.setBold(true);
        l->setFont(f);
        vbox->addWidget(l);
    };

    addTitle(tr("Behaviour"));
    addGroup();
    form->addRow(tr("When selecting emoji"), m_action);
    form->addRow(tr("Automatically insert emoji as you type"), m_typeExpand);

    addTitle(tr("Appearance"));
    addGroup();
    form->addRow(tr("Use compact (icon-only) tabs"), m_compact);
    form->addRow(tr("Emoji theme"), m_emojiTheme);
    form->addRow(tr("Skin tone for diverse emoji"), m_skinTone);
    form->addRow(tr("Application theme"), m_appTheme);
    form->addRow(tr("Panel (tray icon) theme"), m_panelTheme);

    addTitle(tr("Shortcuts"));
    addGroup();
    form->addRow(tr("Show keyboard (palette)"), m_paletteHotkey);
    form->addRow(tr("Toggle search"), m_searchHotkey);
    vbox->addStretch();

    auto *scroll = new QScrollArea;
    scroll->setWidget(content);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->viewport()->setAutoFillBackground(false);
    content->setAutoFillBackground(false);

    auto *cancel = new DPushButton(tr("Cancel"));
    auto *saveBtn = new DSuggestButton(tr("Save"));
    auto *buttons = new QHBoxLayout;
    buttons->setContentsMargins(12, 4, 12, 10);
    buttons->addStretch();
    buttons->addWidget(cancel);
    buttons->addWidget(saveBtn);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(scroll, 1);
    root->addLayout(buttons);

    connect(cancel, &QPushButton::clicked, this, [this] {
        reload();
        Q_EMIT cancelled();
    });
    connect(saveBtn, &QPushButton::clicked, this, &SettingsPage::save);
    connect(m_emojiTheme, &QComboBox::currentIndexChanged, this, &SettingsPage::refreshSkinToneIcons);

    reload();
}

void SettingsPage::refreshSkinToneIcons()
{
    // Preview each tone with a waving hand in the selected theme.
    const int hand = EmojiData::instance().indexOfShortName(QStringLiteral(":wave:"));
    if (hand < 0)
        return;
    const QString theme = m_emojiTheme->currentData().toString();
    for (int i = 0; i < SkinTone::Count; ++i) {
        const QPixmap pm = EmojiImages::pixmap(theme, EmojiData::instance().at(hand), i, 20, devicePixelRatioF());
        m_skinTone->setItemIcon(i, QIcon(pm));
    }
}

void SettingsPage::reload()
{
    const Preferences &p = Settings::instance()->prefs();
    selectData(m_action, p.action);
    m_typeExpand->setChecked(p.typeExpand);
    m_compact->setChecked(p.compact);
    selectData(m_emojiTheme, p.emojiTheme);
    selectData(m_skinTone, p.skinTone);
    selectData(m_appTheme, p.appTheme);
    selectData(m_panelTheme, p.panelTheme);
    for (auto [edit, seq] : {std::pair{m_paletteHotkey, p.paletteHotkey}, std::pair{m_searchHotkey, p.searchHotkey}}) {
        edit->clear();
        if (!seq.isEmpty())
            edit->setKeySequence(seq);
    }
    refreshSkinToneIcons();
}

void SettingsPage::save()
{
    Preferences p = Settings::instance()->prefs();
    p.action = m_action->currentData().toString();
    p.typeExpand = m_typeExpand->isChecked();
    p.compact = m_compact->isChecked();
    p.emojiTheme = m_emojiTheme->currentData().toString();
    p.skinTone = m_skinTone->currentData().toString();
    p.appTheme = m_appTheme->currentData().toString();
    p.panelTheme = m_panelTheme->currentData().toString();
    p.paletteHotkey = m_paletteHotkey->keySequence();
    p.searchHotkey = m_searchHotkey->keySequence();
    Settings::instance()->apply(p);
    Q_EMIT saved();
}
