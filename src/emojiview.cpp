#include "emojiview.h"

#include "emojidata.h"
#include "settings.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QKeyEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmapCache>
#include <QSvgRenderer>

static constexpr int CellSize = 44;
static constexpr int IconSize = 32;

namespace EmojiImages {

QString emojiRoot()
{
    static const QString root = [] {
        QStringList candidates;
        const QString env = qEnvironmentVariable("EMOJI_KEYBOARD_DATA");
        if (!env.isEmpty())
            candidates << env;
        candidates << QCoreApplication::applicationDirPath() + QStringLiteral("/../share/emoji-keyboard-dtk")
                   << QStringLiteral(APP_DATA_DIR)
                   << QStringLiteral(APP_SOURCE_DATA_DIR);
        for (const QString &c : std::as_const(candidates)) {
            const QString dir = QDir::cleanPath(c + QStringLiteral("/emoji"));
            if (QFileInfo(dir).isDir())
                return dir;
        }
        return QString();
    }();
    return root;
}

QStringList availableThemes()
{
    static const QStringList known{QStringLiteral("blobmoji"), QStringLiteral("emojitwo"),
                                   QStringLiteral("noto-emoji"), QStringLiteral("openmoji"),
                                   QStringLiteral("twemoji")};
    QStringList result;
    for (const QString &t : known) {
        if (QFileInfo(emojiRoot() + QLatin1Char('/') + t).isDir())
            result << t;
    }
    result << QStringLiteral("system");
    return result;
}

QString themeDisplayName(const QString &theme)
{
    if (theme == QLatin1String("blobmoji")) return QStringLiteral("Blobmoji");
    if (theme == QLatin1String("emojitwo")) return QStringLiteral("Emoji Two");
    if (theme == QLatin1String("noto-emoji")) return QStringLiteral("Noto Emoji");
    if (theme == QLatin1String("openmoji")) return QStringLiteral("OpenMoji");
    if (theme == QLatin1String("twemoji")) return QStringLiteral("Twemoji");
    return QCoreApplication::translate("EmojiImages", "System font");
}

static QPixmap renderGlyph(const QString &text, int px)
{
    QPixmap pm(px, px);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    QFont f(QStringLiteral("Noto Color Emoji"));
    f.setPixelSize(int(px * 0.8));
    p.setFont(f);
    p.drawText(QRect(0, 0, px, px), Qt::AlignCenter, text);
    return pm;
}

QPixmap pixmap(const QString &theme, const Emoji &emoji, int tone, int size, qreal dpr)
{
    const EmojiVariant &v = emoji.variant(tone);
    const int px = qRound(size * dpr);
    const QString key = QStringLiteral("emoji/%1/%2/%3").arg(theme, v.image).arg(px);

    QPixmap pm;
    if (QPixmapCache::find(key, &pm))
        return pm;

    QString file = emojiRoot() + QLatin1Char('/') + theme + QLatin1Char('/') + v.image;
    if (theme != QLatin1String("system") && !QFileInfo::exists(file)) {
        // Some themes lack a few skin-tone variants: fall back to the base image.
        file = emojiRoot() + QLatin1Char('/') + theme + QLatin1Char('/') + emoji.tones[0].image;
    }

    QSvgRenderer renderer;
    if (theme != QLatin1String("system") && QFileInfo::exists(file) && renderer.load(file)) {
        QImage img(px, px, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing);
        QSizeF s = renderer.defaultSize();
        s.scale(px, px, Qt::KeepAspectRatio);
        renderer.render(&p, QRectF((px - s.width()) / 2, (px - s.height()) / 2, s.width(), s.height()));
        p.end();
        pm = QPixmap::fromImage(img);
    } else {
        pm = renderGlyph(v.text, px);
    }
    pm.setDevicePixelRatio(dpr);
    QPixmapCache::insert(key, pm);
    return pm;
}

} // namespace EmojiImages

// ---------------------------------------------------------------- EmojiModel

EmojiModel::EmojiModel(QObject *parent)
    : QAbstractListModel(parent)
{
    // Theme / skin tone changes only need a repaint.
    connect(Settings::instance(), &Settings::changed, this, [this](const Preferences &o, const Preferences &n) {
        if (o.emojiTheme != n.emojiTheme || o.skinTone != n.skinTone) {
            if (!m_items.isEmpty())
                Q_EMIT dataChanged(index(0), index(m_items.size() - 1));
        }
    });
}

void EmojiModel::setEmoji(const QList<int> &indexes)
{
    beginResetModel();
    m_items = indexes;
    endResetModel();
}

