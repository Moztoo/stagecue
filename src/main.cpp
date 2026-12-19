// stagecue — live backing track player that auto-stops after every track.

#include <QCommandLineParser>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QUrl>

#include "backend.h"
#include "portalfilepicker.h"
#include "theme.h"
#include "translator.h"

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    app.setApplicationName("stagecue");
    app.setApplicationVersion("0.1.0");

    // Matches the window to stagecue.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon.
    app.setDesktopFileName("stagecue");
    app.setWindowIcon(QIcon::fromTheme("stagecue"));

    QQuickStyle::setStyle("Material");

    QCommandLineParser parser;
    parser.setApplicationDescription(QGuiApplication::translate(
        "main", "Live backing track player with automatic stop at end of track"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument("files", QGuiApplication::translate("main", "Audio files to add to the setlist."),
                                 "[files...]");
    parser.process(app);

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    PortalFilePicker picker;
    Backend backend(&picker);

    const QStringList args = parser.positionalArguments();
    if (!args.isEmpty())
        backend.addPaths(args);

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    return app.exec();
}
