// mediasession.cpp - 修正后的实现
#include "mediasession.h"
#include <roapi.h>
#include <wrl.h>
#include <wrl/client.h>
#include <windows.media.control.h>
#include <windows.foundation.h>
#include <windows.foundation.collections.h>
#include <QDebug>

// 激活Windows Runtime
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Storage.Streams.h>

using namespace winrt;
using namespace ABI::Windows::Media::Control;
using namespace ABI::Windows::Foundation;

// 简化的封装类
class MediaAsyncCallback {
public:
    template<typename TResult>
    class Callback : public Microsoft::WRL::RuntimeClass<
                         Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
                         ABI::Windows::Foundation::IAsyncOperationCompletedHandler<TResult>>
    {
    public:
        Callback(std::function<void(ABI::Windows::Foundation::IAsyncOperation<TResult>*)> callback)
            : m_callback(callback) {}

        STDMETHOD(Invoke)(ABI::Windows::Foundation::IAsyncOperation<TResult>* asyncOp,
                          ABI::Windows::Foundation::AsyncStatus status) override
        {
            if (status == ABI::Windows::Foundation::AsyncStatus::Completed) {
                m_callback(asyncOp);
            }
            return S_OK;
        }

    private:
        std::function<void(ABI::Windows::Foundation::IAsyncOperation<TResult>*)> m_callback;
    };
};

MediaSession::MediaSession(QObject *parent)
    : QObject(parent)
{
    // 初始化Windows Runtime
    HRESULT hr = RoInitialize(RO_INIT_MULTITHREADED);
    if (FAILED(hr)) {
        qWarning() << "Failed to initialize Windows Runtime:" << hr;
    }
}

MediaSession::~MediaSession()
{
    UnregisterEvents();
    RoUninitialize();
}

bool MediaSession::Initialize()
{
    try {
        // 使用C++/WinRT方式创建对象
        auto manager = winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
        sessionManager = manager.as<ABI::Windows::Media::Control::IGlobalSystemMediaTransportControlsSessionManager>();

        if (!sessionManager) {
            qWarning() << "Failed to get session manager";
            return false;
        }

        // 注册会话改变事件
        HRESULT hr = sessionManager->add_CurrentSessionChanged(
            Microsoft::WRL::Callback<
                ABI::Windows::Foundation::ITypedEventHandler<
                    GlobalSystemMediaTransportControlsSessionManager*,
                    IInspectable*>>(
                &OnSessionChangedStatic, this).Get(),
            &sessionChangedToken);

        if (FAILED(hr)) {
            qWarning() << "Failed to register session changed event:" << hr;
            return false;
        }

        // 获取当前会话
        UpdateCurrentSession();

        return true;
    }
    catch (const winrt::hresult_error& e) {
        qWarning() << "Initialize failed:" << e.code() << e.message().c_str();
        return false;
    }
}

void MediaSession::UpdateCurrentSession()
{
    if (!sessionManager) return;

    // 清理旧事件
    if (currentSession) {
        if (mediaPropsToken.value != 0) {
            currentSession->remove_MediaPropertiesChanged(mediaPropsToken);
        }
        if (playbackInfoToken.value != 0) {
            currentSession->remove_PlaybackInfoChanged(playbackInfoToken);
        }
        if (timelineToken.value != 0) {
            currentSession->remove_TimelinePropertiesChanged(timelineToken);
        }
    }

    // 获取新会话
    HRESULT hr = sessionManager->GetCurrentSession(&currentSession);
    if (FAILED(hr) || !currentSession) {
        emit playbackStatusChanged(PlaybackStatus::Closed);
        return;
    }

    // 注册新会话事件
    RegisterSessionEvents();

    // 立即获取一次信息
    PollMediaInfo();
}

void MediaSession::RegisterSessionEvents()
{
    if (!currentSession) return;

    // 注册媒体属性改变事件
    currentSession->add_MediaPropertiesChanged(
        Microsoft::WRL::Callback<
            ABI::Windows::Foundation::ITypedEventHandler<
                GlobalSystemMediaTransportControlsSession*,
                IInspectable*>>(
            &OnMediaPropertiesChangedStatic, this).Get(),
        &mediaPropsToken);

    // 注册播放信息改变事件
    currentSession->add_PlaybackInfoChanged(
        Microsoft::WRL::Callback<
            ABI::Windows::Foundation::ITypedEventHandler<
                GlobalSystemMediaTransportControlsSession*,
                IInspectable*>>(
            &OnPlaybackInfoChangedStatic, this).Get(),
        &playbackInfoToken);

    // 注册时间线改变事件
    currentSession->add_TimelinePropertiesChanged(
        Microsoft::WRL::Callback<
            ABI::Windows::Foundation::ITypedEventHandler<
                GlobalSystemMediaTransportControlsSession*,
                IInspectable*>>(
            &OnTimelinePropertiesChangedStatic, this).Get(),
        &timelineToken);
}

// 静态回调函数
HRESULT CALLBACK MediaSession::OnSessionChangedStatic(
    ABI::Windows::Media::Control::IGlobalSystemMediaTransportControlsSessionManager* sender,
    IInspectable* args,
    void* context)
{
    MediaSession* self = static_cast<MediaSession*>(context);
    return self->OnSessionChanged(sender);
}

HRESULT CALLBACK MediaSession::OnMediaPropertiesChangedStatic(
    ABI::Windows::Media::Control::IGlobalSystemMediaTransportControlsSession* sender,
    IInspectable* args,
    void* context)
{
    MediaSession* self = static_cast<MediaSession*>(context);
    return self->OnMediaPropertiesChanged(sender);
}

