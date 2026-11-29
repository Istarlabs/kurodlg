// SPDX-FileCopyrightText: 2026 Pascal Klose
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/console.h"

namespace Kurodlg::App
{
    QTextStream& out()
    {
        static QTextStream stream(stdout);
        return stream;
    }

    QTextStream& err()
    {
        static QTextStream stream(stderr);
        return stream;
    }
} // namespace Kurodlg::App
