#include "mediasession.h"
#include "mediasession_private.h"

#include <QDateTime>
#include <QThread>
#include <QDebug>

MediaSession::MediaSession(QObject *parent)
    : QObject(parent)
{
    qRegisterMetaType<MediaInfo>("MediaInfo");
    qRegisterMetaType<PlaybackStatus>("PlaybackStatus");
    qRegisterMetaType<PlaybackCommand>("PlaybackCommand");

    m_workerThread = new QThread(this);
    m_worker = new MediaSessionWorker();
    m_worker->moveToThread(m_workerThread);

    connect(m_workerThread, &QThread::finished, m_worker, &QObject::deleteLater);

    connect(m_worker, &MediaSessionWorker::mediaInfoChanged, this, [this](const MediaInfo &info) {
        m_currentInfo = info;
        emit mediaInfoChanged(info);
    });
    connect(m_worker, &MediaSessionWorker::playbackStatusChanged, this, [this](PlaybackStatus status) {
        m_currentStatus = status;
        emit playbackStatusChanged(status);
    });
    connect(m_worker, &MediaSessionWorker::positionChanged, this, [this](qint64 pos) {
        m_currentInfo.position = pos;
        emit positionChanged(pos);
    });
    connect(m_worker, &MediaSessionWorker::currentMediaInfoUpdated, this, [this](const MediaInfo &info) {
        m_currentInfo = info;
        emit currentMediaInfoUpdated(info);
    });
    connect(m_worker, &MediaSessionWorker::sessionActiveChanged, this, &MediaSession::sessionActiveChanged);

    m_workerThread->start();
}

MediaSession::~MediaSession()
{
    if (m_worker) {
        QMetaObject::invokeMethod(m_worker, "shutdown", Qt::BlockingQueuedConnection);
    }
    if (m_workerThread) {
        m_workerThread->quit();
        m_workerThread->wait();
    }
}

bool MediaSession::initialize()
{
    if (!m_worker) return false;
    QMetaObject::invokeMethod(m_worker, "initialize", Qt::QueuedConnection);
    return true;
}

void MediaSession::requestTimelineUpdate()
{
    if (!m_worker) return;
    QMetaObject::invokeMethod(m_worker, "requestTimelineUpdate", Qt::QueuedConnection);
}

bool MediaSession::sendCommand(PlaybackCommand command)
{
    if (!m_worker) return false;
    QMetaObject::invokeMethod(m_worker, "sendCommand", Qt::QueuedConnection, Q_ARG(PlaybackCommand, command));
    return true;
}

void MediaSession::refresh()
{
    if (!m_worker) return;
    QMetaObject::invokeMethod(m_worker, "refresh", Qt::QueuedConnection);
}

