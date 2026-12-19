#pragma once

#include "filepicker.h"
#include "playlistmodel.h"

#include <QAudioOutput>
#include <QElapsedTimer>
#include <QMediaPlayer>
#include <QObject>
#include <QProcess>
#include <QQueue>
#include <QTimer>
#include <QUrl>

class Backend : public QObject {
    Q_OBJECT

    Q_PROPERTY(PlaylistModel *playlist READ playlist CONSTANT)
    Q_PROPERTY(int currentIndex READ currentIndex NOTIFY currentTrackChanged)
    Q_PROPERTY(QString currentTitle READ currentTitle NOTIFY currentTrackChanged)
    Q_PROPERTY(QString currentFileName READ currentFileName NOTIFY currentTrackChanged)
    Q_PROPERTY(QString currentExtension READ currentExtension NOTIFY currentTrackChanged)
    Q_PROPERTY(QString nextTrackTitle READ nextTrackTitle NOTIFY currentTrackChanged)
    Q_PROPERTY(bool hasTracks READ hasTracks NOTIFY playlistStateChanged)
    Q_PROPERTY(int trackCount READ trackCount NOTIFY playlistStateChanged)
    Q_PROPERTY(QString totalSetlistDuration READ totalSetlistDuration NOTIFY playlistStateChanged)

    Q_PROPERTY(bool playing READ isPlaying NOTIFY playbackStateChanged)
    Q_PROPERTY(bool paused READ isPaused NOTIFY playbackStateChanged)
    Q_PROPERTY(bool fadingOut READ isFadingOut NOTIFY playbackStateChanged)
    Q_PROPERTY(bool justFinished READ justFinished NOTIFY playbackStateChanged)

    Q_PROPERTY(qint64 positionMs READ positionMs NOTIFY positionChanged)
    Q_PROPERTY(qint64 durationMs READ durationMs NOTIFY durationChanged)
    Q_PROPERTY(qint64 remainingMs READ remainingMs NOTIFY positionChanged)
    Q_PROPERTY(double progress READ progress NOTIFY positionChanged)
    Q_PROPERTY(bool endingSoon READ endingSoon NOTIFY positionChanged)
    Q_PROPERTY(QString elapsedText READ elapsedText NOTIFY positionChanged)
    Q_PROPERTY(QString remainingText READ remainingText NOTIFY positionChanged)
    Q_PROPERTY(QString durationText READ durationText NOTIFY durationChanged)

    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ isMuted WRITE setMuted NOTIFY volumeChanged)

    Q_PROPERTY(bool autoCueNext READ autoCueNext WRITE setAutoCueNext NOTIFY settingsChanged)
    Q_PROPERTY(bool stageLock READ stageLock WRITE setStageLock NOTIFY settingsChanged)

    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)

    Q_PROPERTY(QString notice READ notice NOTIFY noticeChanged)
    Q_PROPERTY(bool noticeIsError READ noticeIsError NOTIFY noticeChanged)

