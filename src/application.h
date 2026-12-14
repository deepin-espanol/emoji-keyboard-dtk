#pragma once

#include <DApplication>

#include <QObject>

class GlobalHotkeys;
class MainWindow;
class QLocalServer;
class QSystemTrayIcon;
class TextExpander;
class X11Output;

class Application : public Dtk::Widget::DApplication
{
    Q_OBJECT
public:
    Application(int &argc, char **argv);

    void showAbout() { handleAboutAction(); }
};

// Owns the tray icon, global hotkeys, text expansion and the palette window.
class AppController : public QObject
{
    Q_OBJECT
public:
    explicit AppController(QObject *parent = nullptr);
    ~AppController() override;

    // Receives commands ("palette", "search", "preferences", "quit") from
    // later invocations of the binary, e.g. bound to a DDE custom shortcut.
    bool listen(const QString &serverName);
    void handleCommand(const QString &command);

private:
    enum HotkeyId { PaletteHotkey, SearchHotkey };

    void applyHotkeys(bool report);
    void applyAppTheme();
    void updateTrayIcon();
    void quit();

    X11Output *m_output;
    GlobalHotkeys *m_hotkeys;
    TextExpander *m_expander;
    MainWindow *m_window;
    QSystemTrayIcon *m_tray;
    QLocalServer *m_server = nullptr;
};
