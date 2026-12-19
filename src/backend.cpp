#include "backend.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QStandardPaths>
#include <algorithm>
#include <cmath>

namespace {

constexpr int kFadeOutDurationMs = 2500;
constexpr int kFadeTickMs = 30;
constexpr qint64 kEndingSoonThresholdMs = 15000;
constexpr int kMaxHistoryDepth = 40;

const QSet<QString> &supportedExtensions() {
    static const QSet<QString> exts = {
        "mp3", "wav", "flac", "ogg", "oga", "m4a",
        "aac", "opus", "aiff", "aif", "wma", "mka"
    };
    return exts;
}

} // namespace

Backend::Backend(FilePicker *picker, const QString &stateDirectory, const QString &ffprobeExecutable, QObject *parent)
    : QObject(parent),
      m_picker(picker),
      m_stateDirectory(stateDirectory.isEmpty()
                           ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                           : stateDirectory),
      m_ffprobe(!ffprobeExecutable.isEmpty() ? ffprobeExecutable
                : stateDirectory.isEmpty() ? QStandardPaths::findExecutable("ffprobe")
                : QString()) {
    m_player.setAudioOutput(&m_audioOutput);
    applyAudioVolume();

    connect(&m_player, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState state) {
        if (state == QMediaPlayer::PlayingState && m_justFinished)
            m_justFinished = false;
        emit playbackStateChanged();
    });

    connect(&m_player, &QMediaPlayer::positionChanged, this, [this](qint64 pos) {
        if (m_positionMs != pos) {
            m_positionMs = pos;
            emit positionChanged();
        }
    });

    connect(&m_player, &QMediaPlayer::durationChanged, this, [this](qint64 dur) {
        m_mediaDurationMs = dur > 0 ? dur : -1;
        if (m_currentIndex >= 0 && m_currentIndex < m_playlist.count() && dur > 0)
            m_playlist.setTrackDuration(m_currentIndex, dur);
        emit durationChanged();
        emit positionChanged();
    });

    // Core guarantee for live performance: stop automatically when a track ends.
    connect(&m_player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
        if (status == QMediaPlayer::EndOfMedia)
            handleTrackFinished();
    });

    connect(&m_player, &QMediaPlayer::errorOccurred, this,
            [this](QMediaPlayer::Error, const QString &errorString) {
                cancelFadeOut();
                showNotice(tr("Playback error: %1").arg(errorString), true);
                emit playbackStateChanged();
            });

    connect(&m_playlist, &PlaylistModel::countChanged, this, [this] {
        emit playlistStateChanged();
        emit currentTrackChanged();
    });
    connect(&m_playlist, &PlaylistModel::totalDurationChanged, this, &Backend::playlistStateChanged);

    m_fadeTimer.setInterval(kFadeTickMs);
    connect(&m_fadeTimer, &QTimer::timeout, this, [this] {
        const qint64 elapsed = m_fadeElapsed.elapsed();
        const double t = qBound(0.0, static_cast<double>(elapsed) / kFadeOutDurationMs, 1.0);
        // Smooth power curve sounds more natural than a linear drop on PA systems.
        const double eased = std::pow(1.0 - t, 1.8);
        m_audioOutput.setVolume(static_cast<float>(m_fadeStartVolume * eased));
        if (t >= 1.0) {
            stop();
            showNotice(tr("Fade out complete — stopped."));
        }
    });

    m_noticeTimer.setSingleShot(true);
    m_noticeTimer.setInterval(4500);
    connect(&m_noticeTimer, &QTimer::timeout, this, &Backend::dismissNotice);

    connect(&m_probeProcess, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        if (code == 0 && status == QProcess::NormalExit) {
            bool ok = false;
            const double seconds = QString::fromUtf8(m_probeProcess.readAllStandardOutput()).trimmed().toDouble(&ok);
            if (ok && seconds >= 0.0)
                m_playlist.setTrackDurationByPath(m_probingPath, static_cast<qint64>(std::llround(seconds * 1000.0)));
        }
        m_probingPath.clear();
        startNextProbe();
    });
    connect(&m_probeProcess, &QProcess::errorOccurred, this, [this] {
        m_probingPath.clear();
        startNextProbe();
    });

    if (m_picker) {
        connect(m_picker, &FilePicker::filesSelected, this, [this](const QStringList &paths) {
            addPaths(paths);
        });
        connect(m_picker, &FilePicker::failed, this, [this](const QString &message) {
            showNotice(message, true);
        });
    }

    loadSetlist();
}

