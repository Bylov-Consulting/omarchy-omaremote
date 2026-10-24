#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QVariantMap>

// One saved connection. The password never lives here; it is in the keyring,
// filed under the server's id.
struct Server {
    QString id;
    QString name;
    QString host;       // hostname or address, optionally with :port
    QString username;
    QString domain;
    bool fullscreen = false;
    bool clipboard = true;
    bool homeDrive = false;
    QDateTime lastConnected;

    QString displayName() const { return name.isEmpty() ? host : name; }

    QJsonObject toJson() const;
    static Server fromJson(const QJsonObject &object);
    QVariantMap toMap() const;
    static Server fromMap(const QVariantMap &map);
};

// The list of servers on disk, as JSON. Saving is atomic, so a crash or a full
// disk never leaves a half-written file behind.
namespace ServerStore {
QList<Server> load(const QString &path, QString *error = nullptr);
bool save(const QString &path, const QList<Server> &servers, QString *error = nullptr);
QString defaultPath();
// Makes the file readable, and its folder listable, by its owner only.
void secure(const QString &path);
}
