#include "textexpander.h"

#include "emojidata.h"
#include "settings.h"
#include "x11/keyboardmonitor.h"
#include "x11/output.h"

#include <QApplication>

static constexpr int MaxBuffer = 64;

TextExpander::TextExpander(X11Output *output, QObject *parent)
    : QObject(parent)
    , m_output(output)
    , m_monitor(new KeyboardMonitor(this))
{
    const EmojiData &data = EmojiData::instance();
    for (int i = 0; i < data.count(); ++i) {
        const Emoji &e = data.at(i);
        m_codes.insert(e.shortName, i);
        m_maxCode = qMax(m_maxCode, int(e.shortName.size()));
        if (!e.shortText.isEmpty()) {
            m_emoticons.insert(e.shortText, i);
            m_maxEmoticon = qMax(m_maxEmoticon, int(e.shortText.size()));
        }
    }

    connect(m_monitor, &KeyboardMonitor::keyPressed, this,
            [this](unsigned keycode, KeyboardMonitor::KeyKind kind, const QString &text) { onKey(keycode, kind, text); });
    connect(m_monitor, &KeyboardMonitor::mouseClicked, this, [this] { m_buffer.clear(); });
    connect(m_output, &X11Output::injecting, this, [this](const QList<unsigned> &keycodes) {
        for (unsigned k : keycodes)
            m_synthetic.enqueue(k);
        m_syntheticAge.start();
    });
}

TextExpander::~TextExpander()
{
    m_monitor->stop();
}

void TextExpander::setEnabled(bool enabled)
{
    m_buffer.clear();
    m_synthetic.clear();
    if (enabled && m_output->isAvailable()) {
        if (!m_monitor->isRunning())
            m_monitor->start();
    } else {
        m_monitor->stop();
    }
}

void TextExpander::onKey(unsigned keycode, int kind, const QString &text)
{
    // Skip the keys we injected ourselves (backspaces and Ctrl+V).
    if (!m_synthetic.isEmpty() && m_syntheticAge.elapsed() > 2000)
        m_synthetic.clear();  // never arrived: do not swallow real keys
    if (!m_synthetic.isEmpty() && m_synthetic.head() == keycode) {
        m_synthetic.dequeue();
        return;
    }
    // Typing inside our own window (e.g. the search field) is not expanded.
    if (QApplication::activeWindow()) {
        m_buffer.clear();
        return;
    }

    switch (kind) {
    case KeyboardMonitor::Text:
        onText(text);
        break;
    case KeyboardMonitor::Backspace:
        if (!m_buffer.isEmpty())
            m_buffer.chop(1);
        break;
    case KeyboardMonitor::Modifier:
        break;
    default:
        m_buffer.clear();
        break;
    }
}

void TextExpander::onText(const QString &text)
{
    m_buffer += text;
    if (m_buffer.size() > MaxBuffer)
        m_buffer.remove(0, m_buffer.size() - MaxBuffer);

    if (text == QLatin1String(":")) {
        for (int len = qMin(m_maxCode, int(m_buffer.size())); len >= 3; --len) {
            const auto it = m_codes.constFind(m_buffer.right(len));
            if (it != m_codes.constEnd()) {
                trigger(*it, len, QString());
                return;
            }
        }
    } else if (text == QLatin1String(" ")) {
        const QString before = m_buffer.chopped(1);
        for (int len = qMin(m_maxEmoticon, int(before.size())); len >= 2; --len) {
            const auto it = m_emoticons.constFind(before.right(len));
            if (it == m_emoticons.constEnd())
                continue;
            // The emoticon must start a word: "(note 8)" is not a smiley.
            if (before.size() > len && !before.at(before.size() - len - 1).isSpace())
                continue;
            trigger(*it, len + 1, QStringLiteral(" "));
            return;
        }
    }
}

void TextExpander::trigger(int emojiIndex, int typedLength, const QString &suffix)
{
    m_buffer.clear();
    const int tone = SkinTone::indexOf(Settings::instance()->prefs().skinTone);
    m_output->type(EmojiData::instance().at(emojiIndex).variant(tone).text + suffix, 0, typedLength);
    Q_EMIT expanded(emojiIndex);
}
