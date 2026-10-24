#include "backend.h"

#include <QCollator>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QUuid>
#include <algorithm>

#include "rdp.h"

Backend::Backend(Keyring *keyring, const QString &configPath, const QString &freerdp, const QString &hyprctl,
                 QObject *parent)
    : QObject(parent),
      m_keyring(keyring),
      m_configPath(configPath.isEmpty() ? ServerStore::defaultPath() : configPath),
      m_freerdp(QStandardPaths::findExecutable(freerdp.isEmpty() ? "sdl-freerdp3" : freerdp)),
      // Only ask Hyprland about monitors when running under it.
      m_hyprctl(!hyprctl.isEmpty() ? hyprctl
                : configPath.isEmpty() && !qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE")
                    ? QStandardPaths::findExecutable("hyprctl") : QString()) {
    QString error;
    m_servers = ServerStore::load(m_configPath, &error);
    if (!error.isEmpty())
        setStatus(tr("Could not read %1: %2").arg(m_configPath, error), true);
}

Backend::~Backend() {
    // Sessions are child processes; let them close cleanly rather than be
    // killed when their QProcess goes away.
    for (const auto &process : std::as_const(m_sessions)) {
        if (!process)
            continue;
        process->disconnect(this);
        process->terminate();
        process->waitForFinished(2000);
    }
}

QVariantList Backend::servers() const {
    QList<Server> sorted = m_servers;
    QCollator collator;
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    collator.setNumericMode(true);
    std::sort(sorted.begin(), sorted.end(), [&](const Server &a, const Server &b) {
        return collator.compare(a.displayName(), b.displayName()) < 0;
    });
    QVariantList list;
    for (const auto &server : sorted) {
        auto map = server.toMap();
        map.insert("displayName", server.displayName());
        map.insert("connected", m_sessions.contains(server.id));
        list.append(map);
    }
    return list;
}

QVariantMap Backend::server(const QString &id) const {
    const int index = indexOf(id);
    return index < 0 ? QVariantMap() : m_servers.at(index).toMap();
}

int Backend::indexOf(const QString &id) const {
    for (int i = 0; i < m_servers.size(); ++i)
        if (m_servers.at(i).id == id)
            return i;
    return -1;
}

void Backend::setStatus(const QString &message, bool error) {
    m_status = message;
    m_statusIsError = error;
    emit statusChanged();
}

void Backend::clearStatus() {
    setStatus({}, false);
}

void Backend::persist() {
    QString error;
    if (!ServerStore::save(m_configPath, m_servers, &error))
        setStatus(tr("Could not save %1: %2").arg(m_configPath, error), true);
}

QString Backend::saveServer(const QVariantMap &map) {
    Server server = Server::fromMap(map);
    server.name = server.name.trimmed();
    server.host = server.host.trimmed();
    server.username = server.username.trimmed();
    server.domain = server.domain.trimmed();
    const QString password = map.value("password").toString();

    if (server.host.isEmpty()) {
        setStatus(tr("A server needs a host name or address."), true);
        return {};
    }
    for (const auto &field : {server.name, server.host, server.username, server.domain, password}) {
        if (!Rdp::fitsOnOneLine(field)) {
            setStatus(tr("Fields can't contain line breaks."), true);
            return {};
        }
    }

    const int index = indexOf(server.id);
    if (index < 0) {
        server.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        m_servers.append(server);
    } else {
        server.lastConnected = m_servers.at(index).lastConnected;
        m_servers[index] = server;
    }
    persist();
    emit serversChanged();

    if (!password.isEmpty()) {
        m_keyring->store(server.id, "OmaRemote: " + server.displayName(), password,
                         [this, name = server.displayName()](bool ok, const QString &error) {
                             if (!ok)
                                 setStatus(tr("The password for %1 was not saved: %2").arg(name, error), true);
                         });
    }
    return server.id;
}

void Backend::removeServer(const QString &id) {
    const int index = indexOf(id);
    if (index < 0)
        return;
    disconnectSession(id);
    m_keyring->remove(id, [](bool, const QString &) {});
    m_servers.removeAt(index);
    persist();
    emit serversChanged();
}

void Backend::forgetPassword(const QString &id) {
    const int index = indexOf(id);
    if (index < 0)
        return;
    m_keyring->remove(id, [this, name = m_servers.at(index).displayName()](bool ok, const QString &error) {
        if (ok)
            setStatus(tr("Forgot the password for %1.").arg(name), false);
        else
            setStatus(tr("The keyring could not forget the password: %1").arg(error), true);
    });
}

void Backend::connectTo(const QString &id) {
    const int index = indexOf(id);
    if (index < 0)
        return;
    if (m_sessions.contains(id)) {
        focus(id);
        return;
    }
    if (m_freerdp.isEmpty()) {
        setStatus(tr("FreeRDP is not installed. Install it with: omarchy pkg add freerdp"), true);
        return;
    }
    m_keyring->lookup(id, [this, id](bool found, const QString &password, const QString &error) {
        const int index = indexOf(id);
        if (index < 0 || m_sessions.contains(id))
            return;
        const Server &server = m_servers.at(index);
        if (found && !password.isEmpty())
            launch(id, server.username, password);
        else
            emit credentialsNeeded(id, server.username,
                                   error.isEmpty() ? QString() : tr("The keyring could not be read: %1").arg(error));
    });
}

