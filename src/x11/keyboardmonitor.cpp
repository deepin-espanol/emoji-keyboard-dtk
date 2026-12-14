#include "keyboardmonitor.h"

#include <QDebug>

#include <X11/XKBlib.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/record.h>
#include <X11/keysym.h>
#include <xkbcommon/xkbcommon.h>

#include <poll.h>

static void recordCallback(XPointer closure, XRecordInterceptData *data)
{
    if (data->category == XRecordFromServer && data->data_len > 0) {
        const auto *raw = reinterpret_cast<const unsigned char *>(data->data);
        reinterpret_cast<KeyboardMonitor *>(closure)->handleEvent(raw[0] & 0x7f, raw[1]);
    }
    XRecordFreeData(data);
}

KeyboardMonitor::KeyboardMonitor(QObject *parent)
    : QThread(parent)
{
}

KeyboardMonitor::~KeyboardMonitor()
{
    stop();
}

void KeyboardMonitor::stop()
{
    m_stop = true;
    wait();
    m_stop = false;
}

void KeyboardMonitor::run()
{
    m_shift = m_ctrl = m_alt = m_super = m_altGr = false;

    Display *ctrl = XOpenDisplay(nullptr);
    Display *data = XOpenDisplay(nullptr);
    m_query = XOpenDisplay(nullptr);
    int major = 0, minor = 0;
    if (!ctrl || !data || !m_query || !XRecordQueryVersion(ctrl, &major, &minor)) {
        qWarning() << "X RECORD extension not available, text expansion disabled";
        for (Display *d : {ctrl, data, m_query}) {
            if (d)
                XCloseDisplay(d);
        }
        m_query = nullptr;
        Q_EMIT unavailable();
        return;
    }

    XRecordClientSpec clients = XRecordAllClients;
    XRecordRange *range = XRecordAllocRange();
    range->device_events.first = KeyPress;
    range->device_events.last = ButtonPress;
    const XRecordContext context = XRecordCreateContext(ctrl, 0, &clients, 1, &range, 1);
    XFree(range);
    XSync(ctrl, False);

    if (context && XRecordEnableContextAsync(data, context, recordCallback, reinterpret_cast<XPointer>(this))) {
        pollfd pfd{ConnectionNumber(data), POLLIN, 0};
        while (!m_stop) {
            XRecordProcessReplies(data);
            pfd.revents = 0;
            poll(&pfd, 1, 200);
        }
        XRecordDisableContext(ctrl, context);
        XSync(ctrl, False);
        XRecordProcessReplies(data);
    }
    if (context)
        XRecordFreeContext(ctrl, context);

    XCloseDisplay(m_query);
    XCloseDisplay(data);
    XCloseDisplay(ctrl);
    m_query = nullptr;
}

void KeyboardMonitor::handleEvent(int type, unsigned keycode)
{
    if (type == ButtonPress) {
        Q_EMIT mouseClicked();  // the user probably moved the text cursor
        return;
    }
    if (type != KeyPress && type != KeyRelease)
        return;

    const KeySym base = XkbKeycodeToKeysym(m_query, KeyCode(keycode), 0, 0);
    const bool pressed = type == KeyPress;
    bool modifier = true;
    switch (base) {
    case XK_Shift_L: case XK_Shift_R: m_shift = pressed; break;
    case XK_Control_L: case XK_Control_R: m_ctrl = pressed; break;
    case XK_Alt_L: case XK_Alt_R: case XK_Meta_L: case XK_Meta_R: m_alt = pressed; break;
    case XK_Super_L: case XK_Super_R: case XK_Hyper_L: case XK_Hyper_R: m_super = pressed; break;
    case XK_ISO_Level3_Shift: case XK_Mode_switch: m_altGr = pressed; break;
    default: modifier = false; break;
    }
    if (!pressed)
        return;
    if (modifier) {
        Q_EMIT keyPressed(keycode, Modifier, QString());
        return;
    }
    if (m_ctrl || m_alt || m_super) {
        Q_EMIT keyPressed(keycode, Shortcut, QString());
        return;
    }

    // Translate with the current layout group and lock state.
    XkbStateRec state{};
    XkbGetState(m_query, XkbUseCoreKbd, &state);
    unsigned mods = state.locked_mods;
    if (m_shift)
        mods |= ShiftMask;
    if (m_altGr)
        mods |= XkbKeysymToModifiers(m_query, XK_ISO_Level3_Shift);

    XKeyEvent ev{};
    ev.type = KeyPress;
    ev.display = m_query;
    ev.keycode = keycode;
    ev.state = XkbBuildCoreState(mods, state.group);
    char buf[16];
    KeySym sym = NoSymbol;
    XLookupString(&ev, buf, sizeof buf, &sym, nullptr);

    if (IsModifierKey(sym) || sym == XK_Caps_Lock || sym == XK_Num_Lock
        || (sym >= XK_dead_grave && sym <= XK_dead_greek)) {  // dead keys type on the next press
        Q_EMIT keyPressed(keycode, Modifier, QString());
        return;
    }
    if (sym == XK_BackSpace) {
        Q_EMIT keyPressed(keycode, Backspace, QString());
        return;
    }
    const uint32_t ucs = xkb_keysym_to_utf32(sym);
    if (ucs >= 0x20 && ucs != 0x7f) {
        const char32_t c = ucs;
        Q_EMIT keyPressed(keycode, Text, QString::fromUcs4(&c, 1));
        return;
    }
    Q_EMIT keyPressed(keycode, Other, QString());
}
