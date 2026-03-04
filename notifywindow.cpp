#include "notifywindow.h"
#include "./ui_notifywindow.h"

#include <QScreen>
#include <QShowEvent>
#include <QHideEvent>
#include <windows.h>

#include <WindowsVisualEffect/visualEffect.h>

// 静态成员初始化
NotifyWindow *NotifyWindow::s_instance = nullptr;

NotifyWindow::NotifyWindow(QWidget *parent)
    : QMainWindow(parent, Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::NoDropShadowWindowHint | Qt::ToolTip)
    , ui(new Ui::NotifyWindow), settings(QSettings(QApplication::applicationDirPath()+"/MediaNotification.ini", QSettings::IniFormat))
    , m_pa_appear(new QPropertyAnimation(this, "geometry", this)), m_pa_hide(new QPropertyAnimation(this, "geometry", this))
    , m_titleScrollTimer(nullptr), m_artistScrollTimer(nullptr)
    , m_updateTimer(new QTimer(this)), m_autoHideTimer(new QTimer(this))
    , m_trayMenu(new QMenu(this)), m_trayIcon(new QSystemTrayIcon(this))
    , m_mediaSession(new MediaSession(this))
    , m_mouseHovering(false), m_mouseNearEdge(false)
{
    ui->setupUi(this);

    // Property setup
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);

    setFocusPolicy(Qt::NoFocus);
    setMouseTracking(true);
    // setFixedSize(600, 200);

    bool acrylicSupport = false;

    // launch acrylic Effect
    if(!SetAcrylicEffect((HWND)this->winId(), EffectType_Acrylic, Corner_Round)) {
        qWarning() << "Failed to launch Acrylic Effect, fallback to default transparency" << GetLastError();
        setAcrylicEnabled(false); // fallback
    } else acrylicSupport = true;

    // acrylic fallback when power saving is on (not working)
    SetBlurModeChangeCallback([this](bool inPowerSaving) {
        setAcrylicEnabled(!inPowerSaving);
    });

    // 保存全局指针用于钩子回调
    s_instance = this;
    m_mouseHook = nullptr;

    // Calculate hiding status and show status box
    QRect screenRect = QApplication::primaryScreen()->geometry();
    int targetHeight = screenRect.height() * 0.3 - (height() / 2.0);
    QRect showRect = QRect(QPoint(screenRect.width() - width() - 5, targetHeight), size()),
          hideRect = QRect(QPoint(screenRect.width() + 1, targetHeight), size());
    
    // 缓存触发区域（基于动画位置）
    m_triggerYMin = targetHeight;
    m_triggerYMax = targetHeight + height();
    
    // qDebug() << "Trigger zone Y range:" << m_triggerYMin << "to" << m_triggerYMax
    //          << "(window height:" << height() << ", targetHeight:" << targetHeight << ")";

    // Initialize Animation
    m_pa_appear->setStartValue(hideRect); m_pa_appear->setEndValue(showRect);
    m_pa_hide->setStartValue(showRect); m_pa_hide->setEndValue(hideRect);
    m_pa_appear->setEasingCurve(QEasingCurve::OutQuad);
    m_pa_hide->setEasingCurve(QEasingCurve::InQuad);
    m_pa_appear->setDuration(250); m_pa_hide->setDuration(250);

    // 隐藏动画完成后真实隐藏窗口
    connect(m_pa_hide, &QPropertyAnimation::finished, this, [this]() {
        QMainWindow::hide();
    });

    // Initialize Update Timer - 用于定时刷新界面（仅在播放状态且窗口可见时）
    m_updateTimer->setInterval(200); // 200ms 更新一次
    connect(m_updateTimer, &QTimer::timeout, this, [this]() {
        // 请求异步更新时间线信息
        m_mediaSession->requestTimelineUpdate();
    });

    // Initialize Auto-hide Timer
    m_autoHideTimer->setSingleShot(true);
    m_autoHideTimer->setInterval(2000); // 2 seconds
    connect(m_autoHideTimer, &QTimer::timeout, this, [this]() {
        if (!m_mouseHovering) {
            m_pa_hide->start();
        }
    });


    // Initialize Tray Menu
    QAction *_temp_dsshowu_ = m_trayMenu->addAction(qtTrId("glob.tray_menu.dont_show_on_update"), this, [this](bool checked) {
        m_dontShowOnUpdate = checked;
        settings.setValue("App/DontShowOnUpdate", checked);
    });
    _temp_dsshowu_->setCheckable(true);
    _temp_dsshowu_->setChecked(settings.value("App/DontShowOnUpdate", false).toBool());
    m_dontShowOnUpdate = _temp_dsshowu_->isChecked();

    QAction *_temp_alwshow_ = m_trayMenu->addAction(qtTrId("glob.tray_menu.always_show"), this, &NotifyWindow::setAlwaysShow);
    _temp_alwshow_->setCheckable(true);
    _temp_alwshow_->setChecked(settings.value("App/AlwaysShow", false).toBool());
    m_alwaysShow = _temp_alwshow_->isChecked();

    if(acrylicSupport) {
        /*QAction *_temp_restart_acrylic_ =*/ m_trayMenu->addAction(qtTrId("glob.tray_menu.restart_acrylic"), this, [this]() {
            SetAcrylicEffect((HWND)this->winId(), EffectType_Acrylic, Corner_Round);
        });

        QAction *_temp_force_vfallb_ = m_trayMenu->addAction(qtTrId("glob.tray_menu.force_visual_fallback"), this, [this](bool checked) {
            setAcrylicEnabled(!checked);
            settings.setValue("App/ForceVisualFallback", checked);
        });
        _temp_force_vfallb_->setCheckable(true);
        _temp_force_vfallb_->setChecked(settings.value("App/ForceVisualFallback", false).toBool());
    }

    m_trayMenu->addSeparator();

    // exit action
    m_trayMenu->addAction(qtTrId("glob.tray_menu.exit"), this, &NotifyWindow::shutdown);

    m_trayIcon->setIcon(QIcon(":/ico/tray.png"));
    m_trayIcon->setToolTip(qtTrId("glob.tray.tooltip"));
    m_trayIcon->setContextMenu(m_trayMenu);

    m_trayIcon->show();


    // Intialize Media Session
    if(!m_mediaSession->initialize()) {
        qDebug() << "Warning: mediaSession initialize failed.";
    }

    // Fetch media information
    connect(m_mediaSession, &MediaSession::mediaInfoChanged,  this, &NotifyWindow::onMediaInfoChanged);
    connect(m_mediaSession, &MediaSession::playbackStatusChanged, this, &NotifyWindow::onPlaybackStatusChanged);
    connect(m_mediaSession, &MediaSession::positionChanged, this, &NotifyWindow::onPositionChanged);
    connect(m_mediaSession, &MediaSession::sessionActiveChanged, this, &NotifyWindow::onSessionActiveChanged);

    // 连接时间线更新信号
    connect(m_mediaSession, &MediaSession::currentMediaInfoUpdated, this, [this](const MediaInfo &info) {
        // 只在窗口可见时更新
        if (!isVisible()) {
            return;
        }
        updateTimeDisplay(info.position, info.duration);
    });

    // 连接控制按钮
    connect(ui->pbPausePlay, &QPushButton::clicked, this, [this]{ m_mediaSession->sendCommand(PlaybackCommand::TogglePlayPause); });
    connect(ui->pbSkipPrevious, &QPushButton::clicked, this, [this]{ m_mediaSession->sendCommand(PlaybackCommand::Previous); });
    connect(ui->pbSkipNext, &QPushButton::clicked, this, [this]{ m_mediaSession->sendCommand(PlaybackCommand::Next); });
    connect(ui->pbStop, &QPushButton::clicked, this, [this]{ m_mediaSession->sendCommand(PlaybackCommand::Stop); });

    // 不在启动时显示窗口，等待媒体事件触发
    setupMouseHook();
}

