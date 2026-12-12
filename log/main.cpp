#include <QApplication>
#include <QFileInfo>

#include "LogDialog.h"
#include "repository.h"

// git-log-dialog [<file or folder>]
// Log dialog for the path. Without a path: for the current folder.
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("git-log-dialog"));
    QCoreApplication::setApplicationName(QStringLiteral("git-log-dialog"));
    QGuiApplication::setDesktopFileName(QStringLiteral("git-log-dialog"));

    const QStringList args = QCoreApplication::arguments().mid(1);
    const QFileInfo path(args.isEmpty() ? QStringLiteral(".") : args.first());
    const std::optional<QDir> topDir = repository::Open(path);
    if ( !topDir )
    {
        return 1;
    }

    // The root folder of the repository has no path: its log is the log of the whole project.
    const QString sPath = topDir->relativeFilePath(path.canonicalFilePath());
    CLogDialog dialog(topDir->path(), sPath == QLatin1String(".") ? QStringList() : QStringList{sPath}, path.canonicalFilePath());
    dialog.exec();
    return 0;
}