Backend::~Backend() {
    if (m_probeProcess.state() != QProcess::NotRunning) {
        m_probeProcess.kill();
        m_probeProcess.waitForFinished(1000);
    }
}

QString Backend::currentTitle() const {
    if (m_currentIndex < 0 || m_currentIndex >= m_playlist.count())
        return {};
    return m_playlist.at(m_currentIndex).title;
}

QString Backend::currentFileName() const {
    if (m_currentIndex < 0 || m_currentIndex >= m_playlist.count())
        return {};
    return m_playlist.at(m_currentIndex).fileName;
}

QString Backend::currentExtension() const {
    if (m_currentIndex < 0 || m_currentIndex >= m_playlist.count())
        return {};
    return m_playlist.at(m_currentIndex).extension;
}

QString Backend::nextTrackTitle() const {
    if (m_currentIndex < 0 || m_currentIndex + 1 >= m_playlist.count())
        return {};
    return m_playlist.at(m_currentIndex + 1).title;
}

bool Backend::isPlaying() const {
    return m_player.playbackState() == QMediaPlayer::PlayingState;
}

bool Backend::isPaused() const {
    return m_player.playbackState() == QMediaPlayer::PausedState;
}

qint64 Backend::durationMs() const {
    if (m_mediaDurationMs > 0)
        return m_mediaDurationMs;
    if (m_currentIndex >= 0 && m_currentIndex < m_playlist.count())
        return m_playlist.at(m_currentIndex).durationMs;
    return -1;
}

qint64 Backend::remainingMs() const {
    const qint64 dur = durationMs();
    if (dur <= 0)
        return 0;
    return qMax<qint64>(0, dur - m_positionMs);
}

double Backend::progress() const {
    const qint64 dur = durationMs();
    if (dur <= 0)
        return 0.0;
    return qBound(0.0, static_cast<double>(m_positionMs) / static_cast<double>(dur), 1.0);
}

bool Backend::endingSoon() const {
    const qint64 dur = durationMs();
    return isPlaying() && dur > 0 && remainingMs() <= kEndingSoonThresholdMs;
}

void Backend::setVolume(double volume) {
    const double clamped = qBound(0.0, volume, 1.0);
    if (qFuzzyCompare(m_volume, clamped))
        return;
    m_volume = clamped;
    if (m_volume > 0.0 && m_muted)
        m_muted = false;
    if (!m_fadingOut)
        applyAudioVolume();
    emit volumeChanged();
}

void Backend::setMuted(bool muted) {
    if (m_muted == muted)
        return;
    m_muted = muted;
    if (!m_fadingOut)
        applyAudioVolume();
    emit volumeChanged();
}

void Backend::setAutoCueNext(bool enabled) {
    if (m_autoCueNext == enabled)
        return;
    m_autoCueNext = enabled;
    saveSetlist();
    emit settingsChanged();
}

void Backend::setStageLock(bool enabled) {
    if (m_stageLock == enabled)
        return;
    m_stageLock = enabled;
    saveSetlist();
    emit settingsChanged();
}

void Backend::togglePlayPause() {
    if (m_playlist.count() == 0) {
        showNotice(tr("Drop audio tracks onto the window to build your setlist."));
        return;
    }

    if (m_currentIndex < 0 || m_currentIndex >= m_playlist.count()) {
        m_currentIndex = 0;
        loadCurrentTrackSource();
        emit currentTrackChanged();
    }

    if (m_fadingOut) {
        cancelFadeOut(true);
        showNotice(tr("Fade out cancelled."));
        return;
    }

    if (isPlaying()) {
        m_player.pause();
        return;
    }

    const TrackItem &track = m_playlist.at(m_currentIndex);
    if (!QFileInfo::exists(track.path)) {
        showNotice(tr("Track file is missing: %1").arg(track.fileName), true);
        return;
    }

    m_justFinished = false;
    if (m_player.source() != QUrl::fromLocalFile(track.path))
        loadCurrentTrackSource();

    applyAudioVolume();
    m_player.play();
    emit playbackStateChanged();
}

