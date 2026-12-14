#include <cstdio>

#include <QApplication>
#include <QFileInfo>

#include "LogDialog.h"
#include "repository.h"

// git-log-dialog [--select] [<file or folder>]
// Log dialog for the path. Without a path: for the current folder.
// --select: OK writes the selected revision to the standard output, for the "..." of the commit in the switch dialog.
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("git-log-dialog"));
    QCoreApplication::setApplicationName(QStringLiteral("git-log-dialog"));
    QGuiApplication::setDesktopFileName(QStringLiteral("git-log-dialog"));

    QStringList args = QCoreApplication::arguments().mid(1);
    const bool bSelect = args.value(0) == QLatin1String("--select");
    if ( bSelect )
    {
        args.removeFirst();
    }
    const QFileInfo path(args.isEmpty() ? QStringLiteral(".") : args.first());
    const std::optional<QDir> topDir = repository::Open(path);
    if ( !topDir )
    {
        return 1;
    }

    // The root folder of the repository has no path: its log is the log of the whole project.
    const QString sPath = topDir->relativeFilePath(path.canonicalFilePath());
    CLogDialog dialog(topDir->path(), sPath == QLatin1String(".") ? QStringList() : QStringList{sPath}, path.canonicalFilePath());
    // An empty log has no selected revision.
    if ( dialog.exec() == QDialog::Accepted && bSelect && !dialog.SelectedHashes().isEmpty() )
    {
        std::puts(qPrintable(dialog.SelectedHashes().first()));
    }
    return 0;
}