HRESULT CALLBACK MediaSession::OnPlaybackInfoChangedStatic(
    ABI::Windows::Media::Control::IGlobalSystemMediaTransportControlsSession* sender,
    IInspectable* args,
    void* context)
{
    MediaSession* self = static_cast<MediaSession*>(context);
    return self->OnPlaybackInfoChanged(sender);
}

HRESULT CALLBACK MediaSession::OnTimelinePropertiesChangedStatic(
    ABI::Windows::Media::Control::IGlobalSystemMediaTransportControlsSession* sender,
    IInspectable* args,
    void* context)
{
    MediaSession* self = static_cast<MediaSession*>(context);
    return self->OnTimelinePropertiesChanged(sender);
}

// 实例回调方法
HRESULT MediaSession::OnSessionChanged(
    ABI::Windows::Media::Control::IGlobalSystemMediaTransportControlsSessionManager* sender)
{
    QMetaObject::invokeMethod(this, [this]() {
        UpdateCurrentSession();
    }, Qt::QueuedConnection);
    return S_OK;
}

HRESULT MediaSession::OnMediaPropertiesChanged(
    ABI::Windows::Media::Control::IGlobalSystemMediaTransportControlsSession* sender)
{
    QMetaObject::invokeMethod(this, [this]() {
        PollMediaInfo();
    }, Qt::QueuedConnection);
    return S_OK;
}

HRESULT MediaSession::OnPlaybackInfoChanged(
    ABI::Windows::Media::Control::IGlobalSystemMediaTransportControlsSession* sender)
{
    QMetaObject::invokeMethod(this, [this]() {
        PlaybackStatus status = GetPlaybackStatus();
        emit playbackStatusChanged(status);

        if (status == PlaybackStatus::Playing || status == PlaybackStatus::Paused) {
            PollMediaInfo();
        }
    }, Qt::QueuedConnection);
    return S_OK;
}

HRESULT MediaSession::OnTimelinePropertiesChanged(
    ABI::Windows::Media::Control::IGlobalSystemMediaTransportControlsSession* sender)
{
    QMetaObject::invokeMethod(this, [this]() {
        PollMediaInfo();
    }, Qt::QueuedConnection);
    return S_OK;
}

MediaInfo MediaSession::GetCurrentMediaInfo()
{
    MediaInfo info;

    if (!currentSession) return info;

    try {
        // 使用C++/WinRT简化异步调用
        auto session = winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSession::GetForSessionId({});

        auto props = session.TryGetMediaPropertiesAsync().get();
        if (props) {
            info.title = QString::fromStdString(winrt::to_string(props.Title()));
            info.artist = QString::fromStdString(winrt::to_string(props.Artist()));
            info.albumTitle = QString::fromStdString(winrt::to_string(props.AlbumTitle()));

            // 获取时间线
            auto timeline = session.GetTimelineProperties();
            info.position = std::chrono::duration_cast<std::chrono::milliseconds>(timeline.Position()).count();
            info.duration = std::chrono::duration_cast<std::chrono::milliseconds>(timeline.EndTime()).count();

            emit mediaPropertiesChanged(info);
        }
    }
    catch (const winrt::hresult_error& e) {
        qWarning() << "GetCurrentMediaInfo failed:" << e.code();
    }

    return info;
}

PlaybackStatus MediaSession::GetPlaybackStatus()
{
    if (!currentSession) return PlaybackStatus::Closed;

    try {
        auto session = winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSession::GetForSessionId({});
        auto playbackInfo = session.GetPlaybackInfo();
        auto status = playbackInfo.PlaybackStatus();

        return static_cast<PlaybackStatus>(static_cast<int>(status));
    }
    catch (...) {
        return PlaybackStatus::Closed;
    }
}

bool MediaSession::SendPlaybackCommand(PlaybackCommand command)
{
    if (!currentSession) return false;

    try {
        auto session = winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSession::GetForSessionId({});

        switch (command) {
        case PlaybackCommand::Play:
            session.TryPlayAsync().get();
            break;
        case PlaybackCommand::Pause:
            session.TryPauseAsync().get();
            break;
        case PlaybackCommand::Stop:
            session.TryStopAsync().get();
            break;
        case PlaybackCommand::Next:
            session.TrySkipNextAsync().get();
            break;
        case PlaybackCommand::Previous:
            session.TrySkipPreviousAsync().get();
            break;
        }

        return true;
    }
    catch (...) {
        return false;
    }
}

void MediaSession::PollMediaInfo()
{
    if (!currentSession) return;

    PlaybackStatus status = GetPlaybackStatus();
    if (status == PlaybackStatus::Playing || status == PlaybackStatus::Paused) {
        GetCurrentMediaInfo();
    }
}

void MediaSession::UnregisterEvents()
{
    if (sessionManager && sessionChangedToken.value != 0) {
        sessionManager->remove_CurrentSessionChanged(sessionChangedToken);
    }

    if (currentSession) {
        if (mediaPropsToken.value != 0) {
            currentSession->remove_MediaPropertiesChanged(mediaPropsToken);
        }
        if (playbackInfoToken.value != 0) {
            currentSession->remove_PlaybackInfoChanged(playbackInfoToken);
        }
        if (timelineToken.value != 0) {
            currentSession->remove_TimelinePropertiesChanged(timelineToken);
        }
    }
}
