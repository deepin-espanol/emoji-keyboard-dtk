#include "output.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QMimeData>
#include <QTimer>
#include <QWindow>

#include <X11/XKBlib.h>
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/XTest.h>
#include <X11/keysym.h>
#include <xcb/xcb.h>

#include <cstdlib>

// Delays (ms).
static constexpr int ActivateDelay = 120;  // window manager switches focus back to the target
static constexpr int RestoreDelay = 400;   // target finished reading the clipboard

// Qt changes the clipboard owner through its own X connection. Make sure the
// server has processed that before our synthetic Ctrl+V reaches the target,
// otherwise it would paste the old clipboard contents.
static bool syncQtConnection()
{
    auto *x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
    xcb_connection_t *c = x11 ? x11->connection() : nullptr;
    if (!c)
        return false;
    std::free(xcb_get_input_focus_reply(c, xcb_get_input_focus(c), nullptr));
    return true;
}

X11Output::X11Output(QObject *parent)
    : QObject(parent)
{
    m_restoreTimer.setSingleShot(true);
    m_restoreTimer.setInterval(RestoreDelay);
    connect(&m_restoreTimer, &QTimer::timeout, this, [this] {
        restoreClipboard();
        Q_EMIT finished();
    });

    if (QGuiApplication::platformName() != QLatin1String("xcb") && QGuiApplication::platformName() != QLatin1String("dxcb"))
        return;
    m_dpy = XOpenDisplay(nullptr);
    int ev, err, major, minor;
    if (m_dpy && !XTestQueryExtension(m_dpy, &ev, &err, &major, &minor)) {
        XCloseDisplay(m_dpy);
        m_dpy = nullptr;
    }
}

X11Output::~X11Output()
{
    delete m_saved;
    if (m_dpy)
        XCloseDisplay(m_dpy);
}

quint32 X11Output::windowProperty(quint32 window, const char *atomName) const
{
    if (!m_dpy)
        return 0;
    const Atom atom = XInternAtom(m_dpy, atomName, False);
    Atom type;
    int format;
    unsigned long count, after;
    unsigned char *data = nullptr;
    quint32 value = 0;
    if (XGetWindowProperty(m_dpy, window, atom, 0, 1, False, AnyPropertyType, &type, &format, &count,
                           &after, &data) == Success && data) {
        if (count > 0 && format == 32)
            value = static_cast<quint32>(*reinterpret_cast<unsigned long *>(data));
        XFree(data);
    }
    return value;
}

quint32 X11Output::activeWindow() const
{
    return m_dpy ? windowProperty(DefaultRootWindow(m_dpy), "_NET_ACTIVE_WINDOW") : 0;
}

bool X11Output::isOwnWindow(quint32 window) const
{
    if (!window)
        return false;
    const QWindowList windows = QGuiApplication::allWindows();
    for (const QWindow *w : windows) {
        if (w->handle() && quint32(w->winId()) == window)
            return true;
    }
    return windowProperty(window, "_NET_WM_PID") == quint32(QCoreApplication::applicationPid());
}

bool X11Output::isTerminal(quint32 window) const
{
    if (!m_dpy || !window)
        return false;
    XClassHint hint{};
    if (!XGetClassHint(m_dpy, window, &hint))
        return false;
    const QString cls = QString::fromLocal8Bit(hint.res_class ? hint.res_class : "").toLower()
                        + QLatin1Char(' ') + QString::fromLocal8Bit(hint.res_name ? hint.res_name : "").toLower();
    if (hint.res_class)
        XFree(hint.res_class);
    if (hint.res_name)
        XFree(hint.res_name);
    static const char *const terminals[] = {"term", "konsole", "kitty", "alacritty", "guake", "yakuake",
                                            "tilda", "tilix", "foot", "wezterm", "urxvt", "rxvt"};
    for (const char *t : terminals) {
        if (cls.contains(QLatin1String(t)))
            return true;
    }
    return cls == QLatin1String("st st") || cls.startsWith(QLatin1String("st-256color"));
}

void X11Output::activate(quint32 window)
{
    XEvent ev{};
    ev.xclient.type = ClientMessage;
    ev.xclient.window = window;
    ev.xclient.message_type = XInternAtom(m_dpy, "_NET_ACTIVE_WINDOW", False);
    ev.xclient.format = 32;
    ev.xclient.data.l[0] = 2;  // source indication: pager (honoured by focus-stealing prevention)
    ev.xclient.data.l[1] = CurrentTime;
    XSendEvent(m_dpy, DefaultRootWindow(m_dpy), False, SubstructureNotifyMask | SubstructureRedirectMask, &ev);
    XFlush(m_dpy);
}

