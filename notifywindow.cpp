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

    // Fetch media information
    connect(m_mediaSession, &MediaSession::sessionChanged, this, []{});
    connect(m_mediaSession, &MediaSession::playbackStatusChanged, this, []{});

}

NotifyWindow::~NotifyWindow()
{
    delete ui;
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
    QTimer::singleShot(360, [this]{ QMainWindow::hide(); });
}
