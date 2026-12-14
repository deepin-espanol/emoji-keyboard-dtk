#include "mainwindow.h"

#include "emojidata.h"
#include "emojiview.h"
#include "recentstore.h"
#include "settings.h"
#include "settingspage.h"
#include "x11/output.h"

#include <DTitlebar>

#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QCursor>
#include <QKeyEvent>
#include <QMenu>
#include <QPainter>
#include <QScreen>
#include <QShortcut>
#include <QSvgRenderer>
#include <QVBoxLayout>

DWIDGET_USE_NAMESPACE

// Category names come from categories.json; listed here for translation.
[[maybe_unused]] static const char *const CategoryNames[] = {
    QT_TRANSLATE_NOOP("Category", "Recent"),     QT_TRANSLATE_NOOP("Category", "People"),
    QT_TRANSLATE_NOOP("Category", "Nature"),     QT_TRANSLATE_NOOP("Category", "Food"),
    QT_TRANSLATE_NOOP("Category", "Travel"),     QT_TRANSLATE_NOOP("Category", "Activities"),
    QT_TRANSLATE_NOOP("Category", "Objects"),    QT_TRANSLATE_NOOP("Category", "Symbols"),
    QT_TRANSLATE_NOOP("Category", "Flags"),
};

static QString categoryLabel(const QString &name)
{
    return QCoreApplication::translate("Category", name.toUtf8().constData());
}