public:
    explicit Backend(FilePicker *picker = nullptr, const QString &stateDirectory = {},
                     const QString &ffprobeExecutable = {}, QObject *parent = nullptr);
    ~Backend() override;

    PlaylistModel *playlist() { return &m_playlist; }

    int currentIndex() const { return m_currentIndex; }
    QString currentTitle() const;
    QString currentFileName() const;
    QString currentExtension() const;
    QString nextTrackTitle() const;
    bool hasTracks() const { return m_playlist.count() > 0; }
    int trackCount() const { return m_playlist.count(); }
    QString totalSetlistDuration() const { return PlaylistModel::formatTime(m_playlist.totalDurationMs()); }

    bool isPlaying() const;
    bool isPaused() const;
    bool isFadingOut() const { return m_fadingOut; }
    bool justFinished() const { return m_justFinished; }

    qint64 positionMs() const { return m_positionMs; }
    qint64 durationMs() const;
    qint64 remainingMs() const;
    double progress() const;
    bool endingSoon() const;
    QString elapsedText() const { return PlaylistModel::formatTime(m_positionMs); }
    QString remainingText() const { return "-" + PlaylistModel::formatTime(remainingMs()); }
    QString durationText() const { return PlaylistModel::formatTime(durationMs()); }

    double volume() const { return m_volume; }
    void setVolume(double volume);
    bool isMuted() const { return m_muted; }
    void setMuted(bool muted);

    bool autoCueNext() const { return m_autoCueNext; }
    void setAutoCueNext(bool enabled);
    bool stageLock() const { return m_stageLock; }
    void setStageLock(bool enabled);

    bool canUndo() const { return !m_undoStack.isEmpty(); }
    bool canRedo() const { return !m_redoStack.isEmpty(); }

    QString notice() const { return m_notice; }
    bool noticeIsError() const { return m_noticeIsError; }

    Q_INVOKABLE void togglePlayPause();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void fadeOut();
    Q_INVOKABLE void seekRatio(double ratio);
    Q_INVOKABLE void seekMs(qint64 ms);
    Q_INVOKABLE void selectTrack(int index, bool startPlayback = false);
    Q_INVOKABLE void previousTrack();
    Q_INVOKABLE void nextTrack();
    Q_INVOKABLE void toggleMute();
    Q_INVOKABLE void toggleStageLock();

    Q_INVOKABLE void openFilePicker();
    Q_INVOKABLE int addUrls(const QList<QUrl> &urls, int insertIndex = -1);
    Q_INVOKABLE int addPaths(const QStringList &paths, int insertIndex = -1);
    Q_INVOKABLE bool moveTrack(int from, int to);
    Q_INVOKABLE bool moveSelectedUp();
    Q_INVOKABLE bool moveSelectedDown();
    Q_INVOKABLE bool removeTrack(int index);
    Q_INVOKABLE bool removeSelectedTrack();
    Q_INVOKABLE void resetPlayedMarks();
    Q_INVOKABLE bool clearPlaylist();
    Q_INVOKABLE bool undo();
    Q_INVOKABLE bool redo();
    Q_INVOKABLE void dismissNotice();

    // Exposed for deterministic offscreen unit testing of auto-stop behavior.
    void simulateTrackEnded();
    static bool isSupportedAudioFile(const QString &path);

signals:
    void currentTrackChanged();
    void playlistStateChanged();
    void playbackStateChanged();
    void positionChanged();
    void durationChanged();
    void volumeChanged();
    void settingsChanged();
    void historyChanged();
    void noticeChanged();

private:
    struct HistoryEntry {
        QVector<TrackItem> items;
        int currentIndex = -1;
    };

    void loadCurrentTrackSource();
    void handleTrackFinished();
    void cancelFadeOut(bool restoreAudioVolume = true);
    void applyAudioVolume();
    void pushUndoState();
    void showNotice(const QString &message, bool isError = false);

    void enqueueProbe(const QString &path);
    void startNextProbe();

    QString stateFilePath() const;
    void saveSetlist() const;
    void loadSetlist();

    PlaylistModel m_playlist;
    QAudioOutput m_audioOutput;
    QMediaPlayer m_player;
    FilePicker *m_picker = nullptr;

    QString m_stateDirectory;
    QString m_ffprobe;
    QQueue<QString> m_probeQueue;
    QProcess m_probeProcess;
    QString m_probingPath;

    int m_currentIndex = -1;
    qint64 m_positionMs = 0;
    qint64 m_mediaDurationMs = -1;
    double m_volume = 1.0;
    bool m_muted = false;
    bool m_autoCueNext = true;
    bool m_stageLock = true;
    bool m_justFinished = false;
    bool m_fadingOut = false;
    double m_fadeStartVolume = 1.0;

    QTimer m_fadeTimer;
    QElapsedTimer m_fadeElapsed;
    QTimer m_noticeTimer;
    QString m_notice;
    bool m_noticeIsError = false;

    QVector<HistoryEntry> m_undoStack;
    QVector<HistoryEntry> m_redoStack;
};
