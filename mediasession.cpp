#include "mediasession.h"
#include <windows.h>
#include <wrl.h>
#include <wrl/client.h>
#include <roapi.h>
#include <windows.media.control.h>
#include <QDebug>

// 简化COM智能指针
template<typename T>
using ComPtr = Microsoft::WRL::ComPtr<T>;

using namespace ABI::Windows::Media::Control;
using namespace ABI::Windows::Foundation;

// GUID定义
namespace {
// GlobalSystemMediaTransportControlsSessionManager
const GUID CLSID_GlobalSystemMediaTransportControlsSessionManager =
    {0x99FA3FF4, 0x1742, 0x42E6, {0x81, 0xE8, 0x31, 0xF8, 0x48, 0xA4, 0x8F, 0x6C}};

// const IID IID_IGlobalSystemMediaTransportControlsSessionManager =
//     {0xddb0472d, 0xc911, 0x4a1f, {0x86, 0xd9, 0xdc, 0x3d, 0x9a, 0x4f, 0x8c, 0x4d}};
}

// 异步回调模板
template<typename TResult>
class MediaAsyncCallback : public Microsoft::WRL::RuntimeClass<
                               Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
                               ABI::Windows::Foundation::IAsyncOperationCompletedHandler<TResult>>
{
public:
    MediaAsyncCallback(std::function<void(ABI::Windows::Foundation::IAsyncOperation<TResult>*)> callback)
        : m_callback(std::move(callback)) {}

    HRESULT STDMETHODCALLTYPE Invoke(
        ABI::Windows::Foundation::IAsyncOperation<TResult>* asyncOp,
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

MediaSession::MediaSession(QObject *parent)
    : QObject(parent)
{
    // qt had probably initialized somewhere else.
    // if (!initializeCom()) {
    //     qWarning() << "Failed to initialize COM";
    // }
}

MediaSession::~MediaSession()
{
    cleanupCom();
}

bool MediaSession::initializeCom()
{
    HRESULT hr = RoInitialize(RO_INIT_MULTITHREADED);
    if (FAILED(hr)) {
        qWarning() << "RoInitialize failed:" << hr;
        return false;
    }
    return true;
}

void MediaSession::cleanupCom()
{
    cleanupCurrentSession();

    // 释放会话管理器
    if (m_sessionManager) {
        auto manager = static_cast<IGlobalSystemMediaTransportControlsSessionManager*>(m_sessionManager);
        if (m_sessionChangedCookie.value != 0) {
            manager->remove_CurrentSessionChanged(m_sessionChangedCookie);
        }
        manager->Release();
        m_sessionManager = nullptr;
    }

    RoUninitialize();
}

bool MediaSession::initialize()
{
    if (m_sessionManager) {
        return true; // 已经初始化
    }

    // 创建会话管理器
    IGlobalSystemMediaTransportControlsSessionManager* manager = nullptr;
    HRESULT hr = CoCreateInstance(
        CLSID_GlobalSystemMediaTransportControlsSessionManager,
        nullptr,
        CLSCTX_INPROC_SERVER,
        IID_IGlobalSystemMediaTransportControlsSessionManager,
        reinterpret_cast<void**>(&manager)
        );

    if (FAILED(hr) || !manager) {
        qWarning() << "Failed to create session manager:" << hr;
        return false;
    }

    m_sessionManager = manager;

    // 设置会话改变事件
    if (!setupSessionEvents()) {
        qWarning() << "Failed to setup session events";
        cleanupCom();
        return false;
    }

    // 获取当前会话
    updateCurrentSession();

    return true;
}

bool MediaSession::setupSessionEvents()
{
    auto manager = static_cast<IGlobalSystemMediaTransportControlsSessionManager*>(m_sessionManager);

    // 创建回调
    auto callback = Microsoft::WRL::Callback<
                        ABI::Windows::Foundation::ITypedEventHandler<
                            GlobalSystemMediaTransportControlsSessionManager*,
                            CurrentSessionChangedEventArgs*>>(
                        [this](auto* sender, auto* args) -> HRESULT {
                            handleSessionChanged();
                            return S_OK;
                        }).Get();

    EventRegistrationToken token;
    HRESULT hr = manager->add_CurrentSessionChanged(callback, &token);

    if (FAILED(hr)) {
        qWarning() << "Failed to register session changed event:" << hr;
        return false;
    }

    m_sessionChangedCookie = token;
    return true;
}

void MediaSession::updateCurrentSession()
{
    cleanupCurrentSession();

    if (!m_sessionManager) return;

    auto manager = static_cast<IGlobalSystemMediaTransportControlsSessionManager*>(m_sessionManager);
    IGlobalSystemMediaTransportControlsSession* session = nullptr;

    HRESULT hr = manager->GetCurrentSession(&session);
    if (SUCCEEDED(hr) && session) {
        m_currentSession = session;

        // 设置媒体事件监听
        if (setupMediaEvents()) {
            // 立即获取当前状态
            fetchPlaybackStatus();
            fetchMediaProperties();
            fetchTimelineProperties();
        }
    } else {
        m_currentSession = nullptr;
        emit sessionActiveChanged(false);
    }
}

void MediaSession::cleanupCurrentSession()
{
    if (!m_currentSession) return;

    auto session = static_cast<IGlobalSystemMediaTransportControlsSession*>(m_currentSession);

    // 移除事件监听
    if (m_mediaPropsCookie.value != 0) {
        session->remove_MediaPropertiesChanged(m_mediaPropsCookie);
    }
    if (m_playbackInfoCookie.value != 0) {
        session->remove_PlaybackInfoChanged(m_playbackInfoCookie);
    }
    if (m_timelineCookie.value != 0) {
        session->remove_TimelinePropertiesChanged(m_timelineCookie);
    }

    session->Release();
    m_currentSession = nullptr;
}

bool MediaSession::setupMediaEvents()
{
    if (!m_currentSession) return false;

    auto session = static_cast<IGlobalSystemMediaTransportControlsSession*>(m_currentSession);

    // 媒体属性改变事件
    auto mediaCallback = Microsoft::WRL::Callback<
                             ABI::Windows::Foundation::ITypedEventHandler<
                                 GlobalSystemMediaTransportControlsSession*,
                                 MediaPropertiesChangedEventArgs*>>(
                             [this](auto* sender, auto* args) -> HRESULT {
                                 handleMediaPropertiesChanged();
                                 return S_OK;
                             }).Get();

    EventRegistrationToken token;
    HRESULT hr = session->add_MediaPropertiesChanged(mediaCallback, &token);
    if (SUCCEEDED(hr)) {
        m_mediaPropsCookie = token;
    }

    // 播放信息改变事件
    auto playbackCallback = Microsoft::WRL::Callback<
                                ABI::Windows::Foundation::ITypedEventHandler<
                                    GlobalSystemMediaTransportControlsSession*,
                                    PlaybackInfoChangedEventArgs*>>(
                                [this](auto* sender, auto* args) -> HRESULT {
                                    handlePlaybackInfoChanged();
                                    return S_OK;
                                }).Get();

    hr = session->add_PlaybackInfoChanged(playbackCallback, &token);
    if (SUCCEEDED(hr)) {
        m_playbackInfoCookie = token;
    }

    // 时间线改变事件
    auto timelineCallback = Microsoft::WRL::Callback<
                                ABI::Windows::Foundation::ITypedEventHandler<
                                    GlobalSystemMediaTransportControlsSession*,
                                    TimelinePropertiesChangedEventArgs*>>(
                                [this](auto* sender, auto* args) -> HRESULT {
                                    handleTimelinePropertiesChanged();
                                    return S_OK;
                                }).Get();

    hr = session->add_TimelinePropertiesChanged(timelineCallback, &token);
    if (SUCCEEDED(hr)) {
        m_timelineCookie = token;
    }

    return true;
}

void MediaSession::handleSessionChanged()
{
    QMetaObject::invokeMethod(this, [this]() {
        updateCurrentSession();
        emit sessionActiveChanged(m_currentSession != nullptr);
    }, Qt::QueuedConnection);
}

void MediaSession::handleMediaPropertiesChanged()
{
    QMetaObject::invokeMethod(this, [this]() {
        fetchMediaProperties();
    }, Qt::QueuedConnection);
}

void MediaSession::handlePlaybackInfoChanged()
{
    QMetaObject::invokeMethod(this, [this]() {
        fetchPlaybackStatus();
    }, Qt::QueuedConnection);
}

void MediaSession::handleTimelinePropertiesChanged()
{
    QMetaObject::invokeMethod(this, [this]() {
        fetchTimelineProperties();
    }, Qt::QueuedConnection);
}

void MediaSession::fetchMediaProperties()
{
    if (!m_currentSession) return;

    auto session = static_cast<IGlobalSystemMediaTransportControlsSession*>(m_currentSession);

    // 异步获取媒体属性
    IAsyncOperation<GlobalSystemMediaTransportControlsSessionMediaProperties*>* asyncOp = nullptr;
    HRESULT hr = session->TryGetMediaPropertiesAsync(&asyncOp);

    if (SUCCEEDED(hr) && asyncOp) {
        // 设置完成回调
        auto callback = Microsoft::WRL::Make<MediaAsyncCallback<
            GlobalSystemMediaTransportControlsSessionMediaProperties*>>(
            [this](IAsyncOperation<GlobalSystemMediaTransportControlsSessionMediaProperties*>* op) {
                processMediaPropertiesAsync(op);
            });

        asyncOp->put_Completed(callback.Get());
        asyncOp->Release();
    }
}

void MediaSession::processMediaPropertiesAsync(void* asyncOp)
{
    auto operation = static_cast<IAsyncOperation<GlobalSystemMediaTransportControlsSessionMediaProperties*>*>(asyncOp);

    IGlobalSystemMediaTransportControlsSessionMediaProperties* props = nullptr;
    HRESULT hr = operation->GetResults(&props);

    if (SUCCEEDED(hr) && props) {
        processMediaPropertiesResult(props);
        props->Release();
    }

    operation->Release();
}

void MediaSession::processMediaPropertiesResult(void* mediaProperties)
{
    auto props = static_cast<IGlobalSystemMediaTransportControlsSessionMediaProperties*>(mediaProperties);

    MediaInfo newInfo;

    // 获取标题
    HSTRING hTitle = nullptr;
    if (SUCCEEDED(props->get_Title(&hTitle))) {
        newInfo.title = hStringToString(hTitle);
        if (hTitle) WindowsDeleteString(hTitle);
    }

    // 获取艺术家
    HSTRING hArtist = nullptr;
    if (SUCCEEDED(props->get_Artist(&hArtist))) {
        newInfo.artist = hStringToString(hArtist);
        if (hArtist) WindowsDeleteString(hArtist);
    }

    // 获取专辑
    HSTRING hAlbum = nullptr;
    if (SUCCEEDED(props->get_AlbumTitle(&hAlbum))) {
        newInfo.album = hStringToString(hAlbum);
        if (hAlbum) WindowsDeleteString(hAlbum);
    }

    // 只有当信息有变化时才发送信号
    if (newInfo.title != m_currentInfo.title ||
        newInfo.artist != m_currentInfo.artist ||
        newInfo.album != m_currentInfo.album) {

        m_currentInfo = newInfo;
        emit mediaInfoChanged(newInfo);
    }
}

void MediaSession::fetchPlaybackStatus()
{
    if (!m_currentSession) {
        if (m_currentStatus != PlaybackStatus::Stopped) {
            m_currentStatus = PlaybackStatus::Stopped;
            emit playbackStatusChanged(m_currentStatus);
        }
        return;
    }

    auto session = static_cast<IGlobalSystemMediaTransportControlsSession*>(m_currentSession);
    IGlobalSystemMediaTransportControlsSessionPlaybackInfo* playbackInfo = nullptr;

    HRESULT hr = session->GetPlaybackInfo(&playbackInfo);
    if (SUCCEEDED(hr) && playbackInfo) {
        GlobalSystemMediaTransportControlsSessionPlaybackStatus status;
        hr = playbackInfo->get_PlaybackStatus(&status);

        if (SUCCEEDED(hr)) {
            PlaybackStatus newStatus;
            switch (status) {
            case GlobalSystemMediaTransportControlsSessionPlaybackStatus_Playing:
                newStatus = PlaybackStatus::Playing;
                break;
            case GlobalSystemMediaTransportControlsSessionPlaybackStatus_Paused:
                newStatus = PlaybackStatus::Paused;
                break;
            case GlobalSystemMediaTransportControlsSessionPlaybackStatus_Changing:
                newStatus = PlaybackStatus::Changing;
                break;
            default:
                newStatus = PlaybackStatus::Stopped;
                break;
            }

            if (newStatus != m_currentStatus) {
                m_currentStatus = newStatus;
                emit playbackStatusChanged(newStatus);
            }
        }

        playbackInfo->Release();
    }
}

void MediaSession::fetchTimelineProperties()
{
    if (!m_currentSession) return;

    auto session = static_cast<IGlobalSystemMediaTransportControlsSession*>(m_currentSession);
    IGlobalSystemMediaTransportControlsSessionTimelineProperties* timeline = nullptr;

    HRESULT hr = session->GetTimelineProperties(&timeline);
    if (SUCCEEDED(hr) && timeline) {
        TimeSpan position, duration;
        timeline->get_Position(&position);
        timeline->get_EndTime(&duration);

        qint64 newPosition = timeSpanToMilliseconds(position.Duration);
        qint64 newDuration = timeSpanToMilliseconds(duration.Duration);

        if (newPosition != m_currentInfo.position) {
            m_currentInfo.position = newPosition;
            emit positionChanged(newPosition);
        }

        if (newDuration != m_currentInfo.duration) {
            m_currentInfo.duration = newDuration;
        }

        timeline->Release();
    }
}

bool MediaSession::sendCommand(PlaybackCommand command)
{
    if (!m_currentSession) return false;

    auto session = static_cast<IGlobalSystemMediaTransportControlsSession*>(m_currentSession);
    IAsyncOperation<bool>* asyncOperation = nullptr;
    HRESULT hr = E_FAIL;

    switch (command) {
    case PlaybackCommand::Play:
        hr = session->TryPlayAsync(&asyncOperation);
        break;
    case PlaybackCommand::Pause:
        hr = session->TryPauseAsync(&asyncOperation);
        break;
    case PlaybackCommand::Stop:
        hr = session->TryStopAsync(&asyncOperation);
        break;
    case PlaybackCommand::Next:
        hr = session->TrySkipNextAsync(&asyncOperation);
        break;
    case PlaybackCommand::Previous:
        hr = session->TrySkipPreviousAsync(&asyncOperation);
        break;
    }

    if (asyncOperation) {
        asyncOperation->Release();
    }

    return SUCCEEDED(hr);
}

void MediaSession::refresh()
{
    if (m_currentSession) {
        fetchPlaybackStatus();
        fetchMediaProperties();
        fetchTimelineProperties();
    } else {
        // 如果当前没有会话，尝试更新
        updateCurrentSession();
    }
}

QString MediaSession::hStringToString(void* hstring) const
{
    if (!hstring) return QString();

    auto hstr = static_cast<HSTRING>(hstring);
    UINT32 length = 0;
    PCWSTR str = WindowsGetStringRawBuffer(hstr, &length);

    return QString::fromWCharArray(str, static_cast<int>(length));
}

qint64 MediaSession::timeSpanToMilliseconds(long long duration) const
{
    // Windows TimeSpan单位是100纳秒 (10^-7秒)
    // 转换为毫秒: duration / 10,000
    return duration / 10000;
}