// The category SVGs are black glyphs: tint them to match the current palette.
static QPixmap tintedIcon(const QString &file, const QColor &color, int size, qreal dpr)
{
    const int px = qRound(size * dpr);
    QImage img(px, px, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    QSvgRenderer(QStringLiteral(":/categories/") + file).render(&p);
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    p.fillRect(img.rect(), color);
    p.end();
    QPixmap pm = QPixmap::fromImage(img);
    pm.setDevicePixelRatio(dpr);
    return pm;
}

MainWindow::MainWindow(X11Output *output, QWidget *parent)
    : DMainWindow(parent)
    , m_output(output)
    , m_stack(new QStackedWidget)
    , m_tabs(new DButtonBox)
    , m_paletteView(new EmojiView)
    , m_search(new DSearchEdit)
    , m_searchView(new EmojiView)
    , m_settings(new SettingsPage)
    , m_backButton(new DIconButton(QStyle::SP_ArrowBack))
    , m_searchButton(new DIconButton)
{
    setWindowTitle(tr("Emoji Keyboard"));
    setWindowIcon(QIcon(QStringLiteral(":/icons/icon.svg")));
    setWindowFlag(Qt::WindowStaysOnTopHint);
    setWindowFlag(Qt::WindowMaximizeButtonHint, false);
    setMinimumSize(420, 320);
    resize(520, 440);

    // ---- title bar
    DTitlebar *bar = titlebar();
    bar->setIcon(windowIcon());
    bar->setTitle(QString());
    bar->setSwitchThemeMenuVisible(false);  // the app theme lives in Preferences
    bar->setQuitMenuVisible(false);          // closing only hides; Quit is explicit
    m_backButton->setToolTip(tr("Back"));
    m_backButton->setFlat(true);
    m_searchButton->setIcon(QIcon::fromTheme(QStringLiteral("search"), QIcon::fromTheme(QStringLiteral("edit-find"))));
    m_searchButton->setToolTip(tr("Search"));
    m_searchButton->setCheckable(true);
    m_searchButton->setFlat(true);
    bar->addWidget(m_backButton, Qt::AlignLeft);
    bar->addWidget(m_searchButton, Qt::AlignLeft);

    auto *menu = new QMenu(this);
    menu->addAction(tr("Preferences"), this, &MainWindow::showSettings);
    menu->addAction(tr("Quit"), this, &MainWindow::quitRequested);
    bar->setMenu(menu);

    connect(m_backButton, &DIconButton::clicked, this, &MainWindow::goBack);
    connect(m_searchButton, &DIconButton::clicked, this, [this] {
        if (m_stack->currentIndex() == SearchPage)
            goBack();
        else
            showPage(SearchPage);
    });

    // ---- palette page
    auto *palettePage = new QWidget;
    auto *pl = new QVBoxLayout(palettePage);
    pl->setContentsMargins(8, 4, 8, 0);
    pl->setSpacing(6);
    QList<DButtonBoxButton *> buttons;
    for (int i = 0; i < EmojiData::instance().categories().size(); ++i)
        buttons << new DButtonBoxButton(QIcon(), QString());
    m_tabs->setButtonList(buttons, true);
    for (int i = 0; i < buttons.size(); ++i) {
        m_tabs->setId(buttons.at(i), i);
        buttons.at(i)->setIconSize({20, 20});
        buttons.at(i)->setFocusPolicy(Qt::NoFocus);
        buttons.at(i)->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }
    connect(m_tabs, &DButtonBox::buttonClicked, this, [this](QAbstractButton *b) { setCategory(m_tabs->id(b)); });
    pl->addWidget(m_tabs);
    pl->addWidget(m_paletteView, 1);

    // ---- search page
    auto *searchPage = new QWidget;
    auto *sl = new QVBoxLayout(searchPage);
    sl->setContentsMargins(8, 4, 8, 0);
    sl->setSpacing(6);
    m_search->setPlaceholderText(tr("Search by name, :short_code: or emoticon"));
    m_search->lineEdit()->installEventFilter(this);
    m_searchView->setFocusPolicy(Qt::NoFocus);  // keyboard stays in the search field
    connect(m_search, &DSearchEdit::textChanged, this, &MainWindow::runSearch);
    sl->addWidget(m_search);
    sl->addWidget(m_searchView, 1);

    m_stack->addWidget(palettePage);
    m_stack->addWidget(searchPage);
    m_stack->addWidget(m_settings);
    setCentralWidget(m_stack);

    connect(m_paletteView, &EmojiView::emojiActivated, this, &MainWindow::onEmojiActivated);
    connect(m_searchView, &EmojiView::emojiActivated, this, &MainWindow::onEmojiActivated);
    connect(m_settings, &SettingsPage::saved, this, [this] {
        notify(tr("Preferences saved"));
        goBack();
    });
    connect(m_settings, &SettingsPage::cancelled, this, &MainWindow::goBack);
    connect(Settings::instance(), &Settings::changed, this, [this](const Preferences &o, const Preferences &n) {
        if (o.compact != n.compact)
            refreshCategoryButtons();
    });
    connect(m_output, &X11Output::activationFailed, this, [this](const QString &text) {
        // Fallback used by the original app: hide so focus returns, paste, show again.
        hide();
        QTimer::singleShot(150, this, [this, text] {
            m_output->type(text);
            connect(m_output, &X11Output::finished, this, [this] {
                setAttribute(Qt::WA_ShowWithoutActivating, true);
                show();
                setAttribute(Qt::WA_ShowWithoutActivating, false);
            }, Qt::SingleShotConnection);
        });
    });

    auto *esc = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    connect(esc, &QShortcut::activated, this, &QWidget::hide);

    m_activeWindowTimer.setInterval(300);
    connect(&m_activeWindowTimer, &QTimer::timeout, this, &MainWindow::trackActiveWindow);

    refreshCategoryButtons();
    setCategory(RecentStore::instance()->items().isEmpty() ? 1 : 0);
    showPage(PalettePage);
}

void MainWindow::refreshCategoryButtons()
{
    const bool compact = Settings::instance()->prefs().compact;
    const QColor normal = palette().color(QPalette::ButtonText);
    const QColor checked = palette().color(QPalette::HighlightedText);
    const qreal dpr = devicePixelRatioF();
    const auto &cats = EmojiData::instance().categories();
    for (int i = 0; i < cats.size(); ++i) {
        auto *b = qobject_cast<DButtonBoxButton *>(m_tabs->button(i));
        if (!b)
            continue;
        QIcon icon;
        icon.addPixmap(tintedIcon(cats.at(i).icon, normal, 20, dpr), QIcon::Normal, QIcon::Off);
        icon.addPixmap(tintedIcon(cats.at(i).icon, checked, 20, dpr), QIcon::Normal, QIcon::On);
        b->setIcon(icon);
        b->setText(compact ? QString() : categoryLabel(cats.at(i).name));
        b->setToolTip(categoryLabel(cats.at(i).name));
    }
    // Labelled tabs need more room than the compact palette.
    m_tabs->adjustSize();
    setMinimumWidth(compact ? 420 : qMax(420, m_tabs->sizeHint().width() + 24));
}

void MainWindow::setCategory(int index)
{
    const auto &cats = EmojiData::instance().categories();
    if (index < 0 || index >= cats.size())
        return;
    m_category = index;
    if (QAbstractButton *b = m_tabs->button(index))
        b->setChecked(true);
    // Index 0 is "Recent".
    m_paletteView->setEmoji(index == 0 ? RecentStore::instance()->items()
                                       : EmojiData::instance().emojiIn(cats.at(index).name));
}

void MainWindow::runSearch()
{
    const QString q = m_search->text();
    m_searchView->setEmoji(q.trimmed().isEmpty() ? RecentStore::instance()->items() : EmojiData::instance().search(q));
    if (m_searchView->emojiModel()->rowCount() > 0)
        m_searchView->setCurrentIndex(m_searchView->emojiModel()->index(0));
}

void MainWindow::showPage(Page page)
{
    const int current = m_stack->currentIndex();
    if (current != page && page == SettingsPage_)
        m_previousPage = Page(current);

    m_stack->setCurrentIndex(page);
    m_backButton->setVisible(page != PalettePage);
    m_searchButton->setChecked(page == SearchPage);

    switch (page) {
    case PalettePage:
        if (m_category == 0)
            setCategory(0);  // refresh recents
        m_paletteView->setFocus();
        break;
    case SearchPage:
        m_search->clear();
        runSearch();
        m_search->lineEdit()->setFocus();
        break;
    case SettingsPage_:
        m_settings->reload();
        break;
    }
}

void MainWindow::goBack()
{
    if (m_stack->currentIndex() == SettingsPage_ && m_previousPage != SettingsPage_)
        showPage(m_previousPage);
    else
        showPage(PalettePage);
}

void MainWindow::trackActiveWindow()
{
    if (!isVisible()) {
        m_activeWindowTimer.stop();
        return;
    }
    const quint32 w = m_output->activeWindow();
    if (w && !m_output->isOwnWindow(w))
        m_targetWindow = w;
}

void MainWindow::present()
{
    // Remember who had the focus before we take it: emoji are typed there.
    const quint32 w = m_output->activeWindow();
    if (w && !m_output->isOwnWindow(w))
        m_targetWindow = w;

    if (!m_positioned) {
        QScreen *screen = QGuiApplication::screenAt(QCursor::pos());
        if (!screen)
            screen = QGuiApplication::primaryScreen();
        QRect r = frameGeometry();
        r.moveCenter(screen->availableGeometry().center());
        move(r.topLeft());
        m_positioned = true;
    }
    setAttribute(Qt::WA_ShowWithoutActivating, false);
    show();
    raise();
    activateWindow();
    m_activeWindowTimer.start();
}

void MainWindow::togglePalette()
{
    if (isVisible() && m_stack->currentIndex() == PalettePage) {
        hide();
        return;
    }
    // Start on "Recent", or on "People" while there is no history yet.
    setCategory(RecentStore::instance()->items().isEmpty() ? 1 : 0);
    showPage(PalettePage);
    present();
}

void MainWindow::toggleSearch()
{
    if (isVisible() && m_stack->currentIndex() == SearchPage) {
        goBack();
        return;
    }
    showPage(SearchPage);
    present();
}

void MainWindow::showSettings()
{
    showPage(SettingsPage_);
    present();
}

void MainWindow::notify(const QString &message, const QIcon &icon)
{
    sendMessage(icon.isNull() ? windowIcon() : icon, message);
}

void MainWindow::onEmojiActivated(int emojiIndex)
{
    RecentStore::instance()->push(emojiIndex);
    const Preferences &prefs = Settings::instance()->prefs();
    const QString text = EmojiData::instance().at(emojiIndex).variant(SkinTone::indexOf(prefs.skinTone)).text;

    if (prefs.action == QLatin1String("copy") || !m_output->isAvailable()) {
        QGuiApplication::clipboard()->setText(text);
        const QPixmap pm = EmojiImages::pixmap(prefs.emojiTheme, EmojiData::instance().at(emojiIndex),
                                               SkinTone::indexOf(prefs.skinTone), 24, devicePixelRatioF());
        notify(tr("Copied to the clipboard"), QIcon(pm));
        return;
    }
    if (m_targetWindow) {
        // Give the focus back to the previous window and paste there; the
        // palette stays open like an on-screen keyboard.
        m_output->type(text, m_targetWindow);
    } else {
        Q_EMIT m_output->activationFailed(text);
    }
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_search->lineEdit() && event->type() == QEvent::KeyPress) {
        auto *ke = static_cast<QKeyEvent *>(event);
        switch (ke->key()) {
        case Qt::Key_Down:
            m_searchView->moveCurrent(+1);
            return true;
        case Qt::Key_Up:
            m_searchView->moveCurrent(-1);
            return true;
        case Qt::Key_PageDown:
            m_searchView->moveCurrent(+10);
            return true;
        case Qt::Key_PageUp:
            m_searchView->moveCurrent(-10);
            return true;
        case Qt::Key_Return:
        case Qt::Key_Enter:
            m_searchView->activateCurrent();
            return true;
        case Qt::Key_Escape:
            hide();
            return true;
        default:
            break;
        }
    }
    return DMainWindow::eventFilter(watched, event);
}

void MainWindow::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange)
        refreshCategoryButtons();
    DMainWindow::changeEvent(event);
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    event->ignore();
    hide();
}
