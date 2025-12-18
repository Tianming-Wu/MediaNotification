#ifndef NOTIFYWINDOW_H
#define NOTIFYWINDOW_H

#include <QMainWindow>
#include <QPropertyAnimation>
#include <QTimer>
#include <QMenu>
#include <QLabel>
#include <QSystemTrayIcon>
#include <QSettings>

#include "mediasession.h"

#include <qt_windows.h>

QT_BEGIN_NAMESPACE
namespace Ui {
class NotifyWindow;
}
QT_END_NAMESPACE

class NotifyWindow : public QMainWindow
{
    Q_OBJECT

public:
    NotifyWindow(QWidget *parent = nullptr);
    ~NotifyWindow();
    void setAlwaysShow(bool enabled);
    void setAcrylicEnabled(bool enabled);

public slots:
    void onMediaInfoChanged(const MediaInfo &info);
    void onPlaybackStatusChanged(PlaybackStatus status);
    void onPositionChanged(qint64 position);
    void onSessionActiveChanged(bool active);

    void shutdown();

protected:
    void showEvent(QShowEvent *e) override;
    void enterEvent(QEnterEvent *e) override;
    void leaveEvent(QEvent *e) override;
    void hideEvent(QHideEvent *e) override;

private:
    void setupMouseHook();
    void removeMouseHook();
    static LRESULT CALLBACK mouseHookProc(int nCode, WPARAM wParam, LPARAM lParam);
    void checkMouseProximity(const QPoint &globalPos);
    void showTemporarily(bool force = false);
    void startHideTimer();
    void updateTimeDisplay(qint64 position, qint64 duration);
    void setupScrollingText(QLabel *label, QTimer *&timer, const QString &text, int &index);
    static NotifyWindow *s_instance;  // 全局指针用于钩子回调

private:
    Ui::NotifyWindow *ui;

    QSettings settings;

    QPropertyAnimation *m_pa_appear, *m_pa_hide;
    QTimer *m_titleScrollTimer;
    QTimer *m_artistScrollTimer;
    int m_titleScrollIndex = 0;
    int m_artistScrollIndex = 0;

    QTimer *m_updateTimer;
    QTimer *m_autoHideTimer;
    QMenu *m_trayMenu;
    QSystemTrayIcon *m_trayIcon;

    MediaSession *m_mediaSession;
    bool m_mouseHovering;
    bool m_dontShowOnUpdate = false; // 禁止显示（不自动弹出）
    bool m_alwaysShow = false; // 始终显示（有媒体时不自动隐藏）
    
    // 鼠标靠近边缘检测
    bool m_mouseNearEdge;
    HHOOK m_mouseHook;
    
    // 缓存的触发区域
    int m_triggerYMin;
    int m_triggerYMax;
};
#endif // NOTIFYWINDOW_H
