#ifndef __FILE_STATUS_H__
#define __FILE_STATUS_H__
#pragma once

#include <QBrush>
#include <QString>

#include "git_util.h"

// The look of a file status in the file lists of the dialogs.
namespace file_status
{
    QString Text(EFileStatus nStatus);

    // Text colour of a file, as in TortoiseGit. An unversioned file has the default colour.
    QBrush Brush(EFileStatus nStatus);
}

#endif
