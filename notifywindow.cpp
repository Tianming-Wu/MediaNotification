#include "notifywindow.h"
#include "./ui_notifywindow.h"

#include <QScreen>
#include <QShowEvent>
#include <QHideEvent>

NotifyWindow::NotifyWindow(QWidget *parent)
    : QMainWindow(parent, Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::NoDropShadowWindowHint | Qt::ToolTip)
    , ui(new Ui::NotifyWindow)
    , m_pa_appear(new QPropertyAnimation(this, "geometry", this)), m_pa_hide(new QPropertyAnimation(this, "geometry", this))
    , m_updateTimer(new QTimer(this)), m_trayMenu(new QMenu(this))
    , m_mediaSession(new MediaSession(this))
{
    ui->setupUi(this);
    // Property setup
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setAttribute(Qt::WA_QuitOnClose); // Make sure to quit, since this is a tooltip.

    setFocusPolicy(Qt::NoFocus);
    // setFixedSize(600, 200);

    // Calculate hiding status and show status box
    QRect screenRect = QApplication::primaryScreen()->geometry();
    int targetHeight = screenRect.height() * 0.3 - (height() / 2.0);
    QRect showRect = QRect(QPoint(screenRect.width() - width() - 5, targetHeight), size()),
          hideRect = QRect(QPoint(screenRect.width() + 1, targetHeight), size());

    // Initialize Animation
    m_pa_appear->setStartValue(hideRect); m_pa_appear->setEndValue(showRect);
    m_pa_hide->setStartValue(showRect); m_pa_hide->setEndValue(hideRect);
    m_pa_appear->setEasingCurve(QEasingCurve::OutQuad);
    m_pa_hide->setEasingCurve(QEasingCurve::InQuad);
    m_pa_appear->setDuration(250); m_pa_hide->setDuration(250);

    // Initialize Menu
    m_trayMenu->addAction(tr("glob.tray_menu.exit"), this, [this]{ close(); });

    // Intialize Media Session
    if(!m_mediaSession->initialize()) {
        qDebug() << "Warning: mediaSession initialize failed.";
    }

    // Fetch media information
    connect(m_mediaSession, &MediaSession::mediaInfoChanged,  this, &NotifyWindow::onMediaInfoChanged);
    connect(m_mediaSession, &MediaSession::playbackStatusChanged, this, &NotifyWindow::onPlaybackStatusChanged);
    connect(m_mediaSession, &MediaSession::positionChanged, this, &NotifyWindow::onPositionChanged);
    connect(m_mediaSession, &MediaSession::sessionActiveChanged, this, &NotifyWindow::onSessionActiveChanged);


    // MediaInfo info = m_mediaSession->currentMediaInfo();
    // PlaybackStatus status = m_mediaSession->playbackStatus();

    // ui->lbName->setText(info.title);

    // 触发一次主动刷新，尽快获取异步媒体属性
    m_mediaSession->refresh();
}

NotifyWindow::~NotifyWindow()
{
    delete ui;
}

void NotifyWindow::onMediaInfoChanged(const MediaInfo &info)
{
    // 更新标题、艺术家、专辑等
    ui->lbName->setText(info.title);
    // 若有其它标签（如艺术家/专辑），可在此设置，例如：
    // ui->lbArtist->setText(info.artist);
    // ui->lbAlbum->setText(info.album);
}

void NotifyWindow::onPlaybackStatusChanged(PlaybackStatus status)
{
    // 可根据状态显示/隐藏或更新状态图标
}

void NotifyWindow::onPositionChanged(qint64 position)
{
    // 可在此更新进度条/时间标签
}

void NotifyWindow::onSessionActiveChanged(bool active)
{
    // 可根据会话激活与否调整显示
}

void NotifyWindow::showEvent(QShowEvent *e)
{
    QMainWindow::showEvent(e);
    m_pa_appear->start();
}

void NotifyWindow::hideEvent(QHideEvent *e)
{
    e->ignore();
    m_pa_hide->start();
    QTimer::singleShot(360, this, [this]{ QMainWindow::hide(); });
}
