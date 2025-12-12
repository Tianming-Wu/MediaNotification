#include "mediasession.h"
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Storage.Streams.h>
#include <string>
#include <QDebug>
#include <QtConcurrent>
#include <QPixmap>
#include <QImage>

using namespace winrt;
using namespace winrt::Windows::Media::Control;
using namespace winrt::Windows::Foundation;

MediaSession::MediaSession(QObject *parent)
    : QObject(parent)
{
}

MediaSession::~MediaSession()
{
    cleanupCurrentSession();
}

bool MediaSession::initialize()
{
    // 在线程池中执行初始化
    QFuture<void> _ = QtConcurrent::run([this]() {
        try {
            // 在线程池线程上请求会话管理器（自动 MTA）
            auto manager = GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();

            if (!manager) {
                QMetaObject::invokeMethod(this, [this]() {
                    qWarning() << "Failed to get session manager";
                    emit sessionActiveChanged(false);
                }, Qt::QueuedConnection);
                return;
            }

            m_sessionManager = manager;

            // 设置会话改变事件
            if (!setupSessionEvents()) {
                qWarning() << "Failed to setup session events";
                m_sessionManager = nullptr;
                QMetaObject::invokeMethod(this, [this]() {
                    emit sessionActiveChanged(false);
                }, Qt::QueuedConnection);
                return;
            }

            // 获取当前会话
            updateCurrentSession();

            QMetaObject::invokeMethod(this, [this]() {
                qDebug() << "MediaSession initialized successfully";
            }, Qt::QueuedConnection);
        }
        catch (const hresult_error &ex) {
            qWarning() << "Initialize failed:" << hStringToString(ex.message());
            m_sessionManager = nullptr;
            QMetaObject::invokeMethod(this, [this]() {
                emit sessionActiveChanged(false);
            }, Qt::QueuedConnection);
        }
    });

    return true;
}

bool MediaSession::setupSessionEvents()
{
    try {
        if (!m_sessionManager) {
            return false;
        }

        // 注册会话改变事件
        m_sessionChangedToken = m_sessionManager.CurrentSessionChanged(
            [this](const GlobalSystemMediaTransportControlsSessionManager& sender, const CurrentSessionChangedEventArgs& args) {
                handleSessionChanged();
            });

        return true;
    }
    catch (const hresult_error &ex) {
        qWarning() << "Setup session events failed:" << hStringToString(ex.message());
        return false;
    }
}

void MediaSession::updateCurrentSession()
{
    QFuture<void> _ = QtConcurrent::run([this]() {
        try {
            cleanupCurrentSession();

            if (!m_sessionManager) {
                return;
            }

            m_currentSession = m_sessionManager.GetCurrentSession();

            if (m_currentSession) {
                // 设置媒体事件监听
                if (setupMediaEvents()) {
                    // 立即获取当前状态
                    fetchPlaybackStatus();
                    fetchMediaProperties();
                    fetchTimelineProperties();
                }
                QMetaObject::invokeMethod(this, [this]() {
                    emit sessionActiveChanged(true);
                }, Qt::QueuedConnection);
            } else {
                QMetaObject::invokeMethod(this, [this]() {
                    emit sessionActiveChanged(false);
                }, Qt::QueuedConnection);
            }
        }
        catch (const hresult_error &ex) {
            qWarning() << "Update current session failed:" << hStringToString(ex.message());
            m_currentSession = nullptr;
            QMetaObject::invokeMethod(this, [this]() {
                emit sessionActiveChanged(false);
            }, Qt::QueuedConnection);
        }
    });
}

void MediaSession::cleanupCurrentSession()
{
    try {
        if (!m_currentSession) {
            return;
        }

        // 移除事件监听
        if (m_mediaPropsToken) {
            m_currentSession.MediaPropertiesChanged(m_mediaPropsToken);
        }
        if (m_playbackInfoToken) {
            m_currentSession.PlaybackInfoChanged(m_playbackInfoToken);
        }
        if (m_timelineToken) {
            m_currentSession.TimelinePropertiesChanged(m_timelineToken);
        }

        m_currentSession = nullptr;
    }
    catch (const hresult_error &ex) {
        qWarning() << "Cleanup current session failed:" << hStringToString(ex.message());
        m_currentSession = nullptr;
    }
}

