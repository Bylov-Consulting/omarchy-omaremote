// OmaRemote — keeps your Remote Desktop servers and opens them with FreeRDP.

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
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

    return app.exec();
}