void Backend::stop() {
    cancelFadeOut(true);
    m_player.stop();
    m_positionMs = 0;
    m_justFinished = false;
    emit positionChanged();
    emit playbackStateChanged();
}

void Backend::fadeOut() {
    if (!isPlaying() || m_fadingOut)
        return;

    m_fadeStartVolume = m_muted ? 0.0 : m_volume;
    if (m_fadeStartVolume <= 0.001) {
        stop();
        return;
    }

    m_fadingOut = true;
    m_fadeElapsed.start();
    m_fadeTimer.start();
    emit playbackStateChanged();
}

void Backend::seekRatio(double ratio) {
    const qint64 dur = durationMs();
    if (dur <= 0)
        return;
    seekMs(static_cast<qint64>(std::llround(qBound(0.0, ratio, 1.0) * dur)));
}

void Backend::seekMs(qint64 ms) {
    const qint64 dur = durationMs();
    if (dur <= 0)
        return;
    const qint64 target = qBound<qint64>(0, ms, dur);
    m_player.setPosition(target);
    m_positionMs = target;
    emit positionChanged();
}

void Backend::selectTrack(int index, bool startPlayback) {
    if (index < 0 || index >= m_playlist.count())
        return;

    if (isPlaying() && m_stageLock && index != m_currentIndex) {
        showNotice(tr("Stage lock is on — stop playback or press L to switch tracks."));
        return;
    }

    if (index != m_currentIndex) {
        cancelFadeOut(true);
        m_player.stop();
        m_currentIndex = index;
        m_positionMs = 0;
        m_justFinished = false;
        loadCurrentTrackSource();
        emit currentTrackChanged();
        emit positionChanged();
        emit playbackStateChanged();
    }

    if (startPlayback && !isPlaying())
        togglePlayPause();
}

void Backend::previousTrack() {
    if (m_currentIndex > 0)
        selectTrack(m_currentIndex - 1, false);
}

void Backend::nextTrack() {
    if (m_currentIndex >= 0 && m_currentIndex + 1 < m_playlist.count())
        selectTrack(m_currentIndex + 1, false);
}

void Backend::toggleMute() {
    setMuted(!m_muted);
}

void Backend::toggleStageLock() {
    setStageLock(!m_stageLock);
    showNotice(m_stageLock ? tr("Stage lock enabled.") : tr("Stage lock disabled."));
}

void Backend::openFilePicker() {
    if (!m_picker) {
        showNotice(tr("File picker is not configured."), true);
        return;
    }
    m_picker->openAudioFiles(tr("Add Backing Tracks"));
}

bool Backend::isSupportedAudioFile(const QString &path) {
    const QString ext = QFileInfo(path).suffix().toLower();
    return supportedExtensions().contains(ext);
}

int Backend::addUrls(const QList<QUrl> &urls, int insertIndex) {
    QStringList paths;
    for (const QUrl &url : urls) {
        if (url.isLocalFile())
            paths.append(url.toLocalFile());
    }
    return addPaths(paths, insertIndex);
}

