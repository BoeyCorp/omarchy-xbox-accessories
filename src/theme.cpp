// Theme watching follows Omacut (MIT, David Heinemeier Hansson).
#include "theme.h"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>
#include <cmath>

namespace {
double relativeLuminance(const QColor &c) {
    auto linear = [](double v) { return v <= .04045 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4); };
    return .2126 * linear(c.redF()) + .7152 * linear(c.greenF()) + .0722 * linear(c.blueF());
}

QColor blend(const QColor &a, const QColor &b, double t) {
    return QColor::fromRgbF(
        a.redF() + (b.redF() - a.redF()) * t,
        a.greenF() + (b.greenF() - a.greenF()) * t,
        a.blueF() + (b.blueF() - a.blueF()) * t,
        1.0);
}
} // namespace

Theme::Theme(const QString &directory, QObject *parent, const QString &hyprctl)
    : QObject(parent),
      m_directory(directory.isEmpty() ? QDir::homePath() + "/.local/state/omarchy/current" : directory) {
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(80);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_debounce.start(); });
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_debounce.start(); });
    connect(&m_debounce, &QTimer::timeout, this, &Theme::reload);

    // Corners follow Hyprland's effective rounding, which themes and personal
    // overrides can both set, so ask hyprctl rather than reading its config.
    // Without Hyprland the corners stay sharp, like Omarchy's default.
    m_hyprctl = !hyprctl.isEmpty() ? hyprctl
              : directory.isEmpty() && !qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE")
                  ? QStandardPaths::findExecutable("hyprctl") : QString();
    m_roundingTimeout.setSingleShot(true);
    m_roundingTimeout.setInterval(500);
    connect(&m_roundingTimeout, &QTimer::timeout, &m_roundingProcess, &QProcess::kill);
    connect(&m_roundingProcess, &QProcess::errorOccurred, this, [this] { m_roundingTimeout.stop(); });
    connect(&m_roundingProcess, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        m_roundingTimeout.stop();
        const auto value = QJsonDocument::fromJson(m_roundingProcess.readAllStandardOutput()).object().value("int");
        if (code != 0 || status != QProcess::NormalExit || !value.isDouble() || value.toInt(-1) < 0)
            return;
        if (value.toInt() != m_radius) {
            m_radius = value.toInt();
            emit changed();
        }
    });
    m_roundingPoll.setInterval(1000);
    connect(&m_roundingPoll, &QTimer::timeout, this, &Theme::refreshRounding);
    if (!m_hyprctl.isEmpty())
        m_roundingPoll.start();
    reload();
}

Theme::~Theme() {
    if (m_roundingProcess.state() != QProcess::NotRunning) {
        m_roundingProcess.kill();
        m_roundingProcess.waitForFinished(1000);
    }
}

void Theme::refreshRounding() {
    if (m_hyprctl.isEmpty() || m_roundingProcess.state() != QProcess::NotRunning)
        return;
    m_roundingProcess.start(m_hyprctl, {"-j", "getoption", "decoration:rounding"});
    m_roundingTimeout.start();
}

