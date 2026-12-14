#pragma once

#include <DButtonBox>
#include <DIconButton>
#include <DMainWindow>
#include <DSearchEdit>

#include <QStackedWidget>
#include <QTimer>

class EmojiView;
class SettingsPage;
class X11Output;

class MainWindow : public Dtk::Widget::DMainWindow
{
    Q_OBJECT
public:
    enum Page { PalettePage, SearchPage, SettingsPage_ };

    explicit MainWindow(X11Output *output, QWidget *parent = nullptr);

    // Same behaviour as the original hotkeys / indicator entries.
    void togglePalette();
    void toggleSearch();
    void showSettings();

    void notify(const QString &message, const QIcon &icon = QIcon());

Q_SIGNALS:
    void quitRequested();

protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    void present();
    void showPage(Page page);
    void goBack();
    void setCategory(int index);
    void refreshCategoryButtons();
    void runSearch();
    void onEmojiActivated(int emojiIndex);
    void trackActiveWindow();

    X11Output *m_output;
    QStackedWidget *m_stack;
    Dtk::Widget::DButtonBox *m_tabs;
    EmojiView *m_paletteView;
    Dtk::Widget::DSearchEdit *m_search;
    EmojiView *m_searchView;
    SettingsPage *m_settings;
    Dtk::Widget::DIconButton *m_backButton;
    Dtk::Widget::DIconButton *m_searchButton;

    Page m_previousPage = PalettePage;
    int m_category = 0;
    bool m_positioned = false;
    quint32 m_targetWindow = 0;  // window that receives typed emoji
    QTimer m_activeWindowTimer;
};