NotifyWindow::~NotifyWindow()
{
    removeMouseHook();
    s_instance = nullptr;
    delete ui;
}

void NotifyWindow::setAlwaysShow(bool enabled)
{
    m_alwaysShow = enabled;
    settings.setValue("App/AlwaysShow", enabled);
    if (m_alwaysShow) {
        // 关闭自动隐藏计时器，并在有媒体时保持显示
        m_autoHideTimer->stop();
        if (!isVisible()) {
            show();
        }
    } else {
        // 恢复自动隐藏策略：如果不在悬停则启动计时器
        startHideTimer();
    }
}

void NotifyWindow::setAcrylicEnabled(bool enabled)
{
    ///TODO: Set overlay's stylesheet here instead of centralwidget
    if (enabled) {
        // Acrylic 模式：透明背景，不干扰系统效果
        // ui->centralwidget->setStyleSheet("#centralwidget { border-radius: 8px; background: rgba(255,255,255,2); }");
        ui->overlay->setStyleSheet("#overlay { background: rgba(255,255,255,2); }");
    } else {
        // 回落模式：半透明灰色背景
        // ui->centralwidget->setStyleSheet("#centralwidget { border-radius: 8px; background: rgba(240,240,240,190); }");
        ui->overlay->setStyleSheet("#overlay { background: rgba(240,240,240,190); }");
    }
}