bool MediaSession::setupMediaEvents()
{
    try {
        if (!m_currentSession) {
            return false;
        }

        // 媒体属性改变事件
        m_mediaPropsToken = m_currentSession.MediaPropertiesChanged(
            [this](const GlobalSystemMediaTransportControlsSession& sender, const MediaPropertiesChangedEventArgs& args) {
                handleMediaPropertiesChanged();
            });

        // 播放信息改变事件
        m_playbackInfoToken = m_currentSession.PlaybackInfoChanged(
            [this](const GlobalSystemMediaTransportControlsSession& sender, const PlaybackInfoChangedEventArgs& args) {
                handlePlaybackInfoChanged();
            });

        // 时间线改变事件
        m_timelineToken = m_currentSession.TimelinePropertiesChanged(
            [this](const GlobalSystemMediaTransportControlsSession& sender, const TimelinePropertiesChangedEventArgs& args) {
                handleTimelinePropertiesChanged();
            });

        return true;
    }
    catch (const hresult_error &ex) {
        qWarning() << "Setup media events failed:" << hStringToString(ex.message());
        return false;
    }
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
    QFuture<void> _ = QtConcurrent::run([this]() {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        if (!m_currentSession) return;

        try {
            auto asyncOp = m_currentSession.TryGetMediaPropertiesAsync();
            asyncOp.Completed([this](const IAsyncOperation<GlobalSystemMediaTransportControlsSessionMediaProperties>& op, AsyncStatus status) {
                try {
                    if (status == AsyncStatus::Completed) {
                        auto props = op.GetResults();
                        if (props) {
                            MediaInfo newInfo;

                            // 获取标题
                            newInfo.title = hStringToString(props.Title());

                            // 获取艺术家
                            newInfo.artist = hStringToString(props.Artist());

                            // 获取专辑
                            newInfo.album = hStringToString(props.AlbumTitle());

                            // 尝试读取缩略图（预览图片）
                            try {
                                auto thumbRef = props.Thumbnail();
                                if (thumbRef) {
                                    auto streamOp = thumbRef.OpenReadAsync();
                                    auto randomStream = streamOp.get();
                                    if (randomStream) {
                                        // 使用 DataReader 读取字节
                                        winrt::Windows::Storage::Streams::DataReader reader(randomStream);
                                        auto size = static_cast<uint32_t>(randomStream.Size());
                                        reader.LoadAsync(size).get();
                                        std::vector<uint8_t> bytes(size);
                                        reader.ReadBytes(winrt::array_view<uint8_t>(bytes));
                                        // 转换为 QPixmap
                                        QPixmap pix;
                                        if (pix.loadFromData(bytes.data(), static_cast<uint>(bytes.size()))) {
                                            newInfo.thumbnail = pix;
                                        }
                                    }
                                }
                            } catch (const hresult_error &ex) {
                                qWarning() << "Read thumbnail failed:" << hStringToString(ex.message());
                            }

                            // 只有当信息有变化时才发送信号
                            if (newInfo.title != m_currentInfo.title ||
                                newInfo.artist != m_currentInfo.artist ||
                                newInfo.album != m_currentInfo.album ||
                                (!newInfo.thumbnail.isNull() && newInfo.thumbnail.cacheKey() != m_currentInfo.thumbnail.cacheKey())) {

                                m_currentInfo = newInfo;
                                QMetaObject::invokeMethod(this, [this]() {
                                    emit mediaInfoChanged(m_currentInfo);
                                }, Qt::QueuedConnection);
                            }
                        }
                    }
                }
                catch (const hresult_error &ex) {
                    qWarning() << "Get media properties failed:" << hStringToString(ex.message());
                }
            });
        }
        catch (const hresult_error &ex) {
            qWarning() << "Fetch media properties failed:" << hStringToString(ex.message());
        }
    });
}

