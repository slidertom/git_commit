#include "file_status.h"

QString file_status::Text(EFileStatus nStatus)
{
    static const char *const texts[] = {"Modified", "Added", "Deleted", "Renamed", "Conflict", "Unversioned"};
    return QString::fromLatin1(texts[int(nStatus)]);
}

QBrush file_status::Brush(EFileStatus nStatus)
{
    static const QBrush brushes[] = {QColor(0, 50, 160), QColor(100, 0, 100), QColor(100, 0, 0), QColor(0, 50, 160), QColor(255, 0, 0), QBrush()};
    return brushes[int(nStatus)];
}
