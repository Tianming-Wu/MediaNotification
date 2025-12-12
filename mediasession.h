#ifndef MEDIASESSION_H
#define MEDIASESSION_H

#include <QObject>
#include <QString>
#include <eventtoken.h>

// 前向声明Windows接口
// struct IGlobalSystemMediaTransportControlsSessionManager;
// struct IGlobalSystemMediaTransportControlsSession;
// struct IGlobalSystemMediaTransportControlsSessionMediaProperties;
// struct IGlobalSystemMediaTransportControlsSessionPlaybackInfo;
// struct IGlobalSystemMediaTransportControlsSessionTimelineProperties;

// 简化的媒体信息结构
struct MediaInfo {
    QString title;
    QString artist;
    QString album;
    qint64 position = 0;    // 毫秒
    qint64 duration = 0;    // 毫秒
    QString thumbnailUrl;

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
    Previous
};

class MediaSession : public QObject
{
    Q_OBJECT

public:
    explicit MediaSession(QObject *parent = nullptr);
    ~MediaSession();

    // 初始化媒体会话管理器
    bool initialize();

    // 获取当前播放的媒体信息
    MediaInfo currentMediaInfo() const { return m_currentInfo; }

    // 获取当前播放状态
    PlaybackStatus playbackStatus() const { return m_currentStatus; }

    // 发送播放控制命令
    bool sendCommand(PlaybackCommand command);

    // 手动刷新媒体信息（事件驱动为主，必要时手动调用）
    void refresh();

signals:
    // 媒体信息改变（标题、艺术家等）
    void mediaInfoChanged(const MediaInfo &info);

    // 播放状态改变（播放/暂停/停止）
    void playbackStatusChanged(PlaybackStatus status);

    // 播放位置改变
    void positionChanged(qint64 position);

    // 媒体会话激活/停用（有应用在播放/无应用在播放）
    void sessionActiveChanged(bool active);

private:
    // COM接口指针
    void* m_sessionManager = nullptr;    // IGlobalSystemMediaTransportControlsSessionManager*
    void* m_currentSession = nullptr;     // IGlobalSystemMediaTransportControlsSession*

    // 当前状态
    MediaInfo m_currentInfo;
    PlaybackStatus m_currentStatus = PlaybackStatus::Stopped;

    // 事件回调的Cookie
    EventRegistrationToken m_sessionChangedCookie = { 0 };
    EventRegistrationToken m_mediaPropsCookie = { 0 };
    EventRegistrationToken m_playbackInfoCookie = { 0 };
    EventRegistrationToken m_timelineCookie = { 0 };

    // 私有实现方法
    bool initializeCom();
    void cleanupCom();

    void updateCurrentSession();
    void cleanupCurrentSession();

    bool setupSessionEvents();
    bool setupMediaEvents();

    void fetchMediaProperties();
    void fetchPlaybackStatus();
    void fetchTimelineProperties();

    // 从异步操作获取结果
    void processMediaPropertiesAsync(void* asyncOp);
    void processMediaPropertiesResult(void* mediaProperties);

    // 事件处理函数
    static void __stdcall onSessionChanged(void* sender, void* args, void* context);
    static void __stdcall onMediaPropertiesChanged(void* sender, void* args, void* context);
    static void __stdcall onPlaybackInfoChanged(void* sender, void* args, void* context);
    static void __stdcall onTimelinePropertiesChanged(void* sender, void* args, void* context);

    // 实例方法处理事件
    void handleSessionChanged();
    void handleMediaPropertiesChanged();
    void handlePlaybackInfoChanged();
    void handleTimelinePropertiesChanged();

    // 工具函数
    QString hStringToString(void* hstring) const;
    qint64 timeSpanToMilliseconds(long long duration) const;

    // 禁止复制
    MediaSession(const MediaSession&) = delete;
    MediaSession& operator=(const MediaSession&) = delete;
};

#endif // MEDIASESSION_H