int EmojiModel::emojiAt(int row) const
{
    return row >= 0 && row < m_items.size() ? m_items.at(row) : -1;
}

int EmojiModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_items.size();
}

QVariant EmojiModel::data(const QModelIndex &index, int role) const
{
    const int idx = emojiAt(index.row());
    if (idx < 0)
        return {};
    const Emoji &e = EmojiData::instance().at(idx);
    switch (role) {
    case Qt::DisplayRole:
        return e.variant(SkinTone::indexOf(Settings::instance()->prefs().skinTone)).text;
    case Qt::ToolTipRole: {
        QString tip = QStringLiteral("<b>%1</b>").arg(e.shortName.toHtmlEscaped());
        if (!e.shortText.isEmpty())
            tip += QStringLiteral("&nbsp;&nbsp;%1").arg(e.shortText.toHtmlEscaped());
        tip += QStringLiteral("<br/>%1").arg(e.name.toHtmlEscaped());
        return tip;
    }
    case Qt::AccessibleTextRole:
        return e.name;
    case EmojiIndexRole:
        return idx;
    }
    return {};
}

// ------------------------------------------------------------- EmojiDelegate

void EmojiDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    const int idx = index.data(EmojiModel::EmojiIndexRole).toInt();
    const Preferences &prefs = Settings::instance()->prefs();

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    const QRectF cell = QRectF(option.rect).adjusted(2, 2, -2, -2);
    const bool selected = option.state & QStyle::State_Selected;
    const bool hovered = option.state & QStyle::State_MouseOver;
    if (selected || hovered) {
        QColor bg = option.palette.highlight().color();
        bg.setAlphaF(selected ? 0.35 : 0.18);
        QPainterPath path;
        path.addRoundedRect(cell, 8, 8);
        painter->fillPath(path, bg);
    }

    const qreal dpr = painter->device() ? painter->device()->devicePixelRatioF() : 1.0;
    const QPixmap pm = EmojiImages::pixmap(prefs.emojiTheme, EmojiData::instance().at(idx),
                                           SkinTone::indexOf(prefs.skinTone), IconSize, dpr);
    const QPoint topLeft(option.rect.x() + (option.rect.width() - IconSize) / 2,
                         option.rect.y() + (option.rect.height() - IconSize) / 2);
    painter->drawPixmap(topLeft, pm);
    painter->restore();
}

QSize EmojiDelegate::sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const
{
    return {CellSize, CellSize};
}

// ----------------------------------------------------------------- EmojiView

EmojiView::EmojiView(QWidget *parent)
    : QListView(parent)
    , m_model(new EmojiModel(this))
{
    setModel(m_model);
    setItemDelegate(new EmojiDelegate(this));
    setViewMode(QListView::IconMode);
    setFlow(QListView::LeftToRight);
    setWrapping(true);
    setResizeMode(QListView::Adjust);
    setMovement(QListView::Static);
    setUniformItemSizes(true);
    setGridSize({CellSize, CellSize});
    setSpacing(0);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setDragEnabled(false);
    setMouseTracking(true);
    setFrameShape(QFrame::NoFrame);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    viewport()->setAttribute(Qt::WA_Hover);
    viewport()->setAutoFillBackground(false);

    connect(this, &QListView::clicked, this, [this](const QModelIndex &i) {
        setCurrentIndex(i);
        activateCurrent();
    });
}

void EmojiView::setEmoji(const QList<int> &indexes)
{
    m_model->setEmoji(indexes);
    scrollToTop();
}

void EmojiView::activateCurrent()
{
    QModelIndex i = currentIndex();
    if (!i.isValid() && m_model->rowCount() > 0)
        i = m_model->index(0);
    const int idx = m_model->emojiAt(i.row());
    if (idx >= 0)
        Q_EMIT emojiActivated(idx);
}

void EmojiView::moveCurrent(int delta)
{
    const int rows = m_model->rowCount();
    if (rows == 0)
        return;
    const int cur = currentIndex().isValid() ? currentIndex().row() : (delta > 0 ? -1 : rows);
    const int next = qBound(0, cur + delta, rows - 1);
    setCurrentIndex(m_model->index(next));
    scrollTo(currentIndex());
}

void EmojiView::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
    case Qt::Key_Return:
    case Qt::Key_Enter:
    case Qt::Key_Space:
        activateCurrent();
        event->accept();
        return;
    default:
        QListView::keyPressEvent(event);
    }
}
