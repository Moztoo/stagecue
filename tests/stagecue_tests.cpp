#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>

#include "backend.h"
#include "filepicker.h"
#include "playlistmodel.h"
#include "theme.h"
#include "translator.h"

namespace {

class FakeFilePicker : public FilePicker {
    Q_OBJECT
public:
    explicit FakeFilePicker(QObject *parent = nullptr) : FilePicker(parent) {}

    QStringList nextPaths;
    bool openCalled = false;

    void openAudioFiles(const QString &) override {
        openCalled = true;
        if (!nextPaths.isEmpty())
            emit filesSelected(nextPaths);
    }
};

QString createDummyFile(const QTemporaryDir &dir, const QString &name) {
    const QString path = dir.filePath(name);
    QFile file(path);
    if (file.open(QIODevice::WriteOnly))
        file.write("dummy");
    return path;
}

} // namespace

class StageCueTests : public QObject {
    Q_OBJECT

private slots:
    // Never invokes real audio playback so tests are 100% silent on live PA systems.
    void addUrlsFiltersAudioAndBuildsPlaylist() {
        QTemporaryDir stateDir;
        QTemporaryDir filesDir;
        const QString mp3 = createDummyFile(filesDir, "01_Opening_Intro.mp3");
        const QString wav = createDummyFile(filesDir, "02_Chorus_Track.wav");
        const QString txt = createDummyFile(filesDir, "setlist_notes.txt");

        Backend backend(nullptr, stateDir.path());
        backend.setMuted(true);

        const int added = backend.addUrls({
            QUrl::fromLocalFile(mp3),
            QUrl::fromLocalFile(txt),
            QUrl::fromLocalFile(wav),
        });

        QCOMPARE(added, 2);
        QCOMPARE(backend.trackCount(), 2);
        QCOMPARE(backend.currentIndex(), 0);
        QCOMPARE(backend.currentTitle(), QString("01 Opening Intro"));
        QCOMPARE(backend.nextTrackTitle(), QString("02 Chorus Track"));
        QVERIFY(!backend.isPlaying());
    }

    void addUrlsInsertsAtDropPosition() {
        QTemporaryDir stateDir;
        QTemporaryDir filesDir;
        const QString a = createDummyFile(filesDir, "Song_A.mp3");
        const QString b = createDummyFile(filesDir, "Song_B.mp3");
        const QString c = createDummyFile(filesDir, "Song_C.flac");

        Backend backend(nullptr, stateDir.path());
        backend.setMuted(true);
        backend.addPaths({a, c});
        backend.selectTrack(1, false);
        QCOMPARE(backend.currentTitle(), QString("Song C"));

        // Dropping at index 1 inserts Song B before Song C and shifts currentIndex.
        backend.addUrls({QUrl::fromLocalFile(b)}, 1);
        QCOMPARE(backend.trackCount(), 3);
        QCOMPARE(backend.playlist()->at(1).title, QString("Song B"));
        QCOMPARE(backend.currentIndex(), 2);
        QCOMPARE(backend.currentTitle(), QString("Song C"));
    }

    void reorderKeepsCurrentTrackSelected() {
        QTemporaryDir stateDir;
        QTemporaryDir filesDir;
        const QString a = createDummyFile(filesDir, "Alpha.wav");
        const QString b = createDummyFile(filesDir, "Beta.wav");
        const QString c = createDummyFile(filesDir, "Gamma.wav");

        Backend backend(nullptr, stateDir.path());
        backend.setMuted(true);
        backend.addPaths({a, b, c});
        backend.selectTrack(1, false);
        QCOMPARE(backend.currentTitle(), QString("Beta"));

        // Move Beta to top.
        QVERIFY(backend.moveTrack(1, 0));
        QCOMPARE(backend.currentIndex(), 0);
        QCOMPARE(backend.currentTitle(), QString("Beta"));

        // Move Gamma above Beta.
        QVERIFY(backend.moveTrack(2, 0));
        QCOMPARE(backend.currentIndex(), 1);
        QCOMPARE(backend.currentTitle(), QString("Beta"));
    }

    void autoStopAtEndMarksPlayedAndCuesNextWithoutPlaying() {
        QTemporaryDir stateDir;
        QTemporaryDir filesDir;
        const QString a = createDummyFile(filesDir, "First.wav");
        const QString b = createDummyFile(filesDir, "Second.wav");

        Backend backend(nullptr, stateDir.path());
        backend.setMuted(true);
        backend.setAutoCueNext(true);
        backend.addPaths({a, b});
        QCOMPARE(backend.currentIndex(), 0);

        backend.simulateTrackEnded();

        // Must remain stopped, mark first track as played, and cue second track in standby.
        QVERIFY(!backend.isPlaying());
        QVERIFY(backend.justFinished());
        QVERIFY(backend.playlist()->at(0).played);
        QVERIFY(!backend.playlist()->at(1).played);
        QCOMPARE(backend.currentIndex(), 1);
        QCOMPARE(backend.currentTitle(), QString("Second"));

        // Finishing the final track stays stopped on the final track and marks it played.
        backend.simulateTrackEnded();
        QVERIFY(!backend.isPlaying());
        QVERIFY(backend.playlist()->at(1).played);
        QCOMPARE(backend.currentIndex(), 1);
    }

