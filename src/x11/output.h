#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QTimer>

class QMimeData;
struct _XDisplay;

// Types text into other applications on X11: puts it on the clipboard and
// synthesizes Ctrl+V (Ctrl+Shift+V for terminals) with XTest, then restores
// the previous clipboard contents.
class X11Output : public QObject
{
    Q_OBJECT
public:
    explicit X11Output(QObject *parent = nullptr);
    ~X11Output() override;

    bool isAvailable() const { return m_dpy != nullptr; }

    quint32 activeWindow() const;
    bool isOwnWindow(quint32 window) const;

    // target: window to activate before pasting (0 = keep current focus).
    // backspaces: characters to erase first (used by text expansion).
    void type(const QString &text, quint32 target = 0, int backspaces = 0);

Q_SIGNALS:
    // Emitted right before synthetic key presses are sent, so the keyboard
    // monitor can tell them apart from what the user types.
    void injecting(const QList<unsigned> &keycodes);
    void finished();
    // The target window could not be activated; nothing was typed.
    void activationFailed(const QString &text);

private:
    void inject(const QString &text, quint32 target, int backspaces);
    void restoreClipboard();

    void activate(quint32 window);
    bool isTerminal(quint32 window) const;
    unsigned keycode(unsigned long keysym) const;
    quint32 windowProperty(quint32 window, const char *atom) const;

    _XDisplay *m_dpy = nullptr;
    QMimeData *m_saved = nullptr;
    QString m_pasted;
    QTimer m_restoreTimer;
};
