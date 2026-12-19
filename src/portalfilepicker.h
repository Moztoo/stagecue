#pragma once

#include "filepicker.h"

#include <QDBusMessage>
#include <QVariantMap>

// Opens audio files through xdg-desktop-portal (org.freedesktop.portal.FileChooser)
// so dialogs match the desktop environment without pulling in Qt Widgets.
class PortalFilePicker : public FilePicker {
    Q_OBJECT

public:
    explicit PortalFilePicker(QObject *parent = nullptr);
    void openAudioFiles(const QString &title) override;

private slots:
    void handleResponse(uint response, const QVariantMap &results);

private:
    QString m_activeRequestPath;
};
