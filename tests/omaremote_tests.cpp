#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "rdp.h"
#include "server.h"
#include "theme.h"
#include "translator.h"

// Keeps passwords in memory so tests never touch the real keyring.
class FakeKeyring : public Keyring {
public:
    QHash<QString, QString> stored;
    void lookup(const QString &id, LookupDone done) override { done(stored.contains(id), stored.value(id), {}); }
    void store(const QString &id, const QString &, const QString &password, Done done) override {
        stored[id] = password;
        done(true, {});
    }
    void remove(const QString &id, Done done) override {
        stored.remove(id);
        done(true, {});
    }
};

class OmaRemoteTests : public QObject {
    Q_OBJECT

private slots:
    void serversRoundTripThroughDisk()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("nested/servers.json");
        Server server;
        server.id = "abc";
        server.name = "Office";
        server.host = "10.0.0.5:3390";
        server.username = "admin";
        server.domain = "CORP";
        server.fullscreen = true;
        server.clipboard = false;
        QVERIFY(ServerStore::save(path, {server}));

        const auto loaded = ServerStore::load(path);
        QCOMPARE(loaded.size(), 1);
        QCOMPARE(loaded[0].name, QString("Office"));
        QCOMPARE(loaded[0].host, QString("10.0.0.5:3390"));
        QCOMPARE(loaded[0].domain, QString("CORP"));
        QVERIFY(loaded[0].fullscreen);
        QVERIFY(!loaded[0].clipboard);
    }

    void brokenServerFileIsReported()
    {
        QTemporaryDir dir;
        write(dir.filePath("servers.json"), "{ not json");
        QString error;
        QVERIFY(ServerStore::load(dir.filePath("servers.json"), &error).isEmpty());
        QVERIFY(!error.isEmpty());
    }

    void argumentsCarryTheServer()
    {
        Server server;
        server.name = "Office";
        server.host = " 10.0.0.5 ";
        server.domain = "CORP";
        server.homeDrive = true;
        const auto args = Rdp::arguments(server, "admin", "s3cret pass", 125);
        QVERIFY(args.contains("/v:10.0.0.5"));
        QVERIFY(args.contains("/u:admin"));
        QVERIFY(args.contains("/d:CORP"));
        QVERIFY(args.contains("/p:s3cret pass"));
        QVERIFY(args.contains("/t:Office"));
        QVERIFY(args.contains("/scale-desktop:125"));
        QVERIFY(args.contains("+clipboard"));
        QVERIFY(args.contains("+home-drive"));
        QVERIFY(!args.contains("/f"));
    }

    void argumentsLeaveOutWhatIsMissing()
    {
        Server server;
        server.host = "box";
        server.fullscreen = true;
        server.clipboard = false;
        const auto args = Rdp::arguments(server, {}, {}, 0);
        QVERIFY(args.contains("/f"));
        QVERIFY(args.contains("-clipboard"));
        QVERIFY(args.contains("/t:box"));
        for (const auto &arg : args) {
            QVERIFY(!arg.startsWith("/u:"));
            QVERIFY(!arg.startsWith("/p:"));
            QVERIFY(!arg.startsWith("/d:"));
            QVERIFY(!arg.startsWith("/scale-desktop"));
        }
    }

    void desktopScaleSnapsToWindowsSteps()
    {
        QCOMPARE(Rdp::desktopScaleFor(1.0), 100);
        QCOMPARE(Rdp::desktopScaleFor(1.3333), 125);
        QCOMPARE(Rdp::desktopScaleFor(1.6), 150);
        QCOMPARE(Rdp::desktopScaleFor(2.0), 200);
        QCOMPARE(Rdp::desktopScaleFor(0), 100);
    }

    void exitCodesBecomeOutcomes()
    {
        QCOMPARE(Rdp::interpretExit(0).outcome, Rdp::Outcome::Closed);
        QCOMPARE(Rdp::interpretExit(11).outcome, Rdp::Outcome::Closed);
        QCOMPARE(Rdp::interpretExit(132).outcome, Rdp::Outcome::Credentials);
        QCOMPARE(Rdp::interpretExit(154).outcome, Rdp::Outcome::Credentials);
        QCOMPARE(Rdp::interpretExit(145).outcome, Rdp::Outcome::Cancelled);
        QCOMPARE(Rdp::interpretExit(140).outcome, Rdp::Outcome::Failed);
        QVERIFY(!Rdp::interpretExit(141).message.isEmpty());
        // Unknown codes fall back to FreeRDP's own words, then to the code.
        QCOMPARE(Rdp::interpretExit(77, "Boom.").message, QString("Boom."));
        QVERIFY(Rdp::interpretExit(77).message.contains("77"));
    }

    void savingAddsAndKeepsPasswordsInTheKeyring()
    {
        QTemporaryDir dir;
        FakeKeyring keyring;
        Backend backend(&keyring, dir.filePath("servers.json"), "true");
        const QString id = backend.saveServer({{"host", "10.0.0.9"}, {"name", "Lab"}, {"password", "pw"}});
        QVERIFY(!id.isEmpty());
        QCOMPARE(backend.servers().size(), 1);
        QCOMPARE(keyring.stored.value(id), QString("pw"));

        // The password is never written to disk.
        QFile file(dir.filePath("servers.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(!file.readAll().contains("\"pw\""));

        // Editing without a password keeps the stored one.
        QCOMPARE(backend.saveServer({{"id", id}, {"host", "10.0.0.10"}}), id);
        QCOMPARE(keyring.stored.value(id), QString("pw"));
        QCOMPARE(backend.server(id).value("host").toString(), QString("10.0.0.10"));

        backend.removeServer(id);
        QVERIFY(backend.servers().isEmpty());
        QVERIFY(!keyring.stored.contains(id));
    }

    void savingRejectsBadInput()
    {
        QTemporaryDir dir;
        FakeKeyring keyring;
        Backend backend(&keyring, dir.filePath("servers.json"), "true");
        QVERIFY(backend.saveServer({{"host", "  "}}).isEmpty());
        QVERIFY(backend.statusIsError());
        QVERIFY(backend.saveServer({{"host", "a"}, {"password", "x\n/v:evil"}}).isEmpty());
        QVERIFY(backend.servers().isEmpty());
    }

    void connectingWithoutAPasswordAsksForOne()
    {
        QTemporaryDir dir;
        FakeKeyring keyring;
        Backend backend(&keyring, dir.filePath("servers.json"), "true");
        const QString id = backend.saveServer({{"host", "box"}, {"username", "me"}});
        QSignalSpy asked(&backend, &Backend::credentialsNeeded);
        backend.connectTo(id);
        QCOMPARE(asked.size(), 1);
        QCOMPARE(asked[0][1].toString(), QString("me"));
        QCOMPARE(backend.sessionCount(), 0);
    }

    void sessionSendsArgumentsOnStdinAndReportsTheExit()
    {
        QTemporaryDir dir;
        const QString fake = dir.filePath("fake-freerdp"), received = dir.filePath("stdin.txt");
        write(fake, "#!/bin/sh\necho \"$@\" > '" + dir.filePath("argv.txt").toUtf8() + "'\ncat > '" + received.toUtf8()
                        + "'\nexit 141\n");
        QFile::setPermissions(fake, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

        FakeKeyring keyring;
        Backend backend(&keyring, dir.filePath("servers.json"), fake);
        const QString id = backend.saveServer({{"host", "box"}, {"username", "me"}, {"password", "pw"}});
        backend.connectTo(id);
        QCOMPARE(backend.sessionCount(), 1);
        QTRY_COMPARE(backend.sessionCount(), 0);

        QVERIFY(backend.statusIsError());
        QFile argv(dir.filePath("argv.txt"));
        QVERIFY(argv.open(QIODevice::ReadOnly));
        QCOMPARE(argv.readAll().trimmed(), QByteArray("/args-from:stdin"));
        QFile input(received);
        QVERIFY(input.open(QIODevice::ReadOnly));
        const auto lines = QString::fromUtf8(input.readAll()).split('\n');
        QVERIFY(lines.contains("/v:box"));
        QVERIFY(lines.contains("/p:pw"));
        QVERIFY(!backend.server(id).value("lastConnected").toString().isEmpty());
    }

    void rejectedPasswordAsksAgain()
    {
        QTemporaryDir dir;
        const QString fake = dir.filePath("fake-freerdp");
        write(fake, "#!/bin/sh\ncat >/dev/null\nexit 132\n");
        QFile::setPermissions(fake, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

        FakeKeyring keyring;
        Backend backend(&keyring, dir.filePath("servers.json"), fake);
        const QString id = backend.saveServer({{"host", "box"}, {"username", "me"}, {"password", "old"}});
        QSignalSpy asked(&backend, &Backend::credentialsNeeded);
        backend.connectTo(id);
        QTRY_COMPARE(asked.size(), 1);
        QVERIFY(!asked[0][2].toString().isEmpty());

        // Signing in again with "remember" replaces the stored password.
        backend.connectWith(id, "me2", "new", true);
        QCOMPARE(keyring.stored.value(id), QString("new"));
        QCOMPARE(backend.server(id).value("username").toString(), QString("me2"));
        QTRY_COMPARE(backend.sessionCount(), 0);
    }

    void disconnectingIsNotAnError()
    {
        QTemporaryDir dir;
        const QString fake = dir.filePath("fake-freerdp");
        // Like FreeRDP: a terminated session exits with "connection failed".
        write(fake, "#!/bin/sh\ncat >/dev/null\ntrap 'exit 131' TERM\nsleep 30 &\nwait\n");
        QFile::setPermissions(fake, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

        FakeKeyring keyring;
        Backend backend(&keyring, dir.filePath("servers.json"), fake);
        const QString id = backend.saveServer({{"host", "box"}, {"username", "me"}, {"password", "pw"}});
        backend.connectTo(id);
        QCOMPARE(backend.sessionCount(), 1);
        QTest::qWait(200);
        backend.disconnectSession(id);
        QTRY_COMPARE(backend.sessionCount(), 0);
        QVERIFY(!backend.statusIsError());
    }

    void missingFreeRdpIsReported()
    {
        QTemporaryDir dir;
        FakeKeyring keyring;
        Backend backend(&keyring, dir.filePath("servers.json"), "definitely-not-installed-freerdp");
        QVERIFY(backend.freerdpMissing());
        const QString id = backend.saveServer({{"host", "box"}});
        backend.connectTo(id);
        QVERIFY(backend.statusIsError());
        QCOMPARE(backend.sessionCount(), 0);
    }

    void themeFallsBack()
    {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QString("black"));
        QVERIFY(theme.dark());
        QVERIFY(!theme.surface().isEmpty());
    }

    void themeReadsThePalette()
    {
        QTemporaryDir dir;
        QDir(dir.path()).mkpath("theme");
        write(dir.path() + "/theme/colors.toml",
              "mode = \"light\"\naccent = \"#112233\"\nbackground = \"#eff1f5\"\nselection = \"#ccd0da\"\n");
        Theme theme(dir.path());
        QVERIFY(!theme.dark());
        QCOMPARE(theme.accent(), QString("#112233"));
        QCOMPARE(theme.accentForeground(), QString("white"));
        QCOMPARE(theme.background(), QString("#eff1f5"));
        QCOMPARE(theme.selection(), QString("#ccd0da"));
        // Keys the theme leaves out are derived rather than empty.
        QVERIFY(!theme.strong().isEmpty());
    }

    void themeFollowsHyprlandRounding()
    {
        QTemporaryDir dir;
        const QString response = dir.filePath("response.json"), command = dir.filePath("hyprctl");
        write(command, "#!/bin/sh\ncat '" + response.toUtf8() + "'\n");
        QVERIFY(QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        write(response, "{\"int\":0}");

        Theme theme(dir.path(), nullptr, command);
        QCOMPARE(theme.radius(), 0);
        write(response, "{\"int\":6}");
        QTRY_COMPARE(theme.radius(), 6);
    }

    void translatorFallsBackToEnglish()
    {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void danishCatalogLoads()
    {
        // The Danish catalog is compiled in and picked up from the language file.
        QTemporaryDir dir;
        write(dir.path() + "/language", "da\n");
        Translator translator(dir.path() + "/language", ":/i18n");
        QCOMPARE(translator.language(), QString("da"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Gem"));
        QCOMPARE(translator.translate("Main", "%n servers", nullptr, 2), QString("%n servere"));
    }

private:
    static void write(const QString &path, const QByteArray &contents)
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(contents);
    }
};

QTEST_MAIN(OmaRemoteTests)
#include "omaremote_tests.moc"
