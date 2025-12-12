#ifndef MEDIASESSION_H
#define MEDIASESSION_H

#include <QObject>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wrl.h>
#include <wrl/client.h>
#include <wrl/wrappers/corewrappers.h>
#include <windows.media.control.h>
#include <windows.foundation.h>
#include <windows.foundation.collections.h>

using namespace Microsoft::WRL;
using namespace Microsoft::WRL::Wrappers;
using namespace ABI::Windows::Media::Control;

struct MediaInfo {
    QString title;
    QString artist;
    QString albumTitle;
    QString thumbnailPath; // 缩略图路径
    qint64 position = 0;      // 当前播放位置(毫秒)
    qint64 duration = 0;      // 总时长(毫秒)
    QString appId;           // 应用标识
};

// 与 ABI::Windows::Media::Control::GlobalSystemMediaTransportControlsSessionPlaybackStatus 对应
enum class PlaybackStatus {
    Closed = 0,     // 未播放
    Opened = 1,     // 已打开但未播放
    Changing = 2,   // 切换中
    Stopped = 3,    // 已停止
    Playing = 4,    // 正在播放
    Paused = 5      // 已暂停
};

// 播放命令枚举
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

    bool Initialize();

    MediaInfo GetCurrentMediaInfo();
    PlaybackStatus GetPlaybackStatus();
    bool SendPlaybackCommand(PlaybackCommand command);

signals:
    void sessionChanged(const MediaInfo &info);
    void playbackStatusChanged(PlaybackStatus status);
    void mediaPropertiesChanged(const MediaInfo &info);
    void timelineChanged(qint64 position, qint64 duration);

private:
    void UpdateCurrentSession();
    // HRESULT OnSessionChanged(IGlobalSystemMediaTransportControlsSessionManager* sender, ICurrentSessionChangedEventArgs* args);
    void RegisterSessionEvents();
    void UnregisterEvents();
    void PollMediaInfo();

    // 回调函数声明为私有静态方法
    static HRESULT CALLBACK OnSessionChangedStatic(
        ABI::Windows::Media::Control::IGlobalSystemMediaTransportControlsSessionManager* sender,
        IInspectable* args,
        void* context);

    static HRESULT CALLBACK OnMediaPropertiesChangedStatic(
        ABI::Windows::Media::Control::IGlobalSystemMediaTransportControlsSession* sender,
        IInspectable* args,
        void* context);

    static HRESULT CALLBACK OnPlaybackInfoChangedStatic(
        ABI::Windows::Media::Control::IGlobalSystemMediaTransportControlsSession* sender,
        IInspectable* args,
        void* context);

    static HRESULT CALLBACK OnTimelinePropertiesChangedStatic(
        ABI::Windows::Media::Control::IGlobalSystemMediaTransportControlsSession* sender,
        IInspectable* args,
        void* context);

    // 实例方法
    HRESULT OnSessionChanged(
        ABI::Windows::Media::Control::IGlobalSystemMediaTransportControlsSessionManager* sender);
    HRESULT OnMediaPropertiesChanged(
        ABI::Windows::Media::Control::IGlobalSystemMediaTransportControlsSession* sender);
    HRESULT OnPlaybackInfoChanged(
        ABI::Windows::Media::Control::IGlobalSystemMediaTransportControlsSession* sender);
    HRESULT OnTimelinePropertiesChanged(
        ABI::Windows::Media::Control::IGlobalSystemMediaTransportControlsSession* sender);

private:
    // 核心COM对象
    ComPtr<ABI::Windows::Media::Control::IGlobalSystemMediaTransportControlsSessionManager> sessionManager;
    ComPtr<ABI::Windows::Media::Control::IGlobalSystemMediaTransportControlsSession> currentSession;

    // 事件令牌
    EventRegistrationToken sessionChangedToken;
    EventRegistrationToken mediaPropsToken;
    EventRegistrationToken playbackInfoToken;
    EventRegistrationToken timelineToken;
};

#endif // MEDIASESSION_H
