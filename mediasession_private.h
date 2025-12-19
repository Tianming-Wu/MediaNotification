#pragma once

#include "mediasession.h"

#include <QObject>
#include <QThread>
#include <QDateTime>
#include <QPixmap>
#include <atomic>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Storage.Streams.h>

using namespace winrt;
using namespace winrt::Windows::Media::Control;

constexpr qint64 UNKNOWN_DURATION_THRESHOLD = 9999999999999LL;

class MediaSessionWorker : public QObject
{
    Q_OBJECT
public:
    explicit MediaSessionWorker(QObject *parent = nullptr)
        : QObject(parent)
    {
    }

    ~MediaSessionWorker() override
    {
        shutdown();
    }

public slots:
    void initialize()
    {
        if (m_stopping.load()) return;
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        try {
            auto manager = GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
            if (!manager) {
                emit sessionActiveChanged(false);
                return;
            }
            m_sessionManager = manager;
            if (!setupSessionEvents()) {
                m_sessionManager = nullptr;
                emit sessionActiveChanged(false);
                return;
            }
            updateCurrentSession();
            emit sessionActiveChanged(m_currentSession != nullptr);
        } catch (const hresult_error &ex) {
            qWarning() << "Initialize failed:" << hStringToString(ex.message());
            m_sessionManager = nullptr;
            emit sessionActiveChanged(false);
        }
    }

    void shutdown()
    {
        m_stopping.store(true);
        cleanupCurrentSession();
        m_sessionManager = nullptr;
    }

    void refresh()
    {
        if (m_stopping.load()) return;
        if (m_currentSession) {
            fetchPlaybackStatus();
            fetchMediaProperties();
            fetchTimelineProperties();
        } else {
            updateCurrentSession();
        }
    }

    void requestTimelineUpdate()
    {
        if (m_stopping.load()) return;
        updateTimelineInBackground();
    }

    void sendCommand(PlaybackCommand command)
    {
        if (m_stopping.load() || !m_currentSession) return;
        try {
            switch (command) {
            case PlaybackCommand::Play:            m_currentSession.TryPlayAsync().get(); break;
            case PlaybackCommand::Pause:           m_currentSession.TryPauseAsync().get(); break;
            case PlaybackCommand::Stop:            m_currentSession.TryStopAsync().get(); break;
            case PlaybackCommand::Next:            m_currentSession.TrySkipNextAsync().get(); break;
            case PlaybackCommand::Previous:        m_currentSession.TrySkipPreviousAsync().get(); break;
            case PlaybackCommand::TogglePlayPause: m_currentSession.TryTogglePlayPauseAsync().get(); break;
            }
        } catch (const hresult_error &ex) {
            qWarning() << "Send command failed:" << hStringToString(ex.message());
        }
    }

signals:
    void mediaInfoChanged(const MediaInfo &info);
    void playbackStatusChanged(PlaybackStatus status);
    void positionChanged(qint64 position);
    void currentMediaInfoUpdated(const MediaInfo &info);
    void sessionActiveChanged(bool active);

private:
    GlobalSystemMediaTransportControlsSessionManager m_sessionManager{ nullptr };
    GlobalSystemMediaTransportControlsSession m_currentSession{ nullptr };

    MediaInfo m_currentInfo;
    PlaybackStatus m_currentStatus = PlaybackStatus::Stopped;

    winrt::event_token m_sessionChangedToken{};
    winrt::event_token m_mediaPropsToken{};
    winrt::event_token m_playbackInfoToken{};
    winrt::event_token m_timelineToken{};

    qint64 m_lastFetchedPosition = 0;
    qint64 m_lastFetchTime = 0;
    PlaybackStatus m_lastStatusForPosition = PlaybackStatus::Stopped;

    std::atomic_bool m_stopping{false};

    void updateCurrentSession()
    {
        if (m_stopping.load()) return;
        cleanupCurrentSession();
        if (!m_sessionManager) return;

        try {
            m_currentSession = m_sessionManager.GetCurrentSession();
            if (m_currentSession) {
                if (setupMediaEvents()) {
                    fetchPlaybackStatus();
                    fetchMediaProperties();
                    fetchTimelineProperties();
                }
            }
        } catch (const hresult_error &ex) {
            qWarning() << "Update current session failed:" << hStringToString(ex.message());
            m_currentSession = nullptr;
        }
    }

