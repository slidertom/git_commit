#ifndef __WIDGET_UTIL_H__
#define __WIDGET_UTIL_H__
#pragma once

class QCheckBox;

namespace widget_util
{
    // A checkbox that is in use: a disabled checkbox keeps its check mark, but the dialog does not use it.
    bool IsOn(const QCheckBox &box);
}

#endif
