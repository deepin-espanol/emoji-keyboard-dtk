#pragma once

#include <QString>
#include <QThread>

#include <atomic>

struct _XDisplay;

// Watches global keyboard input with the X RECORD extension (read only, no
// grabs) and reports what the user types in any application.
class KeyboardMonitor : public QThread
{
    Q_OBJECT
public:
    explicit KeyboardMonitor(QObject *parent = nullptr);
    ~KeyboardMonitor() override;

    void stop();

    enum KeyKind {
        Text,       // produces `text`
        Backspace,
        Modifier,   // Shift, Ctrl, locks, dead keys...: no effect on its own
        Shortcut,   // pressed with Ctrl/Alt/Super
        Other,      // Enter, Tab, arrows, Escape...: the text cursor may have moved
    };
    Q_ENUM(KeyKind)

    // Called from the X RECORD callback (worker thread).
    void handleEvent(int type, unsigned keycode);

Q_SIGNALS:
    void keyPressed(unsigned keycode, KeyboardMonitor::KeyKind kind, const QString &text);
    void mouseClicked();
    void unavailable();

protected:
    void run() override;

private:
    std::atomic_bool m_stop{false};
    _XDisplay *m_query = nullptr;
    bool m_shift = false;
    bool m_ctrl = false;
    bool m_alt = false;
    bool m_super = false;
    bool m_altGr = false;
};
