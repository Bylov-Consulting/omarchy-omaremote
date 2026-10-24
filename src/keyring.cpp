#include "keyring.h"
#include "tools.h"

#include <QCoreApplication>
#include <QProcess>
#include <QStandardPaths>

namespace {
// Every OmaRemote password is filed under the server's id and the host it
// belongs to. Looking it up needs both, so a password is only ever sent to
// the host it was saved for, even if the server's host is changed later.
QStringList attributes(const QString &id) {
    return {"application", "omaremote", "server", id};
}
QStringList attributes(const QString &id, const QString &host) {
    return attributes(id) + QStringList{"host", host.trimmed().toLower()};
}
}

SecretToolKeyring::SecretToolKeyring(QObject *parent, const QString &program)
    : QObject(parent), m_program(program) {}

void SecretToolKeyring::run(const QStringList &arguments, const QByteArray &input,
                            std::function<void(int, const QString &, const QString &)> done) {
    const QString program = findTool(m_program);
    if (program.isEmpty()) {
        done(-1, {}, QCoreApplication::translate("Keyring", "secret-tool is not installed (package libsecret)."));
        return;
    }
    auto *process = new QProcess(this);
    connect(process, &QProcess::finished, this, [process, done](int code, QProcess::ExitStatus status) {
        const QString output = QString::fromUtf8(process->readAllStandardOutput());
        const QString error = QString::fromUtf8(process->readAllStandardError()).trimmed();
        process->deleteLater();
        done(status == QProcess::NormalExit ? code : -1, output, error);
    });
    connect(process, &QProcess::errorOccurred, this, [process, done](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return;
        process->deleteLater();
        done(-1, {}, process->errorString());
    });
    process->start(program, arguments);
    if (!input.isNull()) {
        process->write(input);
        process->closeWriteChannel();
    }
}

void SecretToolKeyring::lookup(const QString &id, const QString &host, LookupDone done) {
    run(QStringList{"lookup"} + attributes(id, host), {}, [done](int code, const QString &output, const QString &error) {
        // secret-tool exits 1 with nothing on stderr when there is no match.
        if (code == 0)
            done(true, output, {});
        else if (code == 1 && error.isEmpty())
            done(false, {}, {});
        else
            done(false, {}, error.isEmpty() ? QCoreApplication::translate("Keyring", "The keyring did not answer.") : error);
    });
}

void SecretToolKeyring::store(const QString &id, const QString &host, const QString &label, const QString &password,
                              Done done) {
    run(QStringList{"store", "--label=" + label} + attributes(id, host), password.toUtf8(),
        [done](int code, const QString &, const QString &error) {
            done(code == 0, code == 0 ? QString() : error);
        });
}

// Clears the server's password, whatever host it was saved for.
void SecretToolKeyring::remove(const QString &id, Done done) {
    run(QStringList{"clear"} + attributes(id), {}, [done](int code, const QString &, const QString &error) {
        // Clearing something that was never stored is fine.
        done(code == 0 || (code == 1 && error.isEmpty()), error);
    });
}
