#pragma once

#include <QStandardPaths>
#include <QString>

// Finds a helper program in the system's own directories only. PATH often
// puts user-writable directories first, and the programs OmaRemote runs
// handle passwords, so a same-named file there must never be picked up.
// Absolute paths (used by tests) are taken as given.
inline QString findTool(const QString &name) {
    if (name.startsWith('/'))
        return QStandardPaths::findExecutable(name);
    return QStandardPaths::findExecutable(name, {"/usr/bin", "/bin", "/usr/local/bin"});
}
