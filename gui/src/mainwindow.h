// mainwindow.h -- the network: the nodes decnetd knows, and what to do
// with one.

#ifndef PNW_GUI_MAINWINDOW_H
#define PNW_GUI_MAINWINDOW_H

#include "logindialog.h"

#include <QMainWindow>
#include <QMap>

class QCheckBox;
class QLabel;
class QLineEdit;
class QMenu;
class QSortFilterProxyModel;
class QStandardItemModel;
class QTableView;

namespace gui {

class NodeFilter;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow (QWidget *parent = nullptr);

    // Rows shown, after filtering.  For tests.
    int visible_nodes () const;
    QString system () const { return system_; }

    // Favourite nodes, by name (or address, for a node with no name).
    // Kept in the settings; shown first, and whether reachable or not.
    QStringList favourites () const { return favourites_; }
    bool is_favourite (const QString &node) const;

public slots:
    void refresh ();
    void open_files (const QString &node);
    void open_terminal_to (const QString &node);
    void write_mail (const QString &to = {});
    void toggle_favourite (const QString &node);

signals:
    void refreshed (bool ok, const QString &message);

private:
    QString current_node () const;
    void ask_node (const QString &what, void (MainWindow::*act) (const QString &));
    void settings ();
    void show_favourites ();            // marks in the table, and the menu
    void add_missing_favourites ();
    void ask_favourite ();
    void name_soon (const QString &node);
    // Nothing answers on socket: start decnetd if a configuration makes it.
    // True if it is starting, and refresh is called again once it answers.
    bool start_decnetd_for (const QString &socket, QString *why);

    QStandardItemModel *model_;
    NodeFilter         *filter_;
    QTableView         *table_;
    QLineEdit          *search_;
    QCheckBox          *reachable_;
    QCheckBox          *favs_only_;
    QMenu              *fav_menu_;
    QStringList         favourites_;
    QLabel             *status_;
    QString             system_;
    bool                busy_ = false;
    // decnetd started once since the last good refresh; not again till then.
    bool                start_tried_ = false;
    // Logins given for DECwindows programs, by node, for this session only.
    QMap<QString, Login> logins_;
};

}   // namespace gui

#endif
