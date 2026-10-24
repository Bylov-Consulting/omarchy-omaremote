#include "server.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>

QJsonObject Server::toJson() const {
    QJsonObject object{
        {"id", id},
        {"name", name},
        {"host", host},
        {"username", username},
        {"domain", domain},
        {"fullscreen", fullscreen},
        {"clipboard", clipboard},
        {"homeDrive", homeDrive},
    };
    if (lastConnected.isValid())
        object.insert("lastConnected", lastConnected.toString(Qt::ISODate));
    return object;
}

Server Server::fromJson(const QJsonObject &object) {
    Server server;
    server.id = object.value("id").toString();
    server.name = object.value("name").toString();
    server.host = object.value("host").toString();
    server.username = object.value("username").toString();
    server.domain = object.value("domain").toString();
    server.fullscreen = object.value("fullscreen").toBool(false);
    server.clipboard = object.value("clipboard").toBool(true);
    server.homeDrive = object.value("homeDrive").toBool(false);
    server.lastConnected = QDateTime::fromString(object.value("lastConnected").toString(), Qt::ISODate);
    return server;
}

QVariantMap Server::toMap() const {
    return toJson().toVariantMap();
}

Server Server::fromMap(const QVariantMap &map) {
    return fromJson(QJsonObject::fromVariantMap(map));
}

QString ServerStore::defaultPath() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/omaremote/servers.json";
}

QList<Server> ServerStore::load(const QString &path, QString *error) {
    QList<Server> servers;
    QFile file(path);
    if (!file.exists())
        return servers;
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = file.errorString();
        return servers;
    }
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        if (error)
            *error = parseError.errorString();
        return servers;
    }
    for (const auto &value : document.object().value("servers").toArray()) {
        const auto server = Server::fromJson(value.toObject());
        if (!server.id.isEmpty() && !server.host.isEmpty())
            servers.append(server);
    }
    return servers;
}

void ServerStore::secure(const QString &path) {
    // The list holds no passwords, but it does map out hosts and usernames,
    // so only its owner may read it, and only its owner may list the folder.
    const QString directory = QFileInfo(path).absolutePath();
    if (QFileInfo::exists(directory))
        QFile::setPermissions(directory, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    if (QFileInfo::exists(path))
        QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner);
}

bool ServerStore::save(const QString &path, const QList<Server> &servers, QString *error) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    secure(path);
    QJsonArray array;
    for (const auto &server : servers)
        array.append(server.toJson());

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = file.errorString();
        return false;
    }
    file.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
    file.write(QJsonDocument(QJsonObject{{"servers", array}}).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        if (error)
            *error = file.errorString();
        return false;
    }
    secure(path);
    return true;
}
