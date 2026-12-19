#pragma once

#include <QAbstractListModel>
#include <QString>
#include <QVector>

struct TrackItem {
    QString path;
    QString title;
    QString fileName;
    QString extension;
    qint64 durationMs = -1;
    bool played = false;
    bool missing = false;
};

class PlaylistModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(qint64 totalDurationMs READ totalDurationMs NOTIFY totalDurationChanged)

public:
    enum Roles {
        PathRole = Qt::UserRole + 1,
        TitleRole,
        FileNameRole,
        ExtensionRole,
        DurationMsRole,
        DurationTextRole,
        PlayedRole,
        MissingRole,
    };

    explicit PlaylistModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return m_items.size(); }
    qint64 totalDurationMs() const;
    const TrackItem &at(int index) const { return m_items.at(index); }
    const QVector<TrackItem> &items() const { return m_items; }

    void insertTracks(int index, const QVector<TrackItem> &tracks);
    void removeTrack(int index);
    bool moveTrack(int from, int to);
    void setTrackDurationByPath(const QString &path, qint64 durationMs);
    void setTrackDuration(int index, qint64 durationMs);
    void setTrackPlayed(int index, bool played);
    void resetAllPlayed();
    void clear();

    QVector<TrackItem> snapshot() const { return m_items; }
    void restoreSnapshot(const QVector<TrackItem> &items);

    static QString formatTime(qint64 ms);
    static TrackItem buildTrackItem(const QString &path);

signals:
    void countChanged();
    void totalDurationChanged();

private:
    QVector<TrackItem> m_items;
};
