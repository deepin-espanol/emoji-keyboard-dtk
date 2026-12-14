#include "globalhotkey.h"

#include <QGuiApplication>
#include <QSocketNotifier>

#include <X11/Xlib.h>
#include <X11/keysym.h>

static constexpr unsigned RelevantMods = ShiftMask | ControlMask | Mod1Mask | Mod4Mask;
// NumLock (Mod2) and CapsLock must not prevent the hotkey from firing.
static const unsigned LockVariants[] = {0, LockMask, Mod2Mask, LockMask | Mod2Mask};

static bool s_grabFailed = false;
static int grabErrorHandler(Display *, XErrorEvent *e)
{
    if (e->error_code == BadAccess)
        s_grabFailed = true;
    return 0;
}

static KeySym qtKeyToKeysym(int key)
{
    if (key >= Qt::Key_A && key <= Qt::Key_Z)
        return XK_a + (key - Qt::Key_A);
    if (key >= Qt::Key_0 && key <= Qt::Key_9)
        return XK_0 + (key - Qt::Key_0);
    if (key >= Qt::Key_F1 && key <= Qt::Key_F35)
        return XK_F1 + (key - Qt::Key_F1);
    switch (key) {
    case Qt::Key_Space: return XK_space;
    case Qt::Key_Return: return XK_Return;
    case Qt::Key_Enter: return XK_KP_Enter;
    case Qt::Key_Escape: return XK_Escape;
    case Qt::Key_Tab: return XK_Tab;
    case Qt::Key_Backspace: return XK_BackSpace;
    case Qt::Key_Insert: return XK_Insert;
    case Qt::Key_Delete: return XK_Delete;
    case Qt::Key_Home: return XK_Home;
    case Qt::Key_End: return XK_End;
    case Qt::Key_PageUp: return XK_Prior;
    case Qt::Key_PageDown: return XK_Next;
    case Qt::Key_Left: return XK_Left;
    case Qt::Key_Right: return XK_Right;
    case Qt::Key_Up: return XK_Up;
    case Qt::Key_Down: return XK_Down;
    case Qt::Key_Print: return XK_Print;
    case Qt::Key_Pause: return XK_Pause;
    default: break;
    }
    // Remaining printable ASCII (punctuation) maps 1:1 onto Latin-1 keysyms.
    if (key > 0x20 && key < 0x7f)
        return KeySym(key);
    return NoSymbol;
}

GlobalHotkeys::GlobalHotkeys(QObject *parent)
    : QObject(parent)
{
    const QString platform = QGuiApplication::platformName();
    if (platform != QLatin1String("xcb") && platform != QLatin1String("dxcb"))
        return;
    m_dpy = XOpenDisplay(nullptr);
    if (!m_dpy)
        return;
    m_notifier = new QSocketNotifier(ConnectionNumber(m_dpy), QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, &GlobalHotkeys::processEvents);
}

GlobalHotkeys::~GlobalHotkeys()
{
    if (!m_dpy)
        return;
    for (const Grab &g : std::as_const(m_grabs))
        ungrab(g.keycode, g.mods);
    XCloseDisplay(m_dpy);
}

bool GlobalHotkeys::grab(unsigned keycode, unsigned mods)
{
    XSync(m_dpy, False);
    s_grabFailed = false;
    auto oldHandler = XSetErrorHandler(grabErrorHandler);
    const Window root = DefaultRootWindow(m_dpy);
    for (unsigned lock : LockVariants)
        XGrabKey(m_dpy, int(keycode), mods | lock, root, True, GrabModeAsync, GrabModeAsync);
    XSync(m_dpy, False);
    XSetErrorHandler(oldHandler);
    if (s_grabFailed)
        ungrab(keycode, mods);
    return !s_grabFailed;
}

void GlobalHotkeys::ungrab(unsigned keycode, unsigned mods)
{
    const Window root = DefaultRootWindow(m_dpy);
    for (unsigned lock : LockVariants)
        XUngrabKey(m_dpy, int(keycode), mods | lock, root);
    XFlush(m_dpy);
}

bool GlobalHotkeys::set(int id, const QKeySequence &sequence)
{
    if (!m_dpy)
        return false;
    auto it = m_grabs.find(id);
    if (it != m_grabs.end()) {
        ungrab(it->keycode, it->mods);
        m_grabs.erase(it);
    }
    if (sequence.isEmpty())
        return true;

    const QKeyCombination combo = sequence[0];
    const KeySym sym = qtKeyToKeysym(combo.key());
    const KeyCode keycode = sym == NoSymbol ? 0 : XKeysymToKeycode(m_dpy, sym);
    if (!keycode)
        return false;

    unsigned mods = 0;
    const Qt::KeyboardModifiers qm = combo.keyboardModifiers();
    if (qm & Qt::ShiftModifier) mods |= ShiftMask;
    if (qm & Qt::ControlModifier) mods |= ControlMask;
    if (qm & Qt::AltModifier) mods |= Mod1Mask;
    if (qm & Qt::MetaModifier) mods |= Mod4Mask;

    if (!grab(keycode, mods))
        return false;
    Grab g;
    g.keycode = keycode;
    g.mods = mods;
    m_grabs.insert(id, g);
    return true;
}

void GlobalHotkeys::processEvents()
{
    while (XPending(m_dpy)) {
        XEvent ev;
        XNextEvent(m_dpy, &ev);
        if (ev.type != KeyPress)
            continue;
        const unsigned mods = ev.xkey.state & RelevantMods;
        for (auto it = m_grabs.begin(); it != m_grabs.end(); ++it) {
            if (it->keycode != ev.xkey.keycode || it->mods != mods)
                continue;
            // Holding the keys down auto-repeats: fire once.
            if (it->last.isValid() && it->last.elapsed() < 350) {
                it->last.restart();
                break;
            }
            it->last.restart();
            Q_EMIT activated(it.key());
            break;
        }
    }
}