    void autoStopWithoutAutoCueStaysOnFinishedTrack() {
        QTemporaryDir stateDir;
        QTemporaryDir filesDir;
        const QString a = createDummyFile(filesDir, "First.mp3");
        const QString b = createDummyFile(filesDir, "Second.mp3");

        Backend backend(nullptr, stateDir.path());
        backend.setMuted(true);
        backend.setAutoCueNext(false);
        backend.addPaths({a, b});

        backend.simulateTrackEnded();

        QVERIFY(!backend.isPlaying());
        QVERIFY(backend.playlist()->at(0).played);
        QCOMPARE(backend.currentIndex(), 0);
    }

    void undoRedoRestoresPlaylistChanges() {
        QTemporaryDir stateDir;
        QTemporaryDir filesDir;
        const QString a = createDummyFile(filesDir, "One.mp3");
        const QString b = createDummyFile(filesDir, "Two.mp3");

        Backend backend(nullptr, stateDir.path());
        backend.setMuted(true);
        backend.addPaths({a, b});
        QCOMPARE(backend.trackCount(), 2);

        QVERIFY(backend.removeTrack(0));
        QCOMPARE(backend.trackCount(), 1);
        QCOMPARE(backend.currentTitle(), QString("Two"));

        QVERIFY(backend.undo());
        QCOMPARE(backend.trackCount(), 2);
        QCOMPARE(backend.currentTitle(), QString("One"));

        QVERIFY(backend.redo());
        QCOMPARE(backend.trackCount(), 1);
        QCOMPARE(backend.currentTitle(), QString("Two"));
    }

    void setlistPersistsAtomicallyAcrossSessions() {
        QTemporaryDir stateDir;
        QTemporaryDir filesDir;
        const QString a = createDummyFile(filesDir, "Intro.wav");
        const QString b = createDummyFile(filesDir, "Finale.wav");

        {
            Backend first(nullptr, stateDir.path());
            first.setMuted(true);
            first.setAutoCueNext(false);
            first.addPaths({a, b});
            first.moveTrack(1, 0);
        }

        Backend second(nullptr, stateDir.path());
        second.setMuted(true);
        QCOMPARE(second.trackCount(), 2);
        QCOMPARE(second.playlist()->at(0).title, QString("Finale"));
        QCOMPARE(second.playlist()->at(1).title, QString("Intro"));
        QCOMPARE(second.autoCueNext(), false);
    }

    void filePickerAddsSelectedTracks() {
        QTemporaryDir stateDir;
        QTemporaryDir filesDir;
        const QString a = createDummyFile(filesDir, "Picked.ogg");

        FakeFilePicker picker;
        picker.nextPaths = {a};

        Backend backend(&picker, stateDir.path());
        backend.setMuted(true);
        backend.openFilePicker();

        QVERIFY(picker.openCalled);
        QCOMPARE(backend.trackCount(), 1);
        QCOMPARE(backend.currentTitle(), QString("Picked"));
    }

    void ffprobePopulatesTrackDuration() {
        QTemporaryDir stateDir;
        QTemporaryDir filesDir;
        const QString a = createDummyFile(filesDir, "Measured.wav");
        const QString fakeFfprobe = filesDir.filePath("ffprobe");
        write(fakeFfprobe, "#!/bin/sh\necho 185.4\n");
        QVERIFY(QFile::setPermissions(fakeFfprobe, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));

        Backend backend(nullptr, stateDir.path(), fakeFfprobe);
        backend.setMuted(true);
        backend.addPaths({a});

        QTRY_COMPARE(backend.playlist()->at(0).durationMs, qint64(185400));
        QCOMPARE(backend.totalSetlistDuration(), QString("03:05"));
    }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QString("black"));
    }

    void themeReadsAccent() {
        QTemporaryDir dir;
        QDir(dir.path()).mkpath("theme");
        write(dir.path() + "/theme/colors.toml", "accent = \"#112233\"\n");

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#112233"));
        QCOMPARE(theme.accentForeground(), QString("white"));
    }

    void themeFollowsHyprlandRounding() {
        QTemporaryDir dir;
        const QString response = dir.filePath("response.json");
        const QString command = dir.filePath("hyprctl");
        write(command, "#!/bin/sh\ncat '" + response.toUtf8() + "'\n");
        QVERIFY(QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        write(response, "{\"int\":0}");

        Theme theme(dir.path(), nullptr, command);
        QCOMPARE(theme.radius(), 0);
        write(response, "{\"int\":6}");
        QTRY_COMPARE(theme.radius(), 6);
    }

    void translatorFallsBackAndTranslatesSpanish() {
        QTemporaryDir dir;
        Translator fallback(dir.path() + "/language", dir.path());
        QCOMPARE(fallback.language(), QString("en"));
        QVERIFY(fallback.translate("Main", "Setlist").isNull());

        write(dir.path() + "/language", "es-MX\n");
        write(dir.path() + "/es.json",
              R"({"Clear": "Vaciar", "%n tracks": {"one": "%n pista", "other": "%n pistas"}})");

        Translator spanish(dir.path() + "/language", dir.path());
        QCOMPARE(spanish.language(), QString("es-MX"));
        QCOMPARE(spanish.translate("Main", "Clear"), QString("Vaciar"));
        QCOMPARE(spanish.translate("Main", "%n tracks", nullptr, 1), QString("%n pista"));
        QCOMPARE(spanish.translate("Main", "%n tracks", nullptr, 4), QString("%n pistas"));
    }

private:
    static void write(const QString &path, const QByteArray &contents) {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(contents);
    }
};

QTEST_MAIN(StageCueTests)
#include "stagecue_tests.moc"
