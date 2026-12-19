#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

// Abstract file picker so tests can inject a fake picker without D-Bus.
class FilePicker : public QObject {
    Q_OBJECT

public:
    explicit FilePicker(QObject *parent = nullptr) : QObject(parent) {}
    ~FilePicker() override = default;

    virtual void openAudioFiles(const QString &title) = 0;

signals:
    void filesSelected(const QStringList &paths);
    void failed(const QString &message);
};
