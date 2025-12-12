#ifndef NOTIFYWINDOW_H
#define NOTIFYWINDOW_H

#include <QMainWindow>
#include <QPropertyAnimation>
#include <QTimer>
#include <QMenu>

#include "mediasession.h"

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

public slots:
    void onMediaInfoChanged(const MediaInfo &info);
    void onPlaybackStatusChanged(PlaybackStatus status);
    void onPositionChanged(qint64 position);
    void onSessionActiveChanged(bool active);

protected:
    void showEvent(QShowEvent *e) override;
    void hideEvent(QHideEvent *e) override;
    void enterEvent(QEnterEvent *e) override;
    void leaveEvent(QEvent *e) override;

private:
    void showTemporarily();
    void startHideTimer();

private:
    Ui::NotifyWindow *ui;

    QPropertyAnimation *m_pa_appear, *m_pa_hide;

    QTimer *m_updateTimer;
    QTimer *m_autoHideTimer;
    QMenu *m_trayMenu;

    MediaSession *m_mediaSession;
    bool m_mouseHovering;
};
#endif // NOTIFYWINDOW_H