    void cleanupCurrentSession()
    {
        if (!m_currentSession) return;
        try {
            if (m_mediaPropsToken) {
                m_currentSession.MediaPropertiesChanged(m_mediaPropsToken);
                m_mediaPropsToken = {};
            }
            if (m_playbackInfoToken) {
                m_currentSession.PlaybackInfoChanged(m_playbackInfoToken);
                m_playbackInfoToken = {};
            }
            if (m_timelineToken) {
                m_currentSession.TimelinePropertiesChanged(m_timelineToken);
                m_timelineToken = {};
            }
            m_currentSession = nullptr;
        } catch (const hresult_error &ex) {
            qWarning() << "Cleanup current session failed:" << hStringToString(ex.message());
            m_currentSession = nullptr;
        }
    }

    bool setupSessionEvents()
    {
        try {
            if (!m_sessionManager) return false;
            m_sessionChangedToken = m_sessionManager.CurrentSessionChanged(
                [this](const GlobalSystemMediaTransportControlsSessionManager&, const CurrentSessionChangedEventArgs&) {
                    if (m_stopping.load()) return;
                    QMetaObject::invokeMethod(this, [this]() {
                        if (m_stopping.load()) return;
                        updateCurrentSession();
                        emit sessionActiveChanged(m_currentSession != nullptr);
                    }, Qt::QueuedConnection);
                });
            return true;
        } catch (const hresult_error &ex) {
            qWarning() << "Setup session events failed:" << hStringToString(ex.message());
            return false;
        }
    }

    bool setupMediaEvents()
    {
        try {
            if (!m_currentSession) return false;

            m_mediaPropsToken = m_currentSession.MediaPropertiesChanged(
                [this](const GlobalSystemMediaTransportControlsSession&, const MediaPropertiesChangedEventArgs&) {
                    if (m_stopping.load()) return;
                    QMetaObject::invokeMethod(this, [this]() {
                        if (m_stopping.load()) return;
                        fetchMediaProperties();
                    }, Qt::QueuedConnection);
                });

            m_playbackInfoToken = m_currentSession.PlaybackInfoChanged(
                [this](const GlobalSystemMediaTransportControlsSession&, const PlaybackInfoChangedEventArgs&) {
                    if (m_stopping.load()) return;
                    QMetaObject::invokeMethod(this, [this]() {
                        if (m_stopping.load()) return;
                        fetchPlaybackStatus();
                    }, Qt::QueuedConnection);
                });

            m_timelineToken = m_currentSession.TimelinePropertiesChanged(
                [this](const GlobalSystemMediaTransportControlsSession&, const TimelinePropertiesChangedEventArgs&) {
                    if (m_stopping.load()) return;
                    QMetaObject::invokeMethod(this, [this]() {
                        if (m_stopping.load()) return;
                        fetchTimelineProperties();
                    }, Qt::QueuedConnection);
                });

            return true;
        } catch (const hresult_error &ex) {
            qWarning() << "Setup media events failed:" << hStringToString(ex.message());
            return false;
        }
    }

    void fetchMediaProperties()
    {
        if (m_stopping.load() || !m_currentSession) return;
        try {
            auto props = m_currentSession.TryGetMediaPropertiesAsync().get();
            if (!props) return;

            MediaInfo newInfo;
            newInfo.title = hStringToString(props.Title());
            newInfo.artist = hStringToString(props.Artist());
            newInfo.album = hStringToString(props.AlbumTitle());

            try {
                auto thumbRef = props.Thumbnail();
                if (thumbRef) {
                    auto randomStream = thumbRef.OpenReadAsync().get();
                    if (randomStream) {
                        winrt::Windows::Storage::Streams::DataReader reader(randomStream);
                        auto size = static_cast<uint32_t>(randomStream.Size());
                        reader.LoadAsync(size).get();
                        std::vector<uint8_t> bytes(size);
                        reader.ReadBytes(winrt::array_view<uint8_t>(bytes));
                        QPixmap pix;
                        if (pix.loadFromData(bytes.data(), static_cast<uint>(bytes.size()))) {
                            newInfo.thumbnail = pix;
                        }
                    }
                }
            } catch (const hresult_error &ex) {
                qWarning() << "Read thumbnail failed:" << hStringToString(ex.message());
            }

            if (newInfo.title != m_currentInfo.title ||
                newInfo.artist != m_currentInfo.artist ||
                newInfo.album != m_currentInfo.album ||
                (!newInfo.thumbnail.isNull() && newInfo.thumbnail.cacheKey() != m_currentInfo.thumbnail.cacheKey())) {

                m_currentInfo = newInfo;
                emit mediaInfoChanged(m_currentInfo);
            }
        } catch (const hresult_error &ex) {
            qWarning() << "Get media properties failed:" << hStringToString(ex.message());
        }
    }

