#ifndef MEDIASESSION_H
#define MEDIASESSION_H

#include <QObject>
#include <QString>
#include <QPixmap>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Foundation.h>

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

class MediaSession : public QObject
{
    Q_OBJECT

public:
    explicit MediaSession(QObject *parent = nullptr);
    ~MediaSession();

    // 初始化媒体会话管理器
    bool initialize();

    // 获取当前播放的媒体信息（缓存）
    MediaInfo currentMediaInfo() const { return m_currentInfo; }

    // 异步请求更新时间线信息
    void requestTimelineUpdate();

    // 获取当前播放状态
    PlaybackStatus playbackStatus() const { return m_currentStatus; }

    // 发送播放控制命令
    bool sendCommand(PlaybackCommand command);

    // 手动刷新媒体信息（事件驱动为主，必要时手动调用）
    void refresh();

public slots:
    // 不提供本地切换逻辑，改为直接发送标准切换命令

signals:
    // 媒体信息改变（标题、艺术家等）
    void mediaInfoChanged(const MediaInfo &info);

    // 播放状态改变（播放/暂停/停止）
    void playbackStatusChanged(PlaybackStatus status);

    // 播放位置改变
    void positionChanged(qint64 position);
    
    // 当前媒体信息更新（包括时间线）
    void currentMediaInfoUpdated(const MediaInfo &info);

    // 媒体会话激活/停用（有应用在播放/无应用在播放）
    void sessionActiveChanged(bool active);

private:
    // WinRT对象
    winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSessionManager m_sessionManager{ nullptr };
    winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSession m_currentSession{ nullptr };

    // 当前状态
    MediaInfo m_currentInfo;
    PlaybackStatus m_currentStatus = PlaybackStatus::Stopped;

    // 事件令牌
    winrt::event_token m_sessionChangedToken;
    winrt::event_token m_mediaPropsToken;
    winrt::event_token m_playbackInfoToken;
    winrt::event_token m_timelineToken;

    // 本地时间线推算
    qint64 m_lastFetchedPosition = 0;       // 上次从 WinRT 获取的位置（毫秒）
    qint64 m_lastFetchTime = 0;              // 上次获取时间（毫秒，自 epoch）
    PlaybackStatus m_lastStatusForPosition = PlaybackStatus::Stopped;  // 上次获取时的播放状态

    // 私有实现方法
    void updateCurrentSession();
    void cleanupCurrentSession();

    bool setupSessionEvents();
    bool setupMediaEvents();

    void fetchMediaProperties();
    void fetchPlaybackStatus();
    void fetchTimelineProperties();
    void updateTimelineInBackground();  // 后台线程中获取时间线，发送信号

    // 事件处理函数
    void handleSessionChanged();
    void handleMediaPropertiesChanged();
    void handlePlaybackInfoChanged();
    void handleTimelinePropertiesChanged();

    // 工具函数
    QString hStringToString(const winrt::hstring& hstr) const;
    qint64 timeSpanToMilliseconds(long long duration) const;

    // 禁止复制
    MediaSession(const MediaSession&) = delete;
    MediaSession& operator=(const MediaSession&) = delete;
};

#endif // MEDIASESSION_H
