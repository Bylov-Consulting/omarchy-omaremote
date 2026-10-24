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

}
