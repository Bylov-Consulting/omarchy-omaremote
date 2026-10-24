#pragma once

#include <QFileSystemWatcher>
#include <QHash>
#include <QObject>
#include <QProcess>
#include <QTimer>

// Follows the current Omarchy theme live: its palette from colors.toml, and
// Hyprland's window rounding. Without Omarchy it falls back to Tokyo Night-ish
// darks with Omarchy's default yellow accent.
class Theme : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool dark READ dark NOTIFY changed)
    Q_PROPERTY(QString accent READ accent NOTIFY changed)
    Q_PROPERTY(QString accentForeground READ accentForeground NOTIFY changed)
    Q_PROPERTY(QString background READ background NOTIFY changed)
    Q_PROPERTY(QString surface READ surface NOTIFY changed)
    Q_PROPERTY(QString sunken READ sunken NOTIFY changed)
    Q_PROPERTY(QString foreground READ foreground NOTIFY changed)
    Q_PROPERTY(QString strong READ strong NOTIFY changed)
    Q_PROPERTY(QString subtle READ subtle NOTIFY changed)
    Q_PROPERTY(QString border READ border NOTIFY changed)
    Q_PROPERTY(QString selection READ selection NOTIFY changed)
    Q_PROPERTY(QString good READ good NOTIFY changed)
    Q_PROPERTY(QString bad READ bad NOTIFY changed)
    Q_PROPERTY(int radius READ radius NOTIFY changed)

public:
    explicit Theme(const QString &currentDirectory = {}, QObject *parent = nullptr, const QString &hyprctl = {});
    ~Theme() override;

    bool dark() const { return value("mode") != "light"; }
    QString accent() const { return value("accent"); }
    QString accentForeground() const;
    QString background() const { return value("background"); }
    QString surface() const { return value("lighter_background"); }
    QString sunken() const { return value("dark_background"); }
    QString foreground() const { return value("foreground"); }
    QString strong() const { return value("bright_foreground"); }
    QString subtle() const { return value("dark_foreground"); }
    QString border() const { return value("muted"); }
    QString selection() const { return value("selection"); }
    QString good() const { return value("green"); }
    QString bad() const { return value("red"); }
    int radius() const { return m_radius; }

    // Every key = "value" pair in a colors.toml, with the fallbacks filled in
    // for keys a theme leaves out.
    static QHash<QString, QString> readColors(const QString &path);

signals:
    void changed();

private:
    QString value(const QString &key) const { return m_colors.value(key); }
    void reload();
    void refreshRounding();

    QString m_directory;
    QHash<QString, QString> m_colors;
    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
    QString m_hyprctl;
    int m_radius = 0;
    QProcess m_roundingProcess;
    QTimer m_roundingPoll, m_roundingTimeout;
};
