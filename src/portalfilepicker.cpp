// Portal file picker follows Omacut's xdg-desktop-portal D-Bus pattern (MIT, David Heinemeier Hansson).
#include "portalfilepicker.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QUrl>
#include <QUuid>

namespace {

struct PortalFilterRule {
    uint type = 0; // 0 = glob pattern, 1 = MIME type
    QString pattern;
};

struct PortalFilter {
    QString label;
    QList<PortalFilterRule> rules;
};

} // namespace

Q_DECLARE_METATYPE(PortalFilterRule)
Q_DECLARE_METATYPE(QList<PortalFilterRule>)
Q_DECLARE_METATYPE(PortalFilter)
Q_DECLARE_METATYPE(QList<PortalFilter>)

static QDBusArgument &operator<<(QDBusArgument &arg, const PortalFilterRule &rule) {
    arg.beginStructure();
    arg << rule.type << rule.pattern;
    arg.endStructure();
    return arg;
}

static const QDBusArgument &operator>>(const QDBusArgument &arg, PortalFilterRule &rule) {
    arg.beginStructure();
    arg >> rule.type >> rule.pattern;
    arg.endStructure();
    return arg;
}

static QDBusArgument &operator<<(QDBusArgument &arg, const PortalFilter &filter) {
    arg.beginStructure();
    arg << filter.label << filter.rules;
    arg.endStructure();
    return arg;
}

static const QDBusArgument &operator>>(const QDBusArgument &arg, PortalFilter &filter) {
    arg.beginStructure();
    arg >> filter.label >> filter.rules;
    arg.endStructure();
    return arg;
}

PortalFilePicker::PortalFilePicker(QObject *parent) : FilePicker(parent) {
    qDBusRegisterMetaType<PortalFilterRule>();
    qDBusRegisterMetaType<QList<PortalFilterRule>>();
    qDBusRegisterMetaType<PortalFilter>();
    qDBusRegisterMetaType<QList<PortalFilter>>();
}

void PortalFilePicker::openAudioFiles(const QString &title) {
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        emit failed(tr("Cannot open file picker: D-Bus session is unavailable."));
        return;
    }

    const QString token = "stagecue_" + QUuid::createUuid().toString(QUuid::Id128);
    QVariantMap options;
    options.insert("handle_token", token);
    options.insert("multiple", true);

    PortalFilter audioFilter;
    audioFilter.label = tr("Audio files");
    audioFilter.rules = {
        {1, "audio/*"},
        {0, "*.mp3"},  {0, "*.MP3"},
        {0, "*.wav"},  {0, "*.WAV"},
        {0, "*.flac"}, {0, "*.FLAC"},
        {0, "*.ogg"},  {0, "*.OGG"},
        {0, "*.m4a"},  {0, "*.M4A"},
        {0, "*.aac"},  {0, "*.AAC"},
        {0, "*.opus"}, {0, "*.OPUS"},
        {0, "*.aiff"}, {0, "*.AIFF"},
        {0, "*.aif"},  {0, "*.AIF"},
        {0, "*.wma"},  {0, "*.WMA"},
    };
    PortalFilter allFilter;
    allFilter.label = tr("All files");
    allFilter.rules = {{0, "*"}};

    options.insert("filters", QVariant::fromValue(QList<PortalFilter>{audioFilter, allFilter}));
    options.insert("current_filter", QVariant::fromValue(audioFilter));

    QDBusMessage call = QDBusMessage::createMethodCall(
        "org.freedesktop.portal.Desktop",
        "/org/freedesktop/portal/desktop",
        "org.freedesktop.portal.FileChooser",
        "OpenFile");
    call << QString() << title << options;

    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, bus]() mutable {
        watcher->deleteLater();
        QDBusPendingReply<QDBusObjectPath> reply = *watcher;
        if (reply.isError()) {
            emit failed(tr("File picker unavailable: %1").arg(reply.error().message()));
            return;
        }
        if (!m_activeRequestPath.isEmpty()) {
            bus.disconnect("org.freedesktop.portal.Desktop", m_activeRequestPath,
                           "org.freedesktop.portal.Request", "Response",
                           this, SLOT(handleResponse(uint,QVariantMap)));
        }
        m_activeRequestPath = reply.value().path();
        bus.connect("org.freedesktop.portal.Desktop", m_activeRequestPath,
                    "org.freedesktop.portal.Request", "Response",
                    this, SLOT(handleResponse(uint,QVariantMap)));
    });
}

void PortalFilePicker::handleResponse(uint response, const QVariantMap &results) {
    if (!m_activeRequestPath.isEmpty()) {
        QDBusConnection::sessionBus().disconnect(
            "org.freedesktop.portal.Desktop", m_activeRequestPath,
            "org.freedesktop.portal.Request", "Response",
            this, SLOT(handleResponse(uint,QVariantMap)));
        m_activeRequestPath.clear();
    }

    // 0 = accepted, 1 = cancelled by user, 2 = other error.
    if (response != 0)
        return;

    const QStringList uris = results.value("uris").toStringList();
    QStringList paths;
    paths.reserve(uris.size());
    for (const QString &uri : uris) {
        const QUrl url(uri);
        if (url.isLocalFile())
            paths.append(url.toLocalFile());
    }
    if (!paths.isEmpty())
        emit filesSelected(paths);
}
