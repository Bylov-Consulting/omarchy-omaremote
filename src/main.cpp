// OmaRemote — keeps your Remote Desktop servers and opens them with FreeRDP.

#include <QGuiApplication>
#include <QIcon>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QStandardPaths>
#include <QUrl>
#include <sys/prctl.h>

#include "backend.h"
#include "keyring.h"
#include "theme.h"
#include "translator.h"

int main(int argc, char *argv[]) {
    // Passwords pass through this process's memory on their way to FreeRDP.
    // Not dumpable means no core dump of it is written on a crash, and other
    // programs running as the same user can't attach to it or read its memory.
    prctl(PR_SET_DUMPABLE, 0, 0, 0, 0);

    QGuiApplication app(argc, argv);
    app.setApplicationName("omaremote");
    app.setApplicationDisplayName("OmaRemote");
    app.setApplicationVersion("0.1.0");

    // Matches the window to omaremote.desktop, so the compositor (Wayland
    // app_id) and the launcher pick up the installed icon.
    app.setDesktopFileName("omaremote");
    app.setWindowIcon(QIcon::fromTheme("omaremote"));

    // One OmaRemote per user. Closing the window while sessions are open
    // only hides it, so launching it again asks the running one to show its
    // window instead of starting a second, empty one. The socket lives in
    // the user's private runtime directory.
    const QString runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    const QString socketPath = runtime.isEmpty() ? QString() : runtime + "/omaremote.sock";
    if (!socketPath.isEmpty()) {
        QLocalSocket running;
        running.connectToServer(socketPath);
        if (running.waitForConnected(500)) {
            running.write("show\n");
            running.waitForBytesWritten(500);
            return 0;
        }
    }

    // The window decides when to quit: closing it with sessions open hides it.
    app.setQuitOnLastWindowClosed(false);

    QQuickStyle::setStyle("Material");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    SecretToolKeyring keyring;
    Backend backend(&keyring);

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;
    QObject *window = engine.rootObjects().first();

    QLocalServer server;
    if (!socketPath.isEmpty()) {
        server.setSocketOptions(QLocalServer::UserAccessOption);
        QLocalServer::removeServer(socketPath); // left behind by a crash
        server.listen(socketPath);
        QObject::connect(&server, &QLocalServer::newConnection, &server, [&server, window] {
            while (QLocalSocket *client = server.nextPendingConnection()) {
                QObject::connect(client, &QLocalSocket::disconnected, client, &QObject::deleteLater);
                client->disconnectFromServer();
                QMetaObject::invokeMethod(window, "present");
            }
        });
    }

    return app.exec();
}
