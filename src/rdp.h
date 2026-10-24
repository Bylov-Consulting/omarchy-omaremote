#pragma once

#include <QString>
#include <QStringList>

#include "server.h"

// Everything OmaRemote knows about FreeRDP's command line and exit codes,
// kept free of processes so it can be tested on its own.
namespace Rdp {

// The arguments for sdl-freerdp3, one per line on its stdin (/args-from:stdin),
// so the password never shows up in the process list. desktopScale is the
// Windows scale in percent, or 0 to leave it to the server. Returns nothing
// if any field could break out of its line (see isSafeField).
QStringList arguments(const Server &server, const QString &username, const QString &password, int desktopScale);

// Windows only offers a few scale steps, so round the monitor's scale to the
// nearest one it accepts.
int desktopScaleFor(double monitorScale);

// True if text can safely be one argument line. FreeRDP splits stdin on
// newlines and reads C strings, so line breaks, NUL and the other control
// characters could end an argument early or start a new one.
bool isSafeField(const QString &text);

enum class Outcome {
    Closed,      // the user or the server ended the session normally
    Credentials, // wrong or missing username or password: ask again
    Cancelled,   // the user backed out of a FreeRDP prompt
    Failed,      // anything else, with a message to show
};

struct Result {
    Outcome outcome;
    QString message; // empty for a normal close or a cancel
};

// What an sdl-freerdp3 exit code means, in words for the user. detail is
// FreeRDP's own last message, used when the code says nothing specific.
Result interpretExit(int code, const QString &detail = {});

// Reads FreeRDP's output as it arrives. Its exit code can't tell a closed
// window from an unreachable server (both are 131), but its log can: closing
// logs a cancelled connection, and a session that got through logs setting up
// its screen.
class SessionLog {
public:
    void feed(const QByteArray &chunk);

    bool connected() const { return m_connected; }
    bool cancelled() const { return m_cancelled; }
    QString detail() const { return m_detail; }

    // The exit code read in the light of the log.
    Result interpret(int code) const;

private:
    void line(const QString &text);

    QByteArray m_partial;
    bool m_connected = false;
    bool m_cancelled = false;
    QString m_detail;
};

}
