#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QQueue>
#include <QObject>
#include <QString>

class KeyboardMonitor;
class X11Output;

// Replaces ":shortcode:" as soon as the closing colon is typed, and emoticons
// such as ":)" or "<3" when they are followed by a space.
class TextExpander : public QObject
{
    Q_OBJECT
public:
    TextExpander(X11Output *output, QObject *parent = nullptr);
    ~TextExpander() override;

    void setEnabled(bool enabled);

Q_SIGNALS:
    void expanded(int emojiIndex);

private:
    void onKey(unsigned keycode, int kind, const QString &text);
    void onText(const QString &text);
    void trigger(int emojiIndex, int typedLength, const QString &suffix);

    X11Output *m_output;
    KeyboardMonitor *m_monitor;
    QString m_buffer;
    QQueue<unsigned> m_synthetic;  // keys we are about to inject ourselves
    QElapsedTimer m_syntheticAge;
    QHash<QString, int> m_codes;
    QHash<QString, int> m_emoticons;
    int m_maxCode = 0;
    int m_maxEmoticon = 0;
};
