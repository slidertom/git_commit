#include <QApplication>
#include <QDir>

#include "CloneDialog.h"

// git-clone-dialog [<folder>]
// Clone dialog: the clone gets a new folder in the folder. Without a folder: in the current folder.
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("git-clone-dialog"));
    QCoreApplication::setApplicationName(QStringLiteral("git-clone-dialog"));
    QGuiApplication::setDesktopFileName(QStringLiteral("git-clone-dialog"));

    const QStringList args = QCoreApplication::arguments().mid(1);
    CCloneDialog dialog(QDir(args.value(0, QStringLiteral("."))).absolutePath());
    dialog.exec();
    return 0;
}
