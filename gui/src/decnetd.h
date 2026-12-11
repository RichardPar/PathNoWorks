// decnetd.h -- starting decnetd when the desktop finds none.
//
// When nothing answers on the API socket, the desktop looks for a decnetd
// configuration whose "api" line makes that socket and starts decnetd from
// it, in the background, so it outlives the desktop.  Where it looks:
//
//     the decnetd/config setting
//     $XDG_CONFIG_HOME/cppdecnet/decnetd.conf   (~/.config/...)
//     /etc/decnet/decnetd.conf                  (cppdecnet's decnetd-setup)
//
// A node decnetd-setup made runs as the systemd service decnetd.service;
// that is started with systemctl, which asks for a password if it must.
// Otherwise decnetd runs as you, logging to
// $XDG_STATE_HOME/cppdecnet/decnetd.log (~/.local/state/...).
//
// Not on Windows: there the installer's Task Scheduler task starts it.

#ifndef PNW_GUI_DECNETD_H
#define PNW_GUI_DECNETD_H

#include <QString>
#include <QStringList>

namespace gui {

// How to start a decnetd that serves socket.
struct DecnetdStart {
    QString     config;         // the configuration it runs
    QString     program;        // decnetd, or systemctl
    QStringList args;
    QString     log;            // its log, if it is ours to start
    bool        service = false;
};

// Is something listening on the API socket?
bool decnetd_listening (const QString &socket);

// The process id of a decnetd running as anyone, or 0.
qint64 decnetd_running ();

// The api socket a configuration file names, or empty if it has no api line
// (or cannot be read).
QString config_api_socket (const QString &config);

// How to start one for socket.  False, and why, if there is no way.
bool find_decnetd_start (const QString &socket, DecnetdStart *start, QString *why);

// Start it, detached.  pid is decnetd's own, or 0 for the service.
bool start_decnetd (const DecnetdStart &start, qint64 *pid, QString *error);

// Is that process still there?
bool process_alive (qint64 pid);

// The last few lines of a log, for an error message.
QString log_tail (const QString &path, int lines = 4);

}   // namespace gui

#endif  // PNW_GUI_DECNETD_H
