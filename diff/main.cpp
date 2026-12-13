#include <cstdio>

#include <QApplication>
#include <QFileInfo>

#include "DiffWindow.h"
#include "repository.h"

// git-diff-dialog <folder> <left> <right>
// Two versions of a file side by side, as TortoiseGitMerge shows them. <folder> is a folder of the repository.
// <left>, <right>: "<revision>:<path>" with the path from the root folder of the repository, or the path of a working tree file
// (an absolute path also for a deleted file).
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("git-diff-dialog"));
    QCoreApplication::setApplicationName(QStringLiteral("git-diff-dialog"));
    QGuiApplication::setDesktopFileName(QStringLiteral("git-diff-dialog"));

    const QStringList args = QCoreApplication::arguments().mid(1);
    if ( args.size() != 3 )
    {
        std::fputs("Usage: git-diff-dialog <folder> <revision>:<path>|<file> <revision>:<path>|<file>\n", stderr);
        return 2;
    }
    const std::optional<QDir> topDir = repository::Open(QFileInfo(args[0]));
    if ( !topDir )
    {
        return 1;
    }
    // A working tree file can have a path from the current folder; the window needs its absolute path.
    auto spec = [](const QString &sArg) { return QFileInfo::exists(sArg) ? QFileInfo(sArg).absoluteFilePath() : sArg; };
    CDiffWindow window(topDir->path(), spec(args[1]), spec(args[2]));
    if ( !window.Load() )
    {
        return 1;
    }
    window.show();
    window.GoToFirstDifference();
    return app.exec();
}
