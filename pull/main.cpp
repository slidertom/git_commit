#include <QApplication>
#include <QFileInfo>

#include "PullDialog.h"
#include "repository.h"

// git-pull-dialog [<file or folder>]
// Pull dialog for the repository of the path. Without a path: of the current folder.
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("git-pull-dialog"));
    QCoreApplication::setApplicationName(QStringLiteral("git-pull-dialog"));
    QGuiApplication::setDesktopFileName(QStringLiteral("git-pull-dialog"));

    const QStringList args = QCoreApplication::arguments().mid(1);
    const QFileInfo path(args.isEmpty() ? QStringLiteral(".") : args.first());
    const std::optional<QDir> topDir = repository::Open(path);
    if ( !topDir )
    {
        return 1;
    }

    CPullDialog dialog(topDir->path(), path.canonicalFilePath());
    dialog.exec();
    return 0;
}
