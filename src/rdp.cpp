#include "rdp.h"

#include <QCoreApplication>
#include <cmath>

namespace {
QString tr(const char *text) {
    return QCoreApplication::translate("Rdp", text);
}
}

bool Rdp::fitsOnOneLine(const QString &text) {
    return !text.contains('\n') && !text.contains('\r');
}

int Rdp::desktopScaleFor(double monitorScale) {
    static const int steps[] = {100, 125, 150, 175, 200, 225, 250, 300, 350, 400, 450, 500};
    if (!(monitorScale > 0))
        return 100;
    const double wanted = monitorScale * 100;
    int best = steps[0];
    for (int step : steps)
        if (std::abs(step - wanted) < std::abs(best - wanted))
            best = step;
    return best;
}

QStringList Rdp::arguments(const Server &server, const QString &username, const QString &password, int desktopScale) {
    QStringList args;
    args << "/v:" + server.host.trimmed();
    if (!username.isEmpty())
        args << "/u:" + username;
    if (!server.domain.isEmpty())
        args << "/d:" + server.domain;
    if (!password.isEmpty())
        args << "/p:" + password;

    args << "/t:" + server.displayName();
    // Hyprland matches windows on this, so window rules can target sessions.
    args << "/wm-class:omaremote-session";

    // The remote desktop follows the window as it is tiled and resized.
    args << "+dynamic-resolution";
    if (server.fullscreen)
        args << "/f";
    if (desktopScale > 0)
        args << QString("/scale-desktop:%1").arg(desktopScale);

    args << (server.clipboard ? "+clipboard" : "-clipboard");
    if (server.homeDrive)
        args << "+home-drive";

    // Dropped Wi-Fi or a laptop lid shouldn't end the session.
    args << "+auto-reconnect";
    return args;
}

Rdp::Result Rdp::interpretExit(int code, const QString &detail) {
    switch (code) {
    case 0:  // success
    case 1:  // disconnect
    case 2:  // logoff
    case 11: // disconnect by user
        return {Outcome::Closed, {}};
    case 3:
        return {Outcome::Failed, tr("The session was closed for being idle.")};
    case 4:
        return {Outcome::Failed, tr("The server gave up waiting for the logon.")};
    case 5:
        return {Outcome::Failed, tr("Someone else connected to this session.")};
    case 7:
    case 8:
        return {Outcome::Failed, tr("The server refused the connection.")};
    case 9:
    case 144:
    case 155:
        return {Outcome::Failed, tr("This account isn't allowed to log on remotely.")};
    case 10:
        return {Outcome::Credentials, tr("The server wants you to sign in again.")};
    case 18:
    case 26:
        return {Outcome::Failed, tr("The server has no Remote Desktop licenses left.")};
    case 132:
    case 134:
    case 154:
    case 159:
        return {Outcome::Credentials, tr("The username or password was not accepted.")};
    case 135:
        return {Outcome::Failed, tr("The account is locked.")};
    case 139:
    case 140:
        return {Outcome::Failed, tr("The server's name could not be found.")};
    case 131:
    case 141:
    case 147:
        return {Outcome::Failed, tr("Could not reach the server.")};
    case 143:
        return {Outcome::Failed, tr("The secure connection to the server failed.")};
    case 145:
        return {Outcome::Cancelled, {}};
    case 148:
    case 149:
    case 152:
        return {Outcome::Failed, tr("The password has expired. Change it on the server first.")};
    case 150:
        return {Outcome::Failed, tr("The domain controller could not be reached.")};
    case 151:
    case 157:
        return {Outcome::Failed, tr("The account is disabled or expired.")};
    case 156:
    case 158:
        return {Outcome::Failed, tr("This account may not log on to the server now.")};
    case 160:
        return {Outcome::Failed, tr("The server is still starting up. Try again shortly.")};
    case 161:
        return {Outcome::Failed, tr("The server requires network level authentication.")};
    default:
        break;
    }
    if (!detail.isEmpty())
        return {Outcome::Failed, detail};
    return {Outcome::Failed, tr("The connection ended with an error (code %1).").arg(code)};
}