void MediaSession::fetchPlaybackStatus()
{
    QFuture<void> _ = QtConcurrent::run([this]() {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        try {
            if (!m_currentSession) {
                if (m_currentStatus != PlaybackStatus::Stopped) {
                    m_currentStatus = PlaybackStatus::Stopped;
                    QMetaObject::invokeMethod(this, [this]() {
                        emit playbackStatusChanged(m_currentStatus);
                    }, Qt::QueuedConnection);
                }
                return;
            }

            auto playbackInfo = m_currentSession.GetPlaybackInfo();
            if (playbackInfo) {
                auto status = playbackInfo.PlaybackStatus();

                PlaybackStatus newStatus;
                switch (status) {
                case GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing:
                    newStatus = PlaybackStatus::Playing;
                    break;
                case GlobalSystemMediaTransportControlsSessionPlaybackStatus::Paused:
                    newStatus = PlaybackStatus::Paused;
                    break;
                case GlobalSystemMediaTransportControlsSessionPlaybackStatus::Changing:
                    newStatus = PlaybackStatus::Changing;
                    break;
                default:
                    newStatus = PlaybackStatus::Stopped;
                    break;
                }

                if (newStatus != m_currentStatus) {
                    m_currentStatus = newStatus;
                    QMetaObject::invokeMethod(this, [this]() {
                        emit playbackStatusChanged(m_currentStatus);
                    }, Qt::QueuedConnection);
                }
            }
        }
        catch (const hresult_error &ex) {
            qWarning() << "Fetch playback status failed:" << hStringToString(ex.message());
        }
    });
}

void MediaSession::fetchTimelineProperties()
{
    QFuture<void> _ = QtConcurrent::run([this]() {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        if (!m_currentSession) return;

        try {
            auto timeline = m_currentSession.GetTimelineProperties();
            if (timeline) {
                auto position = timeline.Position();
                auto endTime = timeline.EndTime();

                qint64 newPosition = timeSpanToMilliseconds(position.count());
                qint64 newDuration = timeSpanToMilliseconds(endTime.count());

                if (newPosition != m_currentInfo.position) {
                    m_currentInfo.position = newPosition;
                    QMetaObject::invokeMethod(this, [this]() {
                        emit positionChanged(m_currentInfo.position);
                    }, Qt::QueuedConnection);
                }

                if (newDuration != m_currentInfo.duration) {
                    m_currentInfo.duration = newDuration;
                }
            }
        }
        catch (const hresult_error &ex) {
            qWarning() << "Fetch timeline properties failed:" << hStringToString(ex.message());
        }
    });
}

bool MediaSession::sendCommand(PlaybackCommand command)
{
    if (!m_currentSession) return false;

    QFuture<void> _ = QtConcurrent::run([this, command]() {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        try {
            switch (command) {
            case PlaybackCommand::Play:
                m_currentSession.TryPlayAsync();
                break;
            case PlaybackCommand::Pause:
                m_currentSession.TryPauseAsync();
                break;
            case PlaybackCommand::Stop:
                m_currentSession.TryStopAsync();
                break;
            case PlaybackCommand::Next:
                m_currentSession.TrySkipNextAsync();
                break;
            case PlaybackCommand::Previous:
                m_currentSession.TrySkipPreviousAsync();
                break;
            }
        }
        catch (const hresult_error &ex) {
            qWarning() << "Send command failed:" << hStringToString(ex.message());
        }
    });

    return true;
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

QString MediaSession::hStringToString(const hstring& hstr) const
{
    return QString::fromStdWString(std::wstring(hstr));
}

qint64 MediaSession::timeSpanToMilliseconds(long long duration) const
{
    // Windows TimeSpan单位是100纳秒 (10^-7秒)
    // 转换为毫秒: duration / 10,000
    return duration / 10000;
}
