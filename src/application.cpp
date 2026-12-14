#include "application.h"

#include "mainwindow.h"
#include "recentstore.h"
#include "settings.h"
#include "textexpander.h"
#include "x11/globalhotkey.h"
#include "x11/output.h"

#include <DGuiApplicationHelper>

#include <QLocalServer>
#include <QLocalSocket>
#include <QMenu>
#include <QSystemTrayIcon>

DWIDGET_USE_NAMESPACE
DGUI_USE_NAMESPACE

Application::Application(int &argc, char **argv)
    : DApplication(argc, argv)
{
}

AppController::AppController(QObject *parent)
    : QObject(parent)
    , m_output(new X11Output(this))
    , m_hotkeys(new GlobalHotkeys(this))
    , m_expander(new TextExpander(m_output, this))
    , m_window(new MainWindow(m_output))
    , m_tray(new QSystemTrayIcon(this))
{
    auto *menu = new QMenu(m_window);
    menu->addAction(tr("Palette"), m_window, &MainWindow::togglePalette);
    menu->addAction(tr("Search"), m_window, &MainWindow::toggleSearch);
    menu->addAction(tr("Preferences"), m_window, &MainWindow::showSettings);
    menu->addSeparator();
    menu->addAction(tr("About"), this, [] { static_cast<Application *>(qApp)->showAbout(); });
    menu->addAction(tr("Quit"), this, &AppController::quit);
    m_tray->setContextMenu(menu);
    m_tray->setToolTip(tr("Emoji Keyboard"));
    connect(m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger)
            m_window->togglePalette();
    });
    updateTrayIcon();
    m_tray->show();

    connect(m_window, &MainWindow::quitRequested, this, &AppController::quit);
    connect(m_hotkeys, &GlobalHotkeys::activated, this, [this](int id) {
        if (id == PaletteHotkey)
            m_window->togglePalette();
        else if (id == SearchHotkey)
            m_window->toggleSearch();
    });
    connect(m_expander, &TextExpander::expanded, RecentStore::instance(), &RecentStore::push);

    connect(Settings::instance(), &Settings::changed, this, [this](const Preferences &o, const Preferences &n) {
        if (o.paletteHotkey != n.paletteHotkey || o.searchHotkey != n.searchHotkey)
            applyHotkeys(true);
        if (o.typeExpand != n.typeExpand)
            m_expander->setEnabled(n.typeExpand);
        if (o.appTheme != n.appTheme)
            applyAppTheme();
        if (o.panelTheme != n.panelTheme)
            updateTrayIcon();
    });

    applyAppTheme();
    applyHotkeys(false);
    m_expander->setEnabled(Settings::instance()->prefs().typeExpand);

    if (!m_output->isAvailable())
        qWarning("Not running on X11: emoji will be copied to the clipboard instead of typed.");
}

AppController::~AppController()
{
    delete m_window;
}

bool AppController::listen(const QString &serverName)
{
    m_server = new QLocalServer(this);
    QLocalServer::removeServer(serverName);
    if (!m_server->listen(serverName))
        return false;
    connect(m_server, &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket *sock = m_server->nextPendingConnection()) {
            connect(sock, &QLocalSocket::disconnected, sock, &QObject::deleteLater);
            connect(sock, &QLocalSocket::readyRead, this, [this, sock] {
                while (sock->canReadLine())
                    handleCommand(QString::fromUtf8(sock->readLine()).trimmed());
            });
        }
    });
    return true;
}

void AppController::handleCommand(const QString &command)
{
    if (command == QLatin1String("palette"))
        m_window->togglePalette();
    else if (command == QLatin1String("search"))
        m_window->toggleSearch();
    else if (command == QLatin1String("preferences"))
        m_window->showSettings();
    else if (command == QLatin1String("quit"))
        quit();
}

void AppController::applyHotkeys(bool report)
{
    const Preferences &p = Settings::instance()->prefs();
    if (!m_hotkeys->isAvailable())
        return;
    QStringList failed;
    if (!m_hotkeys->set(PaletteHotkey, p.paletteHotkey))
        failed << p.paletteHotkey.toString(QKeySequence::NativeText);
    if (!m_hotkeys->set(SearchHotkey, p.searchHotkey))
        failed << p.searchHotkey.toString(QKeySequence::NativeText);
    if (failed.isEmpty())
        return;
    const QString msg = tr("Could not register the shortcut %1. It may be in use by another application.")
                            .arg(failed.join(QStringLiteral(", ")));
    qWarning("%s", qPrintable(msg));
    if (report && m_window->isVisible())
        m_window->notify(msg);
    else
        m_tray->showMessage(tr("Emoji Keyboard"), msg, QSystemTrayIcon::Warning);
}

void AppController::applyAppTheme()
{
    const QString theme = Settings::instance()->prefs().appTheme;
    DGuiApplicationHelper::ColorType type = DGuiApplicationHelper::UnknownType;  // follow system
    if (theme == QLatin1String("light"))
        type = DGuiApplicationHelper::LightType;
    else if (theme == QLatin1String("dark"))
        type = DGuiApplicationHelper::DarkType;
    DGuiApplicationHelper::instance()->setPaletteType(type);
}

void AppController::updateTrayIcon()
{
    const QString variant = Settings::instance()->prefs().panelTheme == QLatin1String("light")
                                ? QStringLiteral("light") : QStringLiteral("dark");
    QIcon icon;
    for (int size : {16, 20, 24, 32, 48})
        icon.addFile(QStringLiteral(":/icons/icon-%1-%2.png").arg(variant).arg(size), QSize(size, size));
    m_tray->setIcon(icon);
}

void AppController::quit()
{
    m_expander->setEnabled(false);
    m_tray->hide();
    qApp->quit();
}
