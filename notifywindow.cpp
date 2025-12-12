#include "notifywindow.h"
#include "./ui_notifywindow.h"

#include <QScreen>
#include <QShowEvent>
#include <QHideEvent>

NotifyWindow::NotifyWindow(QWidget *parent)
    : QMainWindow(parent, Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::NoDropShadowWindowHint | Qt::ToolTip)
    , ui(new Ui::NotifyWindow)
    , m_pa_appear(new QPropertyAnimation(this, "geometry", this)), m_pa_hide(new QPropertyAnimation(this, "geometry", this))
    , m_updateTimer(new QTimer(this)), m_autoHideTimer(new QTimer(this)), m_trayMenu(new QMenu(this))
    , m_mediaSession(new MediaSession(this))
    , m_mouseHovering(false)
{
    ui->setupUi(this);
    // Property setup
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setAttribute(Qt::WA_QuitOnClose); // Make sure to quit, since this is a tooltip.

    setFocusPolicy(Qt::NoFocus);
    setMouseTracking(true);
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

    // Initialize Auto-hide Timer
    m_autoHideTimer->setSingleShot(true);
    m_autoHideTimer->setInterval(2000); // 2 seconds
    connect(m_autoHideTimer, &QTimer::timeout, this, [this]() {
        if (!m_mouseHovering) {
            hide();
        }
    });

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

    // 不在启动时显示窗口，等待媒体事件触发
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

    // 更新预览图片
    if (!info.thumbnail.isNull()) {
        auto scaled = info.thumbnail.scaled(ui->lbImage->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        ui->lbImage->setPixmap(scaled);
    } else {
        ui->lbImage->setText("No content"); // replace with a placeholder image later
    }

    // 媒体信息变化时显示窗口
    showTemporarily();
}

void NotifyWindow::onPlaybackStatusChanged(PlaybackStatus status)
{
    // 可根据状态显示/隐藏或更新状态图标
    // 播放状态变化时显示窗口
    showTemporarily();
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
    startHideTimer();
}

void NotifyWindow::hideEvent(QHideEvent *e)
{
    e->ignore();
    m_pa_hide->start();
    QTimer::singleShot(360, this, [this]{ QMainWindow::hide(); });
}

void NotifyWindow::enterEvent(QEnterEvent *e)
{
    QMainWindow::enterEvent(e);
    m_mouseHovering = true;
    m_autoHideTimer->stop();
}

void NotifyWindow::leaveEvent(QEvent *e)
{
    QMainWindow::leaveEvent(e);
    m_mouseHovering = false;
    startHideTimer();
}

void NotifyWindow::showTemporarily()
{
    if (!isVisible()) {
        show();
    } else {
        // 如果已经显示，重新开始计时
        startHideTimer();
    }
}

void NotifyWindow::startHideTimer()
{
    if (!m_mouseHovering && isVisible()) {
        m_autoHideTimer->start();
    }