void NotifyWindow::onMediaInfoChanged(const MediaInfo &info)
{
    // 更新标题
    m_titleScrollIndex = 0; // 新文本从头开始
    setupScrollingText(ui->lbName, m_titleScrollTimer, info.title.isEmpty() ? qtTrId("glob.info.unknown_title") : info.title, m_titleScrollIndex);

    // 更新艺术家
    m_artistScrollIndex = 0;
    setupScrollingText(ui->lbAuthor, m_artistScrollTimer, info.artist.isEmpty() ? qtTrId("glob.info.unknown_artist") : info.artist, m_artistScrollIndex);

    // 更新预览图片
    if (!info.thumbnail.isNull()) {
        auto scaled = info.thumbnail.scaled(ui->lbImage->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        ui->lbImage->setPixmap(scaled);
    } else {
        ui->lbImage->clear();
        ui->lbImage->setText(qtTrId("glob.info.no_image"));
    }
    
    // 更新时间显示（内部同步进度条范围和值）
    updateTimeDisplay(info.position, info.duration);

    // 重新显示时，若滚动定时器存在且处于停止状态，重启滚动
    if (m_titleScrollTimer && !m_titleScrollTimer->isActive()) {
        m_titleScrollTimer->start();
    }
    if (m_artistScrollTimer && !m_artistScrollTimer->isActive()) {
        m_artistScrollTimer->start();
    }

    // 媒体信息变化时显示窗口（强制显示，因为是切换媒体）
    showTemporarily(true);
}

void NotifyWindow::onPlaybackStatusChanged(PlaybackStatus status)
{
    // 更新播放/暂停按钮状态
    switch (status) {
    case PlaybackStatus::Playing:
        ui->pbPausePlay->setIcon(QIcon(":/img/pause.png"));  // 暂停图标（播放中）
        // 播放时无条件启动定时器（窗口隐藏时由 hideEvent 停止）
        m_updateTimer->start();
        break;
    case PlaybackStatus::Paused:
    case PlaybackStatus::Stopped:
        ui->pbPausePlay->setIcon(QIcon(":/img/play.png"));  // 播放图标（已暂停）
        // 暂停/停止时停止定时器
        m_updateTimer->stop();
        break;
    case PlaybackStatus::Changing:
        ui->pbPausePlay->setIcon(QIcon(":/img/restart.svg"));  // 加载中
        break;
    }
    
    // 播放状态变化时显示窗口（不强制，受 m_dontShowOnUpdate 控制）
    showTemporarily(false);
}

void NotifyWindow::onPositionChanged(qint64 position)
{
    // 只在窗口可见时更新界面，避免触发显示
    if (!isVisible()) {
        return;
    }
    
    // 更新时间显示（内部同步进度条）
    updateTimeDisplay(position, m_mediaSession->currentMediaInfo().duration);
}

void NotifyWindow::onSessionActiveChanged(bool active)
{
    // 可根据会话激活与否调整显示
}

void NotifyWindow::shutdown()
{
    close();
    QApplication::exit();
}

void NotifyWindow::showEvent(QShowEvent *e)
{
    QMainWindow::showEvent(e);
    m_pa_appear->start();
    startHideTimer();
    
    // 立即刷新一次所有信息，确保显示正确
    const MediaInfo &info = m_mediaSession->currentMediaInfo();
    ui->lbName->setText(info.title.isEmpty() ? qtTrId("glob.info.unknown_title") : info.title);
    ui->lbAuthor->setText(info.artist.isEmpty() ? qtTrId("glob.info.unknown_artist") : info.artist);
    
    // 更新缩略图
    if (!info.thumbnail.isNull()) {
        auto scaled = info.thumbnail.scaled(ui->lbImage->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        ui->lbImage->setPixmap(scaled);
    }
    
    // 更新时间标签和进度条
    updateTimeDisplay(info.position, info.duration);
    
    // 更新播放状态并根据状态决定是否启动定时器
    PlaybackStatus status = m_mediaSession->playbackStatus();
    switch (status) {
    case PlaybackStatus::Playing:
        ui->pbPausePlay->setIcon(QIcon(":/img/pause.png"));
        // 播放状态下启动定时器
        m_updateTimer->start();
        break;
    case PlaybackStatus::Paused:
    case PlaybackStatus::Stopped:
        ui->pbPausePlay->setIcon(QIcon(":/img/play.png"));
        // 暂停/停止时确保定时器关闭
        m_updateTimer->stop();
        break;
    case PlaybackStatus::Changing:
        ui->pbPausePlay->setIcon(QIcon(":/img/restart.svg"));
        break;
    }

    if(m_titleScrollTimer) m_titleScrollTimer->start();
    if(m_artistScrollTimer) m_artistScrollTimer->start();

    m_mediaSession->requestTimelineUpdate();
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

void NotifyWindow::hideEvent(QHideEvent *e)
{
    QMainWindow::hideEvent(e);
    // 窗口隐藏时停止更新定时器
    m_updateTimer->stop();
    if (m_titleScrollTimer) m_titleScrollTimer->stop();
    if (m_artistScrollTimer) m_artistScrollTimer->stop();
}

void NotifyWindow::showTemporarily(bool force)
{
    // 如果 m_dontShowOnUpdate 启用且非强制显示，则跳过
    if (m_dontShowOnUpdate && !force) {
        return;
    }
    
    if (!isVisible()) {
        show();
    } else {
        // 如果已经显示，重新开始计时
        startHideTimer();
    }
}

void NotifyWindow::startHideTimer()
{
    if (m_alwaysShow) {
        // 始终显示模式下不启动自动隐藏
        m_autoHideTimer->stop();
        return;
    }
    if (!m_mouseHovering && isVisible()) {
        m_autoHideTimer->start();
    }
}

void NotifyWindow::updateTimeDisplay(qint64 position, qint64 duration)
{
    // 同步进度条范围与当前值，避免零散更新遗漏
    ui->progressBar->blockSignals(true);
    if (duration > 0) {
        ui->progressBar->setRange(0, duration);
        ui->progressBar->setEnabled(true);
    } else {
        ui->progressBar->setRange(0, 0);
        ui->progressBar->setEnabled(false);
    }
    ui->progressBar->setValue(position);
    ui->progressBar->blockSignals(false);

    auto formatTime = [](qint64 ms) -> QString {
        qint64 totalSeconds = ms / 1000;
        qint64 hours = totalSeconds / 3600;
        qint64 minutes = (totalSeconds % 3600) / 60;
        qint64 seconds = totalSeconds % 60;

        if (hours > 0) {
            return QString("%1:%2:%3")
                .arg(hours)
                .arg(minutes, 2, 10, QChar('0'))
                .arg(seconds, 2, 10, QChar('0'));
        } else {
            return QString("%1:%2")
                .arg(minutes)
                .arg(seconds, 2, 10, QChar('0'));
        }
    };
    
    QString timeText;
    if (duration > 0) {
        timeText = QString("%1 / %2").arg(formatTime(position), formatTime(duration));
    } else {
        // 未知时长（直播流或特殊文件）
        timeText = formatTime(position) + " / --:--";
    }
    
    ui->lbTimeInfo->setText(timeText);
}

void NotifyWindow::setupMouseHook()
{
    if (!m_mouseHook) {
        m_mouseHook = SetWindowsHookEx(WH_MOUSE_LL, mouseHookProc, nullptr, 0);
        if (!m_mouseHook) {
            qWarning() << "Failed to install mouse hook";
        }
    }
}

void NotifyWindow::removeMouseHook()
{
    if (m_mouseHook) {
        UnhookWindowsHookEx(m_mouseHook);
        m_mouseHook = nullptr;
    }
}

LRESULT CALLBACK NotifyWindow::mouseHookProc(int nCode, WPARAM wParam, LPARAM lParam)
{
    if (nCode >= 0 && s_instance && wParam == WM_MOUSEMOVE) {
        MSLLHOOKSTRUCT *pMouseStruct = reinterpret_cast<MSLLHOOKSTRUCT*>(lParam);
        QPoint globalPos(pMouseStruct->pt.x, pMouseStruct->pt.y);
        s_instance->checkMouseProximity(globalPos);
    }
    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

void NotifyWindow::checkMouseProximity(const QPoint &globalPos)
{
    QRect screenRect = QApplication::primaryScreen()->geometry();
    QScreen *screen = QApplication::primaryScreen();
    
    // 获取 DPI 缩放因子，将逻辑坐标转换为物理坐标
    qreal dpiRatio = screen->devicePixelRatio();
    int screenRightPhysical = screenRect.right() * dpiRatio;
    int triggerYMinPhysical = m_triggerYMin * dpiRatio;
    int triggerYMaxPhysical = m_triggerYMax * dpiRatio;
    
    bool inYRange = globalPos.y() >= triggerYMinPhysical && globalPos.y() <= triggerYMaxPhysical;
    
    // 检查 X 坐标：必须在屏幕最右边（允许 5px 容差）
    bool atRightEdge = globalPos.x() >= screenRightPhysical - 5;
    
    bool shouldBeNearEdge = inYRange && atRightEdge;
    
    // 调试输出
    // qDebug() << "Mouse:" << globalPos 
    //          << "InYRange:" << inYRange << "(" << triggerYMinPhysical << "-" << triggerYMaxPhysical << ")"
    //          << "AtRightEdge:" << atRightEdge << "(screen right physical:" << screenRightPhysical << ")"
    //          << "DPI ratio:" << dpiRatio
    //          << "ShouldShow:" << shouldBeNearEdge;

    // 状态变化时触发显示
    if (shouldBeNearEdge && !m_mouseNearEdge) {
        m_mouseNearEdge = true;
        // qDebug() << ">>> Mouse entered trigger zone";
        showTemporarily(true);  // 鼠标靠近始终强制显示
    } else if (!shouldBeNearEdge && m_mouseNearEdge) {
        m_mouseNearEdge = false;
        // qDebug() << ">>> Mouse left trigger zone";
    }
}

void NotifyWindow::setupScrollingText(QLabel *label, QTimer *&timer, const QString &text, int &index)
{
    // 设置文本
    label->setText(text);
    label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    // 停止并删除旧定时器
    if (timer) {
        timer->stop();
        timer->deleteLater();
        timer = nullptr;
    }
    
    // 重置 indent
    label->setIndent(0);
    
    // 计算文本宽度
    QFontMetrics fm(label->font());
    int textWidth = fm.horizontalAdvance(text);
    int labelWidth = label->width();
    
    // 如果文本超出标签宽度，创建滚动动画
    if (textWidth > labelWidth) {
        // 文本滚动：通过周期性改变显示内容来实现跑马灯
        // 构造一个带空格的循环字符串，提升滚动平滑度
        QString spacedText = text + QStringLiteral("   ");
        timer = new QTimer(this);
        timer->setInterval(160); // 放慢一倍

        // 使用外部索引以便在隐藏/显示后继续
        int *idxPtr = &index;
        connect(timer, &QTimer::timeout, this, [label, timer, spacedText, labelWidth, idxPtr]() mutable {
            if (!timer) return;
            if (spacedText.isEmpty()) return;

            // 控制滚动步长为1字符
            if (*idxPtr >= spacedText.size()) {
                *idxPtr = 0;
                timer->stop();
                QTimer::singleShot(1000, timer, [timer]() {
                    if (timer && timer->isActive() == false) timer->start();
                });
                return; // 本次不更新文本，等待暂停结束后继续
            }

            QString view = spacedText.mid(*idxPtr) + spacedText.left(*idxPtr);
            // 不使用省略号，直接让 QLabel 自行裁剪
            label->setText(view);

            (*idxPtr) += 1;
        });

        QTimer::singleShot(300, timer, [timer]() {
            if (timer) timer->start();
        });
    }
}
