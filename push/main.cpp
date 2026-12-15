#include <QApplication>
#include <QFileInfo>

#include "PushDialog.h"
#include "repository.h"

// git-push-dialog [<file or folder>]
// Push dialog for the repository of the path. Without a path: of the current folder.
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("git-push-dialog"));
    QCoreApplication::setApplicationName(QStringLiteral("git-push-dialog"));
    QGuiApplication::setDesktopFileName(QStringLiteral("git-push-dialog"));

    const QStringList args = QCoreApplication::arguments().mid(1);
    const QFileInfo path(args.isEmpty() ? QStringLiteral(".") : args.first());
    const std::optional<QDir> topDir = repository::Open(path);
    if ( !topDir )
    {
        return 1;
    }

    CPushDialog dialog(topDir->path(), path.canonicalFilePath(), args.value(1));
    dialog.exec();
    return 0;
}
