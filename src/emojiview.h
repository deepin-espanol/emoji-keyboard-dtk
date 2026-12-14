#pragma once

#include <QAbstractListModel>
#include <QListView>
#include <QPixmap>
#include <QStyledItemDelegate>

struct Emoji;

namespace EmojiImages {
// Directory that contains one folder per emoji theme (blobmoji, twemoji, ...).
QString emojiRoot();
QStringList availableThemes();
QString themeDisplayName(const QString &theme);
// Renders the emoji with the given theme; falls back to the system emoji font.
QPixmap pixmap(const QString &theme, const Emoji &emoji, int tone, int size, qreal dpr);
}

class EmojiModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Roles { EmojiIndexRole = Qt::UserRole + 1 };

    explicit EmojiModel(QObject *parent = nullptr);

    void setEmoji(const QList<int> &indexes);
    int emojiAt(int row) const;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;

private:
    QList<int> m_items;
};

class EmojiDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;
};

// Grid of emoji. Click, Enter or Space activates the current emoji.
class EmojiView : public QListView
{
    Q_OBJECT
public:
    explicit EmojiView(QWidget *parent = nullptr);

    EmojiModel *emojiModel() const { return m_model; }
    void setEmoji(const QList<int> &indexes);
    void activateCurrent();
    void moveCurrent(int delta);

Q_SIGNALS:
    void emojiActivated(int emojiIndex);

protected:
    void keyPressEvent(QKeyEvent *event) override;

private:
    EmojiModel *m_model;
};