    void fetchPlaybackStatus()
    {
        if (m_stopping.load()) return;
        try {
            if (!m_currentSession) {
                if (m_currentStatus != PlaybackStatus::Stopped) {
                    m_currentStatus = PlaybackStatus::Stopped;
                    emit playbackStatusChanged(m_currentStatus);
                }
                return;
            }

            auto playbackInfo = m_currentSession.GetPlaybackInfo();
            if (playbackInfo) {
                auto status = playbackInfo.PlaybackStatus();
                PlaybackStatus newStatus;
                switch (status) {
                case GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing:  newStatus = PlaybackStatus::Playing; break;
                case GlobalSystemMediaTransportControlsSessionPlaybackStatus::Paused:   newStatus = PlaybackStatus::Paused; break;
                case GlobalSystemMediaTransportControlsSessionPlaybackStatus::Changing: newStatus = PlaybackStatus::Changing; break;
                default: newStatus = PlaybackStatus::Stopped; break;
                }
                if (newStatus != m_currentStatus) {
                    m_currentStatus = newStatus;
                    emit playbackStatusChanged(m_currentStatus);
                }
            }
        } catch (const hresult_error &ex) {
            qWarning() << "Fetch playback status failed:" << hStringToString(ex.message());
        }
    }

    void fetchTimelineProperties()
    {
        if (m_stopping.load() || !m_currentSession) return;
        try {
            auto timeline = m_currentSession.GetTimelineProperties();
            if (timeline) {
                auto position = timeline.Position();
                auto endTime = timeline.EndTime();

                qint64 newPosition = timeSpanToMilliseconds(position.count());
                qint64 newDuration = timeSpanToMilliseconds(endTime.count());

                if (newDuration > UNKNOWN_DURATION_THRESHOLD) {
                    newDuration = 0;
                }

                m_lastFetchedPosition = newPosition;
                m_lastFetchTime = QDateTime::currentMSecsSinceEpoch();
                m_lastStatusForPosition = m_currentStatus;

                if (newPosition != m_currentInfo.position) {
                    m_currentInfo.position = newPosition;
                    emit positionChanged(m_currentInfo.position);
                }
                if (newDuration != m_currentInfo.duration) {
                    m_currentInfo.duration = newDuration;
                }
            }
        } catch (const hresult_error &ex) {
            qWarning() << "Fetch timeline properties failed:" << hStringToString(ex.message());
        }
    }

    void updateTimelineInBackground()
    {
        if (m_stopping.load() || !m_currentSession) return;
        try {
            qint64 currentTime = QDateTime::currentMSecsSinceEpoch();
            auto timeline = m_currentSession.GetTimelineProperties();
            if (timeline) {
                auto position = timeline.Position();
                auto endTime = timeline.EndTime();

                qint64 wrPosition = timeSpanToMilliseconds(position.count());
                qint64 wrDuration = timeSpanToMilliseconds(endTime.count());

                if (wrDuration > UNKNOWN_DURATION_THRESHOLD) {
                    wrDuration = 0;
                }

                if (wrPosition != m_lastFetchedPosition) {
                    m_lastFetchedPosition = wrPosition;
                    m_lastFetchTime = currentTime;
                } else {
                    if (m_currentStatus == PlaybackStatus::Playing) {
                        qint64 elapsed = currentTime - m_lastFetchTime;
                        wrPosition = m_lastFetchedPosition + elapsed;
                    } else {
                        wrPosition = m_lastFetchedPosition;
                    }
                }

                m_currentInfo.position = wrPosition;
                m_currentInfo.duration = wrDuration;
                emit currentMediaInfoUpdated(m_currentInfo);
            }
        } catch (const hresult_error &ex) {
            qWarning() << "Update timeline in background failed:" << hStringToString(ex.message());
        }
    }

    QString hStringToString(const hstring& hstr) const
    {
        return QString::fromStdWString(std::wstring(hstr));
    }

    qint64 timeSpanToMilliseconds(long long duration) const
    {
        return duration / 10000;
    }
};
