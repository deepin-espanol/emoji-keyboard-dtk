#include "application.h"

#include <QCommandLineParser>
#include <QIcon>
#include <QLocalSocket>
#include <QLocale>
#include <QTranslator>

#include <X11/Xlib.h>

#include <unistd.h>

int main(int argc, char *argv[])
{
    // Xlib is used from the keyboard monitor thread as well.
    XInitThreads();

    Application app(argc, argv);
    app.setOrganizationName(QStringLiteral("emoji-keyboard-dtk"));
    app.setApplicationName(QStringLiteral("emoji-keyboard-dtk"));
    app.setApplicationVersion(QStringLiteral(APP_VERSION));
    app.setQuitOnLastWindowClosed(false);

    auto *translator = new QTranslator(&app);
    if (translator->load(QLocale::system(), QStringLiteral("emoji-keyboard-dtk"), QStringLiteral("_"),
                         QStringLiteral(":/i18n")))
        app.installTranslator(translator);

    app.setProductName(QObject::tr("Emoji Keyboard"));
    app.setApplicationDisplayName(QObject::tr("Emoji Keyboard"));
    app.setProductIcon(QIcon(QStringLiteral(":/icons/icon.svg")));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/icon.svg")));
    app.setApplicationLicense(QStringLiteral("GPL-3.0-or-later"));
    app.setApplicationDescription(QObject::tr(
        "Virtual keyboard-like emoji palette. Press a hotkey, click an emoji and it is typed into the "
        "active application. Type :short_codes: anywhere to have them replaced by emoji."));

    QCommandLineParser parser;
    parser.setApplicationDescription(app.applicationDescription());
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption palette(QStringLiteral("palette"), QObject::tr("Show or hide the emoji palette."));
    const QCommandLineOption search(QStringLiteral("search"), QObject::tr("Show or hide emoji search."));
    const QCommandLineOption prefs(QStringLiteral("preferences"), QObject::tr("Open the preferences."));
    const QCommandLineOption quit(QStringLiteral("quit"), QObject::tr("Quit the running instance."));
    parser.addOptions({palette, search, prefs, quit});
    parser.process(app);

    QString command;
    if (parser.isSet(palette)) command = QStringLiteral("palette");
    else if (parser.isSet(search)) command = QStringLiteral("search");
    else if (parser.isSet(prefs)) command = QStringLiteral("preferences");
    else if (parser.isSet(quit)) command = QStringLiteral("quit");

    // Single instance: forward the command to the running process.
    const QString serverName = QStringLiteral("emoji-keyboard-dtk-%1").arg(getuid());
    {
        QLocalSocket socket;
        socket.connectToServer(serverName);
        if (socket.waitForConnected(500)) {
            socket.write((command.isEmpty() ? QStringLiteral("palette") : command).toUtf8() + '\n');
            socket.waitForBytesWritten(500);
            socket.disconnectFromServer();
            return 0;
        }
    }
    if (command == QLatin1String("quit"))
        return 0;

    AppController controller;
    if (!controller.listen(serverName))
        qWarning("Could not create the local server %s", qPrintable(serverName));
    if (!command.isEmpty())
        controller.handleCommand(command);

    return app.exec();
}
