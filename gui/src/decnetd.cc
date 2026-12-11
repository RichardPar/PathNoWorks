// decnetd.cc -- starting decnetd when the desktop finds none.

#include "decnetd.h"

#include "common.h"

#include "pnw/api.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QTextStream>

#ifndef Q_OS_WIN
#include <signal.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>
#endif

namespace gui {

namespace {

QString xdg_dir (const char *var, const QString &fallback)
{
    QString d = qEnvironmentVariable (var);
    return d.isEmpty () ? QDir::homePath () + "/" + fallback : d;
}

QString absolute (const QString &path)
{
    return path.isEmpty () ? path : QFileInfo (path).absoluteFilePath ();
}

}   // namespace

QString config_api_socket (const QString &config)
{
    QFile f (config);
    if (!f.open (QIODevice::ReadOnly | QIODevice::Text)) return {};
    QTextStream in (&f);
    static const QRegularExpression space ("\\s+");
    QString found;
    // api [socket] [--mode octal] [--on-demand] [--idle seconds]; the last
    // api line wins, as in decnetd.
    while (!in.atEnd ()) {
        QString line = in.readLine ();
        int hash = line.indexOf ('#');
        if (hash >= 0) line.truncate (hash);
        QStringList t = line.split (space, Qt::SkipEmptyParts);
        if (t.isEmpty () || t[0] != "api") continue;
        QString path;
        for (int i = 1; i < t.size (); ++i) {
            if (t[i].startsWith ("--")) {
                if (t[i] == "--mode" || t[i] == "--idle") ++i;
                continue;
            }
            path = t[i];
            break;
        }
        // No socket named: $DECNETAPI or the default, as the tools have it.
        found = path.isEmpty () ? qs (pnw::Api::default_path ()) : path;
    }
    return found;
}

#ifdef Q_OS_WIN

bool decnetd_listening (const QString &) { return false; }
qint64 decnetd_running () { return 0; }
bool process_alive (qint64) { return false; }

bool find_decnetd_start (const QString &, DecnetdStart *, QString *why)
{
    if (why) *why = "on Windows, decnetd's Task Scheduler task starts it";
    return false;
}

bool start_decnetd (const DecnetdStart &, qint64 *, QString *error)
{
    if (error) *error = "not on Windows";
    return false;
}

#else

bool decnetd_listening (const QString &socket)
{
    std::string path = ss (socket);
    sockaddr_un a {};
    a.sun_family = AF_UNIX;
    if (path.empty () || path.size () >= sizeof a.sun_path) return false;
    std::memcpy (a.sun_path, path.data (), path.size ());
    int fd = ::socket (AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) return false;
    bool ok = ::connect (fd, reinterpret_cast<sockaddr *> (&a), sizeof a) == 0;
    ::close (fd);
    return ok;
}

qint64 decnetd_running ()
{
    const QStringList pids = QDir ("/proc").entryList (QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &p : pids) {
        bool num = false;
        qint64 pid = p.toLongLong (&num);
        if (!num) continue;
        QFile comm ("/proc/" + p + "/comm");
        if (comm.open (QIODevice::ReadOnly) && comm.readAll ().trimmed () == "decnetd")
            return pid;
    }
    return 0;
}

bool process_alive (qint64 pid)
{
    return pid > 0 && (::kill (static_cast<pid_t> (pid), 0) == 0 || errno == EPERM);
}

bool find_decnetd_start (const QString &socket, DecnetdStart *start, QString *why)
{
    const QString system_conf = "/etc/decnet/decnetd.conf";
    QStringList candidates;
    QString setting = QSettings ().value ("decnetd/config").toString ();
    if (!setting.isEmpty ()) candidates << setting;
    candidates << xdg_dir ("XDG_CONFIG_HOME", ".config") + "/cppdecnet/decnetd.conf"
               << system_conf;

    const QString want = absolute (socket);
    QStringList looked;
    for (const QString &c : candidates) {
        if (!QFileInfo::exists (c)) continue;
        QString s = config_api_socket (c);
        if (absolute (s) != want) {
            looked << c + (s.isEmpty () ? " (no api line)" : " (its socket is " + s + ")");
            continue;
        }
        start->config = c;
        // decnetd-setup's node is a systemd service, running as its own user.
        if (c == system_conf && QFileInfo::exists ("/etc/systemd/system/decnetd.service")) {
            start->program = QStandardPaths::findExecutable ("systemctl");
            start->args = { "start", "decnetd.service" };
            start->service = true;
            start->log = {};
            if (start->program.isEmpty ()) break;
            return true;
        }
        start->program = find_tool ("decnetd");
        if (start->program.isEmpty ()) {
            if (why) *why = "decnetd is not installed";
            return false;
        }
        start->log = xdg_dir ("XDG_STATE_HOME", ".local/state") + "/cppdecnet/decnetd.log";
        start->args = { "--log-file", start->log, c };
        start->service = false;
        return true;
    }
    if (why) {
        *why = looked.isEmpty ()
            ? "no decnetd configuration in " + candidates.join (", ")
            : "no decnetd configuration makes that socket: " + looked.join ("; ");
    }
    return false;
}

bool start_decnetd (const DecnetdStart &start, qint64 *pid, QString *error)
{
    if (!start.log.isEmpty () && !QDir ().mkpath (QFileInfo (start.log).path ())) {
        if (error) *error = "cannot make " + QFileInfo (start.log).path ();
        return false;
    }
    // Detached: in a session of its own, so it outlives the desktop.
    qint64 p = 0;
    if (!QProcess::startDetached (start.program, start.args, QDir::homePath (), &p)) {
        if (error) *error = "cannot run " + start.program;
        return false;
    }
    if (pid) *pid = start.service ? 0 : p;
    return true;
}

#endif

QString log_tail (const QString &path, int lines)
{
    QFile f (path);
    if (path.isEmpty () || !f.open (QIODevice::ReadOnly | QIODevice::Text)) return {};
    QStringList all = QString::fromUtf8 (f.readAll ()).split ('\n', Qt::SkipEmptyParts);
    return all.mid (qMax (0, all.size () - lines)).join ('\n');
}

}   // namespace gui