void Backend::connectWith(const QString &id, const QString &username, const QString &password, bool remember) {
    const int index = indexOf(id);
    if (index < 0)
        return;
    if (!Rdp::fitsOnOneLine(username) || !Rdp::fitsOnOneLine(password)) {
        setStatus(tr("Fields can't contain line breaks."), true);
        return;
    }
    Server &server = m_servers[index];
    if (server.username != username.trimmed()) {
        server.username = username.trimmed();
        persist();
        emit serversChanged();
    }
    if (remember) {
        m_keyring->store(id, "OmaRemote: " + server.displayName(), password,
                         [this, name = server.displayName()](bool ok, const QString &error) {
                             if (!ok)
                                 setStatus(tr("The password for %1 was not saved: %2").arg(name, error), true);
                         });
    }
    launch(id, server.username, password);
}

int Backend::desktopScale() const {
    if (m_hyprctl.isEmpty())
        return 0;
    QProcess process;
    process.start(m_hyprctl, {"-j", "monitors"});
    if (!process.waitForFinished(1000))
        return 0;
    for (const auto &value : QJsonDocument::fromJson(process.readAllStandardOutput()).array()) {
        const auto monitor = value.toObject();
        if (monitor.value("focused").toBool())
            return Rdp::desktopScaleFor(monitor.value("scale").toDouble(1));
    }
    return 0;
}

void Backend::launch(const QString &id, const QString &username, const QString &password) {
    const int index = indexOf(id);
    if (index < 0)
        return;
    Server &server = m_servers[index];
    const QString name = server.displayName();
    server.lastConnected = QDateTime::currentDateTimeUtc();
    persist();

    auto *process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    // FreeRDP's own last words, for exit codes that don't explain themselves.
    // Log lines start with a timestamp in brackets; plain lines are messages.
    auto detail = std::make_shared<QString>();
    connect(process, &QProcess::readyRead, this, [process, detail] {
        const auto lines = QString::fromUtf8(process->readAll()).split('\n', Qt::SkipEmptyParts);
        for (const auto &line : lines)
            if (!line.startsWith('['))
                *detail = line.trimmed();
    });
    connect(process, &QProcess::errorOccurred, this, [this, id, process, name](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        m_sessions.remove(id);
        process->deleteLater();
        setStatus(tr("Could not start FreeRDP for %1: %2").arg(name, process->errorString()), true);
        emit serversChanged();
    });
    connect(process, &QProcess::finished, this,
            [this, id, process, detail, name, username](int code, QProcess::ExitStatus status) {
                m_sessions.remove(id);
                process->deleteLater();
                emit serversChanged();
                // FreeRDP reports a terminated session as a failed connection,
                // so a session we closed on purpose counts as a normal close.
                const bool closedHere = process->property("closedHere").toBool();
                const auto result = closedHere ? Rdp::Result{Rdp::Outcome::Closed, {}}
                                               : Rdp::interpretExit(status == QProcess::NormalExit ? code : 255, *detail);
                switch (result.outcome) {
                case Rdp::Outcome::Closed:
                    setStatus(tr("Disconnected from %1.").arg(name), false);
                    break;
                case Rdp::Outcome::Cancelled:
                    clearStatus();
                    break;
                case Rdp::Outcome::Credentials:
                    clearStatus();
                    emit credentialsNeeded(id, username, result.message);
                    break;
                case Rdp::Outcome::Failed:
                    setStatus(tr("%1: %2").arg(name, result.message), true);
                    break;
                }
            });

    m_sessions.insert(id, process);
    emit serversChanged();
    setStatus(tr("Connecting to %1…").arg(name), false);

    process->start(m_freerdp, {"/args-from:stdin"});
    process->write(Rdp::arguments(server, username, password, desktopScale()).join('\n').toUtf8() + '\n');
    process->closeWriteChannel();
}

void Backend::focus(const QString &id) {
    const auto session = m_sessions.value(id);
    if (!session || m_hyprctl.isEmpty())
        return;
    // Hyprland's Lua config takes dispatchers as Lua; older configs take the
    // classic form. Try the new one first, as omarchy-launch-or-focus does.
    const QString window = QString("pid:%1").arg(session->processId());
    auto *lua = new QProcess(this);
    lua->setProcessChannelMode(QProcess::MergedChannels);
    connect(lua, &QProcess::finished, this, [this, lua, window](int code) {
        const QString output = QString::fromUtf8(lua->readAll());
        lua->deleteLater();
        if (code != 0 || output.contains("error", Qt::CaseInsensitive))
            QProcess::startDetached(m_hyprctl, {"dispatch", "focuswindow", window});
    });
    connect(lua, &QProcess::errorOccurred, lua, &QObject::deleteLater);
    lua->start(m_hyprctl, {"dispatch", QString("hl.dsp.focus({ window = \"%1\" })").arg(window)});
}

void Backend::disconnectSession(const QString &id) {
    if (const auto process = m_sessions.value(id)) {
        process->setProperty("closedHere", true);
        process->terminate();
    }
}

void Backend::disconnectAll() {
    for (const auto &id : m_sessions.keys())
        disconnectSession(id);
}
