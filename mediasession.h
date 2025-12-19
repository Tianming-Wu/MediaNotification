#ifndef MEDIASESSION_H
#define MEDIASESSION_H

#include <QObject>
#include <QString>
#include <QPixmap>
#include <QMetaType>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Foundation.h>
#include <QThread>

// 简化的媒体信息结构
struct MediaInfo {
    QString title;
    QString artist;
    QString album;
    qint64 position = 0;    // 毫秒
    qint64 duration = 0;    // 毫秒
    QPixmap thumbnail;

    bool isEmpty() const {
        return title.isEmpty() && artist.isEmpty() && album.isEmpty();
    }
};

// 播放状态
enum class PlaybackStatus {
    Stopped,
    Playing,
    Paused,
    Changing
};

// 播放控制命令
enum class PlaybackCommand {
    Play,
    Pause,
    Stop,
    Next,
    Previous,
    TogglePlayPause
};

Q_DECLARE_METATYPE(MediaInfo)
Q_DECLARE_METATYPE(PlaybackStatus)
Q_DECLARE_METATYPE(PlaybackCommand)

class MediaSessionWorker;

class MediaSession : public QObject
{
    Q_OBJECT

public:
    explicit MediaSession(QObject *parent = nullptr);
    ~MediaSession();

    bool initialize();

    MediaInfo currentMediaInfo() const { return m_currentInfo; }
    PlaybackStatus playbackStatus() const { return m_currentStatus; }

    void requestTimelineUpdate();
    bool sendCommand(PlaybackCommand command);
    void refresh();

signals:
    void mediaInfoChanged(const MediaInfo &info);
    void playbackStatusChanged(PlaybackStatus status);
    void positionChanged(qint64 position);
    void currentMediaInfoUpdated(const MediaInfo &info);
    void sessionActiveChanged(bool active);

private:
    MediaInfo m_currentInfo;
    PlaybackStatus m_currentStatus = PlaybackStatus::Stopped;

    QThread *m_workerThread = nullptr;
    MediaSessionWorker *m_worker = nullptr;

    // 禁止复制
    MediaSession(const MediaSession&) = delete;
    MediaSession& operator=(const MediaSession&) = delete;
};

#endif // MEDIASESSION_H
