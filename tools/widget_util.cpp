#include "widget_util.h"

#include <QCheckBox>

bool widget_util::IsOn(const QCheckBox &box)
{
    return box.isEnabled() && box.isChecked();
}