QVariantMap Theme::readThemeColors(const QString &path) {
    QVariantMap out;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return out;

    const QRegularExpression colorExpr(R"re(^\s*([a-zA-Z0-9_]+)\s*=\s*["']?(#[0-9a-fA-F]{6})["']?(?:\s*#.*)?$)re");
    const QRegularExpression modeExpr(R"re(^\s*mode\s*=\s*["']?(light|dark)["']?(?:\s*#.*)?$)re");
    const QString text = QString::fromUtf8(file.readAll());
    for (const QString &line : text.split('\n')) {
        if (const auto m = colorExpr.match(line); m.hasMatch())
            out.insert(m.captured(1), m.captured(2));
        else if (const auto m = modeExpr.match(line); m.hasMatch())
            out.insert("mode", m.captured(1));
    }
    return out;
}

QString Theme::readAccent(const QString &path) {
    const auto map = readThemeColors(path);
    const QString accent = map.value("accent").toString();
    return accent.isEmpty() ? QStringLiteral("#FFD60A") : accent;
}

// Black or white, whichever reads on the accent (WCAG relative luminance).
QString Theme::accentForeground() const {
    return relativeLuminance(QColor(m_accent)) > .179 ? "black" : "white";
}

QColor Theme::colorOr(const QString &key, const QColor &fallback) const {
    const QString v = m_colors.value(key).toString();
    return v.isEmpty() ? fallback : QColor(v);
}

QColor Theme::surface() const {
    if (m_light)
        return colorOr("dark_background", blend(window(), QColor(m_foreground), 0.05));
    return colorOr("dark_background", blend(window(), QColor(m_foreground), 0.04));
}

QColor Theme::raised() const {
    if (m_light)
        return colorOr("lighter_background", blend(window(), QColor(m_foreground), 0.09));
    return colorOr("lighter_background", blend(window(), QColor(m_foreground), 0.08));
}

QColor Theme::line() const {
    return colorOr("selection", blend(window(), QColor(m_foreground), 0.14));
}

QColor Theme::lineStrong() const {
    return colorOr("muted", blend(window(), QColor(m_foreground), 0.24));
}

QColor Theme::text() const {
    return colorOr("bright_foreground", QColor(m_foreground));
}

QColor Theme::dim() const {
    if (m_colors.contains("bright_foreground"))
        return QColor(m_foreground);
    return blend(QColor(m_foreground), window(), 0.30);
}

QColor Theme::faint() const {
    return colorOr("dark_foreground", blend(QColor(m_foreground), window(), 0.50));
}

QColor Theme::danger() const {
    return colorOr("red", QColor("#ff6b6b"));
}

QColor Theme::warning() const {
    return colorOr("yellow", QColor("#f5b041"));
}

QColor Theme::good() const {
    return colorOr("green", QColor("#5fd38d"));
}

QColor Theme::well() const {
    return colorOr("darker_background", colorOr("dark_background", blend(window(), m_light ? QColor("#000000") : QColor("#000000"), m_light ? 0.06 : 0.20)));
}

void Theme::reload() {
    refreshRounding();
    const auto paths = m_watcher.files() + m_watcher.directories();
    if (!paths.isEmpty())
        m_watcher.removePaths(paths);

    // A theme switch replaces symlinks and files, so watch the parents too and
    // re-arm after every change. Watching the nearest existing ancestor means
    // installing Omarchy later works without restarting the app.
    QString ancestor = m_directory;
    while (!QFileInfo::exists(ancestor) && ancestor != "/")
        ancestor = QFileInfo(ancestor).absolutePath();
    QStringList candidates{ancestor, QFileInfo(ancestor).absolutePath(), m_directory,
                           m_directory + "/theme", m_directory + "/theme/colors.toml"};
    candidates.removeDuplicates();
    for (const auto &path : candidates)
        if (QFileInfo::exists(path))
            m_watcher.addPath(path);

    const QVariantMap colors = readThemeColors(m_directory + "/theme/colors.toml");
    const QString accent = colors.value("accent").toString().isEmpty()
                         ? QStringLiteral("#FFD60A") : colors.value("accent").toString();
    const QString background = colors.value("background").toString().isEmpty()
                             ? QStringLiteral("#0e0e10") : colors.value("background").toString();
    const QString foreground = colors.value("foreground").toString().isEmpty()
                             ? QStringLiteral("#ececf1") : colors.value("foreground").toString();
    const QString mode = colors.value("mode").toString();
    const bool light = mode == "light" ? true
                     : mode == "dark" ? false
                     : relativeLuminance(QColor(background)) > 0.5;

    if (accent != m_accent || background != m_background || foreground != m_foreground
        || light != m_light || colors != m_colors) {
        m_accent = accent;
        m_background = background;
        m_foreground = foreground;
        m_light = light;
        m_colors = colors;
        emit changed();
    }
}
