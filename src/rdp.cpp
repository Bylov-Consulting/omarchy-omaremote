#include "rdp.h"

#include <QCoreApplication>
#include <cmath>

namespace {
QString tr(const char *text) {
    return QCoreApplication::translate("Rdp", text);
}
}

bool Rdp::isSafeField(const QString &text) {
    for (const QChar c : text) {
        const char16_t u = c.unicode();
        // C0 controls, DEL, C1 controls (NEL among them), and the Unicode line
        // and paragraph separators.
        if (u < 0x20 || (u >= 0x7f && u <= 0x9f) || u == 0x2028 || u == 0x2029)
            return false;
    }
    return true;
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
    for (const auto &field : {server.name, server.host, server.username, server.domain, username, password})
        if (!isSafeField(field))
            return {};

    QStringList args;
    args << "/v:" + server.host.trimmed();
    if (!username.isEmpty())
        args << "/u:" + username;
    if (!server.domain.isEmpty())
        args << "/d:" + server.domain;
    if (!password.isEmpty())
        args << "/p:" + password;

    // Never fall back to legacy "RDP security": it can't verify the server, so
    // someone in the middle could force it and read the password. TLS and NLA
    // stay on, and FreeRDP keeps checking the server's certificate.
    args << "/sec:rdp:off";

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
    case 133:
        // Also what a server offering only legacy RDP security ends in, since
        // OmaRemote turns that off.
        return {Outcome::Failed, tr("Could not agree on a secure connection. If the server only offers legacy RDP "
                                    "security, turn on network level authentication (NLA) or TLS there.")};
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

void Rdp::SessionLog::feed(const QByteArray &chunk) {
    // Output arrives in arbitrary pieces; only act on whole lines.
    m_partial += chunk;
    qsizetype end;
    while ((end = m_partial.indexOf('\n')) >= 0) {
        line(QString::fromUtf8(m_partial.left(end)).trimmed());
        m_partial.remove(0, end + 1);
    }
    // A runaway line without a newline shouldn't grow without bound.
    if (m_partial.size() > 64 * 1024)
        m_partial.clear();
}

void Rdp::SessionLog::line(const QString &text) {
    if (text.isEmpty())
        return;
    // Closing the window, or terminating FreeRDP, cancels the connection.
    if (text.contains("ERRCONNECT_CONNECT_CANCELLED") || text.contains("Connection aborted by user"))
        m_cancelled = true;
    // The screen is only set up once the server has let the session in.
    if (text.contains("gdi_init_ex"))
        m_connected = true;
    // Log lines start with a timestamp in brackets; plain lines are messages.
    if (!text.startsWith('['))
        m_detail = text;
}

Rdp::Result Rdp::SessionLog::interpret(int code) const {
    if (m_cancelled)
        return {Outcome::Closed, {}};
    Result result = interpretExit(code, m_detail);
    // "Could not reach" is wrong for a session that was up: it was lost.
    if (m_connected && (code == 131 || code == 141 || code == 147))
        result.message = tr("The connection to the server was lost.");
    return result;
}
