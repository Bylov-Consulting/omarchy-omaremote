#pragma once

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QVariantList>

#include "keyring.h"
#include "server.h"

// The saved servers and the sessions running from them, exposed to QML as
// `backend`. A session is an sdl-freerdp3 process; OmaRemote only starts it,
// watches it, and explains how it ended.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList servers READ servers NOTIFY serversChanged)
    Q_PROPERTY(int sessionCount READ sessionCount NOTIFY serversChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(bool statusIsError READ statusIsError NOTIFY statusChanged)
    Q_PROPERTY(bool freerdpMissing READ freerdpMissing CONSTANT)

public:
    // Tests pass a temp config path, a fake keyring, a fake FreeRDP and no
    // hyprctl; the app passes nothing and gets the real ones.
    explicit Backend(Keyring *keyring, const QString &configPath = {}, const QString &freerdp = {},
                     const QString &hyprctl = {}, QObject *parent = nullptr);
    ~Backend() override;

    QVariantList servers() const;
    int sessionCount() const { return m_sessions.size(); }
    QString status() const { return m_status; }
    bool statusIsError() const { return m_statusIsError; }
    bool freerdpMissing() const { return m_freerdp.isEmpty(); }

    // Adds a server when map has no id, updates it otherwise. A non-empty
    // "password" goes to the keyring. Returns the id, or empty on error.
    Q_INVOKABLE QString saveServer(const QVariantMap &map);
    Q_INVOKABLE void removeServer(const QString &id);
    Q_INVOKABLE QVariantMap server(const QString &id) const;
    Q_INVOKABLE void forgetPassword(const QString &id);

    // Starts a session, or brings an open one to the front. Asks for
    // credentials through credentialsNeeded when the keyring has none.
    Q_INVOKABLE void connectTo(const QString &id);
    Q_INVOKABLE void connectWith(const QString &id, const QString &username, const QString &password, bool remember);
    Q_INVOKABLE void disconnectSession(const QString &id);
    Q_INVOKABLE void disconnectAll();
    Q_INVOKABLE void clearStatus();

signals:
    void serversChanged();
    void statusChanged();
    void credentialsNeeded(const QString &id, const QString &username, const QString &reason);

private:
    int indexOf(const QString &id) const;
    void launch(const QString &id, const QString &username, const QString &password);
    void focus(const QString &id);
    int desktopScale() const;
    void setStatus(const QString &message, bool error);
    void persist();

    Keyring *m_keyring;
    QString m_configPath;
    QString m_freerdp;
    QString m_hyprctl;
    QList<Server> m_servers;
    QHash<QString, QPointer<QProcess>> m_sessions;
    QString m_status;
    bool m_statusIsError = false;
};
