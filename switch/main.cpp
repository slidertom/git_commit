#include <QApplication>
#include <QFileInfo>

#include "SwitchDialog.h"
#include "repository.h"

// git-switch-dialog [<file or folder> [<revision>]]
// Switch/Checkout dialog for the repository of the path. Without a path: of the current folder.
// With a revision, the dialog starts with "Commit" and that revision.
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("git-switch-dialog"));
    QCoreApplication::setApplicationName(QStringLiteral("git-switch-dialog"));
    QGuiApplication::setDesktopFileName(QStringLiteral("git-switch-dialog"));

    const QStringList args = QCoreApplication::arguments().mid(1);
    const QFileInfo path(args.value(0, QStringLiteral(".")));
    const std::optional<QDir> topDir = repository::Open(path);
    if ( !topDir )
    {
        return 1;
    }

    CSwitchDialog dialog(topDir->path(), path.canonicalFilePath(), args.value(1));
    dialog.exec();
    return 0;
}
