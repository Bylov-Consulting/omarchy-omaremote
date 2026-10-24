#pragma once

#include <QObject>
#include <QString>
#include <functional>

// Where passwords live. The real one talks to the desktop keyring through
// secret-tool; tests hand the backend an in-memory one.
class Keyring {
public:
    virtual ~Keyring() = default;

    // found is false when nothing is stored; error is set when the keyring
    // itself could not be asked.
    using LookupDone = std::function<void(bool found, const QString &password, const QString &error)>;
    using Done = std::function<void(bool ok, const QString &error)>;

    // A password belongs to a server id and a host; remove() clears every host.
    virtual void lookup(const QString &id, const QString &host, LookupDone done) = 0;
    virtual void store(const QString &id, const QString &host, const QString &label, const QString &password,
                       Done done) = 0;
    virtual void remove(const QString &id, Done done) = 0;
};

// libsecret's command-line tool, which every Omarchy install has. It runs
// asynchronously, so a keyring unlock prompt never freezes the window.
class SecretToolKeyring : public QObject, public Keyring {
    Q_OBJECT

public:
    explicit SecretToolKeyring(QObject *parent = nullptr, const QString &program = "secret-tool");

    void lookup(const QString &id, const QString &host, LookupDone done) override;
    void store(const QString &id, const QString &host, const QString &label, const QString &password,
               Done done) override;
    void remove(const QString &id, Done done) override;

private:
    void run(const QStringList &arguments, const QByteArray &input,
             std::function<void(int code, const QString &output, const QString &error)> done);
    QString m_program;
};
