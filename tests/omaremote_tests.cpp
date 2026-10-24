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

// Keeps passwords in memory so tests never touch the real keyring. Like the
// real one, a password is only found again for the host it was stored for.
class FakeKeyring : public Keyring {
public:
    QHash<QString, QString> stored; // id → password
    QHash<QString, QString> hosts;  // id → host it belongs to
    void lookup(const QString &id, const QString &host, LookupDone done) override {
        const bool found = stored.contains(id) && hosts.value(id) == host.trimmed().toLower();
        done(found, found ? stored.value(id) : QString(), {});
    }
    void store(const QString &id, const QString &host, const QString &, const QString &password, Done done) override {
        stored[id] = password;
        hosts[id] = host.trimmed().toLower();
        done(true, {});
    }
    void remove(const QString &id, Done done) override {
        stored.remove(id);
        hosts.remove(id);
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

    void legacyRdpSecurityIsRefused()
    {
        Server server;
        server.host = "box";
        const auto args = Rdp::arguments(server, "me", "pw", 0);
        QVERIFY(args.contains("/sec:rdp:off"));
        // Certificate checks are left to FreeRDP's safe default.
        for (const auto &arg : args)
            QVERIFY(!arg.startsWith("/cert"));
        QCOMPARE(Rdp::interpretExit(133).outcome, Rdp::Outcome::Failed);
    }

    void unsafeFieldsNeverBecomeArguments()
    {
        QVERIFY(Rdp::isSafeField("p@ss wörd \\ \" ' /v:x"));
        for (const QString bad : {QString("a\nb"), QString("a\rb"), QString("a") + QChar(0) + "b", QString("a\tb"),
                                  QString("a") + QChar(0x85) + "b", QString("a") + QChar(0x2028) + "b",
                                  QString("a") + QChar(0x7f)}) {
            QVERIFY(!Rdp::isSafeField(bad));
            Server server;
            server.host = "box";
            QVERIFY(Rdp::arguments(server, "me", bad, 0).isEmpty());
            server.host = bad;
            QVERIFY(Rdp::arguments(server, "me", "pw", 0).isEmpty());
        }
    }

    void tamperedConfigIsRefusedAtLaunch()
    {
        // servers.json edited by hand to smuggle in an extra FreeRDP option.
        QTemporaryDir dir;
        write(dir.filePath("servers.json"),
              R"({"servers":[{"id":"x","host":"box\n/cert:ignore","username":"me"}]})");
        const QString fake = dir.filePath("fake-freerdp");
        write(fake, "#!/bin/sh\ntouch '" + dir.filePath("ran").toUtf8() + "'\n");
        QFile::setPermissions(fake, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

        FakeKeyring keyring;
        Backend backend(&keyring, dir.filePath("servers.json"), fake);
        backend.connectWith("x", "me", "pw", false);
        QVERIFY(backend.statusIsError());
        QCOMPARE(backend.sessionCount(), 0);
        QTest::qWait(100);
        QVERIFY(!QFile::exists(dir.filePath("ran")));
    }

    void passwordStaysWithItsHost()
    {
        QTemporaryDir dir;
        FakeKeyring keyring;
        Backend backend(&keyring, dir.filePath("servers.json"), "true");
        const QString id = backend.saveServer({{"host", "trusted.lan"}, {"username", "me"}, {"password", "pw"}});
        QCOMPARE(keyring.stored.value(id), QString("pw"));

        // Pointing the server elsewhere drops the saved password, so it is
        // never sent to the new host; connecting asks again.
        QCOMPARE(backend.saveServer({{"id", id}, {"host", "other.example"}, {"username", "me"}}), id);
        QVERIFY(!keyring.stored.contains(id));
        QSignalSpy asked(&backend, &Backend::credentialsNeeded);
        backend.connectTo(id);
        QCOMPARE(asked.size(), 1);
        QCOMPARE(backend.sessionCount(), 0);

        // Only the case of the host changing keeps it.
        QCOMPARE(backend.saveServer({{"id", id}, {"host", "other.example"}, {"password", "pw2"}}), id);
        QCOMPARE(backend.saveServer({{"id", id}, {"host", "OTHER.example"}}), id);
        QCOMPARE(keyring.stored.value(id), QString("pw2"));
    }

    void serverListIsPrivate()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("omaremote/servers.json");
        FakeKeyring keyring;
        Backend backend(&keyring, path, "true");
        QVERIFY(!backend.saveServer({{"host", "box"}}).isEmpty());
        const auto owner = QFile::ReadOwner | QFile::WriteOwner;
        QCOMPARE(QFile::permissions(path) & ~(QFile::ReadUser | QFile::WriteUser), owner);
        QVERIFY(!(QFileInfo(dir.filePath("omaremote")).permissions()
                  & (QFile::ReadGroup | QFile::ExeGroup | QFile::ReadOther | QFile::ExeOther)));

        // A list left readable by an older version is tightened on start.
        QFile::setPermissions(path, owner | QFile::ReadGroup | QFile::ReadOther);
        Backend again(&keyring, path, "true");
        QVERIFY(!(QFile::permissions(path) & (QFile::ReadGroup | QFile::ReadOther)));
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

    void closingTheWindowIsNotAnError()
    {
        // What FreeRDP prints when its window is closed (Super+W): exit 131,
        // the same code as an unreachable server, with the line split across
        // reads the way a pipe can deliver it.
        Rdp::SessionLog closed;
        closed.feed("[21:47:11:498] [1:2] [INFO][com.freerdp.gdi] - [gdi_init_ex]: Local framebuffer\n"
                    "[21:47:15:745] [1:2] [ERROR][com.freerdp.core] - [freerdp_abort_connect_context]: ERRCONNECT_CONN");
        closed.feed("ECT_CANCELLED [0x0002000B]\n");
        QVERIFY(closed.connected());
        QVERIFY(closed.cancelled());
        QCOMPARE(closed.interpret(131).outcome, Rdp::Outcome::Closed);

        // An unreachable server never connects or cancels.
        Rdp::SessionLog unreachable;
        unreachable.feed("[x] [ERROR][com.freerdp.core.nego] - [nego_connect]: Failed to connect\nThe connection failed.\n");
        QCOMPARE(unreachable.interpret(131).outcome, Rdp::Outcome::Failed);
        QCOMPARE(unreachable.interpret(131).message, Rdp::interpretExit(131).message);

        // A session that was up and then dropped says so.
        Rdp::SessionLog dropped;
        dropped.feed("[x] [INFO][com.freerdp.gdi] - [gdi_init_ex]: Local framebuffer\n");
        const auto lost = dropped.interpret(131);
        QCOMPARE(lost.outcome, Rdp::Outcome::Failed);
        QVERIFY(lost.message != Rdp::interpretExit(131).message);

        // Plain lines are still kept as the detail for unknown codes.
        QCOMPARE(unreachable.detail(), QString("The connection failed."));
    }

    void windowClosedSessionEndsQuietly()
    {
        QTemporaryDir dir;
        const QString fake = dir.filePath("fake-freerdp");
        write(fake, "#!/bin/sh\ncat >/dev/null\n"
                    "echo '[1] [INFO][com.freerdp.gdi] - [gdi_init_ex]: Local framebuffer'\n"
                    "echo '[2] [WARN][com.freerdp.client.common] - [client_auto_reconnect_ex]: Connection aborted by user'\n"
                    "exit 131\n");
        QFile::setPermissions(fake, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

        FakeKeyring keyring;
        Backend backend(&keyring, dir.filePath("servers.json"), fake);
        const QString id = backend.saveServer({{"host", "box"}, {"username", "me"}, {"password", "pw"}});
        backend.connectTo(id);
        QTRY_COMPARE(backend.sessionCount(), 0);
        QVERIFY(!backend.statusIsError());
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
        QCOMPARE(backend.saveServer({{"id", id}, {"host", "10.0.0.9"}, {"name", "Lab 2"}}), id);
        QCOMPARE(keyring.stored.value(id), QString("pw"));
        QCOMPARE(backend.server(id).value("name").toString(), QString("Lab 2"));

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
        // Messages built from C++ string literals split over lines match too.
        const QString english = Rdp::interpretExit(133).message;
        QVERIFY(!translator.translate("Rdp", english.toUtf8().constData()).isEmpty());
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
