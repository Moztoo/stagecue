#include "playlistmodel.h"

#include <QFileInfo>

PlaylistModel::PlaylistModel(QObject *parent) : QAbstractListModel(parent) {}

int PlaylistModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : m_items.size();
}

QVariant PlaylistModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size())
        return {};

    const TrackItem &item = m_items.at(index.row());
    switch (role) {
    case PathRole:
        return item.path;
    case TitleRole:
        return item.title;
    case FileNameRole:
        return item.fileName;
    case ExtensionRole:
        return item.extension;
    case DurationMsRole:
        return item.durationMs;
    case DurationTextRole:
        return item.durationMs >= 0 ? formatTime(item.durationMs) : QString("--:--");
    case PlayedRole:
        return item.played;
    case MissingRole:
        return item.missing;
    default:
        return {};
    }
}

QHash<int, QByteArray> PlaylistModel::roleNames() const {
    return {
        {PathRole, "path"},
        {TitleRole, "title"},
        {FileNameRole, "fileName"},
        {ExtensionRole, "extension"},
        {DurationMsRole, "durationMs"},
        {DurationTextRole, "durationText"},
        {PlayedRole, "played"},
        {MissingRole, "missing"},
    };
}

qint64 PlaylistModel::totalDurationMs() const {
    qint64 total = 0;
    for (const TrackItem &item : m_items) {
        if (item.durationMs > 0)
            total += item.durationMs;
    }
    return total;
}

void PlaylistModel::insertTracks(int index, const QVector<TrackItem> &tracks) {
    if (tracks.isEmpty())
        return;

    const int insertAt = qBound(0, index, m_items.size());
    beginInsertRows(QModelIndex(), insertAt, insertAt + tracks.size() - 1);
    for (int i = 0; i < tracks.size(); ++i)
        m_items.insert(insertAt + i, tracks.at(i));
    endInsertRows();

    emit countChanged();
    emit totalDurationChanged();
}

void PlaylistModel::removeTrack(int index) {
    if (index < 0 || index >= m_items.size())
        return;

    beginRemoveRows(QModelIndex(), index, index);
    m_items.removeAt(index);
    endRemoveRows();

    emit countChanged();
    emit totalDurationChanged();
}

bool PlaylistModel::moveTrack(int from, int to) {
    if (from < 0 || from >= m_items.size() || to < 0 || to >= m_items.size() || from == to)
        return false;

    // Qt's beginMoveRows expects destinationRow to be one past the target when moving down.
    const int destRow = to > from ? to + 1 : to;
    if (!beginMoveRows(QModelIndex(), from, from, QModelIndex(), destRow))
        return false;

    m_items.move(from, to);
    endMoveRows();
    return true;
}

void PlaylistModel::setTrackDurationByPath(const QString &path, qint64 durationMs) {
    if (durationMs < 0)
        return;

    bool changed = false;
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items[i].path == path && m_items[i].durationMs != durationMs) {
            m_items[i].durationMs = durationMs;
            const QModelIndex idx = index(i, 0);
            emit dataChanged(idx, idx, {DurationMsRole, DurationTextRole});
            changed = true;
        }
    }
    if (changed)
        emit totalDurationChanged();
}

void PlaylistModel::setTrackDuration(int index, qint64 durationMs) {
    if (index < 0 || index >= m_items.size() || durationMs < 0)
        return;
    if (m_items[index].durationMs == durationMs)
        return;

    m_items[index].durationMs = durationMs;
    const QModelIndex idx = this->index(index, 0);
    emit dataChanged(idx, idx, {DurationMsRole, DurationTextRole});
    emit totalDurationChanged();
}

void PlaylistModel::setTrackPlayed(int index, bool played) {
    if (index < 0 || index >= m_items.size() || m_items[index].played == played)
        return;

    m_items[index].played = played;
    const QModelIndex idx = this->index(index, 0);
    emit dataChanged(idx, idx, {PlayedRole});
}

void PlaylistModel::resetAllPlayed() {
    if (m_items.isEmpty())
        return;

    bool anyChanged = false;
    for (TrackItem &item : m_items) {
        if (item.played) {
            item.played = false;
            anyChanged = true;
        }
    }
    if (anyChanged)
        emit dataChanged(index(0, 0), index(m_items.size() - 1, 0), {PlayedRole});
}

void PlaylistModel::clear() {
    if (m_items.isEmpty())
        return;

    beginResetModel();
    m_items.clear();
    endResetModel();

    emit countChanged();
    emit totalDurationChanged();
}

void PlaylistModel::restoreSnapshot(const QVector<TrackItem> &items) {
    beginResetModel();
    m_items = items;
    endResetModel();

    emit countChanged();
    emit totalDurationChanged();
}

QString PlaylistModel::formatTime(qint64 ms) {
    if (ms < 0)
        return "--:--";

    const qint64 totalSeconds = (ms + 500) / 1000;
    const qint64 hours = totalSeconds / 3600;
    const qint64 minutes = (totalSeconds % 3600) / 60;
    const qint64 seconds = totalSeconds % 60;

    if (hours > 0) {
        return QString("%1:%2:%3")
            .arg(hours)
            .arg(minutes, 2, 10, QChar('0'))
            .arg(seconds, 2, 10, QChar('0'));
    }
    return QString("%1:%2")
        .arg(minutes, 2, 10, QChar('0'))
        .arg(seconds, 2, 10, QChar('0'));
}

TrackItem PlaylistModel::buildTrackItem(const QString &path) {
    const QFileInfo info(path);
    TrackItem item;
    item.path = info.absoluteFilePath();
    item.fileName = info.fileName();
    item.extension = info.suffix().toUpper();
    QString title = info.completeBaseName();
    title.replace('_', ' ');
    item.title = title.trimmed().isEmpty() ? item.fileName : title.trimmed();
    item.missing = !info.exists();
    return item;
}
