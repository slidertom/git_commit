#include <QApplication>
#include <QFileInfo>

#include "RepoBrowserDialog.h"
#include "repository.h"

// git-repobrowser-dialog [<file or folder> [<revision>]]
// Repository Browser for the repository of the path, at the path. Without a path: of the current folder.
// Without a revision: HEAD.
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("git-repobrowser-dialog"));
    QCoreApplication::setApplicationName(QStringLiteral("git-repobrowser-dialog"));
    QGuiApplication::setDesktopFileName(QStringLiteral("git-repobrowser-dialog"));

    const QStringList args = QCoreApplication::arguments().mid(1);
    const QFileInfo path(args.value(0, QStringLiteral(".")));
    const std::optional<QDir> topDir = repository::Open(path);
    if ( !topDir )
    {
        return 1;
    }

    // The root folder of the repository is the path "".
    const QString sPath = topDir->relativeFilePath(path.canonicalFilePath());
    CRepoBrowserDialog dialog(topDir->path(), sPath == QLatin1String(".") ? QString() : sPath, args.value(1, QStringLiteral("HEAD")));
    dialog.exec();
    return 0;
}
