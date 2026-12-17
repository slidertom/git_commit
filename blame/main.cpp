#include <cstdio>

#include <QApplication>
#include <QFileInfo>

#include "BlameWindow.h"
#include "repository.h"

// git-blame-dialog <file> [<revision> [<line>]]
// Blame window for the file at the revision (HEAD without a revision), with the line (from 1) selected.
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("git-blame-dialog"));
    QCoreApplication::setApplicationName(QStringLiteral("git-blame-dialog"));
    QGuiApplication::setDesktopFileName(QStringLiteral("git-blame-dialog"));

    const QStringList args = QCoreApplication::arguments().mid(1);
    if ( args.isEmpty() )
    {
        std::fputs("Usage: git-blame-dialog <file> [<revision> [<line>]]\n", stderr);
        return 2;
    }
    // A file of an older revision ("Blame previous revision" after a rename) can be missing in the working tree: the
    // repository of its nearest folder that exists.
    const QFileInfo file(args.first());
    QString sTail = file.fileName();
    QFileInfo folder(file.absolutePath());
    while ( !folder.isDir() )
    {
        sTail = folder.fileName() + QLatin1Char('/') + sTail;
        folder.setFile(folder.absolutePath());
    }
    const std::optional<QDir> topDir = repository::Open(folder);
    if ( !topDir )
    {
        return 1;
    }

    CBlameWindow window(topDir->path(), topDir->relativeFilePath(folder.canonicalFilePath() + QLatin1Char('/') + sTail),
                        args.value(1, QStringLiteral("HEAD")), args.value(2, QStringLiteral("1")).toInt());
    window.show();
    return app.exec();
}
