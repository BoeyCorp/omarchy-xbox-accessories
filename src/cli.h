#pragma once

#include <QString>
#include <QStringList>
#include <QTextStream>

struct CliOptions {
    QString profileDirectory;                            // {} means ProfileStore's XDG path
    QString serviceName = "org.omarchy.XboxAccessories";  // the daemon to ask
    QString skillDirectory;                              // {} means ~/.claude/skills/omarchy-xbox-accessories
};

// One CLI command, without the binary name: {"profile", "list", "--json"}.
// Results go to `out`, problems to `err`; returns the exit code, 0 or 1.
int runCliCommand(const QStringList &arguments, QTextStream &out, QTextStream &err,
                  const CliOptions &options = CliOptions());

// The agent skill that `skill install` writes.
QString cliSkillText();