int Backend::addPaths(const QStringList &paths, int insertIndex) {
    QStringList expanded;
    int skippedCount = 0;

    for (const QString &rawPath : paths) {
        const QFileInfo info(rawPath);
        if (!info.exists()) {
            ++skippedCount;
            continue;
        }
        if (info.isDir()) {
            QDir dir(info.absoluteFilePath());
            const QFileInfoList entries = dir.entryInfoList(QDir::Files | QDir::Readable, QDir::Name);
            for (const QFileInfo &entry : entries) {
                if (isSupportedAudioFile(entry.absoluteFilePath()))
                    expanded.append(entry.absoluteFilePath());
            }
        } else if (isSupportedAudioFile(info.absoluteFilePath())) {
            expanded.append(info.absoluteFilePath());
        } else {
            ++skippedCount;
        }
    }

    if (expanded.isEmpty()) {
        if (skippedCount > 0)
            showNotice(tr("No supported audio files found (MP3, WAV, FLAC, OGG, M4A, AAC)."), true);
        return 0;
    }

    QVector<TrackItem> newItems;
    newItems.reserve(expanded.size());
    for (const QString &filePath : expanded)
        newItems.append(PlaylistModel::buildTrackItem(filePath));

    pushUndoState();

    const int target = insertIndex < 0 ? m_playlist.count() : qBound(0, insertIndex, m_playlist.count());
    const bool wasEmpty = m_playlist.count() == 0;

    m_playlist.insertTracks(target, newItems);

    if (wasEmpty) {
        m_currentIndex = 0;
        loadCurrentTrackSource();
        emit currentTrackChanged();
    } else if (m_currentIndex >= target) {
        m_currentIndex += newItems.size();
        emit currentTrackChanged();
    }

    for (const TrackItem &item : newItems)
        enqueueProbe(item.path);

    saveSetlist();

    if (skippedCount > 0) {
        showNotice(tr("Added %n track(s) (%1 skipped)", "", newItems.size()).arg(skippedCount));
    } else {
        showNotice(tr("Added %n track(s) to setlist", "", newItems.size()));
    }
    return newItems.size();
}

bool Backend::moveTrack(int from, int to) {
    if (from < 0 || from >= m_playlist.count() || to < 0 || to >= m_playlist.count() || from == to)
        return false;

    pushUndoState();
    if (!m_playlist.moveTrack(from, to))
        return false;

    if (m_currentIndex == from) {
        m_currentIndex = to;
    } else if (from < m_currentIndex && to >= m_currentIndex) {
        --m_currentIndex;
    } else if (from > m_currentIndex && to <= m_currentIndex) {
        ++m_currentIndex;
    }

    saveSetlist();
    emit currentTrackChanged();
    return true;
}

bool Backend::moveSelectedUp() {
    return m_currentIndex > 0 && moveTrack(m_currentIndex, m_currentIndex - 1);
}

bool Backend::moveSelectedDown() {
    return m_currentIndex >= 0 && m_currentIndex + 1 < m_playlist.count()
           && moveTrack(m_currentIndex, m_currentIndex + 1);
}

bool Backend::removeTrack(int index) {
    if (index < 0 || index >= m_playlist.count())
        return false;

    if (index == m_currentIndex && isPlaying() && m_stageLock) {
        showNotice(tr("Cannot remove the active track while stage lock is on."));
        return false;
    }

    pushUndoState();
    const bool removedCurrent = (index == m_currentIndex);

    if (removedCurrent) {
        cancelFadeOut(true);
        m_player.stop();
        m_positionMs = 0;
        m_justFinished = false;
    }

    m_playlist.removeTrack(index);

    if (m_playlist.count() == 0) {
        m_currentIndex = -1;
        m_mediaDurationMs = -1;
        m_player.setSource(QUrl());
    } else if (removedCurrent) {
        m_currentIndex = qMin(index, m_playlist.count() - 1);
        loadCurrentTrackSource();
    } else if (index < m_currentIndex) {
        --m_currentIndex;
    }

    saveSetlist();
    emit currentTrackChanged();
    emit positionChanged();
    emit durationChanged();
    emit playbackStateChanged();
    return true;
}

bool Backend::removeSelectedTrack() {
    return removeTrack(m_currentIndex);
}

void Backend::resetPlayedMarks() {
    m_playlist.resetAllPlayed();
    showNotice(tr("Played markers cleared."));
}

