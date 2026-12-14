#pragma once

#include <DKeySequenceEdit>
#include <DSwitchButton>

#include <QComboBox>
#include <QWidget>

// Embedded preferences page (same options as the original emoji-keyboard).
class SettingsPage : public QWidget
{
    Q_OBJECT
public:
    explicit SettingsPage(QWidget *parent = nullptr);

    void reload();  // discard edits, show stored values

Q_SIGNALS:
    void saved();
    void cancelled();

private:
    void save();
    void refreshSkinToneIcons();

    QComboBox *m_action;
    Dtk::Widget::DSwitchButton *m_typeExpand;
    Dtk::Widget::DSwitchButton *m_compact;
    QComboBox *m_emojiTheme;
    QComboBox *m_skinTone;
    QComboBox *m_appTheme;
    QComboBox *m_panelTheme;
    Dtk::Widget::DKeySequenceEdit *m_paletteHotkey;
    Dtk::Widget::DKeySequenceEdit *m_searchHotkey;
};
