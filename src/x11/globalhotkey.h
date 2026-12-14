#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QKeySequence>
#include <QObject>

class QSocketNotifier;
struct _XDisplay;

// System-wide hotkeys on X11 (XGrabKey on the root window through a private
// X connection, so it works with any Qt platform plugin, dxcb included).
class GlobalHotkeys : public QObject
{
    Q_OBJECT
public:
    explicit GlobalHotkeys(QObject *parent = nullptr);
    ~GlobalHotkeys() override;

    bool isAvailable() const { return m_dpy != nullptr; }

    // Replaces the hotkey registered under `id`. Returns false if the key
    // could not be grabbed (e.g. already used by another application).
    bool set(int id, const QKeySequence &sequence);

Q_SIGNALS:
    void activated(int id);

private:
    struct Grab {
        unsigned keycode = 0;
        unsigned mods = 0;
        QElapsedTimer last;
    };

    void processEvents();
    bool grab(unsigned keycode, unsigned mods);
    void ungrab(unsigned keycode, unsigned mods);

    _XDisplay *m_dpy = nullptr;
    QSocketNotifier *m_notifier = nullptr;
    QHash<int, Grab> m_grabs;
};