bool Backend::clearPlaylist() {
    if (m_playlist.count() == 0)
        return false;

    if (isPlaying() && m_stageLock) {
        showNotice(tr("Stop playback or disable stage lock before clearing the setlist."));
        return false;
    }

    pushUndoState();
    cancelFadeOut(true);
    m_player.stop();
    m_player.setSource(QUrl());
    m_playlist.clear();
    m_currentIndex = -1;
    m_positionMs = 0;
    m_mediaDurationMs = -1;
    m_justFinished = false;

    saveSetlist();
    emit currentTrackChanged();
    emit positionChanged();
    emit durationChanged();
    emit playbackStateChanged();
    showNotice(tr("Setlist cleared. Press Ctrl+Z to undo."));
    return true;
}

bool Backend::undo() {
    if (m_undoStack.isEmpty())
        return false;
    if (isPlaying() && m_stageLock) {
        showNotice(tr("Stop playback or disable stage lock before undoing."));
        return false;
    }

    m_redoStack.append({m_playlist.snapshot(), m_currentIndex});
    const HistoryEntry entry = m_undoStack.takeLast();

    cancelFadeOut(true);
    m_player.stop();
    m_positionMs = 0;
    m_justFinished = false;

    m_playlist.restoreSnapshot(entry.items);
    m_currentIndex = (entry.currentIndex >= 0 && entry.currentIndex < m_playlist.count())
                         ? entry.currentIndex
                         : (m_playlist.count() > 0 ? 0 : -1);
    loadCurrentTrackSource();

    saveSetlist();
    emit currentTrackChanged();
    emit positionChanged();
    emit durationChanged();
    emit playbackStateChanged();
    emit historyChanged();
    return true;
}

bool Backend::redo() {
    if (m_redoStack.isEmpty())
        return false;
    if (isPlaying() && m_stageLock) {
        showNotice(tr("Stop playback or disable stage lock before redoing."));
        return false;
    }

    m_undoStack.append({m_playlist.snapshot(), m_currentIndex});
    const HistoryEntry entry = m_redoStack.takeLast();

    cancelFadeOut(true);
    m_player.stop();
    m_positionMs = 0;
    m_justFinished = false;

    m_playlist.restoreSnapshot(entry.items);
    m_currentIndex = (entry.currentIndex >= 0 && entry.currentIndex < m_playlist.count())
                         ? entry.currentIndex
                         : (m_playlist.count() > 0 ? 0 : -1);
    loadCurrentTrackSource();

    saveSetlist();
    emit currentTrackChanged();
    emit positionChanged();
    emit durationChanged();
    emit playbackStateChanged();
    emit historyChanged();
    return true;
}

void Backend::dismissNotice() {
    if (m_notice.isEmpty())
        return;
    m_noticeTimer.stop();
    m_notice.clear();
    m_noticeIsError = false;
    emit noticeChanged();
}

void Backend::simulateTrackEnded() {
    handleTrackFinished();
}

void Backend::loadCurrentTrackSource() {
    m_mediaDurationMs = -1;
    if (m_currentIndex < 0 || m_currentIndex >= m_playlist.count()) {
        m_player.setSource(QUrl());
        emit durationChanged();
        return;
    }

    const TrackItem &track = m_playlist.at(m_currentIndex);
    m_player.setSource(QUrl::fromLocalFile(track.path));
    emit durationChanged();
}

void Backend::handleTrackFinished() {
    cancelFadeOut(true);
    m_player.stop();
    m_positionMs = 0;

    if (m_currentIndex >= 0 && m_currentIndex < m_playlist.count()) {
        const QString finishedTitle = m_playlist.at(m_currentIndex).title;
        m_playlist.setTrackPlayed(m_currentIndex, true);

        if (m_autoCueNext && m_currentIndex + 1 < m_playlist.count()) {
            ++m_currentIndex;
            m_justFinished = true;
            loadCurrentTrackSource();
            emit currentTrackChanged();
            showNotice(tr("Finished \"%1\" — auto-stopped. Next track cued.").arg(finishedTitle));
        } else {
            m_justFinished = true;
            showNotice(tr("Finished \"%1\" — auto-stopped.").arg(finishedTitle));
        }
    } else {
        m_justFinished = true;
    }

    emit positionChanged();
    emit playbackStateChanged();
}