unsigned X11Output::keycode(unsigned long keysym) const
{
    return XKeysymToKeycode(m_dpy, keysym);
}

void X11Output::type(const QString &text, quint32 target, int backspaces)
{
    if (!m_dpy || text.isEmpty())
        return;
    if (target && target != activeWindow()) {
        activate(target);
        QTimer::singleShot(ActivateDelay, this, [this, text, target, backspaces] { inject(text, target, backspaces); });
    } else {
        // X delivers our synthetic keys after whatever the user already typed,
        // so there is no need to wait.
        inject(text, target, backspaces);
    }
}

void X11Output::inject(const QString &text, quint32 target, int backspaces)
{
    const quint32 active = activeWindow();
    if (target && isOwnWindow(active)) {
        // The window manager refused to give focus back: let the caller decide.
        Q_EMIT activationFailed(text);
        return;
    }

    // Keep a copy of what the user had in the clipboard (only the first time
    // when several emoji are typed in a row).
    QClipboard *cb = QGuiApplication::clipboard();
    if (!m_restoreTimer.isActive()) {
        delete m_saved;
        m_saved = nullptr;
        if (const QMimeData *md = cb->mimeData()) {
            m_saved = new QMimeData;
            const QStringList formats = md->formats();
            for (const QString &f : formats) {
                if (f.startsWith(QLatin1String("text/")) || f == QLatin1String("image/png")
                    || f == QLatin1String("x-special/gnome-copied-files"))
                    m_saved->setData(f, md->data(f));
            }
        }
    }
    m_pasted = text;
    cb->setText(text, QClipboard::Clipboard);

    const bool terminal = isTerminal(active);
    const unsigned backspace = keycode(XK_BackSpace);
    const unsigned ctrl = keycode(XK_Control_L);
    const unsigned shift = keycode(XK_Shift_L);
    const unsigned v = keycode(XK_v);

    QList<unsigned> presses(backspaces, backspace);
    presses << ctrl;
    if (terminal)
        presses << shift;
    presses << v;
    Q_EMIT injecting(presses);

    if (backspaces > 0) {
        // Text expansion fires on the ':' key press, usually with Shift still
        // held, which would turn our Ctrl+V into Ctrl+Shift+V. Release it.
        // (Palette clicks keep Shift on purpose: "hold Shift for terminals".)
        char keys[32];
        XQueryKeymap(m_dpy, keys);
        for (KeySym sym : {XK_Shift_L, XK_Shift_R, XK_ISO_Level3_Shift}) {
            const KeyCode kc = XKeysymToKeycode(m_dpy, sym);
            if (kc && (keys[kc / 8] & (1 << (kc % 8))))
                XTestFakeKeyEvent(m_dpy, kc, False, CurrentTime);
        }
    }
    for (int i = 0; i < backspaces; ++i) {
        XTestFakeKeyEvent(m_dpy, backspace, True, CurrentTime);
        XTestFakeKeyEvent(m_dpy, backspace, False, CurrentTime);
    }
    XFlush(m_dpy);

    auto pasteKeys = [this, ctrl, shift, v, terminal] {
        XTestFakeKeyEvent(m_dpy, ctrl, True, CurrentTime);
        if (terminal)
            XTestFakeKeyEvent(m_dpy, shift, True, CurrentTime);
        XTestFakeKeyEvent(m_dpy, v, True, CurrentTime);
        XTestFakeKeyEvent(m_dpy, v, False, CurrentTime);
        if (terminal)
            XTestFakeKeyEvent(m_dpy, shift, False, CurrentTime);
        XTestFakeKeyEvent(m_dpy, ctrl, False, CurrentTime);
        XFlush(m_dpy);
    };
    if (syncQtConnection()) {
        pasteKeys();
    } else {
        // Unknown platform plugin: give it a moment to publish the clipboard.
        QTimer::singleShot(50, this, pasteKeys);
    }

    m_restoreTimer.start();
}

void X11Output::restoreClipboard()
{
    QClipboard *cb = QGuiApplication::clipboard();
    // Only restore if nobody replaced our emoji in the meantime.
    if (cb->text(QClipboard::Clipboard) == m_pasted) {
        if (m_saved && !m_saved->formats().isEmpty()) {
            cb->setMimeData(m_saved, QClipboard::Clipboard);  // clipboard takes ownership
            m_saved = nullptr;
        } else {
            cb->clear(QClipboard::Clipboard);
        }
    }
    delete m_saved;
    m_saved = nullptr;
    m_pasted.clear();
}
