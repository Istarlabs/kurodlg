// SPDX-FileCopyrightText: 2026 Pascal Klose
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QTextStream>

namespace Kurodlg::App
{
    /// What a mode prints for the calling script: a form's `NAME=value` lines, the progress handle.
    QTextStream& out();

    /// Why a mode could not do what it was asked.
    QTextStream& err();
} // namespace Kurodlg::App