void Backend::cancelFadeOut(bool restoreAudioVolume) {
    if (m_fadingOut) {
        m_fadeTimer.stop();
        m_fadingOut = false;
        emit playbackStateChanged();
    }
    if (restoreAudioVolume)
        applyAudioVolume();
}

void Backend::applyAudioVolume() {
    m_audioOutput.setVolume(m_muted ? 0.0f : static_cast<float>(m_volume));
}

void Backend::pushUndoState() {
    m_undoStack.append({m_playlist.snapshot(), m_currentIndex});
    if (m_undoStack.size() > kMaxHistoryDepth)
        m_undoStack.removeFirst();
    m_redoStack.clear();
    emit historyChanged();
}

void Backend::showNotice(const QString &message, bool isError) {
    m_notice = message;
    m_noticeIsError = isError;
    emit noticeChanged();
    m_noticeTimer.start();
}

void Backend::enqueueProbe(const QString &path) {
    if (m_ffprobe.isEmpty())
        return;
    m_probeQueue.enqueue(path);
    if (m_probingPath.isEmpty())
        startNextProbe();
}

void Backend::startNextProbe() {
    if (m_ffprobe.isEmpty() || m_probeQueue.isEmpty() || m_probeProcess.state() != QProcess::NotRunning)
        return;
    m_probingPath = m_probeQueue.dequeue();
    m_probeProcess.start(m_ffprobe, {
        "-v", "error",
        "-show_entries", "format=duration",
        "-of", "default=noprint_wrappers=1:nokey=1",
        m_probingPath
    });
}

QString Backend::stateFilePath() const {
    return m_stateDirectory + "/setlist.json";
}

void Backend::saveSetlist() const {
    if (m_stateDirectory.isEmpty())
        return;

    QDir().mkpath(m_stateDirectory);

    QJsonArray tracks;
    for (const TrackItem &item : m_playlist.items()) {
        QJsonObject obj;
        obj.insert("path", item.path);
        if (item.durationMs >= 0)
            obj.insert("durationMs", item.durationMs);
        tracks.append(obj);
    }

    QJsonObject root;
    root.insert("version", 1);
    root.insert("autoCueNext", m_autoCueNext);
    root.insert("stageLock", m_stageLock);
    root.insert("tracks", tracks);

    // Atomic save: write beside the target, flush, then rename into place.
    const QString target = stateFilePath();
    const QString tmp = target + ".tmp";
    QFile file(tmp);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return;

    const QByteArray payload = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (file.write(payload) != payload.size() || !file.flush()) {
        file.close();
        QFile::remove(tmp);
        return;
    }
    file.close();

    QFile::remove(target);
    QFile::rename(tmp, target);
}

void Backend::loadSetlist() {
    if (m_stateDirectory.isEmpty())
        return;

    QFile file(stateFilePath());
    if (!file.open(QIODevice::ReadOnly))
        return;

    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    if (root.contains("autoCueNext"))
        m_autoCueNext = root.value("autoCueNext").toBool(true);
    if (root.contains("stageLock"))
        m_stageLock = root.value("stageLock").toBool(true);

    QVector<TrackItem> restored;
    const QJsonArray tracks = root.value("tracks").toArray();
    for (const QJsonValue &val : tracks) {
        const QJsonObject obj = val.toObject();
        const QString path = obj.value("path").toString();
        if (path.isEmpty() || !QFileInfo::exists(path))
            continue;
        TrackItem item = PlaylistModel::buildTrackItem(path);
        if (obj.contains("durationMs"))
            item.durationMs = static_cast<qint64>(obj.value("durationMs").toDouble(-1));
        restored.append(item);
    }

    if (!restored.isEmpty()) {
        m_playlist.insertTracks(0, restored);
        m_currentIndex = 0;
        loadCurrentTrackSource();
        for (const TrackItem &item : restored) {
            if (item.durationMs < 0)
                enqueueProbe(item.path);
        }
    }
}
